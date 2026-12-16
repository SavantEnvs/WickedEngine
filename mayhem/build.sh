#!/usr/bin/env bash
# mayhem/build.sh — WickedEngine fuzz targets + known-answer selftest.
#
# Builds the upstream translation units the targets reach, straight from the tree (no CMake: the
# engine's CMake target is the whole renderer + Jolt + SDL and every engine TU at once, while these
# parsers are self-contained):
#   WickedEngine/LUA/*.c           vendored Lua 5.4 (lexer, parser, VM, stdlib)  -> fuzz_lua
#   WickedEngine/wiConfig.cpp      .ini config parser + getters + Commit         -> fuzz_config
#   WickedEngine/wiLocalization.cpp + Utility/pugixml.cpp  localization XML      -> fuzz_localization
#   WickedEngine/wiResourceManager.cpp + wiVideo.cpp (+ Utility/dds.h, h264.h, minimp4.h,
#     stb_image.h)                 the engine's texture/video loaders -> fuzz_dds, fuzz_h264
# fuzz_wiscene (.wiscene: wi::Archive + Scene::Serialize) links the whole engine library instead,
# built by upstream's CMake with the fuzz flags (step 4).
# fuzz_dds and fuzz_h264 run those loaders unmodified against mayhem/harnesses/null_device.h (a
# GraphicsDevice with no GPU) and wi_engine_stubs.cpp (window/audio/renderer/thread stand-ins).
# The fuzz build uses $SANITIZER_FLAGS $DEBUG_FLAGS on the project sources too; the selftest is a
# separate build with normal flags, and upstream's ctest (CustomShaderLifecycleTest) is built with
# upstream's CMake. Output: mayhem/build/ (gitignored). Re-runnable and offline.
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${STANDALONE_FUZZ_MAIN:?STANDALONE_FUZZ_MAIN must be set (provided by the base image)}"

SRC="${SRC:-/mayhem}"
cd "$SRC"
E="$SRC/WickedEngine"
H="$SRC/mayhem/harnesses"
OUT="$SRC/mayhem/build"
mkdir -p "$OUT/fuzz" "$OUT/test"

