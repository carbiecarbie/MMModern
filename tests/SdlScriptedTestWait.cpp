#include "SdlScriptedTestWait.h"

#define SDL_MAIN_HANDLED
#include <SDL.h>

extern "C" int __real_SDL_WaitEventTimeout(SDL_Event *, int);
extern "C" int __wrap_SDL_WaitEventTimeout(SDL_Event *event, int timeout) {
	return __real_SDL_WaitEventTimeout(event, sdl_test::scriptedWaitTimeout(timeout));
}
