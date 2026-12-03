// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 Lemon4ksan

// Command encoders, compute pass encoders, and render pass encoders
// for goose-webgpu.

#include "wgpu_bridge_internal.h"

int32_t goose_wgpu_create_command_encoder(
    uint32_t  device_handle,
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
    WGPUCommandEncoderDescriptor desc;
    memset(&desc, 0, sizeof(desc));
    desc.label = gw_internal_sv(label);
    WGPUCommandEncoder enc = gw_internal_api()->wgpuDeviceCreateCommandEncoder(dev, &desc);
    if (!enc) {
        return GW_ERR_BACKEND;
    }
    uint32_t h = gw_internal_alloc(GW_KIND_COMMAND_ENCODER, enc);
    if (h == GW_HANDLE_NONE) {
        gw_internal_api()->wgpuCommandEncoderRelease(enc);
        return GW_ERR_LIMIT_EXCEEDED;
    }
    *out_handle = h;
    return GW_OK;
}

int32_t goose_wgpu_finish_command_encoder(
    uint32_t  encoder_handle,
    GwBytesRo label,
    uint32_t *out_cmd_buffer
) {
    if (!out_cmd_buffer) {
        return GW_ERR_INVALID_ARG;
    }
    *out_cmd_buffer = GW_HANDLE_NONE;
    if (!gw_internal_ready()) {
        return GW_ERR_NOT_INIT;
    }
    WGPUCommandEncoder enc = (WGPUCommandEncoder)gw_internal_get(
        encoder_handle, GW_KIND_COMMAND_ENCODER);
    if (!enc) {
        return GW_ERR_INVALID_HANDLE;
    }
    WGPUCommandBufferDescriptor desc;
    memset(&desc, 0, sizeof(desc));
    desc.label = gw_internal_sv(label);
    WGPUCommandBuffer cmd = gw_internal_api()->wgpuCommandEncoderFinish(enc, &desc);
    if (!cmd) {
        return GW_ERR_BACKEND;
    }
    uint32_t h = gw_internal_alloc(GW_KIND_COMMAND_BUFFER, cmd);
    if (h == GW_HANDLE_NONE) {
        gw_internal_api()->wgpuCommandBufferRelease(cmd);
        return GW_ERR_LIMIT_EXCEEDED;
    }
    *out_cmd_buffer = h;
    return GW_OK;
}

int32_t goose_wgpu_copy_buffer_to_buffer(
    uint32_t encoder_handle,
    uint32_t src_handle,
    uint64_t src_offset,
    uint32_t dst_handle,
    uint64_t dst_offset,
    uint64_t size
) {
    if (!gw_internal_ready()) {
        return GW_ERR_NOT_INIT;
    }
    WGPUCommandEncoder enc = (WGPUCommandEncoder)gw_internal_get(encoder_handle, GW_KIND_COMMAND_ENCODER);
    WGPUBuffer         src = (WGPUBuffer)gw_internal_get(src_handle, GW_KIND_BUFFER);
    WGPUBuffer         dst = (WGPUBuffer)gw_internal_get(dst_handle, GW_KIND_BUFFER);
    if (!enc || !src || !dst) {
        return GW_ERR_INVALID_HANDLE;
    }
    gw_internal_api()->wgpuCommandEncoderCopyBufferToBuffer(enc, src, src_offset, dst, dst_offset, size);
    return GW_OK;
}

