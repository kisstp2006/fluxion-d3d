/* SPDX-License-Identifier: BSL-1.0 */
#include "fluxion_d3d.h"

#include "fluxion_dyn.h"

#include <string.h>

#if defined(_WIN32)
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d11.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#endif

_Static_assert(sizeof(fx_d3d_guid) == 16, "a GUID is 16 bytes");

FX_D3D_API uint32_t fx_d3d_abi_version(void) { return FX_D3D_ABI_VERSION; }

/* ---------------------------------------------------------------- HRESULT */

typedef struct named { uint32_t value; const char *name; } named;

/* Sorted by value, so a name is a binary search. */
static const named hresult_names[] = {
    {0x00000000u, "S_OK"},
    {0x00000001u, "S_FALSE"},
    {0x80004001u, "E_NOTIMPL"},
    {0x80004002u, "E_NOINTERFACE"},
    {0x80004003u, "E_POINTER"},
    {0x80004004u, "E_ABORT"},
    {0x80004005u, "E_FAIL"},
    {0x8000FFFFu, "E_UNEXPECTED"},
    {0x80070002u, "ERROR_FILE_NOT_FOUND"},
    {0x80070005u, "E_ACCESSDENIED"},
    {0x80070006u, "E_HANDLE"},
    {0x8007000Eu, "E_OUTOFMEMORY"},
    {0x80070057u, "E_INVALIDARG"},
    {0x8007007Eu, "ERROR_MOD_NOT_FOUND"},
    {0x8007007Fu, "ERROR_PROC_NOT_FOUND"},
    {0x887A0001u, "DXGI_ERROR_INVALID_CALL"},
    {0x887A0002u, "DXGI_ERROR_NOT_FOUND"},
    {0x887A0003u, "DXGI_ERROR_MORE_DATA"},
    {0x887A0004u, "DXGI_ERROR_UNSUPPORTED"},
    {0x887A0005u, "DXGI_ERROR_DEVICE_REMOVED"},
    {0x887A0006u, "DXGI_ERROR_DEVICE_HUNG"},
    {0x887A0007u, "DXGI_ERROR_DEVICE_RESET"},
    {0x887A000Au, "DXGI_ERROR_WAS_STILL_DRAWING"},
    {0x887A000Bu, "DXGI_ERROR_FRAME_STATISTICS_DISJOINT"},
    {0x887A000Cu, "DXGI_ERROR_GRAPHICS_VIDPN_SOURCE_IN_USE"},
    {0x887A0020u, "DXGI_ERROR_DRIVER_INTERNAL_ERROR"},
    {0x887A0021u, "DXGI_ERROR_NONEXCLUSIVE"},
    {0x887A0022u, "DXGI_ERROR_NOT_CURRENTLY_AVAILABLE"},
    {0x887A0023u, "DXGI_ERROR_REMOTE_CLIENT_DISCONNECTED"},
    {0x887A0024u, "DXGI_ERROR_REMOTE_OUTOFMEMORY"},
    {0x887A0026u, "DXGI_ERROR_ACCESS_LOST"},
    {0x887A0027u, "DXGI_ERROR_WAIT_TIMEOUT"},
    {0x887A0028u, "DXGI_ERROR_SESSION_DISCONNECTED"},
    {0x887A0029u, "DXGI_ERROR_RESTRICT_TO_OUTPUT_STALE"},
    {0x887A002Au, "DXGI_ERROR_CANNOT_PROTECT_CONTENT"},
    {0x887A002Bu, "DXGI_ERROR_ACCESS_DENIED"},
    {0x887A002Cu, "DXGI_ERROR_NAME_ALREADY_EXISTS"},
    {0x887A002Du, "DXGI_ERROR_SDK_COMPONENT_MISSING"},
    {0x887C0001u, "D3D11_ERROR_TOO_MANY_UNIQUE_STATE_OBJECTS"},
    {0x887C0002u, "D3D11_ERROR_FILE_NOT_FOUND"},
    {0x887C0003u, "D3D11_ERROR_TOO_MANY_UNIQUE_VIEW_OBJECTS"},
    {0x887C0004u, "D3D11_ERROR_DEFERRED_CONTEXT_MAP_WITHOUT_INITIAL_DISCARD"},
    {0x887E0001u, "D3D12_ERROR_ADAPTER_NOT_FOUND"},
    {0x887E0002u, "D3D12_ERROR_DRIVER_VERSION_MISMATCH"},
};

FX_D3D_API const char *fx_d3d_hresult_name(fx_d3d_hresult hr) {
    uint32_t v = (uint32_t)hr;
    size_t lo = 0, hi = sizeof hresult_names / sizeof hresult_names[0];
    while (lo < hi) {
        size_t mid = (lo + hi) / 2;
        if (hresult_names[mid].value < v) lo = mid + 1;
        else hi = mid;
    }
    return lo < sizeof hresult_names / sizeof hresult_names[0] && hresult_names[lo].value == v ? hresult_names[lo].name
                                                                                               : NULL;
}

