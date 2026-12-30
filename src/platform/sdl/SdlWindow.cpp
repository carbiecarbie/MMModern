#include "platform/sdl/SdlWindow.h"
#include "core/DiagnosticNotice.h"
#include "compat/scummvm/PictureFilterLabel.h"
#include "platform/sdl/SdlCrtFilter.h"
#include "platform/sdl/SdlAudioDevice.h"
#include "platform/sdl/SdlController.h"
#include "platform/sdl/SdlTouch.h"
#include "platform/sdl/SdlTouchPanel.h"
#include "platform/sdl/SdlTurn.h"
#include "platform/sdl/SdlWindowPlacement.h"
#include "platform/sdl/XeenMainScreenInput.h"
#include "platform/sdl/XeenProgramKeys.h"
#include "platform/sdl/XeenRussianKeys.h"
#include "core/PresentationClock.h"

#define SDL_MAIN_HANDLED
#include <SDL.h>

#include <cstdint>
#include <array>
#include <deque>
#include <algorithm>
#include <exception>
#include <iostream>
#include <optional>
#include <vector>
#include <limits>
#include <memory>
#include <stdexcept>

namespace mmodern {
namespace {

// Maintainer-approved IBM enhanced-keyboard fallback (F3 2Bh): 500 ms,
// then (8 + 3) * 2 / 240 seconds. Independent of host OS repeat settings.
// Internal SDL queue marker: observe a cleared make without delivering its code.
constexpr Uint8 clearedKeyMake=2;
constexpr std::uint64_t navigationRepeatDelay = 500000000;
constexpr std::uint64_t navigationRepeatPeriod = (11000000000ULL + 119) / 120;
// M115 Part B: the right stick moves the pointer by its deflection outside
// the dead zone, up to this many frame pixels per second, and while it does
// the loop wakes at least this often.
constexpr int controllerPointerDeadZone = 8000;
constexpr double controllerPointerSpeed = 200.0;
constexpr int controllerPointerWait = 8;
// M124 Enhanced: a press that moves farther than this many frame pixels is a
// drag; a second press on the same item within this many milliseconds is a
// double click. The dragged name hangs beside the pointer.
constexpr int itemDragDistance = 4;
constexpr std::uint64_t damageDuration = 1000000000;
constexpr std::uint32_t itemDoubleClickTime = 500;
// Rows that one step of the mouse wheel moves a list.
constexpr int wheelRows = 3;
constexpr int itemNameX = 9, itemNameY = 3;
constexpr std::uint64_t hintDelay = 500000000;
// Marks the button release that a lost controller makes for the player: it
// ends a press as ever, but never a drag.
constexpr Uint32 lostClickSource = SDL_TOUCH_MOUSEID - 1;

// Host window presentation shared by the title and gameplay windows.
struct PlacementMemory {
	WindowPlacement placement, saved;
	std::optional<std::filesystem::path> file;
	bool loaded = false, rememberMusic = false;
	std::string soundLabel;
};
PlacementMemory &placementMemory() {
	static PlacementMemory memory;
	return memory;
}
// What the touch panels are drawn from, once the game's files are known.
std::shared_ptr<const TouchArt> &touchArt() {
	static std::shared_ptr<const TouchArt> art;
	return art;
}
void savePlacement() {
	auto &memory = placementMemory();
	if (!memory.file || memory.placement == memory.saved) return;
	if (writeWindowPlacement(*memory.file, memory.placement)) memory.saved = memory.placement;
	else std::cerr << "Cannot save window settings: " << memory.file->u8string() << '\n';
}
// The settings in use, read from the file the first time they are needed.
WindowPlacement &loadedPlacement() {
	auto &memory = placementMemory();
	if (memory.file && !memory.loaded) {
		memory.placement = memory.saved = readWindowPlacement(*memory.file);
		memory.loaded = true;
	}
	return memory.placement;
}
// Fullscreen, maximized and minimized sizes are not the windowed size.
void recordWindowedSize(SDL_Window *window) {
	if (SDL_GetWindowFlags(window) & (SDL_WINDOW_FULLSCREEN | SDL_WINDOW_MAXIMIZED | SDL_WINDOW_MINIMIZED)) return;
	int width = 0, height = 0;
	SDL_GetWindowSize(window, &width, &height);
	if (width > 0 && height > 0) {
		placementMemory().placement.width = width;
		placementMemory().placement.height = height;
	}
}

// A picture drawn over the finished frame, kept to rebuild its texture after a
// renderer reset. Destroyed before the window's renderer.
// The stick's pointer in a window without the game's own cursor: the Linux
// setup screen runs before any game data is known.
OverlayImage stickArrowImage() {
	constexpr const char *rows[]{"#", "##", "#.#", "#..#", "#...#", "#....#", "#.....#", "#..####", "#.#", "##"};
	OverlayImage image{7, int(std::size(rows)), {}};
	for (const std::string_view row : rows)
		for (int x = 0; x < image.width; ++x)
			image.pixels.push_back(x >= int(row.size()) ? 0 : row[x] == '#' ? 0xff000000u : 0xffffffffu);
	return image;
}

class OverlayTexture {
public:
	OverlayTexture() = default;
	OverlayTexture(const OverlayTexture &) = delete;
	OverlayTexture &operator=(const OverlayTexture &) = delete;
	~OverlayTexture() { clear(); }
	void clear() { if (texture_) SDL_DestroyTexture(texture_); texture_ = nullptr; image_ = {}; }
	void set(SDL_Renderer *renderer, OverlayImage image) {
		clear();
		image_ = std::move(image);
		build(renderer);
	}
	// Without its texture until rebuild(); the image stays.
	void release() { if (texture_) SDL_DestroyTexture(texture_); texture_ = nullptr; }
	void rebuild(SDL_Renderer *renderer) {
		release();
		build(renderer);
	}
	SDL_Texture *texture() const { return texture_; }
	int width() const { return image_.width; }
	int height() const { return image_.height; }
private:
	void build(SDL_Renderer *renderer) {
		texture_ = nullptr;
		if (image_.pixels.empty()) return;
		texture_ = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, image_.width, image_.height);
		if (!texture_ || SDL_UpdateTexture(texture_, nullptr, image_.pixels.data(), image_.width * 4) != 0)
			throw std::runtime_error("Cannot create item overlay texture");
		SDL_SetTextureScaleMode(texture_, SDL_ScaleModeNearest);
		SDL_SetTextureBlendMode(texture_, SDL_BLENDMODE_BLEND);
	}
	SDL_Texture *texture_ = nullptr;
	OverlayImage image_;
};

void drawPicture(std::vector<std::uint32_t> &pixels, int width, int height, const EnhancedPicture &picture) {
	for (int y = std::max(0, -picture.y); y < picture.image.height && picture.y + y < height; ++y)
		for (int x = std::max(0, -picture.x); x < picture.image.width && picture.x + x < width; ++x)
			if (const auto color = picture.image.pixels[std::size_t(y) * picture.image.width + x])
				pixels[std::size_t(picture.y + y) * width + picture.x + x] = color;
}

// The frame with the Enhanced interface's controls over it (M124).
bool uploadFrame(SDL_Texture *texture, const IndexedFrame &frame,
		int expectedWidth, int expectedHeight, std::vector<std::uint32_t> &pixels,
		const EnhancedControls *controls = nullptr, const EnhancedButton *pressed = nullptr) {
	if (!frame.isValid() || frame.width != expectedWidth || frame.height != expectedHeight) {
		std::cerr << "Invalid indexed framebuffer or changed dimensions.\n";
		return false;
	}
	pixels.resize(frame.pixels.size());
	for (std::size_t idx = 0; idx < frame.pixels.size(); ++idx) {
		const std::size_t paletteOffset = static_cast<std::size_t>(frame.pixels[idx]) * 3;
		pixels[idx] = 0xff000000U |
			(static_cast<std::uint32_t>(frame.palette[paletteOffset]) << 16) |
			(static_cast<std::uint32_t>(frame.palette[paletteOffset + 1]) << 8) |
			frame.palette[paletteOffset + 2];
	}
	if (controls) for (const auto &picture : controls->pictures) drawPicture(pixels, frame.width, frame.height, picture);
	if (pressed) drawPicture(pixels, frame.width, frame.height, pressed->pressed);
	if (SDL_UpdateTexture(texture, nullptr, pixels.data(),
			frame.width * static_cast<int>(sizeof(std::uint32_t))) != 0) {
		std::cerr << "SDL_UpdateTexture failed: " << SDL_GetError() << '\n';
		return false;
	}
	return true;
}

SDL_Scancode physicalScan(const SDL_KeyboardEvent &key) {
    // A modifier/layout change can change keysym between make and break.
    // Synthetic clients may omit scancode; native SDL always supplies it.
    return key.keysym.scancode>SDL_SCANCODE_UNKNOWN && key.keysym.scancode<SDL_NUM_SCANCODES ?
        key.keysym.scancode:SDL_GetScancodeFromKey(key.keysym.sym);
}
// M110 Part C: the Russian xeen.dat keyboard of the running loop, or null.
const XeenKeyboard *russianKeyboard=nullptr;
// The CD's Shift list: the shifted symbol of a plain code.
unsigned shiftedSymbol(unsigned code,SDL_Keycode symbol) {
    if(code>='0' && code<='9')return unsigned(")!@#$%^&*("[code-'0']);
    switch(symbol) {
    case SDLK_EQUALS:return '+';
    case SDLK_LEFTBRACKET:return '{';case SDLK_RIGHTBRACKET:return '}';
    case SDLK_BACKSLASH:return '|';case SDLK_SEMICOLON:return ':';
    case SDLK_QUOTE:return '"';case SDLK_BACKQUOTE:return '~';
    case SDLK_COMMA:return '<';case SDLK_PERIOD:return '>';
    case SDLK_SLASH:return '?';
    default:return code; // Shift-minus stays minus in the DOS inverse lookup.
    }
}
// DOS Set-1 translation, documented in rules/world-events.md#event-dispatch.
// Translate the plain code before applying Ctrl (which overrides Shift).
// The program's code (zero for none), before InputKey symbols.
unsigned dosCode(const SDL_KeyboardEvent &key) {
    const auto symbol=key.keysym.sym;
    unsigned code=0;
    // Printable Russian keys by position, from the Russian table.
    if(russianKeyboard)if(const auto russian=xeenRussianKeyCode(*russianKeyboard,unsigned(physicalScan(key)),
        key.keysym.mod & KMOD_SHIFT,key.keysym.mod & KMOD_CTRL))return russian;
    if(symbol>=SDLK_a && symbol<=SDLK_z)code='A'+symbol-SDLK_a;
    else if(symbol>=SDLK_0 && symbol<=SDLK_9)code=unsigned(symbol);
    else if(symbol>=SDLK_F1 && symbol<=SDLK_F10)code=0xc9+symbol-SDLK_F1;
    else switch(symbol) {
    case SDLK_ESCAPE:code=27;break;
    case SDLK_RETURN:case SDLK_KP_ENTER:code=13;break;
    case SDLK_TAB:code=9;break;
    case SDLK_BACKSPACE:code=8;break;
    case SDLK_SPACE:code=32;break;
    case SDLK_LEFT:case SDLK_KP_4:code=0xf0;break;
    case SDLK_RIGHT:case SDLK_KP_6:code=0xf1;break;
    case SDLK_UP:case SDLK_KP_8:code=0xf2;break;
    case SDLK_DOWN:case SDLK_KP_2:code=0xf3;break;
    case SDLK_HOME:case SDLK_KP_7:code=0xdc;break;
    case SDLK_END:case SDLK_KP_1:code=0xdd;break;
    case SDLK_PAGEUP:case SDLK_KP_9:code=0xde;break;
    case SDLK_PAGEDOWN:case SDLK_KP_3:code=0xdf;break;
    case SDLK_INSERT:case SDLK_KP_0:code=0xe0;break;
    case SDLK_KP_5:code='5';break;
    case SDLK_CAPSLOCK:code=0xfc;break;
    case SDLK_NUMLOCKCLEAR:code=0xfb;break;
    case SDLK_SCROLLLOCK:code=0xfa;break;
    case SDLK_KP_PLUS:code='+';break;
    case SDLK_KP_MINUS:code='-';break;
    case SDLK_KP_MULTIPLY:code='*';break;
    case SDLK_KP_DIVIDE:code='/';break;
    case SDLK_KP_EQUALS:code='=';break; // Existing host alias; DOS hardware equivalence unknown.
    case SDLK_MINUS:case SDLK_EQUALS:case SDLK_LEFTBRACKET:case SDLK_RIGHTBRACKET:
    case SDLK_BACKSLASH:case SDLK_SEMICOLON:case SDLK_QUOTE:case SDLK_BACKQUOTE:
    case SDLK_COMMA:case SDLK_PERIOD:case SDLK_SLASH:code=unsigned(symbol);break;
    default:return 0; // Includes Delete, keypad decimal, F11/F12 and modifiers.
    }
    if(russianKeyboard) {
        // The Russian Ctrl codes are gone (Ctrl+Left/Right are plain turns);
        // Shift and Ctrl keep these codes, except keypad 5's listed '%'.
        if(!(key.keysym.mod & KMOD_SHIFT) && (key.keysym.mod & KMOD_CTRL) && symbol==SDLK_KP_5)return '%';
        return code;
    }
    if(key.keysym.mod & KMOD_CTRL) {if(code>=0x40)code-=0x40;}
    else if(key.keysym.mod & KMOD_SHIFT)code=shiftedSymbol(code,symbol);
    return code;
}
// The internal key, shared with the controller mapping (XeenProgramKeys.h).
unsigned inputKey(const SDL_KeyboardEvent &key) {return xeenProgramInputKey(dosCode(key));}
// The internal key of a Russian program key in this context's key set.
unsigned contextKey(unsigned code,const InputContext &context) {
    if(!russianKeyboard || !code)return code;
    const auto *set=xeenContextKeySet(context);
    return set?russianKeyboard->key(set,code):code;
}
unsigned inputKey(const SDL_KeyboardEvent &key,const InputContext &context) {return contextKey(inputKey(key),context);}
std::optional<PlayerAction> playerAction(unsigned code, MainScreen screen) {
    if(!code)return {};
    const bool combat=screen==MainScreen::Combat;
    if(code>=InputKey::F1 && code<InputKey::F1+6)return xeenMainScreenMemberKey(code);
    switch(code) {
    case 'w':return WaitAction{};
    case 'b':return screen==MainScreen::Exploration?PlayerAction{BashAction{}}:PlayerAction{BlockAction{}};
    case 'c':return CastSpellAction{};
    case 'r':return combat?PlayerAction{RevisitCompletedAction{}}:PlayerAction{RestAction{}};
    case 's':if(!combat)return ShootAction{};break;
    case 'o':if(combat)return QuickFightOptionsAction{};break;
    case 'f':if(combat)return QuickFightAction{};break;
    case 'a':if(combat)return AttackAction{};break;
    case 'd':if(!combat)return DismissAction{};break;
    case 'u':if(combat || screen==MainScreen::None)return UseItemAction{};break;
    case InputKey::F1+8:return SaveGameAction{};
    case 9:return ControlPanelAction{};
    case 'i':return InfoAction{};case 'q':return QuickReferenceAction{};
    case 'm':return MapAction{};case 'v':if(!combat)return QuestsAction{};break;
    case '=':return ToggleAutomapAction{};
    case 0xb0:return NavigationAction::StrafeLeft;
    case 0xb1:return NavigationAction::StrafeRight;
    case InputKey::Left:return NavigationAction::TurnLeft;
    case InputKey::Right:return NavigationAction::TurnRight;
    case InputKey::Up:return NavigationAction::MoveForward;
    case InputKey::Down:return NavigationAction::MoveBackward;
    case InputKey::Escape:return CancelInteractionAction{};
    case InputKey::Space:if(!combat)return InteractionAction{};break;
    case InputKey::Enter:if(screen==MainScreen::None)return AcknowledgeAction{};break;
    case 'y':if(screen==MainScreen::None)return YesAction{};break;
    case 'n':if(screen==MainScreen::None)return NoAction{};break;
    default:break;
    }
    if(code>='1' && code<='9' && screen!=MainScreen::Exploration)
        return SelectInventorySlotAction{std::size_t(code-'1')};
    return screen==MainScreen::Exploration?std::optional<PlayerAction>{ExplorationKeyAction{code}}:std::nullopt;
}
std::optional<PlayerAction> keyAction(const SDL_KeyboardEvent &key,const InputContext &context) {
    if(russianKeyboard && context.dialog && context.dialog->textEntry) {
        // Russian text comes from key events, never host text input. The
        // shared getString (RU 0x1db72..) types 0x20-0xff and deletes on
        // Backspace and Left; numeric entries take their printable keys.
        const auto raw=dosCode(key);
        if(raw==13 || raw==27 || raw==8)return context.dialog->key(raw==13?InputKey::Enter:raw==27?InputKey::Escape:8);
        if(context.dialog->stringEntry) {
            if(raw==0xf0)return context.dialog->key(8);
            if(raw>=0x20 && raw<=0xff)return TextInputAction{std::string(1,char(raw))};
            return {};
        }
        if(raw>=0x20 && raw<=0x7e)return TextInputAction{std::string(1,char(raw))};
        const auto code=inputKey(key);
        return code?context.dialog->key(code):std::nullopt;
    }
    const auto code=inputKey(key,context);
    if(!code)return {};
    if(!context.dialog)return playerAction(code,context.mainScreen);
    // DOS text readers consume the same FIFO. A key typed before a prompt
    // opens has no SDL_TEXTINPUT packet, so retained Event keys supply text.
    if(context.retainEventKeys && context.dialog->textEntry && code>=32 && code<=126)
        return TextInputAction{std::string(1,char(code))};
    return context.dialog->key(code);
}

std::uint64_t hostNanoseconds() {
    const auto frequency=SDL_GetPerformanceFrequency(),counter=SDL_GetPerformanceCounter();
    if(!frequency)throw std::runtime_error("SDL monotonic clock unavailable");
    const auto seconds=counter/frequency,remainder=counter%frequency;
    return seconds*1000000000+(remainder*1000000000)/frequency;
}
// M129: while an Android application is in the background SDL holds the window
// loop and the sound inside its event pump. The presentation clock then goes on
// from its last reading, so what was running resumes where it was. Main thread.
struct HostClock {std::uint64_t last=0,away=0;} hostClock;
std::function<void(bool)> &backgroundHandler() {static std::function<void(bool)> handler;return handler;}
int SDLCALL watchBackground(void *, SDL_Event *event) {
    const bool returned=event->type==SDL_APP_WILLENTERFOREGROUND;
    if(!returned && event->type!=SDL_APP_DIDENTERBACKGROUND)return 0;
    if(returned && hostClock.last)
        try {hostClock.away=hostNanoseconds()-hostClock.last;} catch(...) {}
    if(backgroundHandler())
        try {backgroundHandler()(!returned);} catch(...) {}
    return 0;
}

bool showLoop(const IndexedFrame &suppliedInitial, const std::string &title,
		const SdlWindow::FrameUpdateHandler &handler,
		const std::function<bool()> &canCancelInteraction = {},
		const SdlWindow::IdleFrameHandler &idle = {},
		const std::function<std::string()> &status = {}) {
	const auto initialBinding = suppliedInitial.presentation();
	const auto &initialFrame = initialBinding ? *initialBinding : suppliedInitial;
	bool success = false;
	struct CloseNotification {
		const SdlWindow::FrameUpdateHandler &handler;
		bool &success;
		~CloseNotification() {
			try { if (!success && handler.failed) handler.failed(); } catch (...) {}
			try { if (handler.closed) handler.closed(); } catch (...) {}
		}
	} close{handler, success};
	// The keyboard of this loop; nested loops restore their caller's.
	struct KeyboardScope {
		const XeenKeyboard *saved=russianKeyboard;
		~KeyboardScope() {russianKeyboard=saved;}
	} keyboardScope;
	russianKeyboard=handler.keyboard.get();
	// M115: the controller's context snapshot of this loop. Until the loop
	// publishes its own, presses translate to nothing; nested loops restore
	// their caller's, and the outermost loop withdraws it.
	struct ControllerScope {
		std::optional<ControllerContext> saved;
		ControllerScope() {
			auto &controller=SdlController::instance();
			if(controller.enabled()) {saved=controller.published();controller.publish(std::nullopt);}
		}
		~ControllerScope() {SdlController::instance().publish(saved);}
	} controllerScope;
	struct TouchScope { // The same, for the fingers.
		SdlTouch::Snapshot saved;
		TouchScope() {
			auto &touch=SdlTouch::instance();
			if(touch.enabled()) {saved=touch.snapshot();touch.publish(std::nullopt);}
		}
		~TouchScope() {if(SdlTouch::instance().enabled())SdlTouch::instance().restore(std::move(saved));}
	} touchScope;
	try {
	if (!initialFrame.isValid()) {
		std::cerr << "Invalid indexed framebuffer.\n";
		return false;
	}

	SDL_SetMainReady();
#ifdef SDL_HINT_WINDOWS_DPI_AWARENESS
	// Windows would otherwise blur-stretch the window on displays scaled above 100%.
	SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");
#endif
	if (SDL_InitSubSystem(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
		std::cerr << "SDL_Init failed: " << SDL_GetError() << '\n';
		return false;
	}

	struct Resources {
		SDL_Window *window = nullptr;
		SDL_Renderer *renderer = nullptr;
		SDL_Texture *texture = nullptr;
        SDL_Texture *target = nullptr;
        SDL_Texture *cursor = nullptr;
        SDL_Texture *label = nullptr;
        int priorCursor=SDL_ENABLE;
        bool systemCursorHidden=false; // Under the stick's arrow.
		~Resources() {
            if(cursor) { SDL_DestroyTexture(cursor); SDL_ShowCursor(priorCursor); }
            else if(systemCursorHidden)SDL_ShowCursor(priorCursor);
            if (label) SDL_DestroyTexture(label);
			if (target) SDL_DestroyTexture(target);
			if (texture) SDL_DestroyTexture(texture);
			if (renderer) SDL_DestroyRenderer(renderer);
			if (window) SDL_DestroyWindow(window);
			SDL_QuitSubSystem(SDL_INIT_VIDEO | SDL_INIT_EVENTS);
		}
	} resources;
	struct ClockWatch {
		ClockWatch() { SDL_AddEventWatch(watchBackground, nullptr); }
		~ClockWatch() { SDL_DelEventWatch(watchBackground, nullptr); }
	} clockWatch;
	SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
	auto &placement = placementMemory();
    placement.soundLabel.clear();
	if (placement.file && !placement.loaded) placement.placement = placement.saved = readWindowPlacement(*placement.file);
	placement.loaded = true;
	// M115: SDL's game controller subsystem only while the option is on.
	SdlController::instance().configure(placement.placement.controller);
	SdlTouch::instance().configure(placement.placement.touch);
	const bool touching = SdlTouch::instance().enabled();
	std::pair<int, int> windowed{initialFrame.width * 3,
        placement.placement.aspect == PictureAspect::FourThree ? initialFrame.width * 9 / 4 : initialFrame.height * 3};
	SDL_Rect usable{};
	if (SDL_GetDisplayUsableBounds(0, &usable) == 0)
		windowed = windowedSize(placement.placement, usable.w, usable.h, initialFrame.width, initialFrame.height);
	SDL_Window *window = resources.window = SDL_CreateWindow(title.c_str(), SDL_WINDOWPOS_CENTERED,
		SDL_WINDOWPOS_CENTERED, windowed.first, windowed.second,
		SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI |
#ifdef __ANDROID__
		SDL_WINDOW_FULLSCREEN_DESKTOP); // Hides the system bars.
#else
		(placement.placement.fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0));
#endif
	if (!window) {
		std::cerr << "SDL_CreateWindow failed: " << SDL_GetError() << '\n';
		return false;
	}
	// Runs before Resources destroys the window.
	struct PlacementRecord {
		SDL_Window *window;
		~PlacementRecord() { try { recordWindowedSize(window); savePlacement(); } catch (...) {} }
	} placementRecord{window};
	const bool corrected = touching || placement.placement.aspect == PictureAspect::FourThree;
	SDL_SetWindowMinimumSize(window, initialFrame.width, corrected ? initialFrame.width * 3 / 4 : initialFrame.height);

    // Prefer SDL's desktop GL renderer for live F11 switching. Honour explicit
    // renderer overrides and keep SDL's normal accelerated/software fallbacks.
    constexpr Uint32 flags = SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC | SDL_RENDERER_TARGETTEXTURE;
    // An old OpenGL driver can give a renderer that cannot draw to a texture,
    // which the 4:3 picture needs: take the next choice instead.
    const auto createRenderer = [&](int index) -> SDL_Renderer * {
        SDL_Renderer *created = SDL_CreateRenderer(window, index, flags);
        if (!created || SDL_RenderTargetSupported(created)) return created;
        SDL_DestroyRenderer(created);
        return nullptr;
    };
    SDL_Renderer *renderer = nullptr;
#ifdef __ANDROID__
    SDL_GLContext rendererContext=nullptr;
#endif
    const auto openRenderer = [&] {
        renderer = resources.renderer = nullptr;
        if (!SDL_GetHint(SDL_HINT_RENDER_DRIVER)) {
            for (int index = 0; index < SDL_GetNumRenderDrivers(); ++index) {
                SDL_RendererInfo driver{};
                if (SDL_GetRenderDriverInfo(index, &driver) == 0 && std::string_view(driver.name) == "opengl") {
                    renderer = createRenderer(index);
                    break;
                }
            }
        }
        if (!renderer) renderer = createRenderer(-1);
        if (!renderer)
            renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
        resources.renderer = renderer;
        if (!renderer) {
            std::cerr << "SDL_CreateRenderer failed: " << SDL_GetError() << '\n';
            return false;
        }
#ifdef __ANDROID__
        rendererContext=SDL_GL_GetCurrentContext();
#endif
        if (!corrected && (SDL_RenderSetLogicalSize(renderer, initialFrame.width, initialFrame.height) != 0 ||
                SDL_RenderSetIntegerScale(renderer, SDL_TRUE) != 0)) {
            std::cerr << "Cannot configure SDL scaling: " << SDL_GetError() << '\n';
            return false;
        }
        return true;
    };
    if (!openRenderer()) return false;

	SDL_Texture *texture = resources.texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
		SDL_TEXTUREACCESS_STREAMING, initialFrame.width, initialFrame.height);
	if (!texture) {
		std::cerr << "SDL_CreateTexture failed: " << SDL_GetError() << '\n';
		return false;
	}

#if SDL_VERSION_ATLEAST(2, 0, 12)
	SDL_SetTextureScaleMode(texture, SDL_ScaleModeNearest);
#endif
	SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_NONE);
    int cursorWidth=0,cursorHeight=0;
    std::vector<std::uint32_t> cursorPixels;
    if(handler.cursorImage) {
        const auto cursor=handler.cursorImage();
        if(!cursor.isValid())throw std::runtime_error("Invalid original cursor");
        cursorWidth=cursor.width;cursorHeight=cursor.height;
        resources.cursor=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STATIC,cursorWidth,cursorHeight);
        if(!resources.cursor)throw std::runtime_error("Cannot create original cursor texture");
        cursorPixels.resize(cursor.pixels.size());
        for(std::size_t i=0;i<cursorPixels.size();++i) {
            const auto c=cursor.pixels[i];cursorPixels[i]=c ? 0xff000000u | (std::uint32_t(cursor.palette[3*c])<<16) | (std::uint32_t(cursor.palette[3*c+1])<<8) | cursor.palette[3*c+2] : 0;
        }
        if(SDL_UpdateTexture(resources.cursor,nullptr,cursorPixels.data(),cursorWidth*4)!=0)throw std::runtime_error("Cannot upload original cursor");
        SDL_SetTextureBlendMode(resources.cursor,SDL_BLENDMODE_BLEND);
        resources.priorCursor=SDL_ShowCursor(SDL_QUERY);SDL_ShowCursor(SDL_DISABLE);
    }
    // M115 Part B: with the controller option on, the pointer the right stick
    // moves, in frame coordinates, while the stick owns it; the mouse takes it
    // back when it moves. It is kept for the process (SdlController), so it
    // keeps its place across windows. Option off: the mouse alone, as before.
    const bool controllerPointer=SdlController::instance().enabled();
    auto &pointer=SdlController::instance().pointer();
    const auto stickPointer=[&] {return controllerPointer && pointer.stick;};
    const auto keptPointer=[&] {
        return std::pair<int,int>{int(std::clamp(pointer.x,0.0,initialFrame.width-1.0)),int(std::clamp(pointer.y,0.0,initialFrame.height-1.0))};
    };
    const auto centerPointer=[&] {
        if(!pointer.known){pointer.x=initialFrame.width/2.0;pointer.y=initialFrame.height/2.0;pointer.known=true;}
    };
    std::optional<std::uint64_t> pointerClock;
    // Where the picture is in the output: one place for drawing and for the pointer.
    const auto pictureAt = [&](int ow, int oh) {
        if (!touching) return pictureRect(ow, oh, initialFrame.width, initialFrame.height,
            corrected ? PictureAspect::FourThree : PictureAspect::Square);
        int ww, wh; SDL_GetWindowSize(window, &ww, &wh);
        double millimeter = 0;
#ifdef __ANDROID__
        float across = 0;
        if (SDL_GetDisplayDPI(0, nullptr, &across, nullptr) == 0) millimeter = across / 25.4;
#endif
        return xeenTouchPlace(SdlTouch::instance().measure({SDL_GetWindowID(window), ww, wh,
            initialFrame.width, initialFrame.height}, ow, oh, millimeter)).picture;
    };
    const auto mappedMouse = [&](int x, int y) -> std::optional<std::pair<int, int>> {
        if (!corrected) return std::pair<int, int>{x, y};
        int ww, wh, ow, oh; SDL_GetWindowSize(window, &ww, &wh);
        if (SDL_GetRendererOutputSize(renderer, &ow, &oh) != 0) return std::nullopt;
        return windowToFrame(x, y, ww, wh, ow, oh, initialFrame.width, initialFrame.height, pictureAt(ow, oh));
    };
    const auto cursorPoint = [&]() -> std::optional<std::pair<int,int>> {
        if (SdlTouch::instance().hidesPointer() || (handler.inputContext && handler.inputContext({}).hideCursor)) return {};
        if (stickPointer()) return keptPointer();
        if (!resources.cursor || SDL_GetMouseFocus() != window) return {};
        int x, y; SDL_GetMouseState(&x, &y);
        if (corrected) return mappedMouse(x, y);
        float lx, ly; SDL_RenderWindowToLogical(renderer, x, y, &lx, &ly);
        if (lx < 0 || ly < 0 || lx >= initialFrame.width || ly >= initialFrame.height) return {};
        return std::pair<int,int>{int(lx), int(ly)};
    };
    OverlayTexture stickArrow;
    if(controllerPointer && !resources.cursor)stickArrow.set(renderer,stickArrowImage());
    int targetOutputWidth=0,targetOutputHeight=0,targetScale=0;
    SDL_RendererInfo rendererInfo{};
    if (SDL_GetRendererInfo(renderer, &rendererInfo) != 0) throw std::runtime_error("Cannot query renderer limits");
    std::vector<std::uint32_t> pixels;
    SdlCrtFilter crt;
    SdlTurn turn;
    PictureFilter fallbackNotice = PictureFilter::Off;
    // After an F11 press, the selected filter's name over the picture for about
    // two seconds (dev-picture-filter). The window draws it after the filter,
    // at frame-pixel size; it never enters the frame. Expiry is decided in
    // present() against the host presentation clock; no wake is added for it.
    PictureFilterLabelImage labelImage;
    std::optional<std::uint64_t> labelUntil;
    constexpr int labelInset = 4;
    constexpr std::uint64_t labelDuration = 2000000000ULL;
    const auto hostNow = [&] {
        return handler.presentationClock ? handler.presentationClock() : SdlWindow::presentationNanoseconds();
    };
    // Without a texture the label is simply not shown.
    const auto createLabelTexture = [&] {
        if (resources.label) { SDL_DestroyTexture(resources.label); resources.label = nullptr; }
        if (labelImage.pixels.empty()) return;
        resources.label = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, labelImage.width, labelImage.height);
        if (!resources.label) return;
        if (SDL_UpdateTexture(resources.label, nullptr, labelImage.pixels.data(), labelImage.width * 4) != 0) {
            SDL_DestroyTexture(resources.label); resources.label = nullptr; return;
        }
        SDL_SetTextureScaleMode(resources.label, SDL_ScaleModeNearest);
        SDL_SetTextureBlendMode(resources.label, SDL_BLENDMODE_BLEND);
    };
    // An interface or turning label is true only of the settings it named: a
    // click on the control panel's line can change them before it expires.
    const auto labelSettings = [&] {
        return std::make_pair(placement.placement.interfaceMode, placement.placement.smoothTurning);
    };
    std::optional<std::pair<InterfaceMode, bool>> labelOf;
    const auto showLabel = [&](const std::string &text, bool ofSettings = false) {
        labelImage=pictureFilterLabelImage(text);
        createLabelTexture();
        labelUntil=PresentationClock::checkedAdd(hostNow(),labelDuration);
        if (ofSettings) labelOf=labelSettings(); else labelOf.reset();
    };
    // A sound device's name waits for the next picture, or for the next label:
    // whichever was asked for last stays.
    const auto takeSoundLabel = [&] {
        if (placement.soundLabel.empty()) return;
        showLabel(placement.soundLabel);
        placement.soundLabel.clear();
    };
    // M124 Enhanced item gestures (dev-enhanced). A left press on a draggable
    // row is held back until its release tells a click from a drop. The drag
    // and the details window are host overlays: the game's frame, passes and
    // input stay as they are.
    struct ItemPress {
        ItemRow row;
        std::uint64_t context;
        bool queued;                 // The row's list queues its presses.
        PlayerAction click;          // What the press sends when it is a click.
        std::optional<std::uint64_t> input;
        IndexedFrame::Presentation frame;
        std::uint32_t time;
        std::pair<int,int> from;
        std::optional<std::pair<int,int>> at;
        bool second=false,moved=false;
        std::optional<DialogHit> target;
        std::optional<ItemDragView> view;
    };
    std::optional<ItemPress> itemPress;
    struct ItemClick {std::uint64_t item;int top;std::uint32_t time;}; // The item, on the row at top.
    std::optional<ItemClick> lastItemClick;
    struct ItemDetails {ItemRow row;ItemDetailsView view;std::optional<DialogHit> portrait;std::optional<unsigned> asked;bool early;};
    std::optional<ItemDetails> itemDetails;
    // The scroll box of a list, held. The list moves in a picture of its own;
    // the release sends where it stopped.
    struct ListDrag {
        ScrollList list;
        std::uint64_t context;
        std::optional<std::uint64_t> input;
        IndexedFrame::Presentation frame;
        int grab;                    // The pointer, below the top of the box.
        std::size_t first;
        std::optional<std::size_t> drawn;
        int x=0,y=0;
    };
    std::optional<ListDrag> listDrag;
    // Wheel steps, down is positive, until the list can take them.
    struct ListWheel {std::uint64_t list;int steps;};
    std::optional<ListWheel> listWheel;
    std::optional<std::uint64_t> wheelList; // The last list that was in sight at a step.
    OverlayTexture itemName,itemLabel,itemWindow,listRows;
    const auto cancelItemPress=[&] {
        itemPress.reset();lastItemClick.reset();itemName.clear();itemLabel.clear();
        listDrag.reset();listRows.clear();
    };
    const auto closeItemDetails=[&] {itemDetails.reset();itemWindow.clear();};
    // M124 Enhanced: the damage numbers on screen, for a second each.
    struct ShownDamage {DamageNumberView view;std::unique_ptr<OverlayTexture> texture;std::uint64_t until=0;};
    std::vector<ShownDamage> shownDamage;
    std::uint64_t damagePlace=0;
    bool sceneDamage=false,portraitDamage=false;
    // M124 Enhanced: the controls in the uploaded picture, the one held down,
    // and the name of the button where the pointer rests.
    std::shared_ptr<const EnhancedControls> controls;
    const EnhancedButton *pressedControl=nullptr;
    bool controlsFailed=false;
    std::optional<MouseHint> hint;
    OverlayTexture hintPicture;
    std::uint64_t hintContext=0;
    MainScreen hintScreen=MainScreen::None; // Combat keeps the context and changes the buttons.
    std::pair<int,int> hintPoint;
    std::optional<std::uint64_t> hintDue; // None once asked, until the pointer moves.
    bool hintPointKnown=false,hintPressed=false; // A press ends it until the pointer moves.
    const auto closeHint=[&] {hint.reset();hintPicture.clear();};
    const auto drawOverlays = [&](PictureRect rect, std::optional<std::pair<int,int>> mouse) {
        const auto draw = [&](SDL_Texture *overlay, int x, int y, int w, int h) {
            const int left = x * rect.width / initialFrame.width;
            const int top = y * rect.height / initialFrame.height;
            SDL_Rect dest{rect.x + left, rect.y + top, (x+w)*rect.width/initialFrame.width - left,
                          (y+h)*rect.height/initialFrame.height - top};
            if (SDL_RenderCopy(renderer, overlay, nullptr, &dest) != 0)
                throw std::runtime_error("Cannot draw picture overlay");
        };
        const auto fill = [&](std::uint32_t color, int x, int y, int w, int h) {
            const int left = x * rect.width / initialFrame.width, top = y * rect.height / initialFrame.height;
            const SDL_Rect dest{rect.x + left, rect.y + top, (x+w)*rect.width/initialFrame.width - left,
                                (y+h)*rect.height/initialFrame.height - top};
            SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(renderer, Uint8(color>>16), Uint8(color>>8), Uint8(color), Uint8(color>>24));
            const int result = SDL_RenderFillRect(renderer, &dest);
            SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
            if (result != 0) throw std::runtime_error("Cannot draw picture overlay");
        };
        const auto outline = [&](std::uint32_t color, const DialogHit &hit) {
            const int x=hit.left-1,y=hit.top-1,w=hit.right-hit.left+2,h=hit.bottom-hit.top+2;
            fill(color,x,y,w,1);fill(color,x,y+h-1,w,1);fill(color,x,y+1,1,h-2);fill(color,x+w-1,y+1,1,h-2);
        };
        // An overlay that cannot be drawn ends, not the game.
        try {
            for (const auto &damage : shownDamage) if (damage.view.portrait ? portraitDamage : sceneDamage)
                draw(damage.texture->texture(), damage.view.x, damage.view.y, damage.texture->width(), damage.texture->height());
        } catch (const std::exception &error) {
            shownDamage.clear();
            std::cerr << "Damage numbers ended: " << error.what() << '\n';
        }
        try {
        if (listDrag && listRows.texture()) draw(listRows.texture(), listDrag->x, listDrag->y, listRows.width(), listRows.height());
        if (itemDetails) {
            if (itemWindow.texture()) draw(itemWindow.texture(), itemDetails->view.x, itemDetails->view.y, itemWindow.width(), itemWindow.height());
            if (itemDetails->portrait) outline(itemDetails->view.mark, *itemDetails->portrait);
        }
        if (itemPress && itemPress->view) {
            const auto &row = itemPress->row;const auto &view = *itemPress->view;
            fill(view.dim, row.nameLeft, row.nameTop, row.nameRight-row.nameLeft, row.bottom-row.nameTop);
            if (itemPress->target) {
                const auto &hit = *itemPress->target;
                outline(view.mark, hit);
                if (itemLabel.texture()) draw(itemLabel.texture(),
                    std::clamp((hit.left+hit.right-itemLabel.width())/2, 2, std::max(2, initialFrame.width-2-itemLabel.width())),
                    hit.top-3-itemLabel.height(), itemLabel.width(), itemLabel.height());
            }
            if (itemPress->at && itemName.texture()) draw(itemName.texture(),
                std::clamp(itemPress->at->first+itemNameX, 0, std::max(0, initialFrame.width-itemName.width())),
                std::clamp(itemPress->at->second+itemNameY, 0, std::max(0, initialFrame.height-itemName.height())),
                itemName.width(), itemName.height());
        }
        } catch (const std::exception &error) {
            cancelItemPress();closeItemDetails();
            std::cerr << "Item gesture ended: " << error.what() << '\n';
        }
        if (hint && hintPicture.texture()) try {
            draw(hintPicture.texture(), hint->picture.x, hint->picture.y, hintPicture.width(), hintPicture.height());
        } catch (const std::exception &error) {
            closeHint();
            std::cerr << "Hint ended: " << error.what() << '\n';
        }
        if (labelUntil && (hostNow() >= *labelUntil || (labelOf && *labelOf != labelSettings()))) labelUntil.reset();
        if (labelUntil && resources.label)
            draw(resources.label, labelInset, labelInset, labelImage.width, labelImage.height);
        if (mouse && resources.cursor) draw(resources.cursor, mouse->first, mouse->second, cursorWidth, cursorHeight);
        else if (mouse && stickArrow.texture()) draw(stickArrow.texture(), mouse->first, mouse->second, stickArrow.width(), stickArrow.height());
    };
    // The frame, or the turn on the way to it, over rect. Each game pixel is
    // scale output pixels wide.
    const auto drawFrame = [&](const SDL_Rect &rect, int scale, bool turning) {
        if (SDL_RenderCopy(renderer, texture, nullptr, &rect) != 0) throw std::runtime_error("Cannot draw picture");
        if (turning && !turn.draw(renderer, rect, scale, hostNow()) && SDL_RenderCopy(renderer, texture, nullptr, &rect) != 0)
            throw std::runtime_error("Cannot draw picture");
    };
    // Beside the picture, what the fingers press.
    SdlTouchPanel touchPanel;
    bool touchPanelFailed = false;
    const auto drawTouchPanel = [&] {
        if (!touching || touchPanelFailed || !touchArt()) return;
        try { touchPanel.draw(renderer, *touchArt(), SdlTouch::instance().view()); }
        catch (const std::exception &error) {
            touchPanelFailed = true;
            std::cerr << "Touch buttons unavailable: " << error.what() << '\n';
        }
    };
    bool turnShown = false; // The last picture was on the way of a turn.
    const auto present = [&] {
        takeSoundLabel();
        if(stickArrow.texture() && resources.systemCursorHidden!=stickPointer()) {
            resources.systemCursorHidden=stickPointer();
            if(resources.systemCursorHidden)resources.priorCursor=SDL_ShowCursor(SDL_QUERY);
            SDL_ShowCursor(resources.systemCursorHidden?SDL_DISABLE:resources.priorCursor);
        }
        const bool turning = turnShown = turn.active(hostNow());
        const int sourceWidth = initialFrame.width, sourceHeight = initialFrame.height;
        const PictureRect logical{0, 0, sourceWidth, sourceHeight};
        int ow, oh;
        if (SDL_GetRendererOutputSize(renderer, &ow, &oh) != 0) throw std::runtime_error("Cannot query renderer output size");
        if (ow <= 0 || oh <= 0) { SDL_RenderPresent(renderer); return; }
        const auto picture = pictureAt(ow, oh);
        const auto mouse = cursorPoint();
        const auto filter = placement.placement.filter;
        const bool active = filter != PictureFilter::Off && crt.error().empty();
        if (active || !corrected) {
            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
            SDL_RenderClear(renderer);
        }
        SDL_Texture *flat = active && turning ? turn.flatten(renderer, texture, hostNow()) : nullptr;
        if (active && crt.draw(renderer, flat ? flat : texture, sourceWidth, sourceHeight, picture, oh, filter)) {
            drawOverlays(corrected ? picture : logical, mouse);
            drawTouchPanel();
            SDL_RenderPresent(renderer);
            return;
        }
        if (filter != PictureFilter::Off && fallbackNotice != filter && !crt.error().empty()) {
            std::cerr << "CRT unavailable: " << crt.error() << ". Showing the unfiltered picture.\n";
            showLabel("CRT unavailable: filter off");
        }
        fallbackNotice = filter;
        if (!corrected) {
            drawFrame({0, 0, sourceWidth, sourceHeight}, picture.width / sourceWidth, turning);
            drawOverlays(logical, mouse);
            SDL_RenderPresent(renderer);
            return;
        }
        const int scale=picturePrescale(picture,sourceWidth,sourceHeight,rendererInfo.max_texture_width,rendererInfo.max_texture_height);
        if(scale<1)throw std::runtime_error("Renderer texture limit is smaller than the frame");
        if(!resources.target || targetOutputWidth!=ow || targetOutputHeight!=oh || targetScale!=scale) {
            if(resources.target)SDL_DestroyTexture(resources.target);
            resources.target=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_TARGET,sourceWidth*scale,sourceHeight*scale);
            if(!resources.target)throw std::runtime_error(std::string("Cannot create picture target: ")+SDL_GetError());
            SDL_SetTextureScaleMode(resources.target, SDL_ScaleModeLinear);
            SDL_SetTextureBlendMode(resources.target, SDL_BLENDMODE_NONE);
            targetOutputWidth=ow;targetOutputHeight=oh;targetScale=scale;
        }
        if(SDL_SetRenderTarget(renderer,resources.target)!=0)throw std::runtime_error("Cannot select picture target");
        SDL_Rect whole{0,0,sourceWidth*targetScale,sourceHeight*targetScale};
        drawFrame(whole, targetScale, turning);
        drawOverlays({0, 0, whole.w, whole.h}, mouse);
        if(SDL_SetRenderTarget(renderer,nullptr)!=0)throw std::runtime_error("Cannot select window target");
        SDL_SetRenderDrawColor(renderer,0,0,0,255);SDL_RenderClear(renderer);
        const SDL_Rect dest{picture.x,picture.y,picture.width,picture.height};
        if(SDL_RenderCopy(renderer,resources.target,nullptr,&dest)!=0)throw std::runtime_error("Cannot draw picture");
        drawTouchPanel();
        SDL_RenderPresent(renderer);
    };
    // Borderless desktop fullscreen keeps the display mode. The active
    // presentation path re-centers the picture and maps the mouse.
    const auto toggleFullscreen=[&] {
        const bool fullscreen=!(SDL_GetWindowFlags(window)&SDL_WINDOW_FULLSCREEN);
        if(fullscreen)recordWindowedSize(window);
        if(SDL_SetWindowFullscreen(window,fullscreen?SDL_WINDOW_FULLSCREEN_DESKTOP:0)!=0) {
            std::cerr<<"Cannot change fullscreen mode: "<<SDL_GetError()<<'\n';return;
        }
        placementMemory().placement.fullscreen=fullscreen;savePlacement();
    };
	if (handler.frameCurrent && !handler.frameCurrent()) throw std::runtime_error("Stale initial frame handoff");
	IndexedFrame::Presentation uploadedFrame, presentedFrame;
	std::optional<std::uint64_t> uploadedInput;
	bool uploaded = false;
	IndexedFrame displayContent;
	const auto accepts = [&](const IndexedFrame::Presentation &frame) {
		return !handler.acceptsFrame || handler.acceptsFrame(frame);
	};
	// All three upload paths use the content and identity supplied together.
	// Stale/wrong-owner frames are ignored without releasing the live boundary.
	const auto upload = [&](const IndexedFrame &supplied) {
		const auto bound = supplied.presentation();
		if (!accepts(bound)) return true;
		const auto &content = bound ? *bound : supplied;
		if (!uploadFrame(texture, content, initialFrame.width, initialFrame.height, pixels, controls.get(), pressedControl)) return false;
		if (uploaded && placement.placement.smoothTurning) turn.show(displayContent, content, hostNow());
		displayContent=content;
		turn.cover(displayContent, pixels);
		uploadedFrame = bound;
		uploaded = true;
		uploadedInput = handler.displayedInput ? handler.displayedInput() : std::nullopt;
		return true;
	};
	success = upload(suppliedInitial);
	bool running = success;
 bool cutsceneQuitPending=false;
    unsigned mouseButtons=0;
    // A finger holds a button of its own: a mouse's left button does not let it go.
    const auto buttonBit = [&](const SDL_MouseButtonEvent &button) -> Uint32 {
        const bool finger=touching && (button.which==SDL_TOUCH_MOUSEID || button.which==SdlTouch::kCanceled);
        return finger?Uint32(1)<<31:Uint32(SDL_BUTTON(button.button));
    };
	if (running && uploaded && accepts(uploadedFrame)) {
		present();
		if (handler.frameCurrent && !handler.frameCurrent()) throw std::runtime_error("Stale initial upload");
		// Sample pending OS input while this handoff is still unacquired. Never
		// pump between successful acquisition and the queue fence below: that
		// would collect and retire a genuinely fresh press under the new frame.
		SDL_PumpEvents();
		if (handler.framePresented) handler.framePresented(uploadedFrame);
		if (handler.completeInputHandoff) handler.completeInputHandoff(uploadedFrame);
		presentedFrame = uploadedFrame;
		uploadedInput = handler.displayedInput ? handler.displayedInput() : std::nullopt;
	}
	std::uint64_t cycle = 0;
	bool spaceDown = false, blockDown = false, revisitDown = false, inspectDown = false;
	std::array<bool,SDL_NUM_SCANCODES> journeyKeys{};
	std::uint32_t readyAt = SDL_GetTicks();
    struct PendingAction { PlayerAction action; std::uint64_t context; bool repeat; std::optional<InputButton> button; int scan=0; std::uint64_t press=0; unsigned mouse=0; std::optional<SDL_KeyboardEvent> key; bool enhanced=false; };
    std::deque<PendingAction> pendingActions;
    struct HeldKey {
        std::optional<PlayerAction> action;
        std::optional<InputButton> button;
        std::uint64_t context=0, press=0;
        SDL_Keycode key=0;
        bool delivered=false;
        std::uint64_t repeatAt=0;
    };
    std::array<HeldKey,SDL_NUM_SCANCODES> heldKeys{};
    std::uint64_t mousePress=0; // Counts the presses of its buttons.
    std::uint64_t touchPress=0; // The one a finger still holds, or zero.
    std::uint64_t pressIdentity=0,lastRepeat=0,heldContext=0;
    Uint16 heldModifiers=0;
    struct StrictMouse {PlayerAction action;std::optional<std::uint64_t> input;IndexedFrame::Presentation frame;std::uint64_t context;bool enhanced=false;std::uint64_t press=0;};
    std::optional<StrictMouse> strictMouse;
    std::optional<InputButton> mouseFeedback;
    bool actionUsed = false;
    const auto contextFor = [&](const IndexedFrame::Presentation &origin) {
        return handler.inputContext ? handler.inputContext(origin) : InputContext{};
    };
    const auto navigationNow = [&] {
        return handler.presentationClock ? handler.presentationClock() : SdlWindow::presentationNanoseconds();
    };
    // M115: publish a context the loop has sampled; never samples one itself.
    const auto enhancedItems = [&](const InputContext &context) {
        return placement.placement.interfaceMode==InterfaceMode::Enhanced && context.dialog && !context.dialog->items.empty();
    };
    const auto publishContext = [&](const InputContext &context) {
        if(touching) {
            int ow,oh;if(SDL_GetRendererOutputSize(renderer,&ow,&oh)==0)pictureAt(ow,oh);
            auto touched=xeenTouchContext(context,handler.keyboard);
            touched.controls=controls;
            touched.buttons&=touchArt() && !touchPanelFailed; // Never a button that is not drawn.
            SdlTouch::instance().publish(std::move(touched));
        }
        if(!SdlController::instance().enabled())return;
        auto published=xeenControllerContext(context,handler.keyboard);
        published.itemRows=enhancedItems(context) && !published.textEntry;
        SdlController::instance().publish(std::move(published));
    };
    auto acquiredContext = contextFor(presentedFrame);
    publishContext(acquiredContext);
    auto keyboardClear=acquiredContext.keyboardClear,mouseClear=acquiredContext.mouseClear;
    const auto clearKeyboard = [&](bool markNativeMakes=true) {
        pendingActions.erase(std::remove_if(pendingActions.begin(),pendingActions.end(),[](const auto &p){return !p.mouse;}),pendingActions.end());
        for(auto &held:heldKeys)if(held.press)held.delivered=true;
        if(!markNativeMakes)return; // NumLock release precedes later native makes.
        // Keep native make/break order for physical state and future repeats.
        // Only the code is cleared; modifiers and host actions remain ordinary.
        SDL_FilterEvents([](void *,SDL_Event *queued) -> int {
            if(queued->type==SDL_KEYDOWN && inputKey(queued->key) &&
                !fullscreenToggleKey(queued->key.keysym.sym,queued->key.keysym.mod))queued->key.repeat=clearedKeyMake;
            return 1;
        },nullptr);
    };
    const auto synchronizeQueue = [&](const InputContext &context) {
        if(mouseClear!=context.mouseClear) {
            mouseClear=context.mouseClear;strictMouse.reset();cancelItemPress();
            pendingActions.erase(std::remove_if(pendingActions.begin(),pendingActions.end(),[](const auto &p){return p.mouse!=0;}),pendingActions.end());
            SDL_FilterEvents([](void *,SDL_Event *queued) -> int {return queued->type!=SDL_MOUSEBUTTONDOWN;},nullptr);
        }
        if(keyboardClear!=context.keyboardClear) {
            keyboardClear=context.keyboardClear;
            clearKeyboard();
        }
        if (!context.acceptsQueuedInput || heldContext!=context.contextId ||
            (!pendingActions.empty() && pendingActions.front().context != context.contextId)) {
            if(context.retainEventKeys) {
                pendingActions.erase(std::remove_if(pendingActions.begin(),pendingActions.end(),[](const auto &p){return !p.key;}),pendingActions.end());
                for(auto &p:pendingActions)p.context=context.contextId;
                // Navigation keeps M63's modal/context fences. Ordinary held keys
                // survive, with their next make translated by the current reader.
                for(auto &held:heldKeys) {
                    if(!held.action || std::holds_alternative<NavigationAction>(*held.action))held={};
                    else held.context=context.contextId;
                }
            } else {pendingActions.clear();heldKeys.fill({});lastRepeat=0;}
        }
        heldContext=context.contextId;
    };
    const auto retireQueuedKeys = [&] {
        // The strict path retains the pre-acquisition timestamp fence.
        if (contextFor(presentedFrame).acceptsQueuedInput || contextFor(presentedFrame).retainEventKeys) return;
        SDL_FilterEvents([](void *context, SDL_Event *queued) -> int {
            if (queued->type == SDL_KEYDOWN)
                queued->key.timestamp = *static_cast<std::uint32_t *>(context) - 1;
            if (queued->type == SDL_MOUSEBUTTONDOWN)
                queued->button.timestamp = *static_cast<std::uint32_t *>(context) - 1;
            if (queued->type == SDL_TEXTINPUT)
                queued->text.timestamp = *static_cast<std::uint32_t *>(context) - 1;
            return 1;
        }, &readyAt);
    };
    retireQueuedKeys();
    std::optional<std::uint64_t> displayedInput = uploaded && accepts(uploadedFrame) && handler.displayedInput ? handler.displayedInput() : std::nullopt;
    const auto inputCurrent = [&](const IndexedFrame::Presentation &origin) {
        return handler.acceptsInputFrame ? handler.acceptsInputFrame(origin) :
            uploaded && uploadedFrame == origin && accepts(origin);
    };
    const auto redrawPicture = [&](const IndexedFrame &frame) {
        if(!uploadFrame(texture,frame,initialFrame.width,initialFrame.height,pixels,controls.get(),pressedControl))return false;
        turn.cover(frame,pixels);
        return true;
    };
    const auto restoreMouseFeedback = [&] {
        if(!mouseFeedback && !pressedControl)return;
        pressedControl=nullptr;
        if(!redrawPicture(displayContent))throw std::runtime_error("Mouse feedback restoration failed");
        present();mouseFeedback.reset();
    };
    const auto askControls = [&](const InputContext &context) -> std::shared_ptr<const EnhancedControls> {
        if(controlsFailed || !handler.enhancedControls || initialFrame.width!=320 || initialFrame.height!=200 ||
            placement.placement.interfaceMode!=InterfaceMode::Enhanced)return {};
        try {return handler.enhancedControls(displayContent,context);}
        catch(const std::exception &error) {
            // Without them the screen is the Original one; the game goes on.
            controlsFailed=true;
            std::cerr<<"Enhanced controls unavailable: "<<error.what()<<'\n';
            return {};
        }
    };
    // These uploads are only for the added controls: one that fails gives them
    // up, and only the Original picture failing too ends the game.
    const auto drawControls = [&] {
        if(redrawPicture(displayContent))return;
        controlsFailed=true;controls.reset();pressedControl=nullptr;
        std::cerr<<"Enhanced controls unavailable: "<<SDL_GetError()<<'\n';
        if(!redrawPicture(displayContent))throw std::runtime_error("Frame upload failed");
    };
    // Before each presentation: the controls of the frame about to be shown.
    const auto refreshControls = [&] {
        auto wanted=askControls(contextFor(presentedFrame));
        if(wanted==controls)return;
        controls=std::move(wanted);pressedControl=nullptr;closeHint();
        if(!mouseFeedback)drawControls();
    };
    const auto pressControl = [&](const EnhancedButton &button) {
        pressedControl=&button;drawControls();
        present();
    };
    const auto refreshHint = [&] {
        const bool wanted=placement.placement.interfaceMode==InterfaceMode::Enhanced && placement.placement.mouseHints &&
            handler.mouseHint && !mouseButtons && !itemPress && !listDrag && !itemDetails;
        const auto point=wanted?cursorPoint():std::nullopt;
        if(!point) {closeHint();hintPointKnown=false;hintDue.reset();return;}
        if(hintPressed) {hintPressed=false;hintPointKnown=true;hintPoint=*point;hintDue.reset();}
        const auto context=contextFor(presentedFrame);
        if(hint && (hintContext!=context.contextId || hintScreen!=context.mainScreen || *point!=hintPoint))closeHint();
        const auto now=hostNow();
        if(!hintPointKnown || *point!=hintPoint) {
            hintPointKnown=true;hintPoint=*point;hintDue=PresentationClock::checkedAdd(now,hintDelay);
        }
        if(hint || !hintDue || now<*hintDue)return;
        hintDue.reset();
        try {
            hint=handler.mouseHint(point->first,point->second,displayContent,context);
            hintContext=context.contextId;hintScreen=context.mainScreen;
            if(hint)hintPicture.set(renderer,std::move(hint->picture.image));
        } catch(const std::exception &error) {
            closeHint();
            std::cerr<<"Hint unavailable: "<<error.what()<<'\n';
        }
    };
    const auto feedback = [&](const InputButton &button,const IndexedFrame::Presentation &origin,bool restore=true) {
        if(handler.drawButton && inputCurrent(origin)) {
            // DOS shows frame | 1 and restores immediately for keyboard input.
            // Mouse feedback retains the native texture until physical release.
            // No gameplay callback, idle update, semantic upload or frame
            // acquisition occurs during this native display effect.
            auto pressed=displayContent;
            handler.drawButton(pressed,button);
            if(!inputCurrent(origin) || (handler.frameCurrent && !handler.frameCurrent()))
                throw std::runtime_error("Stale button feedback origin");
            const auto presentButtonTexture=[&] {
                present();
            };
            const auto presentButton=[&](const IndexedFrame &frame) {
                if(!redrawPicture(frame))
                    throw std::runtime_error("Button feedback upload failed");
                presentButtonTexture();
            };
            presentButton(pressed);
            // Keyboard feedback has no explicit dwell (DAT 0x0e1ca..0x0e2b1).
            // Mouse release is handled below before entering gameplay.
            if(restore)presentButton(displayContent);else mouseFeedback=button;
            if(!inputCurrent(origin) || (handler.frameCurrent && !handler.frameCurrent()))
                throw std::runtime_error("Stale button feedback restoration");
        }
    };
    const auto deliver = [&](const PlayerAction &action, const std::optional<std::uint64_t> &input,
            const IndexedFrame::Presentation &origin,const std::optional<InputButton> &button=std::nullopt) {
        try {
            actionUsed = true;
            if(button) feedback(*button,origin);
            const auto nextFrame = input && handler.withPresentedInput ?
                handler.withPresentedInput(action,*input,origin) :
                input && handler.withDisplayedInput ? handler.withDisplayedInput(action,*input) : handler(action);
            SdlController::instance().delivered(action); // M115 Part B text entry.
            const auto delivered=contextFor(presentedFrame);
            publishContext(delivered);
            synchronizeQueue(delivered);
            if (handler.frameCurrent && !handler.frameCurrent()) throw std::runtime_error("Stale gameplay frame handoff");
            if (nextFrame && !upload(*nextFrame)) { success = false; running = false; }
        } catch (const std::exception &error) {
            std::cerr << "Scene update failed: " << error.what() << '\n';
            success = false; running = false;
        }
    };
    // Asks the dialog's owner for the details window of the item as the member
    // at that portrait would use it (none: the list's own member). Read-only.
    const auto openItemDetails = [&](const ItemRow &row,const DialogInput &dialog,std::optional<unsigned> portrait) {
        try {
            auto view=handler.itemDetails(row.item,portrait);
            if(!view) {closeItemDetails();return;}
            std::optional<DialogHit> marked;
            if(view->portrait)for(const auto &hit:dialog.hits)if(hit.key==InputKey::F1+*view->portrait)marked=hit;
            itemWindow.set(renderer,std::move(view->window));view->window={};
            itemDetails=ItemDetails{row,std::move(*view),marked,portrait,!pendingActions.empty()};
        } catch(const std::exception &error) {
            closeItemDetails();
            std::cerr<<"Item details unavailable: "<<error.what()<<'\n';
        }
    };
    // The details window takes every key and click; true when it did.
    const auto itemDetailsInput = [&](const SDL_Event &event,const InputContext &context) {
        if(event.type==SDL_TEXTINPUT)return true;
        if(event.type==SDL_MOUSEBUTTONDOWN) {
            mouseButtons|=buttonBit(event.button);
            const auto point=mappedMouse(event.button.x,event.button.y);
            const auto *portrait=event.button.button==SDL_BUTTON_LEFT && point && context.dialog ?
                context.dialog->portraitAt(point->first,point->second) : nullptr;
            if(portrait)openItemDetails(itemDetails->row,*context.dialog,portrait->key-InputKey::F1);
            else closeItemDetails();
            return true;
        }
        if(event.type!=SDL_KEYDOWN)return false;
        switch(event.key.keysym.sym) {
        case SDLK_LCTRL: case SDLK_RCTRL: case SDLK_LALT: case SDLK_RALT:
        case SDLK_LSHIFT: case SDLK_RSHIFT: case SDLK_LGUI: case SDLK_RGUI: return false;
        default: break;
        }
        if(event.key.repeat)return true;
        const auto key=event.key.keysym.sym;
        if(key==SDLK_ESCAPE)closeItemDetails();
        else if(key>=SDLK_F1 && key<=SDLK_F6 && context.dialog) {
            const unsigned member=unsigned(key-SDLK_F1);
            for(const auto &hit:context.dialog->hits)if(hit.key==InputKey::F1+member) {
                openItemDetails(itemDetails->row,*context.dialog,member);break;
            }
        }
        return true;
    };
    const auto moveItemPress = [&](std::optional<std::pair<int,int>> point) {
        if(point && (point->first<0 || point->second<0 || point->first>=initialFrame.width || point->second>=initialFrame.height))point.reset();
        itemPress->at=point;
        if(!point || std::abs(point->first-itemPress->from.first)>itemDragDistance ||
            std::abs(point->second-itemPress->from.second)>itemDragDistance)itemPress->moved=true;
    };
    // The held press ends: a click as today, a double click, a drop on a
    // portrait, or nothing. The list must still show that item.
    const auto releaseItemPress = [&](std::optional<std::pair<int,int>> point) {
        moveItemPress(point);
        const auto press=std::move(*itemPress);const auto previous=lastItemClick;
        cancelItemPress();
        const auto context=contextFor(presentedFrame);
        if(!context.dialog || context.contextId!=press.context || !context.dialog->item(press.row.item))return;
        PlayerAction action=press.click;
        if(press.moved) {
            const auto *portrait=press.at?context.dialog->portraitAt(press.at->first,press.at->second):nullptr;
            if(!portrait)return;
            action=ItemGestureAction{ItemGestureAction::Kind::Drop,press.row.item,portrait->key-InputKey::F1};
        } else if(press.second && previous)action=ItemGestureAction{ItemGestureAction::Kind::DoubleClick,press.row.item,{}};
        else lastItemClick=ItemClick{press.row.item,press.row.top,press.time};
        if(press.queued)pendingActions.push_back({action,context.contextId,false,{},0,0,SDL_BUTTON_LMASK});
        else strictMouse=StrictMouse{action,press.input,press.frame,press.context};
    };
    // Before each presentation: what the drag shows for the portrait under the
    // pointer, and whether the list below the details still has the item.
    const auto refreshItemViews = [&] {
        if(!itemPress && !itemDetails)return;
        const auto context=contextFor(presentedFrame);
        if(itemDetails && (!context.dialog || !context.dialog->item(itemDetails->row.item)))closeItemDetails();
        // Input queued before the window opened may still change the equipment.
        if(itemDetails && itemDetails->early) {
            const auto shown=*itemDetails;openItemDetails(shown.row,*context.dialog,shown.asked);
        }
        if(!itemPress)return;
        if(!context.dialog || context.contextId!=itemPress->context || !context.dialog->item(itemPress->row.item)) {cancelItemPress();return;}
        if(!itemPress->moved || !handler.itemDrag)return;
        const auto *portrait=itemPress->at?context.dialog->portraitAt(itemPress->at->first,itemPress->at->second):nullptr;
        const auto shown=itemPress->target?itemPress->target->key:0u,wanted=portrait?portrait->key:0u;
        if(itemPress->view && shown==wanted)return;
        itemPress->target=portrait?std::optional<DialogHit>{*portrait}:std::nullopt;
        try {
            auto view=handler.itemDrag(itemPress->row.item,portrait?std::optional<unsigned>{portrait->key-InputKey::F1}:std::nullopt);
            if(!view){cancelItemPress();return;}
            itemName.set(renderer,std::move(view->name));itemLabel.set(renderer,std::move(view->label));
            itemPress->view=std::move(view);
        } catch(const std::exception &error) {
            cancelItemPress();
            std::cerr<<"Item drag unavailable: "<<error.what()<<'\n';
        }
    };
    const auto moveListDrag = [&](std::optional<std::pair<int,int>> point) {
        if(!point)return;
        // Page Down can leave the list past the last row the box has a place
        // for: a box that did not move leaves the list where it is.
        const auto &list=listDrag->list;const int top=point->second-listDrag->grab;
        listDrag->first=top==list.boxTop(list.first)?list.first:list.rowAt(top);
    };
    const auto releaseListDrag = [&](std::optional<std::pair<int,int>> point) {
        moveListDrag(point);
        const auto drag=*listDrag;cancelItemPress();
        const auto context=contextFor(presentedFrame);
        if(context.dialog && context.contextId==drag.context && context.dialog->list && context.dialog->list->id==drag.list.id && drag.first!=drag.list.first)
            strictMouse=StrictMouse{ListScrollAction{drag.list.id,drag.first},drag.input,drag.frame,drag.context};
    };
    const auto refreshListDrag = [&] {
        if(!listDrag)return;
        const auto context=contextFor(presentedFrame);
        if(!context.dialog || context.contextId!=listDrag->context || !context.dialog->list || context.dialog->list->id!=listDrag->list.id) {cancelItemPress();return;}
        if(listDrag->drawn==listDrag->first)return;
        try {
            auto rows=handler.listPicture(listDrag->list.id,listDrag->first,displayContent);
            if(!rows) {cancelItemPress();return;}
            listRows.set(renderer,std::move(rows->image));
            listDrag->x=rows->x;listDrag->y=rows->y;listDrag->drawn=listDrag->first;
        } catch(const std::exception &error) {
            cancelItemPress();
            std::cerr<<"List scroll unavailable: "<<error.what()<<'\n';
        }
    };
    // All the steps so far make one action, once the list would take a key.
    const auto sendListWheel = [&] {
        if(!listWheel || mouseButtons || actionUsed || strictMouse || !pendingActions.empty())return;
        const auto context=contextFor(presentedFrame);
        const auto *list=context.dialog && context.dialog->list?&*context.dialog->list:nullptr;
        if(!list || list->id!=listWheel->list) {
            if(context.readyForAction)listWheel.reset(); // The list closed.
            return;
        }
        if(!context.readyForAction || !inputCurrent(presentedFrame))return;
        const int steps=listWheel->steps;listWheel.reset();
        const auto wanted=std::clamp<std::int64_t>(std::int64_t(list->first)+std::int64_t(steps)*wheelRows,0,std::int64_t(list->last()));
        // Page Down can already be past the last place: down never goes up.
        if(steps>0?std::size_t(wanted)>list->first:std::size_t(wanted)<list->first)deliver(ListScrollAction{list->id,std::size_t(wanted)},displayedInput,presentedFrame);
    };
    const auto refreshDamage = [&] {
        if(!handler.damageNumbers)return;
        try {
            const bool wanted=placement.placement.interfaceMode==InterfaceMode::Enhanced && placement.placement.damageNumbers;
            auto views=handler.damageNumbers(wanted);
            if(!wanted) {shownDamage.clear();return;}
            const auto now=handler.presentationClock?handler.presentationClock():SdlWindow::presentationNanoseconds();
            const bool moved=views.place!=damagePlace;damagePlace=views.place;
            shownDamage.erase(std::remove_if(shownDamage.begin(),shownDamage.end(),[&](const auto &damage) {
                return (damage.until && now>=damage.until) || (moved && !damage.view.portrait);
            }),shownDamage.end());
            for(auto &view:views.added) {
                shownDamage.erase(std::remove_if(shownDamage.begin(),shownDamage.end(),
                    [&](const auto &damage){return damage.view.victim==view.victim;}),shownDamage.end());
                auto texture=std::make_unique<OverlayTexture>();texture->set(renderer,std::move(view.image));
                // Above the numbers of the monsters beside it, while there is room.
                if(!view.portrait)for(int y=view.y;y>=8;) {
                    const auto hit=std::find_if(shownDamage.begin(),shownDamage.end(),[&](const auto &damage) {
                        return !damage.view.portrait && damage.view.x<view.x+texture->width() && view.x<damage.view.x+damage.texture->width() &&
                            damage.view.y<y+texture->height() && y<damage.view.y+damage.texture->height();
                    });
                    if(hit==shownDamage.end()) {view.y=y;break;}
                    y=hit->view.y-texture->height();
                }
                shownDamage.push_back({std::move(view),std::move(texture)});
            }
            shownDamage.erase(std::remove_if(shownDamage.begin(),shownDamage.end(),[&](auto &damage) {
                if(!damage.view.portrait)return false;
                for(const auto &portrait:views.portraits)if(portrait.victim==damage.view.victim) {
                    damage.view.x=portrait.middle-damage.texture->width()/2;damage.view.y=portrait.top;return false;
                }
                return true;
            }),shownDamage.end());
            if(shownDamage.empty())return;
            // They never cover a window the player is reading or choosing from.
            const auto context=contextFor(presentedFrame);
            const bool waits=context.dialog && context.dialog->waits();
            sceneDamage=!context.hideCursor && (!waits || views.sceneClear);
            portraitDamage=!context.hideCursor && (!waits || views.portraitsClear);
            // The second starts when the player can see the number.
            for(auto &damage:shownDamage)if(!damage.until && (damage.view.portrait?portraitDamage:sceneDamage))
                damage.until=PresentationClock::checkedAdd(now,damageDuration);
        } catch(const std::exception &error) {
            shownDamage.clear();
            std::cerr<<"Damage numbers unavailable: "<<error.what()<<'\n';
        }
    };
    // What the player must read or answer is never shown over a moving view.
    const auto refreshTurn = [&] {
        if(!turn.active(hostNow()))return;
        const auto context=contextFor(presentedFrame);
        if(context.dialog && context.dialog->waits())turn.end();
    };
    const auto dispatchEvent = [&](const SDL_Event &event, const std::optional<std::uint64_t> &batchInput,
            const IndexedFrame::Presentation &batchFrame, const InputContext &batchContext) {
        if(event.type==SDL_RENDER_TARGETS_RESET || event.type==SDL_RENDER_DEVICE_RESET) {
#ifdef __ANDROID__
            // After a loss SDL makes this one in place of the lost one, for nobody to use.
            // Asked first: letting go of any texture may bring the old one back.
            auto *spare=SDL_GL_GetCurrentContext();
            if(spare==rendererContext)spare=nullptr;
#endif
            if(resources.target) { SDL_DestroyTexture(resources.target); resources.target=nullptr; }
            turn.end();
            touchPanel.release();
            if(event.type==SDL_RENDER_DEVICE_RESET) {
                // Every texture goes before the renderer that may go with them.
                crt.reset();
                fallbackNotice = PictureFilter::Off;
                shownDamage.clear();closeHint();
                for(auto *overlay:{&stickArrow,&itemName,&itemLabel,&itemWindow,&listRows})overlay->release();
                SDL_DestroyTexture(texture);
                texture = resources.texture = nullptr;
                if(resources.label) { SDL_DestroyTexture(resources.label); resources.label=nullptr; }
                const bool ownCursor=resources.cursor!=nullptr;
                if(ownCursor) { SDL_DestroyTexture(resources.cursor); resources.cursor=nullptr; }
                // M129: Android reports this way a lost OpenGL context, and the
                // renderer's own programs were in it. Direct3D restores its own.
                if(std::string_view(rendererInfo.name).substr(0,6)=="opengl") {
                    SDL_DestroyRenderer(renderer);
#ifdef __ANDROID__
                    if(spare)SDL_GL_DeleteContext(spare);
#endif
                    if(!openRenderer() || SDL_GetRendererInfo(renderer,&rendererInfo)!=0)
                        throw std::runtime_error("Cannot replace the renderer after its context was lost");
                }
                texture = resources.texture = SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ARGB8888,
                    SDL_TEXTUREACCESS_STREAMING,initialFrame.width,initialFrame.height);
                if(!texture || SDL_UpdateTexture(texture,nullptr,pixels.data(),initialFrame.width*4)!=0)
                    throw std::runtime_error("Cannot restore frame after renderer reset");
                SDL_SetTextureScaleMode(texture,SDL_ScaleModeNearest);
                SDL_SetTextureBlendMode(texture,SDL_BLENDMODE_NONE);
                if(ownCursor) {
                    resources.cursor=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STATIC,cursorWidth,cursorHeight);
                    if(!resources.cursor || SDL_UpdateTexture(resources.cursor,nullptr,cursorPixels.data(),cursorWidth*4)!=0)
                        throw std::runtime_error("Cannot restore cursor after renderer reset");
                    SDL_SetTextureBlendMode(resources.cursor,SDL_BLENDMODE_BLEND);
                }
                createLabelTexture();
                stickArrow.rebuild(renderer);
                try {itemName.rebuild(renderer);itemLabel.rebuild(renderer);itemWindow.rebuild(renderer);listRows.rebuild(renderer);}
                catch(const std::exception &error) {
                    cancelItemPress();closeItemDetails();
                    std::cerr<<"Item gesture ended: "<<error.what()<<'\n';
                }
            }
            return;
        }
        if(handler.ignoreMouse && (event.type==SDL_MOUSEBUTTONDOWN || event.type==SDL_MOUSEBUTTONUP)) {
            // M124 Enhanced: a click in a page is the key it takes now, sent as
            // that key is. The page still knows nothing of the mouse.
            if(event.type==SDL_MOUSEBUTTONUP || (event.button.button!=SDL_BUTTON_LEFT && event.button.button!=SDL_BUTTON_RIGHT))return;
            const auto context=contextFor(batchFrame);
            const auto page=askControls(context);
            if(!page || !page->elsewhere || !context.readyForAction || !inputCurrent(batchFrame) || context.contextId!=batchContext.contextId ||
                static_cast<std::int32_t>(event.button.timestamp-readyAt)<0)return;
            if(!context.acceptsQueuedInput)deliver(*page->elsewhere,batchInput,batchFrame);
            else if(pendingActions.size()<5)pendingActions.push_back({*page->elsewhere,context.contextId,false,{},0,0,0,{},true});
            return;
        }
        if(event.type==SDL_AUDIODEVICEREMOVED && !event.adevice.iscapture) {
            SdlAudioDevice::removed(event.adevice.which);return;
        }
        // M115: controller hot-plug; its presses arrive as ordinary key events.
        if((event.type==SDL_CONTROLLERDEVICEADDED || event.type==SDL_CONTROLLERDEVICEREMOVED) && SdlController::instance().enabled()) {
            SdlController::instance().deviceEvent(event);return;
        }
        // Host window control, as in DOSBox: the game never receives Alt+Enter,
        // including its repeats; a plain Enter is unaffected.
        if(event.type==SDL_KEYDOWN && fullscreenToggleKey(event.key.keysym.sym,event.key.keysym.mod)) {
            if(!event.key.repeat)toggleFullscreen();
            return;
        }
        // M124 opt-in Enhanced interface (approved deviation dev-enhanced):
        // Shift+F11 switches it and makes no gameplay pass; the player entry
        // saves it. An unfinished item gesture ends with the switch.
        if(event.type==SDL_KEYDOWN && interfaceKey(event.key.keysym.sym,event.key.keysym.mod)) {
            if(!event.key.repeat) {
                auto &mode=placementMemory().placement.interfaceMode;
                mode=mode==InterfaceMode::Enhanced?InterfaceMode::Original:InterfaceMode::Enhanced;savePlacement();
                listWheel.reset();cancelItemPress();closeItemDetails();shownDamage.clear();closeHint();
                // What only Enhanced takes and still waits to be sent, held
                // down or not, does not cross the switch.
                const auto enhanced=[](const auto &waiting) {
                    return waiting.enhanced || std::holds_alternative<ItemGestureAction>(waiting.action) ||
                        std::holds_alternative<ListScrollAction>(waiting.action) || std::holds_alternative<RepeatSpellAction>(waiting.action);
                };
                if(strictMouse && enhanced(*strictMouse))strictMouse.reset();
                pendingActions.erase(std::remove_if(pendingActions.begin(),pendingActions.end(),enhanced),pendingActions.end());
                showLabel("Interface: "+std::string(interfaceLabel(mode)),true);
                publishContext(contextFor(presentedFrame));
            }
            return;
        }
        if(event.type==SDL_KEYDOWN && event.key.keysym.sym==SDLK_F11 && (event.key.keysym.mod & KMOD_CTRL)) {
            if(!event.key.repeat && handler.cycleSound){handler.cycleSound();takeSoundLabel();}
            return;
        }
        // M127 opt-in smooth turning (approved deviation dev-smooth-turning):
        // Alt+F11 switches it and makes no gameplay pass; the player entry saves it.
        if(event.type==SDL_KEYDOWN && smoothTurningKey(event.key.keysym.sym,event.key.keysym.mod)) {
            if(!event.key.repeat) {
                auto &smooth=placementMemory().placement.smoothTurning;
                smooth=!smooth;savePlacement();
                if(!smooth)turn.end();
                showLabel(std::string("Turning: ")+(smooth?"Smooth":"Original"),true);
            }
            return;
        }
        // M116 opt-in picture filter (approved deviation dev-picture-filter):
        // F11 selects the next filter and makes no gameplay pass; the player
        // entry saves it. The game never receives it, including its repeats.
        if(event.type==SDL_KEYDOWN && pictureFilterKey(event.key.keysym.sym)) {
            if(!event.key.repeat) {
                auto &memory=placementMemory();
                memory.placement.filter=nextPictureFilter(memory.placement.filter);savePlacement();
                showLabel("Filter: "+std::string(pictureFilterLabel(memory.placement.filter)));
            }
            return;
        }
        // XEEN.EXE 0x11ab9..0x11af8; not the DAT's title/gameplay input.
        if(handler.cutsceneControlQuit && event.type==SDL_KEYDOWN && event.key.keysym.sym==SDLK_q && (event.key.keysym.mod & KMOD_CTRL)) {
            pendingActions.clear();cutsceneQuitPending=true;
            if(!handler.cutsceneControlQuitReady || handler.cutsceneControlQuitReady())running=false;
            return;
        }
        if(event.type==SDL_WINDOWEVENT && event.window.event==SDL_WINDOWEVENT_SIZE_CHANGED)recordWindowedSize(window);
        if(event.type==SDL_MOUSEMOTION && !(touching && event.motion.which==SDL_TOUCH_MOUSEID)) {
            if(controllerPointer)pointer.stick=false; // The mouse takes the pointer back.
            SdlTouch::instance().pointerMoved();
        }
        if(handler.finished && handler.finished())return;
        if(itemPress && event.type==SDL_MOUSEMOTION)moveItemPress(mappedMouse(event.motion.x,event.motion.y));
        if(listDrag && event.type==SDL_MOUSEMOTION)moveListDrag(mappedMouse(event.motion.x,event.motion.y));
        if((itemPress || listDrag) && event.type==SDL_KEYDOWN && event.key.keysym.sym==SDLK_ESCAPE) {
            if(!event.key.repeat)cancelItemPress();
            return;
        }
        if(event.type==SDL_KEYDOWN)lastItemClick.reset();
        if(event.type==SDL_KEYDOWN || event.type==SDL_MOUSEBUTTONDOWN) {closeHint();hintPressed=true;}
        if(itemDetails && itemDetailsInput(event,contextFor(batchFrame)))return;
        // M124 Enhanced: the wheel moves a long list; elsewhere it does nothing.
        if(event.type==SDL_MOUSEWHEEL) {
            if(itemDetails || listDrag || placement.placement.interfaceMode!=InterfaceMode::Enhanced ||
                !batchContext.dialog || !batchContext.dialog->list || !batchContext.dialog->list->scrolls())return;
            // A list that is not on screen yet, after another member's key for
            // instance, takes no step; the one that is may be moving already.
            const auto list=batchContext.dialog->list->id;
            if(batchContext.readyForAction && inputCurrent(batchFrame))wheelList=list;
            else if(wheelList!=list)return;
            lastItemClick.reset(); // The rows move away from the click.
            const int steps=event.wheel.direction==SDL_MOUSEWHEEL_FLIPPED?event.wheel.y:-event.wheel.y;
            if(!listWheel || listWheel->list!=list)listWheel=ListWheel{list,0};
            listWheel->steps=std::clamp(listWheel->steps+std::clamp(steps,-100,100),-100,100);
            return;
        }
        if (event.type == SDL_QUIT) {
            pendingActions.clear(); running = false;
        } else if (event.type == SDL_APP_DIDENTERBACKGROUND ||
                (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_FOCUS_LOST)) {
            journeyKeys.fill(false);heldKeys.fill({});
            heldModifiers=0;
            spaceDown = blockDown = revisitDown = inspectDown = false;
            mouseButtons=0;strictMouse.reset();listWheel.reset();cancelItemPress();restoreMouseFeedback();
            pendingActions.clear();
            if(!touching)SdlController::instance().releaseAll(); // Else as the event came (SdlTouch).
        } else if(event.type==SDL_MOUSEBUTTONUP) {
            mouseButtons&=~buttonBit(event.button);
            if(!mouseButtons)restoreMouseFeedback();
            if(event.button.which==SdlTouch::kCanceled) {
                // The finger was taken away: what its own press left waiting goes too.
                // A later press has already given a drag up.
                if(!touchPress)return;
                if(mousePress==touchPress)cancelItemPress();
                if(strictMouse && strictMouse->press==touchPress)strictMouse.reset();
                pendingActions.erase(std::remove_if(pendingActions.begin(),pendingActions.end(),
                    [&](const auto &p){return p.mouse && p.press==touchPress;}),pendingActions.end());
                touchPress=0;
                return;
            }
            if(event.button.which==SDL_TOUCH_MOUSEID)touchPress=0;
            if(itemPress && event.button.button==SDL_BUTTON_LEFT) {
                if(event.button.which==lostClickSource)cancelItemPress();
                else releaseItemPress(mappedMouse(event.button.x,event.button.y));
            } else if(listDrag && event.button.button==SDL_BUTTON_LEFT) {
                if(event.button.which==lostClickSource)cancelItemPress();
                else releaseListDrag(mappedMouse(event.button.x,event.button.y));
            }
        } else if (event.type == SDL_KEYUP) {
            if(event.key.keysym.sym==SDLK_NUMLOCKCLEAR) {
                clearKeyboard(false);
            }
            const auto scan = physicalScan(event.key);
            if (scan > SDL_SCANCODE_UNKNOWN && scan < SDL_NUM_SCANCODES) {
                journeyKeys[scan] = false;heldKeys[scan]={};
            }
            if(event.key.keysym.sym==SDLK_LCTRL || event.key.keysym.sym==SDLK_RCTRL ||
                event.key.keysym.sym==SDLK_LSHIFT || event.key.keysym.sym==SDLK_RSHIFT ||
                event.key.keysym.sym==SDLK_LALT || event.key.keysym.sym==SDLK_RALT) {
                heldModifiers=event.key.keysym.mod;
                const auto released=event.key.keysym.sym;
                heldModifiers&=~(released==SDLK_LCTRL?KMOD_LCTRL:released==SDLK_RCTRL?KMOD_RCTRL:
                    released==SDLK_LSHIFT?KMOD_LSHIFT:released==SDLK_RSHIFT?KMOD_RSHIFT:
                    released==SDLK_LALT?KMOD_LALT:KMOD_RALT);
                const auto context=contextFor(batchFrame);
                for(auto &held:heldKeys)if(held.press) {
                    SDL_KeyboardEvent key{};key.keysym.sym=held.key;key.keysym.mod=heldModifiers;
                    auto resolved=keyAction(key,context);
                    if(!resolved && context.retainEventKeys && inputKey(key))resolved=ExplorationKeyAction{inputKey(key)};
                    held.action=resolved;
                    held.button=xeenMainScreenKeyButton(held.action,inputKey(key,context),context.mainScreen);
                }
            }
            if (event.key.keysym.sym == SDLK_SPACE) spaceDown = false;
            if (event.key.keysym.sym == SDLK_b) blockDown = false;
            if (event.key.keysym.sym == SDLK_r) revisitDown = false;
            if (event.key.keysym.sym == SDLK_i) inspectDown = false;
        } else if(event.type==SDL_TEXTINPUT) {
            const auto context=contextFor(batchFrame);
            // Russian text comes from key events (keyAction).
            if(!russianKeyboard && context.dialog && context.dialog->textEntry && !context.retainEventKeys && context.readyForAction && inputCurrent(batchFrame) &&
                context.contextId==batchContext.contextId && static_cast<std::int32_t>(event.text.timestamp-readyAt)>=0)
                deliver(TextInputAction{event.text.text},batchInput,batchFrame,{});
        } else if (event.type == SDL_KEYDOWN || event.type == SDL_MOUSEBUTTONDOWN) {
            const bool mouse = event.type == SDL_MOUSEBUTTONDOWN;
            const auto context = contextFor(batchFrame);
            synchronizeQueue(context);
            if(mouse) {
                mouseButtons|=buttonBit(event.button);++mousePress;
                if(event.button.which==SDL_TOUCH_MOUSEID)touchPress=mousePress;
            }
            // The CD mouse callback stores coordinates only for either button.
            if(mouse && (itemPress || listDrag)) {cancelItemPress();return;} // A second button gives the drag up.
            // The second click of a double click on an item replaces the first,
            // still waiting here to be sent (M124).
            if(mouse && strictMouse && !(lastItemClick && event.button.button==SDL_BUTTON_LEFT))return;
            if(!mouse) switch(event.key.keysym.sym) {
            case SDLK_LCTRL: case SDLK_RCTRL: case SDLK_LALT: case SDLK_RALT:
            case SDLK_LSHIFT: case SDLK_RSHIFT: case SDLK_LGUI: case SDLK_RGUI:
                heldModifiers=event.key.keysym.mod;
                if(event.key.keysym.sym==SDLK_LCTRL || event.key.keysym.sym==SDLK_RCTRL)heldModifiers|=event.key.keysym.sym==SDLK_LCTRL?KMOD_LCTRL:KMOD_RCTRL;
                for(auto &held:heldKeys)if(held.press) {
                    SDL_KeyboardEvent key{};key.keysym.sym=held.key;key.keysym.mod=heldModifiers;
                    auto resolved=keyAction(key,context);
                    if(!resolved && context.retainEventKeys && inputKey(key))resolved=ExplorationKeyAction{inputKey(key)};
                    held.action=resolved;
                    held.button=xeenMainScreenKeyButton(held.action,inputKey(key,context),context.mainScreen);
                }
                return;
            default:break;
            }
            const auto point = mouse ? mappedMouse(event.button.x,event.button.y) : std::optional<std::pair<int,int>>{};
            const int mouseX = point ? point->first : -1, mouseY = point ? point->second : -1;
            if (mouse && ((event.button.button != SDL_BUTTON_LEFT && event.button.button!=SDL_BUTTON_RIGHT) || (!context.dialog && context.mainScreen == MainScreen::None) ||
                initialFrame.width != 320 || initialFrame.height != 200 ||
                mouseX<0 || mouseY<0 || mouseX>=320 || mouseY>=200)) return;
            // SDL maps events in square mode; corrected mode maps native window
            // coordinates through the same drawable rectangle used to present.
            auto action = mouse ? (context.dialog?context.dialog->click(mouseX,mouseY):
                xeenMainScreenClick(mouseX,mouseY,context.mainScreen,russianKeyboard)):keyAction(event.key,context);
            if(!context.dialog && action)if(const auto *member=std::get_if<SelectMemberAction>(&*action))
                if(member->partyIndex>=context.partySize)action.reset();
            if(!mouse && !action && context.retainEventKeys && inputKey(event.key))action=ExplorationKeyAction{inputKey(event.key)};
            auto button=context.dialog ?
                (action && std::get_if<DialogKeyAction>(&*action) ? context.dialog->button(std::get<DialogKeyAction>(*action).key) : std::nullopt) :
                mouse ? xeenMainScreenButtonAt(mouseX,mouseY,context.mainScreen) :
                    xeenMainScreenKeyButton(action,inputKey(event.key,context),context.mainScreen);
            // M124 Enhanced: its own buttons, and the clicks the screen ignores.
            const EnhancedButton *control=nullptr;
            bool enhanced=false;
            if(mouse) {
                const auto current=askControls(context);
                control=current?current->at(mouseX,mouseY):nullptr;
                // A button that is not in the picture yet, or no longer.
                if((control || (controls && controls->at(mouseX,mouseY))) && current!=controls)return;
                if(control || (!action && current && current->elsewhere)) {
                    action=control?control->action:*current->elsewhere;button.reset();enhanced=true;
                }
            }
            // A Russian button whose value no dispatch case matches shows its
            // press, then does nothing. In Enhanced, the attribute exchange of
            // Create takes the clicked attribute instead.
            const bool exchange=context.dialog && context.dialog->keySet && std::string_view(context.dialog->keySet)=="CREATE_EXCHANGE" &&
                placement.placement.interfaceMode==InterfaceMode::Enhanced;
            enhanced|=mouse && exchange && russianKeyboard;
            if(mouse && russianKeyboard && context.dialog && context.dialog->keySet && action && !control && !exchange)
                if(auto *clicked=std::get_if<DialogKeyAction>(&*action))
                    clicked->key=russianKeyboard->click(context.dialog->keySet,clicked->key);
            if(!mouse && !context.dialog && !russianKeyboard && (event.key.keysym.mod & KMOD_CTRL)) {
                button=event.key.keysym.sym==SDLK_LEFT ? xeenMainScreenButtonAt(235,169,context.mainScreen) :
                    event.key.keysym.sym==SDLK_RIGHT ? xeenMainScreenButtonAt(286,169,context.mainScreen) : std::nullopt;
            }
            const bool dialogPresses=context.dialog && context.dialog->queuePresses;
            if (!mouse && !context.retainEventKeys && !dialogPresses && event.key.keysym.sym == SDLK_ESCAPE && !event.key.repeat) pendingActions.clear();
            const bool movement = action && std::holds_alternative<NavigationAction>(*action);
            const auto *slot = action ? std::get_if<SelectInventorySlotAction>(&*action) : nullptr;
            const bool queueKey = action && (movement || std::holds_alternative<AttackAction>(*action) || std::holds_alternative<InteractionAction>(*action) ||
                std::holds_alternative<BlockAction>(*action) || std::holds_alternative<BashAction>(*action) || std::holds_alternative<ShootAction>(*action) ||
                std::holds_alternative<RestAction>(*action) || std::holds_alternative<DismissAction>(*action) || std::holds_alternative<ControlPanelAction>(*action) ||
                std::holds_alternative<QuickReferenceAction>(*action) || std::holds_alternative<InfoAction>(*action) ||
                std::holds_alternative<MapAction>(*action) || std::holds_alternative<QuestsAction>(*action) || std::holds_alternative<ToggleAutomapAction>(*action) ||
                std::holds_alternative<RevisitCompletedAction>(*action) || std::holds_alternative<WaitAction>(*action) ||
                std::holds_alternative<QuickFightAction>(*action) || std::holds_alternative<QuickFightOptionsAction>(*action) ||
                std::holds_alternative<CastSpellAction>(*action) || std::holds_alternative<RepeatSpellAction>(*action) ||
                std::holds_alternative<SelectMemberAction>(*action) ||
                (context.mainScreen==MainScreen::Combat && std::holds_alternative<UseItemAction>(*action)) ||
                std::holds_alternative<UnsupportedMainScreenAction>(*action) || std::holds_alternative<ExplorationKeyAction>(*action) ||
                (context.dialog && (std::holds_alternative<DialogKeyAction>(*action) ||
                    std::holds_alternative<AcknowledgeAction>(*action) || std::holds_alternative<CancelInteractionAction>(*action))) ||
                (slot && slot->slot < 3));
            const bool queueable = (context.acceptsQueuedInput && queueKey) || (!mouse && context.retainEventKeys && inputKey(event.key));
            const bool current=context.readyForAction && inputCurrent(batchFrame) &&
                context.contextId==batchContext.contextId && static_cast<std::int32_t>(event.common.timestamp-readyAt)>=0;
            const bool admitted=action && current;
            // M124: Info over a list of spells, by its key or its button.
            if(enhancedItems(context) && context.dialog->details && action)
                if(const auto *asked=std::get_if<DialogKeyAction>(&*action);asked && asked->key==context.dialog->details->key) {
                    const auto *row=context.dialog->item(context.dialog->details->item);
                    if(mouse)lastItemClick.reset();
                    else if(event.key.repeat || mouseButtons)return;
                    if(admitted && row && !strictMouse && !mouseFeedback && handler.itemDetails)openItemDetails(*row,*context.dialog,{});
                    return;
                }
            // The box of a long list moves with the pointer until the release.
            if(mouse && !control && event.button.button==SDL_BUTTON_LEFT && placement.placement.interfaceMode==InterfaceMode::Enhanced &&
                context.dialog && context.dialog->list && context.dialog->list->scrolls() && handler.listPicture) {
                const auto &list=*context.dialog->list;const int top=list.boxTop(list.first);
                if(mouseX>=list.left && mouseX<list.right && mouseY>=top && mouseY<top+list.boxHeight()) {
                    // The original track has a row without a button under the box.
                    lastItemClick.reset();
                    if(current && !strictMouse && !mouseFeedback)
                        listDrag=ListDrag{list,context.contextId,batchInput,batchFrame,mouseY-top,list.first,{},0,0};
                    return;
                }
            }
            // M124: item rows of the Enhanced interface. The right button opens
            // the details; the left one, admitted exactly as the click it may
            // still become, waits for its release.
            if(mouse && !control && enhancedItems(context))if(const auto *row=context.dialog->itemAt(mouseX,mouseY)) {
                if(event.button.button==SDL_BUTTON_RIGHT && handler.itemDetails) {
                    lastItemClick.reset();
                    if(admitted && !mouseFeedback)openItemDetails(*row,*context.dialog,{});
                    return;
                }
                if(event.button.button==SDL_BUTTON_LEFT && (row->doubleClick || (row->draggable && handler.itemDrag))) {
                    if(!admitted || (queueable && pendingActions.size()>=5))return;
                    const bool second=lastItemClick && lastItemClick->item==row->item && lastItemClick->top==row->top &&
                        event.button.timestamp-lastItemClick->time<=itemDoubleClickTime;
                    if(strictMouse && !second)return;
                    if(row->doubleClick) {
                        // Nothing to drag: the press is the click it would be.
                        const PlayerAction sent=second?PlayerAction{ItemGestureAction{ItemGestureAction::Kind::DoubleClick,row->item,{}}}:*action;
                        lastItemClick=second?std::nullopt:std::optional<ItemClick>{ItemClick{row->item,row->top,event.button.timestamp}};
                        if(queueable)pendingActions.push_back({sent,context.contextId,false,{},0,mousePress,buttonBit(event.button)});
                        else strictMouse=StrictMouse{sent,batchInput,batchFrame,context.contextId,false,mousePress};
                        return;
                    }
                    itemPress=ItemPress{*row,context.contextId,queueable,*action,batchInput,batchFrame,event.button.timestamp,
                        {mouseX,mouseY},std::pair<int,int>{mouseX,mouseY},second,false,{},{}};
                    return;
                }
            }
            if(mouse && strictMouse)return;
            if(mouse)lastItemClick.reset();
            const auto scan = mouse ? SDL_SCANCODE_UNKNOWN : physicalScan(event.key);
            if(!mouse && event.key.repeat==clearedKeyMake) {
                if(scan>SDL_SCANCODE_UNKNOWN && scan<SDL_NUM_SCANCODES && !journeyKeys[scan]) {
                    journeyKeys[scan]=true;heldModifiers=event.key.keysym.mod;
                    if(action && !dialogPresses) {
                        if(pressIdentity==std::numeric_limits<std::uint64_t>::max())throw std::overflow_error("Key press identity exhausted");
                        heldKeys[scan]={action,button,context.contextId,++pressIdentity,event.key.keysym.sym,true,
                            PresentationClock::checkedAdd(navigationNow(),navigationRepeatDelay)};
                    }
                }
                return;
            }
            if (queueable) {
                // A context transition within this event batch cannot relabel old keys.
                if (context.contextId != batchContext.contextId && !context.retainEventKeys) return;
                if (dialogPresses && (!context.readyForAction || !inputCurrent(batchFrame) ||
                    static_cast<std::int32_t>(event.common.timestamp-readyAt)<0 || (!mouse && mouseButtons))) return;
                if (mouse) {
                    // An added button has the room of its key.
                    if (pendingActions.size() < (control && (context.retainEventKeys || context.mainScreen==MainScreen::Exploration)?10u:5u)) {
                        if(control)pressControl(*control);
                        else if(button)feedback(*button,batchFrame,false);
                        pendingActions.push_back({*action,context.contextId,false,{},0,mousePress,buttonBit(event.button),{},enhanced});
                    }
                    return;
                }
                if (scan <= SDL_SCANCODE_UNKNOWN || scan >= SDL_NUM_SCANCODES) return;
                const bool held = journeyKeys[scan];
                if (event.key.repeat) {
                    // OS repeats are observations, never accumulated movement.
                    if(held && heldKeys[scan].press) {
                        heldKeys[scan].action=action;
                        heldKeys[scan].button=button;
                        heldKeys[scan].key=event.key.keysym.sym;
                    }
                    return;
                }
                if(held)return;
                journeyKeys[scan]=true;heldModifiers=event.key.keysym.mod;
                if(dialogPresses) {
                    // A held dialog key is one press. The click ahead of it must finish first.
                    if(pendingActions.size()<5)pendingActions.push_back({*action,context.contextId,false,button});
                    return;
                }
                if(action) {
                    if(pressIdentity==std::numeric_limits<std::uint64_t>::max())throw std::overflow_error("Navigation press identity exhausted");
                    const auto press=++pressIdentity;
                    heldKeys[scan]={action,button,context.contextId,press,event.key.keysym.sym,false,
                        PresentationClock::checkedAdd(navigationNow(),navigationRepeatDelay)};
                    // M63 navigation taps remain unbounded. DOS Event keys use
                    // ten FIFO slots; held demand is stored separately.
                    if(movement || pendingActions.size()<(context.retainEventKeys || context.mainScreen==MainScreen::Exploration?10u:5u))
                        pendingActions.push_back({*action,context.contextId,false,button,int(scan),press,0,
                            !movement && context.retainEventKeys?std::optional<SDL_KeyboardEvent>{event.key}:std::nullopt});
                } else if(pendingActions.size()<5)pendingActions.push_back({*action,context.contextId,false,button});
                return;
            }
            if(context.dialog && (!context.readyForAction || !inputCurrent(batchFrame) || context.contextId!=batchContext.contextId)) return;
            if(mouse) {
                if(context.dialog && context.readyForAction && inputCurrent(batchFrame) &&
                    context.contextId==batchContext.contextId && static_cast<std::int32_t>(event.button.timestamp-readyAt)>=0 && action)
                {
                    if(control)pressControl(*control);
                    else if(button)feedback(*button,batchFrame,false);
                    strictMouse=StrictMouse{*action,batchInput,batchFrame,context.contextId,enhanced,mousePress};
                }
                return;
            }
            const bool textBackspace=context.dialog && context.dialog->textEntry && event.key.keysym.sym==SDLK_BACKSPACE;
            if (event.key.repeat != 0 && !textBackspace) return;
            if ((handler.protectAllKeys || context.dialog) && (action || (button && handler.drawButton))) {
                if (scan <= SDL_SCANCODE_UNKNOWN || scan >= SDL_NUM_SCANCODES) return;
                const bool held = journeyKeys[scan]; journeyKeys[scan] = true;
                if ((held && !textBackspace) || (!held && event.key.repeat) || static_cast<std::int32_t>(event.key.timestamp-readyAt) < 0) return;
            } else if (batchInput && (event.key.keysym.sym == SDLK_SPACE || event.key.keysym.sym == SDLK_b ||
                event.key.keysym.sym == SDLK_r || event.key.keysym.sym == SDLK_i)) {
                auto &down = event.key.keysym.sym == SDLK_SPACE ? spaceDown : event.key.keysym.sym == SDLK_b ? blockDown :
                    event.key.keysym.sym == SDLK_r ? revisitDown : inspectDown;
                const bool held = down; down = true;
                if (held || static_cast<std::int32_t>(event.key.timestamp-readyAt) < 0) return;
            }
            if (handler.withPresentedInput && static_cast<std::int32_t>(event.key.timestamp-readyAt) < 0) return;
            if(mouseButtons)return; // Common mouse input returns only after release.
            if (handler.protectAllKeys && event.key.keysym.sym == SDLK_ESCAPE &&
                (batchInput != (handler.displayedInput ? handler.displayedInput() : std::nullopt) || !inputCurrent(batchFrame))) return;
            if (!context.dialog && event.key.keysym.sym == SDLK_ESCAPE && !(handler && canCancelInteraction && canCancelInteraction())) {
                // Nothing to cancel: the original main screen ignores Escape (no
                // Escape entry in the pinned Interface::perform). The game ends
                // through the control panel's Quit, Alt+F4 or the close button.
            } else if (handler && action && ((!handler.acceptsFrame && !handler.withPresentedInput) || inputCurrent(batchFrame))) {
                deliver(*action,batchInput,batchFrame,button);
            } else if(!action && button && handler.drawButton && context.readyForAction && inputCurrent(batchFrame)) {
                // Cosmetic response only: no PlayerAction is created or queued.
                try {feedback(*button,batchFrame);}
                catch(const std::exception &error) {
                    std::cerr<<"Button feedback failed: "<<error.what()<<'\n';success=false;running=false;
                }
            }
        }
    };
    // M115 Part B: the right stick moves the pointer on the presentation
    // clock; it makes no pass.
    const auto pointerAxesActive=[&] {
        const auto [x,y]=SdlController::instance().pointerAxes();
        return std::abs(x)>controllerPointerDeadZone || std::abs(y)>controllerPointerDeadZone;
    };
    const auto movePointer=[&] {
        if(!controllerPointer)return;
        const auto [ax,ay]=SdlController::instance().pointerAxes();
        const auto speed=[](int value) {
            const int magnitude=std::abs(value);
            if(magnitude<=controllerPointerDeadZone)return 0.0;
            const double travel=std::min(1.0,double(magnitude-controllerPointerDeadZone)/(32767-controllerPointerDeadZone));
            return (value<0?-travel:travel)*controllerPointerSpeed;
        };
        const double vx=speed(ax),vy=speed(ay);
        if(vx==0 && vy==0){pointerClock.reset();return;}
        SdlTouch::instance().pointerMoved();
        const auto now=navigationNow();
        if(!pointer.stick) {
            // The stick takes the pointer where the mouse left it, or where it
            // was kept (the frame center the first time).
            int x,y;SDL_GetMouseState(&x,&y);
            std::optional<std::pair<int,int>> point;
            if(SDL_GetMouseFocus()==window) {
                if(corrected)point=mappedMouse(x,y);
                else {
                    float lx,ly;SDL_RenderWindowToLogical(renderer,x,y,&lx,&ly);
                    if(lx>=0 && ly>=0 && lx<initialFrame.width && ly<initialFrame.height)point={int(lx),int(ly)};
                }
            }
            if(point){pointer.x=point->first;pointer.y=point->second;pointer.known=true;}
            else centerPointer();
            pointer.stick=true;pointerClock.reset();
        }
        if(pointerClock && now>*pointerClock) {
            const double seconds=double(now-*pointerClock)/1e9;
            pointer.x=std::clamp(pointer.x+vx*seconds,0.0,initialFrame.width-1.0);
            pointer.y=std::clamp(pointer.y+vy*seconds,0.0,initialFrame.height-1.0);
        }
        pointerClock=now;
    };
    // RT: a mouse press and release at the pointer, as a mouse sends them.
    // The pushed-press state is the process's, so a release taken by a later
    // window still pushes its release.
    const auto pushPointerClick=[&](ControllerClick change) {
        const bool down=change==ControllerClick::Press;
        if(down==pointer.down)return;
        std::pair<int,int> at=pointer.press;
        // The release repeats its press, except while it drags (M124): then it
        // is where the pointer is, also once the mouse has taken it back.
        if(down || ((itemPress || listDrag) && change==ControllerClick::Release)) {
            if(down && (SdlTouch::instance().hidesPointer() || (!pointer.stick && SDL_GetMouseFocus()!=window))) {
                // No pointer is drawn (the mouse is not over the window): this
                // press shows the stick's pointer where it was kept, and
                // clicks nothing; its release is dropped with it.
                centerPointer();pointer.stick=true;SdlTouch::instance().pointerMoved();return;
            }
            if(pointer.stick) {
                int ww,wh,ow,oh;SDL_GetWindowSize(window,&ww,&wh);
                if(SDL_GetRendererOutputSize(renderer,&ow,&oh)!=0)return;
                const auto kept=keptPointer();
                const auto point=frameToWindow(kept.first,kept.second,ww,wh,ow,oh,initialFrame.width,initialFrame.height,pictureAt(ow,oh));
                if(!point)return;
                at=*point;
            } else SDL_GetMouseState(&at.first,&at.second);
        }
        SDL_Event click{};
        click.type=down?SDL_MOUSEBUTTONDOWN:SDL_MOUSEBUTTONUP;
        click.button.windowID=SDL_GetWindowID(window);
        click.button.button=SDL_BUTTON_LEFT;click.button.state=down?SDL_PRESSED:SDL_RELEASED;click.button.clicks=1;
        if(change==ControllerClick::Lost)click.button.which=lostClickSource;
        click.button.x=at.first;click.button.y=at.second;
        if(SDL_PushEvent(&click)==1){pointer.down=down;pointer.press=at;}
    };
    // X over an item row: a right press and release at the pointer (M124).
    const auto pushItemClick=[&] {
        const auto context=contextFor(presentedFrame);
        const auto point=cursorPoint();
        if(mouseButtons || !point || !(itemDetails || (enhancedItems(context) && context.dialog->itemAt(point->first,point->second))))return;
        int ww,wh,ow,oh;SDL_GetWindowSize(window,&ww,&wh);
        if(SDL_GetRendererOutputSize(renderer,&ow,&oh)!=0)return;
        const auto at=frameToWindow(point->first,point->second,ww,wh,ow,oh,initialFrame.width,initialFrame.height,pictureAt(ow,oh));
        if(!at)return;
        for(const bool down:{true,false}) {
            SDL_Event click{};
            click.type=down?SDL_MOUSEBUTTONDOWN:SDL_MOUSEBUTTONUP;
            click.button.windowID=SDL_GetWindowID(window);
            click.button.button=SDL_BUTTON_RIGHT;click.button.state=down?SDL_PRESSED:SDL_RELEASED;click.button.clicks=1;
            click.button.x=at->first;click.button.y=at->second;
            SDL_PushEvent(&click);
        }
    };
    const auto releaseMouseAction=[&] {
        if(!strictMouse || mouseButtons)return;
        const auto next=*strictMouse;strictMouse.reset();
        const auto context=contextFor(presentedFrame);
        if(context.contextId==next.context && context.readyForAction && inputCurrent(next.frame))
            deliver(next.action,next.input,next.frame,{});
    };
    // SDL_WaitEventTimeout that keeps a smooth turn moving meanwhile. Its pictures
    // belong to the window alone: the game's cycle runs when it would without them,
    // and the turn's end is on the screen before a longer wait. A picture is left
    // out when showing it could make that cycle late.
    const auto waitEvent=[&](SDL_Event &event,int wait) {
        const auto now=[] {return SdlWindow::presentationNanoseconds();}; // Real time, whatever the game's clock does.
        const auto until=PresentationClock::checkedAdd(now(),std::uint64_t(wait)*1000000);
        for(std::uint64_t cost=1000000;turnShown;) {
            const auto start=now();
            if(start>=until || until-start<=cost)break;
            if(SDL_WaitEventTimeout(&event,1))return true;
            present();
            cost=std::max(cost,now()-start);
        }
        const auto rest=now();
        return SDL_WaitEventTimeout(&event,rest<until?int(PresentationClock::ceilMilliseconds(until-rest)):0)!=0;
    };
	while (running) {
		try {
			if (cycle == std::numeric_limits<std::uint64_t>::max()) throw std::overflow_error("SDL loop cycle overflow");
			if (handler.beginCycle) handler.beginCycle(++cycle);
		} catch (...) { success = false; break; }
		SDL_Event event;
		const auto batchInput = displayedInput;
		const auto batchFrame = presentedFrame;
		const auto batchContext = contextFor(batchFrame);
		publishContext(batchContext);
		// Start or stop text input only when it changes: in Steam Deck Game Mode each call
		// sends Steam an open- or close-keyboard request.
		const bool textInput=batchContext.dialog && batchContext.dialog->textEntry && !russianKeyboard;
		if(textInput!=bool(SDL_IsTextInputActive())) {if(textInput)SDL_StartTextInput();else SDL_StopTextInput();}
		synchronizeQueue(batchContext);
        const auto actionReady=[&](const PlayerAction &a,const InputContext &c) {
            return c.readyForAction || (std::holds_alternative<NavigationAction>(a) && c.readyForNavigation) ||
                (c.restAvailable && std::holds_alternative<RestAction>(a));
        };
        bool queuedReady=!pendingActions.empty() && actionReady(pendingActions.front().action,batchContext) &&
            !(pendingActions.front().mouse & mouseButtons);
        std::optional<std::uint64_t> nextRepeat;
        if(pendingActions.empty())for(const auto &held:heldKeys)
            if(held.action && held.delivered && held.context==batchContext.contextId && actionReady(*held.action,batchContext))
                nextRepeat=nextRepeat?std::min(*nextRepeat,held.repeatAt):held.repeatAt;
        const auto repeatSample=nextRepeat?navigationNow():0;
        const bool repeatReady=nextRepeat && repeatSample>=*nextRepeat;
        const auto waitSample=SdlWindow::presentationNanoseconds();
        int wait=int(PresentationClock::ceilMilliseconds(PresentationClock::after(waitSample,1)-waitSample));
        if(mouseButtons)wait=10;
        else if(queuedReady || repeatReady)wait=0;
        else if(handler.nextPresentationDeadline) {
            const auto deadline=handler.nextPresentationDeadline();
            if(deadline) {
                const auto now=handler.presentationClock?handler.presentationClock():SdlWindow::presentationNanoseconds();
                wait=*deadline<=now?0:int(std::min<std::uint64_t>(1000,PresentationClock::ceilMilliseconds(*deadline-now)));
            }
        }
        if(nextRepeat && *nextRepeat>repeatSample && !mouseButtons)
            wait=std::min(wait,int(std::min<std::uint64_t>(1000,PresentationClock::ceilMilliseconds(*nextRepeat-repeatSample))));
        // M115 Part B: only while the right stick moves the pointer.
        if(controllerPointer && pointerAxesActive())wait=std::min(wait,controllerPointerWait);
        if(hintDue && !hintPressed && !mouseButtons) {
            const auto now=hostNow();
            wait=std::min(wait,*hintDue<=now?0:int(PresentationClock::ceilMilliseconds(*hintDue-now)));
        }
        if (waitEvent(event, wait)) {
			do {
				dispatchEvent(event,batchInput,batchFrame,batchContext);
			} while (running && SDL_PollEvent(&event));
		}
		if (!running) break;
        if(cutsceneQuitPending && (!handler.cutsceneControlQuitReady || handler.cutsceneControlQuitReady()))break;
        if(handler.finished && handler.finished())break;
        // An exiting loop leaves RT's clicks to the next one.
        if(controllerPointer) {
            for(const auto click:SdlController::instance().takeClicks())pushPointerClick(click);
            for(auto clicks=SdlController::instance().takeItemClicks();clicks;--clicks)pushItemClick();
        }
        const auto drainContext = contextFor(presentedFrame);
        publishContext(drainContext);
        synchronizeQueue(drainContext);
        releaseMouseAction();
        sendListWheel();
        const bool hasHeldRepeat=std::any_of(heldKeys.begin(),heldKeys.end(),[&](const auto &held) {
            return held.action && held.delivered && held.context==drainContext.contextId;
        });
        const auto drainRepeatNow=hasHeldRepeat?navigationNow():0;
        if (!mouseButtons && !actionUsed && handler && !pendingActions.empty() && (drainContext.acceptsQueuedInput || drainContext.retainEventKeys) &&
            actionReady(pendingActions.front().action,drainContext) && inputCurrent(presentedFrame) &&
            !(pendingActions.front().mouse & mouseButtons)) {
            const auto next=pendingActions.front();
            pendingActions.pop_front(); // A ready refusal is consumed, never retried.
            if(next.scan && heldKeys[next.scan].press==next.press) {
                auto &held=heldKeys[next.scan];held.delivered=true;
                held.repeatAt=std::max(held.repeatAt,PresentationClock::checkedAdd(navigationNow(),navigationRepeatPeriod));
            }
            if(next.key) {
                const auto translated=keyAction(*next.key,drainContext);
                if(translated)deliver(*translated,displayedInput,presentedFrame,
                    drainContext.dialog?drainContext.dialog->button(inputKey(*next.key,drainContext)):xeenMainScreenKeyButton(translated,inputKey(*next.key,drainContext),drainContext.mainScreen));
            } else deliver(next.action,displayedInput,presentedFrame,next.button);
        } else if(hasHeldRepeat && !mouseButtons && !actionUsed && handler && pendingActions.empty() && (drainContext.acceptsQueuedInput || drainContext.retainEventKeys) && inputCurrent(presentedFrame)) {
            HeldKey *selected=nullptr,*first=nullptr;
            const auto now=drainRepeatNow;
            for(auto &held:heldKeys)if(held.action && held.delivered && held.context==drainContext.contextId &&
                now>=held.repeatAt && actionReady(*held.action,drainContext)) {
                if(!first || held.press<first->press)first=&held;
                if(held.press>lastRepeat && (!selected || held.press<selected->press))selected=&held;
            }
            if(!selected)selected=first;
            if(selected){
                lastRepeat=selected->press;
                // Reset at dispatch, not after fallible feedback/work; late wakes
                // supply one demand and never accumulate typematic catch-up.
                selected->repeatAt=PresentationClock::checkedAdd(now,navigationRepeatPeriod);
                if(drainContext.retainEventKeys && !std::holds_alternative<NavigationAction>(*selected->action)) {
                    SDL_KeyboardEvent key{};key.keysym.sym=selected->key;key.keysym.mod=heldModifiers;
                    const auto translated=keyAction(key,drainContext);
                    if(translated)deliver(*translated,displayedInput,presentedFrame,
                        drainContext.dialog?drainContext.dialog->button(inputKey(key,drainContext)):xeenMainScreenKeyButton(translated,inputKey(key,drainContext),drainContext.mainScreen));
                } else deliver(*selected->action,displayedInput,presentedFrame,selected->button);
            }
        }
        if (!running) break;
        const auto waitingForDraw=[&](const PlayerAction &action) {
            return std::holds_alternative<NavigationAction>(action)?drainContext.navigationDrawPending:drainContext.actionDrawPending;
        };
        const bool inputWaitingForDraw=
            ((!pendingActions.empty() && waitingForDraw(pendingActions.front().action)) ||
             (pendingActions.empty() && std::any_of(heldKeys.begin(),heldKeys.end(),[&](const auto &held) {
                 return held.action && waitingForDraw(*held.action) && held.delivered && held.context==drainContext.contextId && drainRepeatNow>=held.repeatAt;
             })));
        // draw3d completes before polling input (DAT 0x0d1c3..0x0d1c9). If the
        // clock crosses its threshold after admission was sampled, return to
        // that poll before allowing idle to start a second draw. Retained work
        // never sets this flag and continues through its existing idle owner.
		if (idle && !mouseButtons && !inputWaitingForDraw) {
			try {
				const auto nextFrame = idle();
				if (handler.frameCurrent && !handler.frameCurrent()) throw std::runtime_error("Stale idle frame handoff");
				if (nextFrame && !upload(*nextFrame)) {
					success = false; break;
				}
			} catch (const std::exception &error) {
				std::cerr << "Presentation update failed: " << error.what() << '\n';
				success = false;
				break;
			}
		}

		try {
			if (status) {
				const auto title = status();
				if (handler.frameCurrent && !handler.frameCurrent()) throw std::runtime_error("Stale status callback");
				diagnosticNotice(title);
				SDL_SetWindowTitle(window, title.c_str());
			}
		} catch (...) { success = false; break; }
		if (!uploaded || !accepts(uploadedFrame)) continue;
        movePointer();
        if(itemPress && stickPointer())moveItemPress(keptPointer());
        if(listDrag && stickPointer())moveListDrag(keptPointer());
        refreshItemViews();
        refreshListDrag();
        refreshDamage();
        refreshTurn();
        refreshControls();
        refreshHint();
		present();
        if(mouseButtons)continue; // Release wait transports cursor pixels only.
		if (handler.frameCurrent && !handler.frameCurrent()) throw std::runtime_error("Stale presented frame");
		if (uploadedInput != (handler.displayedInput ? handler.displayedInput() : std::nullopt))
			throw std::runtime_error("Current frame was not uploaded");
		SDL_PumpEvents();
		const auto acquired = uploadedFrame;
		if (handler.framePresented) handler.framePresented(acquired);
		const bool cosmetic = acquired != presentedFrame && handler.acceptsInputFrame &&
			handler.completeInputHandoff && handler.acceptsInputFrame(presentedFrame);
		if (cosmetic) {
			// The queue cut is the input handoff's linearization point. B is fully
			// acquired; the bounded existing batch still belongs to live A. Never
			// pump or relabel it as B. Keys arriving after this cut belong to B.
			struct Batch { std::vector<SDL_Event> events; bool failed = false; } pending;
			SDL_FilterEvents([](void *context, SDL_Event *queued) -> int {
				auto &batch = *static_cast<Batch *>(context);
				try { batch.events.push_back(*queued); } catch (...) { batch.failed = true; }
				return 0;
			}, &pending);
			if (pending.failed) throw std::runtime_error("Cannot retain acquired input batch");
			// Preserve non-key event order too: a queued close precedes later keys.
			for (const auto &event : pending.events) {
				if (!running) break;
				dispatchEvent(event,displayedInput,presentedFrame,acquiredContext);
			}
            if(!running)break; // A queued close cancels the retained response.
            // A mouse action from this bounded A batch returns on release,
            // before A is retired. Holding it keeps the acquired B handoff
            // pending; never relabel the press as B or run semantic idle work.
            releaseMouseAction();
			if (!running) break;
            if(mouseButtons)continue;
			// An A response can supersede B. Its semantic successor must pass
			// the ordinary strict pre-acquisition fence before accepting input.
			if (uploadedFrame != acquired || !accepts(acquired)) continue;
		}
		if (handler.completeInputHandoff) handler.completeInputHandoff(acquired);
		const bool concreteChanged = presentedFrame != uploadedFrame;
		presentedFrame = uploadedFrame;
		uploadedInput = handler.displayedInput ? handler.displayedInput() : std::nullopt;
		const auto nextInput = handler.displayedInput ? handler.displayedInput() : std::nullopt;
        const auto nextContext = contextFor(presentedFrame);
        // A row redraw keeps the list's input boundary. A press can arrive
        // during presentation as well as in the batch that selected the row.
        const bool sameList=nextContext.dialog && nextContext.dialog->queuePresses &&
            acquiredContext.contextId==nextContext.contextId && acquiredContext.dialog && acquiredContext.dialog->queuePresses;
		if (!cosmetic && !sameList && (concreteChanged || nextInput != displayedInput)) { readyAt = SDL_GetTicks(); retireQueuedKeys(); }
        publishContext(nextContext);
        synchronizeQueue(nextContext);
        if (handler.inputContext && acquiredContext.contextId != nextContext.contextId && !nextContext.retainEventKeys) {
            // clearEvents boundary: retain releases, non-input events and the
            // host fullscreen and picture filter keys in order.
            SDL_FilterEvents([](void *, SDL_Event *queued) -> int {
                if(queued->type==SDL_KEYDOWN)return fullscreenToggleKey(queued->key.keysym.sym,queued->key.keysym.mod) ||
                    pictureFilterKey(queued->key.keysym.sym);
                return queued->type != SDL_MOUSEBUTTONDOWN;
            },nullptr);
        }
        acquiredContext = nextContext;
        // M115 Part B: the controller's next text input, right after the
        // frame answering the previous one is acquired.
        SdlController::instance().acquired();
        actionUsed = false;
		displayedInput = nextInput;
	}

	return success;
	} catch (const std::exception &error) {
		success = false;
		std::cerr << "SDL presentation failed: " << error.what() << '\n';
		return false;
	} catch (...) { success = false; return false; }
}

} // namespace

