#include "XeenPortableTestSupport.h"
#include "platform/XeenUserFolders.h"
#include "XeenSaveTestSupport.h"
#include "platform/XeenSaveFile.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifdef _WIN32
#include <windows.h>
#include <winioctl.h>
#include <shlobj.h>
#endif
#include <chrono>
#include <cstring>
#include <fstream>
#include <iostream>
#include <thread>
#include "TestTreeRemoval.h"
using namespace mmodern;
using namespace save_test;
namespace fs = std::filesystem;
// Windows security software can briefly add its own copy of a file it inspects
// (SLOT-0.MMSAVE.tmp, gone within 30 ms, also for programs without MMModern
// code). Only a name that stays is a leak. find returns a stray name or "".
template <class Find> void checkNoStray(Find find,const char *message) {
 const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(2);
 for(std::string stray=find();!stray.empty();stray=find()) {
  if(std::chrono::steady_clock::now()>=end)throw std::runtime_error(std::string(message)+": "+stray);
  std::this_thread::sleep_for(std::chrono::milliseconds(5));
 }
}
#ifdef _WIN32
Bytes raw(const fs::path &p) {
 HANDLE file=CreateFileW(p.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
 check(file!=INVALID_HANDLE_VALUE,"cannot open raw save bytes");
 const DWORD size=GetFileSize(file,nullptr);Bytes bytes(size);DWORD count=0;
 const bool read=ReadFile(file,bytes.data(),size,&count,nullptr)!=0;
 const bool closed=CloseHandle(file)!=0;check(read && closed && count==size,"cannot read/close raw save bytes");return bytes;
}
std::vector<std::wstring> nativeEntries(const fs::path &directory) {
 WIN32_FIND_DATAW data{};
 HANDLE search=FindFirstFileW((directory/L"*").c_str(),&data);
 check(search!=INVALID_HANDLE_VALUE,"cannot enumerate native fixture directory");
 std::vector<std::wstring> entries;
 do {if(std::wstring(data.cFileName)!=L"." && std::wstring(data.cFileName)!=L"..")entries.emplace_back(data.cFileName);}
 while(FindNextFileW(search,&data));
 const DWORD last=GetLastError();const bool closed=FindClose(search)!=0;
 check(last==ERROR_NO_MORE_FILES && closed,"cannot finish/close native directory enumeration");return entries;
}
void put(const fs::path &p,const Bytes &b) {
 HANDLE file=CreateFileW(p.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
 check(file!=INVALID_HANDLE_VALUE,"cannot create fixture file");DWORD count=0;
 const bool written=WriteFile(file,b.data(),static_cast<DWORD>(b.size()),&count,nullptr)!=0;
 const bool closed=CloseHandle(file)!=0;check(written && closed && count==b.size(),"cannot write/close fixture file");
}
struct TestJunction {
 fs::path path;
 explicit TestJunction(const fs::path &link, const fs::path &target):path(link) {
  check(CreateDirectoryW(path.c_str(),nullptr)!=0,"could not create synthetic junction directory");
  HANDLE handle=CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,OPEN_EXISTING,
   FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_BACKUP_SEMANTICS,nullptr);
  const auto substitute=L"\\??\\"+target.wstring(), printed=target.wstring();
  // Mount-point reparse buffer: eight-byte header, four WORD offsets/lengths, UTF-16 names.
  const WORD substituteBytes=static_cast<WORD>(substitute.size()*sizeof(wchar_t));
  const WORD printBytes=static_cast<WORD>(printed.size()*sizeof(wchar_t));
  const WORD printOffset=substituteBytes+sizeof(wchar_t);
  const WORD payload=8+printOffset+printBytes+sizeof(wchar_t);
  Bytes buffer(8+payload,0);
  const DWORD tag=IO_REPARSE_TAG_MOUNT_POINT;
  std::memcpy(buffer.data(),&tag,4); std::memcpy(buffer.data()+4,&payload,2);
  std::memcpy(buffer.data()+10,&substituteBytes,2); std::memcpy(buffer.data()+12,&printOffset,2);
  std::memcpy(buffer.data()+14,&printBytes,2);
  std::memcpy(buffer.data()+16,substitute.c_str(),substituteBytes);
  std::memcpy(buffer.data()+16+printOffset,printed.c_str(),printBytes);
  DWORD returned=0;
  const bool created=handle!=INVALID_HANDLE_VALUE && DeviceIoControl(handle,FSCTL_SET_REPARSE_POINT,
   buffer.data(),static_cast<DWORD>(buffer.size()),nullptr,0,&returned,nullptr);
  const DWORD failure=GetLastError();
  if(handle!=INVALID_HANDLE_VALUE) CloseHandle(handle);
  if(!created) {
   RemoveDirectoryW(path.c_str());
   throw std::runtime_error("Real Windows junction creation failed (Windows error "+std::to_string(failure)+")");
  }
 }
 ~TestJunction(){if(!path.empty()) RemoveDirectoryW(path.c_str());}
 void remove(){check(RemoveDirectoryW(path.c_str())!=0,"synthetic junction cleanup failed");path.clear();}
};
void directoryAliasTests(const fs::path &directory) {
 const auto fixture=directory/("aliases-"+std::to_string(child_test::processId())+"-"+std::to_string(child_test::ticks()));
 const auto protectedRoot=fixture/"protected", outside=fixture/"protected-other";
 fs::create_directories(protectedRoot/"child"); fs::create_directories(outside);
 TestJunction junction(fixture/"junction",protectedRoot);
 const fs::path dotted(protectedRoot.wstring()+L".");
 unsigned refused=0;
 for(const auto &parent:std::vector<fs::path>{protectedRoot,protectedRoot/"child",dotted,dotted/"child",
   junction.path,junction.path/"child"}) {
  unsigned writes=0;
  rejects([&]{
   const auto resolved=XeenSaveFile::resolve(parent/"blocked.mmsave",protectedRoot);
   ++writes; XeenSaveFile::write(resolved,sample());
  },"Cannot save inside the commercial game installation");
  check(writes==0,"protected alias reached save write");
  for(const auto &entry:fs::recursive_directory_iterator(protectedRoot))
   check(entry.is_directory(),"refused alias created destination or temporary file");
  ++refused;
 }
 // The installation argument itself must also be resolved through handles.
 for(const auto &root:std::vector<fs::path>{dotted,junction.path})
  rejects([&]{XeenSaveFile::resolve(protectedRoot/"blocked.mmsave",root);},"Cannot save inside");
 for(const auto &leaf:std::vector<fs::path>{"plain.mmsave","with spaces.mmsave",fs::path(L"\u00e7 \u6e38.mmsave")}) {
  const auto resolved=XeenSaveFile::resolve(outside/leaf,protectedRoot);
  auto first=sample(),replacement=first; replacement.questItems[17]=34;
  XeenSaveFile::write(resolved,first); sameSnapshot(XeenSaveFile::read(resolved),first);
  XeenSaveFile::write(resolved,replacement); sameSnapshot(XeenSaveFile::read(resolved),replacement);
 }
 const auto normalized=XeenSaveFile::resolve(fs::path(outside.wstring()+L".")/"alias.mmsave",protectedRoot);
 check(normalized==XeenSaveFile::resolve(outside/"alias.mmsave",protectedRoot),"returned parent retains directory alias");
 XeenSaveFile::write(normalized,sample()); sameSnapshot(XeenSaveFile::read(normalized),sample());
 junction.remove();
 std::cout<<refused<<" protected directory/alias cases refused before any write; real junction removed\n";
}
BY_HANDLE_FILE_INFORMATION directoryIdentity(const fs::path &path) {
 HANDLE handle=CreateFileW(path.c_str(),0,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
  nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS,nullptr);
 check(handle!=INVALID_HANDLE_VALUE,"cannot open identity fixture directory");
 BY_HANDLE_FILE_INFORMATION info{};
 const bool ok=GetFileInformationByHandle(handle,&info)!=0;
 const bool closed=CloseHandle(handle)!=0;
 check(ok && closed,"cannot inspect/close identity fixture directory");return info;
}
bool sameDirectory(const BY_HANDLE_FILE_INFORMATION &a,const BY_HANDLE_FILE_INFORMATION &b) {
 return a.dwVolumeSerialNumber==b.dwVolumeSerialNumber && a.nFileIndexHigh==b.nFileIndexHigh && a.nFileIndexLow==b.nFileIndexLow;
}
void extendedIdentityTests(const fs::path &directory) {
 const auto fixture=directory/("identity-"+std::to_string(child_test::processId())+"-"+std::to_string(child_test::ticks()));
 const auto protectedRoot=fixture/"protected";
 fs::create_directories(protectedRoot);
 const fs::path literal(L"\\\\?\\"+protectedRoot.wstring()+L".");
 check(CreateDirectoryW(literal.c_str(),nullptr)!=0,"cannot create literal trailing-dot fixture directory");
 TestJunction junction(fixture/"literal-junction",fs::path(protectedRoot.wstring()+L"."));
 const auto normalId=directoryIdentity(protectedRoot), literalId=directoryIdentity(literal);
 check(!sameDirectory(normalId,literalId),"fixture directories must be distinct");
 check(sameDirectory(directoryIdentity(junction.path),literalId),"junction must reach literal directory");
 const auto sentinel=protectedRoot/"keep.mmsave";
 const auto sentinelBytes=XeenSaveFormat::encode(sample());put(sentinel,sentinelBytes);
 const auto resolved=XeenSaveFile::resolve(junction.path/"identity-probe.mmsave",protectedRoot);
 check(sameDirectory(directoryIdentity(resolved.parent_path()),literalId),"resolved path changed checked directory identity");
 check(resolved.native().rfind(L"\\\\?\\",0)==0,"resolved path lost extended semantics");
 check(XeenSaveFile::resolve(resolved,protectedRoot)==resolved,"re-resolving stored path changed identity");
 check(resolved.filename()=="identity-probe.mmsave","save leaf changed");
 const auto actual=literal/"identity-probe.mmsave", forbidden=protectedRoot/"identity-probe.mmsave";
 const auto checkProtected=[&] {
  check(raw(sentinel)==sentinelBytes,"protected preexisting bytes changed");
  check(GetFileAttributesW(forbidden.c_str())==INVALID_FILE_ATTRIBUTES && GetLastError()==ERROR_FILE_NOT_FOUND,"save appeared in normalized protected sibling");
  checkNoStray([&]{
   for(const auto &entry:fs::directory_iterator(protectedRoot))if(entry.path().filename()!="keep.mmsave")return entry.path().filename().u8string();
   return std::string();
  },"unexpected protected sibling file/temp");
 };
 const auto noTemps=[&] {
  checkNoStray([&]{
   for(const auto &entry:nativeEntries(literal))if(entry!=L"identity-probe.mmsave")return fs::path(entry).u8string();
   return std::string();
  },"unexpected literal-directory temporary file");
  checkProtected();
 };
 auto first=sample(),next=first;next.questItems[17]=1234;
 XeenSaveFile::write(resolved,first);check(GetFileAttributesW(actual.c_str())!=INVALID_FILE_ATTRIBUTES,"save missing from checked literal directory");
 sameSnapshot(XeenSaveFile::read(actual),first);noTemps();
 XeenSaveFile::write(resolved,next);sameSnapshot(XeenSaveFile::read(actual),next);noTemps();
 const auto oldBytes=raw(actual);
 put(actual,Bytes{1,2,3});
 rejects([&]{XeenSaveFile::write(resolved,first);});
 check(raw(actual)==Bytes({1,2,3}),"malformed save in literal directory was overwritten");noTemps();
 put(actual,oldBytes);
 for(auto failure:{XeenSaveFile::Operation::Write,XeenSaveFile::Operation::Replace,XeenSaveFile::Operation::Revalidate}) {
  bool sawTemporary=false;
  rejects([&]{XeenSaveFile::write(resolved,first,[&](auto op){
   if(op!=failure)return false;
   for(const auto &entry:nativeEntries(literal))
    if(entry.find(L"identity-probe.mmsave.tmp-")==0)sawTemporary=true;
   checkProtected();return true;
  });},"Injected");
  check(sawTemporary,"temporary was not in checked literal directory");
  check(raw(actual)==oldBytes,"failed replacement changed existing literal save");
  sameSnapshot(XeenSaveFile::read(actual),next);noTemps();
 }
 junction.remove();
 auto upper=protectedRoot.wstring();CharUpperBuffW(upper.data(),static_cast<DWORD>(upper.size()));
 rejects([&]{XeenSaveFile::resolve(forbidden,fs::path(upper));},"Cannot save inside");
 rejects([&]{XeenSaveFile::resolve(forbidden,fixture.root_path());},"Cannot save inside");
 rejects([&]{XeenSaveFile::resolve(forbidden,fs::path(L"\\\\?\\"+fixture.root_path().wstring()));},"Cannot save inside");
 DWORD handlesBefore=0,handlesAfter=0;
 check(GetProcessHandleCount(GetCurrentProcess(),&handlesBefore)!=0,"cannot count handles");
 for(unsigned i=0;i<32;++i) {
  check(XeenSaveFile::resolve(resolved,protectedRoot)==resolved,"stored path identity changed");
  rejects([&]{XeenSaveFile::resolve(forbidden,protectedRoot);},"Cannot save inside");
 }
 check(GetProcessHandleCount(GetCurrentProcess(),&handlesAfter)!=0 && handlesAfter==handlesBefore,"directory handles leaked");
 std::cout<<"Distinct protected/protected. junction identity, creation, replacement and failure cleanup passed\n";
}
#else
Bytes raw(const fs::path &path){std::ifstream in(path,std::ios::binary);check(bool(in),"raw save read");return {std::istreambuf_iterator<char>(in),{}};}
void put(const fs::path &path,const Bytes &bytes){std::ofstream out(path,std::ios::binary|std::ios::trunc);out.write(reinterpret_cast<const char *>(bytes.data()),bytes.size());out.close();check(bool(out),"fixture write");}
struct TestJunction {
 fs::path path;
 TestJunction(const fs::path &link,const fs::path &target):path(link){fs::create_directory_symlink(target,link);}
 ~TestJunction(){if(!path.empty())fs::remove(path);}
 void remove(){check(fs::remove(path),"symlink removal");path.clear();}
};
void directoryAliasTests(const fs::path &directory) {
 const auto fixture=child_test::freshDirectory(directory/"aliases");
 const auto protectedRoot=fixture/"protected",outside=fixture/"outside";
 fs::create_directories(protectedRoot/"child");fs::create_directories(outside);
 TestJunction first(fixture/"alias",protectedRoot),second(fixture/"alias2",first.path);
 for(const auto &parent:{protectedRoot,protectedRoot/"child",first.path,first.path/"child",second.path,second.path/"child"})
  rejects([&]{XeenSaveFile::resolve(parent/"blocked.mmsave",protectedRoot);},"Cannot save inside");
 for(const auto &root:{first.path,second.path})rejects([&]{XeenSaveFile::resolve(protectedRoot/"blocked.mmsave",root);},"Cannot save inside");
 for(const auto &leaf:std::vector<fs::path>{"plain.mmsave","with spaces.mmsave",fs::u8path(u8"ç 游.mmsave")}) {
  const auto path=XeenSaveFile::resolve(outside/leaf,protectedRoot);auto next=sample();next.questItems[17]=34;
  XeenSaveFile::write(path,sample());sameSnapshot(XeenSaveFile::read(path),sample());
  XeenSaveFile::write(path,next);sameSnapshot(XeenSaveFile::read(path),next);
 }
 // POSIX path bytes are independent of locale and need not be UTF-8.
 const auto invalid=outside/fs::path(std::string("bytes-\xff"));fs::create_directory(invalid);
 const auto path=XeenSaveFile::resolve(invalid/"save.mmsave",protectedRoot);
 XeenSaveFile::write(path,sample());sameSnapshot(XeenSaveFile::read(path),sample());
 check(mmodern::xeenPathText(path).find("\\xff")!=std::string::npos,"invalid path diagnostic escaping");
 second.remove();first.remove();check(removeTestTree(fixture),"alias fixture cleanup");
}
void extendedIdentityTests(const fs::path &directory) {
 const auto fixture=child_test::freshDirectory(directory/"identity");
 const auto protectedRoot=fixture/"protected",literal=fixture/"protected.";fs::create_directory(protectedRoot);fs::create_directory(literal);
 TestJunction link(fixture/"alias",literal);
 const auto path=XeenSaveFile::resolve(link.path/"identity.mmsave",protectedRoot);
 check(fs::equivalent(path.parent_path(),literal),"resolved POSIX directory identity");
 XeenSaveFile::write(path,sample());sameSnapshot(XeenSaveFile::read(path),sample());
 check(!fs::exists(protectedRoot/"identity.mmsave"),"literal sibling changed protected directory");
 link.remove();check(removeTestTree(fixture),"identity cleanup");
}
#endif
void legacyReplacement(const fs::path &path) {
 const auto current=sample(); const auto wire=XeenSaveFormat::encode(current);
 std::vector<Bytes> older{nonzeroLegacy()};
 for(unsigned version:{2u,3u,4u,5u,6u,7u,8u,9u,10u,11u,12u,13u,14u,15u,16u,17u,18u,19u,20u,21u,22u,23u,24u,25u}){auto bytes=wire;bytes[8]=version;older.push_back(bytes);}
 const auto suffix=journeyOffset(current);check(wire.at(suffix)==3,"Journey domain byte offset");
 for(unsigned content=1;content<14;++content){auto bytes=wire;bytes[suffix+1]=legacyJourneySchema(content);bytes[suffix+3]=content;fixIndependentEnvelope(bytes);older.push_back(bytes);}
 for(const auto &old:older) {
  put(path,old);rejects([&]{XeenSaveFile::read(path);},"no longer supported");check(raw(path)==old,"older read mutated disk");
  using Op=XeenSaveFile::Operation;
  for(auto failure:{Op::Open,Op::Write,Op::ShortWrite,Op::Flush,Op::Close,Op::Replace,Op::Revalidate}) {
   rejects([&]{XeenSaveFile::write(path,current,[&](auto op){return op==failure;});});
   check(raw(path)==old,"failed older replacement changed bytes");
  }
  XeenSaveFile::write(path,current);check(raw(path)==wire,"older target not replaced with current save");
 }
 for(unsigned mode=0;mode<6;++mode) {
  auto bad=wire;
  switch(mode){case 0:bad[8]=27;break;case 1:bad[0]^=1;break;case 2:bad[8]=1;bad[16]^=1;break;
   case 3:bad[suffix+3]=255;fixIndependentEnvelope(bad);break;case 4:bad[8]=2;bad.pop_back();break;
   case 5:bad[suffix+1]=8;bad[suffix+3]=14;fixIndependentEnvelope(bad);break;}
  put(path,bad);
  // Future/unknown envelopes and pairs say so and stay protected; corrupt files fail differently.
  if(mode==0 || mode==3 || mode==5)rejects([&]{XeenSaveFile::read(path);},"newer or unsupported");
  unsigned io=0;rejects([&]{XeenSaveFile::write(path,current,[&](auto){++io;return false;});});
  check(io==0 && raw(path)==bad,"unknown/corrupt target changed or reached write I/O");
 }
 put(path,wire);
}

// The test-tree helper must finish where libstdc++'s remove_all spins: an entry
// still listed while delete-pending, whose holder closes later. Links are
// removed without deleting their targets.
void testTreeRemoval(const fs::path &directory) {
 const auto fixture=directory/("tree-"+std::to_string(child_test::processId())+"-"+std::to_string(child_test::ticks()));
 const auto tree=fixture/"tree",outside=fixture/"outside",deep=tree/"a"/"b";
 fs::create_directories(deep);fs::create_directories(outside);
 for(unsigned i=0;i<10;++i)put(deep/("slot-"+std::to_string(i)+".mmsave"),Bytes{1});
 put(outside/"keep.mmsave",Bytes{2});
 TestJunction link(tree/"link",outside);
 const auto victim=deep/"slot-0.mmsave";
#ifdef _WIN32
 const DWORD share=FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE;
 HANDLE holder=CreateFileW(victim.c_str(),GENERIC_READ,share,nullptr,OPEN_EXISTING,0,nullptr);
 HANDLE marker=CreateFileW(victim.c_str(),DELETE,share,nullptr,OPEN_EXISTING,0,nullptr);
 FILE_DISPOSITION_INFO disposition{TRUE};
 const bool pending=SetFileInformationByHandle(marker,FileDispositionInfo,&disposition,sizeof disposition)!=0;
 CloseHandle(marker);
 check(holder!=INVALID_HANDLE_VALUE && pending,"cannot create delete-pending fixture entry");
 std::thread release([&]{Sleep(300);CloseHandle(holder);});
 const bool removed=removeTestTree(tree);release.join();
#else
 std::ifstream holder(victim,std::ios::binary);check(bool(holder),"open unlink fixture");
 check(fs::remove(victim),"unlink held fixture");
 const bool removed=removeTestTree(tree);holder.close();
#endif
 link.path.clear();
 check(removed && !fs::exists(tree),"test tree removal left entries");
 check(raw(outside/"keep.mmsave")==Bytes{2},"test tree removal followed a junction");
 check(removeTestTree(fixture) && !fs::exists(fixture),"test tree fixture cleanup");
 std::cout<<"Test tree removal survives a delete-pending entry and keeps junction targets\n";
}
void managedStorage(const fs::path &directory) {
 const auto fixture=directory/("managed-"+std::to_string(child_test::processId())+"-"+std::to_string(child_test::ticks()));
 const auto commercial=fixture/"commercial",repository=fixture/"repository",local=fixture/"local";
 fs::create_directories(commercial);fs::create_directories(repository);fs::create_directories(local);
 put(commercial/"xeen.cc",Bytes{1,2,3});put(commercial/"dark.cc",Bytes{4,5,6});
 GameInstallation install{commercial,commercial/"xeen.cc",commercial/"dark.cc",GameEdition::WorldOfXeen};
 const auto signature=XeenSaveFile::fingerprint(install);
 // Execute the real default-path branch without creating anything there:
 // protect that resolved folder as the repository, so validation stops before
 // the first creation. All successful writes below use the temporary override.
#ifdef _WIN32
 PWSTR value=nullptr;
 check(SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&value)),"default Local AppData resolution");
 const fs::path defaultLocal(value);CoTaskMemFree(value);
