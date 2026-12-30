// M129: an OpenGL renderer whose context was lost is replaced, and the window shows
// the same picture again, with the picture filter and the original cursor.
#include "platform/sdl/SdlWindow.h"
#include "platform/sdl/SdlWindowPlacement.h"
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <algorithm>
#include <iostream>
#include <set>
#include <stdexcept>
#include <vector>
using namespace mmodern;
// The mouse rests over the picture, wherever the real one is: the cursor is part of it.
extern "C" SDL_Window *__wrap_SDL_GetMouseFocus() {
	for (Uint32 id = 1; id < 256; ++id) if (auto *window = SDL_GetWindowFromID(id)) return window;
	return nullptr;
}
extern "C" Uint32 __wrap_SDL_GetMouseState(int *x, int *y) {
	int w = 0, h = 0; if (auto *window = __wrap_SDL_GetMouseFocus()) SDL_GetWindowSize(window, &w, &h);
	if (x) *x = w / 2;
	if (y) *y = h / 2;
	return 0;
}
extern "C" void __real_SDL_RenderPresent(SDL_Renderer *renderer);
namespace {
void check(bool value, const char *message) { if (!value) throw std::runtime_error(message); }
// What the window last presented, read as it did: afterwards the back buffer holds
// nothing certain, and a virtual display has no front one.
std::vector<Uint32> presented;
}
extern "C" void __wrap_SDL_RenderPresent(SDL_Renderer *renderer) {
	int w = 0, h = 0; std::vector<Uint32> pixels;
	if (SDL_GetRendererOutputSize(renderer, &w, &h) == 0 && w > 0 && h > 0) {
		pixels.resize(std::size_t(w) * h);
		if (SDL_RenderReadPixels(renderer, nullptr, SDL_PIXELFORMAT_ARGB8888, pixels.data(), w * 4) != 0) pixels.clear();
	}
	for (auto &pixel : pixels) pixel &= 0xffffff;
	presented = std::move(pixels); __real_SDL_RenderPresent(renderer);
}
namespace {
void lost(PictureFilter filter) {
	SdlWindow::usePictureFilter(filter);
	IndexedFrame frame; frame.width = 320; frame.height = 200; frame.pixels.resize(64000);
	for (int i = 0; i < 256; ++i) for (int c = 0; c < 3; ++c) frame.palette[3 * i + c] = std::uint8_t(i * (c + 1));
	for (int i = 0; i < 64000; ++i) frame.pixels[i] = std::uint8_t(i % 320 / 4 + i / 320);
	SdlWindow::FrameUpdateHandler handler;
	handler.cursorImage = [] { IndexedFrame cursor; cursor.width = cursor.height = 2; cursor.pixels.assign(4, 1);
		cursor.palette[3] = 255; cursor.palette[4] = 255; cursor.palette[5] = 255; return cursor; };
	std::vector<Uint32> before; int step = 0, replaced = 0; std::string failure;
	const bool ok = SdlWindow().showInteractive(frame, "Lost renderer", handler, {}, [&]() -> std::optional<IndexedFrame> {
		try {
			SDL_Renderer *renderer = nullptr;
			for (Uint32 id = 1; id < 256 && !renderer; ++id)
				if (auto *window = SDL_GetWindowFromID(id)) renderer = SDL_GetRenderer(window);
			check(renderer, "renderer");
			// No new frame from here on: the window shows again the one it has.
			if (step++ % 2) return {}; // The pass after a reset draws it.
			const auto shown = std::move(presented); presented.clear();
			check(!shown.empty(), "nothing was presented");
			if (step == 1) {
				before = shown;
				check(std::set<Uint32>(shown.begin(), shown.end()).size() > 50, "the known picture is not on screen");
				if (filter == PictureFilter::Off) check(std::count(shown.begin(), shown.end(), 0xffffffu), "the cursor is not on screen");
			} else {
				check(shown == before, "the picture changed with the renderer");
				check(!SDL_RenderIsClipEnabled(renderer), "the renderer was not replaced"); ++replaced;
			}
			const SDL_Rect clip{0, 0, 1, 1}; // A state only a new renderer lacks.
			check(SDL_RenderSetClipRect(renderer, &clip) == 0, "mark the renderer");
			SDL_Event event{};
			event.type = step == 5 ? SDL_QUIT : SDL_RENDER_DEVICE_RESET; // Lost twice.
			check(SDL_PushEvent(&event) == 1, "queue event");
		} catch (const std::exception &error) { failure = error.what(); throw; }
		return {};
	});
	check(failure.empty(), failure.c_str());
	check(ok && replaced == 2, "window ended early");
}
}
int main() {
	SDL_SetMainReady();
	if (SDL_Init(SDL_INIT_VIDEO) != 0) return 77;
	struct Quit { ~Quit() { SDL_Quit(); } } quit;
	bool available = false;
	{
		auto *window = SDL_CreateWindow("probe", 0, 0, 64, 64, SDL_WINDOW_HIDDEN | SDL_WINDOW_OPENGL);
		SDL_SetHint(SDL_HINT_RENDER_DRIVER, "opengl");
		auto *renderer = window ? SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_TARGETTEXTURE) : nullptr;
		SDL_RendererInfo info{};
		available = renderer && SDL_GetRendererInfo(renderer, &info) == 0 && std::string(info.name) == "opengl";
		if (renderer) SDL_DestroyRenderer(renderer);
		if (window) SDL_DestroyWindow(window);
		SDL_ResetHint(SDL_HINT_RENDER_DRIVER);
	}
	if (!available) { std::cout << "No desktop OpenGL renderer\n"; return 77; }
	try {
		for (const auto filter : {PictureFilter::Off, PictureFilter::CrtVga}) lost(filter);
		std::cout << "Lost renderer replaced\n"; return 0;
	} catch (const std::exception &error) { std::cerr << error.what() << '\n'; return 1; }
}
