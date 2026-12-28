// M127: the pictures and the timing of a smooth turn, on a software renderer.
#include "platform/sdl/SdlTurn.h"
#include "platform/sdl/SdlWindow.h"
#include "core/InputContext.h"
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace mmodern;
namespace {
using View = SceneView;
constexpr std::uint64_t ms = 1000000, D = SdlTurn::duration;
constexpr int scale = 2;
constexpr std::uint8_t outside = 245;
void check(bool value, const std::string &message) { if (!value) throw std::runtime_error(message); }

// A view of one color per side of the room and per third of its width, behind a
// border one pixel wide that has the color of the view's first third. What the
// border hides in the last row and column is not part of the scene.
IndexedFrame frame(unsigned direction, std::uint64_t place = 7) {
    IndexedFrame f(320, 200, std::vector<std::uint8_t>(64000, 250));
    for (int i = 0; i < 256; ++i) f.palette[i * 3] = f.palette[i * 3 + 1] = f.palette[i * 3 + 2] = std::uint8_t(i);
    auto scene = std::make_shared<SceneView>();
    scene->place = place; scene->direction = direction;
    for (int y = 0; y < View::height; ++y) for (int x = 0; x < View::width; ++x) {
        const bool border = !x || !y || x == View::width - 1 || y == View::height - 1;
        const std::uint8_t inside = std::uint8_t(10 + direction * 30 + x / 72 * 10);
        const std::uint8_t shown = border ? 10 + direction * 30 : inside;
        scene->pixels.push_back(x == View::width - 1 || y == View::height - 1 ? outside : shown);
        scene->covered.push_back(border);
        f.pixels[(View::top + y) * 320 + View::left + x] = shown;
    }
    f.scene = scene;
    return f;
}
std::vector<std::uint32_t> uploaded(const IndexedFrame &f) {
    std::vector<std::uint32_t> out;
    for (const auto p : f.pixels) out.push_back(0xff000000u | f.palette[p * 3] << 16 | f.palette[p * 3 + 1] << 8 | f.palette[p * 3 + 2]);
    return out;
}

struct Screen {
    SDL_Surface *surface = SDL_CreateRGBSurfaceWithFormat(0, 320 * scale, 200 * scale, 32, SDL_PIXELFORMAT_ARGB8888);
    SDL_Renderer *renderer = surface ? SDL_CreateSoftwareRenderer(surface) : nullptr;
    SdlTurn turn;
    IndexedFrame shown;
    Screen() { check(renderer, "software renderer"); }
    ~Screen() { turn.end(); SDL_DestroyRenderer(renderer); SDL_FreeSurface(surface); }
    void show(const IndexedFrame &next, std::uint64_t now) {
        if (shown.isValid()) turn.show(shown, next, now);
        shown = next;
        turn.cover(shown, uploaded(shown));
    }
    // One value per game pixel of a row, or -1 where its output pixels differ.
    std::vector<int> row(std::uint64_t now, int y) {
        const auto pixels = uploaded(shown);
        SDL_Texture *texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, 320, 200);
        SDL_UpdateTexture(texture, nullptr, pixels.data(), 1280);
        const SDL_Rect whole{0, 0, 320 * scale, 200 * scale};
        SDL_RenderCopy(renderer, texture, nullptr, &whole);
        if (turn.active(now)) check(turn.draw(renderer, whole, scale, now), "drawing");
        SDL_RenderFlush(renderer);
        SDL_DestroyTexture(texture);
        std::vector<int> out;
        const auto *line = reinterpret_cast<const std::uint32_t *>(static_cast<const char *>(surface->pixels) + y * scale * surface->pitch);
        for (int x = 0; x < 320; ++x) out.push_back(line[x * scale] == line[x * scale + 1] ? int(line[x * scale] & 255) : -1);
        return out;
    }
    // Which side of the room is at that place: its direction, or -1.
    // Asking about a time after the end would end the turn.
    int side(std::uint64_t now, int x, int y = 74) { const int v = row(now, y)[x]; return v < 10 || v >= 130 ? -1 : (v - 10) / 30; }
};

