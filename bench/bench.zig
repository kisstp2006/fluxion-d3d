// SPDX-License-Identifier: CC0-1.0

//! What this library does, timed: loading the four DLLs, asking them what the
//! machine can do, making devices and queues, and compiling HLSL.
//!
//!   zig build bench                       timings, printed
//!   zig build bench -- --out d3d.json     and written as fluxion-bench-v1
//!   zig build bench -- --only hlsl        some of them
//!
//! Drawing, binding and uploading are not here: this is a loader, and the
//! device context and command list interfaces stop at the slots it calls.
//! Draw calls, state changes and uploads on Direct3D 11 and 12 are timed by
//! Fluxion RHI's bench, through its backends that are built on this library.
//!
//! Everything here is CPU time on the calling thread. Device creation is
//! timed from the create call to the release of the last reference, so a
//! round leaves nothing behind for the next one.

const std = @import("std");
const builtin = @import("builtin");
const d3d = @import("fluxion_d3d");

const Allocator = std.mem.Allocator;
const Io = std.Io;

const lib_name = "d3d";

pub fn main(init: std.process.Init) !void {
    const gpa = init.gpa;
    const io = init.io;
    const arena = init.arena.allocator();
    const args = try init.minimal.args.toSlice(arena);

    var options: Options = .{};
    var i: usize = 1;
    while (i < args.len) : (i += 1) {
        const a = args[i];
        const value = if (i + 1 < args.len) args[i + 1] else "";
        if (std.mem.eql(u8, a, "--out")) {
            options.out_path = value;
            i += 1;
        } else if (std.mem.eql(u8, a, "--only")) {
            options.only = value;
            i += 1;
        } else if (std.mem.eql(u8, a, "--rounds")) {
            options.rounds = std.math.clamp(try std.fmt.parseInt(usize, value, 10), 1, max_rounds);
            i += 1;
        } else if (std.mem.eql(u8, a, "--quick")) {
            options.rounds = 5;
        } else {
            std.debug.print("unknown argument: {s}\n", .{a});
            return error.BadArgument;
        }
    }

    var stdout_buffer: [4096]u8 = undefined;
    var stdout: Io.File.Writer = .init(.stdout(), io, &stdout_buffer);
    const out = &stdout.interface;
    defer out.flush() catch {};

    // The libraries stay loaded for the whole run, as a program keeps them.
    var dxgi_library = try d3d.Dxgi.load();
    defer dxgi_library.unload();
    var d3d11_library: ?d3d.D3d11 = d3d.D3d11.load() catch null;
    defer if (d3d11_library) |*l| l.unload();
    var d3d12_library: ?d3d.D3d12 = d3d.D3d12.load() catch null;
    defer if (d3d12_library) |*l| l.unload();
    var compiler: ?d3d.Compiler = d3d.Compiler.load() catch null;
    defer if (compiler) |*l| l.unload();

    const factory = try dxgi_library.createFactory(d3d.dxgi.IDXGIFactory1, .{});
    defer _ = d3d.release(factory);

    // The first adapter DXGI lists: the one the desktop is drawn on.
    var gpu_name: []const u8 = "none";
    var first_adapter: ?*d3d.dxgi.IDXGIAdapter1 = null;
    {
        var walk = d3d.dxgi.adapters(factory);
        if (try walk.next()) |adapter| {
            first_adapter = adapter;
            const description = try d3d.dxgi.describe(adapter);
            gpu_name = try arena.dupe(u8, description.name());
        }
    }
    defer if (first_adapter) |a| {
        _ = d3d.release(a);
    };

    var bench: Bench = .{ .io = io, .arena = arena, .out = out, .options = options, .gpu = gpu_name };
    try out.print("adapter: {s}\n", .{gpu_name});
    try bench.header();

    // ------------------------------------------------------------- loading
    {
        var c: Detect = .{};
        try bench.run("detect-all-four-dlls", &c, .{});
    }
    {
        var c: LoadUnload = .{};
        // Already loaded by this program, so the open is a reference count
        // and the time is the binding of the entry points.
        try bench.run("load-bind-unload-d3d12-dll", &c, .{});
    }
    {
        var c: Adapters = .{ .dxgi_library = dxgi_library };
        try bench.run("dxgi-factory-adapters-describe", &c, .{});
    }

    // ------------------------------------------------------------- Direct3D 11
    if (d3d11_library) |library| {
        {
            var c: D3d11Level = .{ .library = library };
            try bench.run("d3d11-highest-level-query", &c, .{});
        }
        if (library.createDevice(.{})) |device| {
            var probe = device;
            probe.release();
            var c: D3d11Create = .{ .library = library, .driver = .hardware };
            try bench.run("d3d11-device-create-hardware", &c, .{});
        } else |err| {
            try out.print("d3d11 hardware device: {t} - skipped\n", .{err});
        }
        {
            var c: D3d11Create = .{ .library = library, .driver = .warp };
            try bench.run("d3d11-device-create-warp", &c, .{});
        }
        if (library.createDevice(.{})) |device| {
            var held = device;
            defer held.release();
            var c: ComCall = .{ .device = held.device };
            try bench.run("d3d11-vtable-call-1k", &c, .{ .units = 1000, .unit_name = "calls_s" });
        } else |_| {}
    } else try out.print("d3d11.dll did not load - skipped\n", .{});

    // ------------------------------------------------------------- Direct3D 12
    if (d3d12_library) |library| {
        // A device is one per adapter while any reference to it lives: the
        // runtime hands the same one back. So the creation case runs first,
        // with none alive, and the second case with one held.
        if (library.createDevice(.{})) |probe| {
            _ = d3d.release(probe);
            var c: D3d12Create = .{ .library = library };
            try bench.run("d3d12-device-create-hardware", &c, .{});
        } else |_| {}
        if (library.createDevice(.{})) |device| {
            defer _ = d3d.release(device);
            {
                var c: D3d12Create = .{ .library = library };
                try bench.run("d3d12-device-create-while-one-lives", &c, .{});
            }
            {
                var c: D3d12Queue = .{ .device = device };
                try bench.run("d3d12-command-queue-create", &c, .{});
            }
            {
                var c: D3d12Query = .{ .device = device };
                try bench.run("d3d12-level-and-shader-model-query-100", &c, .{ .units = 100, .unit_name = "queries_s" });
            }
        } else |err| {
            try out.print("d3d12 hardware device: {t} - skipped\n", .{err});
        }
    } else try out.print("d3d12.dll did not load - skipped\n", .{});

    // ------------------------------------------------------------- HLSL
    if (compiler) |library| {
        {
            var c: Compile = .{ .compiler = library, .source = vertex_source, .target = "vs_5_0" };
            try bench.run("hlsl-compile-vs-small", &c, .{});
        }
        {
            var c: Compile = .{ .compiler = library, .source = pixel_source, .target = "ps_5_0" };
            try bench.run("hlsl-compile-ps-lit", &c, .{});
        }
        {
            var c: Compile = .{ .compiler = library, .source = pixel_source, .target = "ps_5_0", .flags = .{ .optimization = .level3 } };
            try bench.run("hlsl-compile-ps-lit-o3", &c, .{});
        }
        {
            var c: Compile = .{ .compiler = library, .source = pixel_source, .target = "ps_5_0", .flags = .{ .skip_optimization = true, .debug = true } };
            try bench.run("hlsl-compile-ps-lit-debug", &c, .{});
        }
        {
            var c: Compile = .{ .compiler = library, .source = compute_source, .target = "cs_5_0" };
            try bench.run("hlsl-compile-cs-blur", &c, .{});
        }
        {
            var c: Preprocess = .{ .compiler = library, .source = pixel_source };
            try bench.run("hlsl-preprocess-ps-lit", &c, .{});
        }
        {
            var compiled = library.compile(pixel_source, .{ .target = "ps_5_0" });
            defer compiled.release();
            const code = try compiled.check();
            var c: Disassemble = .{ .compiler = library, .code = code.bytes() };
            try bench.run("hlsl-disassemble-ps-lit", &c, .{});
        }
    } else try out.print("d3dcompiler_47.dll did not load - skipped\n", .{});

    try bench.finish(gpa);
}

