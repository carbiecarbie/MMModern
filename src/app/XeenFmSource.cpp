#include "app/XeenFmSource.h"
#include "app/XeenAudioMix.h"
#include "games/xeen/XeenSpeaker.h"
#include "compat/scummvm/XeenOpl3.h"
#include "compat/scummvm/XeenMt32.h"
#include "compat/XeenSc55.h"
#include "platform/sdl/SdlAudioStream.h"
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <list>
#include <map>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <utility>
namespace mmodern {
namespace {
using Driver=PromusDriver;
constexpr std::uint64_t ns=1000000000;
std::uint64_t boundary(std::uint64_t tick,unsigned rate) {
 const auto n=rate*Driver::divisor;
 return tick/Driver::pit*n+(tick%Driver::pit*n+Driver::pit-1)/Driver::pit;
}
std::uint64_t timeAt(std::uint64_t sample,unsigned rate) {
 return sample/rate*ns+sample%rate*ns/rate;
}
// Worker only. Repeated writes collapse to the final state, except uploads
// which retain their order. The rhythm channel never restrikes on transfer.
struct Registers {
 std::array<std::optional<Driver::Write>,512> opl{};
 std::map<unsigned,Driver::MidiWrite> midi;
 std::vector<Driver::MidiWrite> uploads;
 void remember(const Driver::MidiWrite &m) {
  const unsigned status=m.bytes[0],kind=status>>4,channel=status&15;
  if(status==0xf0){uploads.push_back(m);return;}
  const unsigned key=0x90+channel;
  if(kind==8 || (kind==9 && !m.bytes[2]) || (kind==11 && m.bytes[1]==123)) {
   if(kind==11 || (midi.count(key) && midi.at(key).bytes[1]==m.bytes[1]))midi.erase(key);
  }else if(kind!=9 || channel!=9)midi[status+(kind==11?256u*m.bytes[1]:0u)]=m;
 }
};
}
struct XeenFmSource::Impl {
 enum class Kind {Load,Command,Effect,FadeBarrier,Restart};
 struct Operation {Kind kind;Driver::Bytes bytes;unsigned value=0,argument=0;};
 Driver::Sink trace;Driver::MidiSink midiTrace;Driver::MpuCommandSink mpuTrace;
 std::filesystem::path romDirectory;
 struct Unit {
  Impl &owner;
  unsigned profile,rate;
  std::uint64_t sample=0,origin=0;
  XeenOpl3 chip;
  std::unique_ptr<XeenMt32> mt32;
  std::unique_ptr<XeenSc55> canvas;
  std::unique_ptr<XeenSpeaker> speaker;
  std::unique_ptr<Driver> driver;
  std::unique_ptr<SdlAudioStream> stream;
  Registers *record=nullptr;
  bool preparing=false;
  Unit(Impl &s,unsigned id):owner(s),profile(id),rate(id==4?48000:id==5?XeenSc55::rate:49716){}
  void write(const Driver::Write &w) {
   if(record){record->opl.at(w.reg)=w;return;}
   chip.write(w.reg,w.value);
   if(!preparing && owner.trace)owner.trace(w);
  }
  void send(Driver::MidiWrite m) {
   if(record){record->remember(m);return;}
   m.timeNanoseconds-=std::min(origin,m.timeNanoseconds);
   if(mt32)mt32->send(m);
   if(canvas)canvas->send(m);
   if(!preparing && owner.midiTrace)owner.midiTrace(m);
  }
  void open(Driver::Bytes resource) {
   if(!resource)return;
   if(profile==7){speaker=std::make_unique<XeenSpeaker>(resource);return;}
   if(profile==5)canvas=std::make_unique<XeenSc55>(owner.romDirectory);
   if(profile==4)mt32=std::make_unique<XeenMt32>(owner.romDirectory);
   driver=std::make_unique<Driver>(resource,[this](const auto &w){write(w);},profile,
    [this](const auto &m){send(m);},[this](unsigned v){if(!preparing && owner.mpuTrace)owner.mpuTrace(v);});
  }
  bool convert(int output) {
   if(stream)return stream->reconfigure(output);
   stream=std::make_unique<SdlAudioStream>(rate,output,mt32 || canvas || speaker?kXeenSourceGain:kXeenFmGain);
   return stream->valid();
  }
  void seek(Driver::Bytes resource,const Driver::Position &position,std::uint64_t &tick,int output) {
   preparing=true;
   Registers data;record=&data;
   open(resource);
   if(mt32 && !mt32->available())throw std::runtime_error(mt32->notice());
   if(canvas && !canvas->notice().empty())throw std::runtime_error(canvas->notice());
   if(!convert(output))throw std::runtime_error("Cannot prepare sound converter");
   tick=std::max(tick,Driver::clockTicks(owner.publishedTime.load()));
   if(!driver){record=nullptr;preparing=false;return;}
   driver->resume(position,tick);
   record=nullptr;
   // Enable OPL3 before writing the second bank. Key on after all patches.
   if(data.opl[0x105])write(*data.opl[0x105]);
   for(bool notes:{false,true})for(const auto &w:data.opl)if(w && w->reg!=0x105) {
    const unsigned r=w->reg&255;
    if((r>=0xb0 && r<=0xb8 && (w->value&32)!=0)==notes)write(*w);
   }
   auto restore=[&](Driver::MidiWrite &m){m.timeNanoseconds=0;send(m);};
   for(auto &m:data.uploads)restore(m);
   for(bool notes:{false,true})for(auto &entry:data.midi)
    if((entry.second.bytes[0]>>4==9)==notes)restore(entry.second);
   if(canvas)canvas->prime();
   preparing=false;
  }
  void join(std::uint64_t delivered) {
   sample=delivered/ns*rate+(delivered%ns*rate+ns-1)/ns;
   origin=timeAt(sample,rate);
   if(!driver)return;
   driver->rebaseMidi(origin);
   while(driver->ticks()<Driver::clockTicks(delivered))driver->tick();
  }
  void tickDue() {
   if(sample>=boundary(driver->ticks()+1,rate)){
    if(mt32 || canvas)driver->midiTime(timeAt(sample,rate));
    driver->tick();
   }
  }
 };
 std::unique_ptr<Unit> active;
 std::string notice;
 std::atomic<unsigned> rendered{0};
 std::list<Operation> requests,pending,consumed,completed;
 std::mutex queue;
 std::atomic<std::size_t> queued{0};
 std::atomic<std::uint64_t> deferrals{0},publishedSample{0},publishedTime{0};
 std::optional<std::uint64_t> barrierTick;
 Driver::Position position;
 std::uint64_t revision=0,delivered=0;
 int outputRate=0;
 mutable std::mutex errors;std::exception_ptr failure;
 bool failed=false;

