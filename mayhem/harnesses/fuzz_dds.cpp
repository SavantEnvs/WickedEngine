// DDS texture import through the engine's own loader: wi::resourcemanager::Load (wiResourceManager.cpp)
// with a ".dds" name and the file bytes, as scene/texture loads call it (Flags::STREAMING). Load picks
// the DDS branch of LoadResourceDirectly by extension, which parses the header with dds::read_header
// (Utility/dds.h), maps the format, expands D3DFMT_R8G8B8 to BGRA, aligns block-compressed sizes,
// builds the SubresourceData table and the streaming mip table, and calls device->CreateTexture.
//
// The device is NullDevice (null_device.h): no GPU, it copies the initial data CreateTexture is handed
// the way the Vulkan backend does. All of wiResourceManager.cpp, wiVideo.cpp and dds.h is upstream
// code compiled unmodified; wi_engine_stubs.cpp only stands in for the window/audio/renderer/thread
// subsystems Load never reaches for a .dds file.
#include "wiResourceManager.h"
#include "null_device.h"
#include "Utility/dds.h"

#include <cstdint>

// The formats LoadResourceDirectly's `switch (ddsFormat)` maps (wiResourceManager.cpp:398-463); any
// other one ends in `default: assert(0); // incoming format is not supported` (:465).
static bool format_supported(dds::DXGI_FORMAT format)
{
	switch (format)
	{
		case dds::DXGI_FORMAT_R32G32B32A32_FLOAT:
		case dds::DXGI_FORMAT_R32G32B32A32_UINT:
		case dds::DXGI_FORMAT_R32G32B32A32_SINT:
		case dds::DXGI_FORMAT_R32G32B32_FLOAT:
		case dds::DXGI_FORMAT_R32G32B32_UINT:
		case dds::DXGI_FORMAT_R32G32B32_SINT:
		case dds::DXGI_FORMAT_R16G16B16A16_FLOAT:
		case dds::DXGI_FORMAT_R16G16B16A16_UNORM:
		case dds::DXGI_FORMAT_R16G16B16A16_UINT:
		case dds::DXGI_FORMAT_R16G16B16A16_SNORM:
		case dds::DXGI_FORMAT_R16G16B16A16_SINT:
		case dds::DXGI_FORMAT_R32G32_FLOAT:
		case dds::DXGI_FORMAT_R32G32_UINT:
		case dds::DXGI_FORMAT_R32G32_SINT:
		case dds::DXGI_FORMAT_R10G10B10A2_UNORM:
		case dds::DXGI_FORMAT_R10G10B10A2_UINT:
		case dds::DXGI_FORMAT_R11G11B10_FLOAT:
		case dds::DXGI_FORMAT_R9G9B9E5_SHAREDEXP:
		case dds::DXGI_FORMAT_B8G8R8X8_UNORM:
		case dds::DXGI_FORMAT_B8G8R8A8_UNORM:
		case dds::DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:
		case dds::DXGI_FORMAT_R8G8B8A8_UNORM:
		case dds::DXGI_FORMAT_R8G8B8A8_UNORM_SRGB:
		case dds::DXGI_FORMAT_R8G8B8A8_UINT:
		case dds::DXGI_FORMAT_R8G8B8A8_SNORM:
		case dds::DXGI_FORMAT_R8G8B8A8_SINT:
		case dds::DXGI_FORMAT_R16G16_FLOAT:
		case dds::DXGI_FORMAT_R16G16_UNORM:
		case dds::DXGI_FORMAT_R16G16_UINT:
		case dds::DXGI_FORMAT_R16G16_SNORM:
		case dds::DXGI_FORMAT_R16G16_SINT:
		case dds::DXGI_FORMAT_D32_FLOAT:
		case dds::DXGI_FORMAT_R32_FLOAT:
		case dds::DXGI_FORMAT_R32_UINT:
		case dds::DXGI_FORMAT_R32_SINT:
		case dds::DXGI_FORMAT_R8G8_UNORM:
		case dds::DXGI_FORMAT_R8G8_UINT:
		case dds::DXGI_FORMAT_R8G8_SNORM:
		case dds::DXGI_FORMAT_R8G8_SINT:
		case dds::DXGI_FORMAT_R16_FLOAT:
		case dds::DXGI_FORMAT_D16_UNORM:
		case dds::DXGI_FORMAT_R16_UNORM:
		case dds::DXGI_FORMAT_R16_UINT:
		case dds::DXGI_FORMAT_R16_SNORM:
		case dds::DXGI_FORMAT_R16_SINT:
		case dds::DXGI_FORMAT_R8_UNORM:
		case dds::DXGI_FORMAT_R8_UINT:
		case dds::DXGI_FORMAT_R8_SNORM:
		case dds::DXGI_FORMAT_R8_SINT:
		case dds::DXGI_FORMAT_BC1_UNORM:
		case dds::DXGI_FORMAT_BC1_UNORM_SRGB:
		case dds::DXGI_FORMAT_BC2_UNORM:
		case dds::DXGI_FORMAT_BC2_UNORM_SRGB:
		case dds::DXGI_FORMAT_BC3_UNORM:
		case dds::DXGI_FORMAT_BC3_UNORM_SRGB:
		case dds::DXGI_FORMAT_BC4_UNORM:
		case dds::DXGI_FORMAT_BC4_SNORM:
		case dds::DXGI_FORMAT_BC5_UNORM:
		case dds::DXGI_FORMAT_BC5_SNORM:
		case dds::DXGI_FORMAT_BC6H_SF16:
		case dds::DXGI_FORMAT_BC6H_UF16:
		case dds::DXGI_FORMAT_BC7_UNORM:
		case dds::DXGI_FORMAT_BC7_UNORM_SRGB:
		case dds::D3DFMT_R8G8B8:			return true;
		default:
			return false;
	}
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	static wi::graphics::NullDevice device;
	wi::graphics::GetDevice() = &device;

	// Load's contract: filedata == nullptr or filesize == 0 means "read the named file from disk".
	if (size == 0)
		return -1;
	// LoadResourceDirectly's contract for a .dds name, stated by its two asserts: the header parses
	// (else `assert(0); // failed to load DDS`, wiResourceManager.cpp:607) and its format is one the
	// engine maps (else `assert(0); // incoming format is not supported`, :465). Reject what it
	// rejects, with the same upstream dds::read_header call, so these debug-build asserts on a
	// malformed or unsupported file are not what the target reports.
	const dds::Header header = dds::read_header(data, size);
	if (!header.is_valid() || !format_supported(header.format()))
		return -1;

	// The resource cache holds weak references, so the Resource going out of scope here frees it and
	// the next input is loaded afresh under the same name.
	wi::Resource resource = wi::resourcemanager::Load("fuzz.dds", wi::resourcemanager::Flags::STREAMING, data, size);
	(void)resource.IsValid();
	return 0;
}