#else
 portable_test::Environment restoreXdg("XDG_DATA_HOME");
 check(portable_test::environment("XDG_DATA_HOME",local),"Isolate default XDG base");
 const auto defaultLocal=local;
#endif
 rejects([&]{XeenSaveFile::createSlotDirectory(install,defaultLocal);},"Cannot save inside");
 for(const auto &base:{commercial,repository}) {
  rejects([&]{XeenSaveFile::createSlotDirectory(install,repository,base);},"Cannot save inside");
  check(!fs::exists(base/"MMModern"),"protected directory creation");
 }
 TestJunction alias(fixture/"source-alias",commercial);
 rejects([&]{XeenSaveFile::createSlotDirectory(install,repository,alias.path);},"Cannot save inside");
 TestJunction repositoryAlias(fixture/"repository-alias",repository);
 rejects([&]{XeenSaveFile::createSlotDirectory(install,repository,repositoryAlias.path);},"Cannot save inside");
 check(!fs::exists(repository/"MMModern"),"repository alias received a managed directory");
 const auto slots=XeenSaveFile::createSlotDirectory(install,repository,local);
 check(slots==XeenSaveFile::createSlotDirectory(install,repository,local),"managed directory key changed");
 // A released binary's compiled-in repository root is absent on other machines.
 const auto absentRepository=fixture/"absent-repository";
 check(slots==XeenSaveFile::createSlotDirectory(install,absentRepository,local) &&
  XeenSaveFile::resolve(XeenSaveFile::slotPath(slots,0),absentRepository)==XeenSaveFile::resolve(XeenSaveFile::slotPath(slots,0),repository) &&
  !fs::exists(absentRepository),"absent repository boundary blocked the managed directory");
 rejects([&]{XeenSaveFile::createSlotDirectory(install,absentRepository,commercial);},"Cannot save inside");
 auto named=sample();named.name="My Game ~ ";named.resources=signature;
 for(unsigned i=0;i<10;++i) {
  const auto target=XeenSaveFile::slotPath(slots,i);
  check(XeenSaveFile::inspectSlot(target,signature).state==XeenSaveFile::Slot::State::Empty,"new slot occupied");
  XeenSaveFile::writeSlot(slots,i,named,install,repository);
  const auto row=XeenSaveFile::inspectSlot(target,signature);
  check(row.state==XeenSaveFile::Slot::State::Available && row.snapshot->name==named.name,"managed slot name");
 }
 rejects([&]{XeenSaveFile::slotPath(slots,10);});
 const auto target=XeenSaveFile::slotPath(slots,0);const auto wire=XeenSaveFormat::encode(named);
 auto foreign=named;foreign.resources.clouds.crc32^=1;
 for(unsigned fault=0;fault<10;++fault) {
  auto swapped=wire;
  if(fault==0)swapped=XeenSaveFormat::encode(foreign);
  if(fault==1)swapped[8]=27; // A newer envelope.
  if(fault==2)swapped.back()^=1;
  if(fault==3) {auto absent=named;absent.name.reset();swapped=XeenSaveFormat::encode(absent);}
  if(fault==4)swapped.pop_back();
  if(fault==5)swapped[12]^=1;
  if(fault==6)swapped[0]^=1;
  if(fault>=7) {
   // Invalid insideInn boolean, unknown schema, unknown content with a valid CRC.
   const auto offset=fault==7?45:journeyOffset(named)+(fault==8?1:3);
   swapped.at(offset)=255;fixIndependentEnvelope(swapped);
  }
  put(target,wire);
  rejects([&]{XeenSaveFile::writeSlot(slots,0,named,install,repository,[&](auto op) {
   if(op==XeenSaveFile::Operation::Revalidate)put(target,swapped);return false;
  });});
  check(raw(target)==swapped,"final re-validation overwrote protected replacement");
  auto row=XeenSaveFile::inspectSlot(target,signature);
  check(row.state==XeenSaveFile::Slot::State::Protected && !row.snapshot,"protected row exposed metadata");
  unsigned io=0;rejects([&]{XeenSaveFile::write(target,named,[&](auto){++io;return false;},true);});
  check(!io && raw(target)==swapped,"initial validation reached temporary I/O");
 }
 put(target,wire);auto older=wire;older[8]=6;put(target,older);
 check(XeenSaveFile::inspectSlot(target,signature).state==XeenSaveFile::Slot::State::Older,"older replacement policy");
 XeenSaveFile::write(target,named,{},true);check(raw(target)==wire,"explicit older replacement");
 const auto stray=[&](const std::string &allowed) {
  return [&slots,allowed] {
   for(const auto &entry:fs::directory_iterator(slots))if(entry.path().extension()!=".mmsave") {
    const auto name=entry.path().filename().u8string();if(allowed.empty() || name.find(allowed)!=0)return name;
   }
   return std::string();
  };
 };
 checkNoStray(stray(""),"managed temporary leaked");
 // Inject failures in the actual managed path, both on creation and on
 // replacement. Publish reports a failure *after* the atomic rename.
 using Op=XeenSaveFile::Operation;
 auto next=named;next.name="Replacement";
 const auto replacement=XeenSaveFormat::encode(next);
 for(bool occupied:{false,true})for(auto fault:{Op::Open,Op::Write,Op::ShortWrite,Op::Flush,Op::Close,
   Op::Replace,Op::Revalidate,Op::Cleanup,Op::Publish}) {
  if(occupied)put(target,wire);else fs::remove(target);
  bool hit=false;
  rejects([&]{XeenSaveFile::writeSlot(slots,0,next,install,repository,[&](Op op) {
   if(op==fault){hit=true;return true;}
   return fault==Op::Cleanup && op==Op::ShortWrite;
  });},fault==Op::Cleanup?"cleanup failed":fault==Op::Publish?"Publish save file":"");
  check(hit,"requested file fault was not exercised");
  const auto published=fault==Op::Publish;
  const auto row=XeenSaveFile::inspectSlot(target,signature);
  if(occupied || published) {
   check(row.state==XeenSaveFile::Slot::State::Available && row.snapshot &&
    raw(target)==(published?replacement:wire),"partial or unexpected managed file");
  } else check(row.state==XeenSaveFile::Slot::State::Empty && !fs::exists(target),"failed creation left a slot");
  checkNoStray(stray("slot-0.mmsave.tmp-"),"unexpected temporary");
  unsigned temps=0;
  for(const auto &entry:fs::directory_iterator(slots))if(entry.path().filename().u8string().find("slot-0.mmsave.tmp-")==0) {
   ++temps;fs::remove(entry.path());
  }
  check(temps==unsigned(fault==Op::Cleanup),"temporary file cleanup");
  XeenSaveFile::writeSlot(slots,0,next,install,repository);
  check(raw(target)==replacement && raw(XeenSaveFile::slotPath(slots,1))==wire,"managed retry or adjacent slot");
 }
 alias.remove();
 repositoryAlias.remove();
 check(removeTestTree(fixture),"managed fixture cleanup");
}

