# Only the headless backend. SOURCE_SUBDIR keeps upstream's frontends,
# SDL and RtMidi discovery out of this build. No ROMs are downloaded.
include(FetchContent)
if(POLICY CMP0135)
 cmake_policy(SET CMP0135 NEW)
endif()
set(SC55_REVISION "786a47b42311baa62a2dbd1631dfdcfb9920e1f8")
FetchContent_Declare(nuked_sc55
 URL "https://codeload.github.com/jcmoyer/Nuked-SC55/tar.gz/${SC55_REVISION}"
 URL_HASH SHA256=2be8d339e2684efee924d3a2aa81900c7bd1f7f8351a0475036c96385f049160
 SOURCE_SUBDIR src/backend)
FetchContent_MakeAvailable(nuked_sc55)
set(backend "${nuked_sc55_SOURCE_DIR}/src/backend")
set(generated "${CMAKE_CURRENT_BINARY_DIR}/sc55")
file(MAKE_DIRECTORY "${generated}")
file(CONFIGURE OUTPUT "${generated}/config.h" CONTENT
 "#pragma once\n#define NUKED_ENABLE_DECODER2 1\n#define NUKED_ENABLE_ASIO 0\n")
# The pinned AppImage host has GCC 11. These two C++23 utility functions
# have identical compiler intrinsics. Adapt a build copy, never the source.
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 13)
 file(GLOB_RECURSE inputs RELATIVE "${backend}" "${backend}/*")
 foreach(input IN LISTS inputs)
  file(READ "${backend}/${input}" source)
  string(REPLACE "std::unreachable()" "__builtin_unreachable()" source "${source}")
  string(REPLACE "std::byteswap(" "__builtin_bswap16(" source "${source}")
  file(CONFIGURE OUTPUT "${generated}/backend/${input}" CONTENT "${source}" @ONLY)
 endforeach()
 set(backend "${generated}/backend")
 set(sc55_standard 20)
else()
 set(sc55_standard 23)
endif()
file(GLOB decoder "${backend}/decoder2/*.cpp")
add_library(mmodern_sc55 STATIC src/compat/XeenSc55.cpp ${decoder}
 "${backend}/sha/sha224-256.c")
foreach(file diagnostics emu file_hashing file_io lcd mcu_interrupt mcu_opcodes
             mcu_timer mcu pcm rom_io rom standard_romsets submcu)
 target_sources(mmodern_sc55 PRIVATE "${backend}/${file}.cpp")
endforeach()
set_target_properties(mmodern_sc55 PROPERTIES CXX_STANDARD ${sc55_standard})
target_include_directories(mmodern_sc55 PRIVATE "${backend}" "${generated}")
target_link_libraries(mmodern_sc55 PRIVATE mmodern_platform_files)

# Package notices come from the same verified source as the compiler inputs.
file(READ "${nuked_sc55_SOURCE_DIR}/src/backend/sha/sha.h" sha_header)
string(FIND "${sha_header}" "#ifndef _SHA_H_" end)
if(end LESS 1000)
 message(FATAL_ERROR "Missing Nuked-SC55 SHA-256 notice")
endif()
string(SUBSTRING "${sha_header}" 0 ${end} sha_notice)
file(CONFIGURE OUTPUT "${generated}/SC55-NOTICE.txt" CONTENT
"Nuked-SC55 backend, copyright 2021, 2024 nukeykt and 2024-2026 J.C. Moyer.
GPL-2.0-or-later. See SC55-GPL.txt. No Roland ROMs are distributed.
Source: https://github.com/jcmoyer/Nuked-SC55/tree/@SC55_REVISION@
On GCC 11/12 the build substitutes compiler intrinsics for unreachable and byteswap.

@sha_notice@" @ONLY)
configure_file("${nuked_sc55_SOURCE_DIR}/LICENSE" "${generated}/SC55-GPL.txt" COPYONLY)
