#ifndef MMODERN_PLATFORM_SDL_WINDOW_PLACEMENT_H
#define MMODERN_PLATFORM_SDL_WINDOW_PLACEMENT_H

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace mmodern {

// Host window presentation only (never game state): borderless desktop
// fullscreen and the windowed client size, remembered between runs, and the
// host input option for game controllers.
enum class PictureAspect { FourThree, Square };
// Host-only monitor looks in F11 order (dev-picture-filter): VGA Monitor and
// Stylized CRT. The names stored in window.ini are older than the looks.
enum class PictureFilter { Off, CrtVga, CrtPhosphor };
// M124 opt-in Enhanced interface (approved deviation dev-enhanced): the same
// game with more comfortable controls and display.
enum class InterfaceMode { Original, Enhanced };

struct WindowPlacement {
	bool fullscreen = false;
	int width = 0, height = 0; // Windowed client size; 0 = choose from the display.
	PictureAspect aspect = PictureAspect::FourThree;
	// M115 opt-in game controller support (approved deviation dev-controller).
	bool controller = false;
	PictureFilter filter = PictureFilter::Off;
	InterfaceMode interfaceMode = InterfaceMode::Original;
	// Options of the Enhanced interface; they do nothing in Original.
	bool damageNumbers = true, mouseHints = true;
	// M127 opt-in smooth turning (approved deviation dev-smooth-turning).
	bool smoothTurning = false;
	std::optional<unsigned> musicDevice{};
	// M129 touch controls (approved deviation dev-touch): on by default on a phone.
#ifdef __ANDROID__
	bool touch = true;
#else
	bool touch = false;
#endif
	bool operator==(const WindowPlacement &other) const {
		return musicDevice == other.musicDevice && fullscreen == other.fullscreen && width == other.width && height == other.height && aspect == other.aspect &&
			controller == other.controller && filter == other.filter && interfaceMode == other.interfaceMode &&
			damageNumbers == other.damageNumbers && mouseHints == other.mouseHints && smoothTurning == other.smoothTurning && touch == other.touch;
	}
	bool operator!=(const WindowPlacement &other) const { return !(*this == other); }
};

// Unknown keys, malformed lines and out-of-range values keep their defaults.
WindowPlacement parseWindowPlacement(std::string_view text);
std::string formatWindowPlacement(const WindowPlacement &placement);
// A missing or unreadable file yields the defaults.
WindowPlacement readWindowPlacement(const std::filesystem::path &file);
// Creates the parent directory; returns false (never throws) on failure.
bool writeWindowPlacement(const std::filesystem::path &file, const WindowPlacement &placement);
// %LOCALAPPDATA%\MMModern\window.ini, beside the launcher's game-folder.txt.
std::optional<std::filesystem::path> windowPlacementFile();

// Largest integer multiple of the frame within 90% of the usable display area, at least 1.
int initialWindowScale(int usableWidth, int usableHeight, int frameWidth, int frameHeight);
// The remembered size when it still holds the frame and fits the usable display area,
// otherwise the frame at initialWindowScale.
std::pair<int, int> windowedSize(const WindowPlacement &placement, int usableWidth, int usableHeight,
	int frameWidth, int frameHeight);

struct PictureRect { int x, y, width, height; };
PictureRect pictureRect(int outputWidth, int outputHeight, int frameWidth, int frameHeight, PictureAspect aspect);
int picturePrescale(PictureRect picture, int frameWidth, int frameHeight, int maxWidth, int maxHeight);
std::optional<std::pair<int, int>> windowToFrame(int x, int y, int windowWidth, int windowHeight,
    int outputWidth, int outputHeight, int frameWidth, int frameHeight, PictureRect picture);
std::optional<std::pair<int, int>> windowToFrame(int x, int y, int windowWidth, int windowHeight,
    int outputWidth, int outputHeight, int frameWidth, int frameHeight, PictureAspect aspect);

// A window-coordinate sample inside the frame pixel, if one exists.
std::optional<std::pair<int, int>> frameToWindow(int x, int y, int windowWidth, int windowHeight,
    int outputWidth, int outputHeight, int frameWidth, int frameHeight, PictureRect picture);
std::optional<std::pair<int, int>> frameToWindow(int x, int y, int windowWidth, int windowHeight,
    int outputWidth, int outputHeight, int frameWidth, int frameHeight, PictureAspect aspect);

// Alt+Enter (main or keypad Enter) toggles fullscreen. The game never receives it.
bool fullscreenToggleKey(std::int32_t keycode, std::uint16_t modifiers);

// The window.ini name ("off", "crt-vga" ...) and the next filter of the F11 order.
std::string_view pictureFilterName(PictureFilter filter);
// The readable name the setup screen and the F11 label show ("off", "VGA Monitor" ...).
std::string_view pictureFilterLabel(PictureFilter filter);
PictureFilter nextPictureFilter(PictureFilter filter);
// F11 selects the next picture filter. Shift+F11 (either Shift) switches between
// the Original and Enhanced interfaces, Ctrl+F11 the sound device and Alt+F11
// smooth turning, in that order when several are held. The game never receives F11.
bool pictureFilterKey(std::int32_t keycode);
bool interfaceKey(std::int32_t keycode, std::uint16_t modifiers);
bool smoothTurningKey(std::int32_t keycode, std::uint16_t modifiers);
// "Original" or "Enhanced", as every screen shows it.
std::string_view interfaceLabel(InterfaceMode mode);

} // namespace mmodern

#endif
