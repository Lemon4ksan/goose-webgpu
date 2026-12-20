// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 Lemon4ksan

// Buffers, textures, texture views, samplers, queue transfers, and RGBA readback.
namespace webgpu;

import .constants;
import .types;
import .device;

extern fn native_wgpu_create_buffer(
    device_handle:      u32,
    size:               u64,
    usage:              u64,
    mapped_at_creation: i32,
    label:              const u8[:],
    out_handle:         u32&,
) -> i32 = "goose_wgpu_create_buffer";
extern fn native_wgpu_buffer_destroy(buffer_handle: u32) = "goose_wgpu_buffer_destroy";
extern fn native_wgpu_buffer_size(buffer_handle: u32) -> u64 = "goose_wgpu_buffer_size";
extern fn native_wgpu_buffer_usage(buffer_handle: u32) -> u64 = "goose_wgpu_buffer_usage";
extern fn native_wgpu_buffer_write_mapped(
    buffer_handle: u32,
    offset:        u64,
    data:          const u8[:],
) -> i32 = "goose_wgpu_buffer_write_mapped";
extern fn native_wgpu_buffer_unmap(buffer_handle: u32) -> i32 = "goose_wgpu_buffer_unmap";
extern fn native_wgpu_buffer_read_sync(
    device_handle: u32,
    buffer_handle: u32,
    offset:        u64,
    dst:           u8[:],
) -> i32 = "goose_wgpu_buffer_read_sync";

extern fn native_wgpu_queue_write_buffer(
    queue_handle:  u32,
    buffer_handle: u32,
    offset:        u64,
    data:          const u8[:],
) -> i32 = "goose_wgpu_queue_write_buffer";
extern fn native_wgpu_queue_write_texture(
    queue_handle:    u32,
    texture_handle:  u32,
    mip_level:       u32,
    origin_x:        u32,
    origin_y:        u32,
    origin_z:        u32,
    data:            const u8[:],
    bytes_per_row:   u32,
    rows_per_image:  u32,
    width:           u32,
    height:          u32,
    depth_or_layers: u32,
) -> i32 = "goose_wgpu_queue_write_texture";
extern fn native_wgpu_queue_submit(
    queue_handle: u32,
    cmd_handles:  const u32[:],
) -> i32 = "goose_wgpu_queue_submit";

extern fn native_wgpu_create_texture(
    device_handle: u32,
    desc:          const TextureDesc&,
    label:         const u8[:],
    out_handle:    u32&,
) -> i32 = "goose_wgpu_create_texture";
extern fn native_wgpu_texture_destroy(texture_handle: u32) = "goose_wgpu_texture_destroy";
extern fn native_wgpu_create_texture_view(
    texture_handle: u32,
    desc:           const TextureViewDesc&,
    use_default:    i32,
    label:          const u8[:],
    out_handle:     u32&,
) -> i32 = "goose_wgpu_create_texture_view";
extern fn native_wgpu_create_sampler(
    device_handle: u32,
    desc:          const SamplerDesc&,
    label:         const u8[:],
    out_handle:    u32&,
) -> i32 = "goose_wgpu_create_sampler";
extern fn native_wgpu_read_texture_rgba_sync(
    device_handle:  u32,
    queue_handle:   u32,
    texture_handle: u32,
    width:          u32,
    height:         u32,
    dst:            u8[:],
) -> i32 = "goose_wgpu_read_texture_rgba_sync";

fn create_buffer(
    dev:                Device,
    size:               u64,
    usage:              u64,
    mapped_at_creation: bool        = false,
    label:              const u8[:] = "",
) -> Buffer, WgpuError {
    var h: u32 = HANDLE_NONE;
    let code = native_wgpu_create_buffer(
        dev.handle,
        size,
        usage,
        if mapped_at_creation { 1 } else { 0 },
        label,
        h,
    );
    return Buffer { handle: h }, error_from_code(code);
}

fn buffer_destroy(buf: Buffer) {
    native_wgpu_buffer_destroy(buf.handle);
}

fn release_buffer(buf: Buffer&) {
    if buf.handle == HANDLE_NONE { return; }
    native_wgpu_release(buf.handle);
    buf.handle = HANDLE_NONE;
}

fn buffer_size(buf: Buffer) -> u64 {
    return native_wgpu_buffer_size(buf.handle);
}

fn buffer_usage(buf: Buffer) -> u64 {
    return native_wgpu_buffer_usage(buf.handle);
}

