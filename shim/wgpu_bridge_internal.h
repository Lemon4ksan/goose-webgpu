// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 Lemon4ksan

// Internal C11 ABI mirror and shared bridge state for goose-webgpu (wgpu-native v29.0.1.1).
// Compiles with zero external WebGPU headers by default; pass
// `-DGOOSE_WGPU_ABI_CHECK -Ivendor/wgpu/include` to verify all layouts and
// signatures statically against `<webgpu/wgpu.h>`.

#ifndef GOOSE_WGPU_BRIDGE_INTERNAL_H
#define GOOSE_WGPU_BRIDGE_INTERNAL_H

#ifndef _WIN32
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#endif

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <dlfcn.h>
#include <unistd.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif
#endif

#ifdef GOOSE_WGPU_ABI_CHECK
#include <webgpu/wgpu.h>
#endif

// ============================================================================
// Goose <-> C ABI slice and POD bridge structs
// ============================================================================

typedef struct {
    const uint8_t *data;
    int64_t        len;
} GwBytesRo;

typedef struct {
    uint8_t *data;
    int64_t  len;
} GwBytesRw;

typedef struct {
    const uint32_t *data;
    int64_t         len;
} GwU32sRo;

// Error codes matching wgpu/types.goose (WgpuError)
enum {
    GW_OK                = 0,
    GW_ERR_UNAVAILABLE   = 1,
    GW_ERR_NOT_INIT      = 2,
    GW_ERR_INVALID_ARG   = 3,
    GW_ERR_INVALID_HANDLE = 4,
    GW_ERR_LIMIT_EXCEEDED = 5,
    GW_ERR_BACKEND       = 6,
    GW_ERR_MAP_FAILED    = 7,
    GW_ERR_SURFACE       = 8
};

// Object handle kinds
enum {
    GW_KIND_NONE              = 0,
    GW_KIND_INSTANCE          = 1,
    GW_KIND_ADAPTER           = 2,
    GW_KIND_DEVICE            = 3,
    GW_KIND_QUEUE             = 4,
    GW_KIND_SURFACE           = 5,
    GW_KIND_BUFFER            = 6,
    GW_KIND_TEXTURE           = 7,
    GW_KIND_TEXTURE_VIEW      = 8,
    GW_KIND_SAMPLER           = 9,
    GW_KIND_SHADER_MODULE     = 10,
    GW_KIND_BIND_GROUP_LAYOUT = 11,
    GW_KIND_PIPELINE_LAYOUT   = 12,
    GW_KIND_BIND_GROUP        = 13,
    GW_KIND_COMPUTE_PIPELINE  = 14,
    GW_KIND_RENDER_PIPELINE   = 15,
    GW_KIND_COMMAND_ENCODER   = 16,
    GW_KIND_COMPUTE_PASS      = 17,
    GW_KIND_RENDER_PASS       = 18,
    GW_KIND_COMMAND_BUFFER    = 19,
    GW_KIND_QUERY_SET         = 20
};

#define GW_HANDLE_NONE     0u
#define GW_MAX_HANDLES     4096u
#define GW_ERROR_RING_CAP  64u
#define GW_ERROR_MSG_MAX   512u
#define GW_MAX_PATH_BYTES  4096u
#define GW_MAX_RGBA_BYTES  (256u * 1024u * 1024u)

// ============================================================================
// Goose POD descriptor structs (verified to match wgpu/types.goose)
// ============================================================================

typedef struct {
    uint32_t max_texture_dimension_1d;
    uint32_t max_texture_dimension_2d;
    uint32_t max_texture_dimension_3d;
    uint32_t max_texture_array_layers;
    uint32_t max_bind_groups;
    uint32_t max_bind_groups_plus_vertex_buffers;
    uint32_t max_bindings_per_bind_group;
    uint32_t max_dynamic_uniform_buffers_per_pipeline_layout;
    uint32_t max_dynamic_storage_buffers_per_pipeline_layout;
    uint32_t max_sampled_textures_per_shader_stage;
    uint32_t max_samplers_per_shader_stage;
    uint32_t max_storage_buffers_per_shader_stage;
    uint32_t max_storage_textures_per_shader_stage;
    uint32_t max_uniform_buffers_per_shader_stage;
    uint64_t max_uniform_buffer_binding_size;
    uint64_t max_storage_buffer_binding_size;
    uint32_t min_uniform_buffer_offset_alignment;
    uint32_t min_storage_buffer_offset_alignment;
    uint32_t max_vertex_buffers;
    uint32_t _pad0;
    uint64_t max_buffer_size;
    uint32_t max_vertex_attributes;
    uint32_t max_vertex_buffer_array_stride;
    uint32_t max_inter_stage_shader_variables;
    uint32_t max_color_attachments;
    uint32_t max_color_attachment_bytes_per_sample;
    uint32_t max_compute_workgroup_storage_size;
    uint32_t max_compute_invocations_per_workgroup;
    uint32_t max_compute_workgroup_size_x;
    uint32_t max_compute_workgroup_size_y;
    uint32_t max_compute_workgroup_size_z;
    uint32_t max_compute_workgroups_per_dimension;
    uint32_t max_immediate_size;
} GwLimits;

typedef struct {
    uint32_t backend_type;
    uint32_t adapter_type;
    uint32_t vendor_id;
    uint32_t device_id;
    uint32_t subgroup_min_size;
    uint32_t subgroup_max_size;
} GwAdapterMeta;

typedef struct {
    uint64_t usage;
    uint32_t dimension;
    uint32_t width;
    uint32_t height;
    uint32_t depth_or_array_layers;
    uint32_t format;
    uint32_t mip_level_count;
    uint32_t sample_count;
    uint32_t _pad0;
} GwTextureDesc;

typedef struct {
    uint32_t format;
    uint32_t dimension;
    uint32_t base_mip_level;
    uint32_t mip_level_count;
    uint32_t base_array_layer;
    uint32_t array_layer_count;
    uint32_t aspect;
    uint32_t _pad0;
    uint64_t usage;
} GwTextureViewDesc;

typedef struct {
    uint32_t address_mode_u;
    uint32_t address_mode_v;
    uint32_t address_mode_w;
    uint32_t mag_filter;
    uint32_t min_filter;
    uint32_t mipmap_filter;
    float    lod_min_clamp;
    float    lod_max_clamp;
    uint32_t compare;
    uint32_t max_anisotropy;
} GwSamplerDesc;