// -------------------------------------------------------------------------
// The cases
// -------------------------------------------------------------------------

const Detect = struct {
    bytes: u64 = 0,
    pub fn run(_: *@This()) !void {
        const support = d3d.detect();
        std.mem.doNotOptimizeAway(support);
    }
};

const LoadUnload = struct {
    bytes: u64 = 0,
    pub fn run(_: *@This()) !void {
        var library = try d3d.D3d12.load();
        std.mem.doNotOptimizeAway(library.entries);
        library.unload();
    }
};

const Adapters = struct {
    dxgi_library: d3d.Dxgi,
    bytes: u64 = 0,
    pub fn run(self: *@This()) !void {
        const factory = try self.dxgi_library.createFactory(d3d.dxgi.IDXGIFactory1, .{});
        defer _ = d3d.release(factory);
        var walk = d3d.dxgi.adapters(factory);
        while (try walk.next()) |adapter| {
            defer _ = d3d.release(adapter);
            const description = try d3d.dxgi.describe(adapter);
            std.mem.doNotOptimizeAway(description.dedicated_video_memory);
        }
    }
};

const D3d11Level = struct {
    library: d3d.D3d11,
    bytes: u64 = 0,
    pub fn run(self: *@This()) !void {
        const level = self.library.highestLevel(.hardware) orelse return error.NoDevice;
        std.mem.doNotOptimizeAway(level);
    }
};

