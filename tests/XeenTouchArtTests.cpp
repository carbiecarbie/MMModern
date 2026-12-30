// Original data: the touch panels, composed from the player's files (M129).
#include "app/XeenTouchArt.h"
#include "formats/xeen/XeenAssetSource.h"
#include "formats/xeen/XeenMonsterFormat.h"
#include "platform/sdl/SdlTouchPanel.h"
#include "XeenTestInstallation.h"

#include <iostream>
#include <set>
#include <stdexcept>

using namespace mmodern;

namespace {
void check(bool value, const std::string &message) { if (!value) throw std::runtime_error(message); }

// Every name of both sides is written whole on one plaque of three, on real phones
// with and without a camera at the side.
void names(const TouchArt &art, XeenAssetSource &assets) {
    std::set<std::string> all;
    for (const auto side : {XeenSide::Clouds, XeenSide::Darkside}) {
        const auto bytes = assets.readMonsterStatistics(side);
        check(bool(bytes), "missing monster statistics");
        for (const auto &monster : XeenMonsterFormat::parse(*bytes)) if (!monster.name().empty()) all.insert(monster.name());
    }
    check(all.size() > 80, "too few names: " + std::to_string(all.size()));
    int narrowest = 0;
    for (const auto &name : all) {
        TouchContext context;
        context.input.screen = MainScreen::Combat;
        context.foes = {name, name, name};
        for (const auto &screen : {TouchScreen{3120, 1440, 110, 0, 0, 0, 19.7}, {3120, 1440, 0, 0, 0, 0, 19.7}, {2340, 1080, 90, 0, 0, 0, 15.8},
                {2400, 1080, 0, 0, 90, 0, 15.8}, {2160, 1080, 0, 0, 0, 0, 15.8}, {1920, 1080, 0, 0, 0, 0, 15.8}, {2520, 1080, 100, 0, 0, 0, 15.8}}) {
            const auto layout = xeenTouchLayout(screen, context, false);
            int plaques = 0;
            for (const auto &button : layout.buttons) if (button.kind == TouchButton::Kind::Plaque) {
                ++plaques;
                check(xeenTouchNameFits(art, name, button.width), "does not fit " + std::to_string(screen.width) + "x" + std::to_string(screen.height) + ": " + name);
            }
            check(plaques == 3, "three plaques: " + name);
        }
        int width = 24;
        while (width < 200 && !xeenTouchNameFits(art, name, width)) ++width;
        narrowest = std::max(narrowest, width);
    }
    std::cout << all.size() << " names fit; the narrowest plaque for all is " << narrowest << '\n';
}

// Both panels are drawn at the sizes of real screens, whole and opaque.
void panels(const TouchArt &art) {
    for (const auto &[width, height] : {std::pair{3120, 1440}, {2400, 1080}, {1920, 1080}, {2560, 1600}})
        for (const auto screen : {MainScreen::Exploration, MainScreen::Combat}) {
            TouchContext context;
            context.input.screen = screen;
            if (screen == MainScreen::Combat) context.foes = {"Ninja", "Barbarian", ""};
            const SdlTouch::View view{xeenTouchLayout({width, height, 0, 0, 0, 0, 0}, context, false), {}};
            if (view.layout.panelWidth <= 0) continue;
            auto drawn = view;
            drawn.down.assign(view.layout.buttons.size(), false);
            for (const bool right : {false, true}) {
                const auto image = xeenTouchPanel(art, drawn, right);
                check(image.width == view.layout.panelWidth && image.height == view.layout.panelHeight, "panel size");
                std::set<std::uint32_t> colors;
                for (const auto pixel : image.pixels) { check(pixel >> 24 == 255, "a hole in the panel"); colors.insert(pixel); }
                check(colors.size() > 100, "an empty panel");
            }
        }
}
}

int main(int argc, char **argv) {
    try {
        check(argc == 2, "usage: test <installation>");
        const auto installation = xeenTestInstallationDetector().detect(std::filesystem::u8path(argv[1]));
        check(bool(installation), "installation not found");
        const auto art = xeenComposeTouchArt(*installation);
        XeenAssetSource assets(*installation, 320, 200);
        names(*art, assets);
        panels(*art);
        std::cout << "Touch panel art passed\n";
        return 0;
    } catch (const std::exception &error) { std::cerr << error.what() << '\n'; return 1; }
}
