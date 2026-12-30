#include "platform/sdl/SdlTouch.h"

#define SDL_MAIN_HANDLED
#include <SDL.h>

#include <iostream>

namespace mmodern {
namespace {
// On the glass: how far outside an original button a touch still reaches it, and how
// far a finger moves before it drags.
constexpr double kReach = 2.5, kStill = 1.5;
// The same where the size of the glass is unknown, in rows of the picture.
constexpr double kReachRows = 5, kStillRows = 3;

SDL_Event mouseEvent(std::uint32_t type, std::uint32_t window, std::pair<int, int> at) {
    SDL_Event event{};
    event.type = type;
    if (type == SDL_MOUSEMOTION) {
        event.motion.windowID = window; event.motion.which = SDL_TOUCH_MOUSEID;
        event.motion.state = SDL_BUTTON_LMASK; event.motion.x = at.first; event.motion.y = at.second;
    } else {
        event.button.windowID = window; event.button.which = SDL_TOUCH_MOUSEID;
        event.button.button = SDL_BUTTON_LEFT; event.button.clicks = 1;
        event.button.state = type == SDL_MOUSEBUTTONDOWN ? SDL_PRESSED : SDL_RELEASED;
        event.button.x = at.first; event.button.y = at.second;
    }
    return event;
}
void keyEvents(const std::vector<ControllerKeyChange> &changes, std::vector<SDL_Event> &events) {
    for (const auto &change : changes) events.push_back(keyChangeEvent(change));
}
void push(std::vector<SDL_Event> &events) {
    for (auto &event : events)
        if (SDL_PushEvent(&event) != 1) std::cerr << "Cannot queue touch input: " << SDL_GetError() << '\n';
}
} // namespace

const std::uint32_t SdlTouch::kCanceled = SDL_TOUCH_MOUSEID - 2;

SdlTouch &SdlTouch::instance() {
    static SdlTouch touch;
    return touch;
}

void SdlTouch::configure(bool enabled) {
    if (!enabled && !enabled_.load()) return;
    // Added again each time: ending SDL's events forgets the watches.
    SDL_DelEventWatch(&SdlTouch::watch, this);
    if (enabled) {
        SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
        SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "0");
        SDL_AddEventWatch(&SdlTouch::watch, this);
    } else {
        SDL_ResetHint(SDL_HINT_TOUCH_MOUSE_EVENTS);
        SDL_ResetHint(SDL_HINT_MOUSE_TOUCH_EVENTS);
        publish(std::nullopt);
        std::lock_guard lock(mutex_);
        fingers_.clear();
        fingerLast_ = false;
    }
    enabled_ = enabled;
}

TouchScreen SdlTouch::measure(const Window &window, int outputWidth, int outputHeight, double millimeter) {
    std::lock_guard lock(mutex_);
    window_ = window;
    const TouchScreen screen{outputWidth, outputHeight, safe_[0], safe_[1], safe_[2], safe_[3], millimeter};
    if (!(screen == screen_)) { screen_ = screen; arrange(); }
    return screen;
}

void SdlTouch::arrange() { layout_ = xeenTouchLayout(screen_, context_, more_); }

bool SdlTouch::outdated(const Finger &finger) const {
    using Holds = Finger::Holds;
    if (finger.holds == Holds::Nothing) return false;
    if (!context_) return true;
    if (finger.holds == Holds::Page) return false;
    if (context_->input.contextId != finger.context) return true;
    if (finger.holds == Holds::Picture) return context_->input.screen != finger.screen; // Another button is there now.
    // A step hides the buttons for a moment, and the held one goes on. Combat keeps the
    // context of exploration, with other commands on the same keys.
    const auto &buttons = layout_.buttons;
    if (buttons.empty() && !context_->dialog) return false;
    return context_->input.screen != finger.screen ||
        std::none_of(buttons.begin(), buttons.end(), [&](const TouchButton &button) { return button.key == finger.key; });
}

