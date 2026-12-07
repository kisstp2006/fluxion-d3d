// SPDX-License-Identifier: BSL-1.0
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

namespace Fluxion.D3d;

/// <summary>A feature level (D3D_FEATURE_LEVEL): major in bits 12-15, minor in 8-11.</summary>
public enum FeatureLevel : uint
{
    None = 0,
    Core1_0 = 0x1000,
    Level9_1 = 0x9100, Level9_2 = 0x9200, Level9_3 = 0x9300,
    Level10_0 = 0xA000, Level10_1 = 0xA100,
    Level11_0 = 0xB000, Level11_1 = 0xB100,
    Level12_0 = 0xC000, Level12_1 = 0xC100, Level12_2 = 0xC200,
}

public enum DriverType : uint { Unknown = 0, Hardware = 1, Reference = 2, Null = 3, Software = 4, Warp = 5 }

public enum QueueType : uint { Direct = 0, Bundle = 1, Compute = 2, Copy = 3 }

/// <summary>The 128-bit name COM gives an interface (fx_d3d_guid, laid out as GUID).</summary>
[StructLayout(LayoutKind.Sequential)]
public unsafe struct ComGuid : IEquatable<ComGuid>
{
    public uint Data1;
    public ushort Data2, Data3;
    public fixed byte Data4[8];

    public static ComGuid Parse(string text)
    {
        var bytes = System.Text.Encoding.ASCII.GetBytes(text);
        ComGuid g;
        fixed (byte* p = bytes)
            if (D3d.fx_d3d_guid_parse(p, (nuint)bytes.Length, &g) == 0) throw new FormatException("not a guid: " + text);
        return g;
    }

    public override string ToString()
    {
        byte* text = stackalloc byte[39];
        fixed (ComGuid* self = &this) D3d.fx_d3d_guid_format(self, text);
        return Marshal.PtrToStringAnsi((nint)text)!;
    }

    public bool Equals(ComGuid other)
    {
        fixed (ComGuid* self = &this) return D3d.fx_d3d_guid_equal(self, &other) != 0;
    }

    public override bool Equals(object? o) => o is ComGuid g && Equals(g);
    public override int GetHashCode() => (int)Data1 ^ (Data2 << 16 | Data3);
}

/// <summary>What an adapter is (fx_d3d_adapter_info): DXGI_ADAPTER_DESC1 with the name in UTF-8.</summary>
[StructLayout(LayoutKind.Sequential)]
public unsafe struct AdapterInfo
{
    public fixed byte NameBytes[384];
    public uint NameLength, Vendor, DeviceId, SubsystemId, Revision, Software, Remote, Reserved;
    public ulong DedicatedVideoMemory, DedicatedSystemMemory, SharedSystemMemory;
    public long Luid;

    public string Name
    {
        get { fixed (byte* p = NameBytes) return System.Text.Encoding.UTF8.GetString(p, (int)NameLength); }
    }

    public bool IsSoftware => Software != 0;
}

/// <summary>What the four DLLs on this machine will do (fx_d3d_support).</summary>
[StructLayout(LayoutKind.Sequential)]
public struct Support
{
    public uint Dxgi, Adapters, HardwareAdapters, Tearing;
    public FeatureLevel D3d11, D3d12, D3d12Warp;
    public uint D3d12DebugLayer, Compiler, Reserved;
}

/// <summary>A failing HRESULT, with its SDK name where the core has one.</summary>
public sealed class D3dException(int hresult) : Exception(D3d.Describe(hresult))
{
    public int Result { get; } = hresult;
}

/// <summary>A DLL's module and entry points (fx_d3d_dxgi, fx_d3d_d3d11, fx_d3d_d3d12, fx_d3d_compiler).</summary>
[StructLayout(LayoutKind.Sequential)] public struct DxgiLibrary { public nint Library, CreateDXGIFactory1, CreateDXGIFactory, CreateDXGIFactory2, DXGIGetDebugInterface1; }
[StructLayout(LayoutKind.Sequential)] public struct D3d11Library { public nint Library, D3D11CreateDevice, D3D11CreateDeviceAndSwapChain; }
[StructLayout(LayoutKind.Sequential)] public struct D3d12Library { public nint Library, D3D12CreateDevice, D3D12GetDebugInterface, D3D12SerializeRootSignature, D3D12SerializeVersionedRootSignature, D3D12EnableExperimentalFeatures, D3D12GetInterface; }
[StructLayout(LayoutKind.Sequential)] public struct CompilerLibrary { public nint Library, D3DCompile, D3DCompile2, D3DPreprocess, D3DDisassemble, D3DCreateBlob, D3DStripShader; }

