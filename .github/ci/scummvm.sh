#!/usr/bin/env bash
# Configures the pinned ScummVM checkout, or builds the four artifacts
# MMModern links, exactly as docs/dependencies.md documents. Run from Bash on
# Linux or MSYS2 UCRT64. .github/workflows/ci.yml hashes this file into the key
# of its ScummVM build cache, so a changed command never restores a stale
# build. Change it and docs/dependencies.md together.
# Usage: scummvm.sh configure|configure-fedora|build <scummvm-source> <scummvm-build>
set -eu
reference=$(cd "$(dirname "$0")" && pwd -P)/scummvm-use-linux.txt
step=$1
source=$2
build=$3
case "$step" in
	configure|configure-fedora)
		source=$(cd "$source" && pwd -P)
		options=()
		if [ "$step" = configure-fedora ]; then
			build=$(realpath -m -- "$build")
			[[ $(uname -s) = Linux && "$build" != "$source" && "$build" != "$source"/* &&
			   ( ! -e "$build" || ( -d "$build" && -z "$(ls -A -- "$build")" ) ) ]] ||
				{ echo "configure-fedora requires a fresh Linux build directory." >&2; exit 1; }
			status=$(git -C "$source" status --porcelain)
			[ "$(git -C "$source" rev-parse HEAD)" = 6814ee9ba54582f5b5adcffab49efbbd8f589edd ] &&
				! git -C "$source" symbolic-ref -q HEAD &&
				[ -z "$status" ] ||
				{ echo "Expected the clean, detached ScummVM pin." >&2; exit 1; }
			[ "${SDL_CONFIG:-}" = sdl2-config ] && [ "$(sdl2-config --version)" = 2.32.10 ] &&
				[ "$(sdl2-config --prefix)" = "$(pkg-config --variable=prefix sdl2)" ] ||
				{ echo "Select the private SDL2 2.32.10 prefix first." >&2; exit 1; }
			options=(--disable-libcurl --disable-cloud --disable-enet
				--disable-flac --disable-mad --disable-jpeg --disable-png --disable-freetype2
				--disable-readline --disable-gtk --disable-libunity --disable-fribidi
				--disable-fluidsynth --disable-fluidlite --disable-sonivox --disable-nasm
				--disable-openmpt --disable-mikmod --disable-faad --disable-discord --disable-tts)
		fi
		mkdir -p "$build"
		cd "$build"
		if [ "$(uname -s)" = Linux ]; then
			"$source/configure" \
				--backend=sdl \
				--disable-all-engines \
				--disable-detection-full \
				--disable-ogg --disable-vorbis "${options[@]}"
			if [ "$step" = configure-fedora ]; then
				{ grep 'USE_' config.h; grep 'USE_' config.mk; } > scummvm-use-actual.txt
				diff -u <(grep -v '^##' "$reference") scummvm-use-actual.txt
			fi
		else
		SDL_CONFIG=/ucrt64/bin/sdl2-config \
			"$source/configure" \
			--backend=sdl \
			--disable-all-engines \
			--disable-detection-full
		fi
		;;
	build)
		cd "$build"
		make -j4 \
			image/libimage.a \
			graphics/libgraphics.a \
			common/formats/po_parser.o \
			common/libcommon.a
		;;
	*)
		echo "usage: $0 configure|configure-fedora|build <scummvm-source> <scummvm-build>" >&2
		exit 2
		;;
esac