// entry_kind: 1=buffer, 2=sampler, 3=texture, 4=storage_texture
typedef struct {
    uint32_t binding;
    uint32_t entry_kind;
    uint64_t visibility;
    uint32_t sub_type;       // BufferBindingType / SamplerBindingType / TextureSampleType / StorageTextureAccess
    uint32_t extra_flag;     // has_dynamic_offset / multisampled / texture_format (for storage)
    uint32_t view_dimension; // TextureViewDimension
    uint32_t _pad0;
    uint64_t min_binding_size;
} GwBindGroupLayoutEntry;

typedef struct {
    const GwBindGroupLayoutEntry *data;
    int64_t                       len;
} GwBglEntriesRo;

// resource_kind: 1=buffer, 2=sampler, 3=texture_view
typedef struct {
    uint32_t binding;
    uint32_t resource_kind;
    uint32_t resource_handle;
    uint32_t _pad0;
    uint64_t offset;
    uint64_t size;
} GwBindGroupEntry;

typedef struct {
    const GwBindGroupEntry *data;
    int64_t                 len;
} GwBgEntriesRo;

typedef struct {
    uint32_t format;
    uint32_t shader_location;
    uint64_t offset;
} GwVertexAttribute;

typedef struct {
    const GwVertexAttribute *data;
    int64_t                  len;
} GwVertexAttrsRo;

typedef struct {
    uint64_t array_stride;
    uint32_t step_mode;
    uint32_t attr_start;
    uint32_t attr_count;
    uint32_t _pad0;
} GwVertexBufferLayout;

typedef struct {
    const GwVertexBufferLayout *data;
    int64_t                     len;
} GwVertexBuffersRo;

typedef struct {
    uint32_t format;
    uint32_t blend_enabled;
    uint32_t color_op;
    uint32_t color_src_factor;
    uint32_t color_dst_factor;
    uint32_t alpha_op;
    uint32_t alpha_src_factor;
    uint32_t alpha_dst_factor;
    uint64_t write_mask;
} GwColorTargetState;

typedef struct {
    const GwColorTargetState *data;
    int64_t                   len;
} GwColorTargetsRo;

typedef struct {
    uint32_t layout_handle;
    uint32_t vertex_module;
    uint32_t fragment_module;
    uint32_t topology;
    uint32_t strip_index_format;
    uint32_t front_face;
    uint32_t cull_mode;
    uint32_t has_depth_stencil;
    uint32_t depth_format;
    uint32_t depth_write_enabled;
    uint32_t depth_compare;
    uint32_t sample_count;
    uint32_t sample_mask;
    uint32_t alpha_to_coverage;
} GwRenderPipelineDesc;

typedef struct {
    uint32_t view_handle;
    uint32_t resolve_target_handle;
    uint32_t load_op;
    uint32_t store_op;
    double   clear_r;
    double   clear_g;
    double   clear_b;
    double   clear_a;
} GwColorAttachment;

typedef struct {
    const GwColorAttachment *data;
    int64_t                  len;
} GwColorAttachmentsRo;

typedef struct {
    uint32_t view_handle;
    uint32_t depth_load_op;
    uint32_t depth_store_op;
    float    depth_clear_value;
    uint32_t depth_read_only;
    uint32_t stencil_load_op;
    uint32_t stencil_store_op;
    uint32_t stencil_clear_value;
    uint32_t stencil_read_only;
    uint32_t _pad0;
} GwDepthStencilAttachment;

// ============================================================================
// WebGPU C API v29.0.1.1 ABI mirror (zero-SDK unless GOOSE_WGPU_ABI_CHECK)
// ============================================================================

#ifndef GOOSE_WGPU_ABI_CHECK

typedef uint64_t WGPUFlags;
typedef uint32_t WGPUBool;
typedef uint64_t WGPUSubmissionIndex;

typedef struct WGPUAdapterImpl            *WGPUAdapter;
typedef struct WGPUBindGroupImpl          *WGPUBindGroup;
typedef struct WGPUBindGroupLayoutImpl    *WGPUBindGroupLayout;
typedef struct WGPUBufferImpl             *WGPUBuffer;
typedef struct WGPUCommandBufferImpl      *WGPUCommandBuffer;
typedef struct WGPUCommandEncoderImpl     *WGPUCommandEncoder;
typedef struct WGPUComputePassEncoderImpl *WGPUComputePassEncoder;
typedef struct WGPUComputePipelineImpl    *WGPUComputePipeline;
typedef struct WGPUDeviceImpl             *WGPUDevice;
typedef struct WGPUInstanceImpl           *WGPUInstance;
typedef struct WGPUPipelineLayoutImpl     *WGPUPipelineLayout;
typedef struct WGPUQuerySetImpl           *WGPUQuerySet;
typedef struct WGPUQueueImpl              *WGPUQueue;
typedef struct WGPURenderPassEncoderImpl  *WGPURenderPassEncoder;
typedef struct WGPURenderPipelineImpl     *WGPURenderPipeline;
typedef struct WGPUSamplerImpl            *WGPUSampler;
typedef struct WGPUShaderModuleImpl       *WGPUShaderModule;
typedef struct WGPUSurfaceImpl            *WGPUSurface;
typedef struct WGPUTextureImpl            *WGPUTexture;
typedef struct WGPUTextureViewImpl        *WGPUTextureView;

typedef uint32_t WGPUSType;
typedef uint32_t WGPUCallbackMode;
typedef uint32_t WGPUFeatureLevel;
typedef uint32_t WGPUPowerPreference;
typedef uint32_t WGPUBackendType;
typedef uint32_t WGPUAdapterType;
typedef uint32_t WGPUStatus;
typedef uint32_t WGPURequestAdapterStatus;
typedef uint32_t WGPURequestDeviceStatus;
typedef uint32_t WGPUDeviceLostReason;
typedef uint32_t WGPUErrorType;
typedef uint32_t WGPUErrorFilter;
typedef uint32_t WGPUPopErrorScopeStatus;
typedef uint32_t WGPUMapAsyncStatus;
typedef uint32_t WGPUQueueWorkDoneStatus;
typedef uint32_t WGPUFeatureName;
typedef uint32_t WGPUInstanceFeatureName;
typedef uint32_t WGPUTextureDimension;
typedef uint32_t WGPUTextureViewDimension;
typedef uint32_t WGPUTextureFormat;
typedef uint32_t WGPUTextureAspect;
typedef uint32_t WGPUAddressMode;
typedef uint32_t WGPUFilterMode;
typedef uint32_t WGPUMipmapFilterMode;
typedef uint32_t WGPUCompareFunction;
typedef uint32_t WGPUBufferBindingType;
typedef uint32_t WGPUSamplerBindingType;
typedef uint32_t WGPUTextureSampleType;
typedef uint32_t WGPUStorageTextureAccess;
typedef uint32_t WGPUVertexFormat;
typedef uint32_t WGPUVertexStepMode;
typedef uint32_t WGPUPrimitiveTopology;
typedef uint32_t WGPUIndexFormat;
typedef uint32_t WGPUFrontFace;
typedef uint32_t WGPUCullMode;
typedef uint32_t WGPUOptionalBool;
typedef uint32_t WGPUStencilOperation;
typedef uint32_t WGPUBlendOperation;
typedef uint32_t WGPUBlendFactor;
typedef uint32_t WGPULoadOp;
typedef uint32_t WGPUStoreOp;
typedef uint32_t WGPUQueryType;
typedef uint32_t WGPUCompositeAlphaMode;
typedef uint32_t WGPUPresentMode;
typedef uint32_t WGPUSurfaceGetCurrentTextureStatus;