int32_t goose_wgpu_copy_buffer_to_texture(
    uint32_t encoder_handle,
    uint32_t src_buffer,
    uint64_t src_offset,
    uint32_t bytes_per_row,
    uint32_t rows_per_image,
    uint32_t dst_texture,
    uint32_t mip_level,
    uint32_t origin_x,
    uint32_t origin_y,
    uint32_t origin_z,
    uint32_t width,
    uint32_t height,
    uint32_t depth_or_layers
) {
    if (!gw_internal_ready()) {
        return GW_ERR_NOT_INIT;
    }
    WGPUCommandEncoder enc = (WGPUCommandEncoder)gw_internal_get(encoder_handle, GW_KIND_COMMAND_ENCODER);
    WGPUBuffer         buf = (WGPUBuffer)gw_internal_get(src_buffer, GW_KIND_BUFFER);
    WGPUTexture        tex = (WGPUTexture)gw_internal_get(dst_texture, GW_KIND_TEXTURE);
    if (!enc || !buf || !tex) {
        return GW_ERR_INVALID_HANDLE;
    }
    WGPUTexelCopyBufferInfo src;
    memset(&src, 0, sizeof(src));
    src.layout.offset       = src_offset;
    src.layout.bytesPerRow  = bytes_per_row;
    src.layout.rowsPerImage = rows_per_image;
    src.buffer              = buf;

    WGPUTexelCopyTextureInfo dst;
    memset(&dst, 0, sizeof(dst));
    dst.texture  = tex;
    dst.mipLevel = mip_level;
    dst.origin.x = origin_x;
    dst.origin.y = origin_y;
    dst.origin.z = origin_z;
    dst.aspect   = WGPUTextureAspect_All;

    WGPUExtent3D ext = { width, height, depth_or_layers };
    gw_internal_api()->wgpuCommandEncoderCopyBufferToTexture(enc, &src, &dst, &ext);
    return GW_OK;
}

int32_t goose_wgpu_copy_texture_to_buffer(
    uint32_t encoder_handle,
    uint32_t src_texture,
    uint32_t mip_level,
    uint32_t origin_x,
    uint32_t origin_y,
    uint32_t origin_z,
    uint32_t dst_buffer,
    uint64_t dst_offset,
    uint32_t bytes_per_row,
    uint32_t rows_per_image,
    uint32_t width,
    uint32_t height,
    uint32_t depth_or_layers
) {
    if (!gw_internal_ready()) {
        return GW_ERR_NOT_INIT;
    }
    WGPUCommandEncoder enc = (WGPUCommandEncoder)gw_internal_get(encoder_handle, GW_KIND_COMMAND_ENCODER);
    WGPUTexture        tex = (WGPUTexture)gw_internal_get(src_texture, GW_KIND_TEXTURE);
    WGPUBuffer         buf = (WGPUBuffer)gw_internal_get(dst_buffer, GW_KIND_BUFFER);
    if (!enc || !tex || !buf) {
        return GW_ERR_INVALID_HANDLE;
    }
    WGPUTexelCopyTextureInfo src;
    memset(&src, 0, sizeof(src));
    src.texture  = tex;
    src.mipLevel = mip_level;
    src.origin.x = origin_x;
    src.origin.y = origin_y;
    src.origin.z = origin_z;
    src.aspect   = WGPUTextureAspect_All;

    WGPUTexelCopyBufferInfo dst;
    memset(&dst, 0, sizeof(dst));
    dst.layout.offset       = dst_offset;
    dst.layout.bytesPerRow  = bytes_per_row;
    dst.layout.rowsPerImage = rows_per_image;
    dst.buffer              = buf;

    WGPUExtent3D ext = { width, height, depth_or_layers };
    gw_internal_api()->wgpuCommandEncoderCopyTextureToBuffer(enc, &src, &dst, &ext);
    return GW_OK;
}

int32_t goose_wgpu_copy_texture_to_texture(
    uint32_t encoder_handle,
    uint32_t src_texture,
    uint32_t src_mip,
    uint32_t dst_texture,
    uint32_t dst_mip,
    uint32_t width,
    uint32_t height,
    uint32_t depth_or_layers
) {
    if (!gw_internal_ready()) {
        return GW_ERR_NOT_INIT;
    }
    WGPUCommandEncoder enc = (WGPUCommandEncoder)gw_internal_get(encoder_handle, GW_KIND_COMMAND_ENCODER);
    WGPUTexture        src = (WGPUTexture)gw_internal_get(src_texture, GW_KIND_TEXTURE);
    WGPUTexture        dst = (WGPUTexture)gw_internal_get(dst_texture, GW_KIND_TEXTURE);
    if (!enc || !src || !dst) {
        return GW_ERR_INVALID_HANDLE;
    }
    WGPUTexelCopyTextureInfo s;
    memset(&s, 0, sizeof(s));
    s.texture  = src;
    s.mipLevel = src_mip;
    s.aspect   = WGPUTextureAspect_All;

    WGPUTexelCopyTextureInfo d;
    memset(&d, 0, sizeof(d));
    d.texture  = dst;
    d.mipLevel = dst_mip;
    d.aspect   = WGPUTextureAspect_All;

    WGPUExtent3D ext = { width, height, depth_or_layers };
    gw_internal_api()->wgpuCommandEncoderCopyTextureToTexture(enc, &s, &d, &ext);
    return GW_OK;
}

