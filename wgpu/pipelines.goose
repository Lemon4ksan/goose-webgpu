// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 Lemon4ksan

// WGSL shader modules, bind group layouts, pipeline layouts, bind groups,
// compute & render pipelines, and query sets.
namespace webgpu;

import .constants;
import .types;
import .device;

extern fn native_wgpu_create_shader_module_wgsl(
    device_handle: u32,
    wgsl_source:   const u8[:],
    label:         const u8[:],
    out_handle:    u32&,
) -> i32 = "goose_wgpu_create_shader_module_wgsl";
extern fn native_wgpu_create_bind_group_layout(
    device_handle: u32,
    entries:       const BindGroupLayoutEntry[:],
    label:         const u8[:],
    out_handle:    u32&,
) -> i32 = "goose_wgpu_create_bind_group_layout";
extern fn native_wgpu_create_pipeline_layout(
    device_handle: u32,
    bgl_handles:   const u32[:],
    label:         const u8[:],
    out_handle:    u32&,
) -> i32 = "goose_wgpu_create_pipeline_layout";
extern fn native_wgpu_create_bind_group(
    device_handle: u32,
    layout_handle: u32,
    entries:       const BindGroupEntry[:],
    label:         const u8[:],
    out_handle:    u32&,
) -> i32 = "goose_wgpu_create_bind_group";
extern fn native_wgpu_create_compute_pipeline(
    device_handle: u32,
    layout_handle: u32,
    shader_handle: u32,
    entry_point:   const u8[:],
    label:         const u8[:],
    out_handle:    u32&,
) -> i32 = "goose_wgpu_create_compute_pipeline";
extern fn native_wgpu_compute_pipeline_get_bind_group_layout(
    pipeline_handle: u32,
    group_index:     u32,
    out_handle:      u32&,
) -> i32 = "goose_wgpu_compute_pipeline_get_bind_group_layout";
extern fn native_wgpu_create_render_pipeline(
    device_handle:  u32,
    desc:           const RenderPipelineDesc&,
    vertex_entry:   const u8[:],
    fragment_entry: const u8[:],
    vertex_buffers: const VertexBufferLayout[:],
    vertex_attrs:   const VertexAttribute[:],
    color_targets:  const ColorTargetState[:],
    label:          const u8[:],
    out_handle:     u32&,
) -> i32 = "goose_wgpu_create_render_pipeline";
extern fn native_wgpu_render_pipeline_get_bind_group_layout(
    pipeline_handle: u32,
    group_index:     u32,
    out_handle:      u32&,
) -> i32 = "goose_wgpu_render_pipeline_get_bind_group_layout";
extern fn native_wgpu_create_query_set(
    device_handle: u32,
    query_type:    u32,
    count:         u32,
    label:         const u8[:],
    out_handle:    u32&,
) -> i32 = "goose_wgpu_create_query_set";

fn create_shader_module_wgsl(
    dev:         Device,
    wgsl_source: const u8[:],
    label:       const u8[:] = "",
) -> ShaderModule, WgpuError {
    var h: u32 = HANDLE_NONE;
    let code = native_wgpu_create_shader_module_wgsl(dev.handle, wgsl_source, label, h);
    return ShaderModule { handle: h }, error_from_code(code);
}

fn release_shader_module(mod: ShaderModule&) {
    if mod.handle == HANDLE_NONE { return; }
    native_wgpu_release(mod.handle);
    mod.handle = HANDLE_NONE;
}

fn create_bind_group_layout(
    dev:     Device,
    entries: const BindGroupLayoutEntry[:],
    label:   const u8[:] = "",
) -> BindGroupLayout, WgpuError {
    var h: u32 = HANDLE_NONE;
    let code = native_wgpu_create_bind_group_layout(dev.handle, entries, label, h);
    return BindGroupLayout { handle: h }, error_from_code(code);
}

fn release_bind_group_layout(bgl: BindGroupLayout&) {
    if bgl.handle == HANDLE_NONE { return; }
    native_wgpu_release(bgl.handle);
    bgl.handle = HANDLE_NONE;
}

