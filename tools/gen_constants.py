#!/usr/bin/env python3

# SPDX-License-Identifier: Apache-2.0
# Copyright (c) 2026 Lemon4ksan

"""Generate wgpu/constants.goose from vendor/wgpu/include/webgpu/{webgpu.h,wgpu.h}.

Usage:
    python tools/gen_constants.py          # Generate wgpu/constants.goose
    python tools/gen_constants.py --check  # Fail if wgpu/constants.goose is stale
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent


def strip_comments(source: str) -> str:
    code = re.sub(r"/\*.*?\*/", " ", source, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", "", code)


def eval_int(expr: str, known: dict[str, int]) -> int:
    s = expr.strip()
    s = re.sub(r"\b(0x[0-9A-Fa-f]+|\d+)[uUlL]+\b", r"\1", s)
    names = re.findall(r"\b[A-Za-z_][A-Za-z0-9_]*\b", s)
    scope: dict[str, int] = {}
    for name in names:
        if name not in known:
            raise ValueError(f"unknown constant '{name}' in '{expr}'")
        scope[name] = known[name]
    return int(eval(s, {"__builtins__": {}}, scope))


def parse_enums_and_flags(
    sources: list[str],
) -> tuple[list[tuple[str, list[tuple[str, int]]]], list[tuple[str, list[tuple[str, int]]]]]:
    known: dict[str, int] = {}
    enums: list[tuple[str, list[tuple[str, int]]]] = []
    flag_groups: dict[str, list[tuple[str, int]]] = {}
    flag_order: list[str] = []

    for raw_src in sources:
        code = strip_comments(raw_src)

        for m in re.finditer(
            r"typedef\s+enum\s+(\w+)\s*\{(.*?)\}\s*(\w+)[^;]*;",
            code,
            flags=re.DOTALL,
        ):
            ename = m.group(3)
            items: list[tuple[str, int]] = []
            val = -1
            for entry in m.group(2).split(","):
                entry = entry.strip()
                if not entry:
                    continue
                if "=" in entry:
                    iname, expr = entry.split("=", 1)
                    iname = iname.strip()
                    val = eval_int(expr, known)
                else:
                    iname = entry
                    val += 1
                known[iname] = val
                if iname.endswith("_Force32"):
                    continue
                items.append((iname, val))
            if items:
                enums.append((ename, items))

        for m in re.finditer(
            r"static\s+const\s+(WGPU\w+)\s+(WGPU\w+)\s*=\s*([^;]+);",
            code,
        ):
            ftype, fname, expr = m.group(1), m.group(2), m.group(3)
            val = eval_int(expr, known)
            known[fname] = val
            if ftype not in flag_groups:
                flag_groups[ftype] = []
                flag_order.append(ftype)
            flag_groups[ftype].append((fname, val))

    flags = [(ft, flag_groups[ft]) for ft in flag_order]
    return enums, flags


def to_const_name(c_name: str) -> str:
    """Convert WGPUBufferUsage_CopySrc -> BUFFER_USAGE_COPY_SRC."""
    s = c_name.removeprefix("WGPU")
    s = re.sub(r"([a-z])([A-Z])", r"\1_\2", s)
    s = re.sub(r"([A-Z]+)([A-Z][a-z])", r"\1_\2", s)
    s = re.sub(r"([0-9])([A-Z][a-z])", r"\1_\2", s)
    return s.upper()


def generate_constants(include_dir: Path) -> str:
    webgpu_h = (include_dir / "webgpu" / "webgpu.h").read_text(encoding="utf-8")
    wgpu_h = (include_dir / "webgpu" / "wgpu.h").read_text(encoding="utf-8")
    enums, flags = parse_enums_and_flags([webgpu_h, wgpu_h])

    out: list[str] = [
        "// SPDX-License-Identifier: Apache-2.0",
        "// Copyright (c) 2026 Lemon4ksan",
        "",
        "// Auto-generated from wgpu-native v29.0.1.1 (webgpu.h + wgpu.h) by tools/gen_constants.py.",
        "// Do not edit manually; regenerate with `python tools/gen_constants.py`.",
        "namespace webgpu;",
        "",
        "// Sentinel values",
        "const ARRAY_LAYER_COUNT_UNDEFINED: u32 = 0xFFFFFFFF;",
        "const COPY_STRIDE_UNDEFINED:       u32 = 0xFFFFFFFF;",
        "const DEPTH_SLICE_UNDEFINED:       u32 = 0xFFFFFFFF;",
        "const LIMIT_U32_UNDEFINED:         u32 = 0xFFFFFFFF;",
        "const LIMIT_U64_UNDEFINED:         u64 = 0xFFFFFFFFFFFFFFFF;",
        "const MIP_LEVEL_COUNT_UNDEFINED:   u32 = 0xFFFFFFFF;",
        "const QUERY_SET_INDEX_UNDEFINED:   u32 = 0xFFFFFFFF;",
        "const WHOLE_SIZE:                  u64 = 0xFFFFFFFFFFFFFFFF;",
        "const COPY_BYTES_PER_ROW_ALIGN:    u32 = 256;",
        "",
    ]

    emitted: set[str] = {
        "ARRAY_LAYER_COUNT_UNDEFINED",
        "COPY_STRIDE_UNDEFINED",
        "DEPTH_SLICE_UNDEFINED",
        "LIMIT_U32_UNDEFINED",
        "LIMIT_U64_UNDEFINED",
        "MIP_LEVEL_COUNT_UNDEFINED",
        "QUERY_SET_INDEX_UNDEFINED",
        "WHOLE_SIZE",
        "COPY_BYTES_PER_ROW_ALIGN",
    }

    for ename, items in enums:
        rows: list[tuple[str, str]] = []
        for iname, val in items:
            cname = to_const_name(iname)
            if cname in emitted:
                continue
            emitted.add(cname)
            v_str = f"0x{val:08X}" if val > 9 else str(val)
            rows.append((cname, v_str))
        if not rows:
            continue
        out.append(f"// {ename}")
        max_n = max(len(r[0]) for r in rows)
        for cname, v_str in rows:
            pad = " " * (max_n - len(cname))
            out.append(f"const {cname}:{pad} u32 = {v_str};")
        out.append("")

    for ftype, items in flags:
        rows = []
        for fname, val in items:
            cname = to_const_name(fname)
            if cname in emitted:
                continue
            emitted.add(cname)
            v_str = f"0x{val:016X}" if val > 0xFFFFFFFF else f"0x{val:08X}"
            rows.append((cname, v_str))
        if not rows:
            continue
        out.append(f"// {ftype} (64-bit bitflags)")
        max_n = max(len(r[0]) for r in rows)
        for cname, v_str in rows:
            pad = " " * (max_n - len(cname))
            out.append(f"const {cname}:{pad} u64 = {v_str};")
        out.append("")

    return "\n".join(out).rstrip() + "\n"


def main() -> int:
    ap = argparse.ArgumentParser(
        description="Generate wgpu/constants.goose from webgpu.h + wgpu.h."
    )
    ap.add_argument(
        "--include-dir",
        type=Path,
        default=None,
        help="Path to wgpu include/ directory (default: vendor/wgpu/include)",
    )
    ap.add_argument(
        "--check",
        action="store_true",
        help="Exit with code 1 if wgpu/constants.goose is missing or out of date.",
    )
    args = ap.parse_args()

    repo_root = HERE.parent
    include_dir = (
        args.include_dir.resolve()
        if args.include_dir is not None
        else (repo_root / "vendor" / "wgpu" / "include")
    )
    if not (include_dir / "webgpu" / "webgpu.h").is_file():
        print(
            f"error: webgpu/webgpu.h not found in {include_dir} "
            "(run `python tools/fetch_wgpu.py` first)",
            file=sys.stderr,
        )
        return 1

    target = repo_root / "wgpu" / "constants.goose"
    content = generate_constants(include_dir)
    current = target.read_text(encoding="utf-8") if target.is_file() else None
    if current == content:
        print("wgpu/constants.goose is up to date.")
        return 0

    if args.check:
        print(
            "wgpu/constants.goose is out of date (run `python tools/gen_constants.py`).",
            file=sys.stderr,
        )
        return 1

    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_text(content, encoding="utf-8", newline="\n")
    print(f"Wrote {target.relative_to(repo_root)} ({len(content.splitlines())} lines)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
