// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 Lemon4ksan

// Command encoders, buffer/texture copies, compute passes, and render passes.
namespace webgpu;

import .constants;
import .types;
import .device;

extern fn native_wgpu_create_command_encoder(
    device_handle: u32,
    label:         const u8[:],
    out_handle:    u32&,
) -> i32 = "goose_wgpu_create_command_encoder";
extern fn native_wgpu_finish_command_encoder(
    encoder_handle: u32,
    label:          const u8[:],
    out_cmd_buffer: u32&,
) -> i32 = "goose_wgpu_finish_command_encoder";
extern fn native_wgpu_copy_buffer_to_buffer(
    encoder_handle: u32,
    src_handle:     u32,
    src_offset:     u64,
    dst_handle:     u32,
    dst_offset:     u64,
    size:           u64,
) -> i32 = "goose_wgpu_copy_buffer_to_buffer";
extern fn native_wgpu_copy_buffer_to_texture(
    encoder_handle:  u32,
    src_buffer:      u32,
    src_offset:      u64,
    bytes_per_row:   u32,
    rows_per_image:  u32,
    dst_texture:     u32,
    mip_level:       u32,
    origin_x:        u32,
    origin_y:        u32,
    origin_z:        u32,
    width:           u32,
    height:          u32,
    depth_or_layers: u32,
) -> i32 = "goose_wgpu_copy_buffer_to_texture";
extern fn native_wgpu_copy_texture_to_buffer(
    encoder_handle:  u32,
    src_texture:     u32,
    mip_level:       u32,
    origin_x:        u32,
    origin_y:        u32,
    origin_z:        u32,
    dst_buffer:      u32,
    dst_offset:      u64,
    bytes_per_row:   u32,
    rows_per_image:  u32,
    width:           u32,
    height:          u32,
    depth_or_layers: u32,
) -> i32 = "goose_wgpu_copy_texture_to_buffer";
extern fn native_wgpu_copy_texture_to_texture(
    encoder_handle:  u32,
    src_texture:     u32,
    src_mip:         u32,
    dst_texture:     u32,
    dst_mip:         u32,
    width:           u32,
    height:          u32,
    depth_or_layers: u32,
) -> i32 = "goose_wgpu_copy_texture_to_texture";
extern fn native_wgpu_clear_buffer(
    encoder_handle: u32,
    buffer_handle:  u32,
    offset:         u64,
    size:           u64,
) -> i32 = "goose_wgpu_clear_buffer";
extern fn native_wgpu_resolve_query_set(
    encoder_handle:   u32,
    query_set_handle: u32,
    first_query:      u32,
    query_count:      u32,
    dst_buffer:       u32,
    dst_offset:       u64,
) -> i32 = "goose_wgpu_resolve_query_set";

extern fn native_wgpu_begin_compute_pass(
    encoder_handle: u32,
    label:          const u8[:],
    out_pass:       u32&,
) -> i32 = "goose_wgpu_begin_compute_pass";
extern fn native_wgpu_compute_pass_set_pipeline(
    pass_handle:     u32,
    pipeline_handle: u32,
) -> i32 = "goose_wgpu_compute_pass_set_pipeline";
extern fn native_wgpu_compute_pass_set_bind_group(
    pass_handle:     u32,
    group_index:     u32,
    bg_handle:       u32,
    dynamic_offsets: const u32[:],
) -> i32 = "goose_wgpu_compute_pass_set_bind_group";
extern fn native_wgpu_compute_pass_dispatch(
    pass_handle: u32,
    x:           u32,
    y:           u32,
    z:           u32,
) -> i32 = "goose_wgpu_compute_pass_dispatch";
extern fn native_wgpu_compute_pass_dispatch_indirect(
    pass_handle:     u32,
    indirect_buffer: u32,
    indirect_offset: u64,
) -> i32 = "goose_wgpu_compute_pass_dispatch_indirect";
extern fn native_wgpu_compute_pass_end(pass_handle: u32) -> i32 = "goose_wgpu_compute_pass_end";

