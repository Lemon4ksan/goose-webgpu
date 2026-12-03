// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 Lemon4ksan

// Verification suite for goose-webgpu offscreen render pipelines, WGSL vertex
// and fragment shaders, clear colors, rasterization, textures, samplers, and
// 256-byte row-aligned RGBA8 readback.
//
// RUN: goose build -o %t.exe %s
// RUN: %t.exe
import std;
import webgpu from "..";
import lit from "github.com/Lemon4ksan/goose-lit@v0.1.0";

fn acquire_adapter(inst: webgpu::Instance) -> webgpu::Adapter, webgpu::WgpuError {
    let ad, err = webgpu::request_adapter(inst, webgpu::POWER_PREFERENCE_HIGH_PERFORMANCE, false);
    if err == webgpu::WgpuError.Ok {
        return ad, err;
    }
    return webgpu::request_adapter(inst, webgpu::POWER_PREFERENCE_LOW_POWER, true);
}

fn abs_diff_u8(a: u8, b: u8) -> i32 {
    let d: i32 = (a as i32) - b;
    return if d < 0 { -d } else { d };
}

fn test_offscreen_triangle_render_and_readback(t: lit::T&) {
    let ierr = webgpu::init();
    if ierr == webgpu::WgpuError.Unavailable {
        lit::skip(t, "wgpu-native shared library not present; live GPU render check skipped");
        return;
    }
    t.assert_true(ierr == webgpu::WgpuError.Ok, "webgpu::init ok");
    defer webgpu::shutdown();

    var inst, e_inst = webgpu::create_instance();
    t.assert_true(e_inst == webgpu::WgpuError.Ok, "create_instance ok");
    defer webgpu::release_instance(inst);

    var adapter, e_ad = acquire_adapter(inst);
    if e_ad != webgpu::WgpuError.Ok {
        lit::skip(t, "no hardware or software WebGPU adapter available on this host");
        return;
    }
    defer webgpu::release_adapter(adapter);

    var dev, queue, e_dev = webgpu::request_device(adapter, "render-test-device");
    t.assert_true(e_dev == webgpu::WgpuError.Ok, "request_device ok");
    defer webgpu::release_queue(queue);
    defer webgpu::release_device(dev);

    // Offscreen 64x64 RGBA8 target (tests 256-byte bytesPerRow alignment with non-256-aligned 64*4=256 and 37*4=148)
    let w: u32 = 37;
    let h: u32 = 29;
    let tdesc = webgpu::TextureDesc {
        usage:  webgpu::TEXTURE_USAGE_RENDER_ATTACHMENT | webgpu::TEXTURE_USAGE_COPY_SRC,
        width:  w,
        height: h,
        format: webgpu::TEXTURE_FORMAT_RGBA8_UNORM,
        ..
    };
    var tex, e_tex = webgpu::create_texture(dev, tdesc, "offscreen-color");
    t.assert_true(e_tex == webgpu::WgpuError.Ok, "create_texture 37x29 ok");
    defer webgpu::release_texture(tex);

    var view, e_view = webgpu::create_default_texture_view(tex, "offscreen-view");
    t.assert_true(e_view == webgpu::WgpuError.Ok, "create_default_texture_view ok");
    defer webgpu::release_texture_view(view);

    // Triangle covering the center [-0.5, 0.5] while leaving corners at clear color
    let wgsl = "@vertex\nfn vs_main(@builtin(vertex_index) vid: u32) -> @builtin(position) vec4<f32> {\n    var pos = array<vec2<f32>, 3>(\n        vec2<f32>(0.0, 0.6),\n        vec2<f32>(-0.6, -0.6),\n        vec2<f32>(0.6, -0.6)\n    );\n    return vec4<f32>(pos[vid], 0.0, 1.0);\n}\n@fragment\nfn fs_main() -> @location(0) vec4<f32> {\n    return vec4<f32>(0.25098, 0.75294, 0.50196, 1.0);\n}\n";
    var sh, e_sh = webgpu::create_shader_module_wgsl(dev, wgsl, "triangle-wgsl");
    t.assert_true(e_sh == webgpu::WgpuError.Ok, "create triangle shader ok");
    defer webgpu::release_shader_module(sh);

    let pdesc = webgpu::RenderPipelineDesc {
        vertex_module:   sh.handle,
        fragment_module: sh.handle,
        topology:        webgpu::PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
        ..
    };
    let no_vbufs: webgpu::VertexBufferLayout[>..] = [];
    let no_attrs: webgpu::VertexAttribute[>..]    = [];
    let targets: webgpu::ColorTargetState[1] = [
        webgpu::ColorTargetState { format: webgpu::TEXTURE_FORMAT_RGBA8_UNORM, .. },
    ];
    var pipe, e_pipe = webgpu::create_render_pipeline(
        dev,
        pdesc,
        "vs_main",
        "fs_main",
        no_vbufs[..],
        no_attrs[..],
        targets[..],
        "triangle-pipe",
    );
    t.assert_true(e_pipe == webgpu::WgpuError.Ok, "create_render_pipeline ok");
    defer webgpu::release_render_pipeline(pipe);

    var enc, e_enc = webgpu::create_command_encoder(dev, "render-enc");
    t.assert_true(e_enc == webgpu::WgpuError.Ok, "create_command_encoder ok");
    defer webgpu::release_command_encoder(enc);

    let colors: webgpu::ColorAttachment[1] = [
        webgpu::color_attachment_clear(view, 1.0, 0.0, 0.0, 1.0),
    ];
    var pass, e_pass = webgpu::begin_render_pass(enc, colors[..], "triangle-pass");
    t.assert_true(e_pass == webgpu::WgpuError.Ok, "begin_render_pass ok");
    t.assert_true(webgpu::render_pass_set_pipeline(pass, pipe) == webgpu::WgpuError.Ok, "set_pipeline ok");
    t.assert_true(webgpu::render_pass_draw(pass, 3, 1, 0, 0) == webgpu::WgpuError.Ok, "draw(3) ok");
    t.assert_true(webgpu::render_pass_end(pass) == webgpu::WgpuError.Ok, "render_pass_end ok");

    var cmd, e_cmd = webgpu::finish_command_encoder(enc, "render-cmd");
    t.assert_true(e_cmd == webgpu::WgpuError.Ok, "finish_command_encoder ok");
    defer webgpu::release_command_buffer(cmd);
    t.assert_true(webgpu::queue_submit_one(queue, cmd) == webgpu::WgpuError.Ok, "queue_submit ok");

    // Readback 37 * 29 * 4 = 4292 bytes (tightly packed after 256-byte row-padding strip)
    var rgba: u8[4292] = [0; 4292];
    t.assert_true(
        webgpu::read_texture_rgba_sync(dev, queue, tex, w, h, rgba[..]) == webgpu::WgpuError.Ok,
        "read_texture_rgba_sync 37x29 ok",
    );

    // Top-left corner (0, 0) must be clear red (255, 0, 0, 255)
    t.assert_eq(rgba[0], 255, "corner R=255");
    t.assert_eq(rgba[1], 0, "corner G=0");
    t.assert_eq(rgba[2], 0, "corner B=0");
    t.assert_eq(rgba[3], 255, "corner A=255");

    // Center pixel (18, 14) must be triangle color (~64, ~192, ~128, 255)
    let c_off: i64 = (14 * 37 + 18) * 4;
    t.assert_true(abs_diff_u8(rgba[c_off], 64) <= 2, "center R~64");
    t.assert_true(abs_diff_u8(rgba[c_off + 1], 192) <= 2, "center G~192");
    t.assert_true(abs_diff_u8(rgba[c_off + 2], 128) <= 2, "center B~128");
    t.assert_eq(rgba[c_off + 3], 255, "center A=255");

    // Texture upload + sampler + bind group smoke check
    let src_desc = webgpu::TextureDesc {
        usage:  webgpu::TEXTURE_USAGE_TEXTURE_BINDING | webgpu::TEXTURE_USAGE_COPY_DST,
        width:  2,
        height: 2,
        format: webgpu::TEXTURE_FORMAT_RGBA8_UNORM,
        ..
    };
    var src_tex, e_st = webgpu::create_texture(dev, src_desc, "src-2x2");
    t.assert_true(e_st == webgpu::WgpuError.Ok, "create 2x2 sampled texture ok");
    defer webgpu::release_texture(src_tex);

    let px_2x2: u8[16] = [
        10, 20, 30, 255, 10, 20, 30, 255,
        10, 20, 30, 255, 10, 20, 30, 255,
    ];
    t.assert_true(
        webgpu::queue_write_texture(queue, src_tex, px_2x2[..], 8, 2, 2, 2) == webgpu::WgpuError.Ok,
        "queue_write_texture 2x2 ok",
    );

    var src_view, e_sv = webgpu::create_default_texture_view(src_tex);
    t.assert_true(e_sv == webgpu::WgpuError.Ok, "create src texture view ok");
    defer webgpu::release_texture_view(src_view);

    let sdesc = webgpu::SamplerDesc { .. };
    var smp, e_smp = webgpu::create_sampler(dev, sdesc, "linear-sampler");
    t.assert_true(e_smp == webgpu::WgpuError.Ok, "create_sampler ok");
    defer webgpu::release_sampler(smp);

    let bgl_entries: webgpu::BindGroupLayoutEntry[2] = [
        webgpu::bgl_texture_entry(0, webgpu::SHADER_STAGE_FRAGMENT),
        webgpu::bgl_sampler_entry(1, webgpu::SHADER_STAGE_FRAGMENT, webgpu::SAMPLER_BINDING_TYPE_FILTERING),
    ];
    var bgl, e_bgl = webgpu::create_bind_group_layout(dev, bgl_entries[..]);
    t.assert_true(e_bgl == webgpu::WgpuError.Ok, "create texture+sampler BGL ok");
    defer webgpu::release_bind_group_layout(bgl);

    let bg_entries: webgpu::BindGroupEntry[2] = [
        webgpu::bg_texture_view_entry(0, src_view),
        webgpu::bg_sampler_entry(1, smp),
    ];
    var bg, e_bg = webgpu::create_bind_group(dev, bgl, bg_entries[..]);
    t.assert_true(e_bg == webgpu::WgpuError.Ok, "create texture+sampler bind group ok");
    defer webgpu::release_bind_group(bg);
}

fn main() {
    var runner = lit::new_runner(
        "goose-webgpu Offscreen Render Pipeline, Textures & Readback Suite",
        lit::Verbosity.Verbose,
    );
    lit::run_case(
        runner,
        "1. Offscreen WGSL Triangle Rasterization, Row-Aligned Readback & Textures",
        test_offscreen_triangle_render_and_readback,
    );
    let ok = lit::finish(runner);
    assert(ok);
}