int32_t goose_wgpu_clear_buffer(
    uint32_t encoder_handle, uint32_t buffer_handle, uint64_t offset, uint64_t size
) {
    if (!gw_internal_ready()) {
        return GW_ERR_NOT_INIT;
    }
    WGPUCommandEncoder enc = (WGPUCommandEncoder)gw_internal_get(encoder_handle, GW_KIND_COMMAND_ENCODER);
    WGPUBuffer         buf = (WGPUBuffer)gw_internal_get(buffer_handle, GW_KIND_BUFFER);
    if (!enc || !buf) {
        return GW_ERR_INVALID_HANDLE;
    }
    gw_internal_api()->wgpuCommandEncoderClearBuffer(enc, buf, offset, size);
    return GW_OK;
}

int32_t goose_wgpu_resolve_query_set(
    uint32_t encoder_handle,
    uint32_t query_set_handle,
    uint32_t first_query,
    uint32_t query_count,
    uint32_t dst_buffer,
    uint64_t dst_offset
) {
    if (!gw_internal_ready()) {
        return GW_ERR_NOT_INIT;
    }
    WGPUCommandEncoder enc = (WGPUCommandEncoder)gw_internal_get(encoder_handle, GW_KIND_COMMAND_ENCODER);
    WGPUQuerySet       qs  = (WGPUQuerySet)gw_internal_get(query_set_handle, GW_KIND_QUERY_SET);
    WGPUBuffer         buf = (WGPUBuffer)gw_internal_get(dst_buffer, GW_KIND_BUFFER);
    if (!enc || !qs || !buf) {
        return GW_ERR_INVALID_HANDLE;
    }
    gw_internal_api()->wgpuCommandEncoderResolveQuerySet(enc, qs, first_query, query_count, buf, dst_offset);
    return GW_OK;
}

// ============================================================================
// Compute Pass Encoder
// ============================================================================

int32_t goose_wgpu_begin_compute_pass(
    uint32_t  encoder_handle,
    GwBytesRo label,
    uint32_t *out_pass
) {
    if (!out_pass) {
        return GW_ERR_INVALID_ARG;
    }
    *out_pass = GW_HANDLE_NONE;
    if (!gw_internal_ready()) {
        return GW_ERR_NOT_INIT;
    }
    WGPUCommandEncoder enc = (WGPUCommandEncoder)gw_internal_get(encoder_handle, GW_KIND_COMMAND_ENCODER);
    if (!enc) {
        return GW_ERR_INVALID_HANDLE;
    }
    WGPUComputePassDescriptor desc;
    memset(&desc, 0, sizeof(desc));
    desc.label = gw_internal_sv(label);
    WGPUComputePassEncoder pass = gw_internal_api()->wgpuCommandEncoderBeginComputePass(enc, &desc);
    if (!pass) {
        return GW_ERR_BACKEND;
    }
    uint32_t h = gw_internal_alloc(GW_KIND_COMPUTE_PASS, pass);
    if (h == GW_HANDLE_NONE) {
        gw_internal_api()->wgpuComputePassEncoderRelease(pass);
        return GW_ERR_LIMIT_EXCEEDED;
    }
    *out_pass = h;
    return GW_OK;
}

int32_t goose_wgpu_compute_pass_set_pipeline(uint32_t pass_handle, uint32_t pipeline_handle) {
    if (!gw_internal_ready()) {
        return GW_ERR_NOT_INIT;
    }
    WGPUComputePassEncoder pass = (WGPUComputePassEncoder)gw_internal_get(pass_handle, GW_KIND_COMPUTE_PASS);
    WGPUComputePipeline    pipe = (WGPUComputePipeline)gw_internal_get(pipeline_handle, GW_KIND_COMPUTE_PIPELINE);
    if (!pass || !pipe) {
        return GW_ERR_INVALID_HANDLE;
    }
    gw_internal_api()->wgpuComputePassEncoderSetPipeline(pass, pipe);
    return GW_OK;
}

