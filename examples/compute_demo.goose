// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 Lemon4ksan

// Standalone WebGPU WGSL compute shader demonstration for goose-webgpu.
import std;
import webgpu from "..";

fn put_u32_le(dst: u8[:], off: i64, v: u32) {
    dst[off] = (v & 0xFF) as u8;
    dst[off + 1] = ((v >> 8) & 0xFF) as u8;
    dst[off + 2] = ((v >> 16) & 0xFF) as u8;
    dst[off + 3] = ((v >> 24) & 0xFF) as u8;
}

fn get_u32_le(src: const u8[:], off: i64) -> u32 {
    let b0: u32 = src[off];
    let b1: u32 = src[off + 1];
    let b2: u32 = src[off + 2];
    let b3: u32 = src[off + 3];
    return b0 | (b1 << 8) | (b2 << 16) | (b3 << 24);
}

fn main() {
    let ierr = webgpu::init();
    guard ierr == webgpu::WgpuError.Ok else {
        print("wgpu-native unavailable (run: python tools/fetch_wgpu.py)");
        return;
    }
    defer webgpu::shutdown();

    var inst, e_inst = webgpu::create_instance();
    assert(e_inst == webgpu::WgpuError.Ok);
    defer webgpu::release_instance(inst);

    var adapter, e_ad = webgpu::request_adapter(inst, webgpu::POWER_PREFERENCE_HIGH_PERFORMANCE, false);
    if e_ad != webgpu::WgpuError.Ok {
        adapter, e_ad = webgpu::request_adapter(inst, webgpu::POWER_PREFERENCE_LOW_POWER, true);
    }
    assert(e_ad == webgpu::WgpuError.Ok);
    defer webgpu::release_adapter(adapter);

    var meta = webgpu::AdapterMeta { .. };
    var name_buf:   u8[128] = [0; 128];
    var vendor_buf: u8[128] = [0; 128];
    var driver_buf: u8[128] = [0; 128];
    let n_len, _, _, e_info = webgpu::adapter_info(
        adapter,
        meta,
        name_buf[..],
        vendor_buf[..],
        driver_buf[..],
    );
    assert(e_info == webgpu::WgpuError.Ok);
    print(
        "backend=",
        webgpu::backend_name(meta.backend_type),
        " type=",
        webgpu::adapter_type_name(meta.adapter_type),
        " adapter=",
        name_buf[..n_len],
    );

    var dev, queue, e_dev = webgpu::request_device(adapter, "compute-demo");
    assert(e_dev == webgpu::WgpuError.Ok);
    defer webgpu::release_queue(queue);
    defer webgpu::release_device(dev);

    let wgsl = "@group(0) @binding(0) var<storage, read_write> data: array<u32>;\n@compute @workgroup_size(4)\nfn main(@builtin(global_invocation_id) id: vec3<u32>) {\n    let i = id.x;\n    if (i < arrayLength(&data)) {\n        data[i] = data[i] * data[i] + 1u;\n    }\n}\n";
    var sh, e_sh = webgpu::create_shader_module_wgsl(dev, wgsl, "demo-wgsl");
    assert(e_sh == webgpu::WgpuError.Ok);
    defer webgpu::release_shader_module(sh);

    let bgl_entries: webgpu::BindGroupLayoutEntry[1] = [
        webgpu::bgl_buffer_entry(0, webgpu::SHADER_STAGE_COMPUTE, webgpu::BUFFER_BINDING_TYPE_STORAGE),
    ];
    var bgl, e_bgl = webgpu::create_bind_group_layout(dev, bgl_entries[..]);
    assert(e_bgl == webgpu::WgpuError.Ok);
    defer webgpu::release_bind_group_layout(bgl);

    let bgls: webgpu::BindGroupLayout[1] = [bgl];
    var pl, e_pl = webgpu::create_pipeline_layout(dev, bgls[..]);
    assert(e_pl == webgpu::WgpuError.Ok);
    defer webgpu::release_pipeline_layout(pl);

    var pipe, e_pipe = webgpu::create_compute_pipeline(dev, sh, "main", pl);
    assert(e_pipe == webgpu::WgpuError.Ok);
    defer webgpu::release_compute_pipeline(pipe);

    let byte_sz: u64 = 16;
    var sbuf, e_sb = webgpu::create_buffer(
        dev,
        byte_sz,
        webgpu::BUFFER_USAGE_STORAGE | webgpu::BUFFER_USAGE_COPY_SRC | webgpu::BUFFER_USAGE_COPY_DST,
    );
    assert(e_sb == webgpu::WgpuError.Ok);
    defer webgpu::release_buffer(sbuf);

    var rbuf, e_rb = webgpu::create_buffer(
        dev,
        byte_sz,
        webgpu::BUFFER_USAGE_COPY_DST | webgpu::BUFFER_USAGE_MAP_READ,
    );
    assert(e_rb == webgpu::WgpuError.Ok);
    defer webgpu::release_buffer(rbuf);

    var input: u8[16] = [0; 16];
    put_u32_le(input[..], 0, 2);
    put_u32_le(input[..], 4, 4);
    put_u32_le(input[..], 8, 6);
    put_u32_le(input[..], 12, 8);
    assert(webgpu::queue_write_buffer(queue, sbuf, 0, input[..]) == webgpu::WgpuError.Ok);

    let bg_entries: webgpu::BindGroupEntry[1] = [webgpu::bg_buffer_entry(0, sbuf, 0, byte_sz)];
    var bg, e_bg = webgpu::create_bind_group(dev, bgl, bg_entries[..]);
    assert(e_bg == webgpu::WgpuError.Ok);
    defer webgpu::release_bind_group(bg);

    var enc, _ = webgpu::create_command_encoder(dev);
    defer webgpu::release_command_encoder(enc);
    var pass, _ = webgpu::begin_compute_pass(enc);
    assert(webgpu::compute_pass_set_pipeline(pass, pipe) == webgpu::WgpuError.Ok);
    assert(webgpu::compute_pass_set_bind_group(pass, 0, bg) == webgpu::WgpuError.Ok);
    assert(webgpu::compute_pass_dispatch(pass, 1, 1, 1) == webgpu::WgpuError.Ok);
    assert(webgpu::compute_pass_end(pass) == webgpu::WgpuError.Ok);
    assert(webgpu::copy_buffer_to_buffer(enc, sbuf, 0, rbuf, 0, byte_sz) == webgpu::WgpuError.Ok);

    var cmd, _ = webgpu::finish_command_encoder(enc);
    defer webgpu::release_command_buffer(cmd);
    assert(webgpu::queue_submit_one(queue, cmd) == webgpu::WgpuError.Ok);

    var out: u8[16] = [0; 16];
    assert(webgpu::buffer_read_sync(dev, rbuf, 0, out[..]) == webgpu::WgpuError.Ok);
    print(
        "compute(x^2+1): ",
        get_u32_le(out[..], 0),
        ", ",
        get_u32_le(out[..], 4),
        ", ",
        get_u32_le(out[..], 8),
        ", ",
        get_u32_le(out[..], 12),
    );
}