typedef WGPUFlags WGPUBufferUsage;
typedef WGPUFlags WGPUTextureUsage;
typedef WGPUFlags WGPUShaderStage;
typedef WGPUFlags WGPUColorWriteMask;
typedef WGPUFlags WGPUMapMode;

typedef struct WGPUChainedStruct {
    struct WGPUChainedStruct *next;
    WGPUSType                 sType;
} WGPUChainedStruct;

typedef struct WGPUStringView {
    const char *data;
    size_t      length;
} WGPUStringView;

typedef struct WGPUFuture {
    uint64_t id;
} WGPUFuture;

typedef struct WGPUInstanceLimits WGPUInstanceLimits;
typedef struct WGPUPassTimestampWrites WGPUPassTimestampWrites;

typedef struct WGPUInstanceDescriptor {
    WGPUChainedStruct             *nextInChain;
    size_t                         requiredFeatureCount;
    const WGPUInstanceFeatureName *requiredFeatures;
    const WGPUInstanceLimits      *requiredLimits;
} WGPUInstanceDescriptor;

typedef struct WGPURequestAdapterOptions {
    WGPUChainedStruct  *nextInChain;
    WGPUFeatureLevel    featureLevel;
    WGPUPowerPreference powerPreference;
    WGPUBool            forceFallbackAdapter;
    WGPUBackendType     backendType;
    WGPUSurface         compatibleSurface;
} WGPURequestAdapterOptions;

typedef void (*WGPURequestAdapterCallback)(
    WGPURequestAdapterStatus status,
    WGPUAdapter              adapter,
    WGPUStringView           message,
    void                    *userdata1,
    void                    *userdata2
);

typedef struct WGPURequestAdapterCallbackInfo {
    WGPUChainedStruct         *nextInChain;
    WGPUCallbackMode           mode;
    WGPURequestAdapterCallback callback;
    void                      *userdata1;
    void                      *userdata2;
} WGPURequestAdapterCallbackInfo;

typedef struct WGPUAdapterInfo {
    WGPUChainedStruct *nextInChain;
    WGPUStringView     vendor;
    WGPUStringView     architecture;
    WGPUStringView     device;
    WGPUStringView     description;
    WGPUBackendType    backendType;
    WGPUAdapterType    adapterType;
    uint32_t           vendorID;
    uint32_t           deviceID;
    uint32_t           subgroupMinSize;
    uint32_t           subgroupMaxSize;
} WGPUAdapterInfo;

typedef struct WGPULimits {
    WGPUChainedStruct *nextInChain;
    uint32_t           maxTextureDimension1D;
    uint32_t           maxTextureDimension2D;
    uint32_t           maxTextureDimension3D;
    uint32_t           maxTextureArrayLayers;
    uint32_t           maxBindGroups;
    uint32_t           maxBindGroupsPlusVertexBuffers;
    uint32_t           maxBindingsPerBindGroup;
    uint32_t           maxDynamicUniformBuffersPerPipelineLayout;
    uint32_t           maxDynamicStorageBuffersPerPipelineLayout;
    uint32_t           maxSampledTexturesPerShaderStage;
    uint32_t           maxSamplersPerShaderStage;
    uint32_t           maxStorageBuffersPerShaderStage;
    uint32_t           maxStorageTexturesPerShaderStage;
    uint32_t           maxUniformBuffersPerShaderStage;
    uint64_t           maxUniformBufferBindingSize;
    uint64_t           maxStorageBufferBindingSize;
    uint32_t           minUniformBufferOffsetAlignment;
    uint32_t           minStorageBufferOffsetAlignment;
    uint32_t           maxVertexBuffers;
    uint64_t           maxBufferSize;
    uint32_t           maxVertexAttributes;
    uint32_t           maxVertexBufferArrayStride;
    uint32_t           maxInterStageShaderVariables;
    uint32_t           maxColorAttachments;
    uint32_t           maxColorAttachmentBytesPerSample;
    uint32_t           maxComputeWorkgroupStorageSize;
    uint32_t           maxComputeInvocationsPerWorkgroup;
    uint32_t           maxComputeWorkgroupSizeX;
    uint32_t           maxComputeWorkgroupSizeY;
    uint32_t           maxComputeWorkgroupSizeZ;
    uint32_t           maxComputeWorkgroupsPerDimension;
    uint32_t           maxImmediateSize;
} WGPULimits;

typedef struct WGPUQueueDescriptor {
    WGPUChainedStruct *nextInChain;
    WGPUStringView     label;
} WGPUQueueDescriptor;

typedef void (*WGPUDeviceLostCallback)(
    const WGPUDevice    *device,
    WGPUDeviceLostReason reason,
    WGPUStringView       message,
    void                *userdata1,
    void                *userdata2
);

typedef struct WGPUDeviceLostCallbackInfo {
    WGPUChainedStruct     *nextInChain;
    WGPUCallbackMode       mode;
    WGPUDeviceLostCallback callback;
    void                  *userdata1;
    void                  *userdata2;
} WGPUDeviceLostCallbackInfo;

typedef void (*WGPUUncapturedErrorCallback)(
    const WGPUDevice *device,
    WGPUErrorType     type,
    WGPUStringView    message,
    void             *userdata1,
    void             *userdata2
);

typedef struct WGPUUncapturedErrorCallbackInfo {
    WGPUChainedStruct          *nextInChain;
    WGPUUncapturedErrorCallback callback;
    void                       *userdata1;
    void                       *userdata2;
} WGPUUncapturedErrorCallbackInfo;

typedef struct WGPUDeviceDescriptor {
    WGPUChainedStruct              *nextInChain;
    WGPUStringView                  label;
    size_t                          requiredFeatureCount;
    const WGPUFeatureName          *requiredFeatures;
    const WGPULimits               *requiredLimits;
    WGPUQueueDescriptor             defaultQueue;
    WGPUDeviceLostCallbackInfo      deviceLostCallbackInfo;
    WGPUUncapturedErrorCallbackInfo uncapturedErrorCallbackInfo;
} WGPUDeviceDescriptor;

