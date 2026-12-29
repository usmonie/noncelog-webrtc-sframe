#ifndef NONCELOG_SFRAME_H_
#define NONCELOG_SFRAME_H_

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define NONCELOG_SFRAME_ABI_VERSION 1u

typedef enum NoncelogSFrameStatus {
  NONCELOG_SFRAME_STATUS_OK = 0,
  NONCELOG_SFRAME_STATUS_CLOSED = 1,
  NONCELOG_SFRAME_STATUS_MISSING_KEY = 2,
  NONCELOG_SFRAME_STATUS_REPLAY = 3,
  NONCELOG_SFRAME_STATUS_AUTH_FAILED = 4,
  NONCELOG_SFRAME_STATUS_REFLECTION = 5,
  NONCELOG_SFRAME_STATUS_SENDER_MISMATCH = 6,
  NONCELOG_SFRAME_STATUS_EXPIRED_KEY = 7,
  NONCELOG_SFRAME_STATUS_INVALID_HEADER = 8,
  NONCELOG_SFRAME_STATUS_INVALID_FRAME = 9,
  NONCELOG_SFRAME_STATUS_FRAME_TOO_LARGE = 10,
  NONCELOG_SFRAME_STATUS_BUFFER_TOO_SMALL = 11,
  NONCELOG_SFRAME_STATUS_INVALID_INPUT = 12,
  NONCELOG_SFRAME_STATUS_INTERNAL_ERROR = 13,
} NoncelogSFrameStatus;

typedef enum NoncelogSFrameCodec {
  NONCELOG_SFRAME_CODEC_OPUS = 0,
  NONCELOG_SFRAME_CODEC_VP8 = 1,
  NONCELOG_SFRAME_CODEC_H264 = 2,
  NONCELOG_SFRAME_CODEC_H265 = 3,
  NONCELOG_SFRAME_CODEC_VP9 = 4,
  NONCELOG_SFRAME_CODEC_AV1 = 5,
  NONCELOG_SFRAME_CODEC_AUDIO_GENERIC = 6,
  NONCELOG_SFRAME_CODEC_VIDEO_GENERIC = 7,
} NoncelogSFrameCodec;

typedef struct NoncelogSFrameContext NoncelogSFrameContext;
typedef struct NoncelogSFrameScratch NoncelogSFrameScratch;

typedef struct NoncelogSFrameMetricsC {
  uint64_t encrypted_frames;
  uint64_t decrypted_frames;
  uint64_t dropped_missing_key;
  uint64_t dropped_replay;
  uint64_t dropped_auth_failed;
  uint64_t dropped_reflection;
  uint64_t dropped_sender_mismatch;
  uint64_t dropped_expired_key;
  uint64_t dropped_invalid_frame;
  int64_t active_epoch;
  uint8_t active_key_fingerprint_hex[17];
} NoncelogSFrameMetricsC;

typedef NoncelogSFrameContext* (*NoncelogSFrameRetainFn)(
    const NoncelogSFrameContext* ctx);
typedef void (*NoncelogSFrameReleaseFn)(NoncelogSFrameContext* ctx);
typedef NoncelogSFrameScratch* (*NoncelogSFrameScratchCreateFn)(void);
typedef void (*NoncelogSFrameScratchDestroyFn)(NoncelogSFrameScratch* scratch);
typedef size_t (*NoncelogSFrameMaxEncryptedLenFn)(size_t in_len, uint8_t codec);
typedef int32_t (*NoncelogSFrameEncryptFrameFn)(
    const NoncelogSFrameContext* ctx,
    NoncelogSFrameScratch* scratch,
    const uint8_t* in_ptr,
    size_t in_len,
    uint8_t codec,
    uint8_t is_keyframe,
    uint8_t* out_ptr,
    size_t out_cap,
    size_t* out_len);
typedef int32_t (*NoncelogSFrameDecryptFrameFn)(
    const NoncelogSFrameContext* ctx,
    NoncelogSFrameScratch* scratch,
    const uint8_t* in_ptr,
    size_t in_len,
    uint8_t codec,
    uint8_t is_keyframe,
    const uint8_t* expected_sender_ptr,
    size_t expected_sender_len,
    uint8_t* out_ptr,
    size_t out_cap,
    size_t* out_len);

typedef struct NoncelogSFrameOps {
  uint32_t abi_version;
  NoncelogSFrameRetainFn retain;
  NoncelogSFrameReleaseFn release;
  NoncelogSFrameScratchCreateFn scratch_create;
  NoncelogSFrameScratchDestroyFn scratch_destroy;
  NoncelogSFrameMaxEncryptedLenFn max_encrypted_len;
  NoncelogSFrameEncryptFrameFn encrypt_frame;
  NoncelogSFrameDecryptFrameFn decrypt_frame;
} NoncelogSFrameOps;

const NoncelogSFrameOps* noncelog_sframe_get_ops(void);
NoncelogSFrameContext* noncelog_sframe_ctx_create(uint64_t rollover_grace_ms,
                                                  uint32_t replay_window_size);
NoncelogSFrameContext* noncelog_sframe_ctx_retain(
    const NoncelogSFrameContext* ctx);
void noncelog_sframe_ctx_release(NoncelogSFrameContext* ctx);
void noncelog_sframe_ctx_close(NoncelogSFrameContext* ctx);
NoncelogSFrameScratch* noncelog_sframe_scratch_create(void);
void noncelog_sframe_scratch_destroy(NoncelogSFrameScratch* scratch);
size_t noncelog_sframe_max_encrypted_len(size_t in_len, uint8_t codec);
int32_t noncelog_sframe_encrypt_frame(const NoncelogSFrameContext* ctx,
                                      NoncelogSFrameScratch* scratch,
                                      const uint8_t* in_ptr,
                                      size_t in_len,
                                      uint8_t codec,
                                      uint8_t is_keyframe,
                                      uint8_t* out_ptr,
                                      size_t out_cap,
                                      size_t* out_len);
int32_t noncelog_sframe_decrypt_frame(const NoncelogSFrameContext* ctx,
                                      NoncelogSFrameScratch* scratch,
                                      const uint8_t* in_ptr,
                                      size_t in_len,
                                      uint8_t codec,
                                      uint8_t is_keyframe,
                                      const uint8_t* expected_sender_ptr,
                                      size_t expected_sender_len,
                                      uint8_t* out_ptr,
                                      size_t out_cap,
                                      size_t* out_len);
int32_t noncelog_sframe_get_metrics(const NoncelogSFrameContext* ctx,
                                    NoncelogSFrameMetricsC* out_metrics);

#ifdef __cplusplus
}
#endif

#endif  // NONCELOG_SFRAME_H_
