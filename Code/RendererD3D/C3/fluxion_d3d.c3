// SPDX-License-Identifier: BSL-1.0
<*
 Fluxion D3D for C3: DXGI, Direct3D 11 and 12 and the HLSL compiler, loaded
 from System32 at run time through the C core (../fluxion_d3d.h). COM objects
 are void*. Link fluxion_d3d_static and fluxion_dyn_static (`zig build
 native`), or the shared fluxion_d3d.

 ```c3
 import fluxion::rendererd3d;

 rendererd3d::Support s = rendererd3d::detect();
 io::printfn("Direct3D 12 %s", rendererd3d::level_name(s.d3d12));
 ```
*>
module fluxion::rendererd3d;

const uint ABI_VERSION = 1;

alias Hresult = int;
const Hresult S_OK = 0;
const Hresult S_FALSE = 1;
const Hresult E_INVALIDARG = (int)0x80070057u;
const Hresult DXGI_ERROR_NOT_FOUND = (int)0x887A0002u;
const Hresult DXGI_ERROR_UNSUPPORTED = (int)0x887A0004u;

const uint LEVEL_1_0_CORE = 0x1000;
const uint LEVEL_9_1 = 0x9100;
const uint LEVEL_10_0 = 0xA000;
const uint LEVEL_11_0 = 0xB000;
const uint LEVEL_11_1 = 0xB100;
const uint LEVEL_12_0 = 0xC000;
const uint LEVEL_12_1 = 0xC100;
const uint LEVEL_12_2 = 0xC200;

const uint DRIVER_UNKNOWN = 0;
const uint DRIVER_HARDWARE = 1;
const uint DRIVER_WARP = 5;

const uint QUEUE_DIRECT = 0;
const uint QUEUE_COMPUTE = 2;
const uint QUEUE_COPY = 3;

const uint COMPILE_DEBUG = 0x1;
const uint COMPILE_SKIP_OPTIMIZATION = 0x4;
const uint COMPILE_OPTIMIZATION_LEVEL3 = 0x8000;

const uint VENDOR_MICROSOFT = 0x1414;

<* fx_d3d_guid *>
struct Guid
{
	uint data1;
	ushort data2;
	ushort data3;
	char[8] data4;
}

<* fx_d3d_dxgi: the module and its entry points. *>
struct Dxgi
{
	void* library;
	void* create_factory1;
	void* create_factory;
	void* create_factory2;
	void* get_debug_interface1;
}

struct D3d11
{
	void* library;
	void* create_device;
	void* create_device_and_swap_chain;
}

struct D3d12
{
	void* library;
	void* create_device;
	void* get_debug_interface;
	void* serialize_root_signature;
	void* serialize_versioned_root_signature;
	void* enable_experimental_features;
	void* get_interface;
}

struct Compiler
{
	void* library;
	void* d3d_compile;
	void* d3d_compile2;
	void* d3d_preprocess;
	void* d3d_disassemble;
	void* d3d_create_blob;
	void* d3d_strip_shader;
}

<* fx_d3d_adapter_info *>
struct AdapterInfo
{
	char[384] name;
	uint name_len;
	uint vendor;
	uint device_id;
	uint subsystem_id;
	uint revision;
	uint software;
	uint remote;
	uint reserved;
	ulong dedicated_video_memory;
	ulong dedicated_system_memory;
	ulong shared_system_memory;
	long luid;
}

<* fx_d3d_output: the result, the bytecode and the compiler's messages. *>
struct Output
{
	Hresult result;
	uint reserved;
	void* code;
	void* messages;
}

<* fx_d3d_macro: a #define, the list ended by two nulls. *>
struct Macro
{
	ZString name;
	ZString definition;
}

<* fx_d3d_support *>
struct Support
{
	uint dxgi;
	uint adapters;
	uint hardware_adapters;
	uint tearing;
	uint d3d11;
	uint d3d12;
	uint d3d12_warp;
	uint d3d12_debug_layer;
	uint compiler;
	uint reserved;
}

