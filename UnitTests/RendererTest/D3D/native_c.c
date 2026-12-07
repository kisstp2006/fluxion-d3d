/* SPDX-License-Identifier: BSL-1.0 */
/* The C API from C: the helpers against known values, and the DLLs against
   this machine, on WARP so it runs where there is no graphics card. */
#include "fluxion_test.h"
#include "fluxion_d3d.h"

#include <string.h>

static int level(const char *text, uint32_t want) { return fx_d3d_level_parse(text, strlen(text)) == want; }

int main(void) {
    FX_CHECK(fx_d3d_abi_version() == FX_D3D_ABI_VERSION);

    /* HRESULT */
    FX_CHECK(strcmp(fx_d3d_hresult_name(FX_D3D_DXGI_ERROR_DEVICE_REMOVED), "DXGI_ERROR_DEVICE_REMOVED") == 0);
    FX_CHECK(strcmp(fx_d3d_hresult_name(0), "S_OK") == 0);
    FX_CHECK(strcmp(fx_d3d_hresult_name((fx_d3d_hresult)0x887E0002u), "D3D12_ERROR_DRIVER_VERSION_MISMATCH") == 0);
    FX_CHECK(fx_d3d_hresult_name((fx_d3d_hresult)0x887A0008u) == NULL);
    FX_CHECK(fx_d3d_hresult_from_win32(87) == FX_D3D_E_INVALIDARG && fx_d3d_hresult_from_win32(0) == 0);
    FX_CHECK(FX_D3D_SUCCEEDED(FX_D3D_S_FALSE) && FX_D3D_FAILED(FX_D3D_E_FAIL));
    FX_CHECK(FX_D3D_FACILITY(FX_D3D_DXGI_ERROR_NOT_FOUND) == 0x87A && FX_D3D_CODE(FX_D3D_DXGI_ERROR_NOT_FOUND) == 2);

    /* GUID */
    fx_d3d_guid g;
    FX_CHECK(fx_d3d_guid_parse("{189819F1-1DB6-4B57-BE54-1821339B85F7}", 38, &g));
    FX_CHECK(fx_d3d_guid_equal(&g, &fx_d3d_iid_ID3D12Device));
    FX_CHECK(fx_d3d_guid_parse("00000000-0000-0000-c000-000000000046", 36, &g) && fx_d3d_guid_equal(&g, &fx_d3d_iid_IUnknown));
    FX_CHECK(!fx_d3d_guid_parse("{189819F1-1DB6-4B57-BE54-1821339B85FG}", 38, &g));
    FX_CHECK(!fx_d3d_guid_parse("189819F1-1DB6-4B57BE54-1821339B85F7", 35, &g));
    char text[39];
    fx_d3d_guid_format(&fx_d3d_iid_IDXGIFactory1, text);
    FX_CHECK(strcmp(text, "{770AAE78-F26F-4DBA-A829-253C83D1B387}") == 0);
    uint8_t bytes[16];
    fx_d3d_guid_to_bytes(&fx_d3d_iid_IDXGIFactory1, 0, bytes);
    FX_CHECK(bytes[0] == 0x78 && bytes[3] == 0x77 && bytes[4] == 0x6F && bytes[8] == 0xA8);
    fx_d3d_guid_from_bytes(bytes, 0, &g);
    FX_CHECK(fx_d3d_guid_equal(&g, &fx_d3d_iid_IDXGIFactory1));
    fx_d3d_guid_to_bytes(&fx_d3d_iid_IDXGIFactory1, 1, bytes);
    FX_CHECK(bytes[0] == 0x77 && bytes[3] == 0x78);
    fx_d3d_guid_from_bytes(bytes, 1, &g);
    FX_CHECK(fx_d3d_guid_equal(&g, &fx_d3d_iid_IDXGIFactory1));

    /* Levels */
    FX_CHECK(level("11_0", FX_D3D_LEVEL_11_0) && level("12.1", FX_D3D_LEVEL_12_1) && level("1_0_CORE", FX_D3D_LEVEL_1_0_CORE));
    FX_CHECK(level("13_7", 0) && level("11", 0) && level("11_0x", 0) && level("1_0", 0));
    FX_CHECK(strcmp(fx_d3d_level_name(FX_D3D_LEVEL_9_3), "9_3") == 0 && strcmp(fx_d3d_level_name(0x1234), "") == 0);
    uint32_t n;
    const uint32_t *range = fx_d3d_levels(FX_D3D_LEVEL_12_1, FX_D3D_LEVEL_11_0, &n);
    FX_CHECK(n == 4 && range[0] == FX_D3D_LEVEL_12_1 && range[3] == FX_D3D_LEVEL_11_0);
    FX_CHECK(fx_d3d_levels(FX_D3D_LEVEL_11_0, FX_D3D_LEVEL_12_0, &n) == NULL && n == 0);
    FX_CHECK(strcmp(fx_d3d_vendor_name(FX_D3D_VENDOR_NVIDIA), "nvidia") == 0);

#if defined(_WIN32)
    /* The machine, as detect sees it, has to agree with itself. */
    fx_d3d_support s;
    fx_d3d_detect(&s);
    FX_CHECK(s.hardware_adapters <= s.adapters);
    if (!s.dxgi) FX_CHECK(s.adapters == 0);
    if (s.d3d12) FX_CHECK(s.d3d12 >= FX_D3D_LEVEL_11_0 && s.d3d11 != 0);
    printf("dxgi %u, %u adapters (%u hardware), tearing %u, d3d11 %s, d3d12 %s, warp %s, debug %u, compiler %u\n", s.dxgi,
           s.adapters, s.hardware_adapters, s.tearing, fx_d3d_level_name(s.d3d11), fx_d3d_level_name(s.d3d12),
           fx_d3d_level_name(s.d3d12_warp), s.d3d12_debug_layer, s.compiler);

    fx_d3d_dxgi dxgi;
    FX_REQUIRE(fx_d3d_dxgi_load(&dxgi) == FX_D3D_S_OK && dxgi.CreateDXGIFactory1 && dxgi.library);
    void *factory, *warp = NULL;
    FX_REQUIRE(FX_D3D_SUCCEEDED(fx_d3d_dxgi_create_factory(&dxgi, 0, &factory)));
    void *adapter;
    uint32_t count = 0;
    while (fx_d3d_dxgi_adapter(factory, count, &adapter) == FX_D3D_S_OK) count++, fx_d3d_release(adapter);
    FX_CHECK(count == s.adapters);
    FX_CHECK(fx_d3d_dxgi_adapter(factory, count, &adapter) == FX_D3D_DXGI_ERROR_NOT_FOUND && adapter == NULL);
    if (FX_D3D_SUCCEEDED(fx_d3d_dxgi_warp_adapter(factory, &warp))) {
        fx_d3d_adapter_info info;
        FX_CHECK(FX_D3D_SUCCEEDED(fx_d3d_dxgi_describe(warp, &info)));
        FX_CHECK(info.software && info.vendor == FX_D3D_VENDOR_MICROSOFT && info.name_len == strlen(info.name));

        /* Direct3D 11 and 12 on the same adapter at once. */
        fx_d3d_d3d11 d11;
        if (fx_d3d_d3d11_load(&d11) == FX_D3D_S_OK) {
            void *device, *context;
            uint32_t granted = 0;
            FX_CHECK(FX_D3D_SUCCEEDED(fx_d3d_d3d11_create_device(&d11, warp, FX_D3D_DRIVER_HARDWARE, 0, NULL, 0, &device,
                                                                 &context, &granted)));
            FX_CHECK(granted >= FX_D3D_LEVEL_11_0 && device && context);
            FX_CHECK(fx_d3d_d3d11_removed_reason(device) == FX_D3D_S_OK);
            FX_CHECK(fx_d3d_d3d11_highest_level(&d11, warp, 0) == granted);
            /* An explicit list, the lowest rung alone. */
            uint32_t one = FX_D3D_LEVEL_10_0, got = 0;
            void *d2;
            FX_CHECK(FX_D3D_SUCCEEDED(fx_d3d_d3d11_create_device(&d11, NULL, FX_D3D_DRIVER_WARP, 0, &one, 1, &d2, NULL, &got)));
            FX_CHECK(got == FX_D3D_LEVEL_10_0);
            fx_d3d_release(d2);
            fx_d3d_release(context);
            fx_d3d_release(device);
            fx_d3d_d3d11_unload(&d11);
            FX_CHECK(d11.library == NULL);
        }
        fx_d3d_d3d12 d12;
        if (fx_d3d_d3d12_load(&d12) == FX_D3D_S_OK) {
            FX_CHECK(fx_d3d_d3d12_supports(&d12, warp, FX_D3D_LEVEL_11_0));
            uint32_t top = fx_d3d_d3d12_highest_supported(&d12, warp);
            FX_CHECK(top == s.d3d12_warp && top >= FX_D3D_LEVEL_11_0);
            void *device;
            if (FX_D3D_SUCCEEDED(fx_d3d_d3d12_create_device(&d12, warp, 0, &device))) {
                uint32_t lv = 0, model = 0;
                FX_CHECK(FX_D3D_SUCCEEDED(fx_d3d_d3d12_level(device, &lv)) && lv == top);
                FX_CHECK(FX_D3D_SUCCEEDED(fx_d3d_d3d12_shader_model(device, &model)) && model >= 0x51);
                FX_CHECK(fx_d3d_d3d12_node_count(device) >= 1);
                void *queue;
                FX_CHECK(FX_D3D_SUCCEEDED(fx_d3d_d3d12_create_queue(device, FX_D3D12_QUEUE_COPY, 0, 0, &queue)));
                fx_d3d_release(queue);
                fx_d3d_release(device);
            }
            fx_d3d_d3d12_unload(&d12);
        }
        fx_d3d_release(warp);
    }
    fx_d3d_release(factory);
    fx_d3d_dxgi_unload(&dxgi);

    fx_d3d_compiler hlsl;
    if (fx_d3d_compiler_load(&hlsl) == FX_D3D_S_OK) {
        static const char ok[] = "float4 main(float4 p : POSITION) : SV_Position { return p * SCALE; }";
        static const fx_d3d_macro defines[] = {{"SCALE", "2"}, {NULL, NULL}};
        fx_d3d_output o = fx_d3d_compile(&hlsl, ok, sizeof ok - 1, "ok.hlsl", defines, NULL, "vs_5_0", 0);
        FX_CHECK(FX_D3D_SUCCEEDED(o.result) && fx_d3d_blob_size(o.code) > 0);
        void *text;
        FX_CHECK(FX_D3D_SUCCEEDED(fx_d3d_disassemble(&hlsl, fx_d3d_blob_data(o.code), fx_d3d_blob_size(o.code), &text)));
        FX_CHECK(strstr((const char *)fx_d3d_blob_data(text), "vs_5_0") != NULL);
        fx_d3d_release(text);
        fx_d3d_output_release(&o);
        FX_CHECK(o.code == NULL);

        static const char bad[] = "float4 main() : SV_Target { return undefined_thing; }";
        o = fx_d3d_compile(&hlsl, bad, sizeof bad - 1, "bad.hlsl", NULL, NULL, "ps_5_0", 0);
        FX_CHECK(FX_D3D_FAILED(o.result) && o.code == NULL && strstr((const char *)fx_d3d_blob_data(o.messages), "bad.hlsl"));
        fx_d3d_output_release(&o);

        o = fx_d3d_preprocess(&hlsl, ok, sizeof ok - 1, NULL, defines);
        FX_CHECK(FX_D3D_SUCCEEDED(o.result) && strstr((const char *)fx_d3d_blob_data(o.code), "* 2"));
        fx_d3d_output_release(&o);
        fx_d3d_compiler_unload(&hlsl);
    }
#endif
    return fx_test_result("fluxion_d3d C API");
}
