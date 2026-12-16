# fuzz_wiscene: the .wiscene deserializer (wi::Archive + wi::scene::Scene::Serialize) linked against the
# real WickedEngine static library. Upstream's root CMakeLists.txt is added as a subdirectory, so the
# engine, Jolt, LUA, Utility and FAudio build with upstream's own sources, defines and options; the
# fuzz flags (sanitizers, -fsanitize=fuzzer-no-link, -gdwarf-3) come in through CMAKE_C/CXX_FLAGS from
# mayhem/build.sh. Configures offline (SDL2 from libsdl2-dev).
cmake_minimum_required(VERSION 3.19)
project(wicked_fuzz_wiscene C CXX)

set(WICKED_SRC "${CMAKE_CURRENT_SOURCE_DIR}/../.." CACHE PATH "WickedEngine source root")
set(MAYHEM_HARNESSES "${CMAKE_CURRENT_SOURCE_DIR}/../harnesses")
add_subdirectory("${WICKED_SRC}" wicked EXCLUDE_FROM_ALL)

separate_arguments(FUZZ_ENGINE_FLAGS UNIX_COMMAND "${LIB_FUZZING_ENGINE}")

add_library(fuzz_wiscene_harness OBJECT "${MAYHEM_HARNESSES}/fuzz_wiscene.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/../lsan_off.cc")
target_include_directories(fuzz_wiscene_harness PRIVATE "${MAYHEM_HARNESSES}")
target_link_libraries(fuzz_wiscene_harness PUBLIC WickedEngine)
# Upstream's directory-scoped compile options (root CMakeLists.txt add_compile_options/definitions) do not
# reach this directory; give the harness the ones the engine headers need and the engine was built with.
target_compile_definitions(fuzz_wiscene_harness PRIVATE _GLIBCXX_USE_CXX11_ABI=1)
target_compile_options(fuzz_wiscene_harness PRIVATE -fdeclspec -fms-extensions
  $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions> $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>)

add_executable(fuzz_wiscene $<TARGET_OBJECTS:fuzz_wiscene_harness>)
target_link_libraries(fuzz_wiscene PRIVATE WickedEngine)
target_link_options(fuzz_wiscene PRIVATE ${FUZZ_ENGINE_FLAGS})

# Standalone reproducer: same harness, LLVM's run-once driver ($STANDALONE_FUZZ_MAIN, compiled as C).
add_executable(fuzz_wiscene-standalone $<TARGET_OBJECTS:fuzz_wiscene_harness> "${STANDALONE_FUZZ_MAIN}")
set_source_files_properties("${STANDALONE_FUZZ_MAIN}" PROPERTIES LANGUAGE C)
target_link_libraries(fuzz_wiscene-standalone PRIVATE WickedEngine)
