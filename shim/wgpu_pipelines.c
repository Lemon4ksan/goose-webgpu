// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 Lemon4ksan

// Shader modules, bind group layouts, pipeline layouts, bind groups,
// compute & render pipelines, and query sets for goose-webgpu.

#include "wgpu_bridge_internal.h"

// Defense(handle_alloc_rollback): releases WGPUShaderModule immediately when
// gw_internal_alloc returns GW_HANDLE_NONE because the 4096-slot table is full.
// Cost: leaked native shader objects exhaust backend driver memory on overflow.
int32_t goose_wgpu_create_shader_module_wgsl(
    uint32_t  device_handle,
    GwBytesRo wgsl_source,
    GwBytesRo label,
    uint32_t *out_handle
) {
    if (!out_handle) {
        return GW_ERR_INVALID_ARG;
    }
    *out_handle = GW_HANDLE_NONE;
    if (!gw_internal_ready()) {
        return GW_ERR_NOT_INIT;
    }
    WGPUDevice dev = (WGPUDevice)gw_internal_get(device_handle, GW_KIND_DEVICE);
    if (!dev) {
        return GW_ERR_INVALID_HANDLE;
    }
    if (wgsl_source.len <= 0 || !wgsl_source.data) {
        return GW_ERR_INVALID_ARG;
    }

    WGPUShaderSourceWGSL wgsl;
    memset(&wgsl, 0, sizeof(wgsl));
    wgsl.chain.sType = WGPUSType_ShaderSourceWGSL;
    wgsl.code        = gw_internal_sv(wgsl_source);

    WGPUShaderModuleDescriptor desc;
    memset(&desc, 0, sizeof(desc));
    desc.nextInChain = &wgsl.chain;
    desc.label       = gw_internal_sv(label);

    WGPUShaderModule mod = gw_internal_api()->wgpuDeviceCreateShaderModule(dev, &desc);
    if (!mod) {
        return GW_ERR_BACKEND;
    }
    uint32_t h = gw_internal_alloc(GW_KIND_SHADER_MODULE, mod);
    if (h == GW_HANDLE_NONE) {
        gw_internal_api()->wgpuShaderModuleRelease(mod);
        return GW_ERR_LIMIT_EXCEEDED;
    }
    *out_handle = h;
    return GW_OK;
}

// Defense(bgl_entry_cap): rejects negative, null-with-nonzero-length, or >64
// bind group layout entry slices before writing into fixed c_entries[64].
// Cost: unvalidated slice counts overflow the stack buffer or dereference NULL.
int32_t goose_wgpu_create_bind_group_layout(
    uint32_t       device_handle,
    GwBglEntriesRo entries,
    GwBytesRo      label,
    uint32_t      *out_handle
) {
    if (!out_handle) {
        return GW_ERR_INVALID_ARG;
    }
    *out_handle = GW_HANDLE_NONE;
    if (!gw_internal_ready()) {
        return GW_ERR_NOT_INIT;
    }
    WGPUDevice dev = (WGPUDevice)gw_internal_get(device_handle, GW_KIND_DEVICE);
    if (!dev) {
        return GW_ERR_INVALID_HANDLE;
    }
    if (entries.len < 0 || (entries.len > 0 && !entries.data) || entries.len > 64) {
        return GW_ERR_INVALID_ARG;
    }

    WGPUBindGroupLayoutEntry c_entries[64];
    memset(c_entries, 0, sizeof(c_entries));
    for (int64_t i = 0; i < entries.len; i++) {
        const GwBindGroupLayoutEntry *src = &entries.data[i];
        WGPUBindGroupLayoutEntry     *dst = &c_entries[i];
        dst->binding    = src->binding;
        dst->visibility = (WGPUShaderStage)src->visibility;
        if (src->entry_kind == 1u) {
            dst->buffer.type             = (WGPUBufferBindingType)src->sub_type;
            dst->buffer.hasDynamicOffset = src->extra_flag ? 1u : 0u;
            dst->buffer.minBindingSize   = src->min_binding_size;
        } else if (src->entry_kind == 2u) {
            dst->sampler.type = (WGPUSamplerBindingType)src->sub_type;
        } else if (src->entry_kind == 3u) {
            dst->texture.sampleType    = (WGPUTextureSampleType)src->sub_type;
            dst->texture.viewDimension = (WGPUTextureViewDimension)src->view_dimension;
            dst->texture.multisampled  = src->extra_flag ? 1u : 0u;
        } else if (src->entry_kind == 4u) {
            dst->storageTexture.access        = (WGPUStorageTextureAccess)src->sub_type;
            dst->storageTexture.format        = (WGPUTextureFormat)src->extra_flag;
            dst->storageTexture.viewDimension = (WGPUTextureViewDimension)src->view_dimension;
        } else {
            return GW_ERR_INVALID_ARG;
        }
    }

    WGPUBindGroupLayoutDescriptor desc;
    memset(&desc, 0, sizeof(desc));
    desc.label      = gw_internal_sv(label);
    desc.entryCount = (size_t)entries.len;
    desc.entries    = entries.len > 0 ? c_entries : NULL;

    WGPUBindGroupLayout bgl = gw_internal_api()->wgpuDeviceCreateBindGroupLayout(dev, &desc);
    if (!bgl) {
        return GW_ERR_BACKEND;
    }
    uint32_t h = gw_internal_alloc(GW_KIND_BIND_GROUP_LAYOUT, bgl);
    if (h == GW_HANDLE_NONE) {
        gw_internal_api()->wgpuBindGroupLayoutRelease(bgl);
        return GW_ERR_LIMIT_EXCEEDED;
    }
    *out_handle = h;
    return GW_OK;
}

