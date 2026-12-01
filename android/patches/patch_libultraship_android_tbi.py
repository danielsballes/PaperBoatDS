#!/usr/bin/env python3
"""Patch libultraship's Fast3D interpreter for Android's tagged heap pointers.

Android (11+, Scudo) stores a tag in the top byte of heap pointers, e.g.
0xb4000070_0179c830 instead of 0x00000070_0179c830. AArch64 ignores that byte
when dereferencing (Top Byte Ignore), so strings and buffers read fine, but
libultraship also compares some of these pointers numerically: a tagged OTR
resource path fails the range check in gfx_step() and gfx_check_image_signature()
and the texture is dropped without a word, so the raw bytes behind it are drawn
as pixels. On the device that is every 2D image, font and sprite turning into
vertical stripes (HarbourMasters/PaperBoat#274).

The fix strips the tag once, where each pointer enters the interpreter, and uses
that canonical value for both the checks and the lookups. The helper is a no-op
outside Android, so desktop builds are unchanged.

The diagnosis and the patch come from the PaperBoat Android port by Jude
(YlPorts, https://github.com/YlPorts/PaperBoat-android, CC0-1.0), as proposed
upstream in HarbourMasters/PaperBoat#275 by james2doyle. Written against
libultraship 7f1bd60e. Idempotent; every anchor must match exactly, so a
libultraship update that moves the code fails the build instead of silently
shipping an unpatched APK.

Usage: patch_libultraship_android_tbi.py [path/to/libultraship]
"""

import sys
from pathlib import Path

MARKER = "CanonicalizeAndroidPointer"


def main() -> int:
    root = Path(__file__).resolve().parents[2]
    lus = Path(sys.argv[1]) if len(sys.argv) > 1 else root / "external" / "libultraship"
    target = lus / "src" / "fast" / "interpreter.cpp"
    text = target.read_text(encoding="utf-8")

    if MARKER in text:
        print(f"{target}: Android tagged-pointer patch already applied")
        return 0

    def replace(old: str, new: str, expected: int = 1) -> None:
        nonlocal text
        found = text.count(old)
        if found != expected:
            raise SystemExit(f"{target}: expected {expected} match(es) of {old!r}, found {found}")
        text = text.replace(old, new)

    # Helpers at the top of the Fast namespace, before every handler that needs them.
    replace(
        "namespace Fast {\n\nstatic UcodeHandlers ucode_handler_index = ucode_f3dex2;\n",
        "namespace Fast {\n"
        "\n"
        "// Android arm64 may store an allocation tag in the top byte of a heap pointer.\n"
        "// AArch64 dereferences it through Top Byte Ignore, but numeric range checks and\n"
        "// pointer-keyed resource lookups need the canonical address.\n"
        "static inline uintptr_t CanonicalizeAndroidPointer(uintptr_t addr) {\n"
        "#if defined(__ANDROID__) && UINTPTR_MAX > 0xFFFFFFFFu\n"
        "    return addr & 0x00FFFFFFFFFFFFFFull;\n"
        "#else\n"
        "    return addr;\n"
        "#endif\n"
        "}\n"
        "\n"
        "static inline const char* CanonicalizeAndroidString(const char* ptr) {\n"
        "    return reinterpret_cast<const char*>(CanonicalizeAndroidPointer(reinterpret_cast<uintptr_t>(ptr)));\n"
        "}\n"
        "\n"
        "static UcodeHandlers ucode_handler_index = ucode_f3dex2;\n",
    )

    # G_SETTIMG: the texture image address.
    replace(
        "uintptr_t i = (uintptr_t)gfx->SegAddr(cmd->words.w1);",
        "uintptr_t i = CanonicalizeAndroidPointer((uintptr_t)gfx->SegAddr(cmd->words.w1));",
    )

    # The range check every OTR filepath opcode passes before its handler runs.
    replace(
        "uintptr_t w1 = (uintptr_t)cmd->words.w1;",
        "uintptr_t w1 = CanonicalizeAndroidPointer((uintptr_t)cmd->words.w1);",
    )

    # Filepath handlers. The const-from-mutable spelling goes first: the generic
    # `char* fileName` pattern below is a substring of it.
    replace(
        "const char* fileName = (char*)cmd->words.w1;",
        "const char* fileName = CanonicalizeAndroidString((const char*)cmd->words.w1);",
    )
    replace(
        "const char* fileName = (const char*)cmd->words.w1;",
        "const char* fileName = CanonicalizeAndroidString((const char*)cmd->words.w1);",
        expected=2,
    )
    replace(
        "char* fileName = (char*)cmd->words.w1;",
        "char* fileName = const_cast<char*>(CanonicalizeAndroidString((const char*)cmd->words.w1));",
        expected=2,
    )
    replace(
        "gfx_push_current_dir((char*)(*cmd0)->words.w1);",
        "gfx_push_current_dir(const_cast<char*>(CanonicalizeAndroidString((const char*)(*cmd0)->words.w1)));",
    )
    replace(
        "const char* path = (const char*)gfx->SegAddr(cmd->words.w1);",
        "const char* path = CanonicalizeAndroidString((const char*)gfx->SegAddr(cmd->words.w1));",
    )

    # S2DEX backgrounds can carry resource-backed image pointers too.
    replace(
        "uintptr_t data = (uintptr_t)bg->b.imagePtr;",
        "uintptr_t data = CanonicalizeAndroidPointer((uintptr_t)bg->b.imagePtr);",
        expected=2,
    )

    # The signature check masked the tag for its comparison but then read through
    # the tagged pointer; canonicalise once and use that for both.
    replace(
        "int32_t gfx_check_image_signature(const char* imgData) {\n    uintptr_t i = (uintptr_t)(imgData);\n",
        "int32_t gfx_check_image_signature(const char* imgData) {\n"
        "    uintptr_t i = CanonicalizeAndroidPointer((uintptr_t)(imgData));\n"
        "    const char* canonicalImgData = reinterpret_cast<const char*>(i);\n",
    )
    replace(
        "if ((i & 0x00FFFFFFFFFFFFFFull) > 0x0000FFFFFFFFFFFFull) {",
        "if (i > 0x0000FFFFFFFFFFFFull) {",
    )
    replace(
        "return Ship::Context::GetRawInstance()->GetResourceManager()->OtrSignatureCheck(imgData);",
        "return Ship::Context::GetRawInstance()->GetResourceManager()->OtrSignatureCheck(canonicalImgData);",
    )

    target.write_text(text, encoding="utf-8")
    print(f"{target}: patched for Android tagged heap pointers")
    return 0


if __name__ == "__main__":
    sys.exit(main())
