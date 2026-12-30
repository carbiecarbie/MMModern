#ifndef MMODERN_PLATFORM_SDL_TOUCH_H
#define MMODERN_PLATFORM_SDL_TOUCH_H

#include "platform/sdl/SdlController.h"
#include "platform/sdl/XeenTouchLayout.h"

#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <vector>

union SDL_Event;
struct SDL_Window;

namespace mmodern {

// M129 (approved deviation dev-touch): the process-lifetime owner of the fingers on
// the screen, while the touch option is on. An event watch turns each finger event,
// as it arrives and under the context the loop last published, into the key or the
// left click it stands for; the window's translation, queue, repeat and fences then
// apply unchanged. SDL's own conversions between touch and mouse are off meanwhile.
class SdlTouch {
public:
    static SdlTouch &instance();
    // Called by each loop before its window exists. Off and never on: no SDL call.
    void configure(bool enabled);
    bool enabled() const { return enabled_.load(); }

    // Loop thread: the screen of this window, and its picture within it.
    struct Window { std::uint32_t id = 0; int width = 0, height = 0, frameWidth = 320, frameHeight = 200; };
    TouchScreen measure(const Window &window, int outputWidth, int outputHeight, double millimeter);
    // The loop's context snapshot. What a finger holds under another context or main
    // screen is let go without acting: the finger must press again. nullopt withdraws
    // the snapshot with its window.
    void publish(std::optional<TouchContext> context);
    std::optional<TouchContext> published() const;
    // What a nested window replaces, and gives back when it closes.
    struct Snapshot { std::optional<TouchContext> context; Window window; TouchScreen screen; };
    Snapshot snapshot() const;
    void restore(Snapshot snapshot);

    struct View { TouchLayout layout; std::vector<bool> down; }; // Down, by button.
    View view() const;

    // The last input was a finger: no pointer is drawn.
    bool hidesPointer() const { return enabled_.load() && fingerLast_.load(); }
    void pointerMoved() { fingerLast_ = false; }

    // From any thread. Android: what the camera takes of the screen, in its pixels,
    // and a finger the system took away, before SDL reports it as lifted. Neither calls
    // SDL, whose events may be ending on the loop's thread.
    void safeArea(int left, int top, int right, int bottom);
    void cancel(std::int64_t finger);

    // SDL_MouseButtonEvent::which of a release that must not act.
    static const std::uint32_t kCanceled;

private:
    SdlTouch() = default;
    static int watch(void *self, SDL_Event *event);
    struct Finger {
        enum class Holds { Nothing, Key, Page, Picture } holds = Holds::Nothing;
        unsigned key = 0; // The button's.
        std::optional<ControllerKeyEvent> event;
        std::uint64_t context = 0; // The one pressed under, with its screen.
        MainScreen screen = MainScreen::None;
        std::uint32_t window = 0; // The picture's.
        double x = 0, y = 0; // Where it came down, in output pixels.
        bool moved = false;
        std::pair<int, int> press; // In the window's coordinates.
    };
    // Under the mutex.
    void down(std::int64_t id, double x, double y, std::vector<SDL_Event> &events);
    void motion(Finger &finger, double x, double y, std::vector<SDL_Event> &events);
    void up(std::int64_t id, double x, double y, bool canceled, std::vector<SDL_Event> &events);
    void cancelAll(std::vector<SDL_Event> &events);
    // Lets go of what the published context no longer covers.
    bool outdated(const Finger &finger) const;
    void settle(std::vector<SDL_Event> &events);
    void arrange();
    std::pair<int, int> windowPoint(double x, double y) const;

    std::atomic<bool> enabled_{false}, fingerLast_{false};
    std::mutex &mutex_ = SharedHeldKeys::instance().mutex;
    std::map<std::int64_t, Finger> fingers_;
    std::set<std::int64_t> canceled_; // Their release has not been reported yet.
    std::optional<TouchContext> context_;
    Window window_;
    TouchScreen screen_;
    std::array<int, 4> safe_{};
    TouchLayout layout_;
    bool more_ = false;
};

} // namespace mmodern

#endif