int32_t goose_wgpu_create_pipeline_layout(
    uint32_t  device_handle,
    GwU32sRo  bgl_handles,
    GwBytesRo label,
    uint32_t *out_handle
) {
    if (!out_handle) {
        return GW_ERR_INVALID_ARG;
    }
    *out_handle = GW_HANDLE_NONE;
    if (!gw_internal_ready()) {
        return GW_ERR_NOT_INIT;
    }
    WGPUDevice dev = (WGPUDevice)gw_internal_get(device_handle, GW_KIND_DEVICE);
    if (!dev) {
        return GW_ERR_INVALID_HANDLE;
    }
    if (bgl_handles.len < 0 || (bgl_handles.len > 0 && !bgl_handles.data) || bgl_handles.len > 16) {
        return GW_ERR_INVALID_ARG;
    }

    WGPUBindGroupLayout bgls[16];
    for (int64_t i = 0; i < bgl_handles.len; i++) {
        bgls[i] = (WGPUBindGroupLayout)gw_internal_get(bgl_handles.data[i], GW_KIND_BIND_GROUP_LAYOUT);
        if (!bgls[i]) {
            return GW_ERR_INVALID_HANDLE;
        }
    }

    WGPUPipelineLayoutDescriptor desc;
    memset(&desc, 0, sizeof(desc));
    desc.label                = gw_internal_sv(label);
    desc.bindGroupLayoutCount = (size_t)bgl_handles.len;
    desc.bindGroupLayouts     = bgl_handles.len > 0 ? bgls : NULL;

    WGPUPipelineLayout pl = gw_internal_api()->wgpuDeviceCreatePipelineLayout(dev, &desc);
    if (!pl) {
        return GW_ERR_BACKEND;
    }
    uint32_t h = gw_internal_alloc(GW_KIND_PIPELINE_LAYOUT, pl);
    if (h == GW_HANDLE_NONE) {
        gw_internal_api()->wgpuPipelineLayoutRelease(pl);
        return GW_ERR_LIMIT_EXCEEDED;
    }
    *out_handle = h;
    return GW_OK;
}