FX_D3D_API fx_d3d_hresult fx_d3d_hresult_from_win32(uint32_t code) {
    return (fx_d3d_hresult)(code == 0 || (code & 0x80000000u) ? code : 0x80070000u | (code & 0xFFFFu));
}

/* ------------------------------------------------------------------- GUID */

static int hex(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    c = (char)(c | 0x20);
    return c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}

FX_D3D_API int fx_d3d_guid_parse(const char *text, size_t len, fx_d3d_guid *out) {
    if (!text || !out) return 0;
    if (len == FX_D3D_GUID_STRING_LEN && text[0] == '{' && text[len - 1] == '}') text++, len -= 2;
    if (len != 36 || text[8] != '-' || text[13] != '-' || text[18] != '-' || text[23] != '-') return 0;
    uint8_t d[32];
    size_t n = 0;
    for (size_t i = 0; i < 36; i++) {
        if (i == 8 || i == 13 || i == 18 || i == 23) continue;
        int v = hex(text[i]);
        if (v < 0) return 0;
        d[n++] = (uint8_t)v;
    }
    uint32_t a = 0;
    for (int i = 0; i < 8; i++) a = a << 4 | d[i];
    out->data1 = a;
    out->data2 = (uint16_t)(d[8] << 12 | d[9] << 8 | d[10] << 4 | d[11]);
    out->data3 = (uint16_t)(d[12] << 12 | d[13] << 8 | d[14] << 4 | d[15]);
    for (int i = 0; i < 8; i++) out->data4[i] = (uint8_t)(d[16 + i * 2] << 4 | d[17 + i * 2]);
    return 1;
}

FX_D3D_API void fx_d3d_guid_format(const fx_d3d_guid *g, char *out) {
    static const char digits[] = "0123456789ABCDEF";
    uint8_t b[16];
    fx_d3d_guid_to_bytes(g, 1, b);
    char *p = out;
    *p++ = '{';
    for (int i = 0; i < 16; i++) {
        if (i == 4 || i == 6 || i == 8 || i == 10) *p++ = '-';
        *p++ = digits[b[i] >> 4];
        *p++ = digits[b[i] & 15];
    }
    *p++ = '}';
    *p = 0;
}

FX_D3D_API int fx_d3d_guid_equal(const fx_d3d_guid *a, const fx_d3d_guid *b) { return memcmp(a, b, 16) == 0; }

FX_D3D_API void fx_d3d_guid_to_bytes(const fx_d3d_guid *g, int uuid_order, uint8_t *o) {
    if (uuid_order) {
        o[0] = (uint8_t)(g->data1 >> 24), o[1] = (uint8_t)(g->data1 >> 16), o[2] = (uint8_t)(g->data1 >> 8);
        o[3] = (uint8_t)g->data1, o[4] = (uint8_t)(g->data2 >> 8), o[5] = (uint8_t)g->data2;
        o[6] = (uint8_t)(g->data3 >> 8), o[7] = (uint8_t)g->data3;
    } else {
        o[0] = (uint8_t)g->data1, o[1] = (uint8_t)(g->data1 >> 8), o[2] = (uint8_t)(g->data1 >> 16);
        o[3] = (uint8_t)(g->data1 >> 24), o[4] = (uint8_t)g->data2, o[5] = (uint8_t)(g->data2 >> 8);
        o[6] = (uint8_t)g->data3, o[7] = (uint8_t)(g->data3 >> 8);
    }
    memcpy(o + 8, g->data4, 8);
}

FX_D3D_API void fx_d3d_guid_from_bytes(const uint8_t *b, int uuid_order, fx_d3d_guid *out) {
    if (uuid_order) {
        out->data1 = (uint32_t)b[0] << 24 | (uint32_t)b[1] << 16 | (uint32_t)b[2] << 8 | b[3];
        out->data2 = (uint16_t)(b[4] << 8 | b[5]);
        out->data3 = (uint16_t)(b[6] << 8 | b[7]);
    } else {
        out->data1 = (uint32_t)b[3] << 24 | (uint32_t)b[2] << 16 | (uint32_t)b[1] << 8 | b[0];
        out->data2 = (uint16_t)(b[5] << 8 | b[4]);
        out->data3 = (uint16_t)(b[7] << 8 | b[6]);
    }
    memcpy(out->data4, b + 8, 8);
}

