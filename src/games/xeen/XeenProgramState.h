#ifndef MMODERN_XEEN_PROGRAM_STATE_H
#define MMODERN_XEEN_PROGRAM_STATE_H
#include "games/xeen/XeenTemplePriceState.h"
#include "games/xeen/XeenMonsterTreasure.h"
#include "games/xeen/XeenWallClock.h"
#include <memory>
#include <optional>
#include <utility>
namespace mmodern {
class XeenAudio;
// Running-program state: one per process, created empty by main and borrowed by
// every gameplay session; never saved. Each member keeps its own revision, so a
// pending-treasure change never invalidates a prepared Temple visit. The games
// layer receives only the treasure staging, never this owner.
struct XeenProgramState {
    explicit XeenProgramState(XeenWallClock clock):wallClock(std::move(clock)),playTimeMark(wallClock.now()) {}
    XeenWallClock wallClock;
    std::uint32_t playTimeMark; // DOS DS:98b0: process lifetime, never restored.
    std::uint32_t playTime(std::uint32_t saved) const {return wallClock.now()-playTimeMark+saved;}
    void resetPlayTime() {playTimeMark=wallClock.now();}
    // M129, approved deviation dev-background-play-time: the counter stands still
    // while an Android application is in the background. The civil clock does not.
    // Both are idempotent; a clock that cannot be read leaves the original count.
    void leaveForeground() {if(!leftAt)leftAt=wallClock.now();}
    void enterForeground() {
        if(const auto left=std::exchange(leftAt,std::nullopt))playTimeMark+=wallClock.now()-*left;
    }
    std::optional<std::uint32_t> leftAt;
    bool darksideIntroSeen=false;
    bool darksideWon=false, worldWon=false;
    bool cloudsWon=false; // Title gate only; never a party completion source.
    bool eventCallSkipped=false; // DOS DS:9756: process lifetime, never saved.
    bool innSongStarted=false; // DOS DS:8d28: process lifetime, never saved.
    unsigned attackWeapon=0; // DS:96ee: process-lifetime rule input, retained across spells and Load/New Game.
    unsigned steppingFx=0; // DAT DS:9775; process presentation state, never saved.
    // DOS DS:97be: the Cast dialog's remembered caster, a party index. BSS, so 0
    // at start; written only by Cast and spell-list F1-F6 and by the Cast
    // fallback scan, never by Load, New Game or the Inn, and never saved.
    std::size_t lastCaster=0;
	XeenTemplePriceState templePrices;
	XeenTreasureStagingState treasure;
 std::shared_ptr<XeenAudio> audio;
};
}
#endif