int32_t goose_wgpu_create_bind_group(
    uint32_t      device_handle,
    uint32_t      layout_handle,
    GwBgEntriesRo entries,
    GwBytesRo     label,
    uint32_t     *out_handle
) {
    if (!out_handle) {
        return GW_ERR_INVALID_ARG;
    }
    *out_handle = GW_HANDLE_NONE;
    if (!gw_internal_ready()) {
        return GW_ERR_NOT_INIT;
    }
    WGPUDevice          dev = (WGPUDevice)gw_internal_get(device_handle, GW_KIND_DEVICE);
    WGPUBindGroupLayout bgl = (WGPUBindGroupLayout)gw_internal_get(layout_handle, GW_KIND_BIND_GROUP_LAYOUT);
    if (!dev || !bgl) {
        return GW_ERR_INVALID_HANDLE;
    }
    if (entries.len < 0 || (entries.len > 0 && !entries.data) || entries.len > 64) {
        return GW_ERR_INVALID_ARG;
    }

    WGPUBindGroupEntry c_entries[64];
    memset(c_entries, 0, sizeof(c_entries));
    for (int64_t i = 0; i < entries.len; i++) {
        const GwBindGroupEntry *src = &entries.data[i];
        WGPUBindGroupEntry     *dst = &c_entries[i];
        dst->binding = src->binding;
        if (src->resource_kind == 1u) {
            WGPUBuffer b = (WGPUBuffer)gw_internal_get(src->resource_handle, GW_KIND_BUFFER);
            if (!b) { return GW_ERR_INVALID_HANDLE; }
            dst->buffer = b;
            dst->offset = src->offset;
            dst->size   = src->size ? src->size : WGPU_WHOLE_SIZE;
        } else if (src->resource_kind == 2u) {
            WGPUSampler s = (WGPUSampler)gw_internal_get(src->resource_handle, GW_KIND_SAMPLER);
            if (!s) { return GW_ERR_INVALID_HANDLE; }
            dst->sampler = s;
        } else if (src->resource_kind == 3u) {
            WGPUTextureView v = (WGPUTextureView)gw_internal_get(src->resource_handle, GW_KIND_TEXTURE_VIEW);
            if (!v) { return GW_ERR_INVALID_HANDLE; }
            dst->textureView = v;
        } else {
            return GW_ERR_INVALID_ARG;
        }
    }

    WGPUBindGroupDescriptor desc;
    memset(&desc, 0, sizeof(desc));
    desc.label      = gw_internal_sv(label);
    desc.layout     = bgl;
    desc.entryCount = (size_t)entries.len;
    desc.entries    = entries.len > 0 ? c_entries : NULL;

    WGPUBindGroup bg = gw_internal_api()->wgpuDeviceCreateBindGroup(dev, &desc);
    if (!bg) {
        return GW_ERR_BACKEND;
    }
    uint32_t h = gw_internal_alloc(GW_KIND_BIND_GROUP, bg);
    if (h == GW_HANDLE_NONE) {
        gw_internal_api()->wgpuBindGroupRelease(bg);
        return GW_ERR_LIMIT_EXCEEDED;
    }
    *out_handle = h;
    return GW_OK;
}

int32_t goose_wgpu_create_compute_pipeline(
    uint32_t  device_handle,
    uint32_t  layout_handle,
    uint32_t  shader_handle,
    GwBytesRo entry_point,
    GwBytesRo label,
    uint32_t *out_handle
) {
    if (!out_handle) {
        return GW_ERR_INVALID_ARG;
    }
    *out_handle = GW_HANDLE_NONE;
    if (!gw_internal_ready()) {
        return GW_ERR_NOT_INIT;
    }
    WGPUDevice       dev = (WGPUDevice)gw_internal_get(device_handle, GW_KIND_DEVICE);
    WGPUShaderModule mod = (WGPUShaderModule)gw_internal_get(shader_handle, GW_KIND_SHADER_MODULE);
    if (!dev || !mod) {
        return GW_ERR_INVALID_HANDLE;
    }
    WGPUPipelineLayout pl = NULL;
    if (layout_handle != GW_HANDLE_NONE) {
        pl = (WGPUPipelineLayout)gw_internal_get(layout_handle, GW_KIND_PIPELINE_LAYOUT);
        if (!pl) {
            return GW_ERR_INVALID_HANDLE;
        }
    }

    WGPUComputePipelineDescriptor desc;
    memset(&desc, 0, sizeof(desc));
    desc.label              = gw_internal_sv(label);
    desc.layout             = pl;
    desc.compute.module     = mod;
    desc.compute.entryPoint = gw_internal_sv(entry_point);

    WGPUComputePipeline pipe = gw_internal_api()->wgpuDeviceCreateComputePipeline(dev, &desc);
    if (!pipe) {
        return GW_ERR_BACKEND;
    }
    uint32_t h = gw_internal_alloc(GW_KIND_COMPUTE_PIPELINE, pipe);
    if (h == GW_HANDLE_NONE) {
        gw_internal_api()->wgpuComputePipelineRelease(pipe);
        return GW_ERR_LIMIT_EXCEEDED;
    }
    *out_handle = h;
    return GW_OK;
}