typedef void (*WGPURequestDeviceCallback)(
    WGPURequestDeviceStatus status,
    WGPUDevice              device,
    WGPUStringView          message,
    void                   *userdata1,
    void                   *userdata2
);

typedef struct WGPURequestDeviceCallbackInfo {
    WGPUChainedStruct        *nextInChain;
    WGPUCallbackMode          mode;
    WGPURequestDeviceCallback callback;
    void                     *userdata1;
    void                     *userdata2;
} WGPURequestDeviceCallbackInfo;

typedef void (*WGPUPopErrorScopeCallback)(
    WGPUPopErrorScopeStatus status,
    WGPUErrorType           type,
    WGPUStringView          message,
    void                   *userdata1,
    void                   *userdata2
);

typedef struct WGPUPopErrorScopeCallbackInfo {
    WGPUChainedStruct        *nextInChain;
    WGPUCallbackMode          mode;
    WGPUPopErrorScopeCallback callback;
    void                     *userdata1;
    void                     *userdata2;
} WGPUPopErrorScopeCallbackInfo;

typedef struct WGPUBufferDescriptor {
    WGPUChainedStruct *nextInChain;
    WGPUStringView     label;
    WGPUBufferUsage    usage;
    uint64_t           size;
    WGPUBool           mappedAtCreation;
} WGPUBufferDescriptor;

typedef void (*WGPUBufferMapCallback)(
    WGPUMapAsyncStatus status,
    WGPUStringView     message,
    void              *userdata1,
    void              *userdata2
);

typedef struct WGPUBufferMapCallbackInfo {
    WGPUChainedStruct    *nextInChain;
    WGPUCallbackMode      mode;
    WGPUBufferMapCallback callback;
    void                 *userdata1;
    void                 *userdata2;
} WGPUBufferMapCallbackInfo;

typedef void (*WGPUQueueWorkDoneCallback)(
    WGPUQueueWorkDoneStatus status,
    WGPUStringView          message,
    void                   *userdata1,
    void                   *userdata2
);

typedef struct WGPUQueueWorkDoneCallbackInfo {
    WGPUChainedStruct        *nextInChain;
    WGPUCallbackMode          mode;
    WGPUQueueWorkDoneCallback callback;
    void                     *userdata1;
    void                     *userdata2;
} WGPUQueueWorkDoneCallbackInfo;

typedef struct WGPUExtent3D {
    uint32_t width;
    uint32_t height;
    uint32_t depthOrArrayLayers;
} WGPUExtent3D;

typedef struct WGPUOrigin3D {
    uint32_t x;
    uint32_t y;
    uint32_t z;
} WGPUOrigin3D;

typedef struct WGPUTextureDescriptor {
    WGPUChainedStruct       *nextInChain;
    WGPUStringView           label;
    WGPUTextureUsage         usage;
    WGPUTextureDimension     dimension;
    WGPUExtent3D             size;
    WGPUTextureFormat        format;
    uint32_t                 mipLevelCount;
    uint32_t                 sampleCount;
    size_t                   viewFormatCount;
    const WGPUTextureFormat *viewFormats;
} WGPUTextureDescriptor;

typedef struct WGPUTextureViewDescriptor {
    WGPUChainedStruct       *nextInChain;
    WGPUStringView           label;
    WGPUTextureFormat        format;
    WGPUTextureViewDimension dimension;
    uint32_t                 baseMipLevel;
    uint32_t                 mipLevelCount;
    uint32_t                 baseArrayLayer;
    uint32_t                 arrayLayerCount;
    WGPUTextureAspect        aspect;
    WGPUTextureUsage         usage;
} WGPUTextureViewDescriptor;

typedef struct WGPUSamplerDescriptor {
    WGPUChainedStruct   *nextInChain;
    WGPUStringView       label;
    WGPUAddressMode      addressModeU;
    WGPUAddressMode      addressModeV;
    WGPUAddressMode      addressModeW;
    WGPUFilterMode       magFilter;
    WGPUFilterMode       minFilter;
    WGPUMipmapFilterMode mipmapFilter;
    float                lodMinClamp;
    float                lodMaxClamp;
    WGPUCompareFunction  compare;
    uint16_t             maxAnisotropy;
} WGPUSamplerDescriptor;

typedef struct WGPUTexelCopyTextureInfo {
    WGPUTexture       texture;
    uint32_t          mipLevel;
    WGPUOrigin3D      origin;
    WGPUTextureAspect aspect;
} WGPUTexelCopyTextureInfo;

typedef struct WGPUTexelCopyBufferLayout {
    uint64_t offset;
    uint32_t bytesPerRow;
    uint32_t rowsPerImage;
} WGPUTexelCopyBufferLayout;

typedef struct WGPUTexelCopyBufferInfo {
    WGPUTexelCopyBufferLayout layout;
    WGPUBuffer                buffer;
} WGPUTexelCopyBufferInfo;

typedef struct WGPUShaderModuleDescriptor {
    WGPUChainedStruct *nextInChain;
    WGPUStringView     label;
} WGPUShaderModuleDescriptor;

typedef struct WGPUShaderSourceWGSL {
    WGPUChainedStruct chain;
    WGPUStringView    code;
} WGPUShaderSourceWGSL;

typedef struct WGPUBufferBindingLayout {
    WGPUChainedStruct    *nextInChain;
    WGPUBufferBindingType type;
    WGPUBool              hasDynamicOffset;
    uint64_t              minBindingSize;
} WGPUBufferBindingLayout;

typedef struct WGPUSamplerBindingLayout {
    WGPUChainedStruct     *nextInChain;
    WGPUSamplerBindingType type;
} WGPUSamplerBindingLayout;

typedef struct WGPUTextureBindingLayout {
    WGPUChainedStruct       *nextInChain;
    WGPUTextureSampleType    sampleType;
    WGPUTextureViewDimension viewDimension;
    WGPUBool                 multisampled;
} WGPUTextureBindingLayout;

typedef struct WGPUStorageTextureBindingLayout {
    WGPUChainedStruct       *nextInChain;
    WGPUStorageTextureAccess access;
    WGPUTextureFormat        format;
    WGPUTextureViewDimension viewDimension;
} WGPUStorageTextureBindingLayout;

typedef struct WGPUBindGroupLayoutEntry {
    WGPUChainedStruct              *nextInChain;
    uint32_t                        binding;
    WGPUShaderStage                 visibility;
    uint32_t                        bindingArraySize;
    WGPUBufferBindingLayout         buffer;
    WGPUSamplerBindingLayout        sampler;
    WGPUTextureBindingLayout        texture;
    WGPUStorageTextureBindingLayout storageTexture;
} WGPUBindGroupLayoutEntry;

