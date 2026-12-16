// The single-header implementations wiVideo.cpp and wiResourceManager.cpp link against, compiled the
// way upstream compiles them in WickedEngine/Utility/utility_common.cpp (the *_IMPLEMENTATION define
// before the include). utility_common.cpp also builds zstd, stb_image_write, stb_rect_pack and
// stb_truetype, which these targets don't reach.
#define STB_IMAGE_IMPLEMENTATION
#include "Utility/stb_image.h"
#define MINIMP4_IMPLEMENTATION
#include "Utility/minimp4.h"
