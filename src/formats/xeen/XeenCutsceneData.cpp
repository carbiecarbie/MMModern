#include "formats/xeen/XeenCutsceneData.h"
#include "formats/xeen/XeenAudioConfig.h"
#include "formats/xeen/XeenDosText.h"
#include "formats/xeen/XeenRussianTranslation.h"
#include <algorithm>
#include <cstdio>
#include <stdexcept>
#include <zlib.h>
namespace mmodern {
namespace {
[[noreturn]] void bad() {throw std::runtime_error("Clouds intro unavailable: missing or different WORLD/XEEN.EXE (calibrated English CD build required)");}
unsigned word(const std::vector<std::uint8_t> &b,std::size_t p) {if(p+2>b.size())bad();return b[p]|unsigned(b[p+1])<<8;}
std::vector<std::uint8_t> read(const ReadOnlyDataFile &file) {
 auto in=file.open();if(in->size()>1024*1024)bad();std::vector<std::uint8_t> b(in->size());
 if(in->read(b.data(),b.size())!=b.size())bad();return b;
}
std::string token(const std::vector<std::uint8_t> &b,std::size_t p,std::size_t limit) {
 if(p>=limit || limit>b.size())bad();auto end=std::find(b.begin()+p,b.begin()+limit,0);
 if(end==b.begin()+limit)bad();return {b.begin()+p,end};
}
std::string numbered(const std::string &pattern,unsigned n) {
 char name[32];const bool signedArgument=pattern.find("%d")!=std::string::npos || pattern.find("%03d")!=std::string::npos;
 const auto size=signedArgument?std::snprintf(name,sizeof(name),pattern.c_str(),int(n)):std::snprintf(name,sizeof(name),pattern.c_str(),n);
 if(size<=0 || size>=int(sizeof(name)))bad();return name;
}
}
XeenCutsceneData XeenCutsceneData::installed(const GameInstallation &installation) {
 if(!installation.uiModule || !installation.configuration)bad();
 std::filesystem::path exe;
 const auto folder=installation.uiModule->physicalPath.parent_path();if(!std::filesystem::is_directory(folder))bad();
 for(const auto &entry:std::filesystem::directory_iterator(folder)) {
  auto name=entry.path().filename().u8string();for(auto &c:name)if(c>='A'&&c<='Z')c+=32;
  if(name=="xeen.exe") {if(!exe.empty() || !entry.is_regular_file())bad();exe=entry.path();}
 }
 if(exe.empty())bad();auto data=parse(read(ReadOnlyDataFile::plain(exe)),read(*installation.configuration));
 if(installation.translation)data.applyRussianText(read(ReadOnlyDataFile::plain(installation.translation->program(true))));
 return data;
}
void XeenCutsceneData::applyRussianText(const std::vector<std::uint8_t> &b) {
 // Darkside of Xeen RUS 1.2 XEEN.EXE: data segment 0x19af at file 0x1c6d0.
 // Each text is named by the push the CD names its counterpart with.
 if(b.size()!=142257 || word(b,0)!=0x5a4d || word(b,8)*16!=0x2be0 ||
    crc32(0,b.data(),static_cast<uInt>(b.size()))!=0x52021807UL)
  throw std::runtime_error("Russian cutscene text unavailable: different translated XEEN.EXE");
 constexpr auto ru=XeenLanguage::Russian;
 const auto text=[&](std::size_t p,const std::string &english) {
  auto value=token(b,p,std::min<std::size_t>(b.size(),p+1024));XeenDosText::validateControls(value,ru);
  if(value.empty() || XeenDosText::formatSignature(value)!=XeenDosText::formatSignature(english))bad();
  return value;
 };
 labels=text(0x1e8c6,labels);captionFormat=text(0x1fcca,captionFormat);
 russianCaptions=true;
 ending.scorePages[0]=text(0x1f861,ending.scorePages[0]);ending.scorePages[1]=text(0x1e84d,ending.scorePages[1]);
 auto &de=darksideEnding;
 constexpr std::size_t pages[]{0x1f038,0x1f123};
 for(unsigned i=0;i<2;++i) {
  const auto p=0x1f030+4*i;
  if(word(b,p+2)!=0x19af || 0x1c6d0+word(b,p)!=pages[i])bad();
  de.scorePages[i]=text(pages[i],de.scorePages[i]);
 }
 de.scoreFormats[0]=text(0x1f965,de.scoreFormats[0]);de.scoreFormats[1]=text(0x1e926,de.scoreFormats[1]);
 auto &we=worldEnding;
 constexpr std::size_t formats[]{0x1f6b4,0x1f6c4,0x1f6d4,0x1f6e4};
 for(unsigned i=0;i<4;++i)we.formats[i]=text(formats[i],we.formats[i]);
 we.opening=text(0x1f719,we.opening);
 // CD tokens 21, 22, 51, 53, 55, 57, 61 and 104; the second is pushed past a
 // reassembler mark that overlays the start of its string.
 constexpr std::size_t captions[]{0x1e54b,0x217b1,0x1f8e3,0x1f99e,0x1f9d9,0x1fa2c,0x1de54,0x1ddc6};
 for(unsigned i=0;i<8;++i)we.captions[i]=text(captions[i],we.captions[i]);
}
XeenCutsceneData XeenCutsceneData::parse(const std::vector<std::uint8_t> &b,const std::vector<std::uint8_t> &cfg) {
 // Part 0 identity plus MZ, pointer and bounded table checks. CRC refuses any
 // differing image, including changes outside the consumed tables.
 if(b.size()!=137737 || word(b,0)!=0x5a4d || word(b,8)*16!=0x2e30 ||
    crc32(0,b.data(),static_cast<uInt>(b.size()))!=0xaf60a284UL)bad();
 if(!XeenAudioConfig::hasSupportedFileSize(cfg.size()))throw std::runtime_error("Clouds intro unavailable: malformed WORLD/XEEN.CFG");
 XeenCutsceneData d;d.digitalDevice=word(cfg,0);d.musicDevice=word(cfg,4);
 constexpr std::size_t offsets[]{0x1f645,0x1f656,0x1f677,0x1f682,0x1f68e,0x1f697,
  0x1f6a1,0x1f6aa,0x1f6b7,0x1f6bf,0x1f6c7,0x1f6d1,0x1f6dc,0x1f6e5,0x1f6ee,
  0x1f6fb,0x1f708,0x1f712,0x1f71c,0x1f726,0x1f730,0x1f73a,0x1f745,0x1f74f,0x1f7b3,0x1f7bf};
 for(unsigned i=0;i<ResourceCount;++i)d.resources[i]=token(b,offsets[i],offsets[i]+32);
 for(unsigned i=0;i<14;++i) {
  if(word(b,0x1f542+4*i)!=0x1aa5)bad();
  const auto target=0x1d880+word(b,0x1f540+4*i);
  if(target<0x1f5bd || target>=0x1f645)bad();d.voices[i]=token(b,target,0x1f645);
  d.rows[i]=b.at(0x1f578+i);if(d.rows[i]>=8)bad();
 }
 for(unsigned i=0;i<248;++i) {
  d.mouths[i]=b.at(0x1f448+i);d.waits[i]=word(b,0x1f258+2*i);
  if(d.mouths[i]>4)bad();
 }
 for(unsigned i=0;i<16;++i) {d.towerLeft[i]=b.at(0x1f586+i);d.towerRight[i]=b.at(0x1f596+i);d.towerY[i]=b.at(0x1f5a6+i);}
 d.labels=token(b,0x1f759,0x1f7b3);XeenDosText::validateControls(d.labels);
 // Caption helper 0x11971 passes DS:36e0 to the original formatter.
 d.captionFormat=token(b,0x20f60,0x20fa0);XeenDosText::validateControls(d.captionFormat);
 if(d.captionFormat.find("%s")==std::string::npos || d.captionFormat.find('%',d.captionFormat.find('%')+1)!=std::string::npos)bad();
 d.handPattern=token(b,0x1f003,0x1f010);d.marblePattern=token(b,0x1f010,0x1f020);
 // Only the calibrated integer substitution is admitted to snprintf.
 if(d.handPattern.find("%02u")!=4 || d.handPattern.find('%',5)!=std::string::npos ||
    d.marblePattern.find("%02u")!=4 || d.marblePattern.find('%',5)!=std::string::npos)bad();
 auto &e=d.ending;
 for(unsigned i=0;i<8;++i){e.flyingX[i]=std::int8_t(b.at(0x1d91c+i));e.flyingY[i]=std::int8_t(b.at(0x1d924+i));}
 e.initialFlying=b.at(0x1d92c);if(e.initialFlying>=8)bad();
 e.scorePages[0]=token(b,0x1fa5b,0x1fae3);e.scorePages[1]=token(b,0x1fae3,0x1fc00);
 for(const auto &page:e.scorePages)XeenDosText::validateControls(page);
 constexpr std::size_t endingOffsets[]{0x1f8d1,0x1f8e9,0x1f8f3,0x1f93b,0x1f92e,0x1f924,0x1f943,0x1f94d,0x1f957,
  0x1f964,0x1f96e,0x1f97a,0x1f984,0x1f990,0x1f999,0x1f9a2,0x1f9ad,0x1f9b8,0x1f9c3,0x1f9cd,0x1f9da,0x1f9e7,
  0x1f9f1,0x1f9fd,0x1fa09,0x1fa11,0x1fa1c};
 static_assert(std::size(endingOffsets)==Ending::Count);
 for(unsigned i=0;i<Ending::Count;++i)e.resources[i]=token(b,endingOffsets[i],endingOffsets[i]+24);
 const auto pattern=[&](std::size_t p,const char *conversion) {
  auto value=token(b,p,p+24);const auto at=value.find('%');
  if(at==std::string::npos || value.compare(at,std::char_traits<char>::length(conversion),conversion)!=0 || value.find('%',at+1)!=std::string::npos)bad();
  return value;
 };
 const auto prec=pattern(0x1f8da,"%02u"),vort=pattern(0x1f8fc,"%02u"),cast=pattern(0x1f909,"%02u");
 const auto lord=pattern(0x1f916,"%d"),power=pattern(0x1fa51,"%d");
 const auto idle=pattern(0x1fa38,"%03d"),attack=pattern(0x1fa41,"%03d");
 const auto voc=pattern(0x1fa4a,"%s");
 for(unsigned i=0;i<41;++i)e.prec[i]=numbered(prec,i+1);
 for(unsigned i=0;i<20;++i)e.vortex[i]=numbered(vort,i+1);
 for(unsigned i=0;i<6;++i) {
  e.castleTop[i]=numbered(cast,i+1);e.castleBottom[i]=e.castleTop[i];
  if(e.castleBottom[i].size()<4)bad();e.castleBottom[i][3]='b'; // EXE 0x8b9a.
  e.castleFrames[i]=b.at(0x1f812+i);if(!e.castleFrames[i] || e.castleFrames[i]>32)bad();
  e.powers[i]=numbered(power,i);
 }
 for(unsigned i=0;i<3;++i) {
  e.darkLord[i]=numbered(lord,i+1);
  if(word(b,0x1f88c+4*i)!=0x1aa5)bad();
  const auto target=0x1d880+word(b,0x1f88a+4*i);
  if(target<0x1f896 || target>=0x1f8b4)bad();e.kingVoices[i]=token(b,target,0x1f8b4);
  e.randomWords[i]=word(b,0x13e32+2*i); // CS:16f2, private EXE source.
 }
 for(unsigned i=0;i<13;++i) {
  e.kingLeft[i]=std::int16_t(word(b,0x1f818+2*i));e.kingRight[i]=std::int16_t(word(b,0x1f832+2*i));e.kingY[i]=std::int16_t(word(b,0x1f84c+2*i));
 }
 for(unsigned i=0;i<9;++i){e.mirrorX[i]=std::int16_t(word(b,0x1f866+2*i));e.mirrorY[i]=std::int16_t(word(b,0x1f878+2*i));}
 const auto cue=[&](std::size_t table,unsigned index,std::size_t none) {
  const auto target=0x8970+word(b,table+2*index);
  if(target==none)return std::uint8_t(0);
  if(target<0x8afd || target>0x9025 || b.at(target)!=0x6a || (b.at(target+1)!=33 && b.at(target+1)!=34))bad();
  return b.at(target+1);
 };
 for(unsigned i=0;i<5;++i){const auto frame=word(b,0xa8ba+2*i);if(frame>=e.stormFm.size())bad();e.stormFm[frame]=cue(0xa8c4,i,0);}
 constexpr std::size_t cueTables[]{0xa89a,0xa87c,0xa85e,0xa840},noCue[]{0x8d2b,0x8e22,0x8f22,0x9025};
 for(unsigned t=0;t<4;++t)for(unsigned i=0;i<(t?15u:16u);++i)e.vortexFm[t][i]=cue(cueTables[t],i,noCue[t]);
 for(unsigned i=0;i<e.parade.size();++i) {
  auto &actor=e.parade[i];actor.selector=b.at(0x1f7c8+i);if(actor.selector>=90)bad();
  const auto p=0x1d94e + 40*actor.selector;std::copy_n(b.begin()+p,40,actor.metadata.begin());
  if(actor.metadata[1]>=90)bad();
  actor.idle=numbered(idle,actor.metadata[1]);actor.attack=numbered(attack,actor.metadata[1]);
  const auto target=0x2e30+16*word(b,p+6)+word(b,p+4);
  if(target<0x1d880 || target>=0x1f7c8)bad();
  const auto stem=token(b,target,std::min<std::size_t>(b.size(),target+32));
  actor.voice=voc;actor.voice.replace(actor.voice.find("%s"),2,stem);
 }
 auto &de=d.darksideEnding;
 for(std::size_t p=0x203da;p<0x208c2;) {
  auto name=token(b,p,0x208c2);if(name.empty())bad();p+=name.size()+1;de.resources.push_back(std::move(name));
 }
 if(de.resources.size()!=121)bad();
 for(unsigned i=0;i<2;++i) {
  const auto p=0x2023e + 4*i;
  const auto target=0x2e30+16*word(b,p+2)+word(b,p);
  if(target<0x20246 || target>=0x203da)bad();
  de.scorePages[i]=token(b,target,0x203da);XeenDosText::validateControls(de.scorePages[i]);
  de.scoreFormats[i]=token(b,i?0x1efdb:0x1efb6,i?0x1f003:0x1efdb);
  XeenDosText::validateControls(de.scoreFormats[i]);
 }
 auto &we=d.worldEnding;
 for(std::size_t p=0x208c2;p<0x20f60 && we.strings.size()<106;) {
  auto value=token(b,p,0x20f60);if(value.empty())bad();p+=value.size()+1;
  we.strings.push_back(std::move(value));
 }
 if(we.strings.size()!=106 || we.strings[24]!="cd1%c1.eg2" || we.strings[27]!="cd2%c1.eg2" ||
    we.strings[28]!="cd2%c2.eg2" || we.strings[34]!="cd3%c%d.eg2" || we.strings[103]!="white.pal")bad();
 for(unsigned i=0;i<4;++i){we.formats[i]=we.strings[i];if(we.formats[i].find("%s")==std::string::npos)bad();}
 we.opening=we.strings[8];
 constexpr unsigned captionTokens[]{21,22,51,53,55,57,61,104};
 for(unsigned i=0;i<8;++i)we.captions[i]=we.strings[captionTokens[i]];
 for(const auto *text:{&we.opening,&we.formats[0],&we.formats[1],&we.formats[2],&we.formats[3]})XeenDosText::validateControls(*text);
 for(const auto &text:we.captions)XeenDosText::validateControls(text);
 auto &dark=d.darkside;
 std::size_t name=0x1feb8;
 for(auto &resource:dark.resources) {
  resource=token(b,name,0x2023d);if(resource.empty())bad();name+=resource.size()+1;
 }
 if(name!=0x2023d || dark.resources[Darkside::BirdPattern]!="bird%02d.int" ||
    dark.resources[Darkside::DropPattern]!="drop%d.int" || dark.resources[Darkside::FirePattern]!="wfire%u.int")bad();
 dark.song=token(b,0x1ef83,0x1efa0);dark.alternateSong=token(b,0x1ef78,0x1ef83);
 dark.pyramidScratch=token(b,0x1f202,0x1f217);dark.startupScratch=token(b,0x1f217,0x1f230);
 for(unsigned t=0;t<3;++t) {
  for(unsigned i=0;i<12;++i)dark.title[t][i]=std::int16_t(word(b,0x1fb60+t*24+i*2));
  for(unsigned i=0;i<15;++i)dark.pyramid[t][i]=std::int16_t(word(b,0x1fba8+t*30+i*2));
 }
 for(unsigned t=0;t<2;++t)for(unsigned i=0;i<10;++i)dark.room[t][i]=std::int16_t(word(b,0x1fc02+t*20+i*2));
 for(unsigned i=0;i<36;++i){dark.roomFrames[i]=word(b,0x1fc2a+i*2);if(dark.roomFrames[i]>9)bad();}
 for(unsigned t=0;t<8;++t)for(unsigned i=0;i<32;++i)dark.ball[t][i]=std::int16_t(word(b,0x1fcb6+t*64+i*2));
 for(auto frame:dark.ball[1])if(frame<0 || frame>3)bad();
 const auto cues=[&](auto &out,std::size_t offset,unsigned frames,std::size_t low,std::size_t high) {
  for(unsigned i=0;i<out.size();++i) {
   auto &cue=out[i];cue.key=word(b,offset+i*2);cue.target=word(b,offset+out.size()*2+i*2)+0xa8c0;
   if(cue.key>=frames || cue.target<low || cue.target>high)bad();
   for(unsigned j=0;j<i;++j)if(out[j].key==cue.key)bad();
  }
 };
 cues(dark.birdCues,0xd60a,81,0xcff3,0xd021);
 cues(dark.nwcTailCues,0xd626,42,0xabb7,0xabd2);
 cues(dark.nwcCues,0xd63e,55,0xab2e,0xab3d);
 for(const auto &c:dark.birdCues)if(c.target!=0xcff3 && c.target!=0xd001 && c.target!=0xd00b && c.target!=0xd013 && c.target!=0xd01a && c.target!=0xd021)bad();
 for(const auto &c:dark.nwcTailCues)if(c.target!=0xabb7 && c.target!=0xabbb && c.target!=0xabbf && c.target!=0xabc3 && c.target!=0xabd2)bad();
 for(const auto &c:dark.nwcCues)if(c.target!=0xab2e && c.target!=0xab35 && c.target!=0xab3d)bad();
 return d;
}
XeenCutsceneData::Captions XeenCutsceneData::captions(const std::vector<std::uint8_t> &b,XeenLanguage language) {
 if(b.empty() || b.size()>65535 || b.back()!=0)throw std::runtime_error("Malformed cutscene captions");
 Captions result;std::size_t start=0;
 for(std::size_t i=0;i<b.size();++i)if(b[i]==0) {
  result.offsets.push_back(std::uint16_t(start));result.records.emplace_back(b.begin()+start,b.begin()+i);
  XeenDosText::validateControls(result.records.back(),language);start=i+1;
 }
 return result;
}
const std::string &XeenCutsceneData::Captions::record(unsigned index,unsigned bound) const {
 if(index>=records.size() || records[index].empty() || records[index].size()+1>bound)throw std::runtime_error("Invalid cutscene caption record");
 return records[index];
}
std::string XeenCutsceneData::firstCaption(const std::vector<std::uint8_t> &b,XeenLanguage language) {
 auto text=token(b,0,std::min<std::size_t>(800,b.size()));
 if(text.empty())throw std::runtime_error("Empty Clouds intro caption record");XeenDosText::validateControls(text,language);return text;
}
std::string XeenCutsceneData::hand(unsigned n) const {if(n>15)bad();return numbered(handPattern,n);}
std::string XeenCutsceneData::marble(unsigned n) const {if(n<1 || n>4)bad();return numbered(marblePattern,n);}
std::string XeenCutsceneData::Darkside::bird(unsigned n) const {if(n<1 || n>11)bad();return numbered(resources[BirdPattern],n);}
const std::string &XeenCutsceneData::DarksideEnding::resource(const char *name) const {
 const auto i=std::find(resources.begin(),resources.end(),name);
 if(i==resources.end())throw std::runtime_error(std::string("Missing Darkside ending resource: ")+name);
 return *i;
}
const std::string &XeenCutsceneData::WorldEnding::resource(const char *name) const {
 const auto i=std::find(strings.begin(),strings.end(),name);
 if(i==strings.end())throw std::runtime_error(std::string("Missing World ending resource: ")+name);
 return *i;
}
std::string XeenCutsceneData::WorldEnding::cd(unsigned scene,unsigned index) const {
 // 0x10033..0x10063, 0x100fb..0x1015f, 0x1022f..0x1026d: letters a..z,
 // then cd2i2 and the cd3 member number after each alphabet.
 char name[32];
 if(scene==1 && index<4)std::snprintf(name,sizeof(name),strings.at(24).c_str(),'a'+int(index));
 else if(scene==2 && index<26)std::snprintf(name,sizeof(name),strings.at(27).c_str(),'a'+int(index));
 else if(scene==2 && index<34)std::snprintf(name,sizeof(name),strings.at(28).c_str(),'a'+int(index-26));
 else if(scene==2 && index==34)return strings.at(29);
 else if(scene==3 && index<67)std::snprintf(name,sizeof(name),strings.at(34).c_str(),'a'+int(index%26),int(index/26+1));
 else bad();
 return name;
}
std::string XeenCutsceneData::Darkside::drop(unsigned n) const {if(n<1 || n>4)bad();return numbered(resources[DropPattern],n);}
std::string XeenCutsceneData::Darkside::fire(unsigned n) const {if(n<1 || n>7)bad();return numbered(resources[FirePattern],n);}
}
