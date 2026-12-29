# Noncelog WebRTC SFrame Builder

Standalone GitHub Actions builder for pinned `GetStream/webrtc@156.0.10` with the
crypto-free `NoncelogSFrameTransformer` adapter (C ABI v1: `NoncelogSFrameBridge` for
Android + `RTCNoncelogSFrameBridge` for iOS).

## Usage
1. Push this repo to GitHub.
2. Open **Actions -> Build Noncelog WebRTC SFrame -> Run workflow**.
   - Leave `android_arch` empty for all release ABIs (`arm64-v8a`, `armeabi-v7a`, `x86`, `x86_64`), or set `arm64-v8a` for a fast ~20-minute build.
3. Download `libwebrtc-noncelog-sframe-156.0.10.aar` + `.sha256` from the GitHub Release and place them in `repos/noncelog-client/core/webrtc/native/dist/`.
4. For iOS, unzip `WebRTC-noncelog-sframe-156.0.10.xcframework.zip` into `repos/noncelog-client/core/webrtc/native/WebRTC.xcframework`.
