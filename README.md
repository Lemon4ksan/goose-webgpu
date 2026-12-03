# goose-webgpu

Standalone [Goose](https://github.com/aardappel/goose) bindings for WebGPU backed dynamically by [gfx-rs/wgpu-native](https://github.com/gfx-rs/wgpu-native) (`v29.0.1.1`).

`goose-webgpu` compiles with zero external WebGPU SDK headers at build time and loads `wgpu_native` (`wgpu_native.dll` / `libwgpu_native.so` / `libwgpu_native.dylib`) dynamically at runtime via `LoadLibraryW` / `dlopen`. It exposes GPU compute shaders, 2D/3D render pipelines, WGSL shader compilation, bind groups, buffers, textures, samplers, query sets, error scopes, native window surfaces, and 256-byte row-aligned offscreen RGBA8 readback over D3D12, Metal, Vulkan, and software fallback adapters.

## Features

- Zero link-time SDK headers: C11 bridge shims (`shim/*.c`) mirror the `wgpu-native v29.0.1.1` ABI with 92 dynamically resolved symbols and static ABI + 66-struct (410 size/offset) verification against `webgpu.h` and `wgpu.h`.
- Generational handle table: all native `WGPU*` objects are held behind typed, generation-checked `u32` handles (`Instance`, `Adapter`, `Device`, `Queue`, `Surface`, `Buffer`, `Texture`, `TextureView`, `Sampler`, `ShaderModule`, `BindGroupLayout`, `PipelineLayout`, `BindGroup`, `ComputePipeline`, `RenderPipeline`, `CommandEncoder`, `ComputePass`, `RenderPass`, `CommandBuffer`, `QuerySet`) with fail-closed validation and double-release protection.
- Complete WebGPU constants: [`wgpu/constants.goose`](wgpu/constants.goose) is generated directly from `webgpu.h` and `wgpu.h` via [`tools/gen_constants.py`](tools/gen_constants.py).
- Synchronous compute and readback helpers: `buffer_read_sync` and `read_texture_rgba_sync` handle async mapping, device polling, staging buffers, and 256-byte `bytesPerRow` alignment stripping.
- Native surfaces: Windows HWND (`create_surface_windows_hwnd`), macOS `CAMetalLayer` (`create_surface_metal_layer`), Linux Xlib (`create_surface_xlib`), and Linux Wayland (`create_surface_wayland`).

## Quick start

1. Fetch the pinned `wgpu-native v29.0.1.1` shared library and headers (SHA-256 verified):

```bash
python tools/fetch_wgpu.py
```

2. Build and run the WGSL compute shader example:

```bash
just example
```

3. Run all native LIT verification suites (compute shaders, buffer mapping/copy/clear, validation error scopes, offscreen WGSL triangle rasterization, 256-byte row-aligned RGBA8 readback, textures, samplers, and bind groups):

```bash
just test
```

## Using as a package

Import `webgpu` in any Goose project:

```goose
import webgpu from "github.com/Lemon4ksan/goose-webgpu@v0.1.0";

fn main() {
    assert(webgpu::init() == webgpu::WgpuError.Ok);
    defer webgpu::shutdown();

    var inst, err = webgpu::create_instance();
    assert(err == webgpu::WgpuError.Ok);
    defer webgpu::release_instance(inst);
}
```

### Runtime library discovery

`webgpu::init(lib_path = "")` searches for `wgpu_native` in this order:

1. Explicit `lib_path` argument (if non-empty; rejects embedded NUL bytes).
2. `WGPU_LIB_PATH` environment variable.
3. Executable directory (`wgpu_native.dll`, `libwgpu_native.so`, `libwgpu_native.dylib`).
4. `vendor/wgpu/lib/`, `vendor/wgpu/bin/`, `vendor/wgpu/`, `../vendor/wgpu/lib/`.
5. Standard OS shared library search path.

## Module layout

- [`webgpu.goose`](webgpu.goose) and [`webgpu.build`](webgpu.build): package entry (`namespace webgpu`) and C11 sidecar build configuration.
- [`wgpu/constants.goose`](wgpu/constants.goose): generated WebGPU enums, 64-bit bitflags, and sentinels.
- [`wgpu/types.goose`](wgpu/types.goose): `WgpuError`, typed handles, POD descriptors, and bind group / attachment builders.
- [`wgpu/device.goose`](wgpu/device.goose): `init`/`shutdown`, instance, adapter info and limits, device, error scopes, and native surfaces.
- [`wgpu/resources.goose`](wgpu/resources.goose): buffers, mapped writes, synchronous readback, queues, textures, views, samplers, and `read_texture_rgba_sync`.
- [`wgpu/pipelines.goose`](wgpu/pipelines.goose): WGSL shader modules, bind group layouts, pipeline layouts, bind groups, compute/render pipelines, and query sets.
- [`wgpu/commands.goose`](wgpu/commands.goose): command encoders, copies, clear, query resolve, compute passes, and render passes.
- [`shim/`](shim/): zero-SDK C11 bridge (`wgpu_bridge_internal.h`, `wgpu_bridge.c`, `wgpu_pipelines.c`, `wgpu_commands.c`).
- [`tools/`](tools/): `fetch_wgpu.py` (SHA-256 fetcher + ABI and struct-layout verifier), `gen_constants.py` (constant generator), `licensing.py` (Apache-2.0 SPDX checker).
- [`tests/`](tests/): `webgpu_compute_test.goose` and `webgpu_render_test.goose`.
- [`examples/compute_demo.goose`](examples/compute_demo.goose): standalone WGSL `x^2 + 1` compute shader demo.

## Verification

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

## License

`goose-webgpu` is licensed under the Apache License, Version 2.0. See
[LICENSE](LICENSE) and [NOTICE](NOTICE) for details.
