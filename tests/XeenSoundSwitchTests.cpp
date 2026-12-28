#include "XeenMidiCapture.h"
#include "app/XeenAudio.h"
#include "app/XeenFmSource.h"
#include "compat/XeenSc55.h"
#include "compat/scummvm/XeenMt32.h"
#include "formats/xeen/XeenAssetSource.h"
#include "games/xeen/XeenInstallationDetector.h"
#include "games/xeen/XeenSpeaker.h"
#include "games/xeen/XeenServiceAnimation.h"
#include "formats/xeen/XeenDosText.h"
#include <set>
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <thread>
namespace mmodern {
struct RolmusOracleTestAccess {
 static bool aligned(const PromusDriver &a,const PromusDriver &b) {
  const auto &x=a._music,&y=b._music;
  return x.playing==y.playing && x.pos==y.pos && x.countdown==y.countdown && x.stack==y.stack;
 }
};
}
using namespace mmodern;
using namespace xeen_capture;
namespace fs=std::filesystem;
namespace {
thread_local bool callback=false;
thread_local unsigned allocations=0,releases=0;
void check(bool ok,const char *text){if(!ok)throw std::runtime_error(text);}
}
void *operator new(std::size_t n) {
 if(callback)++allocations;
 if(auto *p=std::malloc(n?n:1))return p;
 throw std::bad_alloc();
}
void operator delete(void *p) noexcept {if(callback && p)++releases;std::free(p);}
void operator delete(void *p,std::size_t) noexcept {::operator delete(p);}
void *operator new[](std::size_t n){return ::operator new(n);}
void operator delete[](void *p) noexcept {::operator delete(p);}
void operator delete[](void *p,std::size_t) noexcept {::operator delete(p);}