LUA_SRCS=$(ls "$E"/LUA/*.c | grep -v '/lua\.c$')
CXX_SRCS="$E/wiConfig.cpp $E/wiLocalization.cpp $E/Utility/pugixml.cpp $H/wi_io_shim.cpp"
# The engine loaders fuzz_dds / fuzz_h264 drive, and what they link against (only those two link them).
ENGINE_SRCS="$E/wiResourceManager.cpp $E/wiVideo.cpp $H/utility_impl.cpp $H/wi_engine_stubs.cpp"
# Upstream's Linux defines and clang flags (WickedEngine/LUA/CMakeLists.txt, WickedEngine/CMakeLists.txt):
# SDL2 platform layer (headers only; nothing here calls SDL at runtime).
CDEFS="-DLUA_USE_POSIX=1"
# The default x86 ISA options of WickedEngine/CMakeLists.txt (USE_AVX, USE_F16C, USE_FMADD, USE_LZCNT,
# USE_TZCNT on): DirectXMath (wiMath.h) uses F16C/AVX intrinsics unconditionally.
ISA="-mavx -mpopcnt -mlzcnt -mbmi -mf16c -mfma -mfpmath=sse"
CXXDEFS="-std=c++17 $ISA -DSDL2=1 -I/usr/include/SDL2 -fdeclspec -fms-extensions -I$E -I$E/LUA -I$H"
INC_C="-I$E/LUA -I$H"

# compile <outdir> <cflags> : every source into <outdir>, in parallel
compile() {
  local dir="$1" flags="$2" s o
  for s in $LUA_SRCS; do
    o="$dir/$(basename "$s").o"
    echo "$CC $flags $CDEFS $INC_C -c $s -o $o"
  done
  for s in $CXX_SRCS $ENGINE_SRCS; do
    o="$dir/$(basename "$s").o"
    echo "$CXX $flags $CDEFS $CXXDEFS -c $s -o $o"
  done
}

# 1) Sanitized project objects + harnesses.
# -fsanitize=fuzzer-no-link: SanCov on the engine sources too, not just the harness TU.
FUZZ_FLAGS="-O1 $SANITIZER_FLAGS -fsanitize=fuzzer-no-link $DEBUG_FLAGS"
compile "$OUT/fuzz" "$FUZZ_FLAGS" | xargs -P "$MAYHEM_JOBS" -I{} sh -c '{}'
objs() { local d="$1" s; shift; for s in "$@"; do echo "$d/$(basename "$s").o"; done; }
LIBOBJS="$(objs "$OUT/fuzz" $LUA_SRCS $CXX_SRCS)"
ENGINEOBJS="$(objs "$OUT/fuzz" $ENGINE_SRCS)"
$CXX $FUZZ_FLAGS -c "$SRC/mayhem/lsan_off.cc" -o "$OUT/fuzz/lsan_off.o"
$CC $FUZZ_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$OUT/fuzz/standalone_main.o"
$CC $FUZZ_FLAGS $CDEFS $INC_C -c "$H/fuzz_lua.c" -o "$OUT/fuzz/fuzz_lua.o"
$CXX $FUZZ_FLAGS $CDEFS $CXXDEFS -c "$H/fuzz_config.cpp" -o "$OUT/fuzz/fuzz_config.o"
$CXX $FUZZ_FLAGS $CDEFS $CXXDEFS -c "$H/fuzz_localization.cpp" -o "$OUT/fuzz/fuzz_localization.o"
$CXX $FUZZ_FLAGS $CDEFS $CXXDEFS -c "$H/fuzz_dds.cpp" -o "$OUT/fuzz/fuzz_dds.o"
$CXX $FUZZ_FLAGS $CDEFS $CXXDEFS -c "$H/fuzz_h264.cpp" -o "$OUT/fuzz/fuzz_h264.o"
for t in fuzz_lua fuzz_config fuzz_localization fuzz_dds fuzz_h264; do
  extra=""
  case "$t" in fuzz_dds|fuzz_h264) extra="$ENGINEOBJS" ;; esac
  $CXX $FUZZ_FLAGS $LIB_FUZZING_ENGINE "$OUT/fuzz/$t.o" $LIBOBJS $extra "$OUT/fuzz/lsan_off.o" -lm -lpthread -o "$OUT/$t"
  $CXX $FUZZ_FLAGS "$OUT/fuzz/standalone_main.o" "$OUT/fuzz/$t.o" $LIBOBJS $extra "$OUT/fuzz/lsan_off.o" -lm -lpthread -o "$OUT/$t-standalone"
done

# 2) Selftest with the project's normal flags (no sanitizers), run by mayhem/test.sh.
TEST_FLAGS="-O2 $COVERAGE_FLAGS"
compile "$OUT/test" "$TEST_FLAGS" | xargs -P "$MAYHEM_JOBS" -I{} sh -c '{}'
$CXX $TEST_FLAGS $CDEFS $CXXDEFS "$H/selftest.cpp" "$OUT"/test/*.o -lm -lpthread -o "$OUT/wicked_selftest"

# 3) Upstream's own ctest suite (Samples/Tests/CMakeLists.txt: add_test CustomShaderLifecycleTest), with
# upstream's CMake and normal flags: the WickedEngine static library plus the test executable. The
# editor, imgui example and Linux template are off (not needed by the test). Configures offline: the
# only system dependency is SDL2 (libsdl2-dev in the image). Run by mayhem/test.sh via ctest.
cmake -S "$SRC" -B "$OUT/ctest" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_FLAGS="$COVERAGE_FLAGS" -DCMAKE_CXX_FLAGS="$COVERAGE_FLAGS" \
  -DCMAKE_EXE_LINKER_FLAGS="$COVERAGE_FLAGS" \
  -DWICKED_EDITOR=OFF -DWICKED_IMGUI_EXAMPLE=OFF -DWICKED_LINUX_TEMPLATE=OFF
cmake --build "$OUT/ctest" --target CustomShaderLifecycleTest -j "$MAYHEM_JOBS"

# 4) fuzz_wiscene: the .wiscene deserializer (wi::Archive + Scene::Serialize) needs the whole engine
# (ECS, resource manager, Jolt), so it links the real WickedEngine static library, built a second time
# by upstream's CMake with the fuzz flags (mayhem/wiscene/CMakeLists.txt adds the upstream root as a
# subdirectory). The per-config flags are emptied so the build type adds no -DNDEBUG/-O: the engine's
# asserts stay on, as in the step-1 objects. Offline, like step 3.
cmake -S "$SRC/mayhem/wiscene" -B "$OUT/wiscene" -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DCMAKE_C_FLAGS="$FUZZ_FLAGS" -DCMAKE_CXX_FLAGS="$FUZZ_FLAGS" \
  -DCMAKE_C_FLAGS_RELWITHDEBINFO= -DCMAKE_CXX_FLAGS_RELWITHDEBINFO= \
  -DCMAKE_EXE_LINKER_FLAGS="$FUZZ_FLAGS" \
  -DLIB_FUZZING_ENGINE="$LIB_FUZZING_ENGINE" -DSTANDALONE_FUZZ_MAIN="$STANDALONE_FUZZ_MAIN" \
  -DWICKED_EDITOR=OFF -DWICKED_TESTS=OFF -DWICKED_IMGUI_EXAMPLE=OFF -DWICKED_LINUX_TEMPLATE=OFF
cmake --build "$OUT/wiscene" --target fuzz_wiscene fuzz_wiscene-standalone -j "$MAYHEM_JOBS"
cp "$OUT/wiscene/fuzz_wiscene" "$OUT/wiscene/fuzz_wiscene-standalone" "$OUT/"

ls -l "$OUT"/fuzz_* "$OUT/wicked_selftest" "$OUT/ctest/Samples/Tests/CustomShaderLifecycleTest"
