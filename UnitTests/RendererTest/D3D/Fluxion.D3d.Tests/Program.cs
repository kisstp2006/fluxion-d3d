// SPDX-License-Identifier: BSL-1.0
using Fluxion.D3d;

static class Program
{
    static int checks;

    static void Check(bool condition, string what)
    {
        checks++;
        if (!condition) throw new Exception("check failed: " + what);
    }

    static int Main()
    {
        Check(D3d.AbiVersion == 1, "abi");
        Check(D3d.Describe(unchecked((int)0x887A0005)) == "DXGI_ERROR_DEVICE_REMOVED (0x887A0005)", "hresult name");
        Check(D3d.Describe(0x1234) == "0x00001234", "unnamed hresult");
        var g = ComGuid.Parse("{189819f1-1db6-4b57-be54-1821339b85f7}");
        Check(g.ToString() == "{189819F1-1DB6-4B57-BE54-1821339B85F7}" && g.Equals(ComGuid.Parse(g.ToString())), "guid");
        Check(D3d.ParseLevel("12_1") == FeatureLevel.Level12_1 && D3d.ParseLevel("13_7") == FeatureLevel.None, "level parse");
        Check(D3d.LevelName(FeatureLevel.Core1_0) == "1_0_CORE", "level name");

        if (!OperatingSystem.IsWindows())
        {
            Console.WriteLine($"Fluxion.D3d: {checks} checks passed (no Direct3D here)");
            return 0;
        }

        var s = D3d.Detect();
        Check(s.HardwareAdapters <= s.Adapters, "detect agrees with itself");

        var dxgi = D3d.LoadDxgi();
        nint factory = D3d.CreateFactory(dxgi);
        int count = 0;
        foreach (var a in D3d.Adapters(factory)) { count++; D3d.Release(a); }
        Check(count == s.Adapters, "adapter count");
        nint warp = D3d.WarpAdapter(factory);
        D3d.Describe(warp, out var info);
        Check(info.IsSoftware && info.Vendor == 0x1414 && info.Name.Length > 0, "warp described");

        var d3d11 = D3d.LoadD3d11();
        var (device, context, level) = D3d.CreateD3d11Device(d3d11, warp);
        Check(level >= FeatureLevel.Level11_0, "d3d11 on warp");
        Check(D3d.HighestD3d11Level(d3d11, warp) == level, "d3d11 highest level");
        D3d.Release(context);
        D3d.Release(device);
        D3d.Unload(ref d3d11);
        Check(d3d11.Library == 0, "unloaded");

        var d3d12 = D3d.LoadD3d12();
        var top = D3d.HighestD3d12Level(d3d12, warp);
        Check(top == s.D3d12Warp, "d3d12 warp level");
        nint device12 = D3d.CreateD3d12Device(d3d12, warp);
        Check(D3d.DeviceLevel(device12) == top && D3d.ShaderModel(device12) >= 0x51, "device asked");
        D3d.Release(D3d.CreateQueue(device12, QueueType.Copy));
        D3d.Release(device12);
        D3d.Unload(ref d3d12);
        D3d.Release(warp);
        D3d.Release(factory);
        D3d.Unload(ref dxgi);

        var hlsl = D3d.LoadCompiler();
        using (var o = D3d.Compile(hlsl, "float4 main(float4 p : POSITION) : SV_Position { return p; }"u8, "vs_5_0"))
        {
            Check(o.Succeeded && o.Bytes.Length > 0, "compiled");
            nint text = D3d.Disassemble(hlsl, o.Bytes);
            Check(System.Text.Encoding.UTF8.GetString(D3d.Blob(text)).Contains("vs_5_0"), "disassembled");
            D3d.Release(text);
        }
        using (var bad = D3d.Compile(hlsl, "float4 main() : SV_Target { return nothing; }"u8, "ps_5_0", name: "bad.hlsl"))
            Check(!bad.Succeeded && bad.Text.Contains("bad.hlsl"), "error kept");
        try
        {
            D3d.Check(unchecked((int)0x80070057));
            Check(false, "throws");
        }
        catch (D3dException e)
        {
            Check(e.Message.StartsWith("E_INVALIDARG"), "exception named");
        }
        D3d.Unload(ref hlsl);

        Console.WriteLine($"Fluxion.D3d: {checks} checks passed");
        return 0;
    }
}
