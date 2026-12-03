#!/usr/bin/env python3

# SPDX-License-Identifier: Apache-2.0
# Copyright (c) 2026 Lemon4ksan

"""Fetch and SHA-256 verify pinned gfx-rs/wgpu-native v29.0.1.1 shared binaries,
and optionally compile-check shim/*.c against webgpu/webgpu.h and webgpu/wgpu.h."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import platform
import re
import shutil
import subprocess
import sys
import tempfile
import urllib.request
import zipfile
from pathlib import Path, PureWindowsPath

WGPU_VERSION = "v29.0.1.1"
RELEASE_BASE = f"https://github.com/gfx-rs/wgpu-native/releases/download/{WGPU_VERSION}"

# Pinned official SHA-256 digests from gfx-rs/wgpu-native v29.0.1.1 release assets.
ASSETS: dict[str, tuple[str, str]] = {
    "windows-x64": (
        "wgpu-windows-x86_64-gnu-release.zip",
        "d471e3614733c1d4ddd61bfd19868356477d0d37bf531bf8c6cb64a7f579bd2a",
    ),
    "linux-x64": (
        "wgpu-linux-x86_64-release.zip",
        "95a4d90c071005a98d03eab348beaa6b07e16eb00d1dcdb9f8348f75eb97ec5a",
    ),
    "macos-arm64": (
        "wgpu-macos-aarch64-release.zip",
        "a5797a37b1adf720bcd5dcffb291edbbd5b7b14be0a3874c28e6393a655a7a3e",
    ),
    "macos-x64": (
        "wgpu-macos-x86_64-release.zip",
        "8e2f7378548ddd0e2cf21e7d864dda46e953f0af724855a33778b85ead206d41",
    ),
}

LIB_CANDIDATES: dict[str, tuple[str, ...]] = {
    "windows-x64": ("wgpu_native.dll", "libwgpu_native.dll"),
    "linux-x64": ("libwgpu_native.so",),
    "macos-arm64": ("libwgpu_native.dylib",),
    "macos-x64": ("libwgpu_native.dylib",),
}


def detect_platform() -> str:
    sys_name = platform.system().lower()
    machine = platform.machine().lower()
    if sys_name.startswith("win"):
        return "windows-x64"
    if sys_name == "darwin":
        return "macos-arm64" if machine in ("arm64", "aarch64") else "macos-x64"
    return "linux-x64"


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        while True:
            chunk = f.read(1 << 20)
            if not chunk:
                break
            h.update(chunk)
    return h.hexdigest().lower()


def _validate_raw_member_path(member_name: str) -> None:
    if member_name.startswith(("/", "\\")):
        raise ValueError(f"Unsafe absolute archive entry: {member_name}")
    win_path = PureWindowsPath(member_name)
    if win_path.drive or win_path.is_absolute():
        raise ValueError(f"Unsafe drive/absolute archive entry: {member_name}")
    norm = member_name.replace("\\", "/")
    if ".." in norm.split("/"):
        raise ValueError(f"Unsafe traversal archive entry: {member_name}")


def _safe_target(dest_root: Path, member_name: str) -> Path:
    _validate_raw_member_path(member_name)
    rel = Path(member_name)
    if rel.is_absolute() or ".." in rel.parts:
        raise ValueError(f"Unsafe archive entry path: {member_name}")
    target = (dest_root / rel).resolve()
    dest_resolved = dest_root.resolve()
    if target != dest_resolved and dest_resolved not in target.parents:
        raise ValueError(f"Archive entry escapes destination: {member_name}")
    return target


def extract_zip(archive: Path, dest: Path) -> None:
    dest.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(archive, "r") as zf:
        infos = zf.infolist()
        for info in infos:
            _validate_raw_member_path(info.filename)
        for info in infos:
            target = _safe_target(dest, info.filename)
            if info.is_dir():
                target.mkdir(parents=True, exist_ok=True)
                continue
            target.parent.mkdir(parents=True, exist_ok=True)
            with zf.open(info, "r") as src, target.open("wb") as dst:
                shutil.copyfileobj(src, dst)
            if os.name != "nt":
                unix_mode = info.external_attr >> 16
                if unix_mode & 0o777:
                    os.chmod(target, unix_mode & 0o777)


def find_shared_lib(vendor_dir: Path, plat: str) -> Path | None:
    names = LIB_CANDIDATES[plat]
    for sub in ("lib", "bin", "."):
        for name in names:
            cand = vendor_dir / sub / name
            if cand.is_file():
                return cand
    for name in names:
        for cand in sorted(vendor_dir.rglob(name)):
            if cand.is_file():
                return cand
    return None


def find_include_dir(vendor_dir: Path) -> Path | None:
    direct = vendor_dir / "include" / "webgpu" / "webgpu.h"
    if direct.is_file():
        return vendor_dir / "include"
    for cand in sorted(vendor_dir.rglob("webgpu.h")):
        if cand.is_file() and cand.parent.name == "webgpu":
            return cand.parent.parent
    return None


def ensure_wgpu(repo_root: Path, plat: str, force: bool) -> Path:
    asset_name, expected_sha = ASSETS[plat]
    vendor_dir = repo_root / "vendor" / "wgpu"
    stamp_path = vendor_dir / ".wgpu-stamp.json"

    if not force and stamp_path.is_file():
        try:
            stamp = json.loads(stamp_path.read_text(encoding="utf-8"))
        except (OSError, ValueError):
            stamp = {}
        if (
            stamp.get("version") == WGPU_VERSION
            and stamp.get("platform") == plat
            and stamp.get("sha256") == expected_sha
            and find_shared_lib(vendor_dir, plat) is not None
        ):
            return vendor_dir

    url = f"{RELEASE_BASE}/{asset_name}"
    with tempfile.TemporaryDirectory(prefix="goose_wgpu_") as tmp:
        tmp_archive = Path(tmp) / asset_name
        req = urllib.request.Request(url, headers={"User-Agent": "goose-webgpu-fetch/0.1"})
        with urllib.request.urlopen(req, timeout=180) as resp, tmp_archive.open("wb") as out:
            shutil.copyfileobj(resp, out)

        actual_sha = sha256_file(tmp_archive)
        if actual_sha != expected_sha:
            raise RuntimeError(
                f"SHA-256 mismatch for {asset_name}: expected {expected_sha}, got {actual_sha}"
            )

        if vendor_dir.exists():
            shutil.rmtree(vendor_dir)
        extract_zip(tmp_archive, vendor_dir)

    stamp_data = {
        "version": WGPU_VERSION,
        "platform": plat,
        "asset": asset_name,
        "sha256": expected_sha,
    }
    stamp_path.write_text(json.dumps(stamp_data, indent=2) + "\n", encoding="utf-8")
    return vendor_dir


def verify_struct_layouts(repo_root: Path, include_dir: Path, cc: str) -> int:
    header = (repo_root / "shim" / "wgpu_bridge_internal.h").read_text(encoding="utf-8")
    matches = re.findall(
        r"typedef\s+struct\s*(?:\w+)?\s*\{([^}]*)\}\s*(WGPU\w+)\s*;",
        header,
        flags=re.DOTALL,
    )
    lines = [
        "#include <stddef.h>",
        "#include <stdio.h>",
        '#include "shim/wgpu_bridge_internal.h"',
        "int main(void) {",
    ]
    keys: list[str] = []
    for body, sname in matches:
        lines.append(f'    printf("{sname}.__sizeof__ %zu\\n", sizeof({sname}));')
        keys.append(f"{sname}.__sizeof__")
        for raw_line in body.splitlines():
            clean = raw_line.split("//", 1)[0].strip()
            if not clean or not clean.endswith(";"):
                continue
            m = re.search(r"(\w+)\s*;$", clean)
            if m:
                fname = m.group(1)
                lines.append(
                    f'    printf("{sname}.{fname} %zu\\n", offsetof({sname}, {fname}));'
                )
                keys.append(f"{sname}.{fname}")
    lines.append("    return 0;\n}")

    exe_ext = ".exe" if os.name == "nt" else ""
    with tempfile.TemporaryDirectory(prefix="goose_wgpu_abi_") as tmp:
        src = Path(tmp) / "layout_check.c"
        src.write_text("\n".join(lines) + "\n", encoding="utf-8")
        mirror_bin = Path(tmp) / f"mirror{exe_ext}"
        sdk_bin = Path(tmp) / f"sdk{exe_ext}"
        for extra, out_bin in (([], mirror_bin), (["-DGOOSE_WGPU_ABI_CHECK", f"-I{include_dir}"], sdk_bin)):
            res = subprocess.run(
                [cc, "-std=c11", "-Wall", "-Wextra", "-Werror", f"-I{repo_root}", *extra, str(src), "-o", str(out_bin)],
                cwd=str(repo_root),
                check=False,
            )
            if res.returncode != 0:
                return res.returncode

        mirror_out = dict(
            line.split() for line in subprocess.check_output([str(mirror_bin)], text=True).splitlines()
        )
        sdk_out = dict(
            line.split() for line in subprocess.check_output([str(sdk_bin)], text=True).splitlines()
        )
        mismatches = [
            f"{k}: mirror={mirror_out.get(k)} sdk={sdk_out.get(k)}"
            for k in keys
            if mirror_out.get(k) != sdk_out.get(k)
        ]
        if mismatches:
            for item in mismatches:
                print(f"ABI layout mismatch: {item}", file=sys.stderr)
            return 1
    print(f"ABI layout check OK: {len(matches)} structs ({len(keys)} sizes/offsets) match SDK")
    return 0


def verify_abi(repo_root: Path, vendor_dir: Path) -> int:
    include_dir = find_include_dir(vendor_dir)
    if include_dir is None:
        print(f"error: webgpu/webgpu.h not found under {vendor_dir}", file=sys.stderr)
        return 1
    shims = [
        repo_root / "shim" / "wgpu_bridge.c",
        repo_root / "shim" / "wgpu_pipelines.c",
        repo_root / "shim" / "wgpu_commands.c",
    ]
    cc = os.environ.get("CC") or os.environ.get("GOOSE_CC") or "gcc"
    for shim in shims:
        if not shim.is_file():
            print(f"error: {shim} does not exist", file=sys.stderr)
            return 1
        cmd = [
            cc,
            "-std=c11",
            "-Wall",
            "-Wextra",
            "-Werror",
            "-fsyntax-only",
            "-DGOOSE_WGPU_ABI_CHECK",
            f"-I{include_dir}",
            str(shim),
        ]
        res = subprocess.run(cmd, cwd=str(repo_root), check=False)
        if res.returncode != 0:
            return res.returncode
        print(
            f"ABI check OK: {shim.relative_to(repo_root)} matches {include_dir / 'webgpu' / 'wgpu.h'}"
        )
    return verify_struct_layouts(repo_root, include_dir, cc)


def main() -> int:
    ap = argparse.ArgumentParser(
        description="Fetch wgpu-native v29.0.1.1 shared SDK and verify bridge ABI."
    )
    ap.add_argument(
        "--platform",
        choices=("windows-x64", "linux-x64", "macos-arm64", "macos-x64"),
        default=detect_platform(),
    )
    ap.add_argument("--force", action="store_true", help="Re-download and re-extract vendor/wgpu/")
    ap.add_argument("--print-lib", action="store_true", help="Print resolved shared library path")
    ap.add_argument(
        "--wgpu-dir",
        type=Path,
        default=None,
        help="Use an existing local wgpu-native SDK directory instead of downloading",
    )
    ap.add_argument(
        "--verify-abi",
        action="store_true",
        help="Compile-check shim/*.c against webgpu/webgpu.h and webgpu/wgpu.h",
    )
    args = ap.parse_args()

    repo_root = Path(__file__).resolve().parent.parent
    if args.wgpu_dir is not None:
        vendor_dir = args.wgpu_dir.resolve()
    else:
        vendor_dir = ensure_wgpu(repo_root, args.platform, args.force)

    if args.verify_abi:
        return verify_abi(repo_root, vendor_dir)

    lib_path = find_shared_lib(vendor_dir, args.platform)
    if lib_path is None:
        print(f"error: shared library not found in {vendor_dir}", file=sys.stderr)
        return 1

    if args.print_lib:
        print(lib_path)
    else:
        print(f"wgpu-native {WGPU_VERSION} ready at {vendor_dir} ({lib_path.name})")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