extern fn native_wgpu_begin_render_pass(
    encoder_handle:    u32,
    colors:            const ColorAttachment[:],
    depth_stencil:     const DepthStencilAttachment&,
    has_depth_stencil: i32,
    label:             const u8[:],
    out_pass:          u32&,
) -> i32 = "goose_wgpu_begin_render_pass";
extern fn native_wgpu_render_pass_set_pipeline(
    pass_handle:     u32,
    pipeline_handle: u32,
) -> i32 = "goose_wgpu_render_pass_set_pipeline";
extern fn native_wgpu_render_pass_set_bind_group(
    pass_handle:     u32,
    group_index:     u32,
    bg_handle:       u32,
    dynamic_offsets: const u32[:],
) -> i32 = "goose_wgpu_render_pass_set_bind_group";
extern fn native_wgpu_render_pass_set_vertex_buffer(
    pass_handle: u32,
    slot:        u32,
    buf_handle:  u32,
    offset:      u64,
    size:        u64,
) -> i32 = "goose_wgpu_render_pass_set_vertex_buffer";
extern fn native_wgpu_render_pass_set_index_buffer(
    pass_handle:  u32,
    buf_handle:   u32,
    index_format: u32,
    offset:       u64,
    size:         u64,
) -> i32 = "goose_wgpu_render_pass_set_index_buffer";
extern fn native_wgpu_render_pass_set_viewport(
    pass_handle: u32,
    x:           f32,
    y:           f32,
    w:           f32,
    h:           f32,
    min_d:       f32,
    max_d:       f32,
) -> i32 = "goose_wgpu_render_pass_set_viewport";
extern fn native_wgpu_render_pass_set_scissor_rect(
    pass_handle: u32,
    x:           u32,
    y:           u32,
    w:           u32,
    h:           u32,
) -> i32 = "goose_wgpu_render_pass_set_scissor_rect";
extern fn native_wgpu_render_pass_set_blend_constant(
    pass_handle: u32,
    r:           f64,
    g:           f64,
    b:           f64,
    a:           f64,
) -> i32 = "goose_wgpu_render_pass_set_blend_constant";
extern fn native_wgpu_render_pass_set_stencil_reference(
    pass_handle: u32,
    ref_val:     u32,
) -> i32 = "goose_wgpu_render_pass_set_stencil_reference";
extern fn native_wgpu_render_pass_draw(
    pass_handle:    u32,
    vertex_count:   u32,
    instance_count: u32,
    first_vertex:   u32,
    first_instance: u32,
) -> i32 = "goose_wgpu_render_pass_draw";
extern fn native_wgpu_render_pass_draw_indexed(
    pass_handle:    u32,
    index_count:    u32,
    instance_count: u32,
    first_index:    u32,
    base_vertex:    i32,
    first_instance: u32,
) -> i32 = "goose_wgpu_render_pass_draw_indexed";
extern fn native_wgpu_render_pass_draw_indirect(
    pass_handle:     u32,
    indirect_buffer: u32,
    indirect_offset: u64,
) -> i32 = "goose_wgpu_render_pass_draw_indirect";
extern fn native_wgpu_render_pass_draw_indexed_indirect(
    pass_handle:     u32,
    indirect_buffer: u32,
    indirect_offset: u64,
) -> i32 = "goose_wgpu_render_pass_draw_indexed_indirect";
extern fn native_wgpu_render_pass_end(pass_handle: u32) -> i32 = "goose_wgpu_render_pass_end";

fn create_command_encoder(dev: Device, label: const u8[:] = "") -> CommandEncoder, WgpuError {
    var h: u32 = HANDLE_NONE;
    let code = native_wgpu_create_command_encoder(dev.handle, label, h);
    return CommandEncoder { handle: h }, error_from_code(code);
}