void pictures() {
    for (const int turned : {1, 3}) {
        Screen s;
        const auto before = frame(0), after = frame(unsigned(turned));
        s.show(before, 0);
        check(!s.turn.active(0), "the first frame does not turn");
        s.show(after, 100 * ms);
        // The start and the end are the two original pictures, but for the border,
        // which is the new frame's from the start.
        const auto first = s.row(100 * ms, 74), last = s.row(100 * ms + D - 1, 74);
        for (int x = View::left + 1; x < View::left + View::width - 1; ++x) {
            if ((x - View::left) % 72 < 2 || (x - View::left) % 72 > 70) continue;
            check(first[x] == before.pixels[74 * 320 + x], "the turn starts at the old view");
            check(last[x] == after.pixels[74 * 320 + x], "the turn ends at the new view");
        }
        for (const std::uint64_t at : {0, 20, 55, 90}) {
            for (const int y : {0, 7, 8, 139, 140, 199}) {
                const auto line = s.row(100 * ms + at * ms, y);
                for (int x = 0; x < 320; ++x) check(line[x] == after.pixels[y * 320 + x], "outside the view and on its border nothing moves");
            }
            const auto line = s.row(100 * ms + at * ms, 74);
            check(line[View::left] == after.pixels[74 * 320 + View::left] && line[View::left + View::width - 1] == after.pixels[74 * 320 + View::left + View::width - 1],
                "a border of the scene's color stays");
            for (const int y : {9, 74, 138}) for (const int value : s.row(100 * ms + at * ms, y))
                check(value != outside, "what the border hides never shows between the views");
        }
        // Halfway each view has its half: to the right the new one enters there.
        const int left = turned == 1 ? 0 : turned, right = turned == 1 ? turned : 0;
        check(s.side(100 * ms + D / 2, 40) == left && s.side(100 * ms + D / 2, 190) == right, "the new view enters from its side");
        // No gap above or below the pictures.
        for (const int y : {9, 138}) for (const int x : {40, 100, 130, 190})
            check(s.side(100 * ms + D / 3, x, y) >= 0, "the views fill the height");
        // Last: asking for the end ends the turn.
        const auto rest = s.row(100 * ms + D, 74);
        for (int x = 0; x < 320; ++x) check(rest[x] == after.pixels[74 * 320 + x], "at rest only the new frame shows");
    }
}

void changes() {
    const auto start = [](Screen &s) { s.show(frame(0), 0); s.show(frame(1), 100 * ms); check(s.turn.active(100 * ms), "a turn starts"); };
    { Screen s; start(s); s.show(frame(1, 8), 110 * ms); check(!s.turn.active(110 * ms), "a move ends the turn"); }
    { Screen s; start(s); auto plain = frame(1); plain.scene.reset(); s.show(plain, 110 * ms); check(!s.turn.active(110 * ms), "another screen ends the turn"); }
    { Screen s; s.show(frame(0), 0); s.show(frame(2), 1 * ms); check(!s.turn.active(1 * ms), "a half turn is not shown"); }
    { Screen s; s.show(frame(0), 0); s.show(frame(1, 8), 1 * ms); check(!s.turn.active(1 * ms), "a turn into another place is not shown"); }
    { Screen s; start(s); s.turn.end(); check(!s.turn.active(100 * ms), "a turn can be ended"); }
    { // A new picture of the same view, with a message over it, does not restart it.
        Screen s; start(s);
        auto next = frame(1);
        for (int x = 60; x < 80; ++x) next.pixels[74 * 320 + x] = 200;
        s.show(next, 130 * ms);
        const auto line = s.row(140 * ms, 74);
        for (int x = 60; x < 80; ++x) check(line[x] == 200, "a message does not move");
        check(s.turn.active(100 * ms + D - 1) && !s.turn.active(100 * ms + D), "the turn keeps its time");
    }
}

