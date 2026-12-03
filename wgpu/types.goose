// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 Lemon4ksan

// Typed generational handles, error codes, and C-ABI POD descriptors for goose-webgpu.
namespace webgpu;

import .constants;

const HANDLE_NONE: u32 = 0;

const BGL_ENTRY_BUFFER:          u32 = 1;
const BGL_ENTRY_SAMPLER:         u32 = 2;
const BGL_ENTRY_TEXTURE:         u32 = 3;
const BGL_ENTRY_STORAGE_TEXTURE: u32 = 4;

const BG_RESOURCE_BUFFER:       u32 = 1;
const BG_RESOURCE_SAMPLER:      u32 = 2;
const BG_RESOURCE_TEXTURE_VIEW: u32 = 3;

enum WgpuError {
    Ok,
    Unavailable,
    NotInit,
    InvalidArg,
    InvalidHandle,
    LimitExceeded,
    Backend,
    MapFailed,
    Surface,
}

fn error_from_code(code: i32) -> WgpuError {
    match code {
        0 => { return WgpuError.Ok; },
        1 => { return WgpuError.Unavailable; },
        2 => { return WgpuError.NotInit; },
        3 => { return WgpuError.InvalidArg; },
        4 => { return WgpuError.InvalidHandle; },
        5 => { return WgpuError.LimitExceeded; },
        6 => { return WgpuError.Backend; },
        7 => { return WgpuError.MapFailed; },
        8 => { return WgpuError.Surface; },
        _ => { return WgpuError.Backend; },
    }
}

fn error_name(err: WgpuError) -> const u8[:] {
    match err {
        Ok => { return "Ok"; },
        Unavailable => { return "Unavailable"; },
        NotInit => { return "NotInit"; },
        InvalidArg => { return "InvalidArg"; },
        InvalidHandle => { return "InvalidHandle"; },
        LimitExceeded => { return "LimitExceeded"; },
        Backend => { return "Backend"; },
        MapFailed => { return "MapFailed"; },
        Surface => { return "Surface"; },
    }
}

fn backend_name(backend_type: u32) -> const u8[:] {
    if backend_type == BACKEND_TYPE_D3D12 { return "D3D12"; }
    if backend_type == BACKEND_TYPE_D3D11 { return "D3D11"; }
    if backend_type == BACKEND_TYPE_METAL { return "Metal"; }
    if backend_type == BACKEND_TYPE_VULKAN { return "Vulkan"; }
    if backend_type == BACKEND_TYPE_OPEN_GL { return "OpenGL"; }
    if backend_type == BACKEND_TYPE_OPEN_GLES { return "OpenGLES"; }
    if backend_type == BACKEND_TYPE_WEB_GPU { return "WebGPU"; }
    if backend_type == BACKEND_TYPE_NULL { return "Null"; }
    return "Unknown";
}

fn adapter_type_name(adapter_type: u32) -> const u8[:] {
    if adapter_type == ADAPTER_TYPE_DISCRETE_GPU { return "DiscreteGPU"; }
    if adapter_type == ADAPTER_TYPE_INTEGRATED_GPU { return "IntegratedGPU"; }
    if adapter_type == ADAPTER_TYPE_CPU { return "CPU"; }
    return "Unknown";
}

// Generational opaque object handles
struct Instance {
    handle: u32 = HANDLE_NONE,
}

struct Adapter {
    handle: u32 = HANDLE_NONE,
}

struct Device {
    handle: u32 = HANDLE_NONE,
}

struct Queue {
    handle: u32 = HANDLE_NONE,
}

struct Surface {
    handle: u32 = HANDLE_NONE,
}

struct Buffer {
    handle: u32 = HANDLE_NONE,
}

struct Texture {
    handle: u32 = HANDLE_NONE,
}

struct TextureView {
    handle: u32 = HANDLE_NONE,
}

struct Sampler {
    handle: u32 = HANDLE_NONE,
}

