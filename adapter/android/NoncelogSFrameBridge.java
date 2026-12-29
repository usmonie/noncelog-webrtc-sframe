package org.webrtc;

import androidx.annotation.Nullable;

/**
 * Thin Android JNI entry point compiled into the pinned `GetStream/webrtc@156.0.10` AAR.
 * Attaches crypto-free C++ `NoncelogSFrameTransformer` directly to `RtpSender`/`RtpReceiver`
 * so audio/video frames never cross JNI or allocate on the JVM heap.
 */
public final class NoncelogSFrameBridge {
  private NoncelogSFrameBridge() {}

  public static long attachSender(RtpSender sender, long opsHandle, long ctxHandle) {
    if (sender == null || opsHandle == 0L || ctxHandle == 0L) {
      return 0L;
    }
    long nativeSender = sender.getNativeRtpSender();
    if (nativeSender == 0L) {
      return 0L;
    }
    return nativeAttachSender(nativeSender, opsHandle, ctxHandle);
  }

  public static long attachReceiver(
      RtpReceiver receiver,
      long opsHandle,
      long ctxHandle,
      @Nullable String expectedSenderId) {
    if (receiver == null || opsHandle == 0L || ctxHandle == 0L) {
      return 0L;
    }
    long nativeReceiver = receiver.getNativeRtpReceiver();
    if (nativeReceiver == 0L) {
      return 0L;
    }
    String sender = expectedSenderId != null ? expectedSenderId : "__unbound_receiver__";
    return nativeAttachReceiver(nativeReceiver, opsHandle, ctxHandle, sender);
  }

  public static void updateReceiverExpectedSender(
      long transformerHandle,
      @Nullable String expectedSenderId) {
    if (transformerHandle == 0L) {
      return;
    }
    String sender = expectedSenderId != null ? expectedSenderId : "__unbound_receiver__";
    nativeUpdateReceiverExpectedSender(transformerHandle, sender);
  }

  public static void detachSender(RtpSender sender) {
    if (sender == null) {
      return;
    }
    long nativeSender = sender.getNativeRtpSender();
    if (nativeSender != 0L) {
      nativeDetachSender(nativeSender);
    }
  }

  public static void detachReceiver(RtpReceiver receiver) {
    if (receiver == null) {
      return;
    }
    long nativeReceiver = receiver.getNativeRtpReceiver();
    if (nativeReceiver != 0L) {
      nativeDetachReceiver(nativeReceiver);
    }
  }

  public static void releaseTransformer(long transformerHandle) {
    if (transformerHandle != 0L) {
      nativeReleaseTransformer(transformerHandle);
    }
  }

  private static native long nativeAttachSender(
      long nativeRtpSender, long opsHandle, long ctxHandle);

  private static native long nativeAttachReceiver(
      long nativeRtpReceiver, long opsHandle, long ctxHandle, String expectedSenderId);

  private static native void nativeUpdateReceiverExpectedSender(
      long nativeTransformer, String expectedSenderId);

  private static native void nativeDetachSender(long nativeRtpSender);

  private static native void nativeDetachReceiver(long nativeRtpReceiver);

  private static native void nativeReleaseTransformer(long nativeTransformer);
}
