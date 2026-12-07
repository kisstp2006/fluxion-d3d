/* SPDX-License-Identifier: CC0-1.0 */
/* zig build bench [-- --out d3d.json --rounds N --only NAME]: loading the
   DLLs, making devices and compiling HLSL on this machine, timed. Each case
   runs once to warm up and size a round of at least 30 ms, then N rounds; the
   median of those is the result, per operation. Written as fluxion-bench-v1
   when asked. */
#include "fluxion_d3d.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if !defined(_WIN32)
int main(void) {
    puts("Direct3D is Windows only");
    return 1;
}
#else
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d11.h>

typedef struct result { const char *name; double median, p95, units; } result;
static result results[32];
static int result_count, rounds = 9;
static const char *only;

static double now_ns(void) {
    static LARGE_INTEGER freq;
    LARGE_INTEGER t;
    if (!freq.QuadPart) QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&t);
    return (double)t.QuadPart * 1e9 / (double)freq.QuadPart;
}

static int compare(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return x < y ? -1 : x > y;
}

static volatile uintptr_t sink;

static void run(const char *name, void (*fn)(void *), void *state, double units) {
    if (only && !strstr(name, only)) return;
    double start = now_ns();
    fn(state);
    double once = now_ns() - start;
    long reps = once >= 30e6 ? 1 : (long)(30e6 / (once > 1 ? once : 1));
    double samples[64];
    for (int r = 0; r < rounds; r++) {
        double t = now_ns();
        for (long i = 0; i < reps; i++) fn(state);
        samples[r] = (now_ns() - t) / (double)reps;
    }
    qsort(samples, (size_t)rounds, sizeof samples[0], compare);
    int p95 = (rounds * 95 + 99) / 100 - 1;
    if (p95 >= rounds) p95 = rounds - 1;
    double median = samples[rounds / 2];
    results[result_count++] = (result){name, median, samples[p95], units};
    printf("%-40s%12.3f ms%12.3f ms", name, median / 1e6, samples[p95] / 1e6);
    if (units > 0) printf("%16.0f /s", units * 1e9 / median);
    putchar('\n');
}

static fx_d3d_dxgi dxgi;
static fx_d3d_d3d11 d3d11;
static fx_d3d_d3d12 d3d12;
static fx_d3d_compiler compiler;

static void need(int ok, const char *what) {
    if (!ok) {
        printf("failed: %s\n", what);
        exit(1);
    }
}

static void detect(void *s) {
    (void)s;
    fx_d3d_support support;
    fx_d3d_detect(&support);
    sink += support.d3d12;
}

static void load_unload(void *s) {
    (void)s;
    fx_d3d_d3d12 lib;
    need(fx_d3d_d3d12_load(&lib) == FX_D3D_S_OK, "d3d12 load");
    sink += (uintptr_t)lib.D3D12CreateDevice;
    fx_d3d_d3d12_unload(&lib);
}

static void adapters(void *s) {
    (void)s;
    void *factory, *adapter;
    need(FX_D3D_SUCCEEDED(fx_d3d_dxgi_create_factory(&dxgi, 0, &factory)), "factory");
    for (uint32_t i = 0; fx_d3d_dxgi_adapter(factory, i, &adapter) == FX_D3D_S_OK; i++) {
        fx_d3d_adapter_info info;
        need(FX_D3D_SUCCEEDED(fx_d3d_dxgi_describe(adapter, &info)), "describe");
        sink += info.dedicated_video_memory;
        fx_d3d_release(adapter);
    }
    fx_d3d_release(factory);
}

static void d3d11_level(void *s) {
    (void)s;
    uint32_t level = fx_d3d_d3d11_highest_level(&d3d11, NULL, FX_D3D_DRIVER_HARDWARE);
    need(level != 0, "d3d11 level");
    sink += level;
}

static void d3d11_create(void *s) {
    void *device, *context;
    uint32_t level;
    need(FX_D3D_SUCCEEDED(fx_d3d_d3d11_create_device(&d3d11, NULL, (uint32_t)(uintptr_t)s, 0, NULL, 0, &device, &context,
                                                     &level)),
         "d3d11 device");
    sink += level;
    fx_d3d_release(context);
    fx_d3d_release(device);
}