void SdlTouch::settle(std::vector<SDL_Event> &events) {
    std::vector<std::int64_t> ended;
    for (const auto &[id, finger] : fingers_) if (outdated(finger)) ended.push_back(id);
    for (const auto id : ended) {
        up(id, 0, 0, true, events);
        fingers_[id]; // Still on the glass, holding nothing.
    }
}

void SdlTouch::publish(std::optional<TouchContext> context) {
    {
        std::lock_guard lock(mutex_);
        if (!context_ || !context || context_->input.contextId != context->input.contextId ||
            context_->input.screen != context->input.screen) more_ = false;
        context_ = std::move(context);
        arrange();
        if (std::none_of(fingers_.begin(), fingers_.end(), [&](const auto &entry) { return outdated(entry.second); })) return;
    }
    // The watch lets go, so that no press of another thread enters the queue between a
    // release and its event. The loop ignores the event itself.
    SDL_Event event{};
    event.type = SDL_USEREVENT; event.user.data1 = this;
    SDL_PushEvent(&event);
    // Without SDL's events there is no watch, and nobody waits for what it would push.
    std::vector<SDL_Event> unheard;
    std::lock_guard lock(mutex_);
    settle(unheard);
}

SdlTouch::Snapshot SdlTouch::snapshot() const {
    std::lock_guard lock(mutex_);
    return {context_, window_, screen_};
}

void SdlTouch::restore(Snapshot snapshot) {
    publish(std::nullopt);
    {
        std::lock_guard lock(mutex_);
        window_ = snapshot.window; screen_ = snapshot.screen;
    }
    publish(std::move(snapshot.context));
}

std::optional<TouchContext> SdlTouch::published() const {
    std::lock_guard lock(mutex_);
    return context_;
}

void SdlTouch::cancelAll(std::vector<SDL_Event> &events) {
    while (!fingers_.empty()) up(fingers_.begin()->first, 0, 0, true, events);
}

SdlTouch::View SdlTouch::view() const {
    std::lock_guard lock(mutex_);
    View view{layout_, {}};
    for (const auto &button : layout_.buttons)
        view.down.push_back(std::any_of(fingers_.begin(), fingers_.end(), [&](const auto &entry) {
            const auto &finger = entry.second;
            return (finger.holds == Finger::Holds::Key || finger.holds == Finger::Holds::Page) && finger.key == button.key;
        }));
    return view;
}

void SdlTouch::safeArea(int left, int top, int right, int bottom) {
    std::lock_guard lock(mutex_);
    safe_ = {left, top, right, bottom};
}

void SdlTouch::cancel(std::int64_t finger) {
    std::lock_guard lock(mutex_);
    canceled_.insert(finger);
}

std::pair<int, int> SdlTouch::windowPoint(double x, double y) const {
    return {std::clamp(int(x * window_.width / screen_.width), 0, std::max(0, window_.width - 1)),
        std::clamp(int(y * window_.height / screen_.height), 0, std::max(0, window_.height - 1))};
}

void SdlTouch::down(std::int64_t id, double x, double y, std::vector<SDL_Event> &events) {
    canceled_.erase(id);
    up(id, x, y, true, events); // A finger whose release was lost.
    fingerLast_ = true;
    auto &finger = fingers_[id];
    finger.x = x; finger.y = y;
    if (!context_ || screen_.width <= 0 || screen_.height <= 0) return;
    const int sw = screen_.width, sh = screen_.height, fw = window_.frameWidth, fh = window_.frameHeight;
    const auto &picture = layout_.picture;
    if (auto point = windowToFrame(int(x), int(y), sw, sh, sw, sh, fw, fh, picture)) {
        for (const auto &[other, held] : fingers_) if (held.holds == Finger::Holds::Picture) return;
        if (fw == 320 && fh == 200) point = xeenTouchPoint(*point, *context_,
            screen_.millimeter > 0 ? std::min(8.0, kReach * screen_.millimeter * fh / picture.height) : kReachRows);
        const auto at = frameToWindow(point->first, point->second, window_.width, window_.height, sw, sh, fw, fh, picture);
        if (!at) return;
        finger.holds = Finger::Holds::Picture;
        finger.press = *at;
        finger.window = window_.id;
        finger.context = context_->input.contextId;
        finger.screen = context_->input.screen;
        events.push_back(mouseEvent(SDL_MOUSEBUTTONDOWN, window_.id, *at));
        return;
    }
    const auto *button = layout_.at(int(x), int(y));
    if (!button) return;
    finger.key = button->key;
    if (!button->key) {
        finger.holds = Finger::Holds::Page;
        more_ = !more_;
        arrange();
        return;
    }
    finger.event = xeenControllerKeyEvent(button->key, context_->input);
    if (!finger.event) return;
    finger.holds = Finger::Holds::Key;
    finger.context = context_->input.contextId;
    finger.screen = context_->input.screen;
    std::vector<ControllerKeyChange> changes;
    SharedHeldKeys::instance().keys->make(*finger.event, changes);
    keyEvents(changes, events);
}

