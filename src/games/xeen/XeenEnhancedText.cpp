#include "games/xeen/XeenEnhancedText.h"
#include <array>
#include <stdexcept>
#include <string_view>
namespace mmodern {
namespace {
struct Words { XeenEnhancedText id; const char *english; const char *russian; };
using T=XeenEnhancedText;
constexpr Words kWords[]{
    {T::Interface,"Interface:","Интерфейс:"},
    {T::Enhanced,"Enhanced","Улучшенный"},
    {T::Original,"Original","Оригинал"},
    {T::Sound,"Sound:","Звук:"},
    {T::Stereo,"FM Stereo","FM стерео"},
    {T::Mono,"FM Mono","FM моно"},
    {T::Speaker,"PC FX","ПК эфф."},
    {T::Silent,"Silent","Без звука"},
    {T::Turning,"Turning:","Поворот:"},
    {T::Smooth,"Smooth","Плавный"},
    {T::Equip,"Equip","Надеть"},
    {T::Give,"Give","Отдать"},
    {T::WrongClass,"Wrong class","Не тот класс"},
    {T::Cursed,"Cursed","Проклято"},
    {T::TwoRings,"Two rings worn","Уже два кольца"},
    {T::TwoMedals,"Two medals worn","Уже две медали"},
    {T::PackFull,"Pack full","Нет места"},
    {T::NotNow,"Cannot give now","Сейчас нельзя"},
    {T::NotWearable,"Cannot be worn","Не надевается"},
    {T::AlreadyWorn,"Already worn","Уже надето"},
    {T::ThisOne,"This one","Этот"},
    {T::Equipped,"Equipped","Надето"},
    {T::Change,"Change","Разница"},
    {T::ToHit,"To Hit","Меткость"},
    {T::Damage,"Damage","Урон"},
    {T::Elemental,"Elemental","Стихии"},
    {T::Resistance,"Resistance","Защита"},
    {T::ArmorClass,"Armor Class","Класс защиты"},
    {T::Attributes,"Attributes","Свойства"},
    {T::Special,"Special","Особое"},
    {T::Classes,"Classes:","Классы:"},
    {T::EquippedNow,"Equipped now:","Сейчас надето:"},
    {T::Wait,"Wait","Ждать"},
    {T::Map,"Map","Карта"},
    {T::Auto,"Auto","Авто"},
    {T::Automap,"Automap","Автокарта"},
    {T::Repeat,"Repeat","Снова:"},
    {T::SpellInfo,"Info","Что"}, // Its first letter is the main screen's Info key.
    {T::SpellCost,"Cost","Цена"},
    {T::SpellPoints,"SP","маны"},
    {T::Gems,"gems","самоцв."},
    {T::Heals,"Heals","Лечит"},
    {T::UpTo,"up to","до"},
    {T::Shoot,"Shoot","Стрелять"},
    {T::Cast,"Cast","Колдовать"},
    {T::Rest,"Rest","Отдых"},
    {T::Bash,"Bash","Выбить"},
    {T::Dismiss,"Dismiss","Отпустить"},
    {T::Quests,"Quests","Задания"},
    {T::Info,"Info","Сведения"},
    {T::QuickReference,"Quick Reference","Вся партия"},
    {T::ControlPanel,"Control Panel","Панель"},
    {T::QuickFight,"Quick Fight","Быстрый бой"},
    {T::Attack,"Attack","Атака"},
    {T::Use,"Use","Применить"},
    {T::Run,"Run","Бежать"},
    {T::Block,"Block","Защита"},
    {T::QuickFightOptions,"Quick Fight Options","Настройка боя"},
    {T::TurnLeft,"Turn left","Налево"},
    {T::Forward,"Forward","Вперед"},
    {T::TurnRight,"Turn right","Направо"},
    {T::StepLeft,"Step left","Шаг влево"},
    {T::Back,"Back","Назад"},
    {T::StepRight,"Step right","Шаг вправо"},
    {T::Left,"Left","Влево"},
    {T::Up,"Up","Вверх"},
    {T::Right,"Right","Вправо"},
    {T::Down,"Down","Вниз"},
    {T::Light,"Light","Свет"},
    {T::Levitate,"Levitate","Левитация"},
    {T::WalkOnWater,"Walk on Water","Хожд. по воде"},
    {T::Clairvoyance,"Clairvoyance","Ясновиденье"},
    {T::Bless,"Bless","Благословение"},
    {T::Heroism,"Heroism","Мужество"},
    {T::HolyBonus,"Holy Bonus","Святой дар"},
    {T::PowerShield,"Power Shield","Силовой щит"},
    {T::FireResistance,"Fire Resist","Защита: огонь"},
    {T::ElectricityResistance,"Elec. Resist","Защита: гром"},
    {T::ColdResistance,"Cold Resist","Защита: холод"},
    {T::PoisonResistance,"Poison Resist","Защита: яд"},
    {T::SpellsLast,"Spells last until 5:00a or a rest","Чары действуют до 5:00 или до отдыха"},
};
// UTF-8 to cp866, for the Russian letters above.
std::string cp866(std::string_view utf8) {
    std::string result;
    for(std::size_t i=0;i<utf8.size();++i) {
        const auto byte=static_cast<unsigned char>(utf8[i]);
        if(byte<0x80) {result+=char(byte);continue;}
        if((byte&0xe0)!=0xc0 || i+1>=utf8.size())throw std::logic_error("Enhanced text outside cp866");
        const unsigned code=(byte&0x1fu)<<6|(static_cast<unsigned char>(utf8[++i])&0x3fu);
        if(code>=0x410 && code<=0x43f)result+=char(code-0x410+0x80);
        else if(code>=0x440 && code<=0x44f)result+=char(code-0x440+0xe0);
        else throw std::logic_error("Enhanced text outside cp866");
    }
    return result;
}
using Table=std::array<std::string,std::size(kWords)>;
Table table(bool russian) {
    Table result;
    for(const auto &word:kWords)result.at(std::size_t(word.id))=russian?cp866(word.russian):word.english;
    return result;
}
}
const std::string &xeenEnhancedText(XeenLanguage language,XeenEnhancedText id) {
    static const Table english=table(false),russian=table(true);
    return (language==XeenLanguage::Russian?russian:english).at(std::size_t(id));
}
std::string xeenCorrectedSpellText(XeenLanguage language,unsigned spell,std::string text) {
    // Deadly Swarm deals 40, Moon Ray heals a draw of 1 to 30 and Star Burst is
    // fire (docs/rules/magic.md). The rest of each sentence stays the program's.
    struct Correction {unsigned spell; const char *from[2]; const char *to[2];};
    constexpr Correction corrections[]{
        {14,{" 25 "," 25 "},{" 40 "," 40 "}},
        {48,{"member of 30 ","отряда 30 "},{"member of 1 to 30 ","отряда от 1 до 30 "}},
        {63,{"Physical","Физического"},{"Fire","Огненного"}},
    };
    const unsigned column=language==XeenLanguage::Russian;
    for(const auto &entry:corrections)if(entry.spell==spell) {
        const auto from=cp866(entry.from[column]);const auto at=text.find(from);
        if(at!=std::string::npos && text.find(from,at+1)==std::string::npos)text.replace(at,from.size(),cp866(entry.to[column]));
    }
    return text;
}
}