static void com_call(void *s) {
    ID3D11Device *device = s;
    /* The slot read once: a COM call is an indirect call through it. */
    D3D_FEATURE_LEVEL(STDMETHODCALLTYPE * get)(ID3D11Device *) = device->lpVtbl->GetFeatureLevel;
    uint32_t sum = 0;
    for (int i = 0; i < 1000; i++) sum += (uint32_t)get(device);
    sink += sum;
}

static void d3d12_create(void *s) {
    (void)s;
    void *device;
    need(FX_D3D_SUCCEEDED(fx_d3d_d3d12_create_device(&d3d12, NULL, 0, &device)), "d3d12 device");
    sink += (uintptr_t)device;
    fx_d3d_release(device);
}

static void d3d12_queue(void *s) {
    void *queue;
    need(FX_D3D_SUCCEEDED(fx_d3d_d3d12_create_queue(s, FX_D3D12_QUEUE_DIRECT, 0, 0, &queue)), "queue");
    sink += (uintptr_t)queue;
    fx_d3d_release(queue);
}

static void d3d12_query(void *s) {
    for (int i = 0; i < 100; i++) {
        uint32_t level, model;
        need(FX_D3D_SUCCEEDED(fx_d3d_d3d12_level(s, &level)), "level");
        need(FX_D3D_SUCCEEDED(fx_d3d_d3d12_shader_model(s, &model)), "model");
        sink += level + model;
    }
}

typedef struct compile_case { const char *source, *target; uint32_t flags; } compile_case;

static void compile(void *s) {
    compile_case *c = s;
    fx_d3d_output o = fx_d3d_compile(&compiler, c->source, strlen(c->source), NULL, NULL, NULL, c->target, c->flags);
    if (FX_D3D_FAILED(o.result)) printf("%s\n", o.messages ? (const char *)fx_d3d_blob_data(o.messages) : "");
    need(FX_D3D_SUCCEEDED(o.result) && o.code, "compile");
    sink += fx_d3d_blob_size(o.code);
    fx_d3d_output_release(&o);
}

static void preprocess(void *s) {
    const char *source = s;
    fx_d3d_output o = fx_d3d_preprocess(&compiler, source, strlen(source), NULL, NULL);
    need(FX_D3D_SUCCEEDED(o.result) && o.code, "preprocess");
    sink += fx_d3d_blob_size(o.code);
    fx_d3d_output_release(&o);
}

typedef struct code { const void *bytes; size_t len; } code;

static void disassemble(void *s) {
    code *c = s;
    void *text;
    need(FX_D3D_SUCCEEDED(fx_d3d_disassemble(&compiler, c->bytes, c->len, &text)), "disassemble");
    sink += fx_d3d_blob_size(text);
    fx_d3d_release(text);
}

static const char vertex_source[] =
    "cbuffer Frame : register(b0) { float4x4 view_projection; float4x4 model; };\n"
    "struct In { float3 position : POSITION; float3 normal : NORMAL; float2 uv : TEXCOORD0; };\n"
    "struct Out { float4 position : SV_Position; float3 normal : NORMAL; float2 uv : TEXCOORD0; };\n"
    "Out main(In i) {\n"
    "    Out o;\n"
    "    float4 world = mul(model, float4(i.position, 1));\n"
    "    o.position = mul(view_projection, world);\n"
    "    o.normal = mul((float3x3)model, i.normal);\n"
    "    o.uv = i.uv;\n"
    "    return o;\n"
    "}\n";

