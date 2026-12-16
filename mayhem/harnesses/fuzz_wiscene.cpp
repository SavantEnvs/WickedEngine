// .wiscene import through the engine's own deserializer: wi::Archive(const uint8_t*, size_t)
// (wiArchive.cpp) parses the header (version, properties, thumbnail skip, optional decompression),
// then wi::scene::Scene::Serialize (wiScene_Serializers.cpp) reads the whole scene from it: the
// embedded resources (wi::resourcemanager::Serialize_READ -> Load for every texture/sound/script blob)
// and every component manager. This is what wi::scene::LoadModel2 (wiScene.cpp) does with a file's
// bytes. Everything here is the real WickedEngine static library, built by upstream's CMake with the
// fuzz flags (mayhem/wiscene/CMakeLists.txt); the only stand-in is the GPU device, null_device.h,
// which the GraphicsDevice calls in Serialize (mesh/material/texture render data) go to.
//
// The job system is not initialized, so wi::jobsystem::Execute runs every serialization job inline
// (wiJobSystem.cpp: "If job system is not yet initialized, job will be executed immediately").
#include "WickedEngine.h"
#include "null_device.h"

#include <cstdint>
#include <cstring>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	static wi::graphics::NullDevice device;
	wi::graphics::GetDevice() = &device;

	// Archive's contract (wiArchive.cpp SetReadModeAndResetPos): the file starts with a uint64_t
	// version, and a version below __archiveVersionBarrier (22) or above __archiveVersion (93) is
	// refused (Close(), IsOpen() == false) after popping a message box. Reject those inputs the same
	// way the archive does, so the target does not spend every input in SDL_ShowSimpleMessageBox.
	uint64_t version = 0;
	if (size < sizeof(version))
		return -1;
	std::memcpy(&version, data, sizeof(version));
	if (version < 22 || version > 93)
		return -1;

	wi::Archive archive(data, size);
	if (!archive.IsOpen())
		return -1;
	wi::scene::Scene scene;
	scene.Serialize(archive);
	return 0;
}
