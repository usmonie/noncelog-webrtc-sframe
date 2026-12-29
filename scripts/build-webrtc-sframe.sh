#!/usr/bin/env bash
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
WEBRTC_REPO="${WEBRTC_REPO:-https://github.com/GetStream/webrtc.git}"
WEBRTC_TAG="${WEBRTC_TAG:-156.0.10}"
ADAPTER_DIR="${REPO_ROOT}/adapter"
OUT_DIR="${REPO_ROOT}/dist"
WORKDIR="${WEBRTC_BUILD_DIR:-/tmp/noncelog-webrtc-${WEBRTC_TAG}}"

MODE="${1:---build-android}"

prepare_webrtc() {
  mkdir -p "${OUT_DIR}" "${WORKDIR}"
  echo "==> Cloning pinned ${WEBRTC_REPO} @ ${WEBRTC_TAG} into ${WORKDIR}/src"
  if [[ ! -d "${WORKDIR}/src/.git" ]]; then
    git clone --depth 1 --branch "${WEBRTC_TAG}" "${WEBRTC_REPO}" "${WORKDIR}/src"
  fi
  echo "==> Installing crypto-free NoncelogSFrameTransformer adapter"
  mkdir -p "${WORKDIR}/src/api/crypto/noncelog"
  cp "${ADAPTER_DIR}/noncelog_sframe.h" "${WORKDIR}/src/api/crypto/noncelog/"
  cp "${ADAPTER_DIR}/noncelog_sframe_transformer.h" "${WORKDIR}/src/api/crypto/noncelog/"
  cp "${ADAPTER_DIR}/noncelog_sframe_transformer.cc" "${WORKDIR}/src/api/crypto/noncelog/"
  cp "${ADAPTER_DIR}/android/NoncelogSFrameBridge.java" "${WORKDIR}/src/sdk/android/api/org/webrtc/"
  cp "${ADAPTER_DIR}/android/noncelog_sframe_jni.cc" "${WORKDIR}/src/sdk/android/src/jni/pc/"
  cp "${ADAPTER_DIR}/ios/RTCNoncelogSFrameBridge.h" "${WORKDIR}/src/sdk/objc/api/peerconnection/"
  cp "${ADAPTER_DIR}/ios/RTCNoncelogSFrameBridge.mm" "${WORKDIR}/src/sdk/objc/api/peerconnection/"

  python3 "${REPO_ROOT}/scripts/patch-webrtc-sframe-gn.py" "${WORKDIR}/src"
}

verify_android_aar() {
  local aar="$1"
  local tmpdir
  tmpdir="$(mktemp -d)"
  trap "rm -rf '${tmpdir}'" RETURN
  unzip -q -o "${aar}" classes.jar "jni/*/libjingle_peerconnection_so.so" -d "${tmpdir}"
  if ! jar tf "${tmpdir}/classes.jar" | grep -qx "org/webrtc/NoncelogSFrameBridge.class"; then
    echo "ERROR: org/webrtc/NoncelogSFrameBridge.class missing from ${aar}" >&2
    exit 1
  fi
  for so in "${tmpdir}"/jni/*/libjingle_peerconnection_so.so; do
    if nm -D "${so}" 2>/dev/null | grep -q "Java_org_webrtc_NoncelogSFrameBridge_nativeAttachSender"; then
      continue
    fi
    if strings "${so}" | grep -q "Java_org_webrtc_NoncelogSFrameBridge_nativeAttachSender"; then
      continue
    fi
    echo "ERROR: NoncelogSFrameBridge JNI symbol missing from ${so}" >&2
    exit 1
  done
  echo "==> Verified NoncelogSFrameBridge Java class + JNI symbols in ${aar}"
}

build_android() {
  prepare_webrtc
  local make_args=(
    -C "${WORKDIR}/src/stream_build"
    "DEPS_ROOT=${WORKDIR}"
    "WEBRTC_SRC=${WORKDIR}/src"
    "WEBRTC_REPO=${WEBRTC_REPO}"
    "CONFIG=release"
    "SHALLOW=1"
    "SKIP_LICENSES=${SKIP_LICENSES:-1}"
    "CONFIRM=1"
  )
  [[ -n "${ANDROID_ARCH:-}" ]] && make_args+=("ARCHS=${ANDROID_ARCH}")
  [[ -n "${JOBS:-}" ]] && make_args+=("JOBS=${JOBS}")
  [[ -n "${GN_ARGS:-}" ]] && make_args+=("GN_ARGS=${GN_ARGS}")

  make "${make_args[@]}" build android
  make "${make_args[@]}" SKIP_DEPS=1 package android

  local built_aar="${WORKDIR}/products/libwebrtc.aar"
  [[ -f "${built_aar}" ]] || built_aar="$(find "${WORKDIR}" -name 'libwebrtc*.aar' | head -n 1)"
  [[ -n "${built_aar}" && -f "${built_aar}" ]] || { echo "ERROR: AAR not found" >&2; exit 1; }

  local dest="${OUT_DIR}/libwebrtc-noncelog-sframe-${WEBRTC_TAG}.aar"
  cp "${built_aar}" "${dest}"
  verify_android_aar "${dest}"
  (cd "${OUT_DIR}" && sha256sum "$(basename "${dest}")" > "$(basename "${dest}").sha256")
  echo "==> Ready: ${dest}"
}

build_ios() {
  prepare_webrtc
  local make_args=(
    -C "${WORKDIR}/src/stream_build"
    "DEPS_ROOT=${WORKDIR}"
    "WEBRTC_SRC=${WORKDIR}/src"
    "WEBRTC_REPO=${WEBRTC_REPO}"
    "CONFIG=release"
    "SHALLOW=1"
    "SKIP_LICENSES=${SKIP_LICENSES:-1}"
    "SKIP_MACCATALYST=1"
    "CONFIRM=1"
  )
  [[ -n "${JOBS:-}" ]] && make_args+=("JOBS=${JOBS}")
  [[ -n "${GN_ARGS:-}" ]] && make_args+=("GN_ARGS=${GN_ARGS}")

  make "${make_args[@]}" build ios
  make "${make_args[@]}" SKIP_DEPS=1 package ios

  local built_xcf
  built_xcf="$(find "${WORKDIR}/products" -maxdepth 3 -name 'WebRTC.xcframework' -type d | head -n 1)"
  [[ -n "${built_xcf}" && -d "${built_xcf}" ]] || { echo "ERROR: WebRTC.xcframework not found" >&2; exit 1; }
  find "${built_xcf}" -name "RTCNoncelogSFrameBridge.h" | grep -q . || {
    echo "ERROR: RTCNoncelogSFrameBridge.h missing from ${built_xcf}" >&2
    exit 1
  }
  local zip_name="WebRTC-noncelog-sframe-${WEBRTC_TAG}.xcframework.zip"
  (cd "${OUT_DIR}" && ditto -c -k --keepParent "${built_xcf}" "${zip_name}" && shasum -a 256 "${zip_name}" > "${zip_name}.sha256")
  echo "==> Ready: ${OUT_DIR}/${zip_name}"
}

case "${MODE}" in
  --build-android) build_android ;;
  --build-ios) build_ios ;;
  *) echo "Usage: $0 [--build-android | --build-ios]" >&2; exit 2 ;;
esac