fn buffer_write_mapped(buf: Buffer, offset: u64, data: const u8[:]) -> WgpuError {
    return error_from_code(native_wgpu_buffer_write_mapped(buf.handle, offset, data));
}

fn buffer_unmap(buf: Buffer) -> WgpuError {
    return error_from_code(native_wgpu_buffer_unmap(buf.handle));
}

fn buffer_read_sync(dev: Device, buf: Buffer, offset: u64, dst: u8[:]) -> WgpuError {
    return error_from_code(native_wgpu_buffer_read_sync(dev.handle, buf.handle, offset, dst));
}

fn queue_write_buffer(q: Queue, buf: Buffer, offset: u64, data: const u8[:]) -> WgpuError {
    return error_from_code(native_wgpu_queue_write_buffer(q.handle, buf.handle, offset, data));
}

fn queue_write_texture(
    q:               Queue,
    tex:             Texture,
    data:            const u8[:],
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
    return error_from_code(native_wgpu_queue_write_texture(
        q.handle,
        tex.handle,
        mip_level,
        origin_x,
        origin_y,
        origin_z,
        data,
        bytes_per_row,
        rows_per_image,
        width,
        height,
        depth_or_layers,
    ));
}

fn queue_submit_one(q: Queue, cmd: CommandBuffer) -> WgpuError {
    let arr: u32[1] = [cmd.handle];
    return error_from_code(native_wgpu_queue_submit(q.handle, arr[..]));
}

// Quirk(temp_handle_vec_alloc): allocates a temporary u32[>..] handle vector on
// each call to unpack CommandBuffer handles before native_wgpu_queue_submit.
// Cost: per-submit heap allocation adds allocator churn in multi-cmd loops.
fn queue_submit(q: Queue, cmds: const CommandBuffer[:]) -> WgpuError {
    var handles: u32[>..] = [];
    for i in 0..cmds.len {
        handles.push(cmds[i].handle);
    }
    return error_from_code(native_wgpu_queue_submit(q.handle, handles[..]));
}

fn create_texture(
    dev:   Device,
    desc:  const TextureDesc&,
    label: const u8[:] = "",
) -> Texture, WgpuError {
    var h: u32 = HANDLE_NONE;
    let code = native_wgpu_create_texture(dev.handle, desc, label, h);
    return Texture { handle: h }, error_from_code(code);
}

fn texture_destroy(tex: Texture) {
    native_wgpu_texture_destroy(tex.handle);
}

fn release_texture(tex: Texture&) {
    if tex.handle == HANDLE_NONE { return; }
    native_wgpu_release(tex.handle);
    tex.handle = HANDLE_NONE;
}

fn create_default_texture_view(tex: Texture, label: const u8[:] = "") -> TextureView, WgpuError {
    var h: u32 = HANDLE_NONE;
    let dummy = TextureViewDesc { .. };
    let code = native_wgpu_create_texture_view(tex.handle, dummy, 1, label, h);
    return TextureView { handle: h }, error_from_code(code);
}

fn create_texture_view(
    tex:   Texture,
    desc:  const TextureViewDesc&,
    label: const u8[:] = "",
) -> TextureView, WgpuError {
    var h: u32 = HANDLE_NONE;
    let code = native_wgpu_create_texture_view(tex.handle, desc, 0, label, h);
    return TextureView { handle: h }, error_from_code(code);
}

fn release_texture_view(view: TextureView&) {
    if view.handle == HANDLE_NONE { return; }
    native_wgpu_release(view.handle);
    view.handle = HANDLE_NONE;
}

fn create_sampler(
    dev:   Device,
    desc:  const SamplerDesc&,
    label: const u8[:] = "",
) -> Sampler, WgpuError {
    var h: u32 = HANDLE_NONE;
    let code = native_wgpu_create_sampler(dev.handle, desc, label, h);
    return Sampler { handle: h }, error_from_code(code);
}

fn release_sampler(smp: Sampler&) {
    if smp.handle == HANDLE_NONE { return; }
    native_wgpu_release(smp.handle);
    smp.handle = HANDLE_NONE;
}

fn read_texture_rgba_sync(
    dev:    Device,
    q:      Queue,
    tex:    Texture,
    width:  u32,
    height: u32,
    dst:    u8[:],
) -> WgpuError {
    return error_from_code(native_wgpu_read_texture_rgba_sync(
        dev.handle,
        q.handle,
        tex.handle,
        width,
        height,
        dst,
    ));
}
