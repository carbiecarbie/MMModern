# Android build (arm64-v8a). Everything here comes from source trees outside
# the repository; see android/build.gradle for the paths.
include_guard(GLOBAL)
set(MMODERN_SDL2_SOURCE_DIR "" CACHE PATH "SDL2 2.32.10 source tree")
set(MMODERN_OGG_SOURCE_DIR "" CACHE PATH "libogg 1.3.6 source tree")
set(MMODERN_VORBIS_SOURCE_DIR "" CACHE PATH "libvorbis 1.3.7 source tree")

# char is unsigned on ARM. The game's code and the ScummVM artifacts expect the
# signed char of x86.
add_compile_options(-fsigned-char)
# x86-64 never fuses a*b+c; keep floating-point results the same.
add_compile_options(-ffp-contract=off)
# Keep assertions, as on the other platforms.
string(REPLACE "-DNDEBUG" "" CMAKE_CXX_FLAGS_RELWITHDEBINFO "${CMAKE_CXX_FLAGS_RELWITHDEBINFO}")
add_link_options(-Wl,-z,max-page-size=16384)

set(SDL_SHARED ON CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)
add_subdirectory("${MMODERN_SDL2_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/sdl2" EXCLUDE_FROM_ALL)

set(INCLUDE_INTTYPES_H 1)
set(INCLUDE_STDINT_H 1)
set(INCLUDE_SYS_TYPES_H 1)
set(SIZE16 int16_t)
set(USIZE16 uint16_t)
set(SIZE32 int32_t)
set(USIZE32 uint32_t)
set(SIZE64 int64_t)
set(USIZE64 uint64_t)
configure_file("${MMODERN_OGG_SOURCE_DIR}/include/ogg/config_types.h.in"
 "${CMAKE_BINARY_DIR}/ogg/ogg/config_types.h" @ONLY)
set(vorbis_sources mdct smallft block envelope window lsp lpc analysis synthesis psy info
 floor1 floor0 res0 mapping0 registry codebook sharedbook lookup bitrate vorbisfile)
list(TRANSFORM vorbis_sources PREPEND "${MMODERN_VORBIS_SOURCE_DIR}/lib/")
list(TRANSFORM vorbis_sources APPEND ".c")
add_library(mmodern_vorbis STATIC ${vorbis_sources}
 "${MMODERN_OGG_SOURCE_DIR}/src/bitwise.c" "${MMODERN_OGG_SOURCE_DIR}/src/framing.c")
target_include_directories(mmodern_vorbis PUBLIC "${CMAKE_BINARY_DIR}/ogg"
 "${MMODERN_OGG_SOURCE_DIR}/include" "${MMODERN_VORBIS_SOURCE_DIR}/include"
 PRIVATE "${MMODERN_VORBIS_SOURCE_DIR}/lib")