struct ShaderModule {
    handle: u32 = HANDLE_NONE,
}

struct BindGroupLayout {
    handle: u32 = HANDLE_NONE,
}

struct PipelineLayout {
    handle: u32 = HANDLE_NONE,
}

struct BindGroup {
    handle: u32 = HANDLE_NONE,
}

struct ComputePipeline {
    handle: u32 = HANDLE_NONE,
}

struct RenderPipeline {
    handle: u32 = HANDLE_NONE,
}

struct CommandEncoder {
    handle: u32 = HANDLE_NONE,
}

struct ComputePass {
    handle: u32 = HANDLE_NONE,
}

struct RenderPass {
    handle: u32 = HANDLE_NONE,
}

struct CommandBuffer {
    handle: u32 = HANDLE_NONE,
}

struct QuerySet {
    handle: u32 = HANDLE_NONE,
}

// POD structs matching shim/wgpu_bridge_internal.h
struct Limits {
    max_texture_dimension_1d:                        u32 = 0,
    max_texture_dimension_2d:                        u32 = 0,
    max_texture_dimension_3d:                        u32 = 0,
    max_texture_array_layers:                        u32 = 0,
    max_bind_groups:                                 u32 = 0,
    max_bind_groups_plus_vertex_buffers:             u32 = 0,
    max_bindings_per_bind_group:                     u32 = 0,
    max_dynamic_uniform_buffers_per_pipeline_layout: u32 = 0,
    max_dynamic_storage_buffers_per_pipeline_layout: u32 = 0,
    max_sampled_textures_per_shader_stage:           u32 = 0,
    max_samplers_per_shader_stage:                   u32 = 0,
    max_storage_buffers_per_shader_stage:            u32 = 0,
    max_storage_textures_per_shader_stage:           u32 = 0,
    max_uniform_buffers_per_shader_stage:            u32 = 0,
    max_uniform_buffer_binding_size:                 u64 = 0,
    max_storage_buffer_binding_size:                 u64 = 0,
    min_uniform_buffer_offset_alignment:             u32 = 0,
    min_storage_buffer_offset_alignment:             u32 = 0,
    max_vertex_buffers:                              u32 = 0,
    _pad0:                                           u32 = 0,
    max_buffer_size:                                 u64 = 0,
    max_vertex_attributes:                           u32 = 0,
    max_vertex_buffer_array_stride:                  u32 = 0,
    max_inter_stage_shader_variables:                u32 = 0,
    max_color_attachments:                           u32 = 0,
    max_color_attachment_bytes_per_sample:           u32 = 0,
    max_compute_workgroup_storage_size:              u32 = 0,
    max_compute_invocations_per_workgroup:           u32 = 0,
    max_compute_workgroup_size_x:                    u32 = 0,
    max_compute_workgroup_size_y:                    u32 = 0,
    max_compute_workgroup_size_z:                    u32 = 0,
    max_compute_workgroups_per_dimension:            u32 = 0,
    max_immediate_size:                              u32 = 0,
}

struct AdapterMeta {
    backend_type:      u32 = 0,
    adapter_type:      u32 = 0,
    vendor_id:         u32 = 0,
    device_id:         u32 = 0,
    subgroup_min_size: u32 = 0,
    subgroup_max_size: u32 = 0,
}

struct TextureDesc {
    usage:                 u64 = 0,
    dimension:             u32 = TEXTURE_DIMENSION_2D,
    width:                 u32 = 1,
    height:                u32 = 1,
    depth_or_array_layers: u32 = 1,
    format:                u32 = TEXTURE_FORMAT_RGBA8_UNORM,
    mip_level_count:       u32 = 1,
    sample_count:          u32 = 1,
    _pad0:                 u32 = 0,
}