std::uint64_t SdlWindow::presentationNanoseconds() {
    return hostClock.last=hostNanoseconds()-hostClock.away;
}

void SdlWindow::onBackground(std::function<void(bool)> handler) {backgroundHandler()=std::move(handler);}

std::optional<unsigned> SdlWindow::musicDevice() {
    return placementMemory().rememberMusic ? loadedPlacement().musicDevice : std::nullopt;
}
void SdlWindow::showMusicDevice(unsigned id,const std::string &name) {
    auto &memory=placementMemory();
    memory.soundLabel="Sound: "+name;
    if(memory.rememberMusic){
        auto &choice=loadedPlacement().musicDevice;
        if(id>=1 && id<=7)choice=id;else choice.reset();
        savePlacement();
    }
}
void SdlWindow::forgetMusicDevice(const std::filesystem::path &path) {
    auto &memory=placementMemory();
    if(memory.file==path && memory.loaded) {
        memory.placement.musicDevice.reset();
        memory.saved.musicDevice.reset();
    }
}
void SdlWindow::rememberPlacement(std::optional<std::filesystem::path> file,bool music) {
    placementMemory().soundLabel.clear();
    placementMemory().rememberMusic=music && file.has_value();
	auto &memory = placementMemory();
	memory.file = std::move(file);
	memory.loaded = false;
}