void SdlTouch::motion(Finger &finger, double x, double y, std::vector<SDL_Event> &events) {
    if (finger.holds != Finger::Holds::Picture) return; // A button is held until its finger leaves the glass.
    const double still = screen_.millimeter > 0 ? kStill * screen_.millimeter : kStillRows * layout_.picture.height / 200;
    if (!finger.moved && std::hypot(x - finger.x, y - finger.y) < still) return;
    finger.moved = true;
    events.push_back(mouseEvent(SDL_MOUSEMOTION, finger.window, windowPoint(x, y)));
}

void SdlTouch::up(std::int64_t id, double x, double y, bool canceled, std::vector<SDL_Event> &events) {
    const auto found = fingers_.find(id);
    if (found == fingers_.end()) return;
    const auto finger = found->second;
    fingers_.erase(found);
    if (finger.holds == Finger::Holds::Key) {
        std::vector<ControllerKeyChange> changes;
        SharedHeldKeys::instance().keys->release(*finger.event, changes);
        keyEvents(changes, events);
    } else if (finger.holds == Finger::Holds::Picture) {
        // Without a drag it ends where it began, wherever the margin moved it.
        auto release = mouseEvent(SDL_MOUSEBUTTONUP, finger.window, finger.moved && !canceled ? windowPoint(x, y) : finger.press);
        if (canceled) release.button.which = kCanceled;
        events.push_back(release);
    }
}

// Runs inside SDL_PushEvent, under SDL's recursive watcher lock, on whatever thread
// pushed the event, as SdlController's. What it pushes enters the queue first.
int SdlTouch::watch(void *self, SDL_Event *event) {
    // Losing the focus ends every touch here, in the order of the queue: one that begins
    // after it is another.
    const bool left = event->type == SDL_APP_DIDENTERBACKGROUND ||
        (event->type == SDL_WINDOWEVENT && event->window.event == SDL_WINDOWEVENT_FOCUS_LOST);
    const bool settles = event->type == SDL_USEREVENT && event->user.data1 == self;
    if (!left && !settles && event->type != SDL_FINGERDOWN && event->type != SDL_FINGERUP && event->type != SDL_FINGERMOTION) return 1;
    auto &touch = *static_cast<SdlTouch *>(self);
    // A controller too: its hold of a key must not hide a finger's next press.
    if (left) SdlController::instance().releaseAll();
    std::lock_guard lock(touch.mutex_);
    if (left || settles) {
        std::vector<SDL_Event> events;
        if (left) touch.cancelAll(events); else touch.settle(events);
        push(events);
        return 1;
    }
    const auto &data = event->tfinger;
    const double x = double(data.x) * touch.screen_.width, y = double(data.y) * touch.screen_.height;
    std::vector<SDL_Event> events;
    if (event->type == SDL_FINGERDOWN) touch.down(data.fingerId, x, y, events);
    else if (event->type == SDL_FINGERUP) touch.up(data.fingerId, x, y, touch.canceled_.erase(data.fingerId) != 0, events);
    else if (const auto found = touch.fingers_.find(data.fingerId); found != touch.fingers_.end())
        touch.motion(found->second, x, y, events);
    push(events);
    return 1;
}

} // namespace mmodern