int32_t goose_wgpu_compute_pass_set_bind_group(
    uint32_t pass_handle, uint32_t group_index, uint32_t bg_handle, GwU32sRo dynamic_offsets
) {
    if (!gw_internal_ready()) {
        return GW_ERR_NOT_INIT;
    }
    WGPUComputePassEncoder pass = (WGPUComputePassEncoder)gw_internal_get(pass_handle, GW_KIND_COMPUTE_PASS);
    WGPUBindGroup          bg   = (WGPUBindGroup)gw_internal_get(bg_handle, GW_KIND_BIND_GROUP);
    if (!pass || !bg) {
        return GW_ERR_INVALID_HANDLE;
    }
    if (dynamic_offsets.len < 0 || (dynamic_offsets.len > 0 && !dynamic_offsets.data)) {
        return GW_ERR_INVALID_ARG;
    }
    gw_internal_api()->wgpuComputePassEncoderSetBindGroup(
        pass, group_index, bg, (size_t)dynamic_offsets.len, dynamic_offsets.data);
    return GW_OK;
}

int32_t goose_wgpu_compute_pass_dispatch(
    uint32_t pass_handle, uint32_t x, uint32_t y, uint32_t z
) {
    if (!gw_internal_ready()) {
        return GW_ERR_NOT_INIT;
    }
    WGPUComputePassEncoder pass = (WGPUComputePassEncoder)gw_internal_get(pass_handle, GW_KIND_COMPUTE_PASS);
    if (!pass) {
        return GW_ERR_INVALID_HANDLE;
    }
    gw_internal_api()->wgpuComputePassEncoderDispatchWorkgroups(pass, x, y, z);
    return GW_OK;
}

int32_t goose_wgpu_compute_pass_dispatch_indirect(
    uint32_t pass_handle, uint32_t indirect_buffer, uint64_t indirect_offset
) {
    if (!gw_internal_ready()) {
        return GW_ERR_NOT_INIT;
    }
    WGPUComputePassEncoder pass = (WGPUComputePassEncoder)gw_internal_get(pass_handle, GW_KIND_COMPUTE_PASS);
    WGPUBuffer             buf  = (WGPUBuffer)gw_internal_get(indirect_buffer, GW_KIND_BUFFER);
    if (!pass || !buf) {
        return GW_ERR_INVALID_HANDLE;
    }
    gw_internal_api()->wgpuComputePassEncoderDispatchWorkgroupsIndirect(pass, buf, indirect_offset);
    return GW_OK;
}

int32_t goose_wgpu_compute_pass_end(uint32_t pass_handle) {
    if (!gw_internal_ready()) {
        return GW_ERR_NOT_INIT;
    }
    WGPUComputePassEncoder pass = (WGPUComputePassEncoder)gw_internal_get(pass_handle, GW_KIND_COMPUTE_PASS);
    if (!pass) {
        return GW_ERR_INVALID_HANDLE;
    }
    gw_internal_api()->wgpuComputePassEncoderEnd(pass);
    gw_internal_free_slot(pass_handle, GW_KIND_COMPUTE_PASS);
    gw_internal_api()->wgpuComputePassEncoderRelease(pass);
    return GW_OK;
}

// ============================================================================
// Render Pass Encoder
// ============================================================================