void heldTurns() {
    // On time, early and late by less than the tolerance: one steady rotation.
    for (const int slip : {-10, 0, 10}) {
        Screen s; s.show(frame(0), 0); s.show(frame(1), 100 * ms);
        const auto second = 100 * ms + D + std::uint64_t(slip * std::int64_t(ms));
        if (slip > 0) check(!s.turn.active(second - 1), "the first turn is over");
        s.show(frame(2), second);
        if (slip < 0) check(s.side(second, 180) == 1 && s.side(second, 40) == 1, "an early turn waits for the first");
        check(s.side(100 * ms + D + D / 2, 40) == 1 && s.side(100 * ms + D + D / 2, 190) == 2, "the second turn continues the first");
        check(!s.turn.active(100 * ms + 2 * D), "both take twice the time");
    }
    { // After a pause it starts from its own beginning.
        Screen s; s.show(frame(0), 0); s.show(frame(1), 100 * ms); s.turn.active(100 * ms + D);
        s.show(frame(2), 200 * ms + D);
        check(s.turn.active(200 * ms + 2 * D - 1) && !s.turn.active(200 * ms + 2 * D), "a later turn has its own time");
    }
    { // Back at once: the new turn takes over.
        Screen s; s.show(frame(0), 0); s.show(frame(1), 100 * ms); s.show(frame(0), 190 * ms);
        check(s.side(190 * ms, 100) == 1 && s.turn.active(190 * ms + D - 1) && !s.turn.active(190 * ms + D), "the opposite turn starts at once");
    }
    { // Turns far too fast for the pictures never fall behind.
        Screen s; s.show(frame(0), 0);
        std::uint64_t now = 100 * ms;
        for (unsigned i = 1; i < 40; ++i, now += 20 * ms) s.show(frame(i % 4), now);
        check(!s.turn.active(now + 2 * D), "fast turns catch up");
    }
}

// For the picture filters: the same picture at the game's size.
void filtered() {
    Screen s; s.show(frame(0), 0); s.show(frame(1), 100 * ms);
    const auto pixels = uploaded(s.shown);
    SDL_Texture *texture = SDL_CreateTexture(s.renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, 320, 200);
    SDL_UpdateTexture(texture, nullptr, pixels.data(), 1280);
    SDL_Texture *flat = s.turn.flatten(s.renderer, texture, 100 * ms + D / 2);
    int width = 0, height = 0;
    check(flat && SDL_QueryTexture(flat, nullptr, nullptr, &width, &height) == 0 && width == 320 && height == 200, "the filter's picture");
    check(!SDL_GetRenderTarget(s.renderer), "the window is the target again");
    SDL_SetRenderTarget(s.renderer, flat);
    std::vector<std::uint32_t> out(64000);
    check(SDL_RenderReadPixels(s.renderer, nullptr, SDL_PIXELFORMAT_ARGB8888, out.data(), 1280) == 0, "reading");
    SDL_SetRenderTarget(s.renderer, nullptr);
    const auto at = [&](int x, int y) { return int(out[y * 320 + x] & 255); };
    check(at(40, 74) >= 10 && at(40, 74) < 40 && at(190, 74) >= 40 && at(190, 74) < 70, "the filter gets the turning views");
    check(at(4, 4) == 250 && at(8, 74) == 40 && at(300, 190) == 250, "the filter gets the still screen");
    SDL_DestroyTexture(texture);
}

void altF11() {
    SDL_Event e{};
    e.type = SDL_KEYDOWN; e.key.keysym.sym = SDLK_F11; e.key.keysym.mod = KMOD_LALT; SDL_PushEvent(&e);
    e.type = SDL_KEYUP; SDL_PushEvent(&e);
}