// Quirk(temp_handle_vec_alloc): allocates a temporary u32[>..] handle vector on
// each call to unpack BindGroupLayout handles before pipeline layout creation.
// Cost: heap allocation occurs on every pipeline layout build instead of stack.
fn create_pipeline_layout(
    dev:     Device,
    layouts: const BindGroupLayout[:],
    label:   const u8[:] = "",
) -> PipelineLayout, WgpuError {
    var hs: u32[>..] = [];
    for i in 0..layouts.len {
        hs.push(layouts[i].handle);
    }
    var h: u32 = HANDLE_NONE;
    let code = native_wgpu_create_pipeline_layout(dev.handle, hs[..], label, h);
    return PipelineLayout { handle: h }, error_from_code(code);
}

fn release_pipeline_layout(pl: PipelineLayout&) {
    if pl.handle == HANDLE_NONE { return; }
    native_wgpu_release(pl.handle);
    pl.handle = HANDLE_NONE;
}

fn create_bind_group(
    dev:     Device,
    layout:  BindGroupLayout,
    entries: const BindGroupEntry[:],
    label:   const u8[:] = "",
) -> BindGroup, WgpuError {
    var h: u32 = HANDLE_NONE;
    let code = native_wgpu_create_bind_group(dev.handle, layout.handle, entries, label, h);
    return BindGroup { handle: h }, error_from_code(code);
}

fn release_bind_group(bg: BindGroup&) {
    if bg.handle == HANDLE_NONE { return; }
    native_wgpu_release(bg.handle);
    bg.handle = HANDLE_NONE;
}

fn create_compute_pipeline(
    dev:         Device,
    shader:      ShaderModule,
    entry_point: const u8[:]    = "main",
    layout:      PipelineLayout = PipelineLayout { .. },
    label:       const u8[:]    = "",
) -> ComputePipeline, WgpuError {
    var h: u32 = HANDLE_NONE;
    let code = native_wgpu_create_compute_pipeline(
        dev.handle,
        layout.handle,
        shader.handle,
        entry_point,
        label,
        h,
    );
    return ComputePipeline { handle: h }, error_from_code(code);
}

fn compute_pipeline_get_bind_group_layout(
    pipe:        ComputePipeline,
    group_index: u32,
) -> BindGroupLayout, WgpuError {
    var h: u32 = HANDLE_NONE;
    let code = native_wgpu_compute_pipeline_get_bind_group_layout(pipe.handle, group_index, h);
    return BindGroupLayout { handle: h }, error_from_code(code);
}

fn release_compute_pipeline(pipe: ComputePipeline&) {
    if pipe.handle == HANDLE_NONE { return; }
    native_wgpu_release(pipe.handle);
    pipe.handle = HANDLE_NONE;
}

fn create_render_pipeline(
    dev:            Device,
    desc:           const RenderPipelineDesc&,
    vertex_entry:   const u8[:],
    fragment_entry: const u8[:],
    vertex_buffers: const VertexBufferLayout[:],
    vertex_attrs:   const VertexAttribute[:],
    color_targets:  const ColorTargetState[:],
    label:          const u8[:] = "",
) -> RenderPipeline, WgpuError {
    var h: u32 = HANDLE_NONE;
    let code = native_wgpu_create_render_pipeline(
        dev.handle,
        desc,
        vertex_entry,
        fragment_entry,
        vertex_buffers,
        vertex_attrs,
        color_targets,
        label,
        h,
    );
    return RenderPipeline { handle: h }, error_from_code(code);
}

fn render_pipeline_get_bind_group_layout(
    pipe:        RenderPipeline,
    group_index: u32,
) -> BindGroupLayout, WgpuError {
    var h: u32 = HANDLE_NONE;
    let code = native_wgpu_render_pipeline_get_bind_group_layout(pipe.handle, group_index, h);
    return BindGroupLayout { handle: h }, error_from_code(code);
}

fn release_render_pipeline(pipe: RenderPipeline&) {
    if pipe.handle == HANDLE_NONE { return; }
    native_wgpu_release(pipe.handle);
    pipe.handle = HANDLE_NONE;
}

fn create_query_set(
    dev:        Device,
    query_type: u32,
    count:      u32,
    label:      const u8[:] = "",
) -> QuerySet, WgpuError {
    var h: u32 = HANDLE_NONE;
    let code = native_wgpu_create_query_set(dev.handle, query_type, count, label, h);
    return QuerySet { handle: h }, error_from_code(code);
}

fn release_query_set(qs: QuerySet&) {
    if qs.handle == HANDLE_NONE { return; }
    native_wgpu_release(qs.handle);
    qs.handle = HANDLE_NONE;
}