fn finish_command_encoder(
    enc:   CommandEncoder,
    label: const u8[:] = "",
) -> CommandBuffer, WgpuError {
    var h: u32 = HANDLE_NONE;
    let code = native_wgpu_finish_command_encoder(enc.handle, label, h);
    return CommandBuffer { handle: h }, error_from_code(code);
}

// Defense(encoder_handle_clear): rejects HANDLE_NONE locally and zeroes
// enc.handle after native_wgpu_release so double-release calls stay no-ops.
// Cost: reusing a released handle relies solely on slot generation checks.
fn release_command_encoder(enc: CommandEncoder&) {
    if enc.handle == HANDLE_NONE { return; }
    native_wgpu_release(enc.handle);
    enc.handle = HANDLE_NONE;
}

fn release_command_buffer(cmd: CommandBuffer&) {
    if cmd.handle == HANDLE_NONE { return; }
    native_wgpu_release(cmd.handle);
    cmd.handle = HANDLE_NONE;
}

fn copy_buffer_to_buffer(
    enc:        CommandEncoder,
    src:        Buffer,
    src_offset: u64,
    dst:        Buffer,
    dst_offset: u64,
    size:       u64,
) -> WgpuError {
    return error_from_code(native_wgpu_copy_buffer_to_buffer(
        enc.handle,
        src.handle,
        src_offset,
        dst.handle,
        dst_offset,
        size,
    ));
}

fn copy_buffer_to_texture(
    enc:             CommandEncoder,
    src:             Buffer,
    src_offset:      u64,
    bytes_per_row:   u32,
    rows_per_image:  u32,
    dst:             Texture,
    width:           u32,
    height:          u32,
    depth_or_layers: u32 = 1,
    mip_level:       u32 = 0,
    origin_x:        u32 = 0,
    origin_y:        u32 = 0,
    origin_z:        u32 = 0,
) -> WgpuError {
    return error_from_code(native_wgpu_copy_buffer_to_texture(
        enc.handle,
        src.handle,
        src_offset,
        bytes_per_row,
        rows_per_image,
        dst.handle,
        mip_level,
        origin_x,
        origin_y,
        origin_z,
        width,
        height,
        depth_or_layers,
    ));
}

fn copy_texture_to_buffer(
    enc:             CommandEncoder,
    src:             Texture,
    dst:             Buffer,
    dst_offset:      u64,
    bytes_per_row:   u32,
    rows_per_image:  u32,
    width:           u32,
    height:          u32,
    depth_or_layers: u32 = 1,
    mip_level:       u32 = 0,
    origin_x:        u32 = 0,
    origin_y:        u32 = 0,
    origin_z:        u32 = 0,
) -> WgpuError {
    return error_from_code(native_wgpu_copy_texture_to_buffer(
        enc.handle,
        src.handle,
        mip_level,
        origin_x,
        origin_y,
        origin_z,
        dst.handle,
        dst_offset,
        bytes_per_row,
        rows_per_image,
        width,
        height,
        depth_or_layers,
    ));
}

fn copy_texture_to_texture(
    enc:             CommandEncoder,
    src:             Texture,
    dst:             Texture,
    width:           u32,
    height:          u32,
    depth_or_layers: u32 = 1,
    src_mip:         u32 = 0,
    dst_mip:         u32 = 0,
) -> WgpuError {
    return error_from_code(native_wgpu_copy_texture_to_texture(
        enc.handle,
        src.handle,
        src_mip,
        dst.handle,
        dst_mip,
        width,
        height,
        depth_or_layers,
    ));
}

fn clear_buffer(
    enc:    CommandEncoder,
    buf:    Buffer,
    offset: u64 = 0,
    size:   u64 = WHOLE_SIZE,
) -> WgpuError {
    return error_from_code(native_wgpu_clear_buffer(enc.handle, buf.handle, offset, size));
}