static const char pixel_source[] =
    "#define LIGHT_COUNT 8\n"
    "struct Light { float3 position; float range; float3 color; float intensity; };\n"
    "cbuffer Lights : register(b1) { Light lights[LIGHT_COUNT]; float3 eye; float roughness; };\n"
    "Texture2D albedo_map : register(t0);\n"
    "Texture2D normal_map : register(t1);\n"
    "SamplerState linear_sampler : register(s0);\n"
    "struct In { float4 position : SV_Position; float3 normal : NORMAL; float2 uv : TEXCOORD0; float3 world : TEXCOORD1; };\n"
    "float distribution(float n_dot_h, float a) {\n"
    "    float a2 = a * a;\n"
    "    float d = n_dot_h * n_dot_h * (a2 - 1) + 1;\n"
    "    return a2 / (3.14159265 * d * d);\n"
    "}\n"
    "float4 main(In i) : SV_Target {\n"
    "    float3 albedo = albedo_map.Sample(linear_sampler, i.uv).rgb;\n"
    "    float3 n = normalize(i.normal + (normal_map.Sample(linear_sampler, i.uv).xyz * 2 - 1) * 0.5);\n"
    "    float3 v = normalize(eye - i.world);\n"
    "    float3 total = albedo * 0.03;\n"
    "    [unroll] for (int k = 0; k < LIGHT_COUNT; ++k) {\n"
    "        float3 to_light = lights[k].position - i.world;\n"
    "        float dist = length(to_light);\n"
    "        float3 l = to_light / dist;\n"
    "        float3 h = normalize(l + v);\n"
    "        float falloff = saturate(1 - dist / lights[k].range);\n"
    "        float n_dot_l = saturate(dot(n, l));\n"
    "        float spec = distribution(saturate(dot(n, h)), roughness * roughness);\n"
    "        total += (albedo / 3.14159265 + spec * 0.04) * lights[k].color * lights[k].intensity * n_dot_l * falloff * falloff;\n"
    "    }\n"
    "    return float4(total / (total + 1), 1);\n"
    "}\n";

static const char compute_source[] =
    "Texture2D<float4> source : register(t0);\n"
    "RWTexture2D<float4> destination : register(u0);\n"
    "groupshared float4 row[128 + 8];\n"
    "static const float weights[5] = { 0.227027, 0.1945946, 0.1216216, 0.054054, 0.016216 };\n"
    "[numthreads(128, 1, 1)]\n"
    "void main(uint3 id : SV_DispatchThreadID, uint3 local : SV_GroupThreadID) {\n"
    "    row[local.x + 4] = source[id.xy];\n"
    "    if (local.x < 4) {\n"
    "        row[local.x] = source[int2(max(int(id.x) - 4, 0), id.y)];\n"
    "        row[local.x + 132] = source[int2(id.x + 128, id.y)];\n"
    "    }\n"
    "    GroupMemoryBarrierWithGroupSync();\n"
    "    float4 sum = row[local.x + 4] * weights[0];\n"
    "    [unroll] for (int k = 1; k < 5; ++k) sum += (row[local.x + 4 + k] + row[local.x + 4 - k]) * weights[k];\n"
    "    destination[id.xy] = sum;\n"
    "}\n";

