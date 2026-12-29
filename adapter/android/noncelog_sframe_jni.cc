#include <jni.h>
#include <cstdint>
#include <string>

#include "api/media_types.h"
#include "api/rtp_receiver_interface.h"
#include "api/rtp_sender_interface.h"
#include "noncelog_sframe_transformer.h"

using noncelog::webrtc_sframe::MediaKind;
using noncelog::webrtc_sframe::NoncelogSFrameTransformer;
using noncelog::webrtc_sframe::TransformDirection;

namespace {

MediaKind ToMediaKind(webrtc::MediaType type) {
  return type == webrtc::MediaType::AUDIO ? MediaKind::kAudio : MediaKind::kVideo;
}

std::string JStringToStdString(JNIEnv* env, jstring jstr) {
  if (jstr == nullptr) {
    return "__unbound_receiver__";
  }
  const char* chars = env->GetStringUTFChars(jstr, nullptr);
  if (chars == nullptr) {
    return "__unbound_receiver__";
  }
  std::string out(chars);
  env->ReleaseStringUTFChars(jstr, chars);
  return out;
}

}  // namespace

extern "C" {

JNIEXPORT jlong JNICALL
Java_org_webrtc_NoncelogSFrameBridge_nativeAttachSender(
    JNIEnv* /*env*/,
    jclass /*clazz*/,
    jlong native_sender,
    jlong ops_handle,
    jlong ctx_handle) {
  auto* sender = reinterpret_cast<webrtc::RtpSenderInterface*>(native_sender);
  auto* ops = reinterpret_cast<const NoncelogSFrameOps*>(
      static_cast<uintptr_t>(ops_handle));
  auto* ctx = reinterpret_cast<const NoncelogSFrameContext*>(
      static_cast<uintptr_t>(ctx_handle));
  if (sender == nullptr || ops == nullptr || ctx == nullptr) {
    return 0;
  }
  auto transformer = NoncelogSFrameTransformer::Create(
      ops, ctx, TransformDirection::kEncrypt, ToMediaKind(sender->media_type()));
  if (!transformer) {
    return 0;
  }
  sender->SetFrameTransformer(transformer);
  return static_cast<jlong>(reinterpret_cast<uintptr_t>(transformer.release()));
}

JNIEXPORT jlong JNICALL
Java_org_webrtc_NoncelogSFrameBridge_nativeAttachReceiver(
    JNIEnv* env,
    jclass /*clazz*/,
    jlong native_receiver,
    jlong ops_handle,
    jlong ctx_handle,
    jstring expected_sender) {
  auto* receiver =
      reinterpret_cast<webrtc::RtpReceiverInterface*>(native_receiver);
  auto* ops = reinterpret_cast<const NoncelogSFrameOps*>(
      static_cast<uintptr_t>(ops_handle));
  auto* ctx = reinterpret_cast<const NoncelogSFrameContext*>(
      static_cast<uintptr_t>(ctx_handle));
  if (receiver == nullptr || ops == nullptr || ctx == nullptr) {
    return 0;
  }
  auto transformer = NoncelogSFrameTransformer::Create(
      ops, ctx, TransformDirection::kDecrypt,
      ToMediaKind(receiver->media_type()),
      JStringToStdString(env, expected_sender));
  if (!transformer) {
    return 0;
  }
  receiver->SetFrameTransformer(transformer);
  return static_cast<jlong>(reinterpret_cast<uintptr_t>(transformer.release()));
}

JNIEXPORT void JNICALL
Java_org_webrtc_NoncelogSFrameBridge_nativeUpdateReceiverExpectedSender(
    JNIEnv* env,
    jclass /*clazz*/,
    jlong transformer_handle,
    jstring expected_sender) {
  auto* transformer = reinterpret_cast<NoncelogSFrameTransformer*>(
      static_cast<uintptr_t>(transformer_handle));
  if (transformer == nullptr) {
    return;
  }
  transformer->UpdateExpectedSender(JStringToStdString(env, expected_sender));
}

JNIEXPORT void JNICALL
Java_org_webrtc_NoncelogSFrameBridge_nativeDetachSender(
    JNIEnv* /*env*/,
    jclass /*clazz*/,
    jlong native_sender) {
  auto* sender = reinterpret_cast<webrtc::RtpSenderInterface*>(native_sender);
  if (sender != nullptr) {
    sender->SetFrameTransformer(nullptr);
  }
}

JNIEXPORT void JNICALL
Java_org_webrtc_NoncelogSFrameBridge_nativeDetachReceiver(
    JNIEnv* /*env*/,
    jclass /*clazz*/,
    jlong native_receiver) {
  auto* receiver =
      reinterpret_cast<webrtc::RtpReceiverInterface*>(native_receiver);
  if (receiver != nullptr) {
    receiver->SetFrameTransformer(nullptr);
  }
}

JNIEXPORT void JNICALL
Java_org_webrtc_NoncelogSFrameBridge_nativeReleaseTransformer(
    JNIEnv* /*env*/,
    jclass /*clazz*/,
    jlong transformer_handle) {
  auto* transformer = reinterpret_cast<NoncelogSFrameTransformer*>(
      static_cast<uintptr_t>(transformer_handle));
  if (transformer != nullptr) {
    transformer->Release();
  }
}

}  // extern "C"