fn resolve_query_set(
    enc:         CommandEncoder,
    qs:          QuerySet,
    first_query: u32,
    query_count: u32,
    dst:         Buffer,
    dst_offset:  u64 = 0,
) -> WgpuError {
    return error_from_code(native_wgpu_resolve_query_set(
        enc.handle,
        qs.handle,
        first_query,
        query_count,
        dst.handle,
        dst_offset,
    ));
}

fn begin_compute_pass(enc: CommandEncoder, label: const u8[:] = "") -> ComputePass, WgpuError {
    var h: u32 = HANDLE_NONE;
    let code = native_wgpu_begin_compute_pass(enc.handle, label, h);
    return ComputePass { handle: h }, error_from_code(code);
}

fn compute_pass_set_pipeline(pass: ComputePass, pipe: ComputePipeline) -> WgpuError {
    return error_from_code(native_wgpu_compute_pass_set_pipeline(pass.handle, pipe.handle));
}

fn compute_pass_set_bind_group(
    pass:            ComputePass,
    group_index:     u32,
    bg:              BindGroup,
    dynamic_offsets: const u32[:] = [],
) -> WgpuError {
    return error_from_code(native_wgpu_compute_pass_set_bind_group(
        pass.handle,
        group_index,
        bg.handle,
        dynamic_offsets,
    ));
}

fn compute_pass_dispatch(pass: ComputePass, x: u32, y: u32 = 1, z: u32 = 1) -> WgpuError {
    return error_from_code(native_wgpu_compute_pass_dispatch(pass.handle, x, y, z));
}

fn compute_pass_dispatch_indirect(
    pass:            ComputePass,
    indirect_buffer: Buffer,
    indirect_offset: u64 = 0,
) -> WgpuError {
    return error_from_code(native_wgpu_compute_pass_dispatch_indirect(
        pass.handle,
        indirect_buffer.handle,
        indirect_offset,
    ));
}

fn compute_pass_end(pass: ComputePass&) -> WgpuError {
    if pass.handle == HANDLE_NONE { return WgpuError.InvalidHandle; }
    let err = error_from_code(native_wgpu_compute_pass_end(pass.handle));
    pass.handle = HANDLE_NONE;
    return err;
}

fn begin_render_pass(
    enc:    CommandEncoder,
    colors: const ColorAttachment[:],
    label:  const u8[:] = "",
) -> RenderPass, WgpuError {
    var h: u32 = HANDLE_NONE;
    let dummy = DepthStencilAttachment { .. };
    let code = native_wgpu_begin_render_pass(enc.handle, colors, dummy, 0, label, h);
    return RenderPass { handle: h }, error_from_code(code);
}

fn begin_render_pass_depth(
    enc:           CommandEncoder,
    colors:        const ColorAttachment[:],
    depth_stencil: const DepthStencilAttachment&,
    label:         const u8[:] = "",
) -> RenderPass, WgpuError {
    var h: u32 = HANDLE_NONE;
    let code = native_wgpu_begin_render_pass(enc.handle, colors, depth_stencil, 1, label, h);
    return RenderPass { handle: h }, error_from_code(code);
}

fn render_pass_set_pipeline(pass: RenderPass, pipe: RenderPipeline) -> WgpuError {
    return error_from_code(native_wgpu_render_pass_set_pipeline(pass.handle, pipe.handle));
}

fn render_pass_set_bind_group(
    pass:            RenderPass,
    group_index:     u32,
    bg:              BindGroup,
    dynamic_offsets: const u32[:] = [],
) -> WgpuError {
    return error_from_code(native_wgpu_render_pass_set_bind_group(
        pass.handle,
        group_index,
        bg.handle,
        dynamic_offsets,
    ));
}