int32_t goose_wgpu_compute_pipeline_get_bind_group_layout(
    uint32_t  pipeline_handle,
    uint32_t  group_index,
    uint32_t *out_handle
) {
    if (!out_handle) {
        return GW_ERR_INVALID_ARG;
    }
    *out_handle = GW_HANDLE_NONE;
    if (!gw_internal_ready()) {
        return GW_ERR_NOT_INIT;
    }
    WGPUComputePipeline pipe = (WGPUComputePipeline)gw_internal_get(
        pipeline_handle, GW_KIND_COMPUTE_PIPELINE);
    if (!pipe) {
        return GW_ERR_INVALID_HANDLE;
    }
    WGPUBindGroupLayout bgl = gw_internal_api()->wgpuComputePipelineGetBindGroupLayout(pipe, group_index);
    if (!bgl) {
        return GW_ERR_BACKEND;
    }
    uint32_t h = gw_internal_alloc(GW_KIND_BIND_GROUP_LAYOUT, bgl);
    if (h == GW_HANDLE_NONE) {
        gw_internal_api()->wgpuBindGroupLayoutRelease(bgl);
        return GW_ERR_LIMIT_EXCEEDED;
    }
    *out_handle = h;
    return GW_OK;
}

int32_t goose_wgpu_create_render_pipeline(
    uint32_t                    device_handle,
    const GwRenderPipelineDesc *in_desc,
    GwBytesRo                   vertex_entry,
    GwBytesRo                   fragment_entry,
    GwVertexBuffersRo           vertex_buffers,
    GwVertexAttrsRo             vertex_attrs,
    GwColorTargetsRo            color_targets,
    GwBytesRo                   label,
    uint32_t                   *out_handle
) {
    if (!out_handle || !in_desc) {
        return GW_ERR_INVALID_ARG;
    }
    *out_handle = GW_HANDLE_NONE;
    if (!gw_internal_ready()) {
        return GW_ERR_NOT_INIT;
    }
    WGPUDevice       dev   = (WGPUDevice)gw_internal_get(device_handle, GW_KIND_DEVICE);
    WGPUShaderModule vmod  = (WGPUShaderModule)gw_internal_get(in_desc->vertex_module, GW_KIND_SHADER_MODULE);
    if (!dev || !vmod) {
        return GW_ERR_INVALID_HANDLE;
    }
    WGPUPipelineLayout pl = NULL;
    if (in_desc->layout_handle != GW_HANDLE_NONE) {
        pl = (WGPUPipelineLayout)gw_internal_get(in_desc->layout_handle, GW_KIND_PIPELINE_LAYOUT);
        if (!pl) {
            return GW_ERR_INVALID_HANDLE;
        }
    }
    WGPUShaderModule fmod = NULL;
    if (in_desc->fragment_module != GW_HANDLE_NONE) {
        fmod = (WGPUShaderModule)gw_internal_get(in_desc->fragment_module, GW_KIND_SHADER_MODULE);
        if (!fmod) {
            return GW_ERR_INVALID_HANDLE;
        }
    }
    if (vertex_buffers.len < 0 || vertex_buffers.len > 16 ||
        vertex_attrs.len < 0 || vertex_attrs.len > 64 ||
        color_targets.len < 0 || color_targets.len > 8) {
        return GW_ERR_INVALID_ARG;
    }

    WGPUVertexAttribute c_attrs[64];
    memset(c_attrs, 0, sizeof(c_attrs));
    for (int64_t i = 0; i < vertex_attrs.len; i++) {
        c_attrs[i].format         = (WGPUVertexFormat)vertex_attrs.data[i].format;
        c_attrs[i].offset         = vertex_attrs.data[i].offset;
        c_attrs[i].shaderLocation = vertex_attrs.data[i].shader_location;
    }

    WGPUVertexBufferLayout c_vbufs[16];
    memset(c_vbufs, 0, sizeof(c_vbufs));
    for (int64_t i = 0; i < vertex_buffers.len; i++) {
        uint32_t start = vertex_buffers.data[i].attr_start;
        uint32_t count = vertex_buffers.data[i].attr_count;
        if ((int64_t)start + (int64_t)count > vertex_attrs.len) {
            return GW_ERR_INVALID_ARG;
        }
        c_vbufs[i].stepMode       = (WGPUVertexStepMode)vertex_buffers.data[i].step_mode;
        c_vbufs[i].arrayStride    = vertex_buffers.data[i].array_stride;
        c_vbufs[i].attributeCount = (size_t)count;
        c_vbufs[i].attributes     = count > 0u ? &c_attrs[start] : NULL;
    }

    WGPUBlendState       c_blends[8];
    WGPUColorTargetState c_targets[8];
    memset(c_blends, 0, sizeof(c_blends));
    memset(c_targets, 0, sizeof(c_targets));
    for (int64_t i = 0; i < color_targets.len; i++) {
        const GwColorTargetState *src = &color_targets.data[i];
        c_targets[i].format    = (WGPUTextureFormat)src->format;
        c_targets[i].writeMask = (WGPUColorWriteMask)src->write_mask;
        if (src->blend_enabled) {
            c_blends[i].color.operation = (WGPUBlendOperation)src->color_op;
            c_blends[i].color.srcFactor = (WGPUBlendFactor)src->color_src_factor;
            c_blends[i].color.dstFactor = (WGPUBlendFactor)src->color_dst_factor;
            c_blends[i].alpha.operation = (WGPUBlendOperation)src->alpha_op;
            c_blends[i].alpha.srcFactor = (WGPUBlendFactor)src->alpha_src_factor;
            c_blends[i].alpha.dstFactor = (WGPUBlendFactor)src->alpha_dst_factor;
            c_targets[i].blend          = &c_blends[i];
        }
    }

    WGPUDepthStencilState c_depth;
    memset(&c_depth, 0, sizeof(c_depth));
    if (in_desc->has_depth_stencil) {
        c_depth.format            = (WGPUTextureFormat)in_desc->depth_format;
        c_depth.depthWriteEnabled = in_desc->depth_write_enabled ? WGPUOptionalBool_True : WGPUOptionalBool_False;
        c_depth.depthCompare      = (WGPUCompareFunction)in_desc->depth_compare;
        c_depth.stencilReadMask   = 0xFFFFFFFFu;
        c_depth.stencilWriteMask  = 0xFFFFFFFFu;
    }

    WGPUFragmentState c_frag;
    memset(&c_frag, 0, sizeof(c_frag));
    if (fmod) {
        c_frag.module      = fmod;
        c_frag.entryPoint  = gw_internal_sv(fragment_entry);
        c_frag.targetCount = (size_t)color_targets.len;
        c_frag.targets     = color_targets.len > 0 ? c_targets : NULL;
    }

    WGPURenderPipelineDescriptor desc;
    memset(&desc, 0, sizeof(desc));
    desc.label                    = gw_internal_sv(label);
    desc.layout                   = pl;
    desc.vertex.module            = vmod;
    desc.vertex.entryPoint        = gw_internal_sv(vertex_entry);
    desc.vertex.bufferCount       = (size_t)vertex_buffers.len;
    desc.vertex.buffers           = vertex_buffers.len > 0 ? c_vbufs : NULL;
    desc.primitive.topology       = (WGPUPrimitiveTopology)in_desc->topology;
    desc.primitive.stripIndexFormat = (WGPUIndexFormat)in_desc->strip_index_format;
    desc.primitive.frontFace      = (WGPUFrontFace)in_desc->front_face;
    desc.primitive.cullMode       = (WGPUCullMode)in_desc->cull_mode;
    desc.depthStencil             = in_desc->has_depth_stencil ? &c_depth : NULL;
    desc.multisample.count        = in_desc->sample_count ? in_desc->sample_count : 1u;
    desc.multisample.mask         = in_desc->sample_mask ? in_desc->sample_mask : 0xFFFFFFFFu;
    desc.multisample.alphaToCoverageEnabled = in_desc->alpha_to_coverage ? 1u : 0u;
    desc.fragment                 = fmod ? &c_frag : NULL;

    WGPURenderPipeline pipe = gw_internal_api()->wgpuDeviceCreateRenderPipeline(dev, &desc);
    if (!pipe) {
        return GW_ERR_BACKEND;
    }
    uint32_t h = gw_internal_alloc(GW_KIND_RENDER_PIPELINE, pipe);
    if (h == GW_HANDLE_NONE) {
        gw_internal_api()->wgpuRenderPipelineRelease(pipe);
        return GW_ERR_LIMIT_EXCEEDED;
    }
    *out_handle = h;
    return GW_OK;
}

