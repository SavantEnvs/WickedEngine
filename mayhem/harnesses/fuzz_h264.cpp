// H.264 video import through the engine's own loaders in wiVideo.cpp:
//  - wi::video::CreateVideoMP4: the minimp4.h MP4 demux, h264.h SPS/PPS/slice-header parsing of the
//    AVC track, and the bitstream copy (copy_video_track) into the device buffer;
//  - wi::video::CreateVideoH264RAW: the raw Annex-B NAL walk with the same parsing and copy.
// wi::video::CreateVideo picks one of them by file extension; every input goes through both.
//
// The device is NullDevice (null_device.h): no GPU, CreateBuffer2 allocates the requested size and runs
// the engine's init callback. All of wiVideo.cpp, h264.h and minimp4.h is upstream code compiled
// unmodified; wi_engine_stubs.cpp stands in for the audio device (CreateSound fails without one).
#include "wiVideo.h"
#include "null_device.h"

#include <cstdint>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	static wi::graphics::NullDevice device;
	wi::graphics::GetDevice() = &device;
	{
		wi::video::Video video;
		(void)wi::video::CreateVideoMP4(data, size, &video);
	}
	{
		wi::video::Video video;
		(void)wi::video::CreateVideoH264RAW(data, size, &video);
	}
	return 0;
}
