# Fluxion D3D

DXGI, Direct3D 11 and 12 and the HLSL compiler, loaded at run time from
System32 rather than linked. A C core with a C3 module and a C# layer over it;
the DLL opening is [Fluxion Dyn](https://github.com/kisstp2006/fluxion-dyn).

Direct3D is not a library you link against: `d3d12.dll` is missing before
Windows 10, `CreateDXGIFactory2` before 8.1, `d3dcompiler_47.dll` on a server
install, and a program that imports them the ordinary way does not start where
one is short. Here everything is fetched by name, and a missing DLL or entry
point is an answer rather than a crash. Nothing here allocates and nothing
draws: it stops at a device, a queue and an honest answer about the machine.

| Call | What it does |
| --- | --- |
| `fx_d3d_dxgi_load`, `_d3d11_load`, `_d3d12_load`, `_compiler_load` | Open the DLL from System32 and resolve its entry points; the optional ones are `NULL` where this Windows lacks them. |
| `fx_d3d_dxgi_create_factory`, `_adapter`, `_warp_adapter`, `_describe` | The factory, its adapters, WARP, and what each one is (name in UTF-8, vendor, memory, LUID). |
| `fx_d3d_d3d11_create_device`, `_highest_level` | A device and context, or the level one would get; a level the runtime does not know is dropped from the top of the list. |
| `fx_d3d_d3d12_highest_supported`, `_create_device`, `_level`, `_shader_model`, `_create_queue` | Direct3D 12 asked without making a device, then the device, what it reports and its queues. |
| `fx_d3d_compile`, `_preprocess`, `_disassemble` | HLSL in, bytecode out, with the compiler's messages kept alongside. |
| `fx_d3d_detect` | All four DLLs asked what they can do, and closed again. |
| `fx_d3d_hresult_name`, `fx_d3d_guid_*`, `fx_d3d_level_*` | HRESULTs by SDK name, GUIDs parsed and printed, feature levels named and parsed. |

COM objects cross the API as `void *`: cast them to the SDK's interfaces to go
further.

```c
fx_d3d_support s;
fx_d3d_detect(&s);
printf("Direct3D 12 %s, WARP %s\n", fx_d3d_level_name(s.d3d12), fx_d3d_level_name(s.d3d12_warp));
```

`fx_d3d_detect` asks Direct3D 11 on a thread of its own while Direct3D 12 and
DXGI are asked, and sees `d3dcompiler_47.dll` without loading it, which makes it
about 40% faster than the Zig library this replaced (130 ms against 216 ms on a
GTX 1660 Ti). The feature level and shader model queries remember where the
runtime starts knowing levels, so a repeated query skips the ones it refused.
Everything else is the time Windows and the driver take, the same whichever
language calls them.

## Layout

| Folder | What is in it |
| --- | --- |
| `Code/RendererD3D/` | The C header (`fluxion_d3d.h`), the core (`Implementation/`), the C3 module (`C3/`) and the C# layer (`Managed/Fluxion.D3d/`). |
| `UnitTests/RendererTest/D3D/` | The C, C3 and C# tests, on WARP where there is no graphics card. |
| `Tools/Bench/` | The benchmark. |

## Build

```bash
zig build test                    # the C API's tests
zig build native                  # fluxion_d3d (shared, with the loader inside), fluxion_d3d_static, fluxion_dyn_static
zig build test-c3 -Dc3c=<c3c>     # the C3 module
zig build test-managed            # the C# layer (.NET 10)
zig build bench [-- --out d3d.json]  # loading the DLLs, making devices, compiling HLSL, on this machine
```

The Zig API (`src/`) was replaced by this C core on 2026-12-07; a Zig program
uses the C header (`@cImport` or `addTranslateC`). Versions up to 0.2 are the
Zig library.

## License


`SPDX-License-Identifier: BSL-1.0`

[Boost Software License 1.0](LICENSE) - permissive, and short enough to read
in a minute: use it, change it, ship it, in anything. The one obligation is
that the copyright notice and the licence text travel with the *source*; a
binary built from it carries nothing, which is the difference from MIT and
BSD and the reason this is the usual choice for a library that ends up
compiled into somebody else's program.

Fluxion libraries are licensed by layer: the foundation is CC0, the engine
infrastructure this one belongs to is BSL-1.0, and what builds on top of it
is BSD.