struct TextureViewDesc {
    format:            u32 = TEXTURE_FORMAT_UNDEFINED,
    dimension:         u32 = TEXTURE_VIEW_DIMENSION_UNDEFINED,
    base_mip_level:    u32 = 0,
    mip_level_count:   u32 = MIP_LEVEL_COUNT_UNDEFINED,
    base_array_layer:  u32 = 0,
    array_layer_count: u32 = ARRAY_LAYER_COUNT_UNDEFINED,
    aspect:            u32 = TEXTURE_ASPECT_ALL,
    _pad0:             u32 = 0,
    usage:             u64 = 0,
}

struct SamplerDesc {
    address_mode_u: u32 = ADDRESS_MODE_CLAMP_TO_EDGE,
    address_mode_v: u32 = ADDRESS_MODE_CLAMP_TO_EDGE,
    address_mode_w: u32 = ADDRESS_MODE_CLAMP_TO_EDGE,
    mag_filter:     u32 = FILTER_MODE_LINEAR,
    min_filter:     u32 = FILTER_MODE_LINEAR,
    mipmap_filter:  u32 = MIPMAP_FILTER_MODE_NEAREST,
    lod_min_clamp:  f32 = 0.0,
    lod_max_clamp:  f32 = 32.0,
    compare:        u32 = COMPARE_FUNCTION_UNDEFINED,
    max_anisotropy: u32 = 1,
}

struct BindGroupLayoutEntry {
    binding:          u32 = 0,
    entry_kind:       u32 = BGL_ENTRY_BUFFER,
    visibility:       u64 = SHADER_STAGE_COMPUTE,
    sub_type:         u32 = BUFFER_BINDING_TYPE_STORAGE,
    extra_flag:       u32 = 0,
    view_dimension:   u32 = TEXTURE_VIEW_DIMENSION_2D,
    _pad0:            u32 = 0,
    min_binding_size: u64 = 0,
}

struct BindGroupEntry {
    binding:         u32 = 0,
    resource_kind:   u32 = BG_RESOURCE_BUFFER,
    resource_handle: u32 = HANDLE_NONE,
    _pad0:           u32 = 0,
    offset:          u64 = 0,
    size:            u64 = WHOLE_SIZE,
}

struct VertexAttribute {
    format:          u32 = VERTEX_FORMAT_FLOAT32X3,
    shader_location: u32 = 0,
    offset:          u64 = 0,
}

struct VertexBufferLayout {
    array_stride: u64 = 0,
    step_mode:    u32 = VERTEX_STEP_MODE_VERTEX,
    attr_start:   u32 = 0,
    attr_count:   u32 = 0,
    _pad0:        u32 = 0,
}

struct ColorTargetState {
    format:           u32 = TEXTURE_FORMAT_RGBA8_UNORM,
    blend_enabled:    u32 = 0,
    color_op:         u32 = BLEND_OPERATION_ADD,
    color_src_factor: u32 = BLEND_FACTOR_SRC_ALPHA,
    color_dst_factor: u32 = BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
    alpha_op:         u32 = BLEND_OPERATION_ADD,
    alpha_src_factor: u32 = BLEND_FACTOR_ONE,
    alpha_dst_factor: u32 = BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
    write_mask:       u64 = COLOR_WRITE_MASK_ALL,
}

struct RenderPipelineDesc {
    layout_handle:       u32 = HANDLE_NONE,
    vertex_module:       u32 = HANDLE_NONE,
    fragment_module:     u32 = HANDLE_NONE,
    topology:            u32 = PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
    strip_index_format:  u32 = INDEX_FORMAT_UNDEFINED,
    front_face:          u32 = FRONT_FACE_CCW,
    cull_mode:           u32 = CULL_MODE_NONE,
    has_depth_stencil:   u32 = 0,
    depth_format:        u32 = TEXTURE_FORMAT_DEPTH24_PLUS,
    depth_write_enabled: u32 = 0,
    depth_compare:       u32 = COMPARE_FUNCTION_LESS,
    sample_count:        u32 = 1,
    sample_mask:         u32 = 0xFFFFFFFF,
    alpha_to_coverage:   u32 = 0,
}

