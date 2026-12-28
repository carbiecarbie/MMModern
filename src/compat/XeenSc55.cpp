#include "compat/XeenSc55.h"
#include "platform/XeenUserFolders.h"
#include "emu.h"
#include "file_hashing.h"
#include "diagnostics.h"
#include <algorithm>
#include <stdexcept>

namespace mmodern {
namespace {
bool findRoms(const std::filesystem::path &folder,RomsetInfo &info) {
 try {
  const auto path=folder.empty()?xeenUserFolder()/"roms":folder;
  if(!std::filesystem::is_directory(path))return false;
  HashedFileRegistry files;
  if(!HashDirectoryFiles(path,HashDirectoryKind::TopLevel,files,[](const auto &entry) {
   const auto size=entry.file_size();
   return size==32768 || size==262144 || size==1048576;
  }))return false;
  return GetRomsetInfo(RomsetRegistry::CreateWithDefaultHashes(),"mk1-v1.21",files,ROMLOCATION_ALL,info);
 }catch(const std::filesystem::filesystem_error &){return false;}
}
}
struct XeenSc55::Impl {
 RomsetInfo info;
 Emulator emulator;
 std::string notice;
 struct Byte {std::uint64_t due;std::uint8_t value;};
 std::array<Byte,65536> queue{};
 std::size_t first=0,count=0;
 std::uint64_t sample=0;
 std::array<AudioFrame<std::int16_t>,16> output{};
 unsigned cursor=0,ready=0;
 explicit Impl(const std::filesystem::path &path) {
  if(!findRoms(path,info) || !LoadRomset(info,nullptr)) {
   notice=std::string("Sound Canvas unavailable: place the five SC-55 v1.21 ROMs in ")+xeenUserFolderLabel()+"/roms.";
   return;
  }
  static const bool diagnostics=[] {
   Diag_SetCallback([](Diag_Category category,std::string_view text) {
    if(category!=Diag_Category::Debug)Diag_DefaultCallback(category,text);
   });
   return true;
  }();
  (void)diagnostics;
  if(!emulator.Init({}) || !emulator.LoadRoms(Romset::MK1,info))throw std::runtime_error("Cannot initialize SC-55");
  emulator.Reset();
  emulator.GetPCM().enable_oversampling=true;
  // Same power-on interval as the pinned offline renderer, without an
  // extra GM/GS reset. The original music driver sends its own commands.
  for(unsigned i=0;i<24000000;++i)emulator.Step();
  emulator.SetSampleCallback([](void *self,const AudioFrame<std::int32_t> &frame){
   auto &s=*static_cast<Impl *>(self);
   if(s.ready>=s.output.size())throw std::logic_error("SC-55 output overflow");
   // MK1 idle offset, pinned renderer R_SilenceModelMK1. Remove DC
   // before scaling so even a silent device change has no level step.
   auto &out=s.output[s.ready++];
   const auto convert=[](std::int32_t v) {
    return std::int16_t(std::clamp((v>>15)-512,-32768,32767));
   };
   out.left=convert(frame.left);out.right=convert(frame.right);
  },this);
 }
 void refill() {
  auto &mcu=emulator.GetMCU();
  while(count && queue[first].due<=sample && (mcu.uart_write_ptr+1)%uart_buffer_size!=mcu.uart_read_ptr) {
   emulator.PostMIDI(queue[first].value);
   first=(first+1)%queue.size();--count;
  }
  cursor=ready=0;
  while(!ready)emulator.Step();
 }
};
XeenSc55::XeenSc55(const std::filesystem::path &path):_impl(new Impl(path)){}
XeenSc55::~XeenSc55()=default;
bool XeenSc55::identify(const std::filesystem::path &path){RomsetInfo info;return findRoms(path,info);}
const std::string &XeenSc55::notice() const{return _impl->notice;}
void XeenSc55::prime() {
 // A DIN UART takes about 32 ms to deliver a 100-byte controller burst.
 // Let the new card consume the snapshot while the old one is audible.
 std::array<std::int16_t,128> discard{};
 for(unsigned i=0;i<250;++i) {
  render(discard.data(),64);
  const auto &mcu=_impl->emulator.GetMCU();
  if(!_impl->count && mcu.uart_read_ptr==mcu.uart_write_ptr)break;
 }
 render(discard.data(),64);
 _impl->sample=0;
}
bool XeenSc55::hasHeadroom(std::size_t bytes) const{return bytes<=_impl->queue.size()-_impl->count;}
void XeenSc55::send(const PromusDriver::MidiWrite &m) {
 auto &s=*_impl;
 if(!s.notice.empty())return;
 if(!hasHeadroom(m.size))throw std::logic_error("SC-55 MIDI queue overflow");
 const auto due=m.timeNanoseconds/1000000000*rate+m.timeNanoseconds%1000000000*rate/1000000000;
 for(std::size_t i=0;i<m.size;++i)s.queue[(s.first+s.count++)%s.queue.size()]={due,m.bytes[i]};
}
void XeenSc55::render(std::int16_t *out,std::size_t frames) {
 auto &s=*_impl;
 if(!s.notice.empty()){std::fill_n(out,frames*2,0);return;}
 for(std::size_t i=0;i<frames;++i,++s.sample) {
  if(s.cursor==s.ready)s.refill();
  const auto &v=s.output[s.cursor++];
  *out++=v.left;*out++=v.right;
 }
}
}
