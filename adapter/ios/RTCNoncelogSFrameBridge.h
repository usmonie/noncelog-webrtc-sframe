#import <Foundation/Foundation.h>
#import <WebRTC/RTCMacros.h>

NS_ASSUME_NONNULL_BEGIN

@class RTC_OBJC_TYPE(RTCRtpSender);
@class RTC_OBJC_TYPE(RTCRtpReceiver);

RTC_OBJC_EXPORT
@interface RTC_OBJC_TYPE (RTCNoncelogSFrameTransformerHandle) : NSObject
- (instancetype)init NS_UNAVAILABLE;
- (void)updateExpectedSenderId:(NSString *)expectedSenderId;
- (void)invalidate;
@end

/**
 * Thin ObjC++ entry point compiled into the pinned `WebRTC.xcframework`
 * (`GetStream/webrtc@156.0.10`). Attaches crypto-free C++ `NoncelogSFrameTransformer`
 * directly to `RTCRtpSender`/`RTCRtpReceiver` on the factory signaling thread,
 * keeping every audio/video frame purely on C++ -> Rust with zero ObjC hops.
 */
RTC_OBJC_EXPORT
@interface RTC_OBJC_TYPE (RTCNoncelogSFrameBridge) : NSObject

+ (nullable RTC_OBJC_TYPE(RTCNoncelogSFrameTransformerHandle) *)
    attachSender:(RTC_OBJC_TYPE(RTCRtpSender) *)sender
       opsHandle:(uint64_t)opsHandle
       ctxHandle:(uint64_t)ctxHandle;

+ (nullable RTC_OBJC_TYPE(RTCNoncelogSFrameTransformerHandle) *)
    attachReceiver:(RTC_OBJC_TYPE(RTCRtpReceiver) *)receiver
         opsHandle:(uint64_t)opsHandle
         ctxHandle:(uint64_t)ctxHandle
  expectedSenderId:(NSString *)expectedSenderId;

+ (void)detachSender:(RTC_OBJC_TYPE(RTCRtpSender) *)sender;

+ (void)detachReceiver:(RTC_OBJC_TYPE(RTCRtpReceiver) *)receiver;

@end

NS_ASSUME_NONNULL_END
