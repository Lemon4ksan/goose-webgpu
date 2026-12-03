// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 Lemon4ksan

// Verification suite for goose-webgpu lifecycle, adapter/device introspection,
// WGSL GPU compute shader execution, buffer mapping/copy/clear, error scopes,
// and fail-closed handle hardening.
//
// RUN: goose build -o %t.exe %s
// RUN: %t.exe
import std;
import webgpu from "..";
import lit from "github.com/Lemon4ksan/goose-lit@v0.1.0";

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

fn acquire_adapter(inst: webgpu::Instance) -> webgpu::Adapter, webgpu::WgpuError {
    let ad, err = webgpu::request_adapter(inst, webgpu::POWER_PREFERENCE_HIGH_PERFORMANCE, false);
    if err == webgpu::WgpuError.Ok {
        return ad, err;
    }
    return webgpu::request_adapter(inst, webgpu::POWER_PREFERENCE_LOW_POWER, true);
}

fn test_uninitialized_and_invalid_paths(t: lit::T&) {
    t.assert_false(webgpu::is_available(), "not available before init");
    let _, e_inst = webgpu::create_instance();
    t.assert_true(e_inst == webgpu::WgpuError.NotInit, "create_instance before init -> NotInit");

    let e_miss = webgpu::init("definitely_missing_wgpu_native_library_999.dll");
    t.assert_true(e_miss == webgpu::WgpuError.Unavailable, "missing explicit library -> Unavailable");

    var nul_path: u8[..16] = [];
    nul_path.append("wgpu");
    nul_path.push(0);
    nul_path.append(".dll");
    let e_nul = webgpu::init(nul_path[..]);
    t.assert_true(e_nul == webgpu::WgpuError.InvalidArg, "embedded NUL path -> InvalidArg");
}

