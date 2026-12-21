# goose-webgpu

<p>
  <a href="https://github.com/Lemon4ksan/goose-webgpu/actions/workflows/ci.yml"><img src="https://img.shields.io/github/actions/workflow/status/Lemon4ksan/goose-webgpu/ci.yml?branch=main&style=flat-square" alt="CI"></a>
  <a href="https://github.com/Lemon4ksan/goose-webgpu/releases"><img src="https://img.shields.io/github/v/release/Lemon4ksan/goose-webgpu?style=flat-square" alt="Release"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-Apache%202.0-lightgrey.svg?style=flat-square" alt="License"></a>
  <a href="https://github.com/aardappel/goose"><img src="https://img.shields.io/badge/goose-v2026.5+-1f2328.svg?style=flat-square" alt="Goose"></a>
</p>

Standalone [Goose](https://github.com/aardappel/goose) bindings for WebGPU backed dynamically by [`gfx-rs/wgpu-native`](https://github.com/gfx-rs/wgpu-native) (`v29.0.1.1`) over D3D12, Metal, Vulkan, and software fallback adapters, with zero link-time SDK headers. For WebGL 1.0/2.0, see [`goose-webgl`](https://github.com/Lemon4ksan/goose-webgl).

## Quick start

```bash
python tools/fetch_wgpu.py   # SHA-256 verified wgpu-native v29.0.1.1
just example                 # WGSL compute shader demo
just test                    # compute, render, readback, and error-scope tests
```

Import as a package:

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

## Capabilities

- Zero link-time headers: C11 shims (`shim/*.c`) mirror 92 symbols and 66 structs (410 size/offset checks verified against `webgpu.h` and `wgpu.h`).
- Generational typed `u32` handles for `Instance`, `Adapter`, `Device`, `Queue`, `Surface`, `Buffer`, `Texture`, `ShaderModule`, pipelines, encoders, passes, and `QuerySet`.
- Synchronous helpers (`buffer_read_sync`, `read_texture_rgba_sync`) handling async mapping, polling, staging, and 256-byte `bytesPerRow` alignment.
- Native surfaces: Windows HWND, macOS `CAMetalLayer`, Linux Xlib, and Wayland.
- Library lookup order: explicit `lib_path`, `WGPU_LIB_PATH`, executable dir, `vendor/wgpu/`, then OS search path.

## Module layout

- `webgpu.goose`, `webgpu.build`: entry (`namespace webgpu`) and C11 sidecar config.
- `wgpu/`: `constants.goose` (generated from headers), `types.goose`, `device.goose`, `resources.goose`, `pipelines.goose`, `commands.goose`.
- `shim/`: dynamic C11 bridges (`wgpu_bridge*.c`, `wgpu_pipelines.c`, `wgpu_commands.c`).
- `tools/`: `fetch_wgpu.py`, `gen_constants.py`, `licensing.py`.
- `examples/compute_demo.goose` and `tests/`.

## Verification

```bash
just license-check
just lint
just fmt-check
just gen-constants-check
just verify-abi
just shims
just check
just test
```

## License

Apache License 2.0. See [LICENSE](LICENSE) and [NOTICE](NOTICE).
