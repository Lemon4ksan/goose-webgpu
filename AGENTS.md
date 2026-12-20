# Agent instructions for goose-webgpu

Architecture and workflow rules for working in `goose-webgpu`.

## Module map

- [`webgpu.goose`](webgpu.goose) and [`webgpu.build`](webgpu.build): package entry (`namespace webgpu`) and C11 sidecar build compiling all 3 shims with `-std=c11 -Wall -Wextra -Werror` (`-mstackrealign` in `c_flags_cc_windows` only); `exclude = ["vendor", "tools", "tests", "examples", "scratch"]`.
- [`wgpu/constants.goose`](wgpu/constants.goose): generated WebGPU enums, 64-bit bitflags, and sentinels (`tools/gen_constants.py`).
- [`wgpu/types.goose`](wgpu/types.goose): `WgpuError`, 20 typed generational handles, C-ABI POD descriptors, and layout/attachment builders.
- [`wgpu/device.goose`](wgpu/device.goose): dynamic lifecycle (`init`/`shutdown`), instance, adapter info/limits, device, error scopes, uncaptured error polling, and native surfaces (HWND, MetalLayer, Xlib, Wayland).
- [`wgpu/resources.goose`](wgpu/resources.goose): buffers, mapped writes, synchronous readback (`buffer_read_sync`), queue writes/submit, textures, views, samplers, and 256-byte row-aligned `read_texture_rgba_sync`.
- [`wgpu/pipelines.goose`](wgpu/pipelines.goose): WGSL shader modules, bind group layouts, pipeline layouts, bind groups, compute/render pipelines, and query sets.
- [`wgpu/commands.goose`](wgpu/commands.goose): command encoders, copies, clear, query resolve, compute passes, and render passes.
- [`shim/wgpu_bridge_internal.h`](shim/wgpu_bridge_internal.h) and `shim/*.c` (`wgpu_bridge.c`, `wgpu_pipelines.c`, `wgpu_commands.c`): zero-SDK C11 ABI mirror for `wgpu-native v29.0.1.1`, 4096-slot generational handle table, 92 dynamically loaded symbols, and static ABI/layout verification (`-DGOOSE_WGPU_ABI_CHECK`).
- [`tools/`](tools/): `fetch_wgpu.py` (SHA-256 verified downloader + ABI/layout verifier), `gen_constants.py`, `licensing.py`, `logbook.py`.
- [`docs/architecture.md`](docs/architecture.md) and [`docs/internals.md`](docs/internals.md): NO-SLICE rationale, known risks, and generated logbook index.
- [`tests/`](tests/): `webgpu_compute_test.goose` and `webgpu_render_test.goose`.
- [`examples/compute_demo.goose`](examples/compute_demo.goose): standalone WGSL compute demo.

No parallel vertical slice exists here: the repo is a thin 1:1 FFI wrapper over `wgpu-native v29.0.1.1` with zero Goose globals and async callbacks already collapsed via stack-local request structs and `wgpuDevicePoll`.

## Key invariants

1. Keep `shim/*.c` warning-free under `-std=c11 -O2 -Wall -Wextra -Werror` on GCC and Clang with zero external WebGPU headers, and verify both function signatures and all 66 mirrored struct layouts via `python tools/fetch_wgpu.py --verify-abi`.
2. Never call `FreeLibrary` / `dlclose` on a loaded `wgpu_native` library during `goose_wgpu_shutdown()`; unloading the Rust `cdylib` and GPU driver ICD hooks causes teardown crashes on process exit.
3. Validate every handle against its expected `GW_KIND_*` and generation before dereferencing, and reject embedded NUL bytes in library paths and slice overflows before calling into `wgpu_native`.
4. Never edit `wgpu/constants.goose` manually; update `tools/gen_constants.py` and regenerate.
5. Keep `goose-lit sloc . --smells --include-tests` at 0 smells, `goose-lit crap . --threshold 25.0` at 0 panic hazards, `ruff check tools/` clean, `python tools/logbook.py --check` clean, and Apache-2.0 SPDX headers on all source files (`python tools/licensing.py --check`).
6. Keep `-mstackrealign` in `c_flags_cc_windows` only (never `c_flags_cc`) so macOS ARM64 Clang compiles cleanly.

## Logbook annotation contract

- Tags in `.goose`/`.c`/`.h`: `// Defense(<class>):`, `// Invariant(<ref>):`, `// Quirk(<peer/OS>):` with reason >= 15 chars and `Cost:` (or `Without this:`/`If removed:`/`Removing:`) clause >= 15 chars.
- ASCII diagrams must start in lines 1-80 using titled `// === <title> ===` fences.
- No Go-style `if/else` narration, no AI buzzwords, no `TODO`/`FIXME`/`HACK`/`XXX`.
- After editing annotations, run `just logbook` and verify `just logbook-check`.

## Known traps and latent risks

- **Temporary handle vectors**: `queue_submit` (`wgpu/resources.goose:181`) and `create_pipeline_layout` (`wgpu/pipelines.goose:114`) allocate temporary `u32[>..]` vectors per call.
- **Single-threaded C global**: `g_wgpu` (`shim/wgpu_bridge.c:13`) holds the API table, 4,096 handle slots, and 64-entry error ring without mutex protection.
- **No-op device-lost callback**: `gw_on_device_lost` (`shim/wgpu_bridge.c:978`) drops reason and message instead of pushing into `err_ring`.
- **Pre-commit scope**: `.githooks/pre-commit` typechecks `webgpu.goose`, `tests/*.goose`, and `examples/*.goose`; new top-level dirs are not typechecked by the hook.
- **Test skips**: `tests/webgpu_compute_test.goose` and `tests/webgpu_render_test.goose` call `lit::skip(...)` when `wgpu-native` or a compatible adapter is absent.
- **Temp shim objects**: `just shims` uses `mktemp -d` / GUID temp dir; override with `SHIM_TMPDIR` if inspecting `.o` files.
- **No `sloc` baseline file**: `.litconfig` does not pin `.lit/sloc-baseline`.

## Agent rules

- Do not rename existing public APIs without explicit user approval.
- Do not delete existing test files until consolidated replacement suites pass.
- Do not silence or hide `SKIP`s; report missing runtime deps explicitly.
- Do not modify unrelated files or silently fix out-of-scope latent bugs; flag them.
- For heavy builds/tests, offload via `laptop-run` after checking `laptop-run --status` (`-j 4` max on shared runs; `-j 2` if other Goose PIDs are active).

## Verification commands

```bash
just license-check
just logbook-check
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