int main(int argc, char **argv) {
    const char *out_path = NULL;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--out") && i + 1 < argc) out_path = argv[++i];
        else if (!strcmp(argv[i], "--only") && i + 1 < argc) only = argv[++i];
        else if (!strcmp(argv[i], "--rounds") && i + 1 < argc) rounds = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--quick")) rounds = 5;
        else {
            printf("unknown argument: %s\n", argv[i]);
            return 1;
        }
    }
    if (rounds < 1) rounds = 1;
    if (rounds > 64) rounds = 64;

    need(fx_d3d_dxgi_load(&dxgi) == FX_D3D_S_OK, "dxgi.dll");
    int have11 = fx_d3d_d3d11_load(&d3d11) == FX_D3D_S_OK;
    int have12 = fx_d3d_d3d12_load(&d3d12) == FX_D3D_S_OK;
    int have_compiler = fx_d3d_compiler_load(&compiler) == FX_D3D_S_OK;

    void *factory, *adapter;
    need(FX_D3D_SUCCEEDED(fx_d3d_dxgi_create_factory(&dxgi, 0, &factory)), "factory");
    if (fx_d3d_dxgi_adapter(factory, 0, &adapter) == FX_D3D_S_OK) {
        fx_d3d_adapter_info info;
        need(FX_D3D_SUCCEEDED(fx_d3d_dxgi_describe(adapter, &info)), "describe");
        printf("adapter: %s\n", info.name);
        fx_d3d_release(adapter);
    }
    fx_d3d_release(factory);
    printf("%-40s%15s%15s%18s\n", "case", "median", "p95", "rate");

    run("detect-all-four-dlls", detect, NULL, 0);
    /* Already loaded by this program, so the open is a reference count and
     * the time is the binding of the entry points. */
    run("load-bind-unload-d3d12-dll", load_unload, NULL, 0);
    run("dxgi-factory-adapters-describe", adapters, NULL, 0);

    if (have11) {
        run("d3d11-highest-level-query", d3d11_level, NULL, 0);
        run("d3d11-device-create-hardware", d3d11_create, (void *)(uintptr_t)FX_D3D_DRIVER_HARDWARE, 0);
        run("d3d11-device-create-warp", d3d11_create, (void *)(uintptr_t)FX_D3D_DRIVER_WARP, 0);
        void *device, *context;
        if (FX_D3D_SUCCEEDED(fx_d3d_d3d11_create_device(&d3d11, NULL, FX_D3D_DRIVER_HARDWARE, 0, NULL, 0, &device,
                                                        &context, NULL))) {
            run("d3d11-vtable-call-1k", com_call, device, 1000);
            fx_d3d_release(context);
            fx_d3d_release(device);
        }
    } else puts("d3d11.dll did not load - skipped");

    if (have12) {
        /* A device is one per adapter while any reference to it lives, so the
         * creation case runs first with none alive. */
        run("d3d12-device-create-hardware", d3d12_create, NULL, 0);
        void *device;
        if (FX_D3D_SUCCEEDED(fx_d3d_d3d12_create_device(&d3d12, NULL, 0, &device))) {
            run("d3d12-device-create-while-one-lives", d3d12_create, NULL, 0);
            run("d3d12-command-queue-create", d3d12_queue, device, 0);
            run("d3d12-level-and-shader-model-query-100", d3d12_query, device, 100);
            fx_d3d_release(device);
        }
    } else puts("d3d12.dll did not load - skipped");

    if (have_compiler) {
        compile_case vs = {vertex_source, "vs_5_0", 0}, ps = {pixel_source, "ps_5_0", 0},
                     o3 = {pixel_source, "ps_5_0", FX_D3D_COMPILE_OPTIMIZATION_LEVEL3},
                     dbg = {pixel_source, "ps_5_0", FX_D3D_COMPILE_SKIP_OPTIMIZATION | FX_D3D_COMPILE_DEBUG},
                     cs = {compute_source, "cs_5_0", 0};
        run("hlsl-compile-vs-small", compile, &vs, 0);
        run("hlsl-compile-ps-lit", compile, &ps, 0);
        run("hlsl-compile-ps-lit-o3", compile, &o3, 0);
        run("hlsl-compile-ps-lit-debug", compile, &dbg, 0);
        run("hlsl-compile-cs-blur", compile, &cs, 0);
        run("hlsl-preprocess-ps-lit", preprocess, (void *)pixel_source, 0);
        fx_d3d_output o = fx_d3d_compile(&compiler, pixel_source, strlen(pixel_source), NULL, NULL, NULL, "ps_5_0", 0);
        need(FX_D3D_SUCCEEDED(o.result), "compile");
        code c = {fx_d3d_blob_data(o.code), fx_d3d_blob_size(o.code)};
        run("hlsl-disassemble-ps-lit", disassemble, &c, 0);
        fx_d3d_output_release(&o);
    } else puts("d3dcompiler_47.dll did not load - skipped");

    if (out_path) {
        FILE *f = fopen(out_path, "w");
        if (!f) return 1;
        fprintf(f, "{\"schema\": \"fluxion-bench-v1\", \"lib\": \"d3d\", \"rounds\": %d,\n \"results\": [\n", rounds);
        for (int i = 0; i < result_count; i++)
            fprintf(f, "  {\"lib\": \"d3d\", \"case\": \"%s\", \"better\": \"lower\", \"ns_median\": %.0f, \"ns_p95\": %.0f}%s\n",
                    results[i].name, results[i].median, results[i].p95, i + 1 < result_count ? "," : "");
        fputs(" ]}\n", f);
        fclose(f);
        printf("wrote %s\n", out_path);
    }
    fx_d3d_compiler_unload(&compiler);
    fx_d3d_d3d12_unload(&d3d12);
    fx_d3d_d3d11_unload(&d3d11);
    fx_d3d_dxgi_unload(&dxgi);
    return 0;
}
#endif
