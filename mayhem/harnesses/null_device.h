// A null wi::graphics::GraphicsDevice: no GPU, no window. It stands in for the backend
// (wiGraphicsDevice_DX12/Vulkan.cpp) so that the engine's real loaders -- wi::resourcemanager::Load
// (wiResourceManager.cpp) and wi::video::CreateVideoMP4/CreateVideoH264RAW (wiVideo.cpp) -- run
// unmodified up to and through their device calls.
//
// Only two calls do anything, and they do what every backend does with the data it is handed:
//  - CreateTexture reads every initial SubresourceData row by row, with the same block/row/slice
//    arithmetic as GraphicsDevice_Vulkan::CreateTexture's initial-data copy (it reads num_blocks_y
//    rows of num_blocks_x * stride bytes from data_ptr + src_slicepitch * z + src_rowpitch * y, for
//    every depth slice of every mip of every array layer). It reads each byte in place, through a
//    volatile pointer, and allocates nothing sized by the input: a read past the caller's buffer
//    faults in the caller's data, not in a scratch buffer of ours.
//  - CreateBuffer2 allocates desc->size bytes and runs the engine's init_callback on them, which is
//    where wiVideo.cpp's copy_video_track writes the bitstream.
// A request too large for any real device (over 1 GiB) fails the way an allocation failure does.
// The buffer/texture alignment queries return DX12's values (never 0).
// Everything else is a no-op returning a default value.
#pragma once
#include "wiGraphicsDevice.h"

#include <algorithm>
#include <cstring>
#include <vector>

namespace wi::graphics
{
class NullDevice final : public GraphicsDevice
{
	static constexpr uint64_t max_allocation = 1ull << 30;
	mutable GPULinearAllocator frame_allocator;
	mutable uint64_t sink = 0;

public:
	NullDevice()
	{
		VIDEO_DECODE_BITSTREAM_ALIGNMENT = 256; // what GraphicsDevice_DX12 reports
	}

	bool CreateBuffer2(const GPUBufferDesc* desc, const std::function<void(void* dest)>& init_callback, GPUBuffer* buffer, const GPUResource* alias, uint64_t alias_offset) const override
	{
		if (desc->size > max_allocation)
			return false;
		std::vector<uint8_t> mapped((size_t)desc->size);
		if (init_callback)
			init_callback(mapped.data());
		buffer->desc = *desc;
		buffer->internal_state = wi::allocator::make_shared<int>(0);
		return true;
	}

	bool CreateTexture(const TextureDesc* desc, const SubresourceData* initial_data, Texture* texture, const GPUResource* alias, uint64_t alias_offset) const override
	{
		if (ComputeTextureMemorySizeInBytes(*desc) > max_allocation)
			return false;
		texture->desc = *desc;
		texture->internal_state = wi::allocator::make_shared<int>(0);
		if (initial_data == nullptr)
			return true;
		const uint32_t data_stride = GetFormatStride(desc->format);
		const uint32_t block_size = GetFormatBlockSize(desc->format);
		uint32_t initDataIdx = 0;
		for (uint32_t layer = 0; layer < desc->array_size; ++layer)
		{
			uint32_t width = desc->width;
			uint32_t height = desc->height;
			uint32_t depth = desc->depth;
			for (uint32_t mip = 0; mip < desc->mip_levels; ++mip)
			{
				const SubresourceData& subresourceData = initial_data[initDataIdx++];
				const uint32_t num_blocks_x = std::max(1u, width / block_size);
				const uint32_t num_blocks_y = std::max(1u, height / block_size);
				const size_t dst_rowpitch = (size_t)num_blocks_x * data_stride;
				const size_t src_rowpitch = subresourceData.row_pitch;
				const size_t src_slicepitch = subresourceData.slice_pitch;
				for (uint32_t z = 0; z < depth && subresourceData.data_ptr != nullptr; ++z)
				{
					const uint8_t* src_slice = (const uint8_t*)subresourceData.data_ptr + src_slicepitch * z;
					for (uint32_t y = 0; y < num_blocks_y; ++y)
					{
						volatile const uint8_t* src_row = src_slice + src_rowpitch * y;
						uint64_t sum = 0;
						for (size_t x = 0; x < dst_rowpitch; ++x)
							sum += src_row[x];
						sink += sum;
					}
				}
				width = std::max(1u, width / 2);
				height = std::max(1u, height / 2);
				depth = std::max(1u, depth / 2);
			}
		}
		return true;
	}

	GPULinearAllocator& GetFrameAllocator(CommandList cmd) override { return frame_allocator; }

