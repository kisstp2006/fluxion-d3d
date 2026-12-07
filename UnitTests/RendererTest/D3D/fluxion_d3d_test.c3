// SPDX-License-Identifier: BSL-1.0
// The C3 module: the helpers, and this machine's DLLs on WARP. Run with
// `zig build test-c3 -Dc3c=<path to c3c>`.
module fluxion::rendererd3d::tests;
import fluxion::rendererd3d;
import std::core::test;

fn void names_and_numbers() @test
{
	assert(rendererd3d::hresult_name(rendererd3d::DXGI_ERROR_NOT_FOUND) == "DXGI_ERROR_NOT_FOUND");
	assert(rendererd3d::hresult_name(0x12345) == "");
	assert(rendererd3d::fx_d3d_hresult_from_win32(87) == rendererd3d::E_INVALIDARG);
	rendererd3d::Guid g = rendererd3d::parse_guid("{189819F1-1DB6-4B57-BE54-1821339B85F7}")!!;
	assert(g.equals(&rendererd3d::fx_d3d_iid_ID3D12Device));
	test::@error(rendererd3d::parse_guid("nope"), rendererd3d::NOT_A_GUID);
	assert(rendererd3d::level_parse("12_1") == rendererd3d::LEVEL_12_1);
	assert(rendererd3d::level_name(rendererd3d::LEVEL_11_0) == "11_0");
	uint[] range = rendererd3d::levels(rendererd3d::LEVEL_12_2, rendererd3d::LEVEL_11_0);
	assert(range.len == 5 && range[4] == rendererd3d::LEVEL_11_0);
}

fn void this_machine() @test
{
	rendererd3d::Support s = rendererd3d::detect();
	assert(s.hardware_adapters <= s.adapters);

	rendererd3d::Dxgi dxgi;
	if (rendererd3d::fx_d3d_dxgi_load(&dxgi) != 0) return;
	defer dxgi.unload();
	void* factory;
	assert(rendererd3d::succeeded(rendererd3d::fx_d3d_dxgi_create_factory(&dxgi, 0, &factory)));
	defer rendererd3d::fx_d3d_release(factory);
	void* warp;
	if (!rendererd3d::succeeded(rendererd3d::fx_d3d_dxgi_warp_adapter(factory, &warp))) return;
	defer rendererd3d::fx_d3d_release(warp);
	rendererd3d::AdapterInfo info;
	assert(rendererd3d::succeeded(rendererd3d::fx_d3d_dxgi_describe(warp, &info)));
	assert(info.software == 1 && info.vendor == rendererd3d::VENDOR_MICROSOFT);

	rendererd3d::D3d12 d3d12;
	if (rendererd3d::fx_d3d_d3d12_load(&d3d12) == 0)
	{
		defer d3d12.unload();
		assert(rendererd3d::fx_d3d_d3d12_highest_supported(&d3d12, warp) == s.d3d12_warp);
	}

	rendererd3d::Compiler hlsl;
	if (rendererd3d::fx_d3d_compiler_load(&hlsl) == 0)
	{
		defer hlsl.unload();
		rendererd3d::Output o = hlsl.compile("float4 main() : SV_Target { return 1; }", "ps_5_0");
		defer o.release();
		assert(rendererd3d::succeeded(o.result) && o.bytes().len > 0);
	}
}