// Defense(handle_alloc_rollback): releases the WGPUBindGroupLayout returned by
// wgpuRenderPipelineGetBindGroupLayout if no generational handle slot is free.
// Cost: pool exhaustion leaks native bind group layout handles in wgpu-native.
int32_t goose_wgpu_render_pipeline_get_bind_group_layout(
    uint32_t  pipeline_handle,
    uint32_t  group_index,
    uint32_t *out_handle
) {
    if (!out_handle) {
        return GW_ERR_INVALID_ARG;
    }
    *out_handle = GW_HANDLE_NONE;
    if (!gw_internal_ready()) {
        return GW_ERR_NOT_INIT;
    }
    WGPURenderPipeline pipe = (WGPURenderPipeline)gw_internal_get(
        pipeline_handle, GW_KIND_RENDER_PIPELINE);
    if (!pipe) {
        return GW_ERR_INVALID_HANDLE;
    }
    WGPUBindGroupLayout bgl = gw_internal_api()->wgpuRenderPipelineGetBindGroupLayout(pipe, group_index);
    if (!bgl) {
        return GW_ERR_BACKEND;
    }
    uint32_t h = gw_internal_alloc(GW_KIND_BIND_GROUP_LAYOUT, bgl);
    if (h == GW_HANDLE_NONE) {
        gw_internal_api()->wgpuBindGroupLayoutRelease(bgl);
        return GW_ERR_LIMIT_EXCEEDED;
    }
    *out_handle = h;
    return GW_OK;
}