const D3d11Create = struct {
    library: d3d.D3d11,
    driver: d3d.d3d11.Driver,
    bytes: u64 = 0,
    pub fn run(self: *@This()) !void {
        var device = try self.library.createDevice(.{ .driver = self.driver });
        std.mem.doNotOptimizeAway(device.level);
        device.release();
    }
};

/// One COM call through the vtable, a thousand times: what every call into
/// Direct3D costs before it does anything.
const ComCall = struct {
    device: *d3d.d3d11.ID3D11Device,
    bytes: u64 = 0,
    pub fn run(self: *@This()) !void {
        var sum: u32 = 0;
        for (0..1000) |_| sum +%= @backingInt(self.device.vtable.GetFeatureLevel(self.device));
        std.mem.doNotOptimizeAway(sum);
    }
};

const D3d12Create = struct {
    library: d3d.D3d12,
    bytes: u64 = 0,
    pub fn run(self: *@This()) !void {
        const device = try self.library.createDevice(.{});
        std.mem.doNotOptimizeAway(device);
        _ = d3d.release(device);
    }
};

const D3d12Queue = struct {
    device: *d3d.d3d12.ID3D12Device,
    bytes: u64 = 0,
    pub fn run(self: *@This()) !void {
        const queue = try d3d.d3d12.createCommandQueue(self.device, .{});
        std.mem.doNotOptimizeAway(queue);
        _ = d3d.release(queue);
    }
};

const D3d12Query = struct {
    device: *d3d.d3d12.ID3D12Device,
    bytes: u64 = 0,
    pub fn run(self: *@This()) !void {
        for (0..100) |_| {
            const level = try d3d.d3d12.highestLevel(self.device);
            const model = try d3d.d3d12.highestShaderModel(self.device);
            std.mem.doNotOptimizeAway(level);
            std.mem.doNotOptimizeAway(model);
        }
    }
};

const Compile = struct {
    compiler: d3d.Compiler,
    source: []const u8,
    target: [:0]const u8,
    flags: d3d.compiler.Flags = .{},
    bytes: u64 = 0,
    pub fn run(self: *@This()) !void {
        var output = self.compiler.compile(self.source, .{ .target = self.target, .flags = self.flags });
        defer output.release();
        const code = output.check() catch |err| {
            std.debug.print("{s}\n", .{output.text()});
            return err;
        };
        self.bytes = code.bytes().len;
    }
};

const Preprocess = struct {
    compiler: d3d.Compiler,
    source: []const u8,
    bytes: u64 = 0,
    pub fn run(self: *@This()) !void {
        var output = try self.compiler.preprocess(self.source, .{ .target = "ps_5_0" });
        defer output.release();
        self.bytes = (try output.check()).bytes().len;
    }
};

const Disassemble = struct {
    compiler: d3d.Compiler,
    code: []const u8,
    bytes: u64 = 0,
    pub fn run(self: *@This()) !void {
        const text = try self.compiler.disassemble(self.code);
        self.bytes = text.bytes().len;
        _ = d3d.release(text);
    }
};

// -------------------------------------------------------------------------
// Shaders: a transform, a lit surface with a few lights, a blur
// -------------------------------------------------------------------------

const vertex_source =
    \\cbuffer Frame : register(b0) { float4x4 view_projection; float4x4 model; };
    \\struct In { float3 position : POSITION; float3 normal : NORMAL; float2 uv : TEXCOORD0; };
    \\struct Out { float4 position : SV_Position; float3 normal : NORMAL; float2 uv : TEXCOORD0; };
    \\Out main(In i) {
    \\    Out o;
    \\    float4 world = mul(model, float4(i.position, 1));
    \\    o.position = mul(view_projection, world);
    \\    o.normal = mul((float3x3)model, i.normal);
    \\    o.uv = i.uv;
    \\    return o;
    \\}
;