 // One outstanding job. Only the main thread creates requests and destroys
 // retired units. A stale preparation goes back to the worker for another pass.
 struct Job {
  unsigned profile;
  Driver::Bytes resource;
  Driver::Position position,previous;
  std::uint64_t tick=0,revision=0,sequence=0;
  int rate=0;
  std::unique_ptr<Unit> unit;
 };
 std::unique_ptr<Job> wanted,building,ready,retired;
 std::condition_variable wake;
 std::thread worker;
 bool closing=false;
 std::uint64_t sequence=0;
 std::exception_ptr declined;
 explicit Impl(Driver::Sink sink,std::filesystem::path roms,Driver::MidiSink midi,Driver::MpuCommandSink mpu):
  trace(std::move(sink)),midiTrace(std::move(midi)),mpuTrace(std::move(mpu)),romDirectory(std::move(roms)){}
 ~Impl() {
  {std::lock_guard<std::mutex> lock(queue);closing=true;}
  wake.notify_one();
  if(worker.joinable())worker.join();
 }
 void run() {
  for(;;) {
   std::unique_ptr<Job> job;
   {
    std::unique_lock<std::mutex> lock(queue);
    wake.wait(lock,[&]{return closing || building;});
    if(closing)return;
    job=std::move(building);
   }
   try {
    job->previous={};
    job->unit=std::make_unique<Unit>(*this,job->profile);
    job->unit->seek(job->resource,job->position,job->tick,job->rate);
    std::lock_guard<std::mutex> lock(queue);
    if(job->sequence==sequence)ready=std::move(job);
   }catch(...) {
    std::lock_guard<std::mutex> lock(queue);
    if(job->sequence==sequence)declined=std::current_exception();
   }
  }
 }
 void handover() {
  std::lock_guard<std::mutex> lock(queue);
  if((!wanted && !ready) || retired || queued.load() || (active->driver && active->driver->fadeSpeed()))return;
  const auto tick=Driver::clockTicks(delivered);
  if(tick<position.start || (position.volume && tick<position.volumeTick))return;
  if(ready) {
   if(ready->revision==revision && ready->rate==outputRate && tick>=ready->tick && tick-ready->tick<=8) {
    ready->unit->join(delivered);
    if(active->driver)position.playing=active->driver->musicPlaying();
    active.swap(ready->unit);retired=std::move(ready);
    rendered.store(active->profile);
    return;
   }
   wanted=std::move(ready);
  }
  auto &job=*wanted;
  job.previous=std::move(job.position);
  job.position=position;
  if(active->driver)job.position.playing=active->driver->musicPlaying();
  job.tick=tick;job.revision=revision;job.rate=outputRate;
  building=std::move(wanted);
  wake.notify_one();
 }
 void append(Operation op) {
  if(!activeInitialized)return;
  std::list<Operation> node;node.push_back(std::move(op));
  std::lock_guard<std::mutex> lock(queue);
  requests.splice(requests.end(),node);
  queued.fetch_add(1,std::memory_order_relaxed);
 }
 bool activeInitialized=false;
 void apply() {
  auto &u=*active;
  auto *driver=u.driver.get();
  while(!pending.empty()) {
   auto &op=pending.front();
   if(op.kind!=Kind::FadeBarrier && ((u.mt32 && !u.mt32->hasHeadroom(1024,1688)) ||
      (u.canvas && !u.canvas->hasHeadroom(8192)))) {
    deferrals.fetch_add(1,std::memory_order_relaxed);return;
   }
   if(op.kind==Kind::FadeBarrier) {
    if(driver) {
     if(!barrierTick)barrierTick=driver->ticks();
     if(driver->fadeSpeed() && (u.profile!=3 || driver->ticks()-*barrierTick<256))return;
    }
    barrierTick.reset();
   }else if(op.kind==Kind::Restart) {
    if(driver)driver->restartProgram();
    if(u.speaker)u.speaker->reset();
    if(u.profile!=3)position.playing=false;
    position.volume.reset();
   }else if(op.kind==Kind::Load) {
    if(driver)driver->load(op.bytes,op.value!=0);
    position.song.swap(op.bytes);
    if(op.value) {
     position.start=driver?driver->ticks():Driver::clockTicks(timeAt(u.sample,u.rate));
     position.playing=true;
    }
   }else if(op.kind==Kind::Command) {
    if(driver)driver->command(op.value,op.argument);
    if(op.value==0x100) {
     position.volume=op.argument;
     position.volumeTick=driver?driver->ticks():Driver::clockTicks(timeAt(u.sample,u.rate));
    }
    else if(!op.value || !driver)position.playing=false;
   }else if(driver)driver->effect(op.value);
   else if(u.speaker)u.speaker->effect(op.value);
   if(op.kind!=Kind::Effect)++revision;
   consumed.splice(consumed.end(),pending,pending.begin());
   queued.fetch_sub(1,std::memory_order_relaxed);
  }
 }
};
XeenFmSource::XeenFmSource(Driver::Sink trace,std::filesystem::path roms,Driver::MidiSink midi,Driver::MpuCommandSink mpu):
 _impl(new Impl(std::move(trace),std::move(roms),std::move(midi),std::move(mpu))){}
XeenFmSource::~XeenFmSource()=default;
void XeenFmSource::initialize(Driver::Bytes resource,unsigned profile) {
 auto &s=*_impl;
 if(s.active)throw std::logic_error("FM source already initialized");
 s.active=std::make_unique<Impl::Unit>(s,profile);
 s.active->open(resource);s.activeInitialized=true;s.rendered=profile;
 if(s.active->canvas)s.notice=s.active->canvas->notice();
 if(s.active->mt32)s.notice=s.active->mt32->notice();
}
void XeenFmSource::load(Driver::Bytes song,bool play) {_impl->append({Impl::Kind::Load,std::move(song),unsigned(play)});}
void XeenFmSource::command(unsigned value,unsigned argument) {_impl->append({Impl::Kind::Command,{},value,argument});}
void XeenFmSource::effect(unsigned id) {_impl->append({Impl::Kind::Effect,{},id});}
void XeenFmSource::restartProgram() {_impl->append({Impl::Kind::Restart,{}});}
void XeenFmSource::fadeBarrier() {_impl->append({Impl::Kind::FadeBarrier,{}});}
std::exception_ptr XeenFmSource::collect() {
 auto &s=*_impl;
 std::unique_ptr<Impl::Job> old;
 std::list<Impl::Operation> nodes;
 std::lock_guard<std::mutex> lock(s.queue);
 old=std::move(s.retired);nodes.splice(nodes.end(),s.completed);
 return std::exchange(s.declined,{});
}
void XeenFmSource::select(unsigned profile,Driver::Bytes resource) {
 auto &s=*_impl;
 collect();
 if(!s.worker.joinable())s.worker=std::thread([&s]{s.run();});
 auto next=std::make_unique<Impl::Job>();next->profile=profile;next->resource=std::move(resource);
 std::unique_ptr<Impl::Job> wanted,building,ready;
 std::lock_guard<std::mutex> lock(s.queue);
 wanted=std::move(s.wanted);building=std::move(s.building);ready=std::move(s.ready);
 s.declined={};next->sequence=++s.sequence;
 if(profile!=s.rendered)s.wanted=std::move(next);
}
bool XeenFmSource::prepare(int rate) {
 auto &s=*_impl;
 if(rate<=0 || !s.active->convert(rate))return false;
 // Reopening discards the previous converter tail but preserves the
 // current chip, so the next block starts at its native cursor.
 if(s.outputRate && rate!=s.outputRate) {
  s.delivered=timeAt(s.active->sample,s.active->rate);
  s.publishedTime.store(s.delivered);
 }
 s.outputRate=rate;return true;
}
unsigned XeenFmSource::mix(std::int16_t *stereo,std::size_t frames) {
 auto &s=*_impl;
 s.handover();
 s.active->stream->pull([this](auto *pcm,auto count){pull(pcm,count);},stereo,frames);
 s.delivered+=s.active->stream->advanceTime(frames);
 s.publishedTime.store(s.delivered);
 return s.active->profile;
}
unsigned XeenFmSource::renderedDevice() const{return _impl->rendered.load();}
void XeenFmSource::pull(std::int16_t *stereo,std::size_t frames) {
 auto &s=*_impl;std::fill_n(stereo,frames*2,0);
 if(s.failed || !s.active)return;
 auto &u=*s.active;
 try {
  if(u.driver)u.tickDue();
  {std::lock_guard<std::mutex> lock(s.queue);s.pending.splice(s.pending.end(),s.requests);}
  if(u.mt32 || u.canvas)u.driver->midiTime(timeAt(u.sample,u.rate));
  s.apply();
  if(u.speaker) {
   for(std::size_t i=0;i<frames;++i)stereo[2*i]=stereo[2*i+1]=u.speaker->sample();
   u.sample+=frames;
  }else if(!u.driver)u.sample+=frames;
  else if(u.mt32 || u.canvas) {
   for(std::size_t i=0;i<frames;) {
    u.tickDue();u.driver->midiTime(timeAt(u.sample,u.rate));s.apply();
    const auto count=std::min<std::size_t>(frames-i,boundary(u.driver->ticks()+1,u.rate)-u.sample);
    if(u.mt32)u.mt32->render(stereo+i*2,count);
    else u.canvas->render(stereo+i*2,count);
    u.sample+=count;i+=count;
   }
  }else for(std::size_t i=0;i<frames;++i,++u.sample){u.tickDue();s.apply();u.chip.sample(stereo+i*2);}
  if(!s.consumed.empty()){
   std::lock_guard<std::mutex> lock(s.queue);s.completed.splice(s.completed.end(),s.consumed);
  }
  s.publishedSample.store(u.sample,std::memory_order_relaxed);
 }catch(...) {
  s.failed=true;std::fill_n(stereo,frames*2,0);
  std::lock_guard<std::mutex> lock(s.errors);s.failure=std::current_exception();
 }
}
const std::string &XeenFmSource::notice() const {return _impl->notice;}
void XeenFmSource::check() const {
 std::lock_guard<std::mutex> lock(_impl->errors);if(_impl->failure)std::rethrow_exception(_impl->failure);
}
std::uint64_t XeenFmSource::samples() const {return _impl->publishedSample.load(std::memory_order_relaxed);}
std::uint64_t XeenFmSource::midiDeferrals() const {return _impl->deferrals.load(std::memory_order_relaxed);}
std::size_t XeenFmSource::pendingOperations() const {return _impl->queued.load(std::memory_order_relaxed);}
}