fn render_pass_set_vertex_buffer(
    pass:   RenderPass,
    slot:   u32,
    buf:    Buffer,
    offset: u64 = 0,
    size:   u64 = WHOLE_SIZE,
) -> WgpuError {
    return error_from_code(native_wgpu_render_pass_set_vertex_buffer(
        pass.handle,
        slot,
        buf.handle,
        offset,
        size,
    ));
}

fn render_pass_set_index_buffer(
    pass:         RenderPass,
    buf:          Buffer,
    index_format: u32 = INDEX_FORMAT_UINT16,
    offset:       u64 = 0,
    size:         u64 = WHOLE_SIZE,
) -> WgpuError {
    return error_from_code(native_wgpu_render_pass_set_index_buffer(
        pass.handle,
        buf.handle,
        index_format,
        offset,
        size,
    ));
}

fn render_pass_set_viewport(
    pass:  RenderPass,
    x:     f32,
    y:     f32,
    w:     f32,
    h:     f32,
    min_d: f32 = 0.0,
    max_d: f32 = 1.0,
) -> WgpuError {
    return error_from_code(native_wgpu_render_pass_set_viewport(
        pass.handle,
        x,
        y,
        w,
        h,
        min_d,
        max_d,
    ));
}

fn render_pass_set_scissor_rect(pass: RenderPass, x: u32, y: u32, w: u32, h: u32) -> WgpuError {
    return error_from_code(native_wgpu_render_pass_set_scissor_rect(pass.handle, x, y, w, h));
}

fn render_pass_set_blend_constant(pass: RenderPass, r: f64, g: f64, b: f64, a: f64) -> WgpuError {
    return error_from_code(native_wgpu_render_pass_set_blend_constant(pass.handle, r, g, b, a));
}

fn render_pass_set_stencil_reference(pass: RenderPass, ref_val: u32) -> WgpuError {
    return error_from_code(native_wgpu_render_pass_set_stencil_reference(pass.handle, ref_val));
}

fn render_pass_draw(
    pass:           RenderPass,
    vertex_count:   u32,
    instance_count: u32 = 1,
    first_vertex:   u32 = 0,
    first_instance: u32 = 0,
) -> WgpuError {
    return error_from_code(native_wgpu_render_pass_draw(
        pass.handle,
        vertex_count,
        instance_count,
        first_vertex,
        first_instance,
    ));
}

fn render_pass_draw_indexed(
    pass:           RenderPass,
    index_count:    u32,
    instance_count: u32 = 1,
    first_index:    u32 = 0,
    base_vertex:    i32 = 0,
    first_instance: u32 = 0,
) -> WgpuError {
    return error_from_code(native_wgpu_render_pass_draw_indexed(
        pass.handle,
        index_count,
        instance_count,
        first_index,
        base_vertex,
        first_instance,
    ));
}

fn render_pass_draw_indirect(
    pass:            RenderPass,
    indirect_buffer: Buffer,
    indirect_offset: u64 = 0,
) -> WgpuError {
    return error_from_code(native_wgpu_render_pass_draw_indirect(
        pass.handle,
        indirect_buffer.handle,
        indirect_offset,
    ));
}

fn render_pass_draw_indexed_indirect(
    pass:            RenderPass,
    indirect_buffer: Buffer,
    indirect_offset: u64 = 0,
) -> WgpuError {
    return error_from_code(native_wgpu_render_pass_draw_indexed_indirect(
        pass.handle,
        indirect_buffer.handle,
        indirect_offset,
    ));
}

// Defense(pass_handle_clear): rejects HANDLE_NONE before calling C and clears
// pass.handle after ending the pass so ended passes are not finalized twice.
// Cost: double-ending a render pass triggers backend validation errors.
fn render_pass_end(pass: RenderPass&) -> WgpuError {
    if pass.handle == HANDLE_NONE { return WgpuError.InvalidHandle; }
    let err = error_from_code(native_wgpu_render_pass_end(pass.handle));
    pass.handle = HANDLE_NONE;
    return err;
}