namespace {
using Archive=XeenSceneArchive;
using Driver=PromusDriver;
Driver::Bytes resourceBytes(Bytes value){return std::make_shared<const Bytes>(std::move(value));}
void lockstep(XeenAssetSource &assets,const XeenAudio::Loader &load,const Bytes &module) {
 const XeenDosText text(module);
 std::set<std::pair<std::string,Archive>> songs;
 for(const auto &n:text.table("CLOUDS_MUSIC"))songs.emplace(n,Archive::Clouds);
 for(const auto &n:text.table("CLOUDS_LOCATION_MUSIC"))songs.emplace(n,Archive::Clouds);
 for(const auto &n:text.table("DARKSIDE_MUSIC"))songs.emplace(n,Archive::DarksideOnly);
 for(unsigned action=0;action<6;++action)songs.emplace(XeenServiceAnimation::darksideSong(action),Archive::DarksideOnly);
 for(const auto *n:{"inn.m","newbrigh.m","twnnitea.m","mm4theme.m","bigtheme.m","cantheme.m","nwblksmt.m",
                    "outday3.m","sf17.m","genesis.m","endgame.m","castle.m","sf05.m","dungeon.m","dungeon2.m"})
  for(auto a:{Archive::Clouds,Archive::DarksideOnly,Archive::IntroOnly})
   if(assets.hasSceneResource(n,a))songs.emplace(n,a);
 unsigned checked=0;
 for(const auto &[name,archive]:songs) {
  if(!assets.hasSceneResource(name,archive))continue;
  // Scene lookup also sees INTRO and DARK. A Clouds song read uses
  // XEEN.CC alone, so do not count the five other-archive hits twice.
  Driver::Bytes song;
  try{song=resourceBytes(load(name,archive));}
  catch(const std::runtime_error &e) {
   if(archive!=Archive::Clouds || e.what()!="Missing resource in xeen.cc: "+name ||
      (!songs.count({name,Archive::IntroOnly}) && !songs.count({name,Archive::DarksideOnly})))throw;
   continue;
  }
  std::vector<std::unique_ptr<Driver>> drivers;
  for(unsigned profile:{3,1,2,4,5}) {
   XeenAudioConfig c;c.music=profile;
   drivers.emplace_back(new Driver(resourceBytes(load(std::string(c.musicDriver()),Archive::IntroOnly)),{},profile));
   drivers.back()->load(song);
  }
  for(unsigned i=0;i<44000;++i) {
   for(auto &d:drivers)d->tick();
   for(std::size_t j=1;j<drivers.size();++j)
    check(RolmusOracleTestAccess::aligned(*drivers[0],*drivers[j]),"song drivers diverged");
  }
  ++checked;
 }
 check(checked>=52,"missing original songs");
 std::cout<<checked<<" compositions in lockstep\n";
}
void speaker(Driver::Bytes resource) {
 XeenSpeaker pc(resource);
 for(unsigned id=0;id<=70;++id) {
  pc.reset();pc.effect(id);
  check(pc.playing(),"speaker ignored an original effect");
  unsigned n=0;bool audible=false;
  while(pc.playing() && n<Driver::rate*10) {
   if(pc.sample())audible=true;
   ++n;
   if(id==20 && n==50)check(pc.tone()==392,"speaker wall-hit divisor");
  }
  check(audible && !pc.playing() && pc.timer()==16390,"speaker did not finish");
  // Tick counts follow the four formats at 0x135b and 0x13bf.
  if(id==0)check(n==684,"type 0 pulse");
  if(id==4)check(n==22080,"type 1 pulse train");
  if(id==9)check(n==4275,"type 2 generated sweep");
  if(id==20)check(n==597,"type 3 pair");
 }
 pc.effect(20);pc.effect(8);pc.effect(71);
 for(int i=0;i<52;++i)pc.sample();
 check(pc.tone()==392,"speaker priority and range");
}
void canvasVolume(const XeenAudio::Loader &load) {
 const auto resource=resourceBytes(load("canmus",Archive::IntroOnly));
 Driver::Position position;
 position.song=resourceBytes(load("dngon2.m",Archive::DarksideOnly));
 position.playing=true;position.volume=48;
 for(unsigned tick:{0,100}) {
  position.volumeTick=tick;
  unsigned cc7=0;
  Driver d(resource,{},5,[&](const auto &m){
   if(m.bytes[0]==0xb1 && m.bytes[1]==7)cc7=m.bytes[2];
  });
  d.resume(position,100);
  check(cc7==(tick?48u:100u),"Darkside ending CC7 order");
 }
}
void canvas(const fs::path &file,const XeenAudio::Loader &load) {
 const auto expected=midi(file);
 check(expected.size()==1069,"wrong canmus capture");
 const auto resource=resourceBytes(load("canmus",Archive::IntroOnly));
 std::size_t count=0;
 Driver d(resource,{},5,[&](const auto &m){
  check(message(m)==expected.at(count).bytes,"DOSBox canmus message mismatch");++count;
 });
 const auto until=[&](std::uint64_t ms) {while(d.ticks()<Driver::clockTicks(ms*1000000))d.tick();};
 // Darkside NWC, JVC, skip, teardown and DAT title, one DOSBox recording.
 for(const auto &[ms,id]:std::array<std::pair<unsigned,unsigned>,6>{{{507,1},{6870,40},{7740,0},{9495,3},{9823,3},{10166,2}}}) {
  until(ms);d.effect(id);
 }
 until(11580);d.command(0x100,95);
 until(11835);d.load(resourceBytes(load("cantheme.m",Archive::DarksideProgram)));
 until(13125);d.effect(0);until(13134);d.command(0);
 d.restartProgram();d.load(resourceBytes(load("newbrigh.m",Archive::DarksideOnly)));
 for(unsigned t=0;t<1820;++t)d.tick();
 check(count==expected.size(),"canmus capture incomplete");
 std::cout<<count<<" DOSBox messages matched\n";
}
struct Playback {
 std::shared_ptr<XeenFmSource> out;
 XeenAudio audio;
 int rate=48000;
 std::uint64_t frames=0,now=0;
 std::array<std::int16_t,256> pcm{};
 Playback(const XeenAudio::Loader &load,const Bytes &module,const fs::path &roms,XeenAudioConfig cfg):
  out(std::make_shared<XeenFmSource>(Driver::Sink{},roms)),
  audio(cfg,resourceBytes(load(std::string(cfg.musicDriver()),Archive::IntroOnly)),load,module,0,false,{},out,decodeXeenCdCue,roms) {
  check(audio.prepareRender(rate),"prepare output");
  audio.enterTitle(0);
 }
 void block() {
  callback=true;
  audio.render(pcm.data(),128,rate);
  callback=false;
  frames+=128;
  if(allocations || releases)std::cerr<<frames<<" frames "<<allocations<<" allocations "<<releases<<" releases\n";
  check(!allocations && !releases,"allocation or release in the mix callback");
 }
 void take(unsigned id) {
  using namespace std::chrono;
  const auto start=steady_clock::now();
  const auto ticks=audio.ticks();
  const auto song=audio.loadedName();
  const auto opts=audio.soundOptions();
  const auto voice=audio.digitalDeadline(now),cd=audio.cdDeadline(now);
  const auto gains=audio.mixerGains();
  check(audio.selectDevice(id),"device selection");
  const auto native=[](unsigned profile){return profile==4?48000ULL:profile==5?64000ULL:49716ULL;};
  do {
   const auto before=out->samples()*1000000/native(out->renderedDevice());
   block();
   const auto current=out->renderedDevice();
   if(current==id) {
    // Includes at most the difference between two short converter tails.
    // Comparing with the ideal output rate hides jumps on long songs.
    const auto after=out->samples()*1000000/native(current);
    check(after+36000>=before && after<=before+36000,"native clock jumped at the join");
   }
   check(steady_clock::now()-start<seconds(8),"device switch timed out");
   if(out->renderedDevice()!=id)std::this_thread::sleep_for(milliseconds(2));
  }while(out->renderedDevice()!=id);
  std::cout<<"device "<<id<<" in "<<duration<double>(steady_clock::now()-start).count()<<" seconds\n";
  check(audio.deviceId()==id && audio.ticks()==ticks && audio.soundOptions()==opts &&
        audio.loadedName()==song && audio.digitalDeadline(now)==voice && audio.cdDeadline(now)==cd,"logical handover");
  const auto after=audio.mixerGains();
  check(std::equal(gains.begin()+2,gains.end(),after.begin()+2),"voice or CD gain changed");

 }
};
void failedResource(const XeenAudio::Loader &load,const Bytes &module,const fs::path &roms) {
 XeenAudioConfig cfg;cfg.music=3;
 int fault=1;
 Playback p([&](const auto &name,auto a){
  if(name=="blastmus") {
   if(fault==1)throw std::runtime_error("missing test resource");
   if(fault==2)return Bytes{0};
  }
  return load(name,a);
 },module,roms,cfg);
 check(p.audio.cycleDevice()==3 && p.audio.deviceId()==3,"missing mono driver changed selection");
 fault=2;
 check(!p.audio.selectDevice(2) && p.audio.selectedDevice()==3,"malformed mono driver committed");
 p.audio.fadeSong(223,0);
 check(p.audio.selectDevice(2),"deferred request refused");
 p.audio.advance(3000000000ULL);
 check(p.audio.selectedDevice()==3 && p.audio.deviceId()==3,"broken deferred selection remained pending");
 p.audio.enterTitle(3000000000ULL);p.now=3000000000ULL;
 fault=0;
 for(int i=0;i<650;++i)p.block();
 p.take(2);
}
void failedPreparation(const XeenAudio::Loader &load,const Bytes &module,const fs::path &roms) {
 XeenAudioConfig cfg;cfg.music=3;
 Playback p([&](const auto &name,auto a){return name=="ibmmus"?Bytes{0}:load(name,a);},module,roms,cfg);
 unsigned fallback=0;
 p.audio.onDeviceFailure([&](unsigned id){fallback=id;});
 p.block();
 check(p.audio.selectDevice(7),"speaker request");
 for(unsigned i=0;i<1000 && !fallback;++i) {
  p.block();p.audio.advance(0);std::this_thread::sleep_for(std::chrono::milliseconds(1));
 }
 check(fallback==3 && p.audio.deviceId()==3 && p.audio.selectedDevice()==3 && p.out->renderedDevice()==3,
       "failed preparation lost the old device");
 check(p.audio.takeCdNotice().empty(),"switch failure changed captions");
 p.take(2);
}
void failedFade(const XeenAudio::Loader &load,const Bytes &module,const fs::path &roms,const fs::path &absent) {
 // The producer sees valid ROMs. The render worker cannot open them.
 auto out=std::make_shared<XeenFmSource>(Driver::Sink{},absent);
 XeenAudioConfig cfg;cfg.music=3;
 XeenAudio audio(cfg,resourceBytes(load("promus",Archive::IntroOnly)),load,module,0,false,{},out,decodeXeenCdCue,roms);
 check(audio.prepareRender(48000),"failure output");
 audio.enterTitle(0);check(audio.selectDevice(4),"logical MT-32");
 audio.fadeSong(207,0);
 std::array<std::int16_t,256> pcm{};
 for(int i=0;i<2500 && audio.selectedDevice()==4;++i) {
  audio.render(pcm.data(),128,48000);
  if(i>800 && i%20==0)std::this_thread::sleep_for(std::chrono::milliseconds(2));
  audio.advance(0);
 }
 check(audio.selectedDevice()==3 && audio.deviceId()==4 && audio.songFading(0),"fallback crossed a fade");
 check(!audio.songFading(10000000000ULL) && audio.deviceId()==3,"failed device retained after fade");
}
void programBoundary(const XeenAudio::Loader &load,const Bytes &module) {
 // EXE level 95, then a fresh DAT in stereo. A later switch to mono
 // must produce the same carrier writes as a fresh mono program.
 std::vector<Driver::Write> reference;
 Driver mono(resourceBytes(load("blastmus",Archive::IntroOnly)),[&](const auto &w){reference.push_back(w);},2);
 mono.load(resourceBytes(load("newbrigh.m",Archive::DarksideOnly)));
 for(int i=0;i<1200;++i)mono.tick();
 unsigned compared=0;
 std::shared_ptr<XeenFmSource> source;
 source=std::make_shared<XeenFmSource>([&](const Driver::Write &w){
  if(source->renderedDevice()!=2 || !w.interrupt || w.reg<0x40 || w.reg>0x55)return;
  check(std::any_of(reference.begin(),reference.end(),[&](const auto &r) {
   return w.tick==r.tick && w.reg==r.reg && w.value==r.value;
  }),"previous program volume reached mono");
  ++compared;
 });
 XeenAudio audio(3,resourceBytes(load("promus",Archive::IntroOnly)),load,module,0,false,{},source);
 check(audio.prepareRender(48000),"program output");
 audio.constructionStartedProgram();audio.mixer(95,0);audio.startProgram(0);audio.enterTitle(0);
 std::array<std::int16_t,256> pcm{};
 audio.render(pcm.data(),128,48000);
 check(audio.selectDevice(2),"program switch");
 for(int n=0;n<5000 && compared<12;++n) {
  audio.render(pcm.data(),128,48000);
  if(source->renderedDevice()!=2)std::this_thread::sleep_for(std::chrono::milliseconds(2));
 }
 check(compared>=12,"no mono carrier writes after startup");
}
void waits(const XeenAudio::Loader &load,const Bytes &module,const fs::path &absent) {
 for(unsigned speed:{223,207}) {
  XeenAudioConfig cfg;cfg.music=3;
  auto resource=resourceBytes(load("promus",Archive::IntroOnly));
  XeenAudio a(cfg,resource,load,module,0,false,{},nullptr,decodeXeenCdCue,absent);
  XeenAudio control(cfg,resource,load,module,0,false,{},nullptr,decodeXeenCdCue,absent);
  for(auto *audio:{&a,&control}) {
   audio->enterTitle(0);audio->fadeSong(speed,Driver::clockBoundary(50));
  }
  check(a.selectDevice(2),"request during World wait");
  for(unsigned tick=51;tick<400;++tick) {
   const auto now=Driver::clockBoundary(tick);
   if(speed==207 && tick<55){a.fadeSong(speed,now);control.fadeSong(speed,now);}
   const auto busy=control.songFading(now);
   check(a.songFading(now)==busy && a.deviceId()==(busy?3u:2u),"World song wait changed");
   if(!busy)break;
  }
  check(a.deviceId()==2,"World wait never finished");
 }
}
void pairs(const XeenAudio::Loader &load,const Bytes &module,const fs::path &roms,bool full,const GameInstallation &game) {
 XeenAudioConfig cfg;cfg.music=3;
 Playback p(load,module,roms,cfg);
 for(int i=0;i<300;++i)p.block();
 p.now=Driver::clockBoundary(4000);
 p.audio.advance(p.now);p.audio.mixer(95,p.now);
 const auto voice=p.audio.retainDigital("crodo1.voc",Archive::CloudsProgram);
 p.audio.startDigital(voice,p.now);
 p.audio.cdTracks(inspectXeenCdTracks(game.cdTracks));
 p.audio.retainCdCue({19,25,100});
 check(p.audio.startCd(p.now) && p.audio.cdBusy(p.now),"CD speech did not start");
 auto opts=p.audio.soundOptions();opts.music=false;p.audio.observeOptions(opts);
 // Euler circuit through every ordered pair. The logical clock is far
 // ahead of the renderer. Later calls deliberately keep it stationary.
 const std::vector<unsigned> all{2,3,4,3,5,3,7,2,4,2,5,2,7,4,5,4,7,5,7,3};
 for(auto id:full?all:std::vector<unsigned>{2,3,7,2,7,3}) {
  p.audio.effect(20,p.now);
  p.take(id);
  for(int n=0;n<80;++n)p.block();
  if(id==3)check(p.audio.mixerGains()[0]<0.2f,"stereo level lost");
  else check(p.audio.mixerGains()[0]==1.f,"stereo attenuation applied twice");
 }
 // Music Off affects only the synthesizer. The short route without
 // Roland ROMs finishes before Crodo's 3.98-second sample does.
 p.audio.stopDigital(p.now);p.audio.stopCd(p.now);
 p.audio.toggleMusic(false,p.now);p.take(2);
 for(int i=0;i<150;++i)p.block();
 check(std::all_of(p.pcm.begin(),p.pcm.end(),[](int v){return !v;}),"Music Off restarted");
 p.audio.toggleMusic(true,p.now);p.block();
 p.audio.fadeSong(207,p.now);
 check(p.audio.selectDevice(3) && p.audio.selectedDevice()==3 && p.audio.deviceId()==2,"switch crossed fade");
 p.audio.fadeSong(207,p.now);
 p.now+=4000000000ULL;p.audio.advance(p.now);
 check(p.audio.deviceId()==3,"delayed logical device");
 for(int i=0;i<1500;++i)p.block();
 p.take(3);
 p.take(7);
 p.audio.requestInn(p.now);p.audio.advance(p.now);
 p.now+=120000000000ULL;p.audio.advance(p.now);
 for(int i=0;i<45000;++i)p.block();
 p.take(3);
 check(p.audio.loadedName()=="inn.m","silent map change lost");
 // A new request and a rate change while a switch is prepared.
 p.audio.selectDevice(2);p.block();
 p.audio.enterTitle(p.now);p.audio.toggleMusic(true,p.now);
 check(p.audio.prepareRender(44100),"rate change");
 p.frames=p.frames*44100/48000;p.rate=44100;
 p.take(2);
 p.audio.selectDevice(3);p.block();p.audio.selectDevice(7);p.take(7);
 p.audio.selectDevice(3);p.block(); // close with work outstanding
}
}
int main(int argc,char **argv) {try {
 check(argc==3,"expected installation and M125 data path");
 const auto install=XeenInstallationDetector().detect(fs::u8path(argv[1]));
 check(bool(install),"no game");
 XeenAssetSource assets(*install);
 auto in=install->uiModule->open();Bytes module(in->size());in->read(module.data(),module.size());
 const XeenAudio::Loader load=[&](const auto &n,auto a){return assets.readArchiveResource(n,a);};
 canvasVolume(load);
 programBoundary(load,module);
 lockstep(assets,load,module);
 speaker(resourceBytes(load("ibmmus",Archive::IntroOnly)));
 const auto dir=fs::u8path(argv[2]);
 if(!dir.empty())canvas(dir/"canmus.mid",load);
 const auto absent=fs::u8path(argv[1])/"mmodern-absent-test-roms";
 if(!dir.empty())check(XeenSc55::identify(dir/"roms") && XeenMt32::identify(dir/"roms").available(),"missing switch ROMs");
 if(!dir.empty())failedFade(load,module,dir/"roms",absent);
 failedResource(load,module,absent);
 failedPreparation(load,module,absent);
 waits(load,module,absent);
 pairs(load,module,dir.empty()?absent:dir/"roms",!dir.empty(),*install);
 for(unsigned initial:{0,1,2,3,6,7,8,9}) {
  XeenAudioConfig cfg;cfg.music=initial;
  XeenAudio audio(cfg,resourceBytes(load(std::string(cfg.musicDriver()),Archive::IntroOnly)),load,module,0,false,{},nullptr,decodeXeenCdCue,absent);
  audio.enterTitle(0);audio.advance(1000000000);
  if(initial==1 || initial==2 || initial==6)check(audio.cycleDevice()==7,"skip absent ROMs");
  if(initial!=3)check(audio.cycleDevice()==3,"stereo entry");
  check(audio.cycleDevice()==cfg.monoDevice(),"mono choice");
 }
 return 0;
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}}
