// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 Lemon4ksan

// Lifecycle, instance, adapter, device, error scopes, and native surfaces.
namespace webgpu;

import .constants;
import .types;

extern fn native_wgpu_init(lib_path: const u8[:]) -> i32 = "goose_wgpu_init";
extern fn native_wgpu_shutdown() = "goose_wgpu_shutdown";
extern fn native_wgpu_is_available() -> i32 = "goose_wgpu_is_available";
extern fn native_wgpu_version() -> u32 = "goose_wgpu_version";
extern fn native_wgpu_release(handle: u32) = "goose_wgpu_release";

extern fn native_wgpu_create_instance(out_handle: u32&) -> i32 = "goose_wgpu_create_instance";
extern fn native_wgpu_request_adapter(
    instance_handle:    u32,
    power_preference:   u32,
    force_fallback:     i32,
    backend_type:       u32,
    compatible_surface: u32,
    out_handle:         u32&,
) -> i32 = "goose_wgpu_request_adapter";
extern fn native_wgpu_adapter_info(
    adapter_handle: u32,
    out_meta:       AdapterMeta&,
    out_name:       u8[:],
    out_name_len:   i64&,
    out_vendor:     u8[:],
    out_vendor_len: i64&,
    out_driver:     u8[:],
    out_driver_len: i64&,
) -> i32 = "goose_wgpu_adapter_info";
extern fn native_wgpu_adapter_limits(
    adapter_handle: u32,
    out_limits:     Limits&,
) -> i32 = "goose_wgpu_adapter_limits";
extern fn native_wgpu_device_limits(
    device_handle: u32,
    out_limits:    Limits&,
) -> i32 = "goose_wgpu_device_limits";
extern fn native_wgpu_request_device(
    adapter_handle: u32,
    label:          const u8[:],
    out_device:     u32&,
    out_queue:      u32&,
) -> i32 = "goose_wgpu_request_device";
extern fn native_wgpu_device_poll(device_handle: u32, wait: i32) -> i32 = "goose_wgpu_device_poll";
extern fn native_wgpu_push_error_scope(device_handle: u32, filter: u32) -> i32 = "goose_wgpu_push_error_scope";
extern fn native_wgpu_pop_error_scope(
    device_handle: u32,
    out_err_type:  u32&,
    out_msg:       u8[:],
    out_msg_len:   i64&,
) -> i32 = "goose_wgpu_pop_error_scope";
extern fn native_wgpu_poll_error(
    out_err_type: u32&,
    out_msg:      u8[:],
    out_msg_len:  i64&,
) -> i32 = "goose_wgpu_poll_error";

extern fn native_wgpu_create_surface_windows_hwnd(
    instance_handle: u32,
    hinstance:       u64,
    hwnd:            u64,
    out_handle:      u32&,
) -> i32 = "goose_wgpu_create_surface_windows_hwnd";
extern fn native_wgpu_create_surface_metal_layer(
    instance_handle: u32,
    metal_layer:     u64,
    out_handle:      u32&,
) -> i32 = "goose_wgpu_create_surface_metal_layer";
extern fn native_wgpu_create_surface_xlib(
    instance_handle: u32,
    display:         u64,
    window:          u64,
    out_handle:      u32&,
) -> i32 = "goose_wgpu_create_surface_xlib";
extern fn native_wgpu_create_surface_wayland(
    instance_handle: u32,
    display:         u64,
    surface:         u64,
    out_handle:      u32&,
) -> i32 = "goose_wgpu_create_surface_wayland";
extern fn native_wgpu_surface_configure(
    surface_handle: u32,
    device_handle:  u32,
    format:         u32,
    usage:          u64,
    width:          u32,
    height:         u32,
    present_mode:   u32,
    alpha_mode:     u32,
) -> i32 = "goose_wgpu_surface_configure";
extern fn native_wgpu_surface_get_current_texture(
    surface_handle: u32,
    out_texture:    u32&,
    out_status:     u32&,
) -> i32 = "goose_wgpu_surface_get_current_texture";
extern fn native_wgpu_surface_present(surface_handle: u32) -> i32 = "goose_wgpu_surface_present";
extern fn native_wgpu_surface_unconfigure(surface_handle: u32) -> i32 = "goose_wgpu_surface_unconfigure";

fn init(lib_path: const u8[:] = "") -> WgpuError {
    return error_from_code(native_wgpu_init(lib_path));
}

fn shutdown() {
    native_wgpu_shutdown();
}

fn is_available() -> bool {
    return native_wgpu_is_available() != 0;
}

fn version() -> u32 {
    return native_wgpu_version();
}

fn create_instance() -> Instance, WgpuError {
    var h: u32 = HANDLE_NONE;
    let err = error_from_code(native_wgpu_create_instance(h));
    return Instance { handle: h }, err;
}

fn release_instance(inst: Instance&) {
    if inst.handle == HANDLE_NONE { return; }
    native_wgpu_release(inst.handle);
    inst.handle = HANDLE_NONE;
}

fn request_adapter(
    inst:               Instance,
    power_preference:   u32     = POWER_PREFERENCE_HIGH_PERFORMANCE,
    force_fallback:     bool    = false,
    backend_type:       u32     = BACKEND_TYPE_UNDEFINED,
    compatible_surface: Surface = Surface { .. },
) -> Adapter, WgpuError {
    var h: u32 = HANDLE_NONE;
    let code = native_wgpu_request_adapter(
        inst.handle,
        power_preference,
        if force_fallback { 1 } else { 0 },
        backend_type,
        compatible_surface.handle,
        h,
    );
    return Adapter { handle: h }, error_from_code(code);
}