fn test_compute_shader_and_error_scopes(t: lit::T&) {
    let ierr = webgpu::init();
    if ierr == webgpu::WgpuError.Unavailable {
        lit::skip(t, "wgpu-native shared library not present; live GPU compute check skipped");
        return;
    }
    t.assert_true(ierr == webgpu::WgpuError.Ok, "webgpu::init ok");
    defer webgpu::shutdown();

    t.assert_true(webgpu::is_available(), "is_available is true");
    t.assert_true(webgpu::version() != 0, "wgpuGetVersion non-zero");

    var inst, e_inst = webgpu::create_instance();
    t.assert_true(e_inst == webgpu::WgpuError.Ok, "create_instance ok");
    defer webgpu::release_instance(inst);

    var adapter, e_ad = acquire_adapter(inst);
    if e_ad != webgpu::WgpuError.Ok {
        lit::skip(t, "no hardware or software WebGPU adapter available on this host");
        return;
    }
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
    t.assert_true(e_info == webgpu::WgpuError.Ok, "adapter_info ok");
    t.assert_true(meta.backend_type != webgpu::BACKEND_TYPE_UNDEFINED, "adapter has valid backend");
    t.assert_true(n_len >= 0, "adapter name length valid");

    var lim = webgpu::Limits { .. };
    t.assert_true(webgpu::adapter_limits(adapter, lim) == webgpu::WgpuError.Ok, "adapter_limits ok");
    t.assert_true(lim.max_buffer_size >= 65536 && lim.max_texture_dimension_2d >= 2048, "limits sane");

    var dev, queue, e_dev = webgpu::request_device(adapter, "compute-test-device");
    t.assert_true(e_dev == webgpu::WgpuError.Ok, "request_device ok");
    defer webgpu::release_queue(queue);
    defer webgpu::release_device(dev);

    var dlim = webgpu::Limits { .. };
    t.assert_true(webgpu::device_limits(dev, dlim) == webgpu::WgpuError.Ok, "device_limits ok");
    t.assert_true(dlim.max_compute_invocations_per_workgroup >= 64, "compute invocations >= 64");

    // WGSL compute shader: data[i] = data[i] * data[i] + 1u
    let wgsl = "@group(0) @binding(0) var<storage, read_write> data: array<u32>;\n@compute @workgroup_size(4)\nfn main(@builtin(global_invocation_id) id: vec3<u32>) {\n    let i = id.x;\n    if (i < arrayLength(&data)) {\n        data[i] = data[i] * data[i] + 1u;\n    }\n}\n";
    var shader, e_sh = webgpu::create_shader_module_wgsl(dev, wgsl, "square_plus_one");
    t.assert_true(e_sh == webgpu::WgpuError.Ok, "create_shader_module_wgsl ok");
    defer webgpu::release_shader_module(shader);

    let bgl_entries: webgpu::BindGroupLayoutEntry[1] = [
        webgpu::bgl_buffer_entry(0, webgpu::SHADER_STAGE_COMPUTE, webgpu::BUFFER_BINDING_TYPE_STORAGE),
    ];
    var bgl, e_bgl = webgpu::create_bind_group_layout(dev, bgl_entries[..], "compute-bgl");
    t.assert_true(e_bgl == webgpu::WgpuError.Ok, "create_bind_group_layout ok");
    defer webgpu::release_bind_group_layout(bgl);

    let bgls: webgpu::BindGroupLayout[1] = [bgl];
    var pl, e_pl = webgpu::create_pipeline_layout(dev, bgls[..], "compute-pl");
    t.assert_true(e_pl == webgpu::WgpuError.Ok, "create_pipeline_layout ok");
    defer webgpu::release_pipeline_layout(pl);

    var pipe, e_pipe = webgpu::create_compute_pipeline(dev, shader, "main", pl, "compute-pipe");
    t.assert_true(e_pipe == webgpu::WgpuError.Ok, "create_compute_pipeline ok");
    defer webgpu::release_compute_pipeline(pipe);

    // Storage buffer initialized via mapped_at_creation
    let n_elems: u64 = 8;
    let byte_sz: u64 = n_elems * 4;
    let storage_usage = webgpu::BUFFER_USAGE_STORAGE
        | webgpu::BUFFER_USAGE_COPY_SRC
        | webgpu::BUFFER_USAGE_COPY_DST;
    var storage_buf, e_sb = webgpu::create_buffer(dev, byte_sz, storage_usage, true, "storage");
    t.assert_true(e_sb == webgpu::WgpuError.Ok, "create storage buffer ok");
    defer webgpu::release_buffer(storage_buf);
    t.assert_eq(webgpu::buffer_size(storage_buf), byte_sz, "buffer_size matches 32");

    var init_bytes: u8[32] = [0; 32];
    for i in 0..8 {
        put_u32_le(init_bytes[..], i * 4, (i + 1) as u32);
    }
    t.assert_true(
        webgpu::buffer_write_mapped(storage_buf, 0, init_bytes[..]) == webgpu::WgpuError.Ok,
        "buffer_write_mapped ok",
    );
    t.assert_true(webgpu::buffer_unmap(storage_buf) == webgpu::WgpuError.Ok, "buffer_unmap ok");

    var readback_buf, e_rb = webgpu::create_buffer(
        dev,
        byte_sz,
        webgpu::BUFFER_USAGE_COPY_DST | webgpu::BUFFER_USAGE_MAP_READ,
        false,
        "readback",
    );
    t.assert_true(e_rb == webgpu::WgpuError.Ok, "create readback buffer ok");
    defer webgpu::release_buffer(readback_buf);

    let bg_entries: webgpu::BindGroupEntry[1] = [
        webgpu::bg_buffer_entry(0, storage_buf, 0, byte_sz),
    ];
    var bg, e_bg = webgpu::create_bind_group(dev, bgl, bg_entries[..], "compute-bg");
    t.assert_true(e_bg == webgpu::WgpuError.Ok, "create_bind_group ok");
    defer webgpu::release_bind_group(bg);

    var enc, e_enc = webgpu::create_command_encoder(dev, "compute-enc");
    t.assert_true(e_enc == webgpu::WgpuError.Ok, "create_command_encoder ok");
    defer webgpu::release_command_encoder(enc);

    var pass, e_pass = webgpu::begin_compute_pass(enc, "compute-pass");
    t.assert_true(e_pass == webgpu::WgpuError.Ok, "begin_compute_pass ok");
    t.assert_true(webgpu::compute_pass_set_pipeline(pass, pipe) == webgpu::WgpuError.Ok, "set_pipeline ok");
    t.assert_true(webgpu::compute_pass_set_bind_group(pass, 0, bg) == webgpu::WgpuError.Ok, "set_bind_group ok");
    t.assert_true(webgpu::compute_pass_dispatch(pass, 2, 1, 1) == webgpu::WgpuError.Ok, "dispatch ok");
    t.assert_true(webgpu::compute_pass_end(pass) == webgpu::WgpuError.Ok, "compute_pass_end ok");

    t.assert_true(
        webgpu::copy_buffer_to_buffer(enc, storage_buf, 0, readback_buf, 0, byte_sz)
            == webgpu::WgpuError.Ok,
        "copy_buffer_to_buffer ok",
    );

    var cmd, e_cmd = webgpu::finish_command_encoder(enc, "compute-cmd");
    t.assert_true(e_cmd == webgpu::WgpuError.Ok, "finish_command_encoder ok");
    defer webgpu::release_command_buffer(cmd);

    t.assert_true(webgpu::queue_submit_one(queue, cmd) == webgpu::WgpuError.Ok, "queue_submit ok");

    var out_bytes: u8[32] = [0; 32];
    t.assert_true(
        webgpu::buffer_read_sync(dev, readback_buf, 0, out_bytes[..]) == webgpu::WgpuError.Ok,
        "buffer_read_sync ok",
    );
    for i in 0..8 {
        let x: u32 = (i + 1) as u32;
        let expected = x * x + 1;
        let got = get_u32_le(out_bytes[..], i * 4);
        t.assert_eq(got, expected, "GPU compute output x^2 + 1 exact");
    }

    // clear_buffer zeroes the storage buffer and verifies via copy + readback
    var enc2, e_enc2 = webgpu::create_command_encoder(dev, "clear-enc");
    t.assert_true(e_enc2 == webgpu::WgpuError.Ok, "create second encoder ok");
    defer webgpu::release_command_encoder(enc2);
    t.assert_true(webgpu::clear_buffer(enc2, storage_buf, 0, byte_sz) == webgpu::WgpuError.Ok, "clear_buffer ok");
    t.assert_true(
        webgpu::copy_buffer_to_buffer(enc2, storage_buf, 0, readback_buf, 0, byte_sz)
            == webgpu::WgpuError.Ok,
        "copy cleared buffer ok",
    );
    var cmd2, _ = webgpu::finish_command_encoder(enc2);
    defer webgpu::release_command_buffer(cmd2);
    t.assert_true(webgpu::queue_submit_one(queue, cmd2) == webgpu::WgpuError.Ok, "submit clear ok");
    t.assert_true(
        webgpu::buffer_read_sync(dev, readback_buf, 0, out_bytes[..]) == webgpu::WgpuError.Ok,
        "read cleared buffer ok",
    );
    t.assert_eq(get_u32_le(out_bytes[..], 0), 0, "cleared element 0 is 0");
    t.assert_eq(get_u32_le(out_bytes[..], 28), 0, "cleared element 7 is 0");

    // Error scope catches deliberate validation error without aborting
    t.assert_true(
        webgpu::push_error_scope(dev, webgpu::ERROR_FILTER_VALIDATION) == webgpu::WgpuError.Ok,
        "push_error_scope ok",
    );
    var bad_sh, _ = webgpu::create_shader_module_wgsl(dev, "this is not valid wgsl @@@", "bad");
    webgpu::release_shader_module(bad_sh);
    var err_type: u32     = 0;
    var err_msg:  u8[256] = [0; 256];
    let msg_len, e_pop = webgpu::pop_error_scope(dev, err_type, err_msg[..]);
    t.assert_true(e_pop == webgpu::WgpuError.Ok, "pop_error_scope ok");
    t.assert_eq(err_type, webgpu::ERROR_TYPE_VALIDATION, "error scope captured Validation error");
    t.assert_true(msg_len > 0, "validation error message non-empty");

    // Stale handle check after release
    let saved_buf = storage_buf;
    webgpu::release_buffer(storage_buf);
    webgpu::release_buffer(storage_buf);
    t.assert_true(
        webgpu::queue_write_buffer(queue, saved_buf, 0, init_bytes[..])
            == webgpu::WgpuError.InvalidHandle,
        "stale buffer handle rejected with InvalidHandle",
    );
}

fn main() {
    var runner = lit::new_runner(
        "goose-webgpu Compute, Buffers & Error Scope Suite",
        lit::Verbosity.Verbose,
    );
    lit::run_case(runner, "1. Uninitialized & Invalid Path Safety", test_uninitialized_and_invalid_paths);
    lit::run_case(runner, "2. WGSL Compute Shader, Mapping & Error Scopes", test_compute_shader_and_error_scopes);
    let ok = lit::finish(runner);
    assert(ok);
}
