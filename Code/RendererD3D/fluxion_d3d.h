/* SPDX-License-Identifier: BSL-1.0 */
/* Fluxion D3D: Direct3D 11 and 12, DXGI and the HLSL compiler, loaded at run
 * time from System32 rather than linked, so a missing DLL or entry point is an
 * answer instead of a program that does not start.
 *
 * COM objects cross this API as void *: cast them to the SDK's interface types
 * (IDXGIFactory1, ID3D11Device, ID3D12Device, ID3DBlob) to go further. Nothing
 * here allocates, and nothing here draws: it stops at a device, a queue and an
 * honest answer about what the machine will do. */
#ifndef FLUXION_D3D_H
#define FLUXION_D3D_H

#include <stddef.h>
#include <stdint.h>

#include "fluxion_basics.h"

#define FX_D3D_ABI_VERSION 1u

#if defined(FX_D3D_SHARED)
#if defined(FX_D3D_BUILD)
#define FX_D3D_API FX_EXPORT
#else
#define FX_D3D_API FX_IMPORT
#endif
#else
#define FX_D3D_API
#endif

#if defined(_WIN32) && !defined(_WIN64)
#define FX_D3D_WINAPI __stdcall
#else
#define FX_D3D_WINAPI
#endif

#ifdef __cplusplus
extern "C" {
#endif

FX_D3D_API uint32_t fx_d3d_abi_version(void);

/* ---------------------------------------------------------------- HRESULT */

/* What every COM call returns: negative is failure, S_FALSE (1) is success. */
typedef int32_t fx_d3d_hresult;

#define FX_D3D_S_OK ((fx_d3d_hresult)0)
#define FX_D3D_S_FALSE ((fx_d3d_hresult)1)
#define FX_D3D_E_NOTIMPL ((fx_d3d_hresult)0x80004001u)
#define FX_D3D_E_NOINTERFACE ((fx_d3d_hresult)0x80004002u)
#define FX_D3D_E_POINTER ((fx_d3d_hresult)0x80004003u)
#define FX_D3D_E_FAIL ((fx_d3d_hresult)0x80004005u)
#define FX_D3D_E_INVALIDARG ((fx_d3d_hresult)0x80070057u)
#define FX_D3D_E_OUTOFMEMORY ((fx_d3d_hresult)0x8007000Eu)
#define FX_D3D_ERROR_MOD_NOT_FOUND ((fx_d3d_hresult)0x8007007Eu)
#define FX_D3D_ERROR_PROC_NOT_FOUND ((fx_d3d_hresult)0x8007007Fu)
#define FX_D3D_DXGI_ERROR_NOT_FOUND ((fx_d3d_hresult)0x887A0002u)
#define FX_D3D_DXGI_ERROR_UNSUPPORTED ((fx_d3d_hresult)0x887A0004u)
#define FX_D3D_DXGI_ERROR_DEVICE_REMOVED ((fx_d3d_hresult)0x887A0005u)
#define FX_D3D_DXGI_ERROR_SDK_COMPONENT_MISSING ((fx_d3d_hresult)0x887A002Du)

#define FX_D3D_SUCCEEDED(hr) ((fx_d3d_hresult)(hr) >= 0)
#define FX_D3D_FAILED(hr) ((fx_d3d_hresult)(hr) < 0)
#define FX_D3D_FACILITY(hr) (((uint32_t)(hr) >> 16) & 0x1FFFu)
#define FX_D3D_CODE(hr) ((uint32_t)(hr) & 0xFFFFu)

/* The SDK name, "DXGI_ERROR_DEVICE_REMOVED", or NULL for a value with none here. */
FX_D3D_API const char *fx_d3d_hresult_name(fx_d3d_hresult hr);
/* HRESULT_FROM_WIN32: 0x80070000 | code, and 0 stays 0. */
FX_D3D_API fx_d3d_hresult fx_d3d_hresult_from_win32(uint32_t code);

/* ------------------------------------------------------------------- GUID */

/* The 128-bit name COM gives an interface, laid out as the SDK's GUID. */
typedef struct fx_d3d_guid {
    uint32_t data1;
    uint16_t data2;
    uint16_t data3;
    uint8_t data4[8];
} fx_d3d_guid;

#define FX_D3D_GUID_STRING_LEN 38 /* {XXXXXXXX-XXXX-XXXX-XXXX-XXXXXXXXXXXX} */

/* 8-4-4-4-12 hex digits, braces optional, either case. 1 on success. */
FX_D3D_API int fx_d3d_guid_parse(const char *text, size_t len, fx_d3d_guid *out);
/* Upper case, with braces, NUL-terminated: out holds 39 bytes. */
FX_D3D_API void fx_d3d_guid_format(const fx_d3d_guid *guid, char *out);
FX_D3D_API int fx_d3d_guid_equal(const fx_d3d_guid *a, const fx_d3d_guid *b);
/* Bytes as Windows stores a GUID (little-endian fields) or as RFC 4122 writes
 * a UUID (big-endian fields). */
FX_D3D_API void fx_d3d_guid_to_bytes(const fx_d3d_guid *guid, int uuid_order, uint8_t *out16);
FX_D3D_API void fx_d3d_guid_from_bytes(const uint8_t *bytes16, int uuid_order, fx_d3d_guid *out);

/* The interfaces the calls below hand out. */
FX_D3D_API extern const fx_d3d_guid fx_d3d_iid_IUnknown;
FX_D3D_API extern const fx_d3d_guid fx_d3d_iid_IDXGIFactory1;
FX_D3D_API extern const fx_d3d_guid fx_d3d_iid_IDXGIAdapter1;
FX_D3D_API extern const fx_d3d_guid fx_d3d_iid_ID3D11Device;
FX_D3D_API extern const fx_d3d_guid fx_d3d_iid_ID3D12Device;
FX_D3D_API extern const fx_d3d_guid fx_d3d_iid_ID3D12CommandQueue;
FX_D3D_API extern const fx_d3d_guid fx_d3d_iid_ID3D12Debug;

/* ---------------------------------------------------------- feature levels */

/* D3D_FEATURE_LEVEL: major in bits 12-15, minor in 8-11. */
enum {
    FX_D3D_LEVEL_1_0_CORE = 0x1000,
    FX_D3D_LEVEL_9_1 = 0x9100,
    FX_D3D_LEVEL_9_2 = 0x9200,
    FX_D3D_LEVEL_9_3 = 0x9300,
    FX_D3D_LEVEL_10_0 = 0xA000,
    FX_D3D_LEVEL_10_1 = 0xA100,
    FX_D3D_LEVEL_11_0 = 0xB000,
    FX_D3D_LEVEL_11_1 = 0xB100,
    FX_D3D_LEVEL_12_0 = 0xC000,
    FX_D3D_LEVEL_12_1 = 0xC100,
    FX_D3D_LEVEL_12_2 = 0xC200
};

/* "12_1", or "1_0_CORE"; "" for a value that is not a level. */
FX_D3D_API const char *fx_d3d_level_name(uint32_t level);
/* "11_0", "11.0" or "1_0_core", either case; 0 for anything else. */
FX_D3D_API uint32_t fx_d3d_level_parse(const char *text, size_t len);
/* Every level from highest down to lowest, the order create calls want, as a
 * slice of one static list; NULL with *count 0 when the range is empty or
 * names a value that is not a level. */
FX_D3D_API const uint32_t *fx_d3d_levels(uint32_t highest, uint32_t lowest, uint32_t *count);

/* --------------------------------------------------------------- the DLLs */

typedef fx_d3d_hresult(FX_D3D_WINAPI *fx_d3d_pfn_create_factory)(const fx_d3d_guid *iid, void **out);
typedef fx_d3d_hresult(FX_D3D_WINAPI *fx_d3d_pfn_create_factory2)(uint32_t flags, const fx_d3d_guid *iid, void **out);
typedef fx_d3d_hresult(FX_D3D_WINAPI *fx_d3d_pfn_d3d11_create_device)(void *adapter, uint32_t driver_type, void *software,
                                                                      uint32_t flags, const uint32_t *levels,
                                                                      uint32_t level_count, uint32_t sdk_version,
                                                                      void **device, uint32_t *level, void **context);
typedef fx_d3d_hresult(FX_D3D_WINAPI *fx_d3d_pfn_d3d12_create_device)(void *adapter, uint32_t minimum_level,
                                                                      const fx_d3d_guid *iid, void **device);
typedef fx_d3d_hresult(FX_D3D_WINAPI *fx_d3d_pfn_get_interface)(const fx_d3d_guid *iid, void **out);

/* A #define in HLSL: name and definition, the list ended by two NULLs. */
typedef struct fx_d3d_macro {
    const char *name;
    const char *definition;
} fx_d3d_macro;

typedef fx_d3d_hresult(FX_D3D_WINAPI *fx_d3d_pfn_compile)(const void *source, size_t source_len, const char *name,
                                                          const fx_d3d_macro *defines, void *include,
                                                          const char *entry, const char *target, uint32_t flags1,
                                                          uint32_t flags2, void **code, void **errors);
typedef fx_d3d_hresult(FX_D3D_WINAPI *fx_d3d_pfn_preprocess)(const void *source, size_t source_len, const char *name,
                                                             const fx_d3d_macro *defines, void *include, void **text,
                                                             void **errors);
typedef fx_d3d_hresult(FX_D3D_WINAPI *fx_d3d_pfn_disassemble)(const void *code, size_t code_len, uint32_t flags,
                                                              const char *comments, void **text);
typedef fx_d3d_hresult(FX_D3D_WINAPI *fx_d3d_pfn_create_blob)(size_t size, void **blob);

/* Each DLL: its module and its entry points, the optional ones NULL where this
 * Windows does not have them. Opened from System32 and nowhere else. */
typedef struct fx_d3d_dxgi {
    void *library;
    fx_d3d_pfn_create_factory CreateDXGIFactory1;     /* Windows 7 */
    fx_d3d_pfn_create_factory CreateDXGIFactory;      /* optional */
    fx_d3d_pfn_create_factory2 CreateDXGIFactory2;    /* optional: 8.1 */
    fx_d3d_pfn_create_factory2 DXGIGetDebugInterface1; /* optional: Graphics Tools */
} fx_d3d_dxgi;

typedef struct fx_d3d_d3d11 {
    void *library;
    fx_d3d_pfn_d3d11_create_device D3D11CreateDevice;
    void (*D3D11CreateDeviceAndSwapChain)(void); /* optional */
} fx_d3d_d3d11;

typedef struct fx_d3d_d3d12 {
    void *library;
    fx_d3d_pfn_d3d12_create_device D3D12CreateDevice;
    fx_d3d_pfn_get_interface D3D12GetDebugInterface;     /* optional */
    void (*D3D12SerializeRootSignature)(void);           /* optional */
    void (*D3D12SerializeVersionedRootSignature)(void);  /* optional */
    void (*D3D12EnableExperimentalFeatures)(void);       /* optional */
    void (*D3D12GetInterface)(void);                     /* optional */
} fx_d3d_d3d12;

typedef struct fx_d3d_compiler {
    void *library;
    fx_d3d_pfn_compile D3DCompile;
    void (*D3DCompile2)(void);           /* optional */
    fx_d3d_pfn_preprocess D3DPreprocess; /* optional */
    fx_d3d_pfn_disassemble D3DDisassemble; /* optional */
    fx_d3d_pfn_create_blob D3DCreateBlob;  /* optional */
    void (*D3DStripShader)(void);        /* optional */
} fx_d3d_compiler;

/* Open the DLL and resolve its entry points: S_OK, or the Win32 error as an
 * HRESULT (ERROR_MOD_NOT_FOUND, ERROR_PROC_NOT_FOUND). On failure nothing is
 * left open. Unload closes it and clears the struct. */
FX_D3D_API fx_d3d_hresult fx_d3d_dxgi_load(fx_d3d_dxgi *out);
FX_D3D_API fx_d3d_hresult fx_d3d_d3d11_load(fx_d3d_d3d11 *out);
FX_D3D_API fx_d3d_hresult fx_d3d_d3d12_load(fx_d3d_d3d12 *out);
FX_D3D_API fx_d3d_hresult fx_d3d_compiler_load(fx_d3d_compiler *out);
FX_D3D_API void fx_d3d_dxgi_unload(fx_d3d_dxgi *lib);
FX_D3D_API void fx_d3d_d3d11_unload(fx_d3d_d3d11 *lib);
FX_D3D_API void fx_d3d_d3d12_unload(fx_d3d_d3d12 *lib);
FX_D3D_API void fx_d3d_compiler_unload(fx_d3d_compiler *lib);

/* --------------------------------------------------------------------- COM */

/* IUnknown::Release, and 0 for NULL. */
FX_D3D_API uint32_t fx_d3d_release(void *object);
FX_D3D_API uint32_t fx_d3d_add_ref(void *object);
FX_D3D_API fx_d3d_hresult fx_d3d_query_interface(void *object, const fx_d3d_guid *iid, void **out);
/* ID3DBlob's bytes. */
FX_D3D_API const void *fx_d3d_blob_data(void *blob);
FX_D3D_API size_t fx_d3d_blob_size(void *blob);

/* -------------------------------------------------------------------- DXGI */

/* IDXGIFactory1 from CreateDXGIFactory1, or with debug from
 * CreateDXGIFactory2 (DXGI_ERROR_UNSUPPORTED where that is missing). */
FX_D3D_API fx_d3d_hresult fx_d3d_dxgi_create_factory(const fx_d3d_dxgi *lib, int debug, void **factory);
/* IDXGIAdapter1 number index; DXGI_ERROR_NOT_FOUND past the last. */
FX_D3D_API fx_d3d_hresult fx_d3d_dxgi_adapter(void *factory, uint32_t index, void **adapter);
/* WARP, through IDXGIFactory4 (Windows 10). */
FX_D3D_API fx_d3d_hresult fx_d3d_dxgi_warp_adapter(void *factory, void **adapter);
/* By preference through IDXGIFactory6: 0 unspecified, 1 minimum power, 2 high performance. */
FX_D3D_API fx_d3d_hresult fx_d3d_dxgi_adapter_by_preference(void *factory, uint32_t index, uint32_t preference,
                                                            void **adapter);
/* Presenting without waiting for the vertical blank (IDXGIFactory5). */
FX_D3D_API int fx_d3d_dxgi_allows_tearing(void *factory);

enum {
    FX_D3D_VENDOR_AMD = 0x1002,
    FX_D3D_VENDOR_IMAGINATION = 0x1010,
    FX_D3D_VENDOR_NVIDIA = 0x10DE,
    FX_D3D_VENDOR_ARM = 0x13B5,
    FX_D3D_VENDOR_MICROSOFT = 0x1414,
    FX_D3D_VENDOR_QUALCOMM = 0x5143,
    FX_D3D_VENDOR_INTEL = 0x8086
};

/* What an adapter is: DXGI_ADAPTER_DESC1 with the name in UTF-8. */
typedef struct fx_d3d_adapter_info {
    char name[384]; /* NUL-terminated; empty if the driver's was malformed */
    uint32_t name_len;
    uint32_t vendor;
    uint32_t device_id;
    uint32_t subsystem_id;
    uint32_t revision;
    uint32_t software; /* the Basic Render Driver, WARP */
    uint32_t remote;
    uint32_t reserved;
    uint64_t dedicated_video_memory;
    uint64_t dedicated_system_memory;
    uint64_t shared_system_memory;
    int64_t luid;
} fx_d3d_adapter_info;

FX_D3D_API fx_d3d_hresult fx_d3d_dxgi_describe(void *adapter, fx_d3d_adapter_info *out);
/* "nvidia", "amd"...; "" for one not named here. */
FX_D3D_API const char *fx_d3d_vendor_name(uint32_t vendor);

/* -------------------------------------------------------------- Direct3D 11 */

enum {
    FX_D3D_DRIVER_UNKNOWN = 0, /* the one to pass with an adapter */
    FX_D3D_DRIVER_HARDWARE = 1,
    FX_D3D_DRIVER_REFERENCE = 2,
    FX_D3D_DRIVER_NULL = 3,
    FX_D3D_DRIVER_SOFTWARE = 4,
    FX_D3D_DRIVER_WARP = 5
};

#define FX_D3D11_CREATE_DEBUG 0x2u
#define FX_D3D11_CREATE_BGRA_SUPPORT 0x20u

/* A device and its immediate context on adapter (then driver_type is taken as
 * UNKNOWN) or on driver_type. levels NULL means 12_2 down to 11_0. A level the
 * runtime has never heard of is E_INVALIDARG for the whole call, so the list
 * is shortened from the top until it is accepted. */
FX_D3D_API fx_d3d_hresult fx_d3d_d3d11_create_device(const fx_d3d_d3d11 *lib, void *adapter, uint32_t driver_type,
                                                     uint32_t flags, const uint32_t *levels, uint32_t level_count,
                                                     void **device, void **context, uint32_t *level);
/* The highest level a device would be granted, asked without making one; 0
 * when this driver makes no device at all. */
FX_D3D_API uint32_t fx_d3d_d3d11_highest_level(const fx_d3d_d3d11 *lib, void *adapter, uint32_t driver_type);
FX_D3D_API fx_d3d_hresult fx_d3d_d3d11_removed_reason(void *device);

/* -------------------------------------------------------------- Direct3D 12 */

/* Would adapter (NULL: the default) give a device at minimum? Nothing made. */
FX_D3D_API int fx_d3d_d3d12_supports(const fx_d3d_d3d12 *lib, void *adapter, uint32_t minimum);
/* The highest level a device on adapter would be granted; 0 for none. */
FX_D3D_API uint32_t fx_d3d_d3d12_highest_supported(const fx_d3d_d3d12 *lib, void *adapter);
/* The debug layer is installed (asked for and given straight back). */
FX_D3D_API int fx_d3d_d3d12_debug_layer_available(const fx_d3d_d3d12 *lib);
FX_D3D_API fx_d3d_hresult fx_d3d_d3d12_enable_debug_layer(const fx_d3d_d3d12 *lib);
FX_D3D_API fx_d3d_hresult fx_d3d_d3d12_create_device(const fx_d3d_d3d12 *lib, void *adapter, uint32_t minimum,
                                                     void **device);
/* What a live device reports: its highest level, its highest shader model
 * (0x51 for 5.1 ... 0x68 for 6.8), its node count. */
FX_D3D_API fx_d3d_hresult fx_d3d_d3d12_level(void *device, uint32_t *level);
FX_D3D_API fx_d3d_hresult fx_d3d_d3d12_shader_model(void *device, uint32_t *model);
FX_D3D_API uint32_t fx_d3d_d3d12_node_count(void *device);

enum { FX_D3D12_QUEUE_DIRECT = 0, FX_D3D12_QUEUE_BUNDLE = 1, FX_D3D12_QUEUE_COMPUTE = 2, FX_D3D12_QUEUE_COPY = 3 };

FX_D3D_API fx_d3d_hresult fx_d3d_d3d12_create_queue(void *device, uint32_t type, int32_t priority, uint32_t flags,
                                                    void **queue);

/* --------------------------------------------------------------------- HLSL */

#define FX_D3D_COMPILE_DEBUG 0x1u
#define FX_D3D_COMPILE_SKIP_OPTIMIZATION 0x4u
#define FX_D3D_COMPILE_OPTIMIZATION_LEVEL0 0x4000u
#define FX_D3D_COMPILE_OPTIMIZATION_LEVEL3 0x8000u
#define FX_D3D_COMPILE_WARNINGS_ARE_ERRORS 0x40000u

/* What the compiler said: the result, the bytecode (or text), and its messages
 * kept alongside rather than thrown away. Release both blobs when done. */
typedef struct fx_d3d_output {
    fx_d3d_hresult result;
    uint32_t reserved;
    void *code;
    void *messages;
} fx_d3d_output;

/* entry NULL means "main"; target as "vs_5_0". */
FX_D3D_API fx_d3d_output fx_d3d_compile(const fx_d3d_compiler *lib, const char *source, size_t len, const char *name,
                                        const fx_d3d_macro *defines, const char *entry, const char *target,
                                        uint32_t flags);
FX_D3D_API fx_d3d_output fx_d3d_preprocess(const fx_d3d_compiler *lib, const char *source, size_t len,
                                           const char *name, const fx_d3d_macro *defines);
FX_D3D_API fx_d3d_hresult fx_d3d_disassemble(const fx_d3d_compiler *lib, const void *code, size_t len, void **text);
FX_D3D_API void fx_d3d_output_release(fx_d3d_output *output);

/* ------------------------------------------------------- the whole machine */

/* What the four DLLs on this machine will do, found out by asking them. */
typedef struct fx_d3d_support {
    uint32_t dxgi;              /* dxgi.dll made a factory */
    uint32_t adapters;          /* software ones included */
    uint32_t hardware_adapters;
    uint32_t tearing;
    uint32_t d3d11;             /* highest level on the default hardware, 0 none */
    uint32_t d3d12;             /* the same for Direct3D 12 */
    uint32_t d3d12_warp;        /* Direct3D 12 on WARP */
    uint32_t d3d12_debug_layer; /* Graphics Tools installed */
    uint32_t compiler;          /* d3dcompiler_47.dll is in System32 */
    uint32_t reserved;
} fx_d3d_support;

/* Open the DLLs, ask, close them again. Nothing is left behind, and a missing
 * DLL is an answer rather than a failure. */
FX_D3D_API void fx_d3d_detect(fx_d3d_support *out);

#ifdef __cplusplus
}
#endif

#endif