// The window in real time: a turn's pictures are not cycles of the game, and the
// original picture is on the screen before the window waits for the next one.
// Every frame carries its view; only the setting decides. Alt+F11 can change it
// right before the turn, and stop a turn halfway. Returns whether the picture was
// looked at in time, which a busy computer can prevent.
bool window(bool smooth, bool filtered, bool switched = false, bool stopped = false) {
    SdlWindow::useSmoothTurning(smooth != switched);
    const auto now = [] { return SdlWindow::presentationNanoseconds(); };
    constexpr std::uint64_t rest = 400 * ms;
    unsigned presented = 0, cycles = 0, actions = 0, moving = 0;
    std::uint64_t turned = 0, deadline = now() + 200 * ms;
    bool pressed = false, ended = false;
    unsigned still = 0, off = 0;
    const auto picture = [](const IndexedFrame &f) { return f; };
    const auto shown = [](int x) {
        SDL_Renderer *renderer = nullptr;
        for (Uint32 id = 1; id < 64 && !renderer; ++id) if (SDL_Window *found = SDL_GetWindowFromID(id)) renderer = SDL_GetRenderer(found);
        int w = 0, h = 0; std::uint32_t pixel = 0;
        check(renderer && SDL_GetRendererOutputSize(renderer, &w, &h) == 0, "the window's picture");
        const SDL_Rect at{(2 * x + 1) * w / 640, h * 149 / 400, 1, 1};
        check(SDL_RenderReadPixels(renderer, &at, SDL_PIXELFORMAT_ARGB8888, &pixel, 4) == 0, "reading the window");
        const int value = int(pixel & 255); return value < 10 || value >= 130 ? -1 : (value - 10) / 30;
    };
    SdlWindow::FrameUpdateHandler handler = [&](const PlayerAction &action) -> std::optional<IndexedFrame> {
        check(std::get<NavigationAction>(action) == NavigationAction::TurnRight, "the turn's action");
        turned = now(); deadline = turned + rest; presented = cycles = 0;
        return picture(frame(++actions));
    };
    handler.nextPresentationDeadline = [&] { return std::optional<std::uint64_t>{deadline}; };
    handler.inputContext = [](const auto &) { return InputContext{1, true, true, MainScreen::Exploration}; };
    handler.framePresented = [&](const auto &) { ++presented; };
    SDL_TimerID timer = 0;
    const bool ok = SdlWindow().showInteractive(picture(frame(0)), "Smooth turning", handler, {}, [&]() -> std::optional<IndexedFrame> {
        ++cycles;
        SDL_Event e{};
        if (!pressed && now() >= deadline) {
            pressed = true;
            if (switched) altF11();
            e.type = SDL_KEYDOWN; e.key.keysym.sym = SDLK_RIGHT; SDL_PushEvent(&e); e.type = SDL_KEYUP; SDL_PushEvent(&e);
            // One event halfway wakes the window, as moving the mouse would.
            deadline = now() + 1000 * ms;
            timer = stopped ? SDL_AddTimer(45, [](Uint32 interval, void *) -> Uint32 {
                    if (interval == 45) { altF11(); return 25; }
                    SDL_Event wake{}; wake.type = SDL_USEREVENT; SDL_PushEvent(&wake); return 0;
                }, nullptr) :
                SDL_AddTimer(55, [](Uint32, void *) -> Uint32 { SDL_Event wake{}; wake.type = SDL_USEREVENT; SDL_PushEvent(&wake); return 0; }, nullptr);
        } else if (turned && !ended) {
            const auto passed = now() - turned;
            // The first cycle after the switch still has the picture before it.
            if (stopped && !SdlWindow::smoothTurning() && ++off > 1 && passed < 100 * ms) {
                ++still;
                check(shown(40) == 1 && shown(190) == 1, "switching it off ends the turn");
            }
            if (!stopped && passed > 30 * ms && passed < 80 * ms && !filtered) {
                ++moving;
                check(shown(40) == (smooth ? 0 : 1) && shown(190) == 1, "halfway the window shows both views");
            }
            if (now() >= deadline) {
                ended = true;
                if (!filtered) check(shown(40) == 1 && shown(190) == 1, "the window rests on the original picture");
                e.type = SDL_QUIT; SDL_PushEvent(&e);
            }
        }
        return {};
    });
    SDL_RemoveTimer(timer);
    check(ok && actions == 1 && ended, "the window turns once");
    check(SdlWindow::smoothTurning() == (smooth && !stopped), "Alt+F11 changes the setting");
    // The turn, the key's release, the event halfway and the deadline.
    check(cycles <= 8u + 2 * stopped && presented <= 8u + 2 * stopped, "a turn's pictures run no cycle of the game: " + std::to_string(cycles));
    std::cout << (smooth ? "smooth" : "original") << (filtered ? ", filtered" : "") << ": " << cycles << " cycles, " << presented
        << " presented, " << moving << " looked at halfway, " << still << " after stopping\n";
    return filtered || (stopped ? still : moving);
}
void seen(bool smooth, bool switched, bool stopped) {
    for (int attempt = 0; attempt < 5; ++attempt) if (window(smooth, false, switched, stopped)) return;
    throw std::runtime_error("the turn was never looked at in time");
}
}
int main(int, char **) {
    try {
        SDL_SetMainReady();
        SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
        check(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) == 0, "SDL");
        pictures(); changes(); heldTurns(); filtered();
        for (const auto filter : {PictureFilter::Off, PictureFilter::CrtVga}) {
            SdlWindow::usePictureFilter(filter);
            for (const bool smooth : {false, true}) {
                if (filter == PictureFilter::Off) seen(smooth, false, false);
                else window(smooth, true);
            }
        }
        SdlWindow::usePictureFilter(PictureFilter::Off);
        for (const bool smooth : {false, true}) seen(smooth, true, false);
        seen(true, false, true);
        SDL_Quit();
        std::cout << "Smooth turning passed\n";
        return 0;
    } catch (const std::exception &error) { std::cerr << error.what() << '\n'; return 1; }
}