const pixel_source =
    \\#define LIGHT_COUNT 8
    \\struct Light { float3 position; float range; float3 color; float intensity; };
    \\cbuffer Lights : register(b1) { Light lights[LIGHT_COUNT]; float3 eye; float roughness; };
    \\Texture2D albedo_map : register(t0);
    \\Texture2D normal_map : register(t1);
    \\SamplerState linear_sampler : register(s0);
    \\struct In { float4 position : SV_Position; float3 normal : NORMAL; float2 uv : TEXCOORD0; float3 world : TEXCOORD1; };
    \\float distribution(float n_dot_h, float a) {
    \\    float a2 = a * a;
    \\    float d = n_dot_h * n_dot_h * (a2 - 1) + 1;
    \\    return a2 / (3.14159265 * d * d);
    \\}
    \\float4 main(In i) : SV_Target {
    \\    float3 albedo = albedo_map.Sample(linear_sampler, i.uv).rgb;
    \\    float3 n = normalize(i.normal + (normal_map.Sample(linear_sampler, i.uv).xyz * 2 - 1) * 0.5);
    \\    float3 v = normalize(eye - i.world);
    \\    float3 total = albedo * 0.03;
    \\    [unroll] for (int k = 0; k < LIGHT_COUNT; ++k) {
    \\        float3 to_light = lights[k].position - i.world;
    \\        float dist = length(to_light);
    \\        float3 l = to_light / dist;
    \\        float3 h = normalize(l + v);
    \\        float falloff = saturate(1 - dist / lights[k].range);
    \\        float n_dot_l = saturate(dot(n, l));
    \\        float spec = distribution(saturate(dot(n, h)), roughness * roughness);
    \\        total += (albedo / 3.14159265 + spec * 0.04) * lights[k].color * lights[k].intensity * n_dot_l * falloff * falloff;
    \\    }
    \\    return float4(total / (total + 1), 1);
    \\}
;

const compute_source =
    \\Texture2D<float4> source : register(t0);
    \\RWTexture2D<float4> destination : register(u0);
    \\groupshared float4 row[128 + 8];
    \\static const float weights[5] = { 0.227027, 0.1945946, 0.1216216, 0.054054, 0.016216 };
    \\[numthreads(128, 1, 1)]
    \\void main(uint3 id : SV_DispatchThreadID, uint3 local : SV_GroupThreadID) {
    \\    row[local.x + 4] = source[id.xy];
    \\    if (local.x < 4) {
    \\        row[local.x] = source[int2(max(int(id.x) - 4, 0), id.y)];
    \\        row[local.x + 132] = source[int2(id.x + 128, id.y)];
    \\    }
    \\    GroupMemoryBarrierWithGroupSync();
    \\    float4 sum = row[local.x + 4] * weights[0];
    \\    [unroll] for (int k = 1; k < 5; ++k) sum += (row[local.x + 4 + k] + row[local.x + 4 - k]) * weights[k];
    \\    destination[id.xy] = sum;
    \\}
;

// -------------------------------------------------------------------------
// Timing and the fluxion-bench-v1 file
// -------------------------------------------------------------------------

const max_rounds = 64;
const min_round_ns = 30 * std.time.ns_per_ms;

const Options = struct {
    out_path: ?[]const u8 = null,
    only: ?[]const u8 = null,
    rounds: usize = 9,
};

/// How a case's figures are worked out from its per-operation time.
const Per = struct {
    /// Things done per operation, for `<unit_name>` a second. Zero: none.
    units: u64 = 0,
    unit_name: []const u8 = "",
};

const Result = struct {
    name: []const u8,
    ns_median: u64,
    ns_p95: u64,
    iters: u64,
    bytes: u64,
    per: Per,
};

