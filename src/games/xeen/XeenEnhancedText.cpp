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
}