typedef struct WGPUBindGroupLayoutDescriptor {
    WGPUChainedStruct              *nextInChain;
    WGPUStringView                  label;
    size_t                          entryCount;
    const WGPUBindGroupLayoutEntry *entries;
} WGPUBindGroupLayoutDescriptor;

typedef struct WGPUPipelineLayoutDescriptor {
    WGPUChainedStruct         *nextInChain;
    WGPUStringView             label;
    size_t                     bindGroupLayoutCount;
    const WGPUBindGroupLayout *bindGroupLayouts;
    uint32_t                   immediateSize;
} WGPUPipelineLayoutDescriptor;

typedef struct WGPUBindGroupEntry {
    WGPUChainedStruct *nextInChain;
    uint32_t           binding;
    WGPUBuffer         buffer;
    uint64_t           offset;
    uint64_t           size;
    WGPUSampler        sampler;
    WGPUTextureView    textureView;
} WGPUBindGroupEntry;

typedef struct WGPUBindGroupDescriptor {
    WGPUChainedStruct        *nextInChain;
    WGPUStringView            label;
    WGPUBindGroupLayout       layout;
    size_t                    entryCount;
    const WGPUBindGroupEntry *entries;
} WGPUBindGroupDescriptor;

typedef struct WGPUConstantEntry {
    WGPUChainedStruct *nextInChain;
    WGPUStringView     key;
    double             value;
} WGPUConstantEntry;

typedef struct WGPUComputeState {
    WGPUChainedStruct       *nextInChain;
    WGPUShaderModule         module;
    WGPUStringView           entryPoint;
    size_t                   constantCount;
    const WGPUConstantEntry *constants;
} WGPUComputeState;

typedef struct WGPUComputePipelineDescriptor {
    WGPUChainedStruct *nextInChain;
    WGPUStringView     label;
    WGPUPipelineLayout layout;
    WGPUComputeState   compute;
} WGPUComputePipelineDescriptor;

typedef struct WGPUVertexAttribute {
    WGPUChainedStruct *nextInChain;
    WGPUVertexFormat   format;
    uint64_t           offset;
    uint32_t           shaderLocation;
} WGPUVertexAttribute;

typedef struct WGPUVertexBufferLayout {
    WGPUChainedStruct         *nextInChain;
    WGPUVertexStepMode         stepMode;
    uint64_t                   arrayStride;
    size_t                     attributeCount;
    const WGPUVertexAttribute *attributes;
} WGPUVertexBufferLayout;

typedef struct WGPUVertexState {
    WGPUChainedStruct            *nextInChain;
    WGPUShaderModule              module;
    WGPUStringView                entryPoint;
    size_t                        constantCount;
    const WGPUConstantEntry      *constants;
    size_t                        bufferCount;
    const WGPUVertexBufferLayout *buffers;
} WGPUVertexState;

typedef struct WGPUPrimitiveState {
    WGPUChainedStruct    *nextInChain;
    WGPUPrimitiveTopology topology;
    WGPUIndexFormat       stripIndexFormat;
    WGPUFrontFace         frontFace;
    WGPUCullMode          cullMode;
    WGPUBool              unclippedDepth;
} WGPUPrimitiveState;

typedef struct WGPUStencilFaceState {
    WGPUCompareFunction  compare;
    WGPUStencilOperation failOp;
    WGPUStencilOperation depthFailOp;
    WGPUStencilOperation passOp;
} WGPUStencilFaceState;

typedef struct WGPUDepthStencilState {
    WGPUChainedStruct   *nextInChain;
    WGPUTextureFormat    format;
    WGPUOptionalBool     depthWriteEnabled;
    WGPUCompareFunction  depthCompare;
    WGPUStencilFaceState stencilFront;
    WGPUStencilFaceState stencilBack;
    uint32_t             stencilReadMask;
    uint32_t             stencilWriteMask;
    int32_t              depthBias;
    float                depthBiasSlopeScale;
    float                depthBiasClamp;
} WGPUDepthStencilState;

typedef struct WGPUMultisampleState {
    WGPUChainedStruct *nextInChain;
    uint32_t           count;
    uint32_t           mask;
    WGPUBool           alphaToCoverageEnabled;
} WGPUMultisampleState;

typedef struct WGPUBlendComponent {
    WGPUBlendOperation operation;
    WGPUBlendFactor    srcFactor;
    WGPUBlendFactor    dstFactor;
} WGPUBlendComponent;

typedef struct WGPUBlendState {
    WGPUBlendComponent color;
    WGPUBlendComponent alpha;
} WGPUBlendState;

typedef struct WGPUColorTargetState {
    WGPUChainedStruct    *nextInChain;
    WGPUTextureFormat     format;
    const WGPUBlendState *blend;
    WGPUColorWriteMask    writeMask;
} WGPUColorTargetState;

typedef struct WGPUFragmentState {
    WGPUChainedStruct          *nextInChain;
    WGPUShaderModule            module;
    WGPUStringView              entryPoint;
    size_t                      constantCount;
    const WGPUConstantEntry    *constants;
    size_t                      targetCount;
    const WGPUColorTargetState *targets;
} WGPUFragmentState;

typedef struct WGPURenderPipelineDescriptor {
    WGPUChainedStruct           *nextInChain;
    WGPUStringView               label;
    WGPUPipelineLayout           layout;
    WGPUVertexState              vertex;
    WGPUPrimitiveState           primitive;
    const WGPUDepthStencilState *depthStencil;
    WGPUMultisampleState         multisample;
    const WGPUFragmentState     *fragment;
} WGPURenderPipelineDescriptor;

typedef struct WGPUCommandEncoderDescriptor {
    WGPUChainedStruct *nextInChain;
    WGPUStringView     label;
} WGPUCommandEncoderDescriptor;

typedef struct WGPUCommandBufferDescriptor {
    WGPUChainedStruct *nextInChain;
    WGPUStringView     label;
} WGPUCommandBufferDescriptor;

typedef struct WGPUComputePassDescriptor {
    WGPUChainedStruct             *nextInChain;
    WGPUStringView                 label;
    const WGPUPassTimestampWrites *timestampWrites;
} WGPUComputePassDescriptor;

typedef struct WGPUColor {
    double r;
    double g;
    double b;
    double a;
} WGPUColor;

typedef struct WGPURenderPassColorAttachment {
    WGPUChainedStruct *nextInChain;
    WGPUTextureView    view;
    uint32_t           depthSlice;
    WGPUTextureView    resolveTarget;
    WGPULoadOp         loadOp;
    WGPUStoreOp        storeOp;
    WGPUColor          clearValue;
} WGPURenderPassColorAttachment;

