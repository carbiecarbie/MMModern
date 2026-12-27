#ifndef MMODERN_XEEN_DAMAGE_NUMBERS_H
#define MMODERN_XEEN_DAMAGE_NUMBERS_H
#include "formats/xeen/XeenMonsterAppearance.h"
#include "formats/xeen/XeenSpriteDrawOptions.h"
#include "games/xeen/XeenRecordIdentity.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>
namespace mmodern {
// M124 Enhanced damage numbers (approved deviation dev-enhanced). The places
// that publish an injury or a spell's healing note it here; only the window's overlays read it. No
// rule reads it back, and it is never saved.

// A monster as the last composed scene drew it.
struct XeenDrawnMonster {
    std::uint8_t image=0,frame=0;
    XeenMonsterSpriteKind kind=XeenMonsterSpriteKind::Normal;
    int x=0,y=0;
    XeenSpriteDrawOptions options;
};
// One resolved attack on one victim, with every injury it made there.
struct XeenDamageNumber {
    std::uint64_t operation=0;
    unsigned attack=0;                          // Within the operation.
    std::optional<XeenMonsterIdentity> monster; // Else the member `owner`.
    unsigned owner=0;                           // Roster identity.
    int amount=0;
    bool critical=false;                        // A monster's natural 20 is in it.
    bool healing=false;
    std::optional<XeenDrawnMonster> drawn;      // Where the monster was when hit.
    bool sameVictim(const XeenDamageNumber &other) const {
        return monster.has_value()==other.monster.has_value() && (monster?*monster==*other.monster:owner==other.owner);
    }
};
class XeenDamageNumbers {
public:
    // An operation publishes its injuries once or several times. Its owner holds
    // the number issued here from the first one on; zero is none yet.
    std::uint64_t operation(std::uint64_t &held) noexcept {if(!held)held=++_operation;return held;}
    std::uint64_t operation() noexcept {return ++_operation;}
    // `index` counts the injuries of that attack: one published again counts once.
    void member(std::uint64_t operation,unsigned attack,unsigned owner,unsigned index,int amount,bool critical=false) noexcept {
        XeenDamageNumber number;number.operation=operation;number.attack=attack;number.owner=owner;number.amount=amount;
        number.critical=critical;
        note(number,index);
    }
    // A published spell effect, with the hit points around it.
    void healed(unsigned owner,int before,int after) noexcept {
        if(after<=before)return;
        XeenDamageNumber number;number.operation=operation();number.owner=owner;number.amount=after-before;number.healing=true;
        note(number,0);
    }
    void monster(std::uint64_t operation,XeenMonsterIdentity id,int amount) noexcept {
        XeenDamageNumber number;number.operation=operation;number.monster=id;number.amount=amount;
        for(std::size_t i=0;i<_drawnCount;++i)if(_drawn[i].first==id)number.drawn=_drawn[i].second;
        note(number,0);
    }
    // Each composition reports the monsters it draws.
    void beginScene() noexcept {_drawnCount=0;}
    void drawn(XeenMonsterIdentity id,const XeenDrawnMonster &monster) noexcept {
        if(_drawnCount<_drawn.size())_drawn[_drawnCount++]={id,monster};
    }
    // The numbers noted or increased since the last call, oldest first.
    std::vector<XeenDamageNumber> take() {
        std::vector<XeenDamageNumber> result;
        for(std::size_t i=0;i<_count;++i)if(at(i).pending)result.push_back(at(i).number);
        forget();
        return result;
    }
    // An operation was refused: what it noted since the last call never happened.
    void forget() noexcept {for(std::size_t i=0;i<_count;++i)at(i).pending=false;}
private:
    struct Entry {XeenDamageNumber number;std::uint32_t injuries=0;bool pending=false;};
    // Fixed storage: an injury is noted inside publications that cannot fail.
    // When it is full, the oldest number is lost.
    std::array<Entry,48> _entries{};
    std::size_t _first=0,_count=0;
    std::uint64_t _operation=0;
    std::array<std::pair<XeenMonsterIdentity,XeenDrawnMonster>,26> _drawn{};
    std::size_t _drawnCount=0;
    Entry &at(std::size_t i) noexcept {return _entries[(_first+i)%_entries.size()];}
    void note(const XeenDamageNumber &number,unsigned index) noexcept {
        // One attack makes twelve at most: a natural 20 on each of six members.
        if(index>=32)return;
        const auto bit=std::uint32_t(1)<<index;
        for(std::size_t i=0;i<_count;++i) {
            auto &entry=at(i);
            if(entry.number.operation!=number.operation || entry.number.attack!=number.attack || !entry.number.sameVictim(number))continue;
            if(entry.injuries&bit)return;
            entry.injuries|=bit;entry.number.amount+=number.amount;entry.number.critical|=number.critical;entry.pending=true;
            return;
        }
        if(_count==_entries.size())_first=(_first+1)%_entries.size();else ++_count;
        at(_count-1)={number,bit,true};
    }
};
// The one list of a running game, shared by its World, the candidate worlds of
// Events and transitions, and the retained drawing states. Declaring the copy
// keeps a moved-from presentation attached to it.
class XeenSharedDamageNumbers {
public:
    XeenSharedDamageNumbers():_numbers(std::make_shared<XeenDamageNumbers>()) {}
    XeenSharedDamageNumbers(const XeenSharedDamageNumbers &)=default;
    XeenSharedDamageNumbers &operator=(const XeenSharedDamageNumbers &)=default;
    XeenDamageNumbers &operator*() const noexcept {return *_numbers;}
private:
    std::shared_ptr<XeenDamageNumbers> _numbers;
};
}
#endif
