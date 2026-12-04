#include "core/ReadOnlyData.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <limits>
#include <stdexcept>
namespace mmodern {
namespace {
constexpr std::size_t kPayloadSize=2048;
constexpr std::size_t kSectorSize=2352;
constexpr std::size_t kHeaderSize=16;
constexpr std::size_t kBatchSectors=16;

std::uint64_t add(std::uint64_t a,std::uint64_t b) {
 if(b>std::numeric_limits<std::uint64_t>::max()-a) throw std::runtime_error("Read-only source offset overflow");
 return a+b;
}
}
ReadOnlyDataFile ReadOnlyDataFile::plain(const std::filesystem::path &path) {
 ReadOnlyDataFile file; file.physicalPath=std::filesystem::weakly_canonical(path);
 file.logicalSize=std::filesystem::file_size(path); file.physicalSize=file.logicalSize; return file;
}
std::unique_ptr<ReadOnlyDataStream> ReadOnlyDataFile::open() const { return std::make_unique<ReadOnlyDataStream>(*this); }
std::string ReadOnlyDataFile::identity() const {
 return physicalPath.u8string()+"|"+std::to_string(static_cast<unsigned>(transport))+"|"+
  std::to_string(trackBase)+"|"+std::to_string(logicalOffset)+"|"+std::to_string(logicalSize);
}
ReadOnlyDataStream::ReadOnlyDataStream(const ReadOnlyDataFile &file):
 _input(file.physicalPath,std::ios::binary),_size(file.logicalSize),_trackBase(file.trackBase),
 _logicalOffset(file.logicalOffset),_raw(file.transport==ReadOnlyDataFile::Transport::Mode1Raw),_origin(file.identity()) {
 if(!_input) throw std::runtime_error("Cannot open read-only source: "+_origin);
 _input.seekg(0,std::ios::end); const auto physicalSize=_input.tellg();
 if(physicalSize<0) throw std::runtime_error("Cannot size read-only source: "+_origin);
 if(file.physicalSize && static_cast<std::uint64_t>(physicalSize)!=file.physicalSize) throw std::runtime_error("Read-only source size changed: "+_origin);
 const auto logicalEnd=add(_logicalOffset,_size);
 std::uint64_t physicalEnd=logicalEnd;
 if(_raw && logicalEnd) {
  const auto last=logicalEnd-1;
  if(last/kPayloadSize>(std::numeric_limits<std::uint64_t>::max()-_trackBase)/kSectorSize) throw std::runtime_error("Raw source extent overflow");
  physicalEnd=add(add(_trackBase,(last/kPayloadSize)*kSectorSize),kSectorSize);
 }
 if(physicalEnd>static_cast<std::uint64_t>(physicalSize)) throw std::runtime_error("Truncated read-only source extent: "+_origin);
}
bool ReadOnlyDataStream::seek(std::uint64_t offset) noexcept {
 if(offset>_size) return false;
 _position=offset; return true;
}
std::size_t ReadOnlyDataStream::read(void *destination,std::size_t count) {
 count=static_cast<std::size_t>(std::min<std::uint64_t>(count,_size-_position));
 if(!count)return 0;
 auto *out=static_cast<char *>(destination);
 const auto readAt=[this](std::uint64_t physical,char *target,std::size_t length) {
  if(physical>static_cast<std::uint64_t>(std::numeric_limits<std::streamoff>::max()))
   throw std::runtime_error("Source seek offset overflow");
  _input.clear();
  _input.seekg(static_cast<std::streamoff>(physical));
  _input.read(target,static_cast<std::streamsize>(length));
  return static_cast<std::size_t>(_input.gcount());
 };
 if(!_raw) {
  if(readAt(add(_logicalOffset,_position),out,count)!=count)throw std::runtime_error("Short read-only source read: "+_origin);
  _position+=count;
  return count;
 }

 // Read adjacent physical sectors together. Every read checks each sector's
 // header and publishes only the requested part of its payload.
 std::array<unsigned char,kBatchSectors*kSectorSize> raw;
 std::size_t done=0;
 while(done<count) {
  const auto logical=add(_logicalOffset,_position);
  const auto sector=add(_trackBase,(logical/kPayloadSize)*kSectorSize);
  const auto first=static_cast<std::size_t>(logical%kPayloadSize);
  auto remaining=std::min(count-done,kBatchSectors*kPayloadSize-first);
  const auto last=first+remaining-1;
  const auto length=(last/kPayloadSize)*kSectorSize+kHeaderSize+last%kPayloadSize+1;
  const auto available=readAt(sector,reinterpret_cast<char *>(raw.data()),length);
  for(std::size_t offset=0,skip=first;remaining;offset+=kSectorSize,skip=0) {
   if(available<offset+kHeaderSize)throw std::runtime_error("Short raw-sector header: "+_origin);
   const auto *header=raw.data()+offset;
   if(header[0]!=0 || header[11]!=0 || header[15]!=1 ||
     !std::all_of(header+1,header+11,[](unsigned char value){return value==255;}))
    throw std::runtime_error("Invalid MODE1/2352 sync or mode: "+_origin);
   const auto chunk=std::min(remaining,kPayloadSize-skip);
   if(available<offset+kHeaderSize+skip+chunk)throw std::runtime_error("Short read-only source read: "+_origin);
   std::memcpy(out+done,header+kHeaderSize+skip,chunk);
   done+=chunk;
   _position+=chunk;
   remaining-=chunk;
  }
 }
 return done;
}
}
