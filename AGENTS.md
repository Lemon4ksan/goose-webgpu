# Agent instructions for goose-webgpu

Architecture and workflow rules for working in `goose-webgpu`.

## Module map

- [`webgpu.goose`](webgpu.goose) and [`webgpu.build`](webgpu.build): package entry (`namespace webgpu`) and C11 sidecar build compiling all 3 shims with `-std=c11 -Wall -Wextra -Werror` (`-mstackrealign` in `c_flags_cc_windows` only).
- [`wgpu/constants.goose`](wgpu/constants.goose): generated WebGPU enums, 64-bit bitflags, and sentinels (`tools/gen_constants.py`).
- [`wgpu/types.goose`](wgpu/types.goose): `WgpuError`, 20 typed generational handles, C-ABI POD descriptors, and layout/attachment builders.
- [`wgpu/device.goose`](wgpu/device.goose): dynamic lifecycle (`init`/`shutdown`), instance, adapter info/limits, device, error scopes, uncaptured error polling, and native surfaces (HWND, MetalLayer, Xlib, Wayland).
- [`wgpu/resources.goose`](wgpu/resources.goose): buffers, mapped writes, synchronous readback (`buffer_read_sync`), queue writes/submit, textures, views, samplers, and 256-byte row-aligned `read_texture_rgba_sync`.
- [`wgpu/pipelines.goose`](wgpu/pipelines.goose): WGSL shader modules, bind group layouts, pipeline layouts, bind groups, compute/render pipelines, and query sets.
- [`wgpu/commands.goose`](wgpu/commands.goose): command encoders, copies, clear, query resolve, compute passes, and render passes.
- [`shim/wgpu_bridge_internal.h`](shim/wgpu_bridge_internal.h) and `shim/*.c` (`wgpu_bridge.c`, `wgpu_pipelines.c`, `wgpu_commands.c`): zero-SDK C11 ABI mirror for `wgpu-native v29.0.1.1`, 4096-slot generational handle table, 92 dynamically loaded symbols, and static ABI/layout verification (`-DGOOSE_WGPU_ABI_CHECK`).
- [`tools/`](tools/): `fetch_wgpu.py` (SHA-256 verified downloader + ABI/layout verifier), `gen_constants.py`, `licensing.py`.
- [`tests/`](tests/): `webgpu_compute_test.goose` and `webgpu_render_test.goose`.
- [`examples/compute_demo.goose`](examples/compute_demo.goose): standalone WGSL compute demo.

## Key invariants

1. Keep `shim/*.c` warning-free under `-std=c11 -O2 -Wall -Wextra -Werror` on GCC and Clang with zero external WebGPU headers, and verify both function signatures and all 66 mirrored struct layouts via `python tools/fetch_wgpu.py --verify-abi`.
2. Never call `FreeLibrary` / `dlclose` on a loaded `wgpu_native` library during `goose_wgpu_shutdown()`; unloading the Rust `cdylib` and GPU driver ICD hooks causes teardown crashes on process exit.
3. Validate every handle against its expected `GW_KIND_*` and generation before dereferencing, and reject embedded NUL bytes in library paths and slice overflows before calling into `wgpu_native`.
4. Never edit `wgpu/constants.goose` manually; update `tools/gen_constants.py` and regenerate.
5. Keep `goose-lit sloc . --smells --include-tests` at 0 smells, `goose-lit crap . --threshold 25.0` at 0 panic hazards, `ruff check tools/` clean, and Apache-2.0 SPDX headers on all source files (`python tools/licensing.py --check`).
6. Keep `-mstackrealign` in `c_flags_cc_windows` only (never `c_flags_cc`) so macOS ARM64 Clang compiles cleanly.

## Verification commands

```bash
just license-check
just lint
just fmt-check
just gen-constants-check
just verify-abi
just shims
just check
just sloc
just crap
just example
just test
```
