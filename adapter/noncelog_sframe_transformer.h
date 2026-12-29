#ifndef NONCELOG_SFRAME_TRANSFORMER_H_
#define NONCELOG_SFRAME_TRANSFORMER_H_

#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "api/frame_transformer_interface.h"
#include "api/scoped_refptr.h"
#include "noncelog_sframe.h"

namespace noncelog::webrtc_sframe {

enum class TransformDirection : uint8_t {
  kEncrypt = 0,
  kDecrypt = 1,
};

enum class MediaKind : uint8_t {
  kAudio = 0,
  kVideo = 1,
};

/**
 * Crypto-free WebRTC `FrameTransformerInterface` delegating every encoded frame
 * directly to the Rust `messenger_sframe` C ABI (`NoncelogSFrameOps`) with zero
 * JVM/ObjC hops, reusable scratch buffers, RAII ref-counted context safety, and
 * strict fail-closed dropping on any non-OK status.
 */
class NoncelogSFrameTransformer
    : public webrtc::FrameTransformerInterface {
 public:
  static webrtc::scoped_refptr<NoncelogSFrameTransformer> Create(
      const NoncelogSFrameOps* ops,
      const NoncelogSFrameContext* ctx_borrowed,
      TransformDirection direction,
      MediaKind media_kind,
      std::string expected_sender_id = {});

  void UpdateExpectedSender(std::string expected_sender_id);

  void Transform(std::unique_ptr<webrtc::TransformableFrameInterface>
                     transformable_frame) override;

  void RegisterTransformedFrameCallback(
      webrtc::scoped_refptr<webrtc::TransformedFrameCallback> callback)
      override;

  void RegisterTransformedFrameSinkCallback(
      webrtc::scoped_refptr<webrtc::TransformedFrameCallback> callback,
      uint32_t ssrc) override;

  void UnregisterTransformedFrameCallback() override;

  void UnregisterTransformedFrameSinkCallback(uint32_t ssrc) override;

 protected:
  NoncelogSFrameTransformer(const NoncelogSFrameOps* ops,
                            NoncelogSFrameContext* retained_ctx,
                            NoncelogSFrameScratch* scratch,
                            TransformDirection direction,
                            MediaKind media_kind,
                            std::string expected_sender_id);
  ~NoncelogSFrameTransformer() override;

 private:
  webrtc::scoped_refptr<webrtc::TransformedFrameCallback> LookupCallback(
      uint32_t ssrc) const;

  const NoncelogSFrameOps* const ops_;
  NoncelogSFrameContext* ctx_;
  const TransformDirection direction_;
  const MediaKind media_kind_;

  // Protects only per-transformer scratch/output reuse (media thread local).
  std::mutex transform_mutex_;
  NoncelogSFrameScratch* scratch_;
  std::vector<uint8_t> out_buf_;

  mutable std::mutex sender_mutex_;
  std::string expected_sender_id_;

  mutable std::mutex callback_mutex_;
  webrtc::scoped_refptr<webrtc::TransformedFrameCallback> default_callback_;
  std::unordered_map<uint32_t,
                     webrtc::scoped_refptr<webrtc::TransformedFrameCallback>>
      ssrc_callbacks_;
};

}  // namespace noncelog::webrtc_sframe

#endif  // NONCELOG_SFRAME_TRANSFORMER_H_