/// <summary>What the compiler said (fx_d3d_output): the result, the code, and the messages.</summary>
[StructLayout(LayoutKind.Sequential)]
public unsafe struct CompileOutput : IDisposable
{
    public int Result;
    public uint Reserved;
    public nint Code, Messages;

    public readonly bool Succeeded => Result >= 0;
    public readonly ReadOnlySpan<byte> Bytes => D3d.BlobBytes(Code);
    public readonly string Text => Messages == 0 ? "" : System.Text.Encoding.UTF8.GetString(D3d.BlobBytes(Messages)).TrimEnd('\0');

    public void Dispose()
    {
        fixed (CompileOutput* self = &this) D3d.fx_d3d_output_release(self);
    }
}

/// <summary>The C core's calls. COM objects are nint; release them with <see cref="Release"/>.</summary>
public static unsafe partial class D3d
{
    private const string Lib = "fluxion_d3d";

    [LibraryImport(Lib)][UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])] private static partial uint fx_d3d_abi_version();
    [LibraryImport(Lib)][UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])] private static partial byte* fx_d3d_hresult_name(int hr);
    [LibraryImport(Lib)][UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])] internal static partial int fx_d3d_guid_parse(byte* text, nuint len, ComGuid* guid);
    [LibraryImport(Lib)][UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])] internal static partial void fx_d3d_guid_format(ComGuid* guid, byte* text);
    [LibraryImport(Lib)][UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])] internal static partial int fx_d3d_guid_equal(ComGuid* a, ComGuid* b);
    [LibraryImport(Lib)][UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])] private static partial byte* fx_d3d_level_name(uint level);
    [LibraryImport(Lib)][UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])] private static partial uint fx_d3d_level_parse(byte* text, nuint len);
    [LibraryImport(Lib)][UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])] private static partial int fx_d3d_dxgi_load(DxgiLibrary* lib);
    [LibraryImport(Lib)][UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])] private static partial int fx_d3d_d3d11_load(D3d11Library* lib);
    [LibraryImport(Lib)][UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])] private static partial int fx_d3d_d3d12_load(D3d12Library* lib);
    [LibraryImport(Lib)][UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])] private static partial int fx_d3d_compiler_load(CompilerLibrary* lib);
    [LibraryImport(Lib)][UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])] private static partial void fx_d3d_dxgi_unload(DxgiLibrary* lib);
    [LibraryImport(Lib)][UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])] private static partial void fx_d3d_d3d11_unload(D3d11Library* lib);
    [LibraryImport(Lib)][UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])] private static partial void fx_d3d_d3d12_unload(D3d12Library* lib);
    [LibraryImport(Lib)][UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])] private static partial void fx_d3d_compiler_unload(CompilerLibrary* lib);
    [LibraryImport(Lib)][UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])] private static partial uint fx_d3d_release(nint o);
    [LibraryImport(Lib)][UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])] private static partial byte* fx_d3d_blob_data(nint blob);
    [LibraryImport(Lib)][UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])] private static partial nuint fx_d3d_blob_size(nint blob);
    [LibraryImport(Lib)][UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])] private static partial int fx_d3d_dxgi_create_factory(DxgiLibrary* lib, int debug, nint* factory);
    [LibraryImport(Lib)][UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])] private static partial int fx_d3d_dxgi_adapter(nint factory, uint index, nint* adapter);
    [LibraryImport(Lib)][UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])] private static partial int fx_d3d_dxgi_warp_adapter(nint factory, nint* adapter);
    [LibraryImport(Lib)][UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])] private static partial int fx_d3d_dxgi_allows_tearing(nint factory);
    [LibraryImport(Lib)][UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])] private static partial int fx_d3d_dxgi_describe(nint adapter, AdapterInfo* info);
    [LibraryImport(Lib)][UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])] private static partial int fx_d3d_d3d11_create_device(D3d11Library* lib, nint adapter, uint driver, uint flags, uint* levels, uint count, nint* device, nint* context, uint* level);
    [LibraryImport(Lib)][UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])] private static partial uint fx_d3d_d3d11_highest_level(D3d11Library* lib, nint adapter, uint driver);
    [LibraryImport(Lib)][UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])] private static partial uint fx_d3d_d3d12_highest_supported(D3d12Library* lib, nint adapter);
    [LibraryImport(Lib)][UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])] private static partial int fx_d3d_d3d12_debug_layer_available(D3d12Library* lib);
    [LibraryImport(Lib)][UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])] private static partial int fx_d3d_d3d12_enable_debug_layer(D3d12Library* lib);
    [LibraryImport(Lib)][UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])] private static partial int fx_d3d_d3d12_create_device(D3d12Library* lib, nint adapter, uint minimum, nint* device);
    [LibraryImport(Lib)][UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])] private static partial int fx_d3d_d3d12_level(nint device, uint* level);
    [LibraryImport(Lib)][UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])] private static partial int fx_d3d_d3d12_shader_model(nint device, uint* model);
    [LibraryImport(Lib)][UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])] private static partial int fx_d3d_d3d12_create_queue(nint device, uint type, int priority, uint flags, nint* queue);
    [LibraryImport(Lib)][UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])] private static partial CompileOutput fx_d3d_compile(CompilerLibrary* lib, byte* source, nuint len, byte* name, void* defines, byte* entry, byte* target, uint flags);
    [LibraryImport(Lib)][UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])] private static partial CompileOutput fx_d3d_preprocess(CompilerLibrary* lib, byte* source, nuint len, byte* name, void* defines);
    [LibraryImport(Lib)][UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])] private static partial int fx_d3d_disassemble(CompilerLibrary* lib, byte* code, nuint len, nint* text);
    [LibraryImport(Lib)][UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])] internal static partial void fx_d3d_output_release(CompileOutput* output);
    [LibraryImport(Lib)][UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])] private static partial void fx_d3d_detect(Support* support);

    public static uint AbiVersion => fx_d3d_abi_version();

    /// <summary>"DXGI_ERROR_DEVICE_REMOVED (0x887A0005)", or just the number.</summary>
    public static string Describe(int hresult)
    {
        var name = fx_d3d_hresult_name(hresult);
        return name == null ? $"0x{hresult:X8}" : $"{Marshal.PtrToStringAnsi((nint)name)} (0x{hresult:X8})";
    }

    /// <summary>Throws <see cref="D3dException"/> for a failing HRESULT; returns it otherwise (S_FALSE included).</summary>
    public static int Check(int hresult) => hresult < 0 ? throw new D3dException(hresult) : hresult;

    public static string LevelName(FeatureLevel level) => Marshal.PtrToStringAnsi((nint)fx_d3d_level_name((uint)level))!;

    public static FeatureLevel ParseLevel(string text)
    {
        var bytes = System.Text.Encoding.ASCII.GetBytes(text);
        fixed (byte* p = bytes) return (FeatureLevel)fx_d3d_level_parse(p, (nuint)bytes.Length);
    }

    public static uint Release(nint o) => fx_d3d_release(o);

    internal static ReadOnlySpan<byte> BlobBytes(nint blob) => blob == 0 ? default : new(fx_d3d_blob_data(blob), (int)fx_d3d_blob_size(blob));

    /// <summary>Open the DLLs, ask each what it can do, close them again.</summary>
    public static Support Detect()
    {
        Support s;
        fx_d3d_detect(&s);
        return s;
    }

    public static DxgiLibrary LoadDxgi() { DxgiLibrary l; Check(fx_d3d_dxgi_load(&l)); return l; }
    public static D3d11Library LoadD3d11() { D3d11Library l; Check(fx_d3d_d3d11_load(&l)); return l; }
    public static D3d12Library LoadD3d12() { D3d12Library l; Check(fx_d3d_d3d12_load(&l)); return l; }
    public static CompilerLibrary LoadCompiler() { CompilerLibrary l; Check(fx_d3d_compiler_load(&l)); return l; }
    public static void Unload(ref DxgiLibrary l) { fixed (DxgiLibrary* p = &l) fx_d3d_dxgi_unload(p); }
    public static void Unload(ref D3d11Library l) { fixed (D3d11Library* p = &l) fx_d3d_d3d11_unload(p); }
    public static void Unload(ref D3d12Library l) { fixed (D3d12Library* p = &l) fx_d3d_d3d12_unload(p); }
    public static void Unload(ref CompilerLibrary l) { fixed (CompilerLibrary* p = &l) fx_d3d_compiler_unload(p); }

    /// <summary>An IDXGIFactory1.</summary>
    public static nint CreateFactory(DxgiLibrary lib, bool debug = false) { nint f; Check(fx_d3d_dxgi_create_factory(&lib, debug ? 1 : 0, &f)); return f; }

    /// <summary>The factory's adapters (IDXGIAdapter1), each to be released.</summary>
    public static IEnumerable<nint> Adapters(nint factory)
    {
        for (uint i = 0; ; i++)
        {
            nint a = Adapter(factory, i);
            if (a == 0) yield break;
            yield return a;
        }
    }

    private static nint Adapter(nint factory, uint index)
    {
        nint a;
        int hr = fx_d3d_dxgi_adapter(factory, index, &a);
        return hr == unchecked((int)0x887A0002) ? 0 : Check(hr) >= 0 ? a : 0;
    }

    public static nint WarpAdapter(nint factory) { nint a; Check(fx_d3d_dxgi_warp_adapter(factory, &a)); return a; }
    public static bool AllowsTearing(nint factory) => fx_d3d_dxgi_allows_tearing(factory) != 0;
    public static AdapterInfo Describe(nint adapter, out AdapterInfo info) { fixed (AdapterInfo* p = &info) Check(fx_d3d_dxgi_describe(adapter, p)); return info; }

    /// <summary>A Direct3D 11 device and immediate context, on adapter or on driver.</summary>
    public static (nint Device, nint Context, FeatureLevel Level) CreateD3d11Device(D3d11Library lib, nint adapter = 0, DriverType driver = DriverType.Hardware, uint flags = 0)
    {
        nint device, context;
        uint level;
        Check(fx_d3d_d3d11_create_device(&lib, adapter, (uint)driver, flags, null, 0, &device, &context, &level));
        return (device, context, (FeatureLevel)level);
    }

    public static FeatureLevel HighestD3d11Level(D3d11Library lib, nint adapter = 0, DriverType driver = DriverType.Hardware) =>
        (FeatureLevel)fx_d3d_d3d11_highest_level(&lib, adapter, (uint)driver);

    public static FeatureLevel HighestD3d12Level(D3d12Library lib, nint adapter = 0) => (FeatureLevel)fx_d3d_d3d12_highest_supported(&lib, adapter);
    public static bool DebugLayerAvailable(D3d12Library lib) => fx_d3d_d3d12_debug_layer_available(&lib) != 0;
    public static void EnableDebugLayer(D3d12Library lib) => Check(fx_d3d_d3d12_enable_debug_layer(&lib));

    /// <summary>An ID3D12Device at minimum (11_0 when None).</summary>
    public static nint CreateD3d12Device(D3d12Library lib, nint adapter = 0, FeatureLevel minimum = FeatureLevel.None) { nint d; Check(fx_d3d_d3d12_create_device(&lib, adapter, (uint)minimum, &d)); return d; }
    public static FeatureLevel DeviceLevel(nint device) { uint l; Check(fx_d3d_d3d12_level(device, &l)); return (FeatureLevel)l; }
    /// <summary>0x51 for 5.1 up to 0x68 for 6.8.</summary>
    public static uint ShaderModel(nint device) { uint m; Check(fx_d3d_d3d12_shader_model(device, &m)); return m; }
    public static nint CreateQueue(nint device, QueueType type = QueueType.Direct, int priority = 0) { nint q; Check(fx_d3d_d3d12_create_queue(device, (uint)type, priority, 0, &q)); return q; }

    /// <summary>HLSL to bytecode; the output keeps the compiler's messages. Dispose it.</summary>
    public static CompileOutput Compile(CompilerLibrary lib, ReadOnlySpan<byte> source, string target, string entry = "main", uint flags = 0, string? name = null)
    {
        var t = Utf8Z(target);
        var e = Utf8Z(entry);
        var n = name == null ? null : Utf8Z(name);
        fixed (byte* s = source) fixed (byte* tp = t) fixed (byte* ep = e) fixed (byte* np = n)
            return fx_d3d_compile(&lib, s, (nuint)source.Length, np, null, ep, tp, flags);
    }

    public static CompileOutput Preprocess(CompilerLibrary lib, ReadOnlySpan<byte> source)
    {
        fixed (byte* s = source) return fx_d3d_preprocess(&lib, s, (nuint)source.Length, null, null);
    }

    /// <summary>The bytecode as the compiler's text listing (an ID3DBlob).</summary>
    public static nint Disassemble(CompilerLibrary lib, ReadOnlySpan<byte> code)
    {
        nint text;
        fixed (byte* c = code) Check(fx_d3d_disassemble(&lib, c, (nuint)code.Length, &text));
        return text;
    }

    public static ReadOnlySpan<byte> Blob(nint blob) => BlobBytes(blob);

    private static byte[] Utf8Z(string s)
    {
        var b = new byte[System.Text.Encoding.UTF8.GetByteCount(s) + 1];
        System.Text.Encoding.UTF8.GetBytes(s, b);
        return b;
    }
}
