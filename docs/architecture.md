# Architecture

`goose-webgpu` is a thin FFI wrapper over `wgpu-native v29.0.1.1`. Goose modules
(`wgpu/*.goose`) expose typed handles and descriptors with zero module globals;
C11 shims (`shim/*.c`) load `wgpu_native` dynamically, manage a 4,096-slot
generational handle table (`g_wgpu`), and mirror the ABI verified statically by
`-DGOOSE_WGPU_ABI_CHECK` (`python tools/fetch_wgpu.py --verify-abi`).

## Why no parallel slice was added

The repo is a thin 1:1 mirror of `wgpu-native` (~1,603 handwritten Goose SLOC
excluding generated constants), with zero Goose globals and async callbacks
(`gw_on_request_adapter`, `gw_on_request_device`, `gw_on_buffer_map`,
`gw_on_pop_error_scope`) already collapsed synchronously via stack-local request
structs and `wgpuDevicePoll`. A parallel slice would duplicate the WebGPU API
surface without removing hidden state or I/O.

## Known structural notes

- **Temporary handle vectors**: `queue_submit` (`wgpu/resources.goose`) and
  `create_pipeline_layout` (`wgpu/pipelines.goose`) allocate temporary
  `u32[>..]` vectors to unpack typed handle slices before crossing into C11.
- **Single-threaded C state**: `g_wgpu` in `shim/wgpu_bridge.c` holds the API
  table, handle slots, and 64-entry error ring without mutex protection.
- **Silent device-lost callback**: `gw_on_device_lost` in `shim/wgpu_bridge.c`
  is currently a no-op and does not push diagnostics into `err_ring`.
- **Test skips**: `tests/webgpu_compute_test.goose` and
  `tests/webgpu_render_test.goose` call `lit::skip(...)` when `wgpu-native` or a
  compatible adapter is unavailable.

## Source logbook

Generated invariant, defense, and quirk annotations live in
[internals.md](internals.md) and are validated via `python tools/logbook.py --check`.