	bool CreateSwapChain(const SwapChainDesc* desc, wi::platform::window_type window, SwapChain* swapchain) const override { return {}; }
	bool CreateShader(ShaderStage stage, const void* shadercode, size_t shadercode_size, Shader* shader, const char* entrypoint) const override { return {}; }
	bool CreateSampler(const SamplerDesc* desc, Sampler* sampler) const override { return {}; }
	bool CreateQueryHeap(const GPUQueryHeapDesc* desc, GPUQueryHeap* queryheap) const override { return {}; }
	bool CreatePipelineState(const PipelineStateDesc* desc, PipelineState* pso, const RenderPassInfo* renderpass_info) const override { return {}; }
	int CreateSubresource(Texture* texture, SubresourceType type, uint32_t firstSlice, uint32_t sliceCount, uint32_t firstMip, uint32_t mipCount, const Format* format_change, const ImageAspect* aspect, const Swizzle* swizzle, float min_lod_clamp) const override { return {}; }
	int CreateSubresource(GPUBuffer* buffer, SubresourceType type, uint64_t offset, uint64_t size, const Format* format_change, const uint32_t* structuredbuffer_stride_change) const override { return {}; }
	void DeleteSubresources(GPUResource* resource) override {}
	int GetDescriptorIndex(const GPUResource* resource, SubresourceType type, int subresource) const override { return {}; }
	int GetDescriptorIndex(const Sampler* sampler) const override { return {}; }
	CommandList BeginCommandList(QUEUE_TYPE queue) override { return {}; }
	void SubmitCommandLists() override {}
	void WaitForGPU() const override {}
	void ClearPipelineStateCache() override {}
	size_t GetActivePipelineCount() const override { return {}; }
	ShaderFormat GetShaderFormat() const override { return {}; }
	Texture GetBackBuffer(const SwapChain* swapchain) const override { return {}; }
	ColorSpace GetSwapChainColorSpace(const SwapChain* swapchain) const override { return {}; }
	bool IsSwapChainSupportsHDR(const SwapChain* swapchain) const override { return {}; }
	// Alignment queries answer what GraphicsDevice_DX12 answers (wiGraphicsDevice_DX12.h GetMinOffsetAlignment,
	// D3D12 placement alignments): never 0, since callers divide by it (CommonInclude.h align()).
	uint32_t GetMinOffsetAlignment(const GPUBufferDesc* desc) const override
	{
		uint32_t alignment = std::max(1u, desc->alignment);
		if (has_flag(desc->bind_flags, BindFlag::CONSTANT_BUFFER))
			alignment = std::max(alignment, 256u);
		if (has_flag(desc->misc_flags, ResourceMiscFlag::BUFFER_RAW))
			alignment = std::max(alignment, 16u);
		if (has_flag(desc->misc_flags, ResourceMiscFlag::BUFFER_STRUCTURED))
			alignment = std::max(alignment, desc->stride);
		if (desc->format != Format::UNKNOWN || has_flag(desc->misc_flags, ResourceMiscFlag::TYPED_FORMAT_CASTING))
			alignment = std::max(alignment, 16u);
		if (has_flag(desc->misc_flags, ResourceMiscFlag::ALIASING_BUFFER))
			alignment = std::max(alignment, 65536u);
		return alignment;
	}
	SizeAlignment GetDeviceTextureMemoryRequirements(const TextureDesc* desc) const override
	{
		SizeAlignment ret;
		ret.size = ComputeTextureMemorySizeInBytes(*desc);
		ret.alignment = 65536; // D3D12_DEFAULT_RESOURCE_PLACEMENT_ALIGNMENT
		return ret;
	}
	MemoryUsage GetMemoryUsage() const override { return {}; }
	uint32_t GetMaxViewportCount() const override { return {}; }
	void WaitCommandList(CommandList cmd, CommandList wait_for) override {}
	void RenderPassBegin(const SwapChain* swapchain, CommandList cmd) override {}
	void RenderPassBegin(const RenderPassImage* images, uint32_t image_count, CommandList cmd, RenderPassFlags flags) override {}
	void RenderPassEnd(CommandList cmd) override {}
	void BindScissorRects(uint32_t numRects, const Rect* rects, CommandList cmd) override {}
	void BindViewports(uint32_t NumViewports, const Viewport* pViewports, CommandList cmd) override {}
	void BindResource(const GPUResource* resource, uint32_t slot, CommandList cmd, int subresource) override {}
	void BindResources(const GPUResource *const* resources, uint32_t slot, uint32_t count, CommandList cmd) override {}
	void BindUAV(const GPUResource* resource, uint32_t slot, CommandList cmd, int subresource) override {}
	void BindUAVs(const GPUResource *const* resources, uint32_t slot, uint32_t count, CommandList cmd) override {}
	void BindSampler(const Sampler* sampler, uint32_t slot, CommandList cmd) override {}
	void BindConstantBuffer(const GPUBuffer* buffer, uint32_t slot, CommandList cmd, uint64_t offset) override {}
	void BindVertexBuffers(const GPUBuffer *const* vertexBuffers, uint32_t slot, uint32_t count, const uint32_t* strides, const uint64_t* offsets, CommandList cmd) override {}
	void BindIndexBuffer(const GPUBuffer* indexBuffer, const IndexBufferFormat format, uint64_t offset, CommandList cmd) override {}
	void BindStencilRef(uint32_t value, CommandList cmd) override {}
	void BindBlendFactor(float r, float g, float b, float a, CommandList cmd) override {}
	void BindPipelineState(const PipelineState* pso, CommandList cmd) override {}
	void BindComputeShader(const Shader* cs, CommandList cmd) override {}
	void BindDepthBounds(float min_bounds, float max_bounds, CommandList cmd) override {}
	void Draw(uint32_t vertexCount, uint32_t startVertexLocation, CommandList cmd) override {}
	void DrawIndexed(uint32_t indexCount, uint32_t startIndexLocation, int32_t baseVertexLocation, CommandList cmd) override {}
	void DrawInstanced(uint32_t vertexCount, uint32_t instanceCount, uint32_t startVertexLocation, uint32_t startInstanceLocation, CommandList cmd) override {}
	void DrawIndexedInstanced(uint32_t indexCount, uint32_t instanceCount, uint32_t startIndexLocation, int32_t baseVertexLocation, uint32_t startInstanceLocation, CommandList cmd) override {}
	void DrawInstancedIndirect(const GPUBuffer* args, uint64_t args_offset, CommandList cmd) override {}
	void DrawIndexedInstancedIndirect(const GPUBuffer* args, uint64_t args_offset, CommandList cmd) override {}
	void DrawInstancedIndirectCount(const GPUBuffer* args, uint64_t args_offset, const GPUBuffer* count, uint64_t count_offset, uint32_t max_count, CommandList cmd) override {}
	void DrawIndexedInstancedIndirectCount(const GPUBuffer* args, uint64_t args_offset, const GPUBuffer* count, uint64_t count_offset, uint32_t max_count, CommandList cmd) override {}
	void Dispatch(uint32_t threadGroupCountX, uint32_t threadGroupCountY, uint32_t threadGroupCountZ, CommandList cmd) override {}
	void DispatchIndirect(const GPUBuffer* args, uint64_t args_offset, CommandList cmd) override {}
	void CopyResource(const GPUResource* pDst, const GPUResource* pSrc, CommandList cmd) override {}
	void CopyBuffer(const GPUBuffer* pDst, uint64_t dst_offset, const GPUBuffer* pSrc, uint64_t src_offset, uint64_t size, CommandList cmd) override {}
	void CopyTexture(const Texture* dst, uint32_t dstX, uint32_t dstY, uint32_t dstZ, uint32_t dstMip, uint32_t dstSlice, const Texture* src, uint32_t srcMip, uint32_t srcSlice, CommandList cmd, const Box* srcbox, ImageAspect dst_aspect, ImageAspect src_aspect) override {}
	void QueryBegin(const GPUQueryHeap *heap, uint32_t index, CommandList cmd) override {}
	void QueryEnd(const GPUQueryHeap *heap, uint32_t index, CommandList cmd) override {}
	void QueryResolve(const GPUQueryHeap* heap, uint32_t index, uint32_t count, const GPUBuffer* dest, uint64_t dest_offset, CommandList cmd) override {}
	void Barrier(const GPUBarrier* barriers, uint32_t numBarriers, CommandList cmd) override {}
	void PushConstants(const void* data, uint32_t size, CommandList cmd, uint32_t offset) override {}
	void ClearUAV(const GPUResource* resource, uint32_t value, CommandList cmd) override {}
	void EventBegin(const char* name, CommandList cmd) override {}
	void EventEnd(CommandList cmd) override {}
	void SetMarker(const char* name, CommandList cmd) override {}
	RenderPassInfo GetRenderPassInfo(CommandList cmd) override { return {}; }
};
}
