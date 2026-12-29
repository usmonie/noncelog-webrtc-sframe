#!/usr/bin/env python3
"""Deterministic, idempotent GN wiring patcher for Noncelog RFC 9605 SFrame
inside GetStream/webrtc@156.0.10.

Usage:
  python3 scripts/patch-webrtc-sframe-gn.py <webrtc-src-dir>
"""
from __future__ import annotations

import pathlib
import sys

NONCELOG_CRYPTO_GN_BLOCK = """
config("noncelog_sframe_config") {
  include_dirs = [ "noncelog" ]
}

rtc_library("noncelog_sframe_transformer") {
  visibility = [ "*" ]
  sources = [
    "noncelog/noncelog_sframe.h",
    "noncelog/noncelog_sframe_transformer.h",
    "noncelog/noncelog_sframe_transformer.cc",
  ]
  public_configs = [ ":noncelog_sframe_config" ]
  deps = [
    "..:frame_transformer_interface",
    "..:make_ref_counted",
    "..:scoped_refptr",
  ]
}
"""


def insert_after(text: str, anchor: str, addition: str, *, count: int = 1, label: str) -> str:
    if addition.strip() in text:
        return text
    found = text.count(anchor)
    if found < count:
        raise RuntimeError(f"[{label}] anchor not found ({found} < {count}): {anchor!r}")
    return text.replace(anchor, anchor + "\n" + addition, count)


def patch_api_crypto_gn(path: pathlib.Path) -> None:
    text = path.read_text(encoding="utf-8")
    if 'rtc_library("noncelog_sframe_transformer")' not in text:
        text = text.rstrip() + "\n" + NONCELOG_CRYPTO_GN_BLOCK
    text = insert_after(
        text,
        '    ":frame_encryption",',
        '    ":noncelog_sframe_transformer",',
        count=1,
        label="api/crypto/BUILD.gn public_deps",
    )
    path.write_text(text, encoding="utf-8")


def patch_android_gn(path: pathlib.Path) -> None:
    text = path.read_text(encoding="utf-8")
    text = insert_after(
        text,
        '      "api/org/webrtc/E2EEManager.java",  # STREAM-CUSTOM (E2EE)',
        '      "api/org/webrtc/NoncelogSFrameBridge.java",  # NONCELOG-SFRAME',
        count=1,
        label="sdk/android/BUILD.gn peerconnection_java",
    )
    text = insert_after(
        text,
        '      "src/jni/pc/crypto_options.cc",',
        '      "src/jni/pc/noncelog_sframe_jni.cc",  # NONCELOG-SFRAME',
        count=1,
        label="sdk/android/BUILD.gn peerconnection_jni",
    )
    text = insert_after(
        text,
        '      "../../api/crypto:options",',
        '      "../../api/crypto:noncelog_sframe_transformer",  # NONCELOG-SFRAME',
        count=1,
        label="sdk/android/BUILD.gn peerconnection_jni deps",
    )
    path.write_text(text, encoding="utf-8")


def patch_objc_gn(path: pathlib.Path) -> None:
    text = path.read_text(encoding="utf-8")
    text = insert_after(
        text,
        '        "objc/api/peerconnection/RTCFrameCryptor.mm",',
        '        "objc/api/peerconnection/RTCNoncelogSFrameBridge.h",  # NONCELOG-SFRAME\n'
        '        "objc/api/peerconnection/RTCNoncelogSFrameBridge.mm",  # NONCELOG-SFRAME',
        count=1,
        label="sdk/BUILD.gn peerconnectionfactory_base_objc",
    )
    text = insert_after(
        text,
        '        "../api/crypto:frame_decryptor_interface",',
        '        "../api/crypto:noncelog_sframe_transformer",  # NONCELOG-SFRAME',
        count=1,
        label="sdk/BUILD.gn peerconnectionfactory_base_objc deps",
    )
    header_anchor = '          "objc/api/peerconnection/RTCEncryptionManager.h",  # STREAM-CUSTOM'
    header_line = '          "objc/api/peerconnection/RTCNoncelogSFrameBridge.h",  # NONCELOG-SFRAME'
    if header_line not in text:
        occurrences = text.count(header_anchor)
        if occurrences < 2:
            raise RuntimeError(
                f"[sdk/BUILD.gn] expected >=2 RTCEncryptionManager.h framework header anchors, found {occurrences}"
            )
        text = text.replace(header_anchor, header_anchor + "\n" + header_line)
    path.write_text(text, encoding="utf-8")


def main() -> int:
    if len(sys.argv) != 2:
        print(f"Usage: {sys.argv[0]} <webrtc-src-dir>", file=sys.stderr)
        return 2
    src = pathlib.Path(sys.argv[1]).resolve()
    patch_api_crypto_gn(src / "api" / "crypto" / "BUILD.gn")
    patch_android_gn(src / "sdk" / "android" / "BUILD.gn")
    patch_objc_gn(src / "sdk" / "BUILD.gn")
    print(f"Patched WebRTC GN files cleanly in {src}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