int32_t goose_wgpu_begin_render_pass(
    uint32_t                        encoder_handle,
    GwColorAttachmentsRo            colors,
    const GwDepthStencilAttachment *depth_stencil,
    int32_t                         has_depth_stencil,
    GwBytesRo                       label,
    uint32_t                       *out_pass
) {
    if (!out_pass) {
        return GW_ERR_INVALID_ARG;
    }
    *out_pass = GW_HANDLE_NONE;
    if (!gw_internal_ready()) {
        return GW_ERR_NOT_INIT;
    }
    WGPUCommandEncoder enc = (WGPUCommandEncoder)gw_internal_get(encoder_handle, GW_KIND_COMMAND_ENCODER);
    if (!enc) {
        return GW_ERR_INVALID_HANDLE;
    }
    if (colors.len < 0 || colors.len > 8 || (colors.len > 0 && !colors.data)) {
        return GW_ERR_INVALID_ARG;
    }

    WGPURenderPassColorAttachment c_colors[8];
    memset(c_colors, 0, sizeof(c_colors));
    for (int64_t i = 0; i < colors.len; i++) {
        const GwColorAttachment *src = &colors.data[i];
        WGPUTextureView view = (WGPUTextureView)gw_internal_get(src->view_handle, GW_KIND_TEXTURE_VIEW);
        if (!view) {
            return GW_ERR_INVALID_HANDLE;
        }
        WGPUTextureView resolve = NULL;
        if (src->resolve_target_handle != GW_HANDLE_NONE) {
            resolve = (WGPUTextureView)gw_internal_get(src->resolve_target_handle, GW_KIND_TEXTURE_VIEW);
            if (!resolve) {
                return GW_ERR_INVALID_HANDLE;
            }
        }
        c_colors[i].view          = view;
        c_colors[i].depthSlice    = WGPU_DEPTH_SLICE_UNDEFINED;
        c_colors[i].resolveTarget = resolve;
        c_colors[i].loadOp        = (WGPULoadOp)src->load_op;
        c_colors[i].storeOp       = (WGPUStoreOp)src->store_op;
        c_colors[i].clearValue.r  = src->clear_r;
        c_colors[i].clearValue.g  = src->clear_g;
        c_colors[i].clearValue.b  = src->clear_b;
        c_colors[i].clearValue.a  = src->clear_a;
    }

    WGPURenderPassDepthStencilAttachment c_ds;
    memset(&c_ds, 0, sizeof(c_ds));
    if (has_depth_stencil && depth_stencil) {
        WGPUTextureView ds_view = (WGPUTextureView)gw_internal_get(
            depth_stencil->view_handle, GW_KIND_TEXTURE_VIEW);
        if (!ds_view) {
            return GW_ERR_INVALID_HANDLE;
        }
        c_ds.view              = ds_view;
        c_ds.depthLoadOp       = (WGPULoadOp)depth_stencil->depth_load_op;
        c_ds.depthStoreOp      = (WGPUStoreOp)depth_stencil->depth_store_op;
        c_ds.depthClearValue   = depth_stencil->depth_clear_value;
        c_ds.depthReadOnly     = depth_stencil->depth_read_only ? 1u : 0u;
        c_ds.stencilLoadOp     = (WGPULoadOp)depth_stencil->stencil_load_op;
        c_ds.stencilStoreOp    = (WGPUStoreOp)depth_stencil->stencil_store_op;
        c_ds.stencilClearValue = depth_stencil->stencil_clear_value;
        c_ds.stencilReadOnly   = depth_stencil->stencil_read_only ? 1u : 0u;
    }

    WGPURenderPassDescriptor desc;
    memset(&desc, 0, sizeof(desc));
    desc.label                  = gw_internal_sv(label);
    desc.colorAttachmentCount   = (size_t)colors.len;
    desc.colorAttachments       = colors.len > 0 ? c_colors : NULL;
    desc.depthStencilAttachment = (has_depth_stencil && depth_stencil) ? &c_ds : NULL;

    WGPURenderPassEncoder pass = gw_internal_api()->wgpuCommandEncoderBeginRenderPass(enc, &desc);
    if (!pass) {
        return GW_ERR_BACKEND;
    }
    uint32_t h = gw_internal_alloc(GW_KIND_RENDER_PASS, pass);
    if (h == GW_HANDLE_NONE) {
        gw_internal_api()->wgpuRenderPassEncoderRelease(pass);
        return GW_ERR_LIMIT_EXCEEDED;
    }
    *out_pass = h;
    return GW_OK;
}

int32_t goose_wgpu_render_pass_set_pipeline(uint32_t pass_handle, uint32_t pipeline_handle) {
    if (!gw_internal_ready()) {
        return GW_ERR_NOT_INIT;
    }
    WGPURenderPassEncoder pass = (WGPURenderPassEncoder)gw_internal_get(pass_handle, GW_KIND_RENDER_PASS);
    WGPURenderPipeline    pipe = (WGPURenderPipeline)gw_internal_get(pipeline_handle, GW_KIND_RENDER_PIPELINE);
    if (!pass || !pipe) {
        return GW_ERR_INVALID_HANDLE;
    }
    gw_internal_api()->wgpuRenderPassEncoderSetPipeline(pass, pipe);
    return GW_OK;
}