extern fn uint fx_d3d_abi_version();
extern fn ZString fx_d3d_hresult_name(Hresult hr);
extern fn Hresult fx_d3d_hresult_from_win32(uint code);
extern fn CInt fx_d3d_guid_parse(char* text, usz len, Guid* out);
extern fn void fx_d3d_guid_format(Guid* guid, char* out);
extern fn CInt fx_d3d_guid_equal(Guid* a, Guid* b);
extern Guid fx_d3d_iid_ID3D12Device;
extern fn ZString fx_d3d_level_name(uint level);
extern fn uint fx_d3d_level_parse(char* text, usz len);
extern fn uint* fx_d3d_levels(uint highest, uint lowest, uint* count);
extern fn Hresult fx_d3d_dxgi_load(Dxgi* out);
extern fn Hresult fx_d3d_d3d11_load(D3d11* out);
extern fn Hresult fx_d3d_d3d12_load(D3d12* out);
extern fn Hresult fx_d3d_compiler_load(Compiler* out);
extern fn void fx_d3d_dxgi_unload(Dxgi* lib);
extern fn void fx_d3d_d3d11_unload(D3d11* lib);
extern fn void fx_d3d_d3d12_unload(D3d12* lib);
extern fn void fx_d3d_compiler_unload(Compiler* lib);
extern fn uint fx_d3d_release(void* object);
extern fn void* fx_d3d_blob_data(void* blob);
extern fn usz fx_d3d_blob_size(void* blob);
extern fn Hresult fx_d3d_dxgi_create_factory(Dxgi* lib, CInt debug, void** factory);
extern fn Hresult fx_d3d_dxgi_adapter(void* factory, uint index, void** adapter);
extern fn Hresult fx_d3d_dxgi_warp_adapter(void* factory, void** adapter);
extern fn CInt fx_d3d_dxgi_allows_tearing(void* factory);
extern fn Hresult fx_d3d_dxgi_describe(void* adapter, AdapterInfo* out);
extern fn Hresult fx_d3d_d3d11_create_device(D3d11* lib, void* adapter, uint driver_type, uint flags, uint* levels, uint level_count, void** device, void** context, uint* level);
extern fn uint fx_d3d_d3d11_highest_level(D3d11* lib, void* adapter, uint driver_type);
extern fn CInt fx_d3d_d3d12_supports(D3d12* lib, void* adapter, uint minimum);
extern fn uint fx_d3d_d3d12_highest_supported(D3d12* lib, void* adapter);
extern fn Hresult fx_d3d_d3d12_create_device(D3d12* lib, void* adapter, uint minimum, void** device);
extern fn Hresult fx_d3d_d3d12_level(void* device, uint* level);
extern fn Hresult fx_d3d_d3d12_shader_model(void* device, uint* model);
extern fn Hresult fx_d3d_d3d12_create_queue(void* device, uint type, int priority, uint flags, void** queue);
extern fn Output fx_d3d_compile(Compiler* lib, char* source, usz len, ZString name, Macro* defines, ZString entry, ZString target, uint flags);
extern fn Output fx_d3d_preprocess(Compiler* lib, char* source, usz len, ZString name, Macro* defines);
extern fn Hresult fx_d3d_disassemble(Compiler* lib, void* code, usz len, void** text);
extern fn void fx_d3d_output_release(Output* output);
extern fn void fx_d3d_detect(Support* out);

excuse { FAILED, NOT_A_GUID }

macro bool succeeded(Hresult hr) => hr >= 0;

<* The SDK name of hr, or "" for one the core does not name. *>
fn String hresult_name(Hresult hr)
{
	ZString name = fx_d3d_hresult_name(hr);
	return name ? name.str_view() : "";
}

fn Guid? parse_guid(String text)
{
	Guid g;
	if (!fx_d3d_guid_parse(text.ptr, text.len, &g)) return NOT_A_GUID~;
	return g;
}

fn bool Guid.equals(&self, Guid* other) => fx_d3d_guid_equal(self, other) != 0;

fn String level_name(uint level) => fx_d3d_level_name(level).str_view();
fn uint level_parse(String text) => fx_d3d_level_parse(text.ptr, text.len);

<* Every level from highest down to lowest, in the order create calls want. *>
fn uint[] levels(uint highest, uint lowest)
{
	uint count;
	uint* first = fx_d3d_levels(highest, lowest, &count);
	return first[:count];
}

fn Support detect()
{
	Support s;
	fx_d3d_detect(&s);
	return s;
}

fn String Output.text(&self) => self.messages ? (String)((char*)fx_d3d_blob_data(self.messages))[:fx_d3d_blob_size(self.messages)] : "";
fn char[] Output.bytes(&self) => self.code ? ((char*)fx_d3d_blob_data(self.code))[:fx_d3d_blob_size(self.code)] : {};
fn void Output.release(&self) => fx_d3d_output_release(self);

fn Output Compiler.compile(&self, String source, ZString target, uint flags = 0, ZString entry = null) => fx_d3d_compile(self, source.ptr, source.len, null, null, entry, target, flags);
fn void Compiler.unload(&self) => fx_d3d_compiler_unload(self);
fn void Dxgi.unload(&self) => fx_d3d_dxgi_unload(self);
fn void D3d11.unload(&self) => fx_d3d_d3d11_unload(self);
fn void D3d12.unload(&self) => fx_d3d_d3d12_unload(self);
