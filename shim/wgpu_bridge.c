// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 Lemon4ksan

// Core dynamic loader, generational handle pool, instance/adapter/device/queue,
// surface, buffer, texture, sampler, and error scope bridge for goose-webgpu.

#include "wgpu_bridge_internal.h"

// Quirk(single_thread_global): g_wgpu stores the resolved API table, 4096-slot
// handle table, and 64-entry error ring with zero mutex protection; callers
// must serialize init, callbacks, and object release on one owner thread.
// Cost: concurrent bridge calls race on slots, generations, and err_ring.
static struct {
    int           initialized;
#ifdef _WIN32
    HMODULE       lib_handle;
#else
    void         *lib_handle;
#endif
    GwApi         api;
    GwSlot        slots[GW_MAX_HANDLES];
    uint32_t      slot_gens[GW_MAX_HANDLES];
    GwQueuedError err_ring[GW_ERROR_RING_CAP];
    uint32_t      err_head;
    uint32_t      err_count;
} g_wgpu;

GwApi *gw_internal_api(void) {
    return &g_wgpu.api;
}

int gw_internal_ready(void) {
    return g_wgpu.initialized ? 1 : 0;
}

WGPUStringView gw_internal_sv(GwBytesRo s) {
    WGPUStringView sv;
    if (s.data && s.len > 0) {
        sv.data   = (const char *)s.data;
        sv.length = (size_t)s.len;
    } else {
        sv.data   = NULL;
        sv.length = 0;
    }
    return sv;
}

int64_t gw_internal_copy_sv(WGPUStringView sv, GwBytesRw dst) {
    if (!sv.data || !dst.data || dst.len <= 0) {
        return 0;
    }
    size_t n = sv.length;
    if (n == (size_t)-1) {
        n = strlen(sv.data);
    }
    if (n > (size_t)dst.len) {
        n = (size_t)dst.len;
    }
    if (n > 0u) {
        memcpy(dst.data, sv.data, n);
    }
    return (int64_t)n;
}

void gw_internal_push_error(uint32_t err_type, WGPUStringView msg) {
    if (g_wgpu.err_count >= GW_ERROR_RING_CAP) {
        g_wgpu.err_head = (g_wgpu.err_head + 1u) % GW_ERROR_RING_CAP;
        g_wgpu.err_count--;
    }
    uint32_t tail = (g_wgpu.err_head + g_wgpu.err_count) % GW_ERROR_RING_CAP;
    GwQueuedError *e = &g_wgpu.err_ring[tail];
    e->err_type = err_type;
    size_t n = 0u;
    if (msg.data) {
        n = (msg.length == (size_t)-1) ? strlen(msg.data) : msg.length;
        if (n >= GW_ERROR_MSG_MAX) {
            n = GW_ERROR_MSG_MAX - 1u;
        }
        if (n > 0u) {
            memcpy(e->msg, msg.data, n);
        }
    }
    e->msg[n]  = '\0';
    e->msg_len = (uint32_t)n;
    g_wgpu.err_count++;
}

// Invariant(handle_gen_packing): encodes handles as (gen << 12) | (idx & 0xFFFu)
// and wraps 20-bit generation counters past 0 to 1 while retaining slot_gens.
// Cost: reusing generation 0 or clearing counters aliases stale handles.
uint32_t gw_internal_alloc(uint32_t kind, void *ptr) {
    if (!ptr || kind == GW_KIND_NONE) {
        return GW_HANDLE_NONE;
    }
    for (uint32_t i = 0; i < GW_MAX_HANDLES; i++) {
        if (!g_wgpu.slots[i].active) {
            uint32_t gen = g_wgpu.slot_gens[i] + 1u;
            if (gen == 0u || gen > 0xFFFFFu) {
                gen = 1u;
            }
            g_wgpu.slot_gens[i] = gen;
            uint32_t handle = (gen << 12) | (i & 0xFFFu);
            g_wgpu.slots[i].active = 1;
            g_wgpu.slots[i].kind   = kind;
            g_wgpu.slots[i].gen    = gen;
            g_wgpu.slots[i].handle = handle;
            g_wgpu.slots[i].ptr    = ptr;
            return handle;
        }
    }
    return GW_HANDLE_NONE;
}

static GwSlot *gw_slot_for(uint32_t handle) {
    if (handle == GW_HANDLE_NONE) {
        return NULL;
    }
    uint32_t idx = handle & 0xFFFu;
    uint32_t gen = handle >> 12;
    if (idx >= GW_MAX_HANDLES || gen == 0u) {
        return NULL;
    }
    GwSlot *slot = &g_wgpu.slots[idx];
    if (!slot->active || slot->gen != gen || slot->handle != handle) {
        return NULL;
    }
    return slot;
}

void *gw_internal_get(uint32_t handle, uint32_t expected_kind) {
    GwSlot *slot = gw_slot_for(handle);
    if (!slot || slot->kind != expected_kind) {
        return NULL;
    }
    return slot->ptr;
}

void gw_internal_free_slot(uint32_t handle, uint32_t expected_kind) {
    GwSlot *slot = gw_slot_for(handle);
    if (!slot || (expected_kind != GW_KIND_NONE && slot->kind != expected_kind)) {
        return;
    }
    slot->active = 0;
    slot->kind   = GW_KIND_NONE;
    slot->handle = GW_HANDLE_NONE;
    slot->ptr    = NULL;
}

static void release_native_object(uint32_t kind, void *ptr) {
    if (!ptr) {
        return;
    }
    GwApi *a = &g_wgpu.api;
    switch (kind) {
        case GW_KIND_INSTANCE:          a->wgpuInstanceRelease((WGPUInstance)ptr); break;
        case GW_KIND_ADAPTER:           a->wgpuAdapterRelease((WGPUAdapter)ptr); break;
        case GW_KIND_DEVICE:            a->wgpuDeviceRelease((WGPUDevice)ptr); break;
        case GW_KIND_QUEUE:             a->wgpuQueueRelease((WGPUQueue)ptr); break;
        case GW_KIND_SURFACE:           a->wgpuSurfaceRelease((WGPUSurface)ptr); break;
        case GW_KIND_BUFFER:            a->wgpuBufferRelease((WGPUBuffer)ptr); break;
        case GW_KIND_TEXTURE:           a->wgpuTextureRelease((WGPUTexture)ptr); break;
        case GW_KIND_TEXTURE_VIEW:      a->wgpuTextureViewRelease((WGPUTextureView)ptr); break;
        case GW_KIND_SAMPLER:           a->wgpuSamplerRelease((WGPUSampler)ptr); break;
        case GW_KIND_SHADER_MODULE:     a->wgpuShaderModuleRelease((WGPUShaderModule)ptr); break;
        case GW_KIND_BIND_GROUP_LAYOUT: a->wgpuBindGroupLayoutRelease((WGPUBindGroupLayout)ptr); break;
        case GW_KIND_PIPELINE_LAYOUT:   a->wgpuPipelineLayoutRelease((WGPUPipelineLayout)ptr); break;
        case GW_KIND_BIND_GROUP:        a->wgpuBindGroupRelease((WGPUBindGroup)ptr); break;
        case GW_KIND_COMPUTE_PIPELINE:  a->wgpuComputePipelineRelease((WGPUComputePipeline)ptr); break;
        case GW_KIND_RENDER_PIPELINE:   a->wgpuRenderPipelineRelease((WGPURenderPipeline)ptr); break;
        case GW_KIND_COMMAND_ENCODER:   a->wgpuCommandEncoderRelease((WGPUCommandEncoder)ptr); break;
        case GW_KIND_COMPUTE_PASS:      a->wgpuComputePassEncoderRelease((WGPUComputePassEncoder)ptr); break;
        case GW_KIND_RENDER_PASS:       a->wgpuRenderPassEncoderRelease((WGPURenderPassEncoder)ptr); break;
        case GW_KIND_COMMAND_BUFFER:    a->wgpuCommandBufferRelease((WGPUCommandBuffer)ptr); break;
        case GW_KIND_QUERY_SET:         a->wgpuQuerySetRelease((WGPUQuerySet)ptr); break;
        default: break;
    }
}

// ============================================================================
// Dynamic library discovery and loading
// ============================================================================

#ifdef _WIN32
static int utf8_to_wide(const char *utf8, wchar_t *dst, int cap) {
    if (!utf8 || !dst || cap <= 1) {
        return 0;
    }
    int n = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, dst, cap);
    return (n > 0 && n < cap) ? 1 : 0;
}
#endif

static int get_exe_dir(char *dst, size_t cap) {
    if (!dst || cap < 4u) {
        return 0;
    }
#ifdef _WIN32
    wchar_t wbuf[GW_MAX_PATH_BYTES];
    DWORD len = GetModuleFileNameW(NULL, wbuf, (DWORD)GW_MAX_PATH_BYTES);
    if (len == 0 || len >= GW_MAX_PATH_BYTES) {
        return 0;
    }
    int n = WideCharToMultiByte(CP_UTF8, 0, wbuf, -1, dst, (int)cap, NULL, NULL);
    if (n <= 0) {
        return 0;
    }
    size_t i = strlen(dst);
    while (i > 0u && dst[i - 1u] != '\\' && dst[i - 1u] != '/') {
        i--;
    }
    dst[i] = '\0';
    return i > 0u;
#elif defined(__APPLE__)
    uint32_t sz = (uint32_t)cap;
    if (_NSGetExecutablePath(dst, &sz) != 0) {
        return 0;
    }
    size_t i = strlen(dst);
    while (i > 0u && dst[i - 1u] != '/') {
        i--;
    }
    dst[i] = '\0';
    return i > 0u;
#else
    ssize_t n = readlink("/proc/self/exe", dst, cap - 1u);
    if (n <= 0 || (size_t)n >= cap - 1u) {
        return 0;
    }
    dst[n] = '\0';
    size_t i = (size_t)n;
    while (i > 0u && dst[i - 1u] != '/') {
        i--;
    }
    dst[i] = '\0';
    return i > 0u;
#endif
}

static int try_open_lib(const char *path) {
    if (!path || path[0] == '\0') {
        return 0;
    }
#ifdef _WIN32
    wchar_t wpath[GW_MAX_PATH_BYTES];
    if (!utf8_to_wide(path, wpath, (int)GW_MAX_PATH_BYTES)) {
        return 0;
    }
    HMODULE h = LoadLibraryW(wpath);
    if (!h) {
        return 0;
    }
    g_wgpu.lib_handle = h;
    return 1;
#else
    void *h = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (!h) {
        return 0;
    }
    g_wgpu.lib_handle = h;
    return 1;
#endif
}