void SdlWindow::useAspectSetting(const std::optional<std::filesystem::path> &file) {
    const auto stored = file ? readWindowPlacement(*file) : WindowPlacement{};
    placementMemory().placement.aspect = stored.aspect;
    placementMemory().placement.filter = stored.filter; // M116: read, never saved here.
    placementMemory().placement.smoothTurning = stored.smoothTurning;
}

void SdlWindow::useControllerSetting(bool enabled) {
    placementMemory().placement.controller = enabled;
}

bool SdlWindow::controllerSetting() {
    return loadedPlacement().controller;
}

void SdlWindow::usePictureFilter(PictureFilter filter) {
    placementMemory().placement.filter = filter;
}

PictureFilter SdlWindow::pictureFilterSetting() {
    return loadedPlacement().filter;
}

void SdlWindow::useInterfaceMode(InterfaceMode mode) {
    loadedPlacement().interfaceMode = mode;
    savePlacement();
}

InterfaceMode SdlWindow::interfaceMode() {
    return loadedPlacement().interfaceMode;
}

void SdlWindow::useDamageNumbers(bool shown) {
    loadedPlacement().damageNumbers = shown;
    savePlacement();
}

bool SdlWindow::damageNumbersSetting() {
    return loadedPlacement().damageNumbers;
}

void SdlWindow::useMouseHints(bool shown) {
    loadedPlacement().mouseHints = shown;
    savePlacement();
}

bool SdlWindow::mouseHintsSetting() {
    return loadedPlacement().mouseHints;
}

bool SdlWindow::touchSetting() {
    return loadedPlacement().touch;
}

void SdlWindow::useTouchArt(std::shared_ptr<const TouchArt> art) {
    touchArt() = std::move(art);
}

void SdlWindow::useSmoothTurning(bool enabled) {
    loadedPlacement().smoothTurning = enabled;
    savePlacement();
}

bool SdlWindow::smoothTurning() {
    return loadedPlacement().smoothTurning;
}

bool SdlWindow::show(const IndexedFrame &frame, const std::string &title) const {
	return showLoop(frame, title, FrameUpdateHandler{});
}

bool SdlWindow::showInteractive(const IndexedFrame &frame, const std::string &title,
		const FrameUpdateHandler &handler, const std::function<bool()> &handlesEscape,
		const IdleFrameHandler &idle, const std::function<std::string()> &status) const {
	return showLoop(frame, title, handler, handlesEscape, idle, status);
}

} // namespace mmodern
