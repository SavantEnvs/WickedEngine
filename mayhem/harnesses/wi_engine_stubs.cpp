// Link-time stand-ins for the engine subsystems that wiResourceManager.cpp and wiVideo.cpp reference
// but that need a window, an audio device, a GPU or worker threads (wiHelper.cpp, wiAudio.cpp,
// wiRenderer.cpp, wiJobSystem.cpp, wiFont.cpp, wiArchive.cpp each pull in the renderer). None of
// these is on the parsing path the fuzz_dds / fuzz_h264 targets drive; they mock the environment:
//  - wi::helper string/path helpers: the same string operations as wiHelper.cpp (toUpper,
//    GetExtensionFromFileName, ...); FileTimestamp is 0 because the fuzz input is not a file on disk.
//  - wi::audio: no audio device, so CreateSound fails, as the real one does when
//    audio_internal->IsValid() is false.
//  - wi::renderer: deferred GPU work (mip generation, block compression, YUV conversion) is dropped.
//  - wi::jobsystem: jobs run inline on the calling thread.
#include "wiHelper.h"
#include "wiAudio.h"
#include "wiRenderer.h"
#include "wiJobSystem.h"
#include "wiFont.h"
#include "wiArchive.h"

#include <cctype>

namespace wi::helper
{
	std::string toUpper(const std::string& s)
	{
		std::string result;
		for (char c : s)
			result += (char)std::toupper((unsigned char)c);
		return result;
	}
	std::string GetExtensionFromFileName(const std::string& filename)
	{
		size_t idx = filename.rfind('.');
		return idx != std::string::npos ? filename.substr(idx + 1) : std::string();
	}
	std::string GetDirectoryFromPath(const std::string& path)
	{
		size_t idx = path.find_last_of("/\\");
		return idx != std::string::npos ? path.substr(0, idx + 1) : std::string();
	}
	std::string GetPathRelative(const std::string& rootdir, const std::string& path)
	{
		return path.rfind(rootdir, 0) == 0 ? path.substr(rootdir.size()) : path;
	}
	void MakePathRelative(const std::string& rootdir, std::string& path)
	{
		path = GetPathRelative(rootdir, path);
	}
	std::string GetCurrentPath() { return std::string(); }
	uint64_t FileTimestamp(const std::string& fileName) { (void)fileName; return 0; }
	void messageBox(const std::string& msg, const std::string& caption) { (void)msg; (void)caption; }
}

namespace wi::audio
{
	bool CreateSound(const uint8_t* data, size_t size, Sound* sound) { (void)data; (void)size; (void)sound; return false; }
	bool CreateSoundInstance(const Sound* sound, SoundInstance* instance) { (void)sound; (void)instance; return false; }
	SampleInfo GetSampleInfo(const Sound* sound) { (void)sound; return {}; }
	uint64_t GetTotalSamplesPlayed(const SoundInstance* instance) { (void)instance; return 0; }
	void Play(SoundInstance* instance) { (void)instance; }
	void Pause(SoundInstance* instance) { (void)instance; }
}

namespace wi::renderer
{
	void AddDeferredMIPGen(const wi::graphics::Texture& texture, bool preserve_coverage) { (void)texture; (void)preserve_coverage; }
	void AddDeferredBlockCompression(const wi::graphics::Texture& src, const wi::graphics::Texture& dst) { (void)src; (void)dst; }
	void YUV_to_RGB(const wi::graphics::Texture& input, int input_subresource_luminance, int input_subresource_chrominance, const wi::graphics::Texture& output, wi::graphics::CommandList cmd) {}
	void PushBarrier(const wi::graphics::GPUBarrier& barrier) { (void)barrier; }
	void FlushBarriers(wi::graphics::CommandList cmd) { (void)cmd; }
	void GenerateMipChain(const wi::graphics::Texture& texture, MIPGENFILTER filter, wi::graphics::CommandList cmd, const MIPGEN_OPTIONS& options) {}
}

namespace wi::jobsystem
{
	void Execute(context& ctx, const job_function_type& task)
	{
		JobArgs args = {};
		args.isFirstJobInGroup = true;
		args.isLastJobInGroup = true;
		task(args);
	}
	bool IsBusy(const context& ctx) { (void)ctx; return false; }
	void Wait(const context& ctx) { (void)ctx; }
}

namespace wi::font
{
	int AddFontStyle(const std::string& fontName, const uint8_t* data, size_t size, bool copyData) { (void)fontName; (void)data; (void)size; (void)copyData; return 0; }
}

namespace wi
{
	static const std::string empty_string;
	const std::string& Archive::GetSourceDirectory() const { return empty_string; }
	const std::string& Archive::GetSourceFileName() const { return empty_string; }
}