typedef struct WGPURenderPassDepthStencilAttachment {
    WGPUChainedStruct *nextInChain;
    WGPUTextureView    view;
    WGPULoadOp         depthLoadOp;
    WGPUStoreOp        depthStoreOp;
    float              depthClearValue;
    WGPUBool           depthReadOnly;
    WGPULoadOp         stencilLoadOp;
    WGPUStoreOp        stencilStoreOp;
    uint32_t           stencilClearValue;
    WGPUBool           stencilReadOnly;
} WGPURenderPassDepthStencilAttachment;

typedef struct WGPURenderPassDescriptor {
    WGPUChainedStruct                          *nextInChain;
    WGPUStringView                              label;
    size_t                                      colorAttachmentCount;
    const WGPURenderPassColorAttachment        *colorAttachments;
    const WGPURenderPassDepthStencilAttachment *depthStencilAttachment;
    WGPUQuerySet                                occlusionQuerySet;
    const WGPUPassTimestampWrites              *timestampWrites;
} WGPURenderPassDescriptor;

typedef struct WGPUQuerySetDescriptor {
    WGPUChainedStruct *nextInChain;
    WGPUStringView     label;
    WGPUQueryType      type;
    uint32_t           count;
} WGPUQuerySetDescriptor;

typedef struct WGPUSurfaceDescriptor {
    WGPUChainedStruct *nextInChain;
    WGPUStringView     label;
} WGPUSurfaceDescriptor;

typedef struct WGPUSurfaceSourceWindowsHWND {
    WGPUChainedStruct chain;
    void             *hinstance;
    void             *hwnd;
} WGPUSurfaceSourceWindowsHWND;

typedef struct WGPUSurfaceSourceMetalLayer {
    WGPUChainedStruct chain;
    void             *layer;
} WGPUSurfaceSourceMetalLayer;

typedef struct WGPUSurfaceSourceXlibWindow {
    WGPUChainedStruct chain;
    void             *display;
    uint64_t          window;
} WGPUSurfaceSourceXlibWindow;

typedef struct WGPUSurfaceSourceWaylandSurface {
    WGPUChainedStruct chain;
    void             *display;
    void             *surface;
} WGPUSurfaceSourceWaylandSurface;

typedef struct WGPUSurfaceConfiguration {
    WGPUChainedStruct       *nextInChain;
    WGPUDevice               device;
    WGPUTextureFormat        format;
    WGPUTextureUsage         usage;
    uint32_t                 width;
    uint32_t                 height;
    size_t                   viewFormatCount;
    const WGPUTextureFormat *viewFormats;
    WGPUCompositeAlphaMode   alphaMode;
    WGPUPresentMode          presentMode;
} WGPUSurfaceConfiguration;

typedef struct WGPUSurfaceTexture {
    WGPUChainedStruct                 *nextInChain;
    WGPUTexture                        texture;
    WGPUSurfaceGetCurrentTextureStatus status;
} WGPUSurfaceTexture;

#define WGPU_DEPTH_SLICE_UNDEFINED          0xFFFFFFFFu
#define WGPU_MIP_LEVEL_COUNT_UNDEFINED      0xFFFFFFFFu
#define WGPU_ARRAY_LAYER_COUNT_UNDEFINED    0xFFFFFFFFu
#define WGPU_COPY_STRIDE_UNDEFINED          0xFFFFFFFFu
#define WGPU_WHOLE_SIZE                     0xFFFFFFFFFFFFFFFFULL

#define WGPUSType_ShaderSourceWGSL          0x00000002u
#define WGPUSType_SurfaceSourceMetalLayer   0x00000004u
#define WGPUSType_SurfaceSourceWindowsHWND  0x00000005u
#define WGPUSType_SurfaceSourceXlibWindow   0x00000006u
#define WGPUSType_SurfaceSourceWaylandSurface 0x00000007u

#define WGPUCallbackMode_AllowSpontaneous   0x00000003u
#define WGPUStatus_Success                  0x00000001u
#define WGPURequestAdapterStatus_Success    0x00000001u
#define WGPURequestDeviceStatus_Success     0x00000001u
#define WGPUPopErrorScopeStatus_Success     0x00000001u
#define WGPUMapAsyncStatus_Success          0x00000001u
#define WGPUQueueWorkDoneStatus_Success     0x00000001u
#define WGPUSurfaceGetCurrentTextureStatus_SuccessOptimal    0x00000001u
#define WGPUSurfaceGetCurrentTextureStatus_SuccessSuboptimal 0x00000002u

#define WGPUBufferUsage_MapRead             0x0000000000000001ULL
#define WGPUBufferUsage_CopyDst             0x0000000000000008ULL
#define WGPUMapMode_Read                    0x0000000000000001ULL
#define WGPUTextureAspect_All               0x00000001u
#define WGPUOptionalBool_False              0x00000000u
#define WGPUOptionalBool_True               0x00000001u

#endif // !GOOSE_WGPU_ABI_CHECK

// ============================================================================
// Dynamic wgpu-native function table
// ============================================================================