int32_t goose_wgpu_render_pass_set_bind_group(
    uint32_t pass_handle, uint32_t group_index, uint32_t bg_handle, GwU32sRo dynamic_offsets
) {
    if (!gw_internal_ready()) {
        return GW_ERR_NOT_INIT;
    }
    WGPURenderPassEncoder pass = (WGPURenderPassEncoder)gw_internal_get(pass_handle, GW_KIND_RENDER_PASS);
    WGPUBindGroup         bg   = (WGPUBindGroup)gw_internal_get(bg_handle, GW_KIND_BIND_GROUP);
    if (!pass || !bg) {
        return GW_ERR_INVALID_HANDLE;
    }
    if (dynamic_offsets.len < 0 || (dynamic_offsets.len > 0 && !dynamic_offsets.data)) {
        return GW_ERR_INVALID_ARG;
    }
    gw_internal_api()->wgpuRenderPassEncoderSetBindGroup(
        pass, group_index, bg, (size_t)dynamic_offsets.len, dynamic_offsets.data);
    return GW_OK;
}

int32_t goose_wgpu_render_pass_set_vertex_buffer(
    uint32_t pass_handle, uint32_t slot, uint32_t buf_handle, uint64_t offset, uint64_t size
) {
    if (!gw_internal_ready()) {
        return GW_ERR_NOT_INIT;
    }
    WGPURenderPassEncoder pass = (WGPURenderPassEncoder)gw_internal_get(pass_handle, GW_KIND_RENDER_PASS);
    WGPUBuffer            buf  = (WGPUBuffer)gw_internal_get(buf_handle, GW_KIND_BUFFER);
    if (!pass || !buf) {
        return GW_ERR_INVALID_HANDLE;
    }
    gw_internal_api()->wgpuRenderPassEncoderSetVertexBuffer(pass, slot, buf, offset, size);
    return GW_OK;
}

int32_t goose_wgpu_render_pass_set_index_buffer(
    uint32_t pass_handle, uint32_t buf_handle, uint32_t index_format, uint64_t offset, uint64_t size
) {
    if (!gw_internal_ready()) {
        return GW_ERR_NOT_INIT;
    }
    WGPURenderPassEncoder pass = (WGPURenderPassEncoder)gw_internal_get(pass_handle, GW_KIND_RENDER_PASS);
    WGPUBuffer            buf  = (WGPUBuffer)gw_internal_get(buf_handle, GW_KIND_BUFFER);
    if (!pass || !buf) {
        return GW_ERR_INVALID_HANDLE;
    }
    gw_internal_api()->wgpuRenderPassEncoderSetIndexBuffer(
        pass, buf, (WGPUIndexFormat)index_format, offset, size);
    return GW_OK;
}

int32_t goose_wgpu_render_pass_set_viewport(
    uint32_t pass_handle, float x, float y, float w, float h, float min_d, float max_d
) {
    if (!gw_internal_ready()) {
        return GW_ERR_NOT_INIT;
    }
    WGPURenderPassEncoder pass = (WGPURenderPassEncoder)gw_internal_get(pass_handle, GW_KIND_RENDER_PASS);
    if (!pass) {
        return GW_ERR_INVALID_HANDLE;
    }
    gw_internal_api()->wgpuRenderPassEncoderSetViewport(pass, x, y, w, h, min_d, max_d);
    return GW_OK;
}

int32_t goose_wgpu_render_pass_set_scissor_rect(
    uint32_t pass_handle, uint32_t x, uint32_t y, uint32_t w, uint32_t h
) {
    if (!gw_internal_ready()) {
        return GW_ERR_NOT_INIT;
    }
    WGPURenderPassEncoder pass = (WGPURenderPassEncoder)gw_internal_get(pass_handle, GW_KIND_RENDER_PASS);
    if (!pass) {
        return GW_ERR_INVALID_HANDLE;
    }
    gw_internal_api()->wgpuRenderPassEncoderSetScissorRect(pass, x, y, w, h);
    return GW_OK;
}

int32_t goose_wgpu_render_pass_set_blend_constant(
    uint32_t pass_handle, double r, double g, double b, double a
) {
    if (!gw_internal_ready()) {
        return GW_ERR_NOT_INIT;
    }
    WGPURenderPassEncoder pass = (WGPURenderPassEncoder)gw_internal_get(pass_handle, GW_KIND_RENDER_PASS);
    if (!pass) {
        return GW_ERR_INVALID_HANDLE;
    }
    WGPUColor c = { r, g, b, a };
    gw_internal_api()->wgpuRenderPassEncoderSetBlendConstant(pass, &c);
    return GW_OK;
}

