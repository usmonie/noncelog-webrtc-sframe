#import "RTCNoncelogSFrameBridge.h"

#import "RTCPeerConnectionFactory+Private.h"
#import "RTCRtpReceiver+Private.h"
#import "RTCRtpSender+Private.h"

#include <string>

#include "api/media_types.h"
#include "noncelog_sframe_transformer.h"
#include "rtc_base/thread.h"

using noncelog::webrtc_sframe::MediaKind;
using noncelog::webrtc_sframe::NoncelogSFrameTransformer;
using noncelog::webrtc_sframe::TransformDirection;

namespace {

MediaKind ToMediaKind(webrtc::MediaType type) {
  return type == webrtc::MediaType::AUDIO ? MediaKind::kAudio : MediaKind::kVideo;
}

std::string NSStringToStdString(NSString *value) {
  if (value.length == 0) {
    return "__unbound_receiver__";
  }
  const char *utf8 = [value UTF8String];
  return utf8 != nullptr ? std::string(utf8) : std::string("__unbound_receiver__");
}

}  // namespace

@implementation RTC_OBJC_TYPE (RTCNoncelogSFrameTransformerHandle) {
  webrtc::scoped_refptr<NoncelogSFrameTransformer> _transformer;
}

- (instancetype)initWithTransformer:
    (webrtc::scoped_refptr<NoncelogSFrameTransformer>)transformer {
  if (self = [super init]) {
    _transformer = std::move(transformer);
  }
  return self;
}

- (void)updateExpectedSenderId:(NSString *)expectedSenderId {
  auto t = _transformer;
  if (t != nullptr) {
    t->UpdateExpectedSender(NSStringToStdString(expectedSenderId));
  }
}

- (void)invalidate {
  _transformer = nullptr;
}

- (void)dealloc {
  _transformer = nullptr;
}

@end

@implementation RTC_OBJC_TYPE (RTCNoncelogSFrameBridge)

+ (nullable RTC_OBJC_TYPE(RTCNoncelogSFrameTransformerHandle) *)
    attachSender:(RTC_OBJC_TYPE(RTCRtpSender) *)sender
       opsHandle:(uint64_t)opsHandle
       ctxHandle:(uint64_t)ctxHandle {
  if (sender == nil || sender.nativeRtpSender == nullptr || sender.factory == nil ||
      opsHandle == 0 || ctxHandle == 0) {
    return nil;
  }
  auto *ops = reinterpret_cast<const NoncelogSFrameOps *>(
      static_cast<uintptr_t>(opsHandle));
  auto *ctx = reinterpret_cast<const NoncelogSFrameContext *>(
      static_cast<uintptr_t>(ctxHandle));
  auto nativeSender = sender.nativeRtpSender;
  auto transformer = NoncelogSFrameTransformer::Create(
      ops, ctx, TransformDirection::kEncrypt,
      ToMediaKind(nativeSender->media_type()));
  if (!transformer) {
    return nil;
  }
  webrtc::Thread *signaling = sender.factory.signalingThread;
  if (signaling != nullptr && !signaling->IsCurrent()) {
    signaling->BlockingCall([nativeSender, transformer]() {
      nativeSender->SetFrameTransformer(transformer);
    });
  } else {
    nativeSender->SetFrameTransformer(transformer);
  }
  return [[RTC_OBJC_TYPE(RTCNoncelogSFrameTransformerHandle) alloc]
      initWithTransformer:std::move(transformer)];
}

+ (nullable RTC_OBJC_TYPE(RTCNoncelogSFrameTransformerHandle) *)
    attachReceiver:(RTC_OBJC_TYPE(RTCRtpReceiver) *)receiver
         opsHandle:(uint64_t)opsHandle
         ctxHandle:(uint64_t)ctxHandle
  expectedSenderId:(NSString *)expectedSenderId {
  if (receiver == nil || receiver.nativeRtpReceiver == nullptr ||
      receiver.factory == nil || opsHandle == 0 || ctxHandle == 0) {
    return nil;
  }
  auto *ops = reinterpret_cast<const NoncelogSFrameOps *>(
      static_cast<uintptr_t>(opsHandle));
  auto *ctx = reinterpret_cast<const NoncelogSFrameContext *>(
      static_cast<uintptr_t>(ctxHandle));
  auto nativeReceiver = receiver.nativeRtpReceiver;
  auto transformer = NoncelogSFrameTransformer::Create(
      ops, ctx, TransformDirection::kDecrypt,
      ToMediaKind(nativeReceiver->media_type()),
      NSStringToStdString(expectedSenderId));
  if (!transformer) {
    return nil;
  }
  webrtc::Thread *signaling = receiver.factory.signalingThread;
  if (signaling != nullptr && !signaling->IsCurrent()) {
    signaling->BlockingCall([nativeReceiver, transformer]() {
      nativeReceiver->SetFrameTransformer(transformer);
    });
  } else {
    nativeReceiver->SetFrameTransformer(transformer);
  }
  return [[RTC_OBJC_TYPE(RTCNoncelogSFrameTransformerHandle) alloc]
      initWithTransformer:std::move(transformer)];
}

+ (void)detachSender:(RTC_OBJC_TYPE(RTCRtpSender) *)sender {
  if (sender == nil || sender.nativeRtpSender == nullptr) {
    return;
  }
  auto nativeSender = sender.nativeRtpSender;
  webrtc::Thread *signaling = sender.factory.signalingThread;
  if (signaling != nullptr && !signaling->IsCurrent()) {
    signaling->BlockingCall([nativeSender]() {
      nativeSender->SetFrameTransformer(nullptr);
    });
  } else {
    nativeSender->SetFrameTransformer(nullptr);
  }
}

+ (void)detachReceiver:(RTC_OBJC_TYPE(RTCRtpReceiver) *)receiver {
  if (receiver == nil || receiver.nativeRtpReceiver == nullptr) {
    return;
  }
  auto nativeReceiver = receiver.nativeRtpReceiver;
  webrtc::Thread *signaling = receiver.factory.signalingThread;
  if (signaling != nullptr && !signaling->IsCurrent()) {
    signaling->BlockingCall([nativeReceiver]() {
      nativeReceiver->SetFrameTransformer(nullptr);
    });
  } else {
    nativeReceiver->SetFrameTransformer(nullptr);
  }
}

@end