fn adapter_info(
    adapter:    Adapter,
    out_meta:   AdapterMeta&,
    out_name:   u8[:],
    out_vendor: u8[:],
    out_driver: u8[:],
) -> i64, i64, i64, WgpuError {
    var n_len: i64 = 0;
    var v_len: i64 = 0;
    var d_len: i64 = 0;
    let code = native_wgpu_adapter_info(
        adapter.handle,
        out_meta,
        out_name,
        n_len,
        out_vendor,
        v_len,
        out_driver,
        d_len,
    );
    return n_len, v_len, d_len, error_from_code(code);
}

fn adapter_limits(adapter: Adapter, out_limits: Limits&) -> WgpuError {
    return error_from_code(native_wgpu_adapter_limits(adapter.handle, out_limits));
}

fn device_limits(dev: Device, out_limits: Limits&) -> WgpuError {
    return error_from_code(native_wgpu_device_limits(dev.handle, out_limits));
}

fn release_adapter(adapter: Adapter&) {
    if adapter.handle == HANDLE_NONE { return; }
    native_wgpu_release(adapter.handle);
    adapter.handle = HANDLE_NONE;
}

fn request_device(adapter: Adapter, label: const u8[:] = "") -> Device, Queue, WgpuError {
    var dh: u32 = HANDLE_NONE;
    var qh: u32 = HANDLE_NONE;
    let code = native_wgpu_request_device(adapter.handle, label, dh, qh);
    return Device { handle: dh }, Queue { handle: qh }, error_from_code(code);
}

fn release_device(dev: Device&) {
    if dev.handle == HANDLE_NONE { return; }
    native_wgpu_release(dev.handle);
    dev.handle = HANDLE_NONE;
}

fn release_queue(q: Queue&) {
    if q.handle == HANDLE_NONE { return; }
    native_wgpu_release(q.handle);
    q.handle = HANDLE_NONE;
}

fn device_poll(dev: Device, wait: bool = true) -> bool {
    return native_wgpu_device_poll(dev.handle, if wait { 1 } else { 0 }) != 0;
}

fn push_error_scope(dev: Device, filter: u32) -> WgpuError {
    return error_from_code(native_wgpu_push_error_scope(dev.handle, filter));
}

fn pop_error_scope(dev: Device, out_err_type: u32&, out_msg: u8[:]) -> i64, WgpuError {
    var n: i64 = 0;
    let code = native_wgpu_pop_error_scope(dev.handle, out_err_type, out_msg, n);
    return n, error_from_code(code);
}

fn poll_error(out_err_type: u32&, out_msg: u8[:]) -> i64, bool {
    var n: i64 = 0;
    let ok = native_wgpu_poll_error(out_err_type, out_msg, n) != 0;
    return n, ok;
}

fn create_surface_windows_hwnd(inst: Instance, hinstance: u64, hwnd: u64) -> Surface, WgpuError {
    var h: u32 = HANDLE_NONE;
    let code = native_wgpu_create_surface_windows_hwnd(inst.handle, hinstance, hwnd, h);
    return Surface { handle: h }, error_from_code(code);
}

fn create_surface_metal_layer(inst: Instance, metal_layer: u64) -> Surface, WgpuError {
    var h: u32 = HANDLE_NONE;
    let code = native_wgpu_create_surface_metal_layer(inst.handle, metal_layer, h);
    return Surface { handle: h }, error_from_code(code);
}

fn create_surface_xlib(inst: Instance, display: u64, window: u64) -> Surface, WgpuError {
    var h: u32 = HANDLE_NONE;
    let code = native_wgpu_create_surface_xlib(inst.handle, display, window, h);
    return Surface { handle: h }, error_from_code(code);
}

fn create_surface_wayland(inst: Instance, display: u64, surface: u64) -> Surface, WgpuError {
    var h: u32 = HANDLE_NONE;
    let code = native_wgpu_create_surface_wayland(inst.handle, display, surface, h);
    return Surface { handle: h }, error_from_code(code);
}

fn surface_configure(
    surf:         Surface,
    dev:          Device,
    format:       u32,
    usage:        u64,
    width:        u32,
    height:       u32,
    present_mode: u32 = PRESENT_MODE_FIFO,
    alpha_mode:   u32 = COMPOSITE_ALPHA_MODE_AUTO,
) -> WgpuError {
    return error_from_code(native_wgpu_surface_configure(
        surf.handle,
        dev.handle,
        format,
        usage,
        width,
        height,
        present_mode,
        alpha_mode,
    ));
}

fn surface_get_current_texture(surf: Surface, out_status: u32&) -> Texture, WgpuError {
    var th: u32 = HANDLE_NONE;
    let code = native_wgpu_surface_get_current_texture(surf.handle, th, out_status);
    return Texture { handle: th }, error_from_code(code);
}

fn surface_present(surf: Surface) -> WgpuError {
    return error_from_code(native_wgpu_surface_present(surf.handle));
}

fn surface_unconfigure(surf: Surface) -> WgpuError {
    return error_from_code(native_wgpu_surface_unconfigure(surf.handle));
}

fn release_surface(surf: Surface&) {
    if surf.handle == HANDLE_NONE { return; }
    native_wgpu_release(surf.handle);
    surf.handle = HANDLE_NONE;
}