static void close_lib(void) {
    if (!g_wgpu.lib_handle) {
        return;
    }
#ifdef _WIN32
    FreeLibrary(g_wgpu.lib_handle);
#else
    dlclose(g_wgpu.lib_handle);
#endif
    g_wgpu.lib_handle = NULL;
}

static int join_path(char *dst, size_t cap, const char *a, const char *b) {
    size_t la = strlen(a);
    size_t lb = strlen(b);
    if (la + lb + 1u >= cap) {
        return 0;
    }
    memcpy(dst, a, la);
    memcpy(dst + la, b, lb + 1u);
    return 1;
}

static int discover_and_open_wgpu(const char *explicit_path) {
    if (explicit_path && explicit_path[0] != '\0') {
        return try_open_lib(explicit_path);
    }

#ifdef _WIN32
    {
        wchar_t wenv[GW_MAX_PATH_BYTES];
        DWORD elen = GetEnvironmentVariableW(L"WGPU_LIB_PATH", wenv, (DWORD)GW_MAX_PATH_BYTES);
        if (elen > 0 && elen < GW_MAX_PATH_BYTES) {
            HMODULE h = LoadLibraryW(wenv);
            if (h) {
                g_wgpu.lib_handle = h;
                return 1;
            }
        }
    }
    const char *names[] = { "wgpu_native.dll", "libwgpu_native.dll" };
    const size_t name_count = 2u;
#elif defined(__APPLE__)
    const char *env_path = getenv("WGPU_LIB_PATH");
    if (env_path && env_path[0] != '\0' && try_open_lib(env_path)) {
        return 1;
    }
    const char *names[] = { "libwgpu_native.dylib" };
    const size_t name_count = 1u;
#else
    const char *env_path = getenv("WGPU_LIB_PATH");
    if (env_path && env_path[0] != '\0' && try_open_lib(env_path)) {
        return 1;
    }
    const char *names[] = { "libwgpu_native.so" };
    const size_t name_count = 1u;
#endif

    char exe_dir[GW_MAX_PATH_BYTES];
    char cand[GW_MAX_PATH_BYTES];
    if (get_exe_dir(exe_dir, sizeof(exe_dir))) {
        for (size_t i = 0; i < name_count; i++) {
            if (join_path(cand, sizeof(cand), exe_dir, names[i]) && try_open_lib(cand)) {
                return 1;
            }
        }
    }

    const char *rel_dirs[] = {
        "vendor/wgpu/lib/",
        "vendor/wgpu/bin/",
        "vendor/wgpu/",
        "../vendor/wgpu/lib/",
        ""
    };
    for (size_t d = 0; d < 5u; d++) {
        for (size_t i = 0; i < name_count; i++) {
            if (join_path(cand, sizeof(cand), rel_dirs[d], names[i]) && try_open_lib(cand)) {
                return 1;
            }
        }
    }
    return 0;
}

static int load_sym_raw(void *fn_ptr_out, const char *name) {
    if (!g_wgpu.lib_handle || !fn_ptr_out || !name) {
        return 0;
    }
#ifdef _WIN32
    FARPROC raw = GetProcAddress(g_wgpu.lib_handle, name);
    if (!raw) {
        return 0;
    }
    _Static_assert(sizeof(FARPROC) == sizeof(void *), "function pointer size mismatch");
    memcpy(fn_ptr_out, &raw, sizeof(raw));
    return 1;
#else
    void *raw = dlsym(g_wgpu.lib_handle, name);
    if (!raw) {
        return 0;
    }
    memcpy(fn_ptr_out, &raw, sizeof(raw));
    return 1;
#endif
}