int main(int argc,char **argv) {
 try {
  const auto directory=fs::current_path()/"save-file-tests";
  fs::create_directories(directory/"commercial");
  extendedIdentityTests(directory);
  if(argc==2 && std::string(argv[1])=="--identity-only")return 0;
  directoryAliasTests(directory);
  managedStorage(directory);
  testTreeRemoval(directory);
  const auto path=XeenSaveFile::resolve(directory/fs::u8path(u8"space \u00e7 \u6e38.mmsave"),directory/"commercial");
  check(XeenSaveFile::resolve(fs::path("save-file-tests")/fs::u8path(u8"space \u00e7 \u6e38.mmsave"),directory/"commercial")==path,"relative save path resolution");
#ifdef _WIN32
  rejects([&]{XeenSaveFile::resolve(directory/"CON.mmsave",directory/"commercial");},"device");
#endif
  fs::remove(path);
  legacyReplacement(path);

  auto old=sample(), next=old; next.questItems[17]=34;
  XeenSaveFile::write(path,old); sameSnapshot(XeenSaveFile::read(path),old);
  XeenSaveFile::write(path,next); sameSnapshot(XeenSaveFile::read(path),next);
  const auto prior=raw(path);
  using Op=XeenSaveFile::Operation;
  for (auto op:{Op::Open,Op::Write,Op::ShortWrite,Op::Flush,Op::Close,Op::Replace,Op::Revalidate}) {
   rejects([&]{XeenSaveFile::write(path,old,[&](Op current){return current==op;});});
   check(raw(path)==prior,"failed save damaged old bytes"); sameSnapshot(XeenSaveFile::read(path),next);
  }
  rejects([&]{XeenSaveFile::write(path,old,[](Op op){return op==Op::Replace || op==Op::Cleanup;});},"cleanup failed");
  check(raw(path)==prior,"cleanup failure damaged target"); sameSnapshot(XeenSaveFile::read(path),next);
  unsigned leftovers=0;
  for(const auto &entry:fs::directory_iterator(directory)) if(entry.path().u8string().find(".tmp-")!=std::string::npos) {
   ++leftovers; fs::remove(entry.path());
  }
  check(leftovers==1,"unexpected temporary cleanup behavior");
#ifdef _WIN32
  HANDLE locked=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
  check(locked!=INVALID_HANDLE_VALUE,"could not lock target");
  bool failed=false; try{XeenSaveFile::write(path,old);}catch(const std::exception&){failed=true;}
  CloseHandle(locked);check(failed && raw(path)==prior,"Windows locked target was replaced");sameSnapshot(XeenSaveFile::read(path),next);
  locked=CreateFileW(path.c_str(),GENERIC_READ,0,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
  check(locked!=INVALID_HANDLE_VALUE,"could not exclusively lock target");
  rejects([&]{XeenSaveFile::read(path);}); CloseHandle(locked);
#else
  {std::ifstream held(path);XeenSaveFile::write(path,old);sameSnapshot(XeenSaveFile::read(path),old);}
  XeenSaveFile::write(path,next);
#endif
  for(auto bad:std::vector<Bytes>{{1,2,3},Bytes(XeenSaveFormat::kMaximumSize+1),prior}) {
   if(bad==prior) bad[8]=27;
   put(path,bad); rejects([&]{XeenSaveFile::write(path,old);});check(raw(path)==bad,"unknown file overwritten");
  }
  put(path,prior);
  rejects([&]{XeenSaveFile::read(directory/"missing.mmsave");});
  for(const auto &bad:std::vector<fs::path>{directory/"bad.txt",directory/"missing"/"a.mmsave",directory/"commercial"/"a.mmsave"
#ifdef _WIN32
   ,directory/"a.mmsave:stream.mmsave"
#endif
  })
   rejects([&]{XeenSaveFile::resolve(bad,directory/"commercial");});
#ifndef _WIN32
  for(const auto *leaf:{"CON.mmsave","a.mmsave:stream.mmsave"}) {
   const auto ordinary=XeenSaveFile::resolve(directory/leaf,directory/"commercial");
   XeenSaveFile::write(ordinary,old);sameSnapshot(XeenSaveFile::read(ordinary),old);
  }
#endif
  fs::create_directories(directory/"folder.mmsave");rejects([&]{XeenSaveFile::resolve(directory/"folder.mmsave",directory/"commercial");});
  const auto missing=directory/"uncreated.mmsave"; fs::remove(missing);
  rejects([&]{XeenSaveFile::write(missing,old,[](Op op){return op==Op::Write;});});check(!fs::exists(missing),"failed creation published");
  // Filesystem side of archive signatures, including Unicode, content and presence.
  const auto archive=directory/fs::u8path(u8"\u00e7.cc");put(archive,Bytes{'1','2','3','4','5','6','7','8','9'});
  GameInstallation install{directory,archive,{},GameEdition::CloudsOfXeen};
  const auto signature=XeenSaveFile::fingerprint(install);check(signature.clouds==XeenArchiveFingerprint{9,0xcbf43926},"archive fingerprint");
  install.darkArchive=archive;check(XeenSaveFile::fingerprint(install).darkside==signature.clouds,"darkside presence");
  install.xeenArchive=directory/"missing.cc";rejects([&]{XeenSaveFile::fingerprint(install);});
  std::cout<<"Local Windows save replacement, faults, Unicode and signatures passed\n";return 0;
 }catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
}