int32_t goose_wgpu_create_query_set(
    uint32_t  device_handle,
    uint32_t  query_type,
    uint32_t  count,
    GwBytesRo label,
    uint32_t *out_handle
) {
    if (!out_handle || count == 0u) {
        return GW_ERR_INVALID_ARG;
    }
    *out_handle = GW_HANDLE_NONE;
    if (!gw_internal_ready()) {
        return GW_ERR_NOT_INIT;
    }
    WGPUDevice dev = (WGPUDevice)gw_internal_get(device_handle, GW_KIND_DEVICE);
    if (!dev) {
        return GW_ERR_INVALID_HANDLE;
    }
    WGPUQuerySetDescriptor desc;
    memset(&desc, 0, sizeof(desc));
    desc.label = gw_internal_sv(label);
    desc.type  = (WGPUQueryType)query_type;
    desc.count = count;
    WGPUQuerySet qs = gw_internal_api()->wgpuDeviceCreateQuerySet(dev, &desc);
    if (!qs) {
        return GW_ERR_BACKEND;
    }
    uint32_t h = gw_internal_alloc(GW_KIND_QUERY_SET, qs);
    if (h == GW_HANDLE_NONE) {
        gw_internal_api()->wgpuQuerySetRelease(qs);
        return GW_ERR_LIMIT_EXCEEDED;
    }
    *out_handle = h;
    return GW_OK;
}
