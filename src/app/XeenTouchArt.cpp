#include "app/XeenTouchArt.h"

#include "games/xeen/CloudsUiComposer.h"
#include "formats/xeen/XeenAssetSource.h"
#include "games/xeen/XeenCharacterRules.h"
#include "platform/sdl/SdlTouchPanel.h"
#include "platform/sdl/SdlWindow.h"

#include <iostream>

namespace mmodern {
std::shared_ptr<const TouchArt> xeenComposeTouchArt(const GameInstallation &installation) {
    XeenAssetSource assets(installation, 320, 200);
    const CloudsUiComposer composer;
    const XeenPartyState nobody;
    composer.loadBackground(assets);
    composer.drawInterface(assets, nobody, {});
    CloudsUiComposer::drawBorder(nobody, [&](const char *name, unsigned frame, int x, int y) { assets.drawSprite(name, frame, x, y); });
    const auto main = assets.snapshot();
    auto combat = main;
    composer.drawCombatButtons(assets, combat);
    return std::make_shared<const TouchArt>(TouchArt{main, combat, XeenFontFormat(assets.readArchiveResource("fnt"), assets.language())});
}
void xeenLoadTouchArt(const GameInstallation &installation) {
    if (!SdlWindow::touchSetting()) return;
    try {
        SdlWindow::useTouchArt(xeenComposeTouchArt(installation));
    } catch (const std::exception &error) {
        std::cerr << "Touch buttons unavailable: " << error.what() << '\n';
    }
}
}
