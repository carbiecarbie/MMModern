#ifndef MMODERN_PLATFORM_SDL_WINDOW_H
#define MMODERN_PLATFORM_SDL_WINDOW_H

#include "core/IndexedFrame.h"
#include "core/DamageNumbers.h"
#include "core/EnhancedControls.h"
#include "core/PlayerAction.h"
#include "core/InputContext.h"
#include "core/XeenKeyboard.h"
#include "platform/sdl/SdlWindowPlacement.h"

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>

namespace mmodern {

struct TouchArt;

class SdlWindow {
public:
    static std::uint64_t presentationNanoseconds();
    // M129: called with true when the application goes to the background and with
    // false when it returns, before the loop goes on. Only a phone sends these.
    static void onBackground(std::function<void(bool)> handler);
	// Fullscreen and the windowed size carry over to every later window of this
	// process. Normal play also loads and saves them in this file; without one
	// (tests, developer entries) they are kept in memory only.
	static void rememberPlacement(std::optional<std::filesystem::path> file,bool music=true);
    static std::optional<unsigned> musicDevice();
    static void showMusicDevice(unsigned,const std::string &);
    static void forgetMusicDevice(const std::filesystem::path &);
    // Developer entries use the host picture shape without persisting placement.
    static void useAspectSetting(const std::optional<std::filesystem::path> &file);
    // M115: turns the game controller option on or off for the next loop
    // without a settings file (tests); normal play reads it from window.ini.
    static void useControllerSetting(bool enabled);
    static bool controllerSetting();
    // M116: selects the picture filter for the next loop without a settings
    // file (tests); normal play reads it from window.ini and F11 saves it.
    static void usePictureFilter(PictureFilter filter);
    static PictureFilter pictureFilterSetting();
    // M124: the interface and the Enhanced options of window.ini. A change
    // made while the settings are loaded is saved at once, as Shift+F11's is.
    static void useInterfaceMode(InterfaceMode mode);
    static InterfaceMode interfaceMode();
    static void useDamageNumbers(bool shown);
    static bool damageNumbersSetting();
    static void useMouseHints(bool shown);
    static bool mouseHintsSetting();
    // M127: in-between pictures while the party turns, in either interface.
    static void useSmoothTurning(bool enabled);
    static bool smoothTurning();
    // M129: what the touch panels are drawn from. Without it there are no buttons,
    // only touches of the picture.
    static bool touchSetting();
    static void useTouchArt(std::shared_ptr<const TouchArt> art);
	struct FrameUpdateHandler : std::function<std::optional<IndexedFrame>(const PlayerAction &)> {
		using Function = std::function<std::optional<IndexedFrame>(const PlayerAction &)>;
		using Function::Function;
		FrameUpdateHandler() = default;
		FrameUpdateHandler(Function function) : Function(std::move(function)) {}
		// One identity per event batch/idle iteration, independent of elapsed time.
		std::function<void(std::uint64_t)> beginCycle;
        std::function<void()> cycleSound;
        std::function<std::optional<std::uint64_t>()> nextPresentationDeadline;
        std::function<std::uint64_t()> presentationClock;
		std::function<bool()> frameCurrent;
		// Checks the identity carried by the supplied immutable frame, never relabels it.
		std::function<bool(const IndexedFrame::Presentation &)> acceptsFrame;
		// A cosmetic upload may coexist with the still actionable acquired origin.
		std::function<bool(const IndexedFrame::Presentation &)> acceptsInputFrame;
		// Follow framePresented with this after the final bounded old-origin batch.
		// Alternate Show implementations complete both steps when acquiring a frame.
		std::function<void(const IndexedFrame::Presentation &)> completeInputHandoff;
		// Called only after successful upload and normal current-frame presentation.
		std::function<void(const IndexedFrame::Presentation &)> framePresented;
		std::function<void()> failed;
		std::function<void()> closed;
		// Successful title/session handoff; unlike a stale-frame failure this
		// ends the native loop without delivering another queued action.
		std::function<bool()> finished;
		// Readiness of the supplied presented origin, never of an unacquired upload.
		std::function<InputContext(const IndexedFrame::Presentation &)> inputContext;
		// Draws on a temporary native-display copy; never acquires a gameplay frame.
		std::function<void(IndexedFrame &,const InputButton &)> drawButton;
        std::function<IndexedFrame()> cursorImage;
        // M124 Enhanced: pictures of a gesture over an item row of the current
        // dialog, for the party portrait given by position. Both only read; an
        // empty answer means the item is no longer there.
        std::function<std::optional<ItemDragView>(std::uint64_t item,std::optional<unsigned> portrait)> itemDrag;
        std::function<std::optional<ItemDetailsView>(std::uint64_t item,std::optional<unsigned> portrait)> itemDetails;
        // M124 Enhanced: the rows of the current dialog's list from another first
        // one, while its scroll box is held. Only reads; empty for another list.
        std::function<std::optional<EnhancedPicture>(std::uint64_t list,std::size_t first,const IndexedFrame &shown)> listPicture;
        // M124 Enhanced: the damage dealt since the last call, asked for before
        // every presentation. Unless wanted, it is only forgotten.
        std::function<DamageNumberViews(bool wanted)> damageNumbers;
        // M124 Enhanced: the controls it adds to the shown frame, asked for
        // before every presentation and at a click; the same object while they
        // are the same. The hint is asked for once the pointer rests.
        std::function<std::shared_ptr<const EnhancedControls>(const IndexedFrame &shown,const InputContext &)> enhancedControls;
        std::function<std::optional<MouseHint>(int x,int y,const IndexedFrame &shown,const InputContext &)> mouseHint;
		bool protectAllKeys = false;
        // XEEN.EXE scene polls never read mouse buttons, including release waits.
        bool ignoreMouse = false;
        // XEEN.EXE keyboard poll only; DAT title/gameplay retain control keys.
        bool cutsceneControlQuit = false;
        std::function<bool()> cutsceneControlQuitReady;
        // M110 Part C: the Russian xeen.dat keyboard for DAT title and
        // gameplay input; XEEN.EXE scenes keep the CD keyboard (null).
        std::shared_ptr<const XeenKeyboard> keyboard;
		std::function<std::optional<std::uint64_t>()> displayedInput;
		std::function<std::optional<IndexedFrame>(const PlayerAction &,std::uint64_t)> withDisplayedInput;
		// Native responses retain the concrete frame sampled with their semantic input.
		std::function<std::optional<IndexedFrame>(const PlayerAction &,std::uint64_t,
			const IndexedFrame::Presentation &)> withPresentedInput;
	};
	using IdleFrameHandler = std::function<std::optional<IndexedFrame>()>;

	bool show(const IndexedFrame &frame, const std::string &title) const;
	bool showInteractive(const IndexedFrame &frame, const std::string &title,
		const FrameUpdateHandler &handler,
		const std::function<bool()> &handlesEscape = {},
		const IdleFrameHandler &idle = {},
		const std::function<std::string()> &status = {}) const;
};

} // namespace mmodern

#endif
