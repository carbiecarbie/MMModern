#include "formats/xeen/XeenDosText.h"
#include <algorithm>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>

namespace mmodern {
namespace {
constexpr std::size_t kLoadBase=0x56c0, kDataBase=0x4d890;
constexpr unsigned kDataSegment=0x481d;
// Russian Darkside program (identified by size and CRC-32): its data segment
// and the overflow segments its translators appended after the load image's
// data, which only far pointers reach.
constexpr std::size_t kRussianLoadBase=0x5470, kRussianDataBase=0x4c290;
constexpr unsigned kRussianDataSegment=0x46e2, kRussianOverflowSegment=0x56ea;
constexpr std::size_t kTokenLimit=512, kOutputLimit=65536;
[[noreturn]] void malformed(const std::string &detail,XeenLanguage language=XeenLanguage::English) {
 throw std::invalid_argument(std::string("Unsupported or malformed ")+(language==XeenLanguage::Russian?"Russian":"English")+" DOS UI module: "+detail);
}
unsigned word(const std::vector<std::uint8_t> &b,std::size_t at,XeenLanguage language=XeenLanguage::English) {
 if(at>b.size() || b.size()-at<2)malformed("truncated word",language);
 return b[at]|(unsigned(b[at+1])<<8);
}
std::string formatArguments(std::string_view text,XeenLanguage language=XeenLanguage::English) {
 std::string result;
 for(std::size_t i=0;i<text.size();++i)if(text[i]=='%') {
  if(++i==text.size())malformed("truncated format argument",language);
  if(text[i]=='%')continue;
  const auto begin=i;
  if(text[i]=='+')++i;
  unsigned width=0;
  while(i<text.size() && text[i]>='0' && text[i]<='9') {
   width=width*10+unsigned(text[i++]-'0');if(width>32)malformed("format width",language);
  }
  if(i<text.size() && text[i]=='l')++i;
  if(i==text.size() || std::string_view("sduic").find(text[i])==std::string_view::npos)malformed("format conversion",language);
  if(!result.empty())result+=',';
  result+=text.substr(begin,i-begin+1);
 }
 return result;
}
struct LoadImage {std::size_t size;std::set<std::size_t> relocated;};
LoadImage loadImage(const std::vector<std::uint8_t> &bytes,std::size_t loadBase,XeenLanguage language) {
 if(bytes.size()<28 || bytes.size()>1024*1024 || word(bytes,0,language)!=0x5a4d)malformed("MZ header",language);
 const auto last=word(bytes,2,language),pages=word(bytes,4,language),relocations=word(bytes,6,language);
 const std::size_t load=std::size_t(word(bytes,8,language))*16,relocationTable=word(bytes,24,language);
 if(!pages || last>511)malformed("MZ image length",language);
 const std::size_t image=std::size_t(pages)*512-(last?512-last:0);
 if(image!=bytes.size() || load!=loadBase || load>=image ||
    relocationTable<28 || relocationTable>load || relocations>(load-relocationTable)/4)
  malformed("packed or incompatible MZ load image/relocations",language);
 const std::size_t loaded=image-load;
 const unsigned minimum=word(bytes,10,language),maximum=word(bytes,12,language);
 const std::size_t entry=std::size_t(word(bytes,22,language))*16+word(bytes,20,language);
 // SS may refer to allocated memory beyond the load image; no module is run.
 const std::size_t allocation=(loaded+15)/16*16+std::size_t(maximum)*16;
 const std::size_t stack=std::size_t(word(bytes,14,language))*16+word(bytes,16,language);
 if(minimum>maximum || entry>=loaded || stack>allocation)malformed("MZ entry/allocated stack bounds",language);
 LoadImage result{image,{}};
 for(unsigned i=0;i<relocations;++i) {
  const auto at=relocationTable+i*4;
  const std::size_t target=load+std::size_t(word(bytes,at+2,language))*16+word(bytes,at,language);
  if(target<load || target>image || image-target<2 || !result.relocated.insert(target).second)malformed("relocation extent/duplicate",language);
 }
 return result;
}
// Button tables share one check in both programs.
std::vector<XeenDosText::Button> buttonTable(const std::vector<std::uint8_t> &bytes,std::size_t image,
  const XeenDosText::ButtonLayout &layout,XeenLanguage language) {
 std::vector<XeenDosText::Button> buttons;
 for(unsigned i=0;i<layout.count;++i) {
  for(const auto at:{layout.y,layout.width,layout.height,layout.key,layout.painted})
   if(at+i>=image)malformed("button table extent",language);
  XeenDosText::Button button{word(bytes,layout.x+i*2,language),bytes[layout.y+i],bytes[layout.width+i],bytes[layout.height+i],bytes[layout.key+i],bytes[layout.painted+i]!=0,i};
  if(button.x>=320 || button.y>=200 || !button.width || !button.height || button.x+button.width>320 || button.y+button.height>200 || !button.key || bytes[layout.painted+i]>1)
   malformed(std::string(layout.name)+" button bounds/key/paint",language);
  buttons.push_back(button);
 }
 // Title has a second non-World table following its terminator; the other
 // admitted tables end exactly at their sentinel.
 if(word(bytes,layout.x+layout.count*2,language)!=65535)malformed("button table sentinel",language);
 return buttons;
}
// Other Options: MOV byte [BP-0x10+row], key.
unsigned scriptKey(const std::vector<std::uint8_t> &bytes,std::size_t at,unsigned row,XeenLanguage language) {
 if(at<3 || at>=bytes.size() || bytes[at-3]!=0xc6 || bytes[at-2]!=0x46 || bytes[at-1]!=0xf0+row || !bytes[at])
  malformed("Other Options button key script",language);
 return bytes[at];
}
std::vector<XeenDosText::Window> windows(const std::vector<std::uint8_t> &bytes,std::size_t base,XeenLanguage language) {
 std::vector<XeenDosText::Window> result;
 for(unsigned i=0;i<48;++i) {
  const XeenDosText::Window window{word(bytes,base+2*i,language),word(bytes,base+0x60+2*i,language),
   word(bytes,base+0xc0+2*i,language),word(bytes,base+0x120+2*i,language)};
  if(window.x+window.width>320 || window.y+window.height>200)malformed("window table bounds",language);
  result.push_back(window);
 }
 return result;
}
std::string characters(const std::vector<std::uint8_t> &bytes,const XeenDosText::Characters &layout,XeenLanguage language) {
 std::string value;
 for(const auto at:layout.at) {
  if(at<1 || at+1>=bytes.size() || bytes[at-1]!=0xb8 || bytes[at+1]!=0 || !bytes[at])
   malformed(std::string(layout.name)+" character immediate",language);
  value+=char(bytes[at]);
 }
 return value;
}
#include "formats/xeen/XeenDosTextRussian.inc"
// M110 Part C: a key the program compares, at the same instruction or table
// index in both programs. Width 1 is a button-array byte, 2 a switch value
// word and 3 the word immediate of CMP AX. `internal` names MMModern's key
// when it is not the CD letter in lower case.
struct KeySlot {std::size_t cd,ru;unsigned width;unsigned internal=0;};
std::vector<KeySlot> keyRun(std::size_t cd,std::size_t ru,unsigned count,unsigned width) {
 std::vector<KeySlot> slots;
 for(unsigned i=0;i<count;++i)slots.push_back({cd+i*width,ru+i*width,width});
 return slots;
}
unsigned keyValue(const std::vector<std::uint8_t> &bytes,const KeySlot &slot,bool russian) {
 const auto language=russian?XeenLanguage::Russian:XeenLanguage::English;
 const auto at=russian?slot.ru:slot.cd;
 if(at<1 || at+2>bytes.size())malformed("key extent",language);
 if(slot.width==3 && bytes[at-1]!=0x3d)malformed("key compare",language);
 if(slot.width>1 && bytes[at+1])malformed("key word",language);
 return bytes[at];
}
bool latinKey(unsigned key){return key>='A' && key<='Z';}
bool cyrillicKey(unsigned key){return (key>=0xa0 && key<=0xaf) || (key>=0xe0 && key<=0xef);}
// Each CD letter is a Cyrillic key in Russian, or stays Latin (and then
// cannot be typed there); strafe 0xb0/0xb1 became keys in the main table;
// every other key is the same in both programs.
XeenKeyboard::Keys keySet(const std::vector<std::uint8_t> &cd,const std::vector<std::uint8_t> &ru,const std::vector<KeySlot> &dispatch,
  const std::vector<KeySlot> &buttons={}) {
 constexpr auto language=XeenLanguage::Russian;
 XeenKeyboard::Keys keys;std::set<unsigned> cases;
 for(const auto &slot:dispatch) {
  const auto c=keyValue(cd,slot,false),r=keyValue(ru,slot,true);cases.insert(r);
  if(r==c)continue;
  const bool strafe=(c==0xb0 || c==0xb1) && slot.width==1;
  if(!cyrillicKey(r) || (!latinKey(c) && !strafe))malformed("key correspondence",language);
  const unsigned internal=slot.internal?slot.internal:strafe?c:c+('a'-'A');
  const auto same=std::find_if(keys.aliases.begin(),keys.aliases.end(),[&](const auto &a){return a.first==r;});
  if(same!=keys.aliases.end()){if(same->second!=internal)malformed("ambiguous key",language);continue;}
  keys.aliases.emplace_back(r,internal);
 }
 // A click delivers the button's value to the same dispatch.
 for(const auto &slot:buttons) {
  const auto c=keyValue(cd,slot,false),r=keyValue(ru,slot,true);
  if(cases.count(r))continue;
  if(!latinKey(c) || (r!=c && !cyrillicKey(r)))malformed("button key correspondence",language);
  keys.clicks.emplace_back(slot.internal?slot.internal:c+('a'-'A'),r);
 }
 return keys;
}
std::shared_ptr<const XeenKeyboard> russianKeyboard(const std::vector<std::uint8_t> &cd,const std::vector<std::uint8_t> &ru,
  const std::vector<XeenDosText::Button> &cdChooser,const std::vector<XeenDosText::Button> &ruChooser,
  const std::vector<XeenDosText::Button> &ruPanel) {
 constexpr auto language=XeenLanguage::Russian;
 auto keyboard=std::make_shared<XeenKeyboard>();
 // Scancode tables, CD 0x456e8 and RU 0x44176: the Russian letter rows.
 constexpr std::size_t cdScan=0x456e8,ruScan=0x44176;
 if(cd.size()<cdScan+128 || ru.size()<ruScan+128)malformed("scancode table extent",language);
 for(unsigned scan=0;scan<128;++scan) {
  const auto c=cd[cdScan+scan],r=ru[ruScan+scan];
  if(c==r)continue;
  const bool row=(scan>=0x10 && scan<=0x1b) || (scan>=0x1e && scan<=0x28) || (scan>=0x2c && scan<=0x34);
  if(!row || !cyrillicKey(r) || !(latinKey(c) || std::string_view("[];',.").find(char(c))!=std::string_view::npos))
   malformed("scancode table",language);
  keyboard->letters[scan]=r;
 }
 const auto cdData=[](std::size_t offset){return kDataBase+offset;};
 const auto ruData=[](std::size_t offset){return kRussianDataBase+offset;};
 const auto compare=[](std::initializer_list<std::pair<std::size_t,std::size_t>> sites) {
  std::vector<KeySlot> slots;for(const auto &[c,r]:sites)slots.push_back({c,r,3});return slots;
 };
 auto &sets=keyboard->sets;
 // Location buttons and switches (CD 0x1b8e1..0x1d314, RU 0x1b478..0x1ce7f).
 // Training T and Smith B, each followed by F1-F3 in its switch.
 sets["TRAINING"]=keySet(cd,ru,keyRun(0x1b99c,0x1b533,4,2));
 sets["SMITH"]=keySet(cd,ru,keyRun(0x1b980,0x1b517,4,2));
 sets["TEMPLE"]=keySet(cd,ru,keyRun(0x1b95c,0x1b4f3,3,2));
 sets["TAVERN"]=keySet(cd,ru,keyRun(0x1b930,0x1b4c7,5,2));
 sets["GUILD"]=keySet(cd,ru,keyRun(0x1b910,0x1b4a7,2,2));
 sets["BANK"]=keySet(cd,ru,compare({{0x1b8e2,0x1b479},{0x1b8e7,0x1b47e}}));
 sets["BANK_AMOUNT"]=keySet(cd,ru,compare({{0x1c674,0x1c1de},{0x1c679,0x1c1e3}}));
 // The three Yes/No compare chains.
 sets["YESNO"]=keySet(cd,ru,compare({{0x1eb82,0x1e64b},{0x1eb87,0x1e650},{0x24c2a,0x24567},{0x24c2f,0x2456c},{0x25be3,0x25199},{0x25be8,0x2519e}}));
 sets["ELEMENT"]=keySet(cd,ru,keyRun(0x2f0a6,0x2e541,5,2));
 sets["CAST"]=keySet(cd,ru,keyRun(0x338c3,0x32d70,3,2));
 sets["QUESTS"]=keySet(cd,ru,keyRun(0x3402e,0x334da,10,2));
 // Quick Fight accepts N and T for Next (MMModern's n). Its button shares
 // the Training array (DS 0x1a48), whose Russian key matches neither case;
 // the click still dispatches its own Next (approved deviation, 2026-11-03).
 auto quick=keyRun(0x34223,0x336cf,4,2);quick[3].internal='n';
 sets["QUICK_FIGHT"]=keySet(cd,ru,quick);
 // Lloyd's Beacon: Return, Set (S and T); T stays Latin in Russian.
 sets["LLOYD"]=keySet(cd,ru,keyRun(0x2ffb3,0x2f452,4,2));
 // Create's attribute exchange: Latin buttons (DS 0x1df0/0x1de2) against a
 // Cyrillic dispatch, so only its keys work in Russian.
 sets["CREATE_EXCHANGE"]=keySet(cd,ru,keyRun(0x351b0,0x34661,8,2),keyRun(cdData(0x1df0),ruData(0x1de2),8,1));
 sets["CREATE"]=keySet(cd,ru,keyRun(0x368e7,0x35d9e,12,2));
 sets["INN"]=keySet(cd,ru,keyRun(0x39c59,0x39112,11,2));
 sets["SHEET"]=keySet(cd,ru,keyRun(0x3a5c2,0x39a7c,4,2));
 // Items, Smith buying and the item spells share one dispatch.
 sets["ITEMS"]=keySet(cd,ru,keyRun(0x3b921,0x3addc,24,2));
 // Main screen and combat: the static exploration table (strafe included)
 // and the combat switch.
 sets["MAIN"]=keySet(cd,ru,keyRun(0x4f272,0x4dc72,20,1));
 sets["COMBAT"]=keySet(cd,ru,keyRun(0x2ecad,0x2e147,21,2));
 // The chooser's select key, shared by the spell list.
 if(cdChooser.size()!=ruChooser.size())malformed("chooser keys",language);
 auto &chooser=sets["CHOOSER"];
 for(unsigned i=0;i<cdChooser.size();++i)if(cdChooser[i].key!=ruChooser[i].key) {
  if(!latinKey(cdChooser[i].key) || !cyrillicKey(ruChooser[i].key))malformed("chooser key correspondence",language);
  chooser.aliases.emplace_back(ruChooser[i].key,cdChooser[i].key+('a'-'A'));
 }
 // M124 Enhanced: the spell list with the Cast panel beside it takes the keys
 // of both, and the main screen's Info key.
 {
  auto keys=sets.at("CAST").aliases;
  keys.insert(keys.end(),chooser.aliases.begin(),chooser.aliases.end());
  for(const auto &alias:sets.at("MAIN").aliases)if(alias.second=='i')keys.push_back(alias);
  std::set<unsigned> typed;
  for(const auto &alias:keys)if(!typed.insert(alias.first).second)malformed("ambiguous spell window key",language);
  sets["SPELL_PANEL"].aliases=std::move(keys);
 }
 // Control panel dispatch RU 0x1ea78: key minus 0xa0 through 23 targets at
 // file 0x1ed4b (CD 0x1f036: key minus 'A' at 0x1f332). A key sharing a
 // button's target is that button; the clock stages keep the CD's relative
 // order and spacing (G, then B and R at +0x0e and +0x1d; O has no key).
 constexpr std::size_t cdPanel=0x1f332,ruPanelTable=0x1ed4b;
 std::array<unsigned,23> targets{},cdTargets{};
 for(unsigned i=0;i<23;++i){targets[i]=word(ru,ruPanelTable+2*i,language);cdTargets[i]=word(cd,cdPanel+2*i);}
 // SUB BX,0A0h; NOP; CMP BX,16h at 0x1ea7c (CD 0x1f03a: SUB BX,41h).
 constexpr std::uint8_t dispatch[]{0x81,0xeb,0xa0,0x00,0x90,0x83,0xfb,0x16};
 if(ru.size()<0x1ea7c+sizeof dispatch || !std::equal(std::begin(dispatch),std::end(dispatch),ru.begin()+0x1ea7c))
  malformed("panel dispatch",language);
 const auto cdStage=[&](char key){return cdTargets[unsigned(key-'A')];};
 auto &panel=sets["PANEL"];
 std::map<unsigned,unsigned> buttonTarget;
 for(const auto &button:ruPanel) {
  if(button.key<0xa0 || button.key>=0xa0+23)malformed("panel button key",language);
  buttonTarget[targets[button.key-0xa0]]=button.key;
 }
 for(unsigned i=0;i<23;++i)
  if(const auto it=buttonTarget.find(targets[i]);it!=buttonTarget.end() && it->second!=0xa0+i)panel.aliases.emplace_back(0xa0+i,it->second);
 // The G stage is the one non-button target with single keys at the CD's
 // B and R spacing; no key reaches the O stage.
 const unsigned g=cdStage('G');
 const auto keysFor=[&](unsigned target){return unsigned(std::count(targets.begin(),targets.end(),target));};
 std::optional<unsigned> stageG;
 for(unsigned i=0;i<23;++i) {
  const auto base=targets[i];
  if(buttonTarget.count(base) || keysFor(base)!=1 || keysFor(base+cdStage('B')-g)!=1 || keysFor(base+cdStage('R')-g)!=1)continue;
  if(stageG || keysFor(base+cdStage('O')-g))malformed("panel clock stages",language);
  stageG=base;
 }
 if(!stageG)malformed("panel clock stages",language);
 for(unsigned i=0;i<23;++i)for(const char stage:{'G','B','R'})
  if(targets[i]==*stageG+cdStage(stage)-g)panel.aliases.emplace_back(0xa0+i,unsigned(stage+('a'-'A')));
 // N3: the main-screen table's target rows (y at 0x4dc47.., height at
 // 0x4dc6f..; CD 0x4f247/0x4f26f) and the highlight IMUL/ADD at RU 0x2dc07
 // (CD 0x2e770: row*10+27), which the Russian program moved to match.
 constexpr std::size_t ruRows=0x4dc0c,cdRows=0x4f20c,ruHighlight=0x2dc07,cdHighlight=0x2e770;
 const auto highlight=[&](const std::vector<std::uint8_t> &b,std::size_t at,XeenLanguage l) {
  if(b.size()<at+8 || b[at]!=0x6b || b[at+1]!=0xc0 || b[at+3]!=0x05 || b[at+5] || b[at+6]!=0x50 || b[at+7]!=0x68)
   malformed("combat target highlight",l);
  return std::pair<unsigned,unsigned>{b[at+2],b[at+4]};
 };
 const auto [cdStride,cdTop]=highlight(cd,cdHighlight,XeenLanguage::English);
 const auto [stride,top]=highlight(ru,ruHighlight,language);
 for(unsigned row=0;row<3;++row) {
  const auto y=ru[ruRows+0x2a+17+row],height=ru[ruRows+0x52+17+row];
  if(cdStride!=10 || cdTop!=27 || cd[cdRows+0x2a+17+row]!=cdTop+cdStride*row || cd[cdRows+0x52+17+row]!=10 ||
     y!=top+stride*row || height!=ru[ruRows+0x52+17] || word(ru,ruRows+2*(17+row),language)!=word(cd,cdRows+2*(17+row)))
   malformed("combat target rows",language);
 }
 keyboard->targetTop=top;keyboard->targetStride=stride;keyboard->targetHeight=ru[ruRows+0x52+17];
 return keyboard;
}
}
const std::vector<XeenDosText::Field> &XeenDosText::layout() {
 // Bounds and far-pointer relationships were checked against the uncompressed
 // DOS module; no original strings or whole-file digest are compiled here.
 static const std::vector<Field> fields{
  {"CREATE_ROSTER_FULL",0x5552a,0x5553f,1,false,""},
  {"CREATE_NO_CLASS",0x54c82,0x54ca8,1,false,""},
  {"CREATE_NAME",0x54ca8,0x54ccc,1,false,""},
  {"CREATE_CLASS",0x54ccc,0x54cd7,1,false,"s"},
  {"CREATE_DETAILS",0x54cd7,0x54e3e,1,false,"s,s,d,d,d,d,d,d,d,2d,2d,2d,2d,2d,2d,2d,2d,2d,2d,s,s,s"},
  {"CREATE_LABELS",0x54e5d,0x54f17,1,false,"s"},
  {"CREATE_EXCHANGE",0x54c6e,0x54c82,1,false,"s"},
  {"CREATE_ENDURANCE",0x51c4b,0x51c55,1,false,""},
  {"NAME_INPUT_LAYOUT",0x53101,0x5310f,1,false,"03d"},
  {"NAME_INPUT_VALUE",0x5310f,0x5311f,1,false,"03d,s"},
  {"ERROR_SCROLL",0x5240a,0x52417,1,false,"s"},
  {"INN_IN_PARTY",0x55302,0x55310,1,false,""},
  {"INN_DETAILS",0x55311,0x553b9,1,false,"s,s,s,s,s,s,s,s,s,s,s,s,s,s,s,s"},
  {"INN_TEXT",0x55462,0x554af,1,false,"s"},
  {"INN_REMOVE_PROMPT",0x553c1,0x553df,1,false,"s"},
  {"INN_NO_MEMBERS",0x5553f,0x55561,1,false,""},
  {"INN_FULL",0x55561,0x55579,1,false,""},
  {"INN_DELETE",0x519f6,0x519fd,1,false,""},
  {"INN_DELETE_SWORD",0x554b7,0x554ff,1,false,""},
  {"INN_DELETE_CONFIRM",0x554ff,0x5552a,1,false,"s,s"},
  {"INN_REMOVE",0x518ce,0x518d5,1,false,""},
  {"DISMISS_PROMPT",0x53882,0x53899,1,false,""},
  {"DISMISS_LAST",0x538b2,0x538da,1,false,""},
  {"CLOUDS_MUSIC",0x4f04e,0x4f066,6,true,""},
    {"DARKSIDE_MUSIC",0x4f062,0x4f10a,42,true,""},
  {"CLOUDS_LOCATION_MUSIC",0x4f110,0x4f12c,7,true,""},
  {"WARZONE_BATTLE_MASTER",0x53f4a,0x53f68,1,false,""},
  {"WARZONE_MAXED",0x53f6d,0x53fa2,1,false,""},
  {"WARZONE_LEVEL",0x53fa2,0x53fc2,1,false,""},
  {"WARZONE_HOW_MANY",0x53fc2,0x53fdd,1,false,""},
  {"WARZONE_SUFFIXES",0x53c8e,0x53cb6,10,true,""},
  {"WHATS_THE_PASSWORD",0x53c0a,0x53c1f,1,false,""},
  {"NOTHING_HERE",0x53c47,0x53c55,1,false,""},
  {"OOPS",0x52714,0x52726,1,false,""},
  {"WORD_INPUT_WINDOW",0x539ce,0x539dc,1,false,"s"},
  {"CAST_SPELL_DETAILS",0x546da,0x54760,1,false,"s,s,u,u,u"},
  {"DETECT_MONSTERS",0x5424b,0x5425d,1,false,""},
  {"LLOYDS_BEACON",0x541c2,0x54228,1,false,"s,d,d"},
  {"TOWN_PORTAL",0x5428e,0x542ea,1,false,"s,s,s,s,s"},
  {"HOW_MANY_SQUARES",0x5425d,0x54283,1,false,"s"},
  {"MONSTER_DETAILS",0x54159,0x5417b,1,false,"s,s,u,u,s"},
  {"IDENTIFY_MONSTERS",0x5417b,0x541aa,1,false,"s,s,s"},
  {"MONSTER_SPECIAL_ATTACKS",0x5004e,0x500aa,23,true,""},
  {"SPELL_FAILED",0x51867,0x51875,1,false,""},
  {"SPELL_GOLD_ROW",0x54a56,0x54a63,1,false,"s,u"},
  {"SPELLS_LEARNED_ALL",0x54a63,0x54a8e,1,false,""},
  {"NOT_A_SPELL_CASTER",0x54a8e,0x54aa4,1,false,""},
  {"SPELL_COST_ROW",0x54aa4,0x54ab4,1,false,"s,u,u"},
  {"NO_KNOWN_SPELLS",0x54ab4,0x54ad1,1,false,""},
  {"SPELL_LINES_0_TO_9",0x54af3,0x54b12,1,false,""},
  {"SPELLS_FOR",0x54b12,0x54b30,1,false,"s,s"},
  {"SPELLS_DIALOG_SPELLS",0x54b30,0x54bdd,1,false,"2u,s,2u,s,2u,s,2u,s,2u,s,2u,s,2u,s,2u,s,2u,s,2u,s,s,lu"},
  {"SPELL_PTS",0x54bdd,0x54be7,1,false,""},
  {"SPELL_GOLD",0x54be7,0x54bec,1,false,""},
  {"SPELL_INFO",0x54bec,0x54c12,1,false,"s,s"},
  {"SPELL_PURCHASE",0x54c12,0x54c4a,1,false,"s,s,u"},
  {"NOT_ENOUGH_TO_CAST",0x5413a,0x54159,1,false,"s,s"},
  {"MAP_TEXT",0x5293c,0x5296d,1,false,"s,d,d,s"},
  {"DIRECTION_TEXT",0x50945,0x5095b,4,false,""},
  {"WHO_WILL",0x53acf,0x53af1,1,false,"s,s,d"},
  {"PARTY_FOUND",0x539e7,0x53a13,1,false,"lu,lu"},
  {"BACKPACKS_FULL_PRESS_KEY",0x53a13,0x53a42,1,false,""},
  {"QUEST_FOUND_PREFIX",0x53a42,0x53a4d,1,false,"s"},
  // Treasure raw quest IDs 82..116 index the shared DOS name-pointer table.
  {"QUEST_ITEM_NAMES",0x4fd5c,0x4feb0,85,true,""},
  {"GIVE_TREASURE_FORMATTING",0x53a4d,0x53a75,1,false,""},
  {"X_FOUND_Y",0x53a75,0x53a8c,1,false,"s,s"},
  {"HIT_A_KEY",0x53a8c,0x53aab,1,false,""},
  {"NPC_DIALOG",0x53b08,0x53b20,1,false,"s,s"},
  {"NPC_TITLE_ONLY",0x53b20,0x53b2b,1,false,"s"},
  {"COMBAT_ROW_1",0x54001,0x5400f,1,false,"2u,s"},
  {"COMBAT_ROW_2",0x5400f,0x5401d,1,false,"2u,s"},
  {"COMBAT_ROW_3",0x5401d,0x5402b,1,false,"2u,s"},
  {"COMBAT_DETAILS",0x5402b,0x54048,1,false,"s,s,s"},
  {"WHO_ACTIONS",0x5024c,0x502cc,32,true,""},
  {"WHO_WILL_ACTIONS",0x5023c,0x5024c,4,true,""},
  {"WHICH_ELEMENT1",0x5406f,0x540bc,1,false,""},
  {"WHICH_ELEMENT2",0x540bc,0x54108,1,false,""},
  {"BLESSED",0x55279,0x5528d,1,false,"+d"},
  {"POWER_SHIELD",0x5528d,0x552a6,1,false,"+d"},
  {"HOLY_BONUS",0x552a6,0x552bd,1,false,"+d"},
  {"HEROISM",0x552bd,0x552d1,1,false,"+d"},
  {"PLUS_14",0x55b7c,0x55b81,1,false,""},
  {"ON_WHO",0x54108,0x54117,1,false,""},
  {"IN_NO_CONDITION",0x50aae,0x50ae1,1,false,"s"},
  {"THE_PARTY_NEEDS_REST",0x53b2b,0x53b45,1,false,""},
  {"REST_COMPLETE",0x53193,0x531ce,1,false,"s,d"},
  {"PARTY_IS_STARVING",0x531ce,0x531ea,1,false,""},
  {"HIT_SPELL_POINTS_RESTORED",0x531ea,0x5320a,1,false,""},
  {"TOO_DANGEROUS_TO_REST",0x5312c,0x53148,1,false,""},
  {"SOME_CHARS_MAY_DIE",0x53148,0x53169,1,false,""},
  {"EXCHANGE_WITH_WHOM",0x55d54,0x55d70,1,false,""},
  {"QUICK_FIGHT_TEXT",0x54a00,0x54a56,1,false,"s,s"},
  {"QUICK_FIGHT_OPTIONS",0x519fd,0x51a13,4,false,""},
  {"GOOD",0x51a13,0x51a18,1,false,""},
  {"FOOD_PACKS_FULL",0x52a0e,0x52a34,1,false,""},
  {"TAVERN_GOOD_STUFF",0x529dc,0x529f5,1,false,""},
  {"TAVERN_YOURE_DRUNK",0x52a34,0x52a4f,1,false,""},
  {"TAVERN_HAVE_A_DRINK",0x52a58,0x52a73,1,false,""},
  {"TAVERN_RUMOR_FORMAT",0x52a4f,0x52a58,1,false,"s"},
  {"TAVERN_TEXT",0x51b5c,0x51bbb,1,false,"s,s,s"},
  {"FOOD_AND_DRINK",0x52d37,0x52d77,1,false,""},
  {"GUILD_TEXT",0x54760,0x5479b,1,false,"s"},
  {"GUILD_OPTIONS",0x5479b,0x547e2,1,false,"s,s"},
  {"GUILD_NOT_MEMBER_TEXT",0x52d77,0x52d9f,1,false,""},
  {"BANK_TEXT",0x52d9f,0x52e2b,1,false,"s,s,s,s"},
  {"DEPOSIT_WITHDRAWL",0x51b49,0x51b5c,2,false,""},
  {"GOLD_GEMS",0x52ac9,0x52b1e,1,false,"s,s,s"},
  {"AMOUNT",0x52b1e,0x52b32,1,false,""},
  {"GOLD_GEMS_2",0x52b32,0x52b79,1,false,"s,s,s"},
  {"NO_X_IN_THE_Y",0x5322b,0x53244,1,false,"s,s"},
  {"BLACKSMITH_TEXT",0x52c3c,0x52c9e,1,false,"s,s"},
  {"TEMPLE_TEXT",0x52c9e,0x52d37,1,false,"s,lu,lu,s,s"},
  {"EXPERIENCE_FOR_LEVEL",0x52b79,0x52b9f,1,false,"s,lu,u"},
  {"TRAINING_LEARNED_ALL",0x52b9f,0x52bc0,1,false,"s"},
  {"ELIGIBLE_FOR_LEVEL",0x52bc0,0x52bf1,1,false,"s,d,lu"},
  {"TRAINING_TEXT",0x52bf1,0x52c3c,1,false,"s,s"},
  {"NOT_ENOUGH_X_IN_THE_Y",0x5320a,0x5322b,1,false,"s,s"},
  {"PICKS_THE_LOCK",0x53971,0x53999,1,false,"s"},
  {"UNABLE_TO_PICK_LOCK",0x53999,0x539ce,1,false,"s"},
  {"CHARACTER_DETAILS",0x55a1a,0x55b71,1,false,"s,s,s,s,s,02u,u,02u,u,02u,d,lu,02u,u,02u,u,02u,u,lu,02u,u,02u,u,u,lu,02u,u,02u,u,u,u,c,02u,u,02u,u,u,02u,s,s,s,s,s"},
  {"PARTY_GOLD",0x55b71,0x55b7c,1,false,""},
  {"QUICK_REF_LINE",0x55b81,0x55be8,1,false,"3d,u,s,c,c,c,02u,u,02u,d,02u,u,02u,u,02u,c,c,c,c"},
  {"QUICK_REFERENCE",0x55be8,0x55c93,1,false,"s,s,s,s,s,s,s,s,lu,lu,u,s"},
  {"INFO_ALIGN_LEFT",0x5354b,0x53553,1,false,""},
  {"INFO_ALIGN_RIGHT",0x53553,0x5355a,1,false,""},
  {"LIGHT_COUNT_TEXT",0x5355a,0x53570,1,false,"u"},
  {"FIRE_RESISTANCE_TEXT",0x53570,0x5357d,1,false,"c,s,s,u"},
  {"ELECTRICITY_RESISTANCE_TEXT",0x5357d,0x53591,1,false,"c,s,s,u"},
  {"COLD_RESISTANCE_TEXT",0x53591,0x5359e,1,false,"c,s,s,u"},
  {"POISON_RESISTANCE_TEXT",0x5359e,0x535b2,1,false,"c,s,s,u"},
  {"CLAIRVOYANCE_TEXT",0x535b2,0x535c5,1,false,"c,s,s"},
  {"LEVITATE_TEXT",0x535c5,0x535d4,1,false,"c,s,s"},
  {"WALK_ON_WATER_TEXT",0x535d4,0x535e6,1,false,"c,s"},
  {"GAME_INFORMATION",0x535f7,0x53673,1,false,"s,s,d,02d,c,u,u,s"},
  {"WORLD_GAME_TEXT",0x53673,0x53679,1,false,""},
  {"WEEK_DAY_STRINGS",0x519c5,0x519f6,10,false,""},
  {"CHARACTER_TEMPLATE",0x5559d,0x556a7,1,false,"s"},
  {"EXCHANGING_IN_COMBAT",0x556a7,0x556d6,1,false,""},
  {"CURRENT_MAXIMUM_RATING_TEXT",0x5500e,0x55049,1,false,"s,lu,lu,s"},
  {"CURRENT_MAXIMUM_TEXT",0x550f1,0x5511e,1,false,"s,lu,lu"},
  {"CURRENT_MAXIMUM_SIGNED_TEXT",0x550c5,0x550f1,1,false,"s,d,lu"},
  {"AGE_TEXT",0x55049,0x55085,1,false,"s,u,u,u,u"},
  {"LEVEL_TEXT",0x55085,0x550c5,1,false,"s,u,u,u,s"},
  {"RESISTENCES_TEXT",0x5511e,0x5518c,1,false,"s,u,u,u,u,u,u"},
  {"NONE",0x5519e,0x551a8,1,false,""},
  {"EXPERIENCE_TEXT",0x551e2,0x55215,1,false,"s,lu,s"},
  {"ELIGIBLE",0x551d4,0x551e2,1,false,""},
  {"IN_PARTY_IN_BANK",0x55215,0x5523c,1,false,"s,lu,lu"},
  {"FOOD_TEXT",0x5523c,0x5526a,1,false,"s,u,u,s"},
  {"DAY_PLURAL",0x5500c,0x5500e,1,false,""},
  {"DAY_SINGULAR",0x5500d,0x5500e,1,false,""},
  {"ITEMS_DIALOG_TEXT2",0x55769,0x557b9,1,false,"s"},
  {"BTN_ENCHANT",0x557b9,0x557c3,1,false,""},
  {"BTN_RECHARGE",0x557c3,0x557cc,1,false,""},
  {"BTN_GOLD",0x557cc,0x557d3,1,false,""},
  {"CHARGES",0x558fa,0x55902,1,false,""},
  {"NOT_RECHARGABLE",0x5456b,0x54589,1,false,"s"},
  {"NOT_ENCHANTABLE",0x543a6,0x543c5,1,false,"s"},
  {"ITEMS_DIALOG_TEXT1",0x55701,0x55760,1,false,"s,s,s,s"},
  {"ITEMS_DIALOG_LINE1",0x557d3,0x557ee,1,false,"02u,2d,s"},
  {"ITEMS_DIALOG_LINE2",0x557ee,0x55812,1,false,"02u,2d,s,lu"},
  {"BTN_USE",0x55760,0x55769,1,false,""},
  {"NO_ITEMS_AVAILABLE",0x55812,0x5582d,1,false,""},
  {"X_FOR_THE_Y",0x5582d,0x55868,1,false,"s,s,s,s,s,s,s,s,s,s,s,s,s,s"},
  {"X_FOR_Y",0x558be,0x558fa,1,false,"s,s,s,s,s,s,s,s,s,s,s,s"},
  {"FMT_CHARGES",0x556d6,0x556e6,1,false,""},
  {"AVAILABLE_GOLD_COST",0x5586d,0x558be,1,false,"s,s,lu,s,s,s,s,s,s,s,s,s"},
  {"COST",0x55902,0x55907,1,false,""},
  {"WHICH_ITEM",0x543da,0x543f1,1,false,"s"},
  {"WHATS_YOUR_HURRY",0x543f1,0x54427,1,false,""},
  {"USE_ITEM_IN_COMBAT",0x54427,0x5446a,1,false,""},
  {"NO_SPECIAL_ABILITIES",0x5446a,0x5448e,1,false,"s"},
  {"CANT_CAST_WHILE_ENGAGED",0x54117,0x5413a,1,false,"s"},
  {"EQUIPPED_ALL_YOU_CAN",0x54fad,0x54fda,1,false,"s"},
  {"REMOVE_X_TO_EQUIP_Y",0x54fe5,0x5500c,1,false,"s,s"},
  {"RING",0x54fda,0x54fdf,1,false,""},
  {"MEDAL",0x54fdf,0x54fe5,1,false,""},
  {"CANNOT_REMOVE_CURSED_ITEM",0x5594b,0x5596e,1,false,""},
  {"PERMANENTLY_DISCARD",0x5435f,0x54383,1,false,"s"},
  {"BACKPACK_IS_FULL",0x5451d,0x5453c,1,false,"s"},
  {"BUY_X_FOR_Y_GOLD",0x5453c,0x5455f,1,false,"s,lu"},
  {"ITEM_NOT_BROKEN",0x544d8,0x544f3,1,false,""},
  {"SELL_X_FOR_Y_GOLD",0x5448e,0x544b2,1,false,"s,lu"},
  {"NO_NEED_OF_THIS",0x544b2,0x544d8,1,false,"s"},
  {"IDENTIFY_ITEM_MSG",0x544f3,0x5451d,1,false,"s,s"},
  {"ITEM_DETAILS",0x545bd,0x5469e,1,false,"s,s,s,s,s,s,s,s"},
  {"CANNOT_DISCARD_CURSED_ITEM",0x542f2,0x54316,1,false,""},
  {"CANNOT_DISCARD_XEEN_SLAYER",0x54316,0x5435f,1,false,""},
  {"ALL",0x54589,0x5458d,1,false,""},
  {"FIELD_NONE",0x5458d,0x54592,1,false,""},
  {"SIGNED_BONUS",0x54592,0x54596,1,false,"+d"},
  {"DAMAGE_X_TO_Y",0x54596,0x5459f,1,false,"d,d"},
  {"ELEMENTAL_XY_DAMAGE",0x5459f,0x545ad,1,false,"+d,s"},
  {"ATTR_XY_BONUS",0x545ad,0x545b4,1,false,"+d,s"},
  {"EFFECTIVE_AGAINST",0x545b4,0x545bd,1,false,"s"},
  {"ELEMENTAL_NAMES",0x50126,0x5013e,6,true,""},
  {"ATTRIBUTE_NAMES",0x5013e,0x50166,10,true,""},
  {"EFFECTIVENESS_NAMES",0x4feb0,0x4fecc,7,true,""},
  {"FIX_IDENTIFY_GOLD",0x55cbf,0x55cdf,1,false,"s,s,lu"},
  {"NOT_PROFICIENT",0x55c93,0x55cbf,1,false,"s,s"},
  {"CATEGORY_BACKPACK_IS_FULL",0x5596e,0x55a1a,4,false,"s"},
  {"FIX_IDENTIFY",0x55cdf,0x55cec,2,false,""},
  {"QUEST_ITEM_BLANK",0x547e2,0x547e7,1,false,""},
  {"CLOUDS_OF_XEEN_LINE",0x547e7,0x54805,1,false,""},
  {"DARKSIDE_OF_XEEN_LINE",0x54805,0x54825,1,false,""},
  {"QUESTS_DIALOG_TEXT",0x5483a,0x54893,1,false,""},
  {"QUEST_ITEM_COUNT",0x54893,0x5489b,1,false,"d,s,c"},
  {"NO_QUEST_ITEMS",0x5489b,0x548ca,1,false,""},
  {"QUEST_ITEMS_DATA",0x548ca,0x5494a,1,false,"s,s,s,s,s,s,s,s,s"},
  {"NO_CURRENT_QUESTS",0x5494a,0x54968,1,false,""},
  {"CURRENT_QUESTS_DATA",0x54968,0x54993,1,false,"s,s,s"},
  {"NO_AUTO_NOTES",0x54993,0x549a3,1,false,""},
  {"AUTO_NOTES_DATA",0x549a3,0x549ec,1,false,"s,s,s,s,s,s,s,s,s"},
  {"AWARDS_TEXT",0x54f36,0x54f5f,1,false,""},
  {"NO_AWARDS",0x54f5f,0x54f6b,1,false,""},
  {"AWARDS_FOR",0x54f6b,0x54fad,1,false,"s,s,s,s,s,s,s,s,s,s,s"},
  {"RACE_NAMES",0x50724,0x50738,5,true,""},
  {"SEX_NAMES",0x50744,0x5074c,2,true,""},
  {"CONDITION_NAMES",0x50750,0x50794,17,true,""},
  {"STAT_NAMES",0x50794,0x507d4,16,true,""},
  {"CONSUMABLE_NAMES",0x507d4,0x507e4,4,true,""},
  {"SKILL_NAMES",0x507e4,0x5082c,18,true,""},
  {"RATING_TEXT",0x5082c,0x5088c,24,true,""},
  {"CLASS_NAMES",0x500fa,0x50126,11,true,""},
  {"CATEGORY_NAMES",0x500ea,0x500fa,4,true,""},
  {"ITEM_ACTIONS",0x500ce,0x500ea,7,true,""},
  {"WHERE_NAMES",0x50234,0x5023c,2,true,""},
  {"BTN_EQUIP",0x500ae,0x500b2,1,true,""},
  {"BTN_REMOVE",0x500b2,0x500b6,1,true,""},
  {"BTN_DISCARD",0x500b6,0x500ba,1,true,""},
  {"BTN_QUEST",0x500ba,0x500be,1,true,""},
  {"BTN_BUY",0x500be,0x500c2,1,true,""},
  {"BTN_SELL",0x500c2,0x500c6,1,true,""},
  {"BTN_IDENTIFY",0x500c6,0x500ca,1,true,""},
  {"BTN_FIX",0x500ca,0x500ce,1,true,""},
  {"WORLD_MENU",0x52023,0x52086,1,false,""},
  {"WORLD_MENU_TITLE",0x52041,0x52086,1,false,""},
  {"CREDITS_RESOURCE",0x5208f,0x5209b,1,false,""},
  {"MENU_SPRITE",0x520a7,0x520b2,1,false,""},
  {"LOAD_LABEL",0x537ab,0x537b0,1,false,""},
  {"SAVE_LABEL",0x537b6,0x537bb,1,false,""},
  {"OVERWRITE_CONFIRM",0x537c1,0x537d5,1,false,"s"},
  {"NAME_PROMPT",0x52002,0x52023,1,false,""},
  {"CREDITS_BACKGROUND",0x52086,0x5208f,1,false,""},
  {"OTHER_BUTTONS",0x5209b,0x520a7,1,false,""},
  {"TITLE_ANIMATIONS",0x520a7,0x520c8,3,false,""},
  {"TITLE_BUTTONS",0x520c8,0x520d2,1,false,""},
  {"TITLE_PALETTE",0x520f6,0x520ff,1,false,""},
  {"TITLE_BACKGROUND",0x520ff,0x52109,1,false,""},
  {"NO_SAVES",0x52135,0x52159,1,false,""},
  {"OPTIONS_TEMPLATE",0x52159,0x521ba,1,false,"s,03d"},
  {"WORLD_LABEL",0x521ba,0x521c0,1,false,""},
  {"SAVED_NOTICE",0x532cf,0x53305,1,false,"s"},
  {"SAVE_AS_SPACE",0x5346a,0x534b2,1,false,""},
  {"DOS_SLOT_PATTERN",0x536a2,0x536af,1,false,"02d"},
  {"SLOT_DETAILS",0x536af,0x536c7,1,false,"c,u"},
  {"DOS_FILE_PATTERN",0x536c7,0x536d4,1,false,"02d"},
  {"CHOOSER",0x536d4,0x537ab,1,false,"s,2u,s,s,2u,s,s,2u,s,s,2u,s,s,2u,s,s,2u,s,s,2u,s,s,2u,s,s,2u,s,s,2u,s,s,s"},
  {"START_LABEL",0x537b0,0x537b6,1,false,""},
  {"EMPTY_SLOT",0x537bb,0x537c1,1,false,""},
  {"NEW_SPACE",0x537eb,0x53833,1,false,""},
  {"DIFFICULTY_BUTTONS",0x53833,0x5383e,1,false,""},
  {"DIFFICULTY_TEXT",0x5383e,0x5385f,1,false,""},
  {"CHOOSER_SPRITES",0x53697,0x536a2,1,false,""},
  {"SAVE_RESTRICTED",0x53250,0x532b1,1,false,""},
  {"PANEL_ON",0x53305,0x5330e,1,false,""},
  {"PANEL_OFF",0x5330e,0x53318,1,false,""},
  {"PANEL_BUTTON_TEXT",0x53318,0x5336e,1,false,"s,s,s,s"},
  {"PANEL_SPRITES",0x5336e,0x53379,1,false,""},
  {"PANEL_TEXT",0x53379,0x5344c,1,false,"s,s"},
  {"PANEL_CLOCKS",0x52473,0x52492,1,false,"s,s"},
  {"NO_LOADING_IN_COMBAT",0x534bd,0x534db,1,false,""},
  {"NO_SAVING_IN_COMBAT",0x534e6,0x53503,1,false,""},
  {"CONFIRM_QUIT",0x53503,0x53522,1,false,""},
  {"MR_WIZARD",0x53522,0x5354b,1,false,""},
  // M110 decision 9: game text MMModern wrote in code. The monster and Temple
  // number writers at 0x1bfb6/0x1c000 print thousands with this format; the
  // panel clock writer at 0xf219/0xf25f appends these meridiem strings.
  {"THOUSANDS_FORMAT",0x52ab8,0x52abc,1,false,"u"},
  {"CLOCK_AM",0x52456,0x52458,1,false,""},
  {"CLOCK_PM",0x52461,0x52463,1,false,""},
  // Gold of a million or more in the Bank, Temple and services (0x1bf7f).
  {"MILLIONS_FORMAT",0x52aac,0x52ab4,1,false,"lu"}
 };
 return fields;
}
const std::vector<XeenDosText::ButtonLayout> &XeenDosText::buttonLayouts() {
 // Verified against the installed DOS call sites: title 0xbad7..0xbb22,
 // chooser 0x20459..0x2048f, difficulty 0x20a5e..0x20a94 (file offsets).
 static const std::vector<ButtonLayout> layouts{
  {"TITLE",0x4f162,0x4f176,0x4f17e,0x4f186,0x4f18e,0x4f192,4},
  {"CHOOSER",0x4f19a,0x4f1bc,0x4f1cc,0x4f1dc,0x4f1ec,0x4f1fc,16},
  {"DIFFICULTY",0x4f690,0x4f696,0x4f698,0x4f69a,0x4f69c,0x4f69e,2},
  // DOS panel setup at 0x1eecb..0x1ef05, including Save As/Text/Speech.
  {"PANEL",0x4f45e,0x4f472,0x4f47b,0x4f484,0x4f48d,0x4f496,9}
 };return layouts;
}
void XeenDosText::validateControls(std::string_view text, XeenLanguage language) {
 for(std::size_t i=0;i<text.size();) {
  const unsigned raw=static_cast<unsigned char>(text[i++]);
  const unsigned c=language==XeenLanguage::Russian?raw:raw&127;
  if(c>=32 || c==1 || c==2 || c==5 || c==6 || c==10 || c==13)continue;
  if(c==3 || c==8) {
   if(i==text.size())malformed("truncated alignment/outline");
   if(c==3 && text[i]!='c' && text[i]!='l' && text[i]!='r')malformed("alignment");
   ++i;continue;
  }
  if(c!=4 && c!=7 && c!=9 && c!=11 && c!=12)malformed("unsupported control");
  const unsigned digits=c==12?2:3;
  if(i<text.size() && text[i]=='%') {
   const auto begin=++i;
   if(i<text.size() && text[i]=='0')++i;
   if(i+1>=text.size() || text[i]!=char('0'+digits) || std::string_view("dui").find(text[i+1])==std::string_view::npos)
    malformed("control format argument");
   i+=2;(void)begin;continue;
  }
  if(c==12 && i<text.size() && text[i]=='d') {++i;continue;}
  unsigned number=0;
  for(unsigned d=0;d<digits;++d) {
   if(i==text.size() || (text[i]!=' ' && (text[i]<'0' || text[i]>'9')))malformed("control parameter");
   number=number*10+(text[i]==' '?0:unsigned(text[i]-'0'));++i;
  }
  if(c==12 && number>=40)malformed("palette index");
 }
}
XeenDosText::XeenDosText(const std::vector<std::uint8_t> &bytes) {
 const auto loaded=loadImage(bytes,kLoadBase,XeenLanguage::English);
 const auto image=loaded.size;const auto &relocated=loaded.relocated;
 std::size_t total=0;
 const auto token=[&](std::size_t at,std::size_t end,const Field &field,unsigned index) {
  if(at<kDataBase || at>=end || end>image)malformed(std::string(field.name)+" field extent");
  const auto begin=at;
  while(at<end && bytes[at]) {if(at-begin==kTokenLimit)malformed("token limit");++at;}
  if(at==end)malformed(std::string(field.name)+" terminator");
  std::string value(reinterpret_cast<const char *>(bytes.data()+begin),at-begin);
  const bool emptyAllowed=std::string_view(field.name)=="DAY_SINGULAR" ||
   (std::string_view(field.name)=="CLASS_NAMES" && index==10) ||
   (std::string_view(field.name)=="EFFECTIVENESS_NAMES" && index==0);
  if(value.empty() && !emptyAllowed)malformed(std::string(field.name)+" empty field");
  if(formatArguments(value)!=field.arguments)malformed(std::string(field.name)+" format arguments");
  validateControls(value);total+=value.size();if(total>kOutputLimit)malformed("aggregate output bound");
  return std::pair<std::string,std::size_t>{std::move(value),at+1};
 };
 for(const auto &field:layout()) {
  std::vector<std::string> values;
  if(field.begin>=field.end || field.end>image || !field.count || field.count>85)malformed("named field extent/count");
  auto at=field.begin;
  for(unsigned i=0;i<field.count;++i) {
   if(field.pointers) {
    if(field.end-field.begin!=field.count*4 || !relocated.count(at+2) || word(bytes,at+2)!=kDataSegment)malformed(std::string(field.name)+" table relocation");
    const auto target=kDataBase+word(bytes,at);
    const auto bounds=targets(field.name).at(i);
    if(target!=bounds.first)malformed(std::string(field.name)+" pointer relationship");
    auto value=token(target,bounds.second,field,i);
    if(value.second!=bounds.second)malformed(std::string(field.name)+" ambiguous table string");
    values.push_back(std::move(value.first));at+=4;
   } else {
    auto value=token(at,field.end,field,i);values.push_back(std::move(value.first));at=value.second;
   }
  }
  if(at!=field.end)malformed(std::string(field.name)+" ambiguous/trailing field bytes");
  if(!_fields.emplace(field.name,std::move(values)).second)malformed("duplicate named field");
  _arguments.emplace(field.name,field.arguments);
 }
 for(const auto &layout:buttonLayouts())_buttons.emplace(layout.name,buttonTable(bytes,image,layout,XeenLanguage::English));
 // DOS Other Options reuses the title's first two positions, but constructs
 // its hotkey array on the stack at 0xc2ce/0xc2e7 rather than in a data table.
 auto other=_buttons.at("TITLE");other.resize(2);
 for(unsigned i=0;i<other.size();++i)other[i].key=scriptKey(bytes,kOtherButtonKeyOffsets[i],i,XeenLanguage::English);
 _buttons.emplace("OTHER",std::move(other));
 // Ending rows at the title's third position, keys for a won Darkside (E),
 // Clouds (V) and World (W) ending.
 std::vector<Button> endings;
 for(unsigned i=0;i<kEndingButtonKeyOffsets.size();++i) {
  auto ending=_buttons.at("TITLE").at(2);ending.key=scriptKey(bytes,kEndingButtonKeyOffsets[i],2+i,XeenLanguage::English);ending.slot=i;
  endings.push_back(ending);
 }
 _buttons.emplace("OTHER_ENDING",std::move(endings));
 for(const auto &layout:characterLayout())_characters.emplace(layout.name,mmodern::characters(bytes,layout,XeenLanguage::English));
 _windows=windows(bytes,0x3dbfe,XeenLanguage::English);
}
XeenDosText::XeenDosText(const std::vector<std::uint8_t> &cd,const std::vector<std::uint8_t> &russian):XeenDosText(cd) {
 constexpr auto ru=XeenLanguage::Russian;
 _language=ru;
 const auto loaded=loadImage(russian,kRussianLoadBase,ru);
 const auto image=loaded.size;const auto &relocated=loaded.relocated;
 const auto &entries=russianEntries();
 std::size_t total=0;
 std::set<std::string_view> seen;
 for(const auto &field:russianLayout()) {
  const std::string_view name(field.name);
  // The item name tables exist only in the Russian layout (the English names
  // come from the build-time catalog), and so does its one-page credits text.
  const bool item=!_fields.count(field.name) && name.size()>6 && name.substr(name.size()-6)=="_NAMES";
  const bool credits=(name=="CREDITS_TEXT" || name=="ITEM_BROKEN" || name=="ITEM_CURSED" || name=="ITEM_OF") && !_fields.count(field.name);
  if(!seen.insert(name).second || (!item && !credits && !_fields.count(field.name)) || !field.count || field.count>85 ||
     field.first>entries.size() || entries.size()-field.first<field.count)
   malformed(std::string(field.name)+" Russian field identity/extent",ru);
  std::vector<std::string> values;
  for(unsigned i=0;i<field.count;++i) {
   const auto [begin,end]=entries[field.first+i];
   if(begin<kRussianDataBase || begin>=end || end>image || end-begin-1>(credits?2*kTokenLimit:kTokenLimit) ||
      std::find(russian.begin()+begin,russian.begin()+end,0)!=russian.begin()+(end-1))
    malformed(std::string(field.name)+" field extent/terminator",ru);
   std::string value(reinterpret_cast<const char *>(russian.data()+begin),end-begin-1);
   const bool emptyAllowed=name=="DAY_SINGULAR" || name=="DAY_PLURAL" || (item && i==0) ||
    (name=="CLASS_NAMES" && i==10) || (name=="EFFECTIVENESS_NAMES" && i==0);
   if(value.empty() && !emptyAllowed)malformed(std::string(field.name)+" empty field",ru);
   if(formatArguments(value,ru)!=field.arguments)malformed(std::string(field.name)+" format arguments",ru);
   validateControls(value,ru);total+=value.size();if(total>kOutputLimit)malformed("aggregate output bound",ru);
   if(field.table) {
    // A far pointer into the data segment or into the overflow segments.
    const auto at=field.table+i*4;const auto segment=word(russian,at+2,ru);
    if(!relocated.count(at+2) || (segment!=kRussianDataSegment &&
       (segment<kRussianOverflowSegment || segment>=kRussianOverflowSegment+0x100)) ||
       kRussianLoadBase+std::size_t(segment)*16+word(russian,at,ru)!=begin)
     malformed(std::string(field.name)+" table pointer",ru);
   }
   values.push_back(std::move(value));
  }
  _fields[field.name]=std::move(values);_arguments[field.name]=field.arguments;
 }
 // Every English field is either replaced above or listed as CD-only.
 for(const auto &field:layout()) {
  const bool absent=std::find(russianAbsent().begin(),russianAbsent().end(),std::string_view(field.name))!=russianAbsent().end();
  if(absent==(seen.count(field.name)!=0))malformed(std::string(field.name)+" neither Russian nor CD-only",ru);
 }
 const auto englishChooser=_buttons.at("CHOOSER");
 for(const auto &layout:russianButtonLayouts()) {
  auto buttons=buttonTable(russian,image,layout,ru);
  // The panel's seven buttons stand for CD buttons 0-5 and 8 (Mr Wizard):
  // it has no Text and Speech toggles.
  if(std::string_view(layout.name)=="PANEL")buttons.back().slot=8;
  _buttons[layout.name]=std::move(buttons);
 }
 // Other Options at 0xbee4..0xbf8a, as the CD's at 0xc2c8..0xc36e.
 constexpr std::array<std::size_t,2> other{0xbeed,0xbf06};
 constexpr std::array<std::size_t,3> ending{0xbf2d,0xbf5c,0xbf8a};
 auto &others=_buttons.at("OTHER");
 for(unsigned i=0;i<others.size();++i){others[i]=_buttons.at("TITLE").at(i);others[i].key=scriptKey(russian,other[i],i,ru);}
 auto &endings=_buttons.at("OTHER_ENDING");
 for(unsigned i=0;i<endings.size();++i) {
  endings[i]=_buttons.at("TITLE").at(2);endings[i].key=scriptKey(russian,ending[i],2+i,ru);endings[i].slot=i;
 }
 for(const auto &layout:characterLayout(ru))_characters[layout.name]=mmodern::characters(russian,layout,ru);
 // Calibrated against the CD's: windows 0-22, 24-35, 37-39 and 41-47 are
 // equal; the panel (23) is 20 pixels shorter, 36 moved up and 40 is unused.
 _windows=windows(russian,0x3c6fa,ru);
 _keyboard=russianKeyboard(cd,russian,englishChooser,_buttons.at("CHOOSER"),_buttons.at("PANEL"));
}
const std::vector<XeenDosText::Button> &XeenDosText::buttons(std::string_view name) const {
 const auto it=_buttons.find(std::string(name));if(it==_buttons.end())throw std::out_of_range("Unknown DOS button table");return it->second;
}
const std::vector<std::string> &XeenDosText::table(std::string_view name) const {
 const auto it=_fields.find(std::string(name));if(it==_fields.end())throw std::out_of_range("Unknown DOS UI field");
 return it->second;
}
std::string XeenDosText::formatSignature(std::string_view text) {return formatArguments(text);}
const XeenDosText::Window &XeenDosText::window(unsigned index) const {
 if(index>=_windows.size())throw std::out_of_range("Unknown DOS window");
 return _windows[index];
}
std::string_view XeenDosText::arguments(std::string_view name) const {
 const auto it=_arguments.find(std::string(name));if(it==_arguments.end())throw std::out_of_range("Unknown DOS UI field");
 return it->second;
}
const std::string &XeenDosText::characters(std::string_view name) const {
 const auto it=_characters.find(std::string(name));if(it==_characters.end())throw std::out_of_range("Unknown DOS characters");
 return it->second;
}
const std::vector<XeenDosText::Characters> &XeenDosText::characterLayout(XeenLanguage language) {
 // CD file offsets of the immediates, read at their call sites.
 static const std::vector<Characters> english{
  {"FOOD_DAY_SUFFIX",{0x3be63,0x3be68}},   // singular, plural: CHARACTER_DETAILS food
  {"QUEST_ITEM_SUFFIX",{0x33b09,0x33b04}}, // singular, plural: QUEST_ITEM_COUNT
  {"SLOT_DIFFICULTY",{0x20540,0x20545}},   // Adventurer, Warrior: SLOT_DETAILS
  {"CLOCK_MERIDIEM",{0x1f600,0x1f5fb}}     // am, pm: GAME_INFORMATION
 };
 // The same instructions in the Russian program.
 static const std::vector<Characters> russian{
  {"FOOD_DAY_SUFFIX",{0x3b31e,0x3b323}},{"QUEST_ITEM_SUFFIX",{0x32fb6,0x32fb1}},
  {"SLOT_DIFFICULTY",{0x1ff59,0x1ff5e}},{"CLOCK_MERIDIEM",{0x1f019,0x1f014}}
 };
 return language==XeenLanguage::Russian?russian:english;
}
const std::vector<XeenDosRussianField> &XeenDosText::russianLayout() {
 static const std::vector<XeenDosRussianField> fields(std::begin(kRussianFields),std::end(kRussianFields));return fields;
}
const std::vector<std::pair<std::size_t,std::size_t>> &XeenDosText::russianEntries() {
 static const std::vector<std::pair<std::size_t,std::size_t>> entries(std::begin(kRussianEntries),std::end(kRussianEntries));return entries;
}
const std::vector<std::string_view> &XeenDosText::russianAbsent() {
 static const std::vector<std::string_view> names(std::begin(kRussianAbsent),std::end(kRussianAbsent));return names;
}
const std::vector<XeenDosText::ButtonLayout> &XeenDosText::russianButtonLayouts() {
 // Russian call sites: title 0xb84e (the CD's data offsets), chooser
 // 0x1fe72, difficulty 0x20477, panel 0x1e915 (seven buttons).
 static const std::vector<ButtonLayout> layouts{
  {"TITLE",0x4db62,0x4db76,0x4db7e,0x4db86,0x4db8e,0x4db92,4},
  {"CHOOSER",0x4db9a,0x4dbbc,0x4dbcc,0x4dbdc,0x4dbec,0x4dbfc,16},
  {"DIFFICULTY",0x4e082,0x4e088,0x4e08a,0x4e08c,0x4e08e,0x4e090,2},
  {"PANEL",0x4de5e,0x4de6e,0x4de75,0x4de7c,0x4de83,0x4de8a,7}
 };return layouts;
}
std::string_view XeenDosText::scalar(std::string_view name) const {
 const auto &values=table(name);if(values.size()!=1)throw std::invalid_argument("DOS UI field is a table");
 return values.front();
}
const std::vector<std::pair<std::size_t,std::size_t>> &XeenDosText::targets(std::string_view name) {
 static const std::unordered_map<std::string,std::vector<std::pair<std::size_t,std::size_t>>> bounds{
  {"DARKSIDE_MUSIC",{{0x50989,0x50993},{0x50993,0x5099d},{0x5099d,0x509a7},{0x509a7,0x509b2},{0x509b2,0x509bd},{0x509bd,0x509c8},{0x509c8,0x509d3},{0x509d3,0x509de},{0x509de,0x509e7},{0x509e7,0x509f2},{0x509f2,0x509fd},{0x509fd,0x50a08},{0x509de,0x509e7},{0x509d3,0x509de},{0x50a08,0x50a12},{0x50a12,0x50a1c},{0x50a1c,0x50a27},{0x50a08,0x50a12},{0x50a12,0x50a1c},{0x50a1c,0x50a27},{0x50a08,0x50a12},{0x50a27,0x50a30},{0x50a30,0x50a39},{0x50a39,0x50a42},{0x50a27,0x50a30},{0x50a30,0x50a39},{0x50a39,0x50a42},{0x50a27,0x50a30},{0x50a42,0x50a4d},{0x50a4d,0x50a58},{0x50a58,0x50a63},{0x50a42,0x50a4d},{0x50a4d,0x50a58},{0x50a58,0x50a63},{0x50a42,0x50a4d},{0x50a63,0x50a6a},{0x50a63,0x50a6a},{0x50a63,0x50a6a},{0x50a63,0x50a6a},{0x50a63,0x50a6a},{0x50a63,0x50a6a},{0x50a63,0x50a6a}}},
   {"CLOUDS_MUSIC",{{0x5095b,0x50966},{0x50966,0x5096d},{0x5096d,0x50976},{0x50976,0x50980},{0x50980,0x50989},{0x50989,0x50993}}},
  {"CLOUDS_LOCATION_MUSIC",{{0x50a6a,0x50a71},{0x50a71,0x50a79},{0x50a79,0x50a81},{0x50a81,0x50a8a},{0x50a8a,0x50a93},{0x50a93,0x50a9d},{0x50a9d,0x50aa7}}},
  {"WARZONE_SUFFIXES",{{0x53f3e,0x53f41},{0x53f41,0x53f44},{0x53f44,0x53f47},{0x53f47,0x53f4a},{0x53f3e,0x53f41},{0x53f3e,0x53f41},{0x53f3e,0x53f41},{0x53f3e,0x53f41},{0x53f3e,0x53f41},{0x53f3e,0x53f41}}},
  {"MONSTER_SPECIAL_ATTACKS",{{0x517d8,0x517dd},{0x50dae,0x50db4},{0x517dd,0x517e2},{0x517e2,0x517e7},{0x517e7,0x517ec},{0x517ec,0x517f3},{0x517f3,0x517fa},{0x517fa,0x51802},{0x51802,0x51809},{0x51809,0x51810},{0x51810,0x51819},{0x51819,0x51820},{0x51820,0x51828},{0x51828,0x5182e},{0x5182e,0x51836},{0x51836,0x5183d},{0x5183d,0x51845},{0x51845,0x5184c},{0x5184c,0x51851},{0x51851,0x51856},{0x51856,0x5185c},{0x5185c,0x51861},{0x51861,0x51867}}},
 {"QUEST_ITEM_NAMES",{{0x50d42,0x50d55},{0x50d55,0x50d70},{0x50d70,0x50d8f},{0x50d8f,0x50db4},{0x50db4,0x50dda},{0x50dda,0x50df6},{0x50df6,0x50e10},{0x50e10,0x50e25},{0x50e25,0x50e4b},{0x50e4b,0x50e5e},{0x50e5e,0x50e74},{0x50e74,0x50e88},{0x50e88,0x50ea1},{0x50ea1,0x50eb8},{0x50eb8,0x50eca},{0x50eca,0x50ee7},{0x50ee7,0x50ef9},{0x50ef9,0x50f05},{0x50f05,0x50f1c},{0x50f1c,0x50f32},{0x50f32,0x50f49},{0x50f49,0x50f5f},{0x50f5f,0x50f77},{0x50f77,0x50f90},{0x50f90,0x50fa4},{0x50fa4,0x50fb7},{0x50fb7,0x50fca},{0x50fca,0x50fdc},{0x50fdc,0x50fe7},{0x50fe7,0x50ff2},{0x50ff2,0x50ffd},{0x50ffd,0x5100c},{0x5100c,0x5101a},{0x5101a,0x51024},{0x51024,0x5102b},{0x5102b,0x5103e},{0x5103e,0x51051},{0x51051,0x51062},{0x51062,0x51075},{0x51075,0x51085},{0x51085,0x510a0},{0x510a0,0x510bc},{0x510bc,0x510d7},{0x510d7,0x510f3},{0x510f3,0x5110b},{0x5110b,0x5111f},{0x5111f,0x51136},{0x51136,0x5114c},{0x5114c,0x51169},{0x51169,0x51180},{0x51180,0x51198},{0x51198,0x511b6},{0x511b6,0x511cb},{0x511cb,0x511d9},{0x511d9,0x511ea},{0x511ea,0x511f7},{0x511f7,0x51206},{0x51206,0x51218},{0x51218,0x5121f},{0x5121f,0x51230},{0x51230,0x5124f},{0x5124f,0x51257},{0x51257,0x51260},{0x51260,0x5126e},{0x5126e,0x51279},{0x51279,0x51281},{0x51281,0x5129a},{0x5129a,0x512b2},{0x512b2,0x512cb},{0x512cb,0x512e1},{0x512e1,0x512ef},{0x512ef,0x51304},{0x51304,0x51313},{0x51313,0x51320},{0x51320,0x51338},{0x51338,0x5134f},{0x5134f,0x51368},{0x51368,0x51371},{0x51371,0x5138c},{0x5138c,0x51396},{0x51396,0x513a3},{0x513a3,0x513b1},{0x513b1,0x513be},{0x513be,0x513ca},{0x513ca,0x513d6}}},
  {"ELEMENTAL_NAMES",{{0x517dd,0x517e2},{0x517e2,0x517e7},{0x517e7,0x517ec},{0x51969,0x51975},{0x517f3,0x517fa},{0x50dae,0x50db4}}},
 {"ATTRIBUTE_NAMES",{{0x51975,0x5197b},{0x5197b,0x51985},{0x51985,0x51991},{0x51991,0x51997},{0x51997,0x519a0},{0x519a0,0x519a5},{0x519a5,0x519b0},{0x517c6,0x517d3},{0x519b0,0x519bc},{0x519bc,0x519c5}}},
 {"EFFECTIVENESS_NAMES",{{0x5093a,0x5093b},{0x513d6,0x513de},{0x513de,0x513e5},{0x513e5,0x513ec},{0x513ec,0x513f1},{0x513f1,0x513fa},{0x513fa,0x51401}}},
 {"WHO_WILL_ACTIONS",{{0x51a5f,0x51a6a},{0x51a6a,0x51a74},{0x51a74,0x51a80},{0x51a80,0x51a8c}}},
 {"WHO_ACTIONS",{{0x51a8c,0x51a93},{0x51a93,0x51a98},{0x51a98,0x51a9e},{0x51a9e,0x51aa3},{0x51aa3,0x51aa9},{0x51aa9,0x51aae},{0x51aae,0x51ab4},{0x51ab4,0x51ab9},{0x51ab9,0x51abe},{0x51abe,0x51ac4},{0x51ac4,0x51aca},{0x51aca,0x51ace},{0x51ace,0x51ad2},{0x51ad2,0x51ad6},{0x51ad6,0x51adb},{0x51adb,0x51ae1},{0x51ae1,0x51ae9},{0x51ae9,0x51aee},{0x51aee,0x51af6},{0x51af6,0x51b02},{0x51b02,0x51b07},{0x51b07,0x51b0c},{0x51b0c,0x51b10},{0x51b10,0x51b15},{0x51b15,0x51b1a},{0x51b1a,0x51b1e},{0x51b1e,0x51b23},{0x51b23,0x51b27},{0x51b27,0x51b2c},{0x51b2c,0x51b32},{0x51b32,0x51b37},{0x51ad2,0x51ad6}}},
 {"RACE_NAMES",{{0x51bbb,0x51bc1},{0x51bc1,0x51bc5},{0x51bc5,0x51bcb},{0x51bcb,0x51bd1},{0x51bd1,0x51bd7}}},
 {"SEX_NAMES",{{0x51bd7,0x51bdc},{0x51bdc,0x51be3}}},
 {"CONDITION_NAMES",{{0x51be3,0x51bea},{0x51bea,0x51bf7},{0x5184c,0x51851},{0x51bf7,0x51c00},{0x51c00,0x51c09},{0x51802,0x51809},{0x51c09,0x51c11},{0x51c11,0x51c17},{0x51809,0x51810},{0x51c17,0x51c21},{0x51c21,0x51c2a},{0x51c2a,0x51c34},{0x51c34,0x51c40},{0x5185c,0x51861},{0x51861,0x51867},{0x51c40,0x51c4b},{0x51a13,0x51a18}}},
 {"STAT_NAMES",{{0x51975,0x5197b},{0x5197b,0x51985},{0x51985,0x51991},{0x51c4b,0x51c55},{0x51991,0x51997},{0x51997,0x519a0},{0x519a0,0x519a5},{0x51c55,0x51c59},{0x51c59,0x51c5f},{0x519b0,0x519bc},{0x519a5,0x519b0},{0x517c6,0x517d3},{0x51c5f,0x51c6b},{0x51c6b,0x51c72},{0x51c72,0x51c79},{0x51c79,0x51c84}}},
 {"CONSUMABLE_NAMES",{{0x518f2,0x518f7},{0x517d3,0x517d8},{0x51c84,0x51c89},{0x51c89,0x51c93}}},
 {"SKILL_NAMES",{{0x51c93,0x51ca0},{0x51ca0,0x51cac},{0x51cac,0x51cb7},{0x51cb7,0x51cc4},{0x51cc4,0x51cd1},{0x51cd1,0x51cda},{0x51cda,0x51cea},{0x51cea,0x51cf3},{0x51cf3,0x51cfc},{0x51cfc,0x51d08},{0x51d08,0x51d12},{0x51d12,0x51d1e},{0x51d1e,0x51d2c},{0x51d2c,0x51d3c},{0x51d3c,0x51d44},{0x51d44,0x51d4c},{0x51d4c,0x51d5e},{0x51d5e,0x51d6b}}},
 {"RATING_TEXT",{{0x51d6b,0x51d77},{0x51d77,0x51d81},{0x51d7c,0x51d81},{0x51d81,0x51d8a},{0x51d86,0x51d8a},{0x51d8a,0x51d92},{0x51a13,0x51a18},{0x51d92,0x51d9c},{0x51d9c,0x51da1},{0x51da1,0x51dab},{0x51dab,0x51db1},{0x51db1,0x51db7},{0x51db7,0x51dbf},{0x51dbf,0x51dca},{0x51dca,0x51dd3},{0x51dd3,0x51ddd},{0x51ddd,0x51de8},{0x51de8,0x51df4},{0x51df4,0x51dff},{0x51dff,0x51e0a},{0x51e0a,0x51e13},{0x51e13,0x51e1b},{0x51e1b,0x51e29},{0x51e29,0x51e32}}},
 {"CLASS_NAMES",{{0x5191f,0x51926},{0x51926,0x5192e},{0x5192e,0x51935},{0x51935,0x5193c},{0x5193c,0x51945},{0x51945,0x5194c},{0x5194c,0x51952},{0x51952,0x5195c},{0x5195c,0x51962},{0x51962,0x51969},{0x5093a,0x5093b}}},
 {"CATEGORY_NAMES",{{0x518f7,0x518ff},{0x518ff,0x51905},{0x51905,0x51911},{0x51911,0x5191f}}},
 {"ITEM_ACTIONS",{{0x518c8,0x518ce},{0x518ce,0x518d5},{0x518d5,0x518d9},{0x518d9,0x518e1},{0x518e1,0x518e9},{0x518e9,0x518f2},{0x518f2,0x518f7}}},
 {"WHERE_NAMES",{{0x51a54,0x51a5a},{0x51a5a,0x51a5f}}},
 {"BTN_EQUIP",{{0x51875,0x51880}}},{"BTN_REMOVE",{{0x51880,0x51889}}},
 {"BTN_DISCARD",{{0x51889,0x51893}}},{"BTN_QUEST",{{0x51893,0x5189e}}},
 {"BTN_BUY",{{0x5189e,0x518a7}}},{"BTN_SELL",{{0x518a7,0x518b1}}},
 {"BTN_IDENTIFY",{{0x518b1,0x518bf}}},{"BTN_FIX",{{0x518bf,0x518c8}}}
 };
 const auto it=bounds.find(std::string(name));if(it==bounds.end())throw std::out_of_range("Unknown DOS UI pointer table");return it->second;
}
}
