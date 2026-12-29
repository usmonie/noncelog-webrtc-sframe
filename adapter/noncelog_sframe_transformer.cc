#include "noncelog_sframe_transformer.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <span>

#include "api/make_ref_counted.h"

#if defined(__APPLE__) || defined(__linux__) || defined(__ANDROID__)
#include <strings.h>
#endif

namespace noncelog::webrtc_sframe {
namespace {

constexpr size_t kMaxRetainedBufferCap = 512 * 1024;
constexpr size_t kShrinkTargetBytes = 64 * 1024;

inline void SecureZero(void* ptr, size_t len) noexcept {
  if (ptr == nullptr || len == 0) {
    return;
  }
#if defined(__STDC_LIB_EXT1__)
  memset_s(ptr, len, 0, len);
#elif defined(__GLIBC__) || defined(__ANDROID__) || defined(__FreeBSD__)
  explicit_bzero(ptr, len);
#else
  volatile uint8_t* p = static_cast<volatile uint8_t*>(ptr);
  for (size_t i = 0; i < len; ++i) {
    p[i] = 0;
  }
#endif
}

uint8_t ResolveCodec(const std::string& mime_type, MediaKind media_kind) {
  std::string lower;
  lower.reserve(mime_type.size());
  for (unsigned char c : mime_type) {
    lower.push_back(static_cast<char>(std::tolower(c)));
  }
  if (lower.find("opus") != std::string::npos) {
    return NONCELOG_SFRAME_CODEC_OPUS;
  }
  if (lower.find("vp8") != std::string::npos) {
    return NONCELOG_SFRAME_CODEC_VP8;
  }
  if (lower.find("h264") != std::string::npos ||
      lower.find("avc") != std::string::npos) {
    return NONCELOG_SFRAME_CODEC_H264;
  }
  if (lower.find("h265") != std::string::npos ||
      lower.find("hevc") != std::string::npos) {
    return NONCELOG_SFRAME_CODEC_H265;
  }
  if (lower.find("vp9") != std::string::npos) {
    return NONCELOG_SFRAME_CODEC_VP9;
  }
  if (lower.find("av1") != std::string::npos) {
    return NONCELOG_SFRAME_CODEC_AV1;
  }
  return media_kind == MediaKind::kAudio ? NONCELOG_SFRAME_CODEC_AUDIO_GENERIC
                                         : NONCELOG_SFRAME_CODEC_VIDEO_GENERIC;
}

bool ValidateOps(const NoncelogSFrameOps* ops) noexcept {
  return ops != nullptr && ops->abi_version == NONCELOG_SFRAME_ABI_VERSION &&
         ops->retain != nullptr && ops->release != nullptr &&
         ops->scratch_create != nullptr && ops->scratch_destroy != nullptr &&
         ops->max_encrypted_len != nullptr && ops->encrypt_frame != nullptr &&
         ops->decrypt_frame != nullptr;
}

}  // namespace

webrtc::scoped_refptr<NoncelogSFrameTransformer>
NoncelogSFrameTransformer::Create(const NoncelogSFrameOps* ops,
                                  const NoncelogSFrameContext* ctx_borrowed,
                                  TransformDirection direction,
                                  MediaKind media_kind,
                                  std::string expected_sender_id) {
  if (!ValidateOps(ops) || ctx_borrowed == nullptr) {
    return nullptr;
  }
  NoncelogSFrameContext* retained = ops->retain(ctx_borrowed);
  if (retained == nullptr) {
    return nullptr;
  }
  NoncelogSFrameScratch* scratch = ops->scratch_create();
  if (scratch == nullptr) {
    ops->release(retained);
    return nullptr;
  }
  return webrtc::make_ref_counted<NoncelogSFrameTransformer>(
      ops, retained, scratch, direction, media_kind,
      std::move(expected_sender_id));
}

NoncelogSFrameTransformer::NoncelogSFrameTransformer(
    const NoncelogSFrameOps* ops,
    NoncelogSFrameContext* retained_ctx,
    NoncelogSFrameScratch* scratch,
    TransformDirection direction,
    MediaKind media_kind,
    std::string expected_sender_id)
    : ops_(ops),
      ctx_(retained_ctx),
      direction_(direction),
      media_kind_(media_kind),
      scratch_(scratch),
      expected_sender_id_(std::move(expected_sender_id)) {
  out_buf_.reserve(4096);
}

NoncelogSFrameTransformer::~NoncelogSFrameTransformer() {
  std::lock_guard<std::mutex> lock(transform_mutex_);
  if (!out_buf_.empty()) {
    SecureZero(out_buf_.data(), out_buf_.size());
    out_buf_.clear();
  }
  if (scratch_ != nullptr) {
    ops_->scratch_destroy(scratch_);
    scratch_ = nullptr;
  }
  if (ctx_ != nullptr) {
    ops_->release(ctx_);
    ctx_ = nullptr;
  }
}

void NoncelogSFrameTransformer::UpdateExpectedSender(
    std::string expected_sender_id) {
  std::lock_guard<std::mutex> lock(sender_mutex_);
  expected_sender_id_ = std::move(expected_sender_id);
}

void NoncelogSFrameTransformer::RegisterTransformedFrameCallback(
    webrtc::scoped_refptr<webrtc::TransformedFrameCallback> callback) {
  std::lock_guard<std::mutex> lock(callback_mutex_);
  default_callback_ = std::move(callback);
}

void NoncelogSFrameTransformer::RegisterTransformedFrameSinkCallback(
    webrtc::scoped_refptr<webrtc::TransformedFrameCallback> callback,
    uint32_t ssrc) {
  std::lock_guard<std::mutex> lock(callback_mutex_);
  ssrc_callbacks_[ssrc] = std::move(callback);
}

void NoncelogSFrameTransformer::UnregisterTransformedFrameCallback() {
  std::lock_guard<std::mutex> lock(callback_mutex_);
  default_callback_ = nullptr;
}

void NoncelogSFrameTransformer::UnregisterTransformedFrameSinkCallback(
    uint32_t ssrc) {
  std::lock_guard<std::mutex> lock(callback_mutex_);
  ssrc_callbacks_.erase(ssrc);
}

webrtc::scoped_refptr<webrtc::TransformedFrameCallback>
NoncelogSFrameTransformer::LookupCallback(uint32_t ssrc) const {
  std::lock_guard<std::mutex> lock(callback_mutex_);
  auto it = ssrc_callbacks_.find(ssrc);
  if (it != ssrc_callbacks_.end() && it->second != nullptr) {
    return it->second;
  }
  return default_callback_;
}

void NoncelogSFrameTransformer::Transform(
    std::unique_ptr<webrtc::TransformableFrameInterface> transformable_frame) {
  if (!transformable_frame) {
    return;
  }
  auto callback = LookupCallback(transformable_frame->GetSsrc());
  if (!callback) {
    return;
  }

  const auto data = transformable_frame->GetData();
  if (data.empty()) {
    return;  // Fail-closed: drop empty frame.
  }

  const uint8_t codec =
      ResolveCodec(transformable_frame->GetMimeType(), media_kind_);
  uint8_t is_keyframe = 0;
  if (media_kind_ == MediaKind::kVideo) {
    const auto* video = static_cast<const webrtc::TransformableVideoFrameInterface*>(
        transformable_frame.get());
    is_keyframe = video->IsKeyFrame() ? 1 : 0;
  }

  std::string expected_sender;
  if (direction_ == TransformDirection::kDecrypt) {
    std::lock_guard<std::mutex> slock(sender_mutex_);
    expected_sender = expected_sender_id_;
  }

  std::lock_guard<std::mutex> lock(transform_mutex_);
  if (ctx_ == nullptr || scratch_ == nullptr) {
    return;
  }

  const size_t required_cap =
      direction_ == TransformDirection::kEncrypt
          ? ops_->max_encrypted_len(data.size(), codec)
          : data.size();
  if (out_buf_.size() < required_cap) {
    out_buf_.resize(required_cap);
  }

  size_t out_len = 0;
  int32_t status = NONCELOG_SFRAME_STATUS_INTERNAL_ERROR;
  if (direction_ == TransformDirection::kEncrypt) {
    status = ops_->encrypt_frame(ctx_, scratch_, data.data(), data.size(),
                                 codec, is_keyframe, out_buf_.data(),
                                 out_buf_.size(), &out_len);
  } else {
    status = ops_->decrypt_frame(
        ctx_, scratch_, data.data(), data.size(), codec, is_keyframe,
        reinterpret_cast<const uint8_t*>(expected_sender.data()),
        expected_sender.size(), out_buf_.data(), out_buf_.size(), &out_len);
  }

  if (status != NONCELOG_SFRAME_STATUS_OK || out_len == 0 ||
      out_len > out_buf_.size()) {
    if (direction_ == TransformDirection::kDecrypt && !out_buf_.empty()) {
      SecureZero(out_buf_.data(), std::min(out_len, out_buf_.size()));
    }
    return;  // Strict fail-closed drop; never forward plaintext or corrupted media.
  }

  transformable_frame->SetData(
      std::span<const uint8_t>(out_buf_.data(), out_len));

  // Immediately zeroize decrypted plaintext buffer after handoff to WebRTC.
  if (direction_ == TransformDirection::kDecrypt) {
    SecureZero(out_buf_.data(), out_len);
  }

  if (out_buf_.capacity() > kMaxRetainedBufferCap &&
      out_len < kShrinkTargetBytes) {
    std::vector<uint8_t> compact;
    compact.reserve(kShrinkTargetBytes);
    out_buf_.swap(compact);
    if (!compact.empty()) {
      SecureZero(compact.data(), compact.size());
    }
  }

  callback->OnTransformedFrame(std::move(transformable_frame));
}

}  // namespace noncelog::webrtc_sframe