#define LOAD_SYM(sym)                                        \
    do {                                                     \
        if (!load_sym_raw(&g_wgpu.api.sym, #sym)) {          \
            return 0;                                        \
        }                                                    \
    } while (0)

static int resolve_all_symbols(void) {
    memset(&g_wgpu.api, 0, sizeof(g_wgpu.api));

    LOAD_SYM(wgpuGetVersion);
    LOAD_SYM(wgpuCreateInstance);
    LOAD_SYM(wgpuInstanceRelease);
    LOAD_SYM(wgpuInstanceRequestAdapter);
    LOAD_SYM(wgpuInstanceCreateSurface);

    LOAD_SYM(wgpuAdapterGetInfo);
    LOAD_SYM(wgpuAdapterInfoFreeMembers);
    LOAD_SYM(wgpuAdapterGetLimits);
    LOAD_SYM(wgpuAdapterRequestDevice);
    LOAD_SYM(wgpuAdapterRelease);

    LOAD_SYM(wgpuDeviceGetQueue);
    LOAD_SYM(wgpuDeviceGetLimits);
    LOAD_SYM(wgpuDevicePoll);
    LOAD_SYM(wgpuDevicePushErrorScope);
    LOAD_SYM(wgpuDevicePopErrorScope);
    LOAD_SYM(wgpuDeviceDestroy);
    LOAD_SYM(wgpuDeviceRelease);

    LOAD_SYM(wgpuQueueWriteBuffer);
    LOAD_SYM(wgpuQueueWriteTexture);
    LOAD_SYM(wgpuQueueSubmit);
    LOAD_SYM(wgpuQueueOnSubmittedWorkDone);
    LOAD_SYM(wgpuQueueRelease);

    LOAD_SYM(wgpuSurfaceConfigure);
    LOAD_SYM(wgpuSurfaceGetCurrentTexture);
    LOAD_SYM(wgpuSurfacePresent);
    LOAD_SYM(wgpuSurfaceUnconfigure);
    LOAD_SYM(wgpuSurfaceRelease);

    LOAD_SYM(wgpuDeviceCreateBuffer);
    LOAD_SYM(wgpuBufferGetSize);
    LOAD_SYM(wgpuBufferGetUsage);
    LOAD_SYM(wgpuBufferMapAsync);
    LOAD_SYM(wgpuBufferGetConstMappedRange);
    LOAD_SYM(wgpuBufferGetMappedRange);
    LOAD_SYM(wgpuBufferUnmap);
    LOAD_SYM(wgpuBufferDestroy);
    LOAD_SYM(wgpuBufferRelease);

    LOAD_SYM(wgpuDeviceCreateTexture);
    LOAD_SYM(wgpuTextureCreateView);
    LOAD_SYM(wgpuTextureGetWidth);
    LOAD_SYM(wgpuTextureGetHeight);
    LOAD_SYM(wgpuTextureGetFormat);
    LOAD_SYM(wgpuTextureDestroy);
    LOAD_SYM(wgpuTextureRelease);
    LOAD_SYM(wgpuTextureViewRelease);
    LOAD_SYM(wgpuDeviceCreateSampler);
    LOAD_SYM(wgpuSamplerRelease);

    LOAD_SYM(wgpuDeviceCreateShaderModule);
    LOAD_SYM(wgpuShaderModuleRelease);
    LOAD_SYM(wgpuDeviceCreateBindGroupLayout);
    LOAD_SYM(wgpuBindGroupLayoutRelease);
    LOAD_SYM(wgpuDeviceCreatePipelineLayout);
    LOAD_SYM(wgpuPipelineLayoutRelease);
    LOAD_SYM(wgpuDeviceCreateBindGroup);
    LOAD_SYM(wgpuBindGroupRelease);
    LOAD_SYM(wgpuDeviceCreateComputePipeline);
    LOAD_SYM(wgpuComputePipelineGetBindGroupLayout);
    LOAD_SYM(wgpuComputePipelineRelease);
    LOAD_SYM(wgpuDeviceCreateRenderPipeline);
    LOAD_SYM(wgpuRenderPipelineGetBindGroupLayout);
    LOAD_SYM(wgpuRenderPipelineRelease);

    LOAD_SYM(wgpuDeviceCreateQuerySet);
    LOAD_SYM(wgpuQuerySetDestroy);
    LOAD_SYM(wgpuQuerySetRelease);

    LOAD_SYM(wgpuDeviceCreateCommandEncoder);
    LOAD_SYM(wgpuCommandEncoderBeginComputePass);
    LOAD_SYM(wgpuCommandEncoderBeginRenderPass);
    LOAD_SYM(wgpuCommandEncoderCopyBufferToBuffer);
    LOAD_SYM(wgpuCommandEncoderCopyBufferToTexture);
    LOAD_SYM(wgpuCommandEncoderCopyTextureToBuffer);
    LOAD_SYM(wgpuCommandEncoderCopyTextureToTexture);
    LOAD_SYM(wgpuCommandEncoderClearBuffer);
    LOAD_SYM(wgpuCommandEncoderResolveQuerySet);
    LOAD_SYM(wgpuCommandEncoderWriteTimestamp);
    LOAD_SYM(wgpuCommandEncoderFinish);
    LOAD_SYM(wgpuCommandEncoderRelease);
    LOAD_SYM(wgpuCommandBufferRelease);

    LOAD_SYM(wgpuComputePassEncoderSetPipeline);
    LOAD_SYM(wgpuComputePassEncoderSetBindGroup);
    LOAD_SYM(wgpuComputePassEncoderDispatchWorkgroups);
    LOAD_SYM(wgpuComputePassEncoderDispatchWorkgroupsIndirect);
    LOAD_SYM(wgpuComputePassEncoderEnd);
    LOAD_SYM(wgpuComputePassEncoderRelease);

    LOAD_SYM(wgpuRenderPassEncoderSetPipeline);
    LOAD_SYM(wgpuRenderPassEncoderSetBindGroup);
    LOAD_SYM(wgpuRenderPassEncoderSetVertexBuffer);
    LOAD_SYM(wgpuRenderPassEncoderSetIndexBuffer);
    LOAD_SYM(wgpuRenderPassEncoderSetViewport);
    LOAD_SYM(wgpuRenderPassEncoderSetScissorRect);
    LOAD_SYM(wgpuRenderPassEncoderSetBlendConstant);
    LOAD_SYM(wgpuRenderPassEncoderSetStencilReference);
    LOAD_SYM(wgpuRenderPassEncoderDraw);
    LOAD_SYM(wgpuRenderPassEncoderDrawIndexed);
    LOAD_SYM(wgpuRenderPassEncoderDrawIndirect);
    LOAD_SYM(wgpuRenderPassEncoderDrawIndexedIndirect);
    LOAD_SYM(wgpuRenderPassEncoderEnd);
    LOAD_SYM(wgpuRenderPassEncoderRelease);

    return 1;
}

#undef LOAD_SYM

#ifdef GOOSE_WGPU_ABI_CHECK
static void gw_verify_abi_signatures(GwApi *a) {
    a->wgpuGetVersion = wgpuGetVersion;
    a->wgpuCreateInstance = wgpuCreateInstance;
    a->wgpuInstanceRelease = wgpuInstanceRelease;
    a->wgpuInstanceRequestAdapter = wgpuInstanceRequestAdapter;
    a->wgpuInstanceCreateSurface = wgpuInstanceCreateSurface;
    a->wgpuAdapterGetInfo = wgpuAdapterGetInfo;
    a->wgpuAdapterInfoFreeMembers = wgpuAdapterInfoFreeMembers;
    a->wgpuAdapterGetLimits = wgpuAdapterGetLimits;
    a->wgpuAdapterRequestDevice = wgpuAdapterRequestDevice;
    a->wgpuAdapterRelease = wgpuAdapterRelease;
    a->wgpuDeviceGetQueue = wgpuDeviceGetQueue;
    a->wgpuDeviceGetLimits = wgpuDeviceGetLimits;
    a->wgpuDevicePoll = wgpuDevicePoll;
    a->wgpuDevicePushErrorScope = wgpuDevicePushErrorScope;
    a->wgpuDevicePopErrorScope = wgpuDevicePopErrorScope;
    a->wgpuDeviceDestroy = wgpuDeviceDestroy;
    a->wgpuDeviceRelease = wgpuDeviceRelease;
    a->wgpuQueueWriteBuffer = wgpuQueueWriteBuffer;
    a->wgpuQueueWriteTexture = wgpuQueueWriteTexture;
    a->wgpuQueueSubmit = wgpuQueueSubmit;
    a->wgpuQueueOnSubmittedWorkDone = wgpuQueueOnSubmittedWorkDone;
    a->wgpuQueueRelease = wgpuQueueRelease;
    a->wgpuSurfaceConfigure = wgpuSurfaceConfigure;
    a->wgpuSurfaceGetCurrentTexture = wgpuSurfaceGetCurrentTexture;
    a->wgpuSurfacePresent = wgpuSurfacePresent;
    a->wgpuSurfaceUnconfigure = wgpuSurfaceUnconfigure;
    a->wgpuSurfaceRelease = wgpuSurfaceRelease;
    a->wgpuDeviceCreateBuffer = wgpuDeviceCreateBuffer;
    a->wgpuBufferGetSize = wgpuBufferGetSize;
    a->wgpuBufferGetUsage = wgpuBufferGetUsage;
    a->wgpuBufferMapAsync = wgpuBufferMapAsync;
    a->wgpuBufferGetConstMappedRange = wgpuBufferGetConstMappedRange;
    a->wgpuBufferGetMappedRange = wgpuBufferGetMappedRange;
    a->wgpuBufferUnmap = wgpuBufferUnmap;
    a->wgpuBufferDestroy = wgpuBufferDestroy;
    a->wgpuBufferRelease = wgpuBufferRelease;
    a->wgpuDeviceCreateTexture = wgpuDeviceCreateTexture;
    a->wgpuTextureCreateView = wgpuTextureCreateView;
    a->wgpuTextureGetWidth = wgpuTextureGetWidth;
    a->wgpuTextureGetHeight = wgpuTextureGetHeight;
    a->wgpuTextureGetFormat = wgpuTextureGetFormat;
    a->wgpuTextureDestroy = wgpuTextureDestroy;
    a->wgpuTextureRelease = wgpuTextureRelease;
    a->wgpuTextureViewRelease = wgpuTextureViewRelease;
    a->wgpuDeviceCreateSampler = wgpuDeviceCreateSampler;
    a->wgpuSamplerRelease = wgpuSamplerRelease;
    a->wgpuDeviceCreateShaderModule = wgpuDeviceCreateShaderModule;
    a->wgpuShaderModuleRelease = wgpuShaderModuleRelease;
    a->wgpuDeviceCreateBindGroupLayout = wgpuDeviceCreateBindGroupLayout;
    a->wgpuBindGroupLayoutRelease = wgpuBindGroupLayoutRelease;
    a->wgpuDeviceCreatePipelineLayout = wgpuDeviceCreatePipelineLayout;
    a->wgpuPipelineLayoutRelease = wgpuPipelineLayoutRelease;
    a->wgpuDeviceCreateBindGroup = wgpuDeviceCreateBindGroup;
    a->wgpuBindGroupRelease = wgpuBindGroupRelease;
    a->wgpuDeviceCreateComputePipeline = wgpuDeviceCreateComputePipeline;
    a->wgpuComputePipelineGetBindGroupLayout = wgpuComputePipelineGetBindGroupLayout;
    a->wgpuComputePipelineRelease = wgpuComputePipelineRelease;
    a->wgpuDeviceCreateRenderPipeline = wgpuDeviceCreateRenderPipeline;
    a->wgpuRenderPipelineGetBindGroupLayout = wgpuRenderPipelineGetBindGroupLayout;
    a->wgpuRenderPipelineRelease = wgpuRenderPipelineRelease;
    a->wgpuDeviceCreateQuerySet = wgpuDeviceCreateQuerySet;
    a->wgpuQuerySetDestroy = wgpuQuerySetDestroy;
    a->wgpuQuerySetRelease = wgpuQuerySetRelease;
    a->wgpuDeviceCreateCommandEncoder = wgpuDeviceCreateCommandEncoder;
    a->wgpuCommandEncoderBeginComputePass = wgpuCommandEncoderBeginComputePass;
    a->wgpuCommandEncoderBeginRenderPass = wgpuCommandEncoderBeginRenderPass;
    a->wgpuCommandEncoderCopyBufferToBuffer = wgpuCommandEncoderCopyBufferToBuffer;
    a->wgpuCommandEncoderCopyBufferToTexture = wgpuCommandEncoderCopyBufferToTexture;
    a->wgpuCommandEncoderCopyTextureToBuffer = wgpuCommandEncoderCopyTextureToBuffer;
    a->wgpuCommandEncoderCopyTextureToTexture = wgpuCommandEncoderCopyTextureToTexture;
    a->wgpuCommandEncoderClearBuffer = wgpuCommandEncoderClearBuffer;
    a->wgpuCommandEncoderResolveQuerySet = wgpuCommandEncoderResolveQuerySet;
    a->wgpuCommandEncoderWriteTimestamp = wgpuCommandEncoderWriteTimestamp;
    a->wgpuCommandEncoderFinish = wgpuCommandEncoderFinish;
    a->wgpuCommandEncoderRelease = wgpuCommandEncoderRelease;
    a->wgpuCommandBufferRelease = wgpuCommandBufferRelease;
    a->wgpuComputePassEncoderSetPipeline = wgpuComputePassEncoderSetPipeline;
    a->wgpuComputePassEncoderSetBindGroup = wgpuComputePassEncoderSetBindGroup;
    a->wgpuComputePassEncoderDispatchWorkgroups = wgpuComputePassEncoderDispatchWorkgroups;
    a->wgpuComputePassEncoderDispatchWorkgroupsIndirect = wgpuComputePassEncoderDispatchWorkgroupsIndirect;
    a->wgpuComputePassEncoderEnd = wgpuComputePassEncoderEnd;
    a->wgpuComputePassEncoderRelease = wgpuComputePassEncoderRelease;
    a->wgpuRenderPassEncoderSetPipeline = wgpuRenderPassEncoderSetPipeline;
    a->wgpuRenderPassEncoderSetBindGroup = wgpuRenderPassEncoderSetBindGroup;
    a->wgpuRenderPassEncoderSetVertexBuffer = wgpuRenderPassEncoderSetVertexBuffer;
    a->wgpuRenderPassEncoderSetIndexBuffer = wgpuRenderPassEncoderSetIndexBuffer;
    a->wgpuRenderPassEncoderSetViewport = wgpuRenderPassEncoderSetViewport;
    a->wgpuRenderPassEncoderSetScissorRect = wgpuRenderPassEncoderSetScissorRect;
    a->wgpuRenderPassEncoderSetBlendConstant = wgpuRenderPassEncoderSetBlendConstant;
    a->wgpuRenderPassEncoderSetStencilReference = wgpuRenderPassEncoderSetStencilReference;
    a->wgpuRenderPassEncoderDraw = wgpuRenderPassEncoderDraw;
    a->wgpuRenderPassEncoderDrawIndexed = wgpuRenderPassEncoderDrawIndexed;
    a->wgpuRenderPassEncoderDrawIndirect = wgpuRenderPassEncoderDrawIndirect;
    a->wgpuRenderPassEncoderDrawIndexedIndirect = wgpuRenderPassEncoderDrawIndexedIndirect;
    a->wgpuRenderPassEncoderEnd = wgpuRenderPassEncoderEnd;
    a->wgpuRenderPassEncoderRelease = wgpuRenderPassEncoderRelease;
}
#endif

// ============================================================================
// Lifecycle exports
// ============================================================================

int32_t goose_wgpu_init(GwBytesRo lib_path) {
    if (g_wgpu.initialized) {
        return GW_OK;
    }
    if (lib_path.len < 0 || (lib_path.len > 0 && !lib_path.data)) {
        return GW_ERR_INVALID_ARG;
    }
    char path_buf[GW_MAX_PATH_BYTES];
    const char *explicit_path = "";
    if (lib_path.len > 0) {
        if ((size_t)lib_path.len >= sizeof(path_buf)) {
            return GW_ERR_INVALID_ARG;
        }
        for (int64_t i = 0; i < lib_path.len; i++) {
            if (lib_path.data[i] == 0u) {
                return GW_ERR_INVALID_ARG;
            }
        }
        memcpy(path_buf, lib_path.data, (size_t)lib_path.len);
        path_buf[lib_path.len] = '\0';
        explicit_path = path_buf;
    }

    // Keep the loaded wgpu_native shared library resident across shutdown/re-init:
    // unloading a Rust cdylib + Vulkan/D3D12 ICD DLL via FreeLibrary/dlclose
    // tears down TLS/driver hooks still referenced at process exit.
    if (!g_wgpu.lib_handle || explicit_path[0] != '\0') {
        if (!discover_and_open_wgpu(explicit_path)) {
            return GW_ERR_UNAVAILABLE;
        }
        if (!resolve_all_symbols()) {
            close_lib();
            memset(&g_wgpu.api, 0, sizeof(g_wgpu.api));
            return GW_ERR_UNAVAILABLE;
        }
    } else if (!resolve_all_symbols()) {
        memset(&g_wgpu.api, 0, sizeof(g_wgpu.api));
        return GW_ERR_UNAVAILABLE;
    }

    memset(g_wgpu.slots, 0, sizeof(g_wgpu.slots));
    g_wgpu.err_head    = 0u;
    g_wgpu.err_count   = 0u;
    g_wgpu.initialized = 1;

#ifdef GOOSE_WGPU_ABI_CHECK
    (void)gw_verify_abi_signatures;
#endif
    return GW_OK;
}

void goose_wgpu_shutdown(void) {
    if (!g_wgpu.initialized) {
        return;
    }
    // Release dependent objects before devices/adapters/instances.
    const uint32_t order[] = {
        GW_KIND_RENDER_PASS, GW_KIND_COMPUTE_PASS, GW_KIND_COMMAND_ENCODER,
        GW_KIND_COMMAND_BUFFER, GW_KIND_BIND_GROUP, GW_KIND_RENDER_PIPELINE,
        GW_KIND_COMPUTE_PIPELINE, GW_KIND_PIPELINE_LAYOUT, GW_KIND_BIND_GROUP_LAYOUT,
        GW_KIND_SHADER_MODULE, GW_KIND_QUERY_SET, GW_KIND_SAMPLER,
        GW_KIND_TEXTURE_VIEW, GW_KIND_TEXTURE, GW_KIND_BUFFER, GW_KIND_SURFACE,
        GW_KIND_QUEUE, GW_KIND_DEVICE, GW_KIND_ADAPTER, GW_KIND_INSTANCE
    };
    for (size_t k = 0; k < sizeof(order) / sizeof(order[0]); k++) {
        for (uint32_t i = 0; i < GW_MAX_HANDLES; i++) {
            if (g_wgpu.slots[i].active && g_wgpu.slots[i].kind == order[k]) {
                release_native_object(g_wgpu.slots[i].kind, g_wgpu.slots[i].ptr);
                g_wgpu.slots[i].active = 0;
                g_wgpu.slots[i].ptr    = NULL;
                g_wgpu.slots[i].handle = GW_HANDLE_NONE;
            }
        }
    }
    // Intentionally keep g_wgpu.lib_handle mapped until process exit; see goose_wgpu_init.
    memset(&g_wgpu.api, 0, sizeof(g_wgpu.api));
    g_wgpu.err_head    = 0u;
    g_wgpu.err_count   = 0u;
    g_wgpu.initialized = 0;
}

int32_t goose_wgpu_is_available(void) {
    return g_wgpu.initialized ? 1 : 0;
}

uint32_t goose_wgpu_version(void) {
    if (!g_wgpu.initialized) {
        return 0u;
    }
    return g_wgpu.api.wgpuGetVersion();
}

void goose_wgpu_release(uint32_t handle) {
    if (!g_wgpu.initialized) {
        return;
    }
    GwSlot *slot = gw_slot_for(handle);
    if (!slot) {
        return;
    }
    uint32_t kind = slot->kind;
    void    *ptr  = slot->ptr;
    slot->active = 0;
    slot->kind   = GW_KIND_NONE;
    slot->handle = GW_HANDLE_NONE;
    slot->ptr    = NULL;
    release_native_object(kind, ptr);
}

// ============================================================================
// Instance, Adapter, Device, Queue, Error Scopes
// ============================================================================

int32_t goose_wgpu_create_instance(uint32_t *out_handle) {
    if (!out_handle) {
        return GW_ERR_INVALID_ARG;
    }
    *out_handle = GW_HANDLE_NONE;
    if (!g_wgpu.initialized) {
        return GW_ERR_NOT_INIT;
    }
    WGPUInstanceDescriptor desc;
    memset(&desc, 0, sizeof(desc));
    WGPUInstance inst = g_wgpu.api.wgpuCreateInstance(&desc);
    if (!inst) {
        return GW_ERR_BACKEND;
    }
    uint32_t h = gw_internal_alloc(GW_KIND_INSTANCE, inst);
    if (h == GW_HANDLE_NONE) {
        g_wgpu.api.wgpuInstanceRelease(inst);
        return GW_ERR_LIMIT_EXCEEDED;
    }
    *out_handle = h;
    return GW_OK;
}

typedef struct {
    int                      done;
    WGPURequestAdapterStatus status;
    WGPUAdapter              adapter;
} GwAdapterReq;

static void gw_on_request_adapter(
    WGPURequestAdapterStatus status,
    WGPUAdapter              adapter,
    WGPUStringView           message,
    void                    *userdata1,
    void                    *userdata2
) {
    (void)userdata2;
    GwAdapterReq *req = (GwAdapterReq *)userdata1;
    if (!req) {
        return;
    }
    req->done    = 1;
    req->status  = status;
    req->adapter = adapter;
    if (status != WGPURequestAdapterStatus_Success) {
        gw_internal_push_error((uint32_t)status, message);
    }
}

int32_t goose_wgpu_request_adapter(
    uint32_t  instance_handle,
    uint32_t  power_preference,
    int32_t   force_fallback,
    uint32_t  backend_type,
    uint32_t  compatible_surface_handle,
    uint32_t *out_handle
) {
    if (!out_handle) {
        return GW_ERR_INVALID_ARG;
    }
    *out_handle = GW_HANDLE_NONE;
    if (!g_wgpu.initialized) {
        return GW_ERR_NOT_INIT;
    }
    WGPUInstance inst = (WGPUInstance)gw_internal_get(instance_handle, GW_KIND_INSTANCE);
    if (!inst) {
        return GW_ERR_INVALID_HANDLE;
    }
    WGPUSurface surf = NULL;
    if (compatible_surface_handle != GW_HANDLE_NONE) {
        surf = (WGPUSurface)gw_internal_get(compatible_surface_handle, GW_KIND_SURFACE);
        if (!surf) {
            return GW_ERR_INVALID_HANDLE;
        }
    }

    WGPURequestAdapterOptions opts;
    memset(&opts, 0, sizeof(opts));
    opts.powerPreference      = (WGPUPowerPreference)power_preference;
    opts.forceFallbackAdapter = force_fallback ? 1u : 0u;
    opts.backendType          = (WGPUBackendType)backend_type;
    opts.compatibleSurface    = surf;

    GwAdapterReq req;
    memset(&req, 0, sizeof(req));
    WGPURequestAdapterCallbackInfo cbi;
    memset(&cbi, 0, sizeof(cbi));
    cbi.mode      = WGPUCallbackMode_AllowSpontaneous;
    cbi.callback  = gw_on_request_adapter;
    cbi.userdata1 = &req;

    (void)g_wgpu.api.wgpuInstanceRequestAdapter(inst, &opts, cbi);
    if (!req.done || req.status != WGPURequestAdapterStatus_Success || !req.adapter) {
        return GW_ERR_BACKEND;
    }
    uint32_t h = gw_internal_alloc(GW_KIND_ADAPTER, req.adapter);
    if (h == GW_HANDLE_NONE) {
        g_wgpu.api.wgpuAdapterRelease(req.adapter);
        return GW_ERR_LIMIT_EXCEEDED;
    }
    *out_handle = h;
    return GW_OK;
}

int32_t goose_wgpu_adapter_info(
    uint32_t       adapter_handle,
    GwAdapterMeta *out_meta,
    GwBytesRw      out_name,
    int64_t       *out_name_len,
    GwBytesRw      out_vendor,
    int64_t       *out_vendor_len,
    GwBytesRw      out_driver,
    int64_t       *out_driver_len
) {
    if (out_name_len)   { *out_name_len   = 0; }
    if (out_vendor_len) { *out_vendor_len = 0; }
    if (out_driver_len) { *out_driver_len = 0; }
    if (!out_meta) {
        return GW_ERR_INVALID_ARG;
    }
    memset(out_meta, 0, sizeof(*out_meta));
    if (!g_wgpu.initialized) {
        return GW_ERR_NOT_INIT;
    }
    WGPUAdapter adapter = (WGPUAdapter)gw_internal_get(adapter_handle, GW_KIND_ADAPTER);
    if (!adapter) {
        return GW_ERR_INVALID_HANDLE;
    }
    WGPUAdapterInfo info;
    memset(&info, 0, sizeof(info));
    if (g_wgpu.api.wgpuAdapterGetInfo(adapter, &info) != WGPUStatus_Success) {
        return GW_ERR_BACKEND;
    }
    out_meta->backend_type      = (uint32_t)info.backendType;
    out_meta->adapter_type      = (uint32_t)info.adapterType;
    out_meta->vendor_id         = info.vendorID;
    out_meta->device_id         = info.deviceID;
    out_meta->subgroup_min_size = info.subgroupMinSize;
    out_meta->subgroup_max_size = info.subgroupMaxSize;
    if (out_name_len)   { *out_name_len   = gw_internal_copy_sv(info.device, out_name); }
    if (out_vendor_len) { *out_vendor_len = gw_internal_copy_sv(info.vendor, out_vendor); }
    if (out_driver_len) { *out_driver_len = gw_internal_copy_sv(info.description, out_driver); }
    g_wgpu.api.wgpuAdapterInfoFreeMembers(info);
    return GW_OK;
}

static void copy_limits_out(const WGPULimits *src, GwLimits *dst) {
    memset(dst, 0, sizeof(*dst));
    dst->max_texture_dimension_1d                       = src->maxTextureDimension1D;
    dst->max_texture_dimension_2d                       = src->maxTextureDimension2D;
    dst->max_texture_dimension_3d                       = src->maxTextureDimension3D;
    dst->max_texture_array_layers                       = src->maxTextureArrayLayers;
    dst->max_bind_groups                                = src->maxBindGroups;
    dst->max_bind_groups_plus_vertex_buffers            = src->maxBindGroupsPlusVertexBuffers;
    dst->max_bindings_per_bind_group                    = src->maxBindingsPerBindGroup;
    dst->max_dynamic_uniform_buffers_per_pipeline_layout = src->maxDynamicUniformBuffersPerPipelineLayout;
    dst->max_dynamic_storage_buffers_per_pipeline_layout = src->maxDynamicStorageBuffersPerPipelineLayout;
    dst->max_sampled_textures_per_shader_stage          = src->maxSampledTexturesPerShaderStage;
    dst->max_samplers_per_shader_stage                  = src->maxSamplersPerShaderStage;
    dst->max_storage_buffers_per_shader_stage           = src->maxStorageBuffersPerShaderStage;
    dst->max_storage_textures_per_shader_stage          = src->maxStorageTexturesPerShaderStage;
    dst->max_uniform_buffers_per_shader_stage           = src->maxUniformBuffersPerShaderStage;
    dst->max_uniform_buffer_binding_size                = src->maxUniformBufferBindingSize;
    dst->max_storage_buffer_binding_size                = src->maxStorageBufferBindingSize;
    dst->min_uniform_buffer_offset_alignment            = src->minUniformBufferOffsetAlignment;
    dst->min_storage_buffer_offset_alignment            = src->minStorageBufferOffsetAlignment;
    dst->max_vertex_buffers                             = src->maxVertexBuffers;
    dst->max_buffer_size                                = src->maxBufferSize;
    dst->max_vertex_attributes                          = src->maxVertexAttributes;
    dst->max_vertex_buffer_array_stride                 = src->maxVertexBufferArrayStride;
    dst->max_inter_stage_shader_variables               = src->maxInterStageShaderVariables;
    dst->max_color_attachments                          = src->maxColorAttachments;
    dst->max_color_attachment_bytes_per_sample          = src->maxColorAttachmentBytesPerSample;
    dst->max_compute_workgroup_storage_size             = src->maxComputeWorkgroupStorageSize;
    dst->max_compute_invocations_per_workgroup          = src->maxComputeInvocationsPerWorkgroup;
    dst->max_compute_workgroup_size_x                   = src->maxComputeWorkgroupSizeX;
    dst->max_compute_workgroup_size_y                   = src->maxComputeWorkgroupSizeY;
    dst->max_compute_workgroup_size_z                   = src->maxComputeWorkgroupSizeZ;
    dst->max_compute_workgroups_per_dimension           = src->maxComputeWorkgroupsPerDimension;
    dst->max_immediate_size                             = src->maxImmediateSize;
}

int32_t goose_wgpu_adapter_limits(uint32_t adapter_handle, GwLimits *out_limits) {
    if (!out_limits) {
        return GW_ERR_INVALID_ARG;
    }
    memset(out_limits, 0, sizeof(*out_limits));
    if (!g_wgpu.initialized) {
        return GW_ERR_NOT_INIT;
    }
    WGPUAdapter adapter = (WGPUAdapter)gw_internal_get(adapter_handle, GW_KIND_ADAPTER);
    if (!adapter) {
        return GW_ERR_INVALID_HANDLE;
    }
    WGPULimits lim;
    memset(&lim, 0, sizeof(lim));
    if (g_wgpu.api.wgpuAdapterGetLimits(adapter, &lim) != WGPUStatus_Success) {
        return GW_ERR_BACKEND;
    }
    copy_limits_out(&lim, out_limits);
    return GW_OK;
}

int32_t goose_wgpu_device_limits(uint32_t device_handle, GwLimits *out_limits) {
    if (!out_limits) {
        return GW_ERR_INVALID_ARG;
    }
    memset(out_limits, 0, sizeof(*out_limits));
    if (!g_wgpu.initialized) {
        return GW_ERR_NOT_INIT;
    }
    WGPUDevice dev = (WGPUDevice)gw_internal_get(device_handle, GW_KIND_DEVICE);
    if (!dev) {
        return GW_ERR_INVALID_HANDLE;
    }
    WGPULimits lim;
    memset(&lim, 0, sizeof(lim));
    if (g_wgpu.api.wgpuDeviceGetLimits(dev, &lim) != WGPUStatus_Success) {
        return GW_ERR_BACKEND;
    }
    copy_limits_out(&lim, out_limits);
    return GW_OK;
}

typedef struct {
    int                     done;
    WGPURequestDeviceStatus status;
    WGPUDevice              device;
} GwDeviceReq;

static void gw_on_request_device(
    WGPURequestDeviceStatus status,
    WGPUDevice              device,
    WGPUStringView          message,
    void                   *userdata1,
    void                   *userdata2
) {
    (void)userdata2;
    GwDeviceReq *req = (GwDeviceReq *)userdata1;
    if (!req) {
        return;
    }
    req->done   = 1;
    req->status = status;
    req->device = device;
    if (status != WGPURequestDeviceStatus_Success) {
        gw_internal_push_error((uint32_t)status, message);
    }
}

static void gw_on_uncaptured_error(
    const WGPUDevice *device,
    WGPUErrorType     type,
    WGPUStringView    message,
    void             *userdata1,
    void             *userdata2
) {
    (void)device;
    (void)userdata1;
    (void)userdata2;
    gw_internal_push_error((uint32_t)type, message);
}

// Quirk(device_lost_noop): callback ignores device loss reason and message
// instead of enqueueing into err_ring, so lost devices surface only later.
// Cost: callers cannot observe device-loss diagnostics through error polling.
static void gw_on_device_lost(
    const WGPUDevice    *device,
    WGPUDeviceLostReason reason,
    WGPUStringView       message,
    void                *userdata1,
    void                *userdata2
) {
    (void)device;
    (void)reason;
    (void)message;
    (void)userdata1;
    (void)userdata2;
}

int32_t goose_wgpu_request_device(
    uint32_t  adapter_handle,
    GwBytesRo label,
    uint32_t *out_device,
    uint32_t *out_queue
) {
    if (!out_device || !out_queue) {
        return GW_ERR_INVALID_ARG;
    }
    *out_device = GW_HANDLE_NONE;
    *out_queue  = GW_HANDLE_NONE;
    if (!g_wgpu.initialized) {
        return GW_ERR_NOT_INIT;
    }
    WGPUAdapter adapter = (WGPUAdapter)gw_internal_get(adapter_handle, GW_KIND_ADAPTER);
    if (!adapter) {
        return GW_ERR_INVALID_HANDLE;
    }

    WGPUDeviceDescriptor desc;
    memset(&desc, 0, sizeof(desc));
    desc.label = gw_internal_sv(label);
    desc.deviceLostCallbackInfo.mode     = WGPUCallbackMode_AllowSpontaneous;
    desc.deviceLostCallbackInfo.callback = gw_on_device_lost;
    desc.uncapturedErrorCallbackInfo.callback = gw_on_uncaptured_error;

    GwDeviceReq req;
    memset(&req, 0, sizeof(req));
    WGPURequestDeviceCallbackInfo cbi;
    memset(&cbi, 0, sizeof(cbi));
    cbi.mode      = WGPUCallbackMode_AllowSpontaneous;
    cbi.callback  = gw_on_request_device;
    cbi.userdata1 = &req;

    (void)g_wgpu.api.wgpuAdapterRequestDevice(adapter, &desc, cbi);
    if (!req.done || req.status != WGPURequestDeviceStatus_Success || !req.device) {
        return GW_ERR_BACKEND;
    }
    WGPUQueue queue = g_wgpu.api.wgpuDeviceGetQueue(req.device);
    if (!queue) {
        g_wgpu.api.wgpuDeviceRelease(req.device);
        return GW_ERR_BACKEND;
    }

    uint32_t dh = gw_internal_alloc(GW_KIND_DEVICE, req.device);
    uint32_t qh = gw_internal_alloc(GW_KIND_QUEUE, queue);
    if (dh == GW_HANDLE_NONE || qh == GW_HANDLE_NONE) {
        if (dh != GW_HANDLE_NONE) { gw_internal_free_slot(dh, GW_KIND_DEVICE); }
        if (qh != GW_HANDLE_NONE) { gw_internal_free_slot(qh, GW_KIND_QUEUE); }
        g_wgpu.api.wgpuQueueRelease(queue);
        g_wgpu.api.wgpuDeviceRelease(req.device);
        return GW_ERR_LIMIT_EXCEEDED;
    }
    *out_device = dh;
    *out_queue  = qh;
    return GW_OK;
}

int32_t goose_wgpu_device_poll(uint32_t device_handle, int32_t wait) {
    if (!g_wgpu.initialized) {
        return 0;
    }
    WGPUDevice dev = (WGPUDevice)gw_internal_get(device_handle, GW_KIND_DEVICE);
    if (!dev) {
        return 0;
    }
    return g_wgpu.api.wgpuDevicePoll(dev, wait ? 1u : 0u, NULL) ? 1 : 0;
}

int32_t goose_wgpu_push_error_scope(uint32_t device_handle, uint32_t filter) {
    if (!g_wgpu.initialized) {
        return GW_ERR_NOT_INIT;
    }
    WGPUDevice dev = (WGPUDevice)gw_internal_get(device_handle, GW_KIND_DEVICE);
    if (!dev) {
        return GW_ERR_INVALID_HANDLE;
    }
    g_wgpu.api.wgpuDevicePushErrorScope(dev, (WGPUErrorFilter)filter);
    return GW_OK;
}

typedef struct {
    int                     done;
    WGPUPopErrorScopeStatus status;
    WGPUErrorType           err_type;
    GwBytesRw               dst;
    int64_t                 copied;
} GwPopScopeReq;

static void gw_on_pop_error_scope(
    WGPUPopErrorScopeStatus status,
    WGPUErrorType           type,
    WGPUStringView          message,
    void                   *userdata1,
    void                   *userdata2
) {
    (void)userdata2;
    GwPopScopeReq *req = (GwPopScopeReq *)userdata1;
    if (!req) {
        return;
    }
    req->done     = 1;
    req->status   = status;
    req->err_type = type;
    req->copied   = gw_internal_copy_sv(message, req->dst);
}

int32_t goose_wgpu_pop_error_scope(
    uint32_t  device_handle,
    uint32_t *out_err_type,
    GwBytesRw out_msg,
    int64_t  *out_msg_len
) {
    if (out_err_type) { *out_err_type = 0u; }
    if (out_msg_len)  { *out_msg_len  = 0; }
    if (!g_wgpu.initialized) {
        return GW_ERR_NOT_INIT;
    }
    WGPUDevice dev = (WGPUDevice)gw_internal_get(device_handle, GW_KIND_DEVICE);
    if (!dev) {
        return GW_ERR_INVALID_HANDLE;
    }

    GwPopScopeReq req;
    memset(&req, 0, sizeof(req));
    req.dst = out_msg;
    WGPUPopErrorScopeCallbackInfo cbi;
    memset(&cbi, 0, sizeof(cbi));
    cbi.mode      = WGPUCallbackMode_AllowSpontaneous;
    cbi.callback  = gw_on_pop_error_scope;
    cbi.userdata1 = &req;

    (void)g_wgpu.api.wgpuDevicePopErrorScope(dev, cbi);
    if (!req.done) {
        (void)g_wgpu.api.wgpuDevicePoll(dev, 1u, NULL);
    }
    if (!req.done || req.status != WGPUPopErrorScopeStatus_Success) {
        return GW_ERR_BACKEND;
    }
    if (out_err_type) { *out_err_type = (uint32_t)req.err_type; }
    if (out_msg_len)  { *out_msg_len  = req.copied; }
    return GW_OK;
}

int32_t goose_wgpu_poll_error(uint32_t *out_err_type, GwBytesRw out_msg, int64_t *out_msg_len) {
    if (out_err_type) { *out_err_type = 0u; }
    if (out_msg_len)  { *out_msg_len  = 0; }
    if (!g_wgpu.initialized || g_wgpu.err_count == 0u) {
        return 0;
    }
    GwQueuedError e = g_wgpu.err_ring[g_wgpu.err_head];
    g_wgpu.err_head = (g_wgpu.err_head + 1u) % GW_ERROR_RING_CAP;
    g_wgpu.err_count--;
    if (out_err_type) { *out_err_type = e.err_type; }
    int64_t n = 0;
    if (out_msg.data && out_msg.len > 0 && e.msg_len > 0u) {
        n = (int64_t)e.msg_len < out_msg.len ? (int64_t)e.msg_len : out_msg.len;
        memcpy(out_msg.data, e.msg, (size_t)n);
    }
    if (out_msg_len) { *out_msg_len = n; }
    return 1;
}

// ============================================================================
// Queue operations
// ============================================================================

int32_t goose_wgpu_queue_write_buffer(
    uint32_t  queue_handle,
    uint32_t  buffer_handle,
    uint64_t  offset,
    GwBytesRo data
) {
    if (!g_wgpu.initialized) {
        return GW_ERR_NOT_INIT;
    }
    WGPUQueue  q = (WGPUQueue)gw_internal_get(queue_handle, GW_KIND_QUEUE);
    WGPUBuffer b = (WGPUBuffer)gw_internal_get(buffer_handle, GW_KIND_BUFFER);
    if (!q || !b) {
        return GW_ERR_INVALID_HANDLE;
    }
    if (data.len < 0 || (data.len > 0 && !data.data)) {
        return GW_ERR_INVALID_ARG;
    }
    if (data.len == 0) {
        return GW_OK;
    }
    g_wgpu.api.wgpuQueueWriteBuffer(q, b, offset, data.data, (size_t)data.len);
    return GW_OK;
}

int32_t goose_wgpu_queue_write_texture(
    uint32_t  queue_handle,
    uint32_t  texture_handle,
    uint32_t  mip_level,
    uint32_t  origin_x,
    uint32_t  origin_y,
    uint32_t  origin_z,
    GwBytesRo data,
    uint32_t  bytes_per_row,
    uint32_t  rows_per_image,
    uint32_t  width,
    uint32_t  height,
    uint32_t  depth_or_layers
) {
    if (!g_wgpu.initialized) {
        return GW_ERR_NOT_INIT;
    }
    WGPUQueue   q = (WGPUQueue)gw_internal_get(queue_handle, GW_KIND_QUEUE);
    WGPUTexture t = (WGPUTexture)gw_internal_get(texture_handle, GW_KIND_TEXTURE);
    if (!q || !t) {
        return GW_ERR_INVALID_HANDLE;
    }
    if (data.len <= 0 || !data.data || width == 0u || height == 0u || depth_or_layers == 0u) {
        return GW_ERR_INVALID_ARG;
    }
    WGPUTexelCopyTextureInfo dst;
    memset(&dst, 0, sizeof(dst));
    dst.texture  = t;
    dst.mipLevel = mip_level;
    dst.origin.x = origin_x;
    dst.origin.y = origin_y;
    dst.origin.z = origin_z;
    dst.aspect   = WGPUTextureAspect_All;

    WGPUTexelCopyBufferLayout layout;
    memset(&layout, 0, sizeof(layout));
    layout.offset       = 0;
    layout.bytesPerRow  = bytes_per_row;
    layout.rowsPerImage = rows_per_image;

    WGPUExtent3D ext;
    ext.width              = width;
    ext.height             = height;
    ext.depthOrArrayLayers = depth_or_layers;

    g_wgpu.api.wgpuQueueWriteTexture(q, &dst, data.data, (size_t)data.len, &layout, &ext);
    return GW_OK;
}

int32_t goose_wgpu_queue_submit(uint32_t queue_handle, GwU32sRo cmd_handles) {
    if (!g_wgpu.initialized) {
        return GW_ERR_NOT_INIT;
    }
    WGPUQueue q = (WGPUQueue)gw_internal_get(queue_handle, GW_KIND_QUEUE);
    if (!q) {
        return GW_ERR_INVALID_HANDLE;
    }
    if (cmd_handles.len < 0 || (cmd_handles.len > 0 && !cmd_handles.data)) {
        return GW_ERR_INVALID_ARG;
    }
    if (cmd_handles.len == 0) {
        g_wgpu.api.wgpuQueueSubmit(q, 0, NULL);
        return GW_OK;
    }
    WGPUCommandBuffer stack_cmds[32];
    WGPUCommandBuffer *cmds = stack_cmds;
    if (cmd_handles.len > 32) {
        cmds = (WGPUCommandBuffer *)malloc((size_t)cmd_handles.len * sizeof(WGPUCommandBuffer));
        if (!cmds) {
            return GW_ERR_LIMIT_EXCEEDED;
        }
    }
    for (int64_t i = 0; i < cmd_handles.len; i++) {
        WGPUCommandBuffer cb = (WGPUCommandBuffer)gw_internal_get(
            cmd_handles.data[i], GW_KIND_COMMAND_BUFFER);
        if (!cb) {
            if (cmds != stack_cmds) { free(cmds); }
            return GW_ERR_INVALID_HANDLE;
        }
        cmds[i] = cb;
    }
    g_wgpu.api.wgpuQueueSubmit(q, (size_t)cmd_handles.len, cmds);
    if (cmds != stack_cmds) {
        free(cmds);
    }
    return GW_OK;
}

// ============================================================================
// Surfaces (Windows HWND, macOS MetalLayer, Linux Xlib/Wayland)
// ============================================================================

static int32_t create_surface_chained(uint32_t instance_handle, WGPUChainedStruct *chain, uint32_t *out_handle) {
    if (!out_handle) {
        return GW_ERR_INVALID_ARG;
    }
    *out_handle = GW_HANDLE_NONE;
    if (!g_wgpu.initialized) {
        return GW_ERR_NOT_INIT;
    }
    WGPUInstance inst = (WGPUInstance)gw_internal_get(instance_handle, GW_KIND_INSTANCE);
    if (!inst) {
        return GW_ERR_INVALID_HANDLE;
    }
    WGPUSurfaceDescriptor desc;
    memset(&desc, 0, sizeof(desc));
    desc.nextInChain = chain;
    WGPUSurface s = g_wgpu.api.wgpuInstanceCreateSurface(inst, &desc);
    if (!s) {
        return GW_ERR_SURFACE;
    }
    uint32_t h = gw_internal_alloc(GW_KIND_SURFACE, s);
    if (h == GW_HANDLE_NONE) {
        g_wgpu.api.wgpuSurfaceRelease(s);
        return GW_ERR_LIMIT_EXCEEDED;
    }
    *out_handle = h;
    return GW_OK;
}

int32_t goose_wgpu_create_surface_windows_hwnd(
    uint32_t instance_handle, uint64_t hinstance, uint64_t hwnd, uint32_t *out_handle
) {
    if (hwnd == 0u) {
        if (out_handle) { *out_handle = GW_HANDLE_NONE; }
        return GW_ERR_INVALID_ARG;
    }
    WGPUSurfaceSourceWindowsHWND src;
    memset(&src, 0, sizeof(src));
    src.chain.sType = WGPUSType_SurfaceSourceWindowsHWND;
    src.hinstance   = (void *)(uintptr_t)hinstance;
    src.hwnd        = (void *)(uintptr_t)hwnd;
    return create_surface_chained(instance_handle, &src.chain, out_handle);
}

int32_t goose_wgpu_create_surface_metal_layer(
    uint32_t instance_handle, uint64_t metal_layer, uint32_t *out_handle
) {
    if (metal_layer == 0u) {
        if (out_handle) { *out_handle = GW_HANDLE_NONE; }
        return GW_ERR_INVALID_ARG;
    }
    WGPUSurfaceSourceMetalLayer src;
    memset(&src, 0, sizeof(src));
    src.chain.sType = WGPUSType_SurfaceSourceMetalLayer;
    src.layer       = (void *)(uintptr_t)metal_layer;
    return create_surface_chained(instance_handle, &src.chain, out_handle);
}

int32_t goose_wgpu_create_surface_xlib(
    uint32_t instance_handle, uint64_t display, uint64_t window, uint32_t *out_handle
) {
    if (display == 0u || window == 0u) {
        if (out_handle) { *out_handle = GW_HANDLE_NONE; }
        return GW_ERR_INVALID_ARG;
    }
    WGPUSurfaceSourceXlibWindow src;
    memset(&src, 0, sizeof(src));
    src.chain.sType = WGPUSType_SurfaceSourceXlibWindow;
    src.display     = (void *)(uintptr_t)display;
    src.window      = window;
    return create_surface_chained(instance_handle, &src.chain, out_handle);
}

int32_t goose_wgpu_create_surface_wayland(
    uint32_t instance_handle, uint64_t display, uint64_t surface, uint32_t *out_handle
) {
    if (display == 0u || surface == 0u) {
        if (out_handle) { *out_handle = GW_HANDLE_NONE; }
        return GW_ERR_INVALID_ARG;
    }
    WGPUSurfaceSourceWaylandSurface src;
    memset(&src, 0, sizeof(src));
    src.chain.sType = WGPUSType_SurfaceSourceWaylandSurface;
    src.display     = (void *)(uintptr_t)display;
    src.surface     = (void *)(uintptr_t)surface;
    return create_surface_chained(instance_handle, &src.chain, out_handle);
}

int32_t goose_wgpu_surface_configure(
    uint32_t surface_handle,
    uint32_t device_handle,
    uint32_t format,
    uint64_t usage,
    uint32_t width,
    uint32_t height,
    uint32_t present_mode,
    uint32_t alpha_mode
) {
    if (!g_wgpu.initialized) {
        return GW_ERR_NOT_INIT;
    }
    WGPUSurface s = (WGPUSurface)gw_internal_get(surface_handle, GW_KIND_SURFACE);
    WGPUDevice  d = (WGPUDevice)gw_internal_get(device_handle, GW_KIND_DEVICE);
    if (!s || !d) {
        return GW_ERR_INVALID_HANDLE;
    }
    if (width == 0u || height == 0u) {
        return GW_ERR_INVALID_ARG;
    }
    WGPUSurfaceConfiguration cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.device      = d;
    cfg.format      = (WGPUTextureFormat)format;
    cfg.usage       = (WGPUTextureUsage)usage;
    cfg.width       = width;
    cfg.height      = height;
    cfg.alphaMode   = (WGPUCompositeAlphaMode)alpha_mode;
    cfg.presentMode = (WGPUPresentMode)present_mode;
    g_wgpu.api.wgpuSurfaceConfigure(s, &cfg);
    return GW_OK;
}

int32_t goose_wgpu_surface_get_current_texture(
    uint32_t surface_handle, uint32_t *out_texture_handle, uint32_t *out_status
) {
    if (out_texture_handle) { *out_texture_handle = GW_HANDLE_NONE; }
    if (out_status)         { *out_status = 0u; }
    if (!g_wgpu.initialized) {
        return GW_ERR_NOT_INIT;
    }
    WGPUSurface s = (WGPUSurface)gw_internal_get(surface_handle, GW_KIND_SURFACE);
    if (!s) {
        return GW_ERR_INVALID_HANDLE;
    }
    WGPUSurfaceTexture st;
    memset(&st, 0, sizeof(st));
    g_wgpu.api.wgpuSurfaceGetCurrentTexture(s, &st);
    if (out_status) {
        *out_status = (uint32_t)st.status;
    }
    if (!st.texture ||
        (st.status != WGPUSurfaceGetCurrentTextureStatus_SuccessOptimal &&
         st.status != WGPUSurfaceGetCurrentTextureStatus_SuccessSuboptimal)) {
        if (st.texture) {
            g_wgpu.api.wgpuTextureRelease(st.texture);
        }
        return GW_ERR_SURFACE;
    }
    uint32_t h = gw_internal_alloc(GW_KIND_TEXTURE, st.texture);
    if (h == GW_HANDLE_NONE) {
        g_wgpu.api.wgpuTextureRelease(st.texture);
        return GW_ERR_LIMIT_EXCEEDED;
    }
    if (out_texture_handle) {
        *out_texture_handle = h;
    }
    return GW_OK;
}

int32_t goose_wgpu_surface_present(uint32_t surface_handle) {
    if (!g_wgpu.initialized) {
        return GW_ERR_NOT_INIT;
    }
    WGPUSurface s = (WGPUSurface)gw_internal_get(surface_handle, GW_KIND_SURFACE);
    if (!s) {
        return GW_ERR_INVALID_HANDLE;
    }
    return g_wgpu.api.wgpuSurfacePresent(s) == WGPUStatus_Success ? GW_OK : GW_ERR_SURFACE;
}

int32_t goose_wgpu_surface_unconfigure(uint32_t surface_handle) {
    if (!g_wgpu.initialized) {
        return GW_ERR_NOT_INIT;
    }
    WGPUSurface s = (WGPUSurface)gw_internal_get(surface_handle, GW_KIND_SURFACE);
    if (!s) {
        return GW_ERR_INVALID_HANDLE;
    }
    g_wgpu.api.wgpuSurfaceUnconfigure(s);
    return GW_OK;
}

// ============================================================================
// Buffers, Textures, Views, Samplers & Offscreen RGBA Readback
// ============================================================================

int32_t goose_wgpu_create_buffer(
    uint32_t  device_handle,
    uint64_t  size,
    uint64_t  usage,
    int32_t   mapped_at_creation,
    GwBytesRo label,
    uint32_t *out_handle
) {
    if (!out_handle) {
        return GW_ERR_INVALID_ARG;
    }
    *out_handle = GW_HANDLE_NONE;
    if (!g_wgpu.initialized) {
        return GW_ERR_NOT_INIT;
    }
    WGPUDevice dev = (WGPUDevice)gw_internal_get(device_handle, GW_KIND_DEVICE);
    if (!dev) {
        return GW_ERR_INVALID_HANDLE;
    }
    WGPUBufferDescriptor desc;
    memset(&desc, 0, sizeof(desc));
    desc.label            = gw_internal_sv(label);
    desc.usage            = (WGPUBufferUsage)usage;
    desc.size             = size;
    desc.mappedAtCreation = mapped_at_creation ? 1u : 0u;

    WGPUBuffer buf = g_wgpu.api.wgpuDeviceCreateBuffer(dev, &desc);
    if (!buf) {
        return GW_ERR_BACKEND;
    }
    uint32_t h = gw_internal_alloc(GW_KIND_BUFFER, buf);
    if (h == GW_HANDLE_NONE) {
        g_wgpu.api.wgpuBufferRelease(buf);
        return GW_ERR_LIMIT_EXCEEDED;
    }
    *out_handle = h;
    return GW_OK;
}

void goose_wgpu_buffer_destroy(uint32_t buffer_handle) {
    if (!g_wgpu.initialized) {
        return;
    }
    WGPUBuffer b = (WGPUBuffer)gw_internal_get(buffer_handle, GW_KIND_BUFFER);
    if (b) {
        g_wgpu.api.wgpuBufferDestroy(b);
    }
}

uint64_t goose_wgpu_buffer_size(uint32_t buffer_handle) {
    if (!g_wgpu.initialized) {
        return 0u;
    }
    WGPUBuffer b = (WGPUBuffer)gw_internal_get(buffer_handle, GW_KIND_BUFFER);
    return b ? g_wgpu.api.wgpuBufferGetSize(b) : 0u;
}

uint64_t goose_wgpu_buffer_usage(uint32_t buffer_handle) {
    if (!g_wgpu.initialized) {
        return 0u;
    }
    WGPUBuffer b = (WGPUBuffer)gw_internal_get(buffer_handle, GW_KIND_BUFFER);
    return b ? (uint64_t)g_wgpu.api.wgpuBufferGetUsage(b) : 0u;
}

int32_t goose_wgpu_buffer_write_mapped(uint32_t buffer_handle, uint64_t offset, GwBytesRo data) {
    if (!g_wgpu.initialized) {
        return GW_ERR_NOT_INIT;
    }
    WGPUBuffer b = (WGPUBuffer)gw_internal_get(buffer_handle, GW_KIND_BUFFER);
    if (!b) {
        return GW_ERR_INVALID_HANDLE;
    }
    if (data.len <= 0 || !data.data) {
        return data.len == 0 ? GW_OK : GW_ERR_INVALID_ARG;
    }
    void *ptr = g_wgpu.api.wgpuBufferGetMappedRange(b, (size_t)offset, (size_t)data.len);
    if (!ptr) {
        return GW_ERR_MAP_FAILED;
    }
    memcpy(ptr, data.data, (size_t)data.len);
    return GW_OK;
}

int32_t goose_wgpu_buffer_unmap(uint32_t buffer_handle) {
    if (!g_wgpu.initialized) {
        return GW_ERR_NOT_INIT;
    }
    WGPUBuffer b = (WGPUBuffer)gw_internal_get(buffer_handle, GW_KIND_BUFFER);
    if (!b) {
        return GW_ERR_INVALID_HANDLE;
    }
    g_wgpu.api.wgpuBufferUnmap(b);
    return GW_OK;
}

typedef struct {
    int                done;
    WGPUMapAsyncStatus status;
} GwMapReq;

static void gw_on_buffer_map(
    WGPUMapAsyncStatus status,
    WGPUStringView     message,
    void              *userdata1,
    void              *userdata2
) {
    (void)userdata2;
    GwMapReq *req = (GwMapReq *)userdata1;
    if (!req) {
        return;
    }
    req->done   = 1;
    req->status = status;
    if (status != WGPUMapAsyncStatus_Success) {
        gw_internal_push_error((uint32_t)status, message);
    }
}

// Defense(sync_map_bounds): validates offset <= bsize and dst.len <= bsize -
// offset before wgpuBufferMapAsync, polls via stack-local GwMapReq, and unmaps
// on null mapped pointers or after memcpy completes.
// Cost: overflowed ranges read past mapped memory or leave buffers locked.
int32_t goose_wgpu_buffer_read_sync(
    uint32_t  device_handle,
    uint32_t  buffer_handle,
    uint64_t  offset,
    GwBytesRw dst
) {
    if (!g_wgpu.initialized) {
        return GW_ERR_NOT_INIT;
    }
    WGPUDevice dev = (WGPUDevice)gw_internal_get(device_handle, GW_KIND_DEVICE);
    WGPUBuffer buf = (WGPUBuffer)gw_internal_get(buffer_handle, GW_KIND_BUFFER);
    if (!dev || !buf) {
        return GW_ERR_INVALID_HANDLE;
    }
    if (dst.len <= 0 || !dst.data) {
        return dst.len == 0 ? GW_OK : GW_ERR_INVALID_ARG;
    }
    uint64_t bsize = g_wgpu.api.wgpuBufferGetSize(buf);
    if (offset > bsize || (uint64_t)dst.len > bsize - offset) {
        return GW_ERR_INVALID_ARG;
    }

    GwMapReq req;
    memset(&req, 0, sizeof(req));
    WGPUBufferMapCallbackInfo cbi;
    memset(&cbi, 0, sizeof(cbi));
    cbi.mode      = WGPUCallbackMode_AllowSpontaneous;
    cbi.callback  = gw_on_buffer_map;
    cbi.userdata1 = &req;

    (void)g_wgpu.api.wgpuBufferMapAsync(buf, WGPUMapMode_Read, (size_t)offset, (size_t)dst.len, cbi);
    if (!req.done) {
        (void)g_wgpu.api.wgpuDevicePoll(dev, 1u, NULL);
    }
    if (!req.done || req.status != WGPUMapAsyncStatus_Success) {
        return GW_ERR_MAP_FAILED;
    }
    const void *mapped = g_wgpu.api.wgpuBufferGetConstMappedRange(buf, (size_t)offset, (size_t)dst.len);
    if (!mapped) {
        g_wgpu.api.wgpuBufferUnmap(buf);
        return GW_ERR_MAP_FAILED;
    }
    memcpy(dst.data, mapped, (size_t)dst.len);
    g_wgpu.api.wgpuBufferUnmap(buf);
    return GW_OK;
}

int32_t goose_wgpu_create_texture(
    uint32_t             device_handle,
    const GwTextureDesc *in_desc,
    GwBytesRo            label,
    uint32_t            *out_handle
) {
    if (!out_handle || !in_desc) {
        return GW_ERR_INVALID_ARG;
    }
    *out_handle = GW_HANDLE_NONE;
    if (!g_wgpu.initialized) {
        return GW_ERR_NOT_INIT;
    }
    WGPUDevice dev = (WGPUDevice)gw_internal_get(device_handle, GW_KIND_DEVICE);
    if (!dev) {
        return GW_ERR_INVALID_HANDLE;
    }
    if (in_desc->width == 0u || in_desc->height == 0u || in_desc->depth_or_array_layers == 0u) {
        return GW_ERR_INVALID_ARG;
    }

    WGPUTextureDescriptor desc;
    memset(&desc, 0, sizeof(desc));
    desc.label                   = gw_internal_sv(label);
    desc.usage                   = (WGPUTextureUsage)in_desc->usage;
    desc.dimension               = (WGPUTextureDimension)in_desc->dimension;
    desc.size.width              = in_desc->width;
    desc.size.height             = in_desc->height;
    desc.size.depthOrArrayLayers = in_desc->depth_or_array_layers;
    desc.format                  = (WGPUTextureFormat)in_desc->format;
    desc.mipLevelCount           = in_desc->mip_level_count ? in_desc->mip_level_count : 1u;
    desc.sampleCount             = in_desc->sample_count ? in_desc->sample_count : 1u;

    WGPUTexture tex = g_wgpu.api.wgpuDeviceCreateTexture(dev, &desc);
    if (!tex) {
        return GW_ERR_BACKEND;
    }
    uint32_t h = gw_internal_alloc(GW_KIND_TEXTURE, tex);
    if (h == GW_HANDLE_NONE) {
        g_wgpu.api.wgpuTextureRelease(tex);
        return GW_ERR_LIMIT_EXCEEDED;
    }
    *out_handle = h;
    return GW_OK;
}

void goose_wgpu_texture_destroy(uint32_t texture_handle) {
    if (!g_wgpu.initialized) {
        return;
    }
    WGPUTexture t = (WGPUTexture)gw_internal_get(texture_handle, GW_KIND_TEXTURE);
    if (t) {
        g_wgpu.api.wgpuTextureDestroy(t);
    }
}

int32_t goose_wgpu_create_texture_view(
    uint32_t                 texture_handle,
    const GwTextureViewDesc *in_desc,
    int32_t                  use_default,
    GwBytesRo                label,
    uint32_t                *out_handle
) {
    if (!out_handle) {
        return GW_ERR_INVALID_ARG;
    }
    *out_handle = GW_HANDLE_NONE;
    if (!g_wgpu.initialized) {
        return GW_ERR_NOT_INIT;
    }
    WGPUTexture tex = (WGPUTexture)gw_internal_get(texture_handle, GW_KIND_TEXTURE);
    if (!tex) {
        return GW_ERR_INVALID_HANDLE;
    }

    WGPUTextureView view = NULL;
    if (use_default || !in_desc) {
        view = g_wgpu.api.wgpuTextureCreateView(tex, NULL);
    } else {
        WGPUTextureViewDescriptor desc;
        memset(&desc, 0, sizeof(desc));
        desc.label           = gw_internal_sv(label);
        desc.format          = (WGPUTextureFormat)in_desc->format;
        desc.dimension       = (WGPUTextureViewDimension)in_desc->dimension;
        desc.baseMipLevel    = in_desc->base_mip_level;
        desc.mipLevelCount   = in_desc->mip_level_count;
        desc.baseArrayLayer  = in_desc->base_array_layer;
        desc.arrayLayerCount = in_desc->array_layer_count;
        desc.aspect          = (WGPUTextureAspect)in_desc->aspect;
        desc.usage           = (WGPUTextureUsage)in_desc->usage;
        view = g_wgpu.api.wgpuTextureCreateView(tex, &desc);
    }
    if (!view) {
        return GW_ERR_BACKEND;
    }
    uint32_t h = gw_internal_alloc(GW_KIND_TEXTURE_VIEW, view);
    if (h == GW_HANDLE_NONE) {
        g_wgpu.api.wgpuTextureViewRelease(view);
        return GW_ERR_LIMIT_EXCEEDED;
    }
    *out_handle = h;
    return GW_OK;
}

int32_t goose_wgpu_create_sampler(
    uint32_t             device_handle,
    const GwSamplerDesc *in_desc,
    GwBytesRo            label,
    uint32_t            *out_handle
) {
    if (!out_handle || !in_desc) {
        return GW_ERR_INVALID_ARG;
    }
    *out_handle = GW_HANDLE_NONE;
    if (!g_wgpu.initialized) {
        return GW_ERR_NOT_INIT;
    }
    WGPUDevice dev = (WGPUDevice)gw_internal_get(device_handle, GW_KIND_DEVICE);
    if (!dev) {
        return GW_ERR_INVALID_HANDLE;
    }
    WGPUSamplerDescriptor desc;
    memset(&desc, 0, sizeof(desc));
    desc.label         = gw_internal_sv(label);
    desc.addressModeU  = (WGPUAddressMode)in_desc->address_mode_u;
    desc.addressModeV  = (WGPUAddressMode)in_desc->address_mode_v;
    desc.addressModeW  = (WGPUAddressMode)in_desc->address_mode_w;
    desc.magFilter     = (WGPUFilterMode)in_desc->mag_filter;
    desc.minFilter     = (WGPUFilterMode)in_desc->min_filter;
    desc.mipmapFilter  = (WGPUMipmapFilterMode)in_desc->mipmap_filter;
    desc.lodMinClamp   = in_desc->lod_min_clamp;
    desc.lodMaxClamp   = in_desc->lod_max_clamp;
    desc.compare       = (WGPUCompareFunction)in_desc->compare;
    desc.maxAnisotropy = (uint16_t)(in_desc->max_anisotropy ? in_desc->max_anisotropy : 1u);

    WGPUSampler smp = g_wgpu.api.wgpuDeviceCreateSampler(dev, &desc);
    if (!smp) {
        return GW_ERR_BACKEND;
    }
    uint32_t h = gw_internal_alloc(GW_KIND_SAMPLER, smp);
    if (h == GW_HANDLE_NONE) {
        g_wgpu.api.wgpuSamplerRelease(smp);
        return GW_ERR_LIMIT_EXCEEDED;
    }
    *out_handle = h;
    return GW_OK;
}

int32_t goose_wgpu_read_texture_rgba_sync(
    uint32_t  device_handle,
    uint32_t  queue_handle,
    uint32_t  texture_handle,
    uint32_t  width,
    uint32_t  height,
    GwBytesRw dst
) {
    if (!g_wgpu.initialized) {
        return GW_ERR_NOT_INIT;
    }
    WGPUDevice  dev = (WGPUDevice)gw_internal_get(device_handle, GW_KIND_DEVICE);
    WGPUQueue   q   = (WGPUQueue)gw_internal_get(queue_handle, GW_KIND_QUEUE);
    WGPUTexture tex = (WGPUTexture)gw_internal_get(texture_handle, GW_KIND_TEXTURE);
    if (!dev || !q || !tex) {
        return GW_ERR_INVALID_HANDLE;
    }
    if (width == 0u || height == 0u || !dst.data || dst.len <= 0) {
        return GW_ERR_INVALID_ARG;
    }
    uint64_t tight_row   = (uint64_t)width * 4u;
    uint64_t total_tight = tight_row * (uint64_t)height;
    if (total_tight > GW_MAX_RGBA_BYTES || (uint64_t)dst.len < total_tight) {
        return GW_ERR_INVALID_ARG;
    }
    uint64_t aligned_row = (tight_row + 255u) & ~255u;
    uint64_t staging_sz  = aligned_row * (uint64_t)height;

    WGPUBufferDescriptor bdesc;
    memset(&bdesc, 0, sizeof(bdesc));
    bdesc.usage = WGPUBufferUsage_CopyDst | WGPUBufferUsage_MapRead;
    bdesc.size  = staging_sz;
    WGPUBuffer staging = g_wgpu.api.wgpuDeviceCreateBuffer(dev, &bdesc);
    if (!staging) {
        return GW_ERR_BACKEND;
    }

    WGPUCommandEncoderDescriptor edesc;
    memset(&edesc, 0, sizeof(edesc));
    WGPUCommandEncoder enc = g_wgpu.api.wgpuDeviceCreateCommandEncoder(dev, &edesc);
    if (!enc) {
        g_wgpu.api.wgpuBufferDestroy(staging);
        g_wgpu.api.wgpuBufferRelease(staging);
        return GW_ERR_BACKEND;
    }

    WGPUTexelCopyTextureInfo src_tex;
    memset(&src_tex, 0, sizeof(src_tex));
    src_tex.texture = tex;
    src_tex.aspect  = WGPUTextureAspect_All;

    WGPUTexelCopyBufferInfo dst_buf;
    memset(&dst_buf, 0, sizeof(dst_buf));
    dst_buf.layout.offset       = 0;
    dst_buf.layout.bytesPerRow  = (uint32_t)aligned_row;
    dst_buf.layout.rowsPerImage = height;
    dst_buf.buffer              = staging;

    WGPUExtent3D ext;
    ext.width              = width;
    ext.height             = height;
    ext.depthOrArrayLayers = 1u;

    g_wgpu.api.wgpuCommandEncoderCopyTextureToBuffer(enc, &src_tex, &dst_buf, &ext);
    WGPUCommandBufferDescriptor cbdesc;
    memset(&cbdesc, 0, sizeof(cbdesc));
    WGPUCommandBuffer cmd = g_wgpu.api.wgpuCommandEncoderFinish(enc, &cbdesc);
    g_wgpu.api.wgpuCommandEncoderRelease(enc);
    if (!cmd) {
        g_wgpu.api.wgpuBufferDestroy(staging);
        g_wgpu.api.wgpuBufferRelease(staging);
        return GW_ERR_BACKEND;
    }
    g_wgpu.api.wgpuQueueSubmit(q, 1u, &cmd);
    g_wgpu.api.wgpuCommandBufferRelease(cmd);

    GwMapReq req;
    memset(&req, 0, sizeof(req));
    WGPUBufferMapCallbackInfo cbi;
    memset(&cbi, 0, sizeof(cbi));
    cbi.mode      = WGPUCallbackMode_AllowSpontaneous;
    cbi.callback  = gw_on_buffer_map;
    cbi.userdata1 = &req;

    (void)g_wgpu.api.wgpuBufferMapAsync(staging, WGPUMapMode_Read, 0, (size_t)staging_sz, cbi);
    if (!req.done) {
        (void)g_wgpu.api.wgpuDevicePoll(dev, 1u, NULL);
    }
    int32_t rc = GW_ERR_MAP_FAILED;
    if (req.done && req.status == WGPUMapAsyncStatus_Success) {
        const uint8_t *mapped = (const uint8_t *)g_wgpu.api.wgpuBufferGetConstMappedRange(
            staging, 0, (size_t)staging_sz);
        if (mapped) {
            for (uint32_t y = 0; y < height; y++) {
                memcpy(dst.data + (size_t)y * (size_t)tight_row,
                       mapped + (size_t)y * (size_t)aligned_row,
                       (size_t)tight_row);
            }
            rc = GW_OK;
        }
        g_wgpu.api.wgpuBufferUnmap(staging);
    }
    g_wgpu.api.wgpuBufferDestroy(staging);
    g_wgpu.api.wgpuBufferRelease(staging);
    return rc;
}