typedef struct {
    // Core / Instance / Adapter / Device / Queue
    uint32_t     (*wgpuGetVersion)(void);
    WGPUInstance (*wgpuCreateInstance)(const WGPUInstanceDescriptor *descriptor);
    void         (*wgpuInstanceRelease)(WGPUInstance instance);
    WGPUFuture   (*wgpuInstanceRequestAdapter)(WGPUInstance instance, const WGPURequestAdapterOptions *options, WGPURequestAdapterCallbackInfo callbackInfo);
    WGPUSurface  (*wgpuInstanceCreateSurface)(WGPUInstance instance, const WGPUSurfaceDescriptor *descriptor);

    WGPUStatus   (*wgpuAdapterGetInfo)(WGPUAdapter adapter, WGPUAdapterInfo *info);
    void         (*wgpuAdapterInfoFreeMembers)(WGPUAdapterInfo adapterInfo);
    WGPUStatus   (*wgpuAdapterGetLimits)(WGPUAdapter adapter, WGPULimits *limits);
    WGPUFuture   (*wgpuAdapterRequestDevice)(WGPUAdapter adapter, const WGPUDeviceDescriptor *descriptor, WGPURequestDeviceCallbackInfo callbackInfo);
    void         (*wgpuAdapterRelease)(WGPUAdapter adapter);

    WGPUQueue    (*wgpuDeviceGetQueue)(WGPUDevice device);
    WGPUStatus   (*wgpuDeviceGetLimits)(WGPUDevice device, WGPULimits *limits);
    WGPUBool     (*wgpuDevicePoll)(WGPUDevice device, WGPUBool wait, const WGPUSubmissionIndex *submissionIndex);
    void         (*wgpuDevicePushErrorScope)(WGPUDevice device, WGPUErrorFilter filter);
    WGPUFuture   (*wgpuDevicePopErrorScope)(WGPUDevice device, WGPUPopErrorScopeCallbackInfo callbackInfo);
    void         (*wgpuDeviceDestroy)(WGPUDevice device);
    void         (*wgpuDeviceRelease)(WGPUDevice device);

    void         (*wgpuQueueWriteBuffer)(WGPUQueue queue, WGPUBuffer buffer, uint64_t bufferOffset, const void *data, size_t size);
    void         (*wgpuQueueWriteTexture)(WGPUQueue queue, const WGPUTexelCopyTextureInfo *destination, const void *data, size_t dataSize, const WGPUTexelCopyBufferLayout *dataLayout, const WGPUExtent3D *writeSize);
    void         (*wgpuQueueSubmit)(WGPUQueue queue, size_t commandCount, const WGPUCommandBuffer *commands);
    WGPUFuture   (*wgpuQueueOnSubmittedWorkDone)(WGPUQueue queue, WGPUQueueWorkDoneCallbackInfo callbackInfo);
    void         (*wgpuQueueRelease)(WGPUQueue queue);

    // Surface
    void         (*wgpuSurfaceConfigure)(WGPUSurface surface, const WGPUSurfaceConfiguration *config);
    void         (*wgpuSurfaceGetCurrentTexture)(WGPUSurface surface, WGPUSurfaceTexture *surfaceTexture);
    WGPUStatus   (*wgpuSurfacePresent)(WGPUSurface surface);
    void         (*wgpuSurfaceUnconfigure)(WGPUSurface surface);
    void         (*wgpuSurfaceRelease)(WGPUSurface surface);

    // Buffers
    WGPUBuffer      (*wgpuDeviceCreateBuffer)(WGPUDevice device, const WGPUBufferDescriptor *descriptor);
    uint64_t        (*wgpuBufferGetSize)(WGPUBuffer buffer);
    WGPUBufferUsage (*wgpuBufferGetUsage)(WGPUBuffer buffer);
    WGPUFuture      (*wgpuBufferMapAsync)(WGPUBuffer buffer, WGPUMapMode mode, size_t offset, size_t size, WGPUBufferMapCallbackInfo callbackInfo);
    const void     *(*wgpuBufferGetConstMappedRange)(WGPUBuffer buffer, size_t offset, size_t size);
    void           *(*wgpuBufferGetMappedRange)(WGPUBuffer buffer, size_t offset, size_t size);
    void            (*wgpuBufferUnmap)(WGPUBuffer buffer);
    void            (*wgpuBufferDestroy)(WGPUBuffer buffer);
    void            (*wgpuBufferRelease)(WGPUBuffer buffer);

    // Textures / Views / Samplers
    WGPUTexture     (*wgpuDeviceCreateTexture)(WGPUDevice device, const WGPUTextureDescriptor *descriptor);
    WGPUTextureView (*wgpuTextureCreateView)(WGPUTexture texture, const WGPUTextureViewDescriptor *descriptor);
    uint32_t        (*wgpuTextureGetWidth)(WGPUTexture texture);
    uint32_t        (*wgpuTextureGetHeight)(WGPUTexture texture);
    WGPUTextureFormat (*wgpuTextureGetFormat)(WGPUTexture texture);
    void            (*wgpuTextureDestroy)(WGPUTexture texture);
    void            (*wgpuTextureRelease)(WGPUTexture texture);
    void            (*wgpuTextureViewRelease)(WGPUTextureView textureView);
    WGPUSampler     (*wgpuDeviceCreateSampler)(WGPUDevice device, const WGPUSamplerDescriptor *descriptor);
    void            (*wgpuSamplerRelease)(WGPUSampler sampler);

    // Shaders / Bind Groups / Pipelines
    WGPUShaderModule    (*wgpuDeviceCreateShaderModule)(WGPUDevice device, const WGPUShaderModuleDescriptor *descriptor);
    void                (*wgpuShaderModuleRelease)(WGPUShaderModule shaderModule);
    WGPUBindGroupLayout (*wgpuDeviceCreateBindGroupLayout)(WGPUDevice device, const WGPUBindGroupLayoutDescriptor *descriptor);
    void                (*wgpuBindGroupLayoutRelease)(WGPUBindGroupLayout bindGroupLayout);
    WGPUPipelineLayout  (*wgpuDeviceCreatePipelineLayout)(WGPUDevice device, const WGPUPipelineLayoutDescriptor *descriptor);
    void                (*wgpuPipelineLayoutRelease)(WGPUPipelineLayout pipelineLayout);
    WGPUBindGroup       (*wgpuDeviceCreateBindGroup)(WGPUDevice device, const WGPUBindGroupDescriptor *descriptor);
    void                (*wgpuBindGroupRelease)(WGPUBindGroup bindGroup);
    WGPUComputePipeline (*wgpuDeviceCreateComputePipeline)(WGPUDevice device, const WGPUComputePipelineDescriptor *descriptor);
    WGPUBindGroupLayout (*wgpuComputePipelineGetBindGroupLayout)(WGPUComputePipeline computePipeline, uint32_t groupIndex);
    void                (*wgpuComputePipelineRelease)(WGPUComputePipeline computePipeline);
    WGPURenderPipeline  (*wgpuDeviceCreateRenderPipeline)(WGPUDevice device, const WGPURenderPipelineDescriptor *descriptor);
    WGPUBindGroupLayout (*wgpuRenderPipelineGetBindGroupLayout)(WGPURenderPipeline renderPipeline, uint32_t groupIndex);
    void                (*wgpuRenderPipelineRelease)(WGPURenderPipeline renderPipeline);

    // Queries
    WGPUQuerySet        (*wgpuDeviceCreateQuerySet)(WGPUDevice device, const WGPUQuerySetDescriptor *descriptor);
    void                (*wgpuQuerySetDestroy)(WGPUQuerySet querySet);
    void                (*wgpuQuerySetRelease)(WGPUQuerySet querySet);

    // Command Encoder
    WGPUCommandEncoder     (*wgpuDeviceCreateCommandEncoder)(WGPUDevice device, const WGPUCommandEncoderDescriptor *descriptor);
    WGPUComputePassEncoder (*wgpuCommandEncoderBeginComputePass)(WGPUCommandEncoder commandEncoder, const WGPUComputePassDescriptor *descriptor);
    WGPURenderPassEncoder  (*wgpuCommandEncoderBeginRenderPass)(WGPUCommandEncoder commandEncoder, const WGPURenderPassDescriptor *descriptor);
    void (*wgpuCommandEncoderCopyBufferToBuffer)(WGPUCommandEncoder commandEncoder, WGPUBuffer source, uint64_t sourceOffset, WGPUBuffer destination, uint64_t destinationOffset, uint64_t size);
    void (*wgpuCommandEncoderCopyBufferToTexture)(WGPUCommandEncoder commandEncoder, const WGPUTexelCopyBufferInfo *source, const WGPUTexelCopyTextureInfo *destination, const WGPUExtent3D *copySize);
    void (*wgpuCommandEncoderCopyTextureToBuffer)(WGPUCommandEncoder commandEncoder, const WGPUTexelCopyTextureInfo *source, const WGPUTexelCopyBufferInfo *destination, const WGPUExtent3D *copySize);
    void (*wgpuCommandEncoderCopyTextureToTexture)(WGPUCommandEncoder commandEncoder, const WGPUTexelCopyTextureInfo *source, const WGPUTexelCopyTextureInfo *destination, const WGPUExtent3D *copySize);
    void (*wgpuCommandEncoderClearBuffer)(WGPUCommandEncoder commandEncoder, WGPUBuffer buffer, uint64_t offset, uint64_t size);
    void (*wgpuCommandEncoderResolveQuerySet)(WGPUCommandEncoder commandEncoder, WGPUQuerySet querySet, uint32_t firstQuery, uint32_t queryCount, WGPUBuffer destination, uint64_t destinationOffset);
    void (*wgpuCommandEncoderWriteTimestamp)(WGPUCommandEncoder commandEncoder, WGPUQuerySet querySet, uint32_t queryIndex);
    WGPUCommandBuffer (*wgpuCommandEncoderFinish)(WGPUCommandEncoder commandEncoder, const WGPUCommandBufferDescriptor *descriptor);
    void (*wgpuCommandEncoderRelease)(WGPUCommandEncoder commandEncoder);
    void (*wgpuCommandBufferRelease)(WGPUCommandBuffer commandBuffer);

    // Compute Pass Encoder
    void (*wgpuComputePassEncoderSetPipeline)(WGPUComputePassEncoder computePassEncoder, WGPUComputePipeline pipeline);
    void (*wgpuComputePassEncoderSetBindGroup)(WGPUComputePassEncoder computePassEncoder, uint32_t groupIndex, WGPUBindGroup group, size_t dynamicOffsetCount, const uint32_t *dynamicOffsets);
    void (*wgpuComputePassEncoderDispatchWorkgroups)(WGPUComputePassEncoder computePassEncoder, uint32_t workgroupCountX, uint32_t workgroupCountY, uint32_t workgroupCountZ);
    void (*wgpuComputePassEncoderDispatchWorkgroupsIndirect)(WGPUComputePassEncoder computePassEncoder, WGPUBuffer indirectBuffer, uint64_t indirectOffset);
    void (*wgpuComputePassEncoderEnd)(WGPUComputePassEncoder computePassEncoder);
    void (*wgpuComputePassEncoderRelease)(WGPUComputePassEncoder computePassEncoder);

    // Render Pass Encoder
    void (*wgpuRenderPassEncoderSetPipeline)(WGPURenderPassEncoder renderPassEncoder, WGPURenderPipeline pipeline);
    void (*wgpuRenderPassEncoderSetBindGroup)(WGPURenderPassEncoder renderPassEncoder, uint32_t groupIndex, WGPUBindGroup group, size_t dynamicOffsetCount, const uint32_t *dynamicOffsets);
    void (*wgpuRenderPassEncoderSetVertexBuffer)(WGPURenderPassEncoder renderPassEncoder, uint32_t slot, WGPUBuffer buffer, uint64_t offset, uint64_t size);
    void (*wgpuRenderPassEncoderSetIndexBuffer)(WGPURenderPassEncoder renderPassEncoder, WGPUBuffer buffer, WGPUIndexFormat format, uint64_t offset, uint64_t size);
    void (*wgpuRenderPassEncoderSetViewport)(WGPURenderPassEncoder renderPassEncoder, float x, float y, float width, float height, float minDepth, float maxDepth);
    void (*wgpuRenderPassEncoderSetScissorRect)(WGPURenderPassEncoder renderPassEncoder, uint32_t x, uint32_t y, uint32_t width, uint32_t height);
    void (*wgpuRenderPassEncoderSetBlendConstant)(WGPURenderPassEncoder renderPassEncoder, const WGPUColor *color);
    void (*wgpuRenderPassEncoderSetStencilReference)(WGPURenderPassEncoder renderPassEncoder, uint32_t reference);
    void (*wgpuRenderPassEncoderDraw)(WGPURenderPassEncoder renderPassEncoder, uint32_t vertexCount, uint32_t instanceCount, uint32_t firstVertex, uint32_t firstInstance);
    void (*wgpuRenderPassEncoderDrawIndexed)(WGPURenderPassEncoder renderPassEncoder, uint32_t indexCount, uint32_t instanceCount, uint32_t firstIndex, int32_t baseVertex, uint32_t firstInstance);
    void (*wgpuRenderPassEncoderDrawIndirect)(WGPURenderPassEncoder renderPassEncoder, WGPUBuffer indirectBuffer, uint64_t indirectOffset);
    void (*wgpuRenderPassEncoderDrawIndexedIndirect)(WGPURenderPassEncoder renderPassEncoder, WGPUBuffer indirectBuffer, uint64_t indirectOffset);
    void (*wgpuRenderPassEncoderEnd)(WGPURenderPassEncoder renderPassEncoder);
    void (*wgpuRenderPassEncoderRelease)(WGPURenderPassEncoder renderPassEncoder);
} GwApi;

typedef struct {
    int      active;
    uint32_t kind;
    uint32_t gen;
    uint32_t handle;
    void    *ptr;
} GwSlot;

typedef struct {
    uint32_t err_type;
    uint32_t msg_len;
    char     msg[GW_ERROR_MSG_MAX];
} GwQueuedError;

// Internal helpers shared across shim/*.c
extern GwApi   *gw_internal_api(void);
extern int      gw_internal_ready(void);
extern uint32_t gw_internal_alloc(uint32_t kind, void *ptr);
extern void    *gw_internal_get(uint32_t handle, uint32_t expected_kind);
extern void     gw_internal_free_slot(uint32_t handle, uint32_t expected_kind);
extern WGPUStringView gw_internal_sv(GwBytesRo s);
extern int64_t  gw_internal_copy_sv(WGPUStringView sv, GwBytesRw dst);
extern void     gw_internal_push_error(uint32_t err_type, WGPUStringView msg);

#endif // GOOSE_WGPU_BRIDGE_INTERNAL_H