const fx_d3d_guid fx_d3d_iid_IUnknown = {0x00000000, 0x0000, 0x0000, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
const fx_d3d_guid fx_d3d_iid_IDXGIFactory1 = {0x770AAE78, 0xF26F, 0x4DBA, {0xA8, 0x29, 0x25, 0x3C, 0x83, 0xD1, 0xB3, 0x87}};
const fx_d3d_guid fx_d3d_iid_IDXGIAdapter1 = {0x29038F61, 0x3839, 0x4626, {0x91, 0xFD, 0x08, 0x68, 0x79, 0x01, 0x1A, 0x05}};
const fx_d3d_guid fx_d3d_iid_ID3D11Device = {0xDB6F6DDB, 0xAC77, 0x4E88, {0x82, 0x53, 0x81, 0x9D, 0xF9, 0xBB, 0xF1, 0x40}};
const fx_d3d_guid fx_d3d_iid_ID3D12Device = {0x189819F1, 0x1DB6, 0x4B57, {0xBE, 0x54, 0x18, 0x21, 0x33, 0x9B, 0x85, 0xF7}};
const fx_d3d_guid fx_d3d_iid_ID3D12CommandQueue = {0x0EC870A6, 0x5D7E, 0x4C22, {0x8C, 0xFC, 0x5B, 0xAA, 0xE0, 0x76, 0x16, 0xED}};
const fx_d3d_guid fx_d3d_iid_ID3D12Debug = {0x344488B7, 0x6846, 0x474B, {0xB9, 0x89, 0xF0, 0x27, 0x44, 0x82, 0x45, 0xE0}};
static const fx_d3d_guid iid_IDXGIFactory4 = {0x1BC6EA02, 0xEF36, 0x464F, {0xBF, 0x0C, 0x21, 0xCA, 0x39, 0xE5, 0x16, 0x8A}};
static const fx_d3d_guid iid_IDXGIFactory5 = {0x7632E1F5, 0xEE65, 0x4DCA, {0x87, 0xFD, 0x84, 0xCD, 0x75, 0xF8, 0x83, 0x8D}};
static const fx_d3d_guid iid_IDXGIFactory6 = {0xC1B6694F, 0xFF09, 0x44A9, {0xB0, 0x3C, 0x77, 0x90, 0x0A, 0x0A, 0x1D, 0x17}};

/* ---------------------------------------------------------- feature levels */

/* Highest first, the order both create calls want. */
static const uint32_t ladder[] = {FX_D3D_LEVEL_12_2, FX_D3D_LEVEL_12_1, FX_D3D_LEVEL_12_0, FX_D3D_LEVEL_11_1,
                                  FX_D3D_LEVEL_11_0, FX_D3D_LEVEL_10_1, FX_D3D_LEVEL_10_0, FX_D3D_LEVEL_9_3,
                                  FX_D3D_LEVEL_9_2,  FX_D3D_LEVEL_9_1,  FX_D3D_LEVEL_1_0_CORE};
#define LADDER (sizeof ladder / sizeof ladder[0])
#define D3D12_LEVELS 5 /* 12_2 down to 11_0 */

static int rung(uint32_t level) {
    for (int i = 0; i < (int)LADDER; i++)
        if (ladder[i] == level) return i;
    return -1;
}

FX_D3D_API const char *fx_d3d_level_name(uint32_t level) {
    static const char *const names[] = {"12_2", "12_1", "12_0", "11_1", "11_0", "10_1",
                                        "10_0", "9_3",  "9_2",  "9_1",  "1_0_CORE"};
    int i = rung(level);
    return i < 0 ? "" : names[i];
}

FX_D3D_API uint32_t fx_d3d_level_parse(const char *t, size_t len) {
    if (!t) return 0;
    if (len == 8) {
        static const char core[] = "1_0_core";
        size_t i = 0;
        while (i < 8 && (t[i] >= 'A' && t[i] <= 'Z' ? t[i] | 0x20 : t[i]) == core[i]) i++;
        if (i == 8) return FX_D3D_LEVEL_1_0_CORE;
    }
    uint32_t high = 0, low = 0;
    size_t i = 0, d = 0;
    for (; i < len && t[i] >= '0' && t[i] <= '9' && d < 3; i++, d++) high = high * 10 + (uint32_t)(t[i] - '0');
    if (!d || i >= len || (t[i] != '_' && t[i] != '.')) return 0;
    i++, d = 0;
    for (; i < len && t[i] >= '0' && t[i] <= '9' && d < 3; i++, d++) low = low * 10 + (uint32_t)(t[i] - '0');
    if (!d || i != len || high > 15 || low > 15) return 0;
    uint32_t v = high << 12 | low << 8;
    return rung(v) >= 0 && v != FX_D3D_LEVEL_1_0_CORE ? v : 0;
}

FX_D3D_API const uint32_t *fx_d3d_levels(uint32_t highest, uint32_t lowest, uint32_t *count) {
    int a = rung(highest), b = rung(lowest);
    if (a < 0 || b < a) {
        if (count) *count = 0;
        return NULL;
    }
    if (count) *count = (uint32_t)(b - a + 1);
    return ladder + a;
}

#if defined(_WIN32)

/* --------------------------------------------------------------- the DLLs */

/* Opens name from System32 and fills the struct's entry points after its
 * library field, the first required ones counted by required. */
static fx_d3d_hresult open_dll(const char *name, void **slots, const char *const *names, size_t count, size_t required) {
    fx_dyn_handle lib = NULL;
    if (fx_dyn_open_system(name, &lib) != FX_DYN_OK) return FX_D3D_ERROR_MOD_NOT_FOUND;
    for (size_t i = 0; i < count; i++) {
        fx_dyn_proc p = fx_dyn_symbol(lib, names[i]);
        if (!p && i < required) {
            fx_dyn_close(lib);
            memset(slots, 0, (count + 1) * sizeof(void *));
            return FX_D3D_ERROR_PROC_NOT_FOUND;
        }
        memcpy(&slots[i + 1], &p, sizeof p);
    }
    slots[0] = lib;
    return FX_D3D_S_OK;
}

#define OPEN(dll, out, required, ...)                                                                     \
    do {                                                                                                  \
        static const char *const names[] = {__VA_ARGS__};                                                 \
        _Static_assert(sizeof *(out) == (1 + sizeof names / sizeof names[0]) * sizeof(void *), "entries"); \
        return open_dll(dll, (void **)(void *)(out), names, sizeof names / sizeof names[0], required);    \
    } while (0)

FX_D3D_API fx_d3d_hresult fx_d3d_dxgi_load(fx_d3d_dxgi *out) {
    OPEN("dxgi.dll", out, 1, "CreateDXGIFactory1", "CreateDXGIFactory", "CreateDXGIFactory2", "DXGIGetDebugInterface1");
}
FX_D3D_API fx_d3d_hresult fx_d3d_d3d11_load(fx_d3d_d3d11 *out) {
    OPEN("d3d11.dll", out, 1, "D3D11CreateDevice", "D3D11CreateDeviceAndSwapChain");
}
FX_D3D_API fx_d3d_hresult fx_d3d_d3d12_load(fx_d3d_d3d12 *out) {
    OPEN("d3d12.dll", out, 1, "D3D12CreateDevice", "D3D12GetDebugInterface", "D3D12SerializeRootSignature",
         "D3D12SerializeVersionedRootSignature", "D3D12EnableExperimentalFeatures", "D3D12GetInterface");
}
FX_D3D_API fx_d3d_hresult fx_d3d_compiler_load(fx_d3d_compiler *out) {
    OPEN("d3dcompiler_47.dll", out, 1, "D3DCompile", "D3DCompile2", "D3DPreprocess", "D3DDisassemble", "D3DCreateBlob",
         "D3DStripShader");
}

#define UNLOAD(lib)                              \
    do {                                         \
        if (!(lib)) return;                      \
        fx_dyn_close((lib)->library);            \
        memset((lib), 0, sizeof *(lib));         \
    } while (0)

FX_D3D_API void fx_d3d_dxgi_unload(fx_d3d_dxgi *lib) { UNLOAD(lib); }
FX_D3D_API void fx_d3d_d3d11_unload(fx_d3d_d3d11 *lib) { UNLOAD(lib); }
FX_D3D_API void fx_d3d_d3d12_unload(fx_d3d_d3d12 *lib) { UNLOAD(lib); }
FX_D3D_API void fx_d3d_compiler_unload(fx_d3d_compiler *lib) { UNLOAD(lib); }

/* --------------------------------------------------------------------- COM */

#define IID(g) ((REFIID)(const void *)(g))

FX_D3D_API uint32_t fx_d3d_release(void *o) { return o ? IUnknown_Release((IUnknown *)o) : 0; }
FX_D3D_API uint32_t fx_d3d_add_ref(void *o) { return o ? IUnknown_AddRef((IUnknown *)o) : 0; }

FX_D3D_API fx_d3d_hresult fx_d3d_query_interface(void *o, const fx_d3d_guid *iid, void **out) {
    if (!o || !out) return FX_D3D_E_POINTER;
    *out = NULL;
    return IUnknown_QueryInterface((IUnknown *)o, IID(iid), out);
}

FX_D3D_API const void *fx_d3d_blob_data(void *blob) { return blob ? ID3D10Blob_GetBufferPointer((ID3DBlob *)blob) : NULL; }
FX_D3D_API size_t fx_d3d_blob_size(void *blob) { return blob ? ID3D10Blob_GetBufferSize((ID3DBlob *)blob) : 0; }

/* -------------------------------------------------------------------- DXGI */

FX_D3D_API fx_d3d_hresult fx_d3d_dxgi_create_factory(const fx_d3d_dxgi *lib, int debug, void **factory) {
    if (!lib || !factory) return FX_D3D_E_POINTER;
    *factory = NULL;
    if (!debug) return lib->CreateDXGIFactory1(&fx_d3d_iid_IDXGIFactory1, factory);
    if (!lib->CreateDXGIFactory2) return FX_D3D_DXGI_ERROR_UNSUPPORTED;
    return lib->CreateDXGIFactory2(1u /* DXGI_CREATE_FACTORY_DEBUG */, &fx_d3d_iid_IDXGIFactory1, factory);
}

FX_D3D_API fx_d3d_hresult fx_d3d_dxgi_adapter(void *factory, uint32_t index, void **adapter) {
    *adapter = NULL;
    return IDXGIFactory1_EnumAdapters1((IDXGIFactory1 *)factory, index, (IDXGIAdapter1 **)adapter);
}

FX_D3D_API fx_d3d_hresult fx_d3d_dxgi_warp_adapter(void *factory, void **adapter) {
    *adapter = NULL;
    IDXGIFactory4 *f4 = NULL;
    HRESULT hr = IDXGIFactory1_QueryInterface((IDXGIFactory1 *)factory, IID(&iid_IDXGIFactory4), (void **)&f4);
    if (FAILED(hr)) return hr;
    hr = IDXGIFactory4_EnumWarpAdapter(f4, IID(&fx_d3d_iid_IDXGIAdapter1), adapter);
    IDXGIFactory4_Release(f4);
    return hr;
}

FX_D3D_API fx_d3d_hresult fx_d3d_dxgi_adapter_by_preference(void *factory, uint32_t index, uint32_t preference,
                                                            void **adapter) {
    *adapter = NULL;
    IDXGIFactory6 *f6 = NULL;
    HRESULT hr = IDXGIFactory1_QueryInterface((IDXGIFactory1 *)factory, IID(&iid_IDXGIFactory6), (void **)&f6);
    if (FAILED(hr)) return hr;
    hr = IDXGIFactory6_EnumAdapterByGpuPreference(f6, index, (DXGI_GPU_PREFERENCE)preference,
                                                  IID(&fx_d3d_iid_IDXGIAdapter1), adapter);
    IDXGIFactory6_Release(f6);
    return hr;
}

FX_D3D_API int fx_d3d_dxgi_allows_tearing(void *factory) {
    IDXGIFactory5 *f5 = NULL;
    if (FAILED(IDXGIFactory1_QueryInterface((IDXGIFactory1 *)factory, IID(&iid_IDXGIFactory5), (void **)&f5))) return 0;
    BOOL allowed = FALSE;
    HRESULT hr = IDXGIFactory5_CheckFeatureSupport(f5, DXGI_FEATURE_PRESENT_ALLOW_TEARING, &allowed, sizeof allowed);
    IDXGIFactory5_Release(f5);
    return SUCCEEDED(hr) && allowed;
}

/* UTF-16 to UTF-8, stopping at the first NUL; 0 for a malformed name. */
static uint32_t utf8(const WCHAR *w, size_t wn, char *out, size_t cap) {
    size_t o = 0;
    for (size_t i = 0; i < wn && w[i]; i++) {
        uint32_t c = w[i];
        if (c >= 0xD800 && c < 0xDC00) {
            if (i + 1 >= wn || w[i + 1] < 0xDC00 || w[i + 1] >= 0xE000) return out[0] = 0, 0;
            c = 0x10000 + ((c - 0xD800) << 10) + (uint32_t)(w[++i] - 0xDC00);
        } else if (c >= 0xDC00 && c < 0xE000) {
            return out[0] = 0, 0;
        }
        if (o + 4 >= cap) break;
        if (c < 0x80) out[o++] = (char)c;
        else if (c < 0x800) out[o++] = (char)(0xC0 | c >> 6), out[o++] = (char)(0x80 | (c & 63));
        else if (c < 0x10000)
            out[o++] = (char)(0xE0 | c >> 12), out[o++] = (char)(0x80 | (c >> 6 & 63)), out[o++] = (char)(0x80 | (c & 63));
        else
            out[o++] = (char)(0xF0 | c >> 18), out[o++] = (char)(0x80 | (c >> 12 & 63)),
            out[o++] = (char)(0x80 | (c >> 6 & 63)), out[o++] = (char)(0x80 | (c & 63));
    }
    out[o] = 0;
    return (uint32_t)o;
}

FX_D3D_API fx_d3d_hresult fx_d3d_dxgi_describe(void *adapter, fx_d3d_adapter_info *out) {
    DXGI_ADAPTER_DESC1 d;
    HRESULT hr = IDXGIAdapter1_GetDesc1((IDXGIAdapter1 *)adapter, &d);
    if (FAILED(hr)) return hr;
    out->name_len = utf8(d.Description, 128, out->name, sizeof out->name);
    out->vendor = d.VendorId, out->device_id = d.DeviceId, out->subsystem_id = d.SubSysId, out->revision = d.Revision;
    out->software = (d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) != 0;
    out->remote = (d.Flags & DXGI_ADAPTER_FLAG_REMOTE) != 0;
    out->reserved = 0;
    out->dedicated_video_memory = d.DedicatedVideoMemory;
    out->dedicated_system_memory = d.DedicatedSystemMemory;
    out->shared_system_memory = d.SharedSystemMemory;
    out->luid = (int64_t)((uint64_t)(uint32_t)d.AdapterLuid.HighPart << 32 | d.AdapterLuid.LowPart);
    return S_OK;
}

#endif /* _WIN32 */

FX_D3D_API const char *fx_d3d_vendor_name(uint32_t vendor) {
    switch (vendor) {
    case FX_D3D_VENDOR_AMD: return "amd";
    case FX_D3D_VENDOR_IMAGINATION: return "imagination";
    case FX_D3D_VENDOR_NVIDIA: return "nvidia";
    case FX_D3D_VENDOR_ARM: return "arm";
    case FX_D3D_VENDOR_MICROSOFT: return "microsoft";
    case FX_D3D_VENDOR_QUALCOMM: return "qualcomm";
    case FX_D3D_VENDOR_INTEL: return "intel";
    default: return "";
    }
}

#if defined(_WIN32)

/* -------------------------------------------------------------- Direct3D 11 */

/* How far down the ladder this process's runtime starts accepting levels: a
 * level it has never heard of fails the whole call with E_INVALIDARG, and the
 * answer does not change while the process runs, so it is found once. */
static volatile LONG d3d11_known_top = -1;

/* levels NULL: the ladder from where the runtime starts knowing levels down
 * to last (exclusive), and the start is learnt from the answer. */
static fx_d3d_hresult d3d11_call(const fx_d3d_d3d11 *lib, void *adapter, uint32_t driver, uint32_t flags,
                                 const uint32_t *levels, uint32_t count, uint32_t last, void **device, void **context,
                                 uint32_t *level) {
    uint32_t granted = 0;
    int learn = !levels;
    if (learn) {
        LONG top = d3d11_known_top;
        levels = ladder + (top < 0 ? 0 : top);
        count = last - (uint32_t)(top < 0 ? 0 : top);
        learn = top < 0;
    }
    for (;;) {
        HRESULT hr = lib->D3D11CreateDevice(adapter, adapter ? FX_D3D_DRIVER_UNKNOWN : driver, NULL, flags, levels, count,
                                            D3D11_SDK_VERSION, device, &granted, context);
        if (hr == E_INVALIDARG && count > 1) {
            levels++, count--;
            continue;
        }
        if (SUCCEEDED(hr)) {
            if (learn) InterlockedExchange(&d3d11_known_top, (LONG)(levels - ladder));
            if (level) *level = granted;
        }
        return hr;
    }
}

FX_D3D_API fx_d3d_hresult fx_d3d_d3d11_create_device(const fx_d3d_d3d11 *lib, void *adapter, uint32_t driver_type,
                                                     uint32_t flags, const uint32_t *levels, uint32_t level_count,
                                                     void **device, void **context, uint32_t *level) {
    if (!lib || !device) return FX_D3D_E_POINTER;
    *device = NULL;
    if (context) *context = NULL;
    return d3d11_call(lib, adapter, driver_type, flags, levels, level_count, D3D12_LEVELS, device, context, level);
}

FX_D3D_API uint32_t fx_d3d_d3d11_highest_level(const fx_d3d_d3d11 *lib, void *adapter, uint32_t driver_type) {
    uint32_t level = 0;
    /* Every level down to 9_1: this asks what the driver would grant, not
     * whether it reaches a floor. */
    if (FAILED(d3d11_call(lib, adapter, driver_type, 0, NULL, 0, LADDER - 1, NULL, NULL, &level))) return 0;
    return level;
}

FX_D3D_API fx_d3d_hresult fx_d3d_d3d11_removed_reason(void *device) {
    return ID3D11Device_GetDeviceRemovedReason((ID3D11Device *)device);
}

/* -------------------------------------------------------------- Direct3D 12 */

FX_D3D_API int fx_d3d_d3d12_supports(const fx_d3d_d3d12 *lib, void *adapter, uint32_t minimum) {
    return SUCCEEDED(lib->D3D12CreateDevice(adapter, minimum, &fx_d3d_iid_ID3D12Device, NULL));
}

FX_D3D_API uint32_t fx_d3d_d3d12_highest_supported(const fx_d3d_d3d12 *lib, void *adapter) {
    /* The query form from the top down: a refused level answers at once,
     * and the first granted one brings the driver up once, which costs less
     * than creating a device at the floor and asking it. */
    for (int i = 0; i < D3D12_LEVELS; i++)
        if (fx_d3d_d3d12_supports(lib, adapter, ladder[i])) return ladder[i];
    return 0;
}

FX_D3D_API int fx_d3d_d3d12_debug_layer_available(const fx_d3d_d3d12 *lib) {
    void *debug = NULL;
    if (!lib->D3D12GetDebugInterface || FAILED(lib->D3D12GetDebugInterface(&fx_d3d_iid_ID3D12Debug, &debug)) || !debug)
        return 0;
    IUnknown_Release((IUnknown *)debug);
    return 1;
}

FX_D3D_API fx_d3d_hresult fx_d3d_d3d12_enable_debug_layer(const fx_d3d_d3d12 *lib) {
    void *debug = NULL;
    if (!lib->D3D12GetDebugInterface) return FX_D3D_DXGI_ERROR_UNSUPPORTED;
    HRESULT hr = lib->D3D12GetDebugInterface(&fx_d3d_iid_ID3D12Debug, &debug);
    if (FAILED(hr)) return hr;
    ID3D12Debug_EnableDebugLayer((ID3D12Debug *)debug);
    ID3D12Debug_Release((ID3D12Debug *)debug);
    return S_OK;
}

FX_D3D_API fx_d3d_hresult fx_d3d_d3d12_create_device(const fx_d3d_d3d12 *lib, void *adapter, uint32_t minimum,
                                                     void **device) {
    if (!lib || !device) return FX_D3D_E_POINTER;
    *device = NULL;
    return lib->D3D12CreateDevice(adapter, minimum ? minimum : FX_D3D_LEVEL_11_0, &fx_d3d_iid_ID3D12Device, device);
}

/* As for Direct3D 11: where the runtime's known levels and shader models
 * start, found once. */
static volatile LONG d3d12_level_top = 0, d3d12_model_top = 0;

FX_D3D_API fx_d3d_hresult fx_d3d_d3d12_level(void *device, uint32_t *level) {
    for (LONG i = d3d12_level_top; i < D3D12_LEVELS; i++) {
        D3D12_FEATURE_DATA_FEATURE_LEVELS data = {(UINT)(D3D12_LEVELS - i), (const D3D_FEATURE_LEVEL *)(ladder + i),
                                                  D3D_FEATURE_LEVEL_11_0};
        HRESULT hr = ID3D12Device_CheckFeatureSupport((ID3D12Device *)device, D3D12_FEATURE_FEATURE_LEVELS, &data, sizeof data);
        if (hr == E_INVALIDARG) continue;
        if (SUCCEEDED(hr)) {
            if (i != d3d12_level_top) InterlockedExchange(&d3d12_level_top, i);
            *level = data.MaxSupportedFeatureLevel;
        }
        return hr;
    }
    return FX_D3D_DXGI_ERROR_UNSUPPORTED;
}

FX_D3D_API fx_d3d_hresult fx_d3d_d3d12_shader_model(void *device, uint32_t *model) {
    static const uint32_t models[] = {0x68, 0x67, 0x66, 0x65, 0x64, 0x63, 0x62, 0x61, 0x60, 0x51};
    for (LONG i = d3d12_model_top; i < (LONG)(sizeof models / sizeof models[0]); i++) {
        D3D12_FEATURE_DATA_SHADER_MODEL data = {(D3D_SHADER_MODEL)models[i]};
        HRESULT hr = ID3D12Device_CheckFeatureSupport((ID3D12Device *)device, D3D12_FEATURE_SHADER_MODEL, &data, sizeof data);
        if (hr == E_INVALIDARG) continue;
        if (SUCCEEDED(hr)) {
            if (i != d3d12_model_top) InterlockedExchange(&d3d12_model_top, i);
            *model = (uint32_t)data.HighestShaderModel;
        }
        return hr;
    }
    return FX_D3D_DXGI_ERROR_UNSUPPORTED;
}

FX_D3D_API uint32_t fx_d3d_d3d12_node_count(void *device) { return ID3D12Device_GetNodeCount((ID3D12Device *)device); }

FX_D3D_API fx_d3d_hresult fx_d3d_d3d12_create_queue(void *device, uint32_t type, int32_t priority, uint32_t flags,
                                                    void **queue) {
    D3D12_COMMAND_QUEUE_DESC desc = {(D3D12_COMMAND_LIST_TYPE)type, priority, (D3D12_COMMAND_QUEUE_FLAGS)flags, 0};
    *queue = NULL;
    return ID3D12Device_CreateCommandQueue((ID3D12Device *)device, &desc, IID(&fx_d3d_iid_ID3D12CommandQueue), queue);
}

/* --------------------------------------------------------------------- HLSL */

FX_D3D_API fx_d3d_output fx_d3d_compile(const fx_d3d_compiler *lib, const char *source, size_t len, const char *name,
                                        const fx_d3d_macro *defines, const char *entry, const char *target,
                                        uint32_t flags) {
    fx_d3d_output o = {0, 0, NULL, NULL};
    o.result = lib->D3DCompile(source, len, name, defines, NULL, entry ? entry : "main", target, flags, 0, &o.code,
                               &o.messages);
    return o;
}

FX_D3D_API fx_d3d_output fx_d3d_preprocess(const fx_d3d_compiler *lib, const char *source, size_t len,
                                           const char *name, const fx_d3d_macro *defines) {
    fx_d3d_output o = {0, 0, NULL, NULL};
    o.result = lib->D3DPreprocess ? lib->D3DPreprocess(source, len, name, defines, NULL, &o.code, &o.messages)
                                  : FX_D3D_DXGI_ERROR_UNSUPPORTED;
    return o;
}

FX_D3D_API fx_d3d_hresult fx_d3d_disassemble(const fx_d3d_compiler *lib, const void *code, size_t len, void **text) {
    *text = NULL;
    return lib->D3DDisassemble ? lib->D3DDisassemble(code, len, 0, NULL, text) : FX_D3D_DXGI_ERROR_UNSUPPORTED;
}

FX_D3D_API void fx_d3d_output_release(fx_d3d_output *o) {
    fx_d3d_release(o->code);
    fx_d3d_release(o->messages);
    o->code = o->messages = NULL;
}

/* ------------------------------------------------------- the whole machine */

typedef struct d3d11_probe { fx_d3d_d3d11 lib; uint32_t level; } d3d11_probe;

static DWORD WINAPI probe_d3d11(void *arg) {
    d3d11_probe *p = arg;
    p->level = fx_d3d_d3d11_highest_level(&p->lib, NULL, FX_D3D_DRIVER_HARDWARE);
    return 0;
}

FX_D3D_API void fx_d3d_detect(fx_d3d_support *s) {
    memset(s, 0, sizeof *s);

    /* Direct3D 11's answer means bringing up the hardware driver once through
     * its runtime, and Direct3D 12's once through its own: independent, so
     * the 11 query runs on a thread while 12 and DXGI are asked here. */
    d3d11_probe p11 = {{0}, 0};
    HANDLE thread = NULL;
    if (fx_d3d_d3d11_load(&p11.lib) == S_OK) {
        thread = CreateThread(NULL, 0, probe_d3d11, &p11, 0, NULL);
        if (!thread) probe_d3d11(&p11);
    }

    fx_d3d_d3d12 l12;
    int have12 = fx_d3d_d3d12_load(&l12) == S_OK;
    if (have12) {
        s->d3d12_debug_layer = (uint32_t)fx_d3d_d3d12_debug_layer_available(&l12);
        s->d3d12 = fx_d3d_d3d12_highest_supported(&l12, NULL);
    }

    /* Present is enough: whether it opens is for fx_d3d_compiler_load. */
    s->compiler = fx_dyn_locate("d3dcompiler_47.dll", FX_DYN_SEARCH_SYSTEM) == FX_DYN_PRESENT;

    fx_d3d_dxgi dxgi;
    if (fx_d3d_dxgi_load(&dxgi) == S_OK) {
        void *factory = NULL;
        if (SUCCEEDED(fx_d3d_dxgi_create_factory(&dxgi, 0, &factory)) && factory) {
            s->dxgi = 1;
            s->tearing = (uint32_t)fx_d3d_dxgi_allows_tearing(factory);
            void *adapter = NULL;
            for (uint32_t i = 0; SUCCEEDED(fx_d3d_dxgi_adapter(factory, i, &adapter)) && adapter; i++) {
                DXGI_ADAPTER_DESC1 d;
                s->adapters++;
                if (SUCCEEDED(IDXGIAdapter1_GetDesc1((IDXGIAdapter1 *)adapter, &d)) && !(d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE))
                    s->hardware_adapters++;
                IUnknown_Release((IUnknown *)adapter);
            }
            if (have12 && SUCCEEDED(fx_d3d_dxgi_warp_adapter(factory, &adapter)) && adapter) {
                s->d3d12_warp = fx_d3d_d3d12_highest_supported(&l12, adapter);
                IUnknown_Release((IUnknown *)adapter);
            }
            IUnknown_Release((IUnknown *)factory);
        }
        fx_d3d_dxgi_unload(&dxgi);
    }
    if (have12) fx_d3d_d3d12_unload(&l12);

    if (p11.lib.library) {
        if (thread) {
            WaitForSingleObject(thread, INFINITE);
            CloseHandle(thread);
        }
        s->d3d11 = p11.level;
        fx_d3d_d3d11_unload(&p11.lib);
    }
}

#else /* not Windows: nothing to open */

#define NONE(fn, type)                                    \
    FX_D3D_API fx_d3d_hresult fn(type *out) {             \
        memset(out, 0, sizeof *out);                      \
        return FX_D3D_ERROR_MOD_NOT_FOUND;                \
    }
NONE(fx_d3d_dxgi_load, fx_d3d_dxgi)
NONE(fx_d3d_d3d11_load, fx_d3d_d3d11)
NONE(fx_d3d_d3d12_load, fx_d3d_d3d12)
NONE(fx_d3d_compiler_load, fx_d3d_compiler)
FX_D3D_API void fx_d3d_dxgi_unload(fx_d3d_dxgi *lib) { (void)lib; }
FX_D3D_API void fx_d3d_d3d11_unload(fx_d3d_d3d11 *lib) { (void)lib; }
FX_D3D_API void fx_d3d_d3d12_unload(fx_d3d_d3d12 *lib) { (void)lib; }
FX_D3D_API void fx_d3d_compiler_unload(fx_d3d_compiler *lib) { (void)lib; }
FX_D3D_API void fx_d3d_detect(fx_d3d_support *out) { memset(out, 0, sizeof *out); }

#endif