int32_t goose_wgpu_render_pass_set_stencil_reference(uint32_t pass_handle, uint32_t ref) {
    if (!gw_internal_ready()) {
        return GW_ERR_NOT_INIT;
    }
    WGPURenderPassEncoder pass = (WGPURenderPassEncoder)gw_internal_get(pass_handle, GW_KIND_RENDER_PASS);
    if (!pass) {
        return GW_ERR_INVALID_HANDLE;
    }
    gw_internal_api()->wgpuRenderPassEncoderSetStencilReference(pass, ref);
    return GW_OK;
}

int32_t goose_wgpu_render_pass_draw(
    uint32_t pass_handle,
    uint32_t vertex_count,
    uint32_t instance_count,
    uint32_t first_vertex,
    uint32_t first_instance
) {
    if (!gw_internal_ready()) {
        return GW_ERR_NOT_INIT;
    }
    WGPURenderPassEncoder pass = (WGPURenderPassEncoder)gw_internal_get(pass_handle, GW_KIND_RENDER_PASS);
    if (!pass) {
        return GW_ERR_INVALID_HANDLE;
    }
    gw_internal_api()->wgpuRenderPassEncoderDraw(
        pass, vertex_count, instance_count, first_vertex, first_instance);
    return GW_OK;
}

int32_t goose_wgpu_render_pass_draw_indexed(
    uint32_t pass_handle,
    uint32_t index_count,
    uint32_t instance_count,
    uint32_t first_index,
    int32_t  base_vertex,
    uint32_t first_instance
) {
    if (!gw_internal_ready()) {
        return GW_ERR_NOT_INIT;
    }
    WGPURenderPassEncoder pass = (WGPURenderPassEncoder)gw_internal_get(pass_handle, GW_KIND_RENDER_PASS);
    if (!pass) {
        return GW_ERR_INVALID_HANDLE;
    }
    gw_internal_api()->wgpuRenderPassEncoderDrawIndexed(
        pass, index_count, instance_count, first_index, base_vertex, first_instance);
    return GW_OK;
}

int32_t goose_wgpu_render_pass_draw_indirect(
    uint32_t pass_handle, uint32_t indirect_buffer, uint64_t indirect_offset
) {
    if (!gw_internal_ready()) {
        return GW_ERR_NOT_INIT;
    }
    WGPURenderPassEncoder pass = (WGPURenderPassEncoder)gw_internal_get(pass_handle, GW_KIND_RENDER_PASS);
    WGPUBuffer            buf  = (WGPUBuffer)gw_internal_get(indirect_buffer, GW_KIND_BUFFER);
    if (!pass || !buf) {
        return GW_ERR_INVALID_HANDLE;
    }
    gw_internal_api()->wgpuRenderPassEncoderDrawIndirect(pass, buf, indirect_offset);
    return GW_OK;
}

int32_t goose_wgpu_render_pass_draw_indexed_indirect(
    uint32_t pass_handle, uint32_t indirect_buffer, uint64_t indirect_offset
) {
    if (!gw_internal_ready()) {
        return GW_ERR_NOT_INIT;
    }
    WGPURenderPassEncoder pass = (WGPURenderPassEncoder)gw_internal_get(pass_handle, GW_KIND_RENDER_PASS);
    WGPUBuffer            buf  = (WGPUBuffer)gw_internal_get(indirect_buffer, GW_KIND_BUFFER);
    if (!pass || !buf) {
        return GW_ERR_INVALID_HANDLE;
    }
    gw_internal_api()->wgpuRenderPassEncoderDrawIndexedIndirect(pass, buf, indirect_offset);
    return GW_OK;
}

int32_t goose_wgpu_render_pass_end(uint32_t pass_handle) {
    if (!gw_internal_ready()) {
        return GW_ERR_NOT_INIT;
    }
    WGPURenderPassEncoder pass = (WGPURenderPassEncoder)gw_internal_get(pass_handle, GW_KIND_RENDER_PASS);
    if (!pass) {
        return GW_ERR_INVALID_HANDLE;
    }
    gw_internal_api()->wgpuRenderPassEncoderEnd(pass);
    gw_internal_free_slot(pass_handle, GW_KIND_RENDER_PASS);
    gw_internal_api()->wgpuRenderPassEncoderRelease(pass);
    return GW_OK;
}