struct ColorAttachment {
    view_handle:           u32 = HANDLE_NONE,
    resolve_target_handle: u32 = HANDLE_NONE,
    load_op:               u32 = LOAD_OP_CLEAR,
    store_op:              u32 = STORE_OP_STORE,
    clear_r:               f64 = 0.0,
    clear_g:               f64 = 0.0,
    clear_b:               f64 = 0.0,
    clear_a:               f64 = 1.0,
}

struct DepthStencilAttachment {
    view_handle:         u32 = HANDLE_NONE,
    depth_load_op:       u32 = LOAD_OP_CLEAR,
    depth_store_op:      u32 = STORE_OP_STORE,
    depth_clear_value:   f32 = 1.0,
    depth_read_only:     u32 = 0,
    stencil_load_op:     u32 = LOAD_OP_UNDEFINED,
    stencil_store_op:    u32 = STORE_OP_UNDEFINED,
    stencil_clear_value: u32 = 0,
    stencil_read_only:   u32 = 0,
    _pad0:               u32 = 0,
}

// Ergonomic entry helpers
fn bgl_buffer_entry(
    binding:          u32,
    visibility:       u64,
    binding_type:     u32,
    min_binding_size: u64 = 0,
) -> BindGroupLayoutEntry {
    return BindGroupLayoutEntry {
        binding:          binding,
        entry_kind:       BGL_ENTRY_BUFFER,
        visibility:       visibility,
        sub_type:         binding_type,
        min_binding_size: min_binding_size,
        ..
    };
}

fn bgl_sampler_entry(binding: u32, visibility: u64, sampler_type: u32) -> BindGroupLayoutEntry {
    return BindGroupLayoutEntry {
        binding:    binding,
        entry_kind: BGL_ENTRY_SAMPLER,
        visibility: visibility,
        sub_type:   sampler_type,
        ..
    };
}

fn bgl_texture_entry(
    binding:        u32,
    visibility:     u64,
    sample_type:    u32 = TEXTURE_SAMPLE_TYPE_FLOAT,
    view_dimension: u32 = TEXTURE_VIEW_DIMENSION_2D,
) -> BindGroupLayoutEntry {
    return BindGroupLayoutEntry {
        binding:        binding,
        entry_kind:     BGL_ENTRY_TEXTURE,
        visibility:     visibility,
        sub_type:       sample_type,
        view_dimension: view_dimension,
        ..
    };
}

fn bg_buffer_entry(
    binding: u32,
    buf:     Buffer,
    offset:  u64 = 0,
    size:    u64 = WHOLE_SIZE,
) -> BindGroupEntry {
    return BindGroupEntry {
        binding:         binding,
        resource_kind:   BG_RESOURCE_BUFFER,
        resource_handle: buf.handle,
        offset:          offset,
        size:            size,
        ..
    };
}

fn bg_sampler_entry(binding: u32, smp: Sampler) -> BindGroupEntry {
    return BindGroupEntry {
        binding:         binding,
        resource_kind:   BG_RESOURCE_SAMPLER,
        resource_handle: smp.handle,
        ..
    };
}

fn bg_texture_view_entry(binding: u32, view: TextureView) -> BindGroupEntry {
    return BindGroupEntry {
        binding:         binding,
        resource_kind:   BG_RESOURCE_TEXTURE_VIEW,
        resource_handle: view.handle,
        ..
    };
}

fn color_attachment_clear(
    view: TextureView,
    r:    f64 = 0.0,
    g:    f64 = 0.0,
    b:    f64 = 0.0,
    a:    f64 = 1.0,
) -> ColorAttachment {
    return ColorAttachment {
        view_handle: view.handle,
        load_op:     LOAD_OP_CLEAR,
        store_op:    STORE_OP_STORE,
        clear_r:     r,
        clear_g:     g,
        clear_b:     b,
        clear_a:     a,
        ..
    };
}