const Bench = struct {
    io: Io,
    arena: Allocator,
    out: *Io.Writer,
    options: Options,
    /// The adapter the hardware cases ran on, for the machine record.
    gpu: []const u8,
    results: std.ArrayList(Result) = .empty,

    fn header(self: *Bench) !void {
        try self.out.print("{s:<36}{s:>12}{s:>12}{s:>8}{s:>16}\n", .{ "case", "median", "p95", "spread", "rate" });
    }

    /// Times `case.run()`: once to warm up and size a round, then `rounds`
    /// rounds of at least 30 ms each. The result is per operation.
    fn run(self: *Bench, name: []const u8, case: anytype, per: Per) !void {
        if (self.options.only) |o| if (std.mem.indexOf(u8, name, o) == null) return;
        const start = Io.Timestamp.now(self.io, .awake);
        try case.run();
        const once = @max(nanosSince(self.io, start), 1);
        const reps: u64 = @max(1, min_round_ns / once);

        var samples: [max_rounds]u64 = undefined;
        const rounds = self.options.rounds;
        for (samples[0..rounds]) |*sample| {
            const t = Io.Timestamp.now(self.io, .awake);
            for (0..reps) |_| try case.run();
            sample.* = nanosSince(self.io, t) / reps;
        }
        std.mem.sort(u64, samples[0..rounds], {}, std.sort.asc(u64));
        const p95_index = @min(rounds - 1, (rounds * 95 + 99) / 100 - 1);
        const r: Result = .{
            .name = name,
            .ns_median = @max(samples[rounds / 2], 1),
            .ns_p95 = samples[p95_index],
            .iters = reps * rounds,
            .bytes = case.bytes,
            .per = per,
        };
        try self.results.append(self.arena, r);
        try self.print(r);
    }

    fn print(self: *Bench, r: Result) !void {
        try self.out.print("{s:<36}{d:>9.3} ms{d:>9.3} ms{d:>7.1}%", .{
            r.name, ms(r.ns_median), ms(r.ns_p95), spreadPct(r),
        });
        if (r.per.units != 0) try self.out.print("{d:>14.0} {s}", .{ rate(r), r.per.unit_name });
        try self.out.writeAll("\n");
        try self.out.flush();
    }

    fn finish(self: *Bench, gpa: Allocator) !void {
        const path = self.options.out_path orelse return;
        var j: Io.Writer.Allocating = .init(gpa);
        defer j.deinit();
        const w = &j.writer;
        try w.print("{{\"schema\": \"fluxion-bench-v1\", \"lib\": \"{s}\", \"machine\": {{\"cpu\": \"{s}\", \"arch\": \"{s}\", \"os\": \"{s}\", \"gpus\": [", .{
            lib_name, builtin.cpu.model.name, @tagName(builtin.cpu.arch), @tagName(builtin.os.tag),
        });
        try writeJsonString(w, self.gpu);
        try w.print("]}}, \"optimize\": \"{s}\", \"rounds\": {d},\n \"results\": [\n", .{ @tagName(builtin.mode), self.options.rounds });
        for (self.results.items, 0..) |r, k| {
            try w.print("  {{\"lib\": \"{s}\", \"case\": \"{s}\", \"better\": \"lower\", \"ns_median\": {d}, \"ns_p95\": {d}, \"bytes\": {d}, \"iters\": {d}, \"extra\": {{\"spread_pct\": {d:.2}", .{
                lib_name, r.name, r.ns_median, r.ns_p95, r.bytes, r.iters, spreadPct(r),
            });
            if (r.per.units != 0) try w.print(", \"{s}\": {d:.0}", .{ r.per.unit_name, rate(r) });
            if (r.bytes != 0) try w.print(", \"gb_s\": {d:.3}", .{@as(f64, @floatFromInt(r.bytes)) / @as(f64, @floatFromInt(r.ns_median))});
            try w.print("}}}}{s}\n", .{if (k + 1 < self.results.items.len) "," else ""});
        }
        try w.writeAll(" ]}\n");
        try Io.Dir.cwd().writeFile(self.io, .{ .sub_path = path, .data = j.written() });
        try self.out.print("wrote {s}\n", .{path});
    }
};

/// A driver's name, quoted for JSON.
fn writeJsonString(w: *Io.Writer, text: []const u8) !void {
    try w.writeByte('"');
    for (text) |ch| switch (ch) {
        '"', '\\' => try w.print("\\{c}", .{ch}),
        0...0x1f => try w.print("\\u{x:0>4}", .{ch}),
        else => try w.writeByte(ch),
    };
    try w.writeByte('"');
}

fn nanosSince(io: Io, start: Io.Timestamp) u64 {
    const elapsed = start.durationTo(Io.Timestamp.now(io, .awake));
    return @intCast(elapsed.nanoseconds);
}

fn ms(ns: u64) f64 {
    return @as(f64, @floatFromInt(ns)) / 1e6;
}

fn spreadPct(r: Result) f64 {
    const median: f64 = @floatFromInt(r.ns_median);
    return 100 * (@as(f64, @floatFromInt(r.ns_p95)) - median) / median;
}

fn rate(r: Result) f64 {
    return @as(f64, @floatFromInt(r.per.units)) / (@as(f64, @floatFromInt(r.ns_median)) / 1e9);
}
