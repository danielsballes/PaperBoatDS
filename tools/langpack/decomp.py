"""The decomp's own message decoder and compiler, loaded without their build dependencies.

tools/splat_ext/pm_msg.py turns message bytes into `.msg` markup and
tools/build/msg/parse_compile.py turns `.msg` markup back into bytes. Both are
the decomp's, kept as upstream has them. They import splat, pylibyaml and
msgpack for the decomp's build, which this tool does not need, so tiny stand-in
modules take their place while they load.
"""

from __future__ import annotations

import contextlib
import importlib.util
import io
import re
import runpy
import sys
import tempfile
import types
from collections.abc import Iterator
from pathlib import Path
from typing import Any

TOOLS = Path(__file__).resolve().parent.parent
PM_MSG = TOOLS / "splat_ext" / "pm_msg.py"
PARSE_COMPILE = TOOLS / "build" / "msg" / "parse_compile.py"


# PAL-only control codes the decoder names but the (US) compiler does not know:
# compiled as raw bytes, so a .msg can keep the readable name.
PAL_VARIANT = re.compile(r"\[Variant([0-3])\]", re.IGNORECASE)
PAL_VARIANT_BASE = 0xF3


class CompileError(Exception):
    """A `.msg` file the decomp's compiler refused; the message says where and why."""


class _Segment:
    def __init__(self, *args: Any, **kwargs: Any) -> None:
        pass


def _stand_ins() -> dict[str, types.ModuleType]:
    splat = types.ModuleType("splat")
    segtypes = types.ModuleType("splat.segtypes")
    segment = types.ModuleType("splat.segtypes.segment")
    segment.Segment = _Segment  # type: ignore[attr-defined]
    util = types.ModuleType("splat.util")
    options = types.ModuleType("splat.util.options")
    # Not "ver/jp" nor "ver/ique": the standard (Latin) charset.
    options.opts = types.SimpleNamespace(target_path=Path("ver/us"), asset_path=Path("."))  # type: ignore[attr-defined]
    util.options = options  # type: ignore[attr-defined]
    return {
        "splat": splat,
        "splat.segtypes": segtypes,
        "splat.segtypes.segment": segment,
        "splat.util": util,
        "splat.util.options": options,
        "pylibyaml": types.ModuleType("pylibyaml"),
    }


@contextlib.contextmanager
def _modules(extra: dict[str, types.ModuleType]) -> Iterator[None]:
    saved = {name: sys.modules.get(name) for name in extra}
    sys.modules.update(extra)
    try:
        yield
    finally:
        for name, module in saved.items():
            if module is None:
                sys.modules.pop(name, None)
            else:
                sys.modules[name] = module


_decoder: Any = None


def _load_decoder() -> Any:
    global _decoder
    if _decoder is None:
        spec = importlib.util.spec_from_file_location("pm_msg", PM_MSG)
        assert spec is not None and spec.loader is not None
        module = importlib.util.module_from_spec(spec)
        with _modules(_stand_ins()):
            spec.loader.exec_module(module)
        _decoder = module.N64SegPm_msg
    return _decoder


def decode(data: bytes) -> str:
    """The `.msg` markup of the message at the start of `data`, up to and including its [End]."""
    writer = _load_decoder().__new__(_load_decoder())
    writer.f = io.StringIO()
    writer.write_message_markup(data)
    return str(writer.f.getvalue())


def compile_msg(path: Path) -> list[dict[str, Any]]:
    """Compiles a `.msg` file: one {"section", "index", "name", "bytes"} per message."""
    text = path.read_text(encoding="utf-8")
    if PAL_VARIANT.search(text):
        with tempfile.TemporaryDirectory() as folder:
            raw = PAL_VARIANT.sub(lambda m: f"[Raw 0x{PAL_VARIANT_BASE + int(m.group(1)):02X}]", text)
            copy = Path(folder) / path.name
            copy.write_text(raw, encoding="utf-8")
            return _compile(copy)
    return _compile(path)


def _compile(path: Path) -> list[dict[str, Any]]:
    packed: list[Any] = []
    msgpack = types.ModuleType("msgpack")
    msgpack.pack = lambda obj, _file: packed.append(obj)  # type: ignore[attr-defined]

    output = io.StringIO()
    argv = sys.argv
    sys.argv = [str(PARSE_COMPILE), "us", str(path), "/dev/null"]
    try:
        with _modules({"msgpack": msgpack}), contextlib.redirect_stdout(output):
            runpy.run_path(str(PARSE_COMPILE), run_name="__main__")
    except SystemExit as e:
        if e.code not in (0, None):
            raise CompileError(output.getvalue().strip() or f"{path}: the compiler failed") from e
    except Exception as e:  # the compiler crashes on some malformed input instead of reporting it
        raise CompileError(f"{path}: the file is not valid .msg markup ({type(e).__name__})") from e
    finally:
        sys.argv = argv
    if not packed:
        raise CompileError(output.getvalue().strip() or f"{path}: the compiler produced nothing")
    return list(packed[0])
