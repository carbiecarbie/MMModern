#include "platform/XeenGameImport.h"
#include "platform/XeenFileOperations.h"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <limits>
#include <map>
#include <optional>
#include <regex>
#include <set>
#include <sstream>
#include <stdexcept>
#ifndef _WIN32
#include <cerrno>
#include <fcntl.h>
#include <unistd.h>
#endif
namespace mmodern {
namespace {
using Path=std::filesystem::path;
using Entry=XeenImportSource::Entry;
using Entries=std::vector<Entry>;
constexpr std::size_t cueLimit=1024*1024; // As XeenInstallationDetector.
constexpr char stagingName[]="game-import"; // One a job, numbered.
constexpr std::uint64_t spareSpace=32*1024*1024; // Left for saves and the log.
std::string lower(std::string value) {
 for(auto &c:value)if(c>='A' && c<='Z')c+=32;
 return value;
}
// A provider's names become file names here: nothing that leaves the folder.
bool plainName(const std::string &name) {
 return !name.empty() && name!="." && name!=".." && name.find_first_of("/\\:")==std::string::npos &&
  name.find('\0')==std::string::npos;
}
const Entry *child(const Entries &entries,const std::string &name,bool directory) {
 const Entry *found=nullptr;
 for(const auto &entry:entries) {
  if(entry.directory!=directory || !plainName(entry.name) || lower(entry.name)!=lower(name))continue;
  if(found)throw std::runtime_error("Two entries are named "+name+".");
  found=&entry;
 }
 return found;
}
std::string readText(XeenImportSource &source,const Entry &file) {
 const auto read=source.open(file);
 std::string text;char block[4096];
 while(const auto count=read(block,sizeof(block))) {
  text.append(block,count);
  if(text.size()>cueLimit)throw std::runtime_error(file.name+" is not a disc description.");
 }
 return text;
}
}
std::vector<XeenImportFile> xeenImportFiles(XeenImportSource &source) {
 std::vector<XeenImportFile> files;std::map<std::string,std::size_t> targets;
 const auto add=[&](const Path &target,const Entry &file,std::optional<std::string> text={}) {
  const auto known=targets.emplace(lower(target.generic_u8string()),files.size());
  if(known.second)files.push_back({target,file,std::move(text)});
  else if(text)files[known.first->second].text=std::move(text); // Named by another description before it was read.
 };
 const auto root=source.list({});
 const auto *world=child(root,"world",true);
 if(!world)throw std::runtime_error("This folder has no WORLD folder.");
 const auto program=source.list(world->id);
 for(const char *name:{"XEEN.DAT","XEEN.CFG","XEEN.EXE"})
  if(!child(program,name,false))throw std::runtime_error(std::string("The WORLD folder has no ")+name+".");
 // All of it: the game prefers a loose driver or sample here to the archives'.
 for(const auto &file:program)
  if(!file.directory && plainName(file.name))add(std::filesystem::u8path(world->name)/std::filesystem::u8path(file.name),file);
 // The same choice as XeenInstallationDetector: cue sheets, or else a GAME folder.
 bool cues=false;std::map<std::string,Entries> opened{{world->id,program}}; // Many tracks share a folder, and providers are slow.
 static const std::regex filePattern(R"cue(^\s*FILE\s+"([^"]+)"\s+(\S+)\s*$)cue",std::regex::icase);
 static const std::regex dataPattern(R"(^\s*TRACK\s+[0-9]+\s*MODE.*$)",std::regex::icase);
 for(const auto &cue:root) {
  const auto name=lower(cue.name);
  if(cue.directory || name.size()<4 || name.compare(name.size()-4,4,".ins")!=0)continue;
  if(!plainName(cue.name))throw std::runtime_error("A file name in this folder is not supported.");
  auto text=readText(source,cue);std::istringstream lines(text);
  cues=true;add(std::filesystem::u8path(cue.name),cue,std::move(text));
  std::string line,missing;std::smatch match;
  while(std::getline(lines,line)) {
   if(!line.empty() && line.back()=='\r')line.pop_back();
   // The game plays without a music track, never without the disc's data.
   if(!missing.empty() && std::regex_match(line,dataPattern))throw std::runtime_error(missing+" is missing.");
   if(!std::regex_match(line,match,filePattern))continue;
   missing.clear();
   auto wanted=match[1].str();std::replace(wanted.begin(),wanted.end(),'\\','/');
   std::istringstream parts(wanted);std::string part;std::vector<std::string> names;
   while(std::getline(parts,part,'/'))if(!part.empty() && part!=".") {
    // The game would look for it outside the copy.
    if(part=="..")throw std::runtime_error(cue.name+" names a file outside this folder.");
    names.push_back(part);
   }
   Entries listed=root;Path target;const Entry *file=nullptr;
   for(std::size_t i=0;i<names.size();++i) {
    file=child(listed,names[i],i+1<names.size());
    if(!file)break;
    target/=std::filesystem::u8path(file->name);
    if(i+1<names.size()) {const auto id=file->id;file=nullptr;
     auto known=opened.find(id);if(known==opened.end())known=opened.emplace(id,source.list(id)).first;
     listed=known->second;}
   }
   if(file)add(target,*file);
   else missing=match[1].str();
  }
 }
 if(!cues) {
  const auto *game=child(root,"game",true);
  if(!game)throw std::runtime_error("This folder has neither .INS files nor a GAME folder.");
  const auto archives=source.list(game->id);
  for(const char *name:{"XEEN.CC","DARK.CC","INTRO.CC"}) {
   const auto *file=child(archives,name,false);
   if(!file)throw std::runtime_error(std::string("The GAME folder has no ")+name+".");
   add(std::filesystem::u8path(game->name)/std::filesystem::u8path(file->name),*file);
  }
 }
 return files;
}
namespace {
struct Cancelled {};
// Stops between the provider's answers, each of which may take long.
class Stoppable final:public XeenImportSource {
public:
 Stoppable(XeenImportSource &source,const std::atomic<bool> &cancel):_source(source),_cancel(cancel){}
 std::vector<Entry> list(const std::string &id) override {stop();auto result=_source.list(id);stop();return result;}
 Reader open(const Entry &file) override {
  stop();
  auto opened=_source.open(file);stop();
  return [this,read=std::move(opened)](char *data,std::size_t size){stop();const auto count=read(data,size);stop();return count;};
 }
private:
 void stop() const {if(_cancel)throw Cancelled();}
 XeenImportSource &_source;const std::atomic<bool> &_cancel;
};
XeenImportSource::Reader textReader(const std::string &text) {
 return [&text,at=std::size_t(0)](char *data,std::size_t size) mutable {
  const auto count=text.copy(data,size,at);at+=count;return count;
 };
}
void syncFile(const Path &path) {
#ifndef _WIN32
 const int fd=::open(path.c_str(),O_RDONLY|O_CLOEXEC);
 if(fd<0)throw std::runtime_error("Cannot reopen a copied file.");
 int result;do {result=::fsync(fd);}while(result<0 && errno==EINTR);
 ::close(fd);
 if(result<0)throw std::runtime_error("Cannot finish writing the copy.");
#else
 (void)path;
#endif
}
void syncFolder(const Path &path) {
#ifndef _WIN32
 xeenSyncDirectory(path);
#else
 (void)path;
#endif
}
}
XeenGameImport::XeenGameImport(Path base):_base(std::move(base)),_job(std::make_shared<Job>()) {
 _job->ended=true;
 std::error_code ignored;
 for(std::filesystem::directory_iterator it(_base,ignored),end;it!=end;it.increment(ignored)) {
  if(it->path().filename().u8string().rfind(stagingName,0)!=0)continue;
  std::error_code left;std::filesystem::remove_all(it->path(),left);
 }
 if(!std::filesystem::exists(previous()))return;
 // The new copy is in use once it has the name; until then the old one is.
 if(std::filesystem::exists(folder()))std::filesystem::remove_all(previous(),ignored);
 else std::filesystem::rename(previous(),folder());
}
XeenGameImport::~XeenGameImport() {
 cancel();
 if(!_thread.joinable())return;
 // A provider that does not answer must not keep the application from closing.
 // What it leaves is removed at the next start.
 for(int i=0;i<200 && !_job->ended;++i)std::this_thread::sleep_for(std::chrono::milliseconds(10));
 if(!_job->ended) {_thread.detach();return;}
 _thread.join();
 if(status().state==State::Copied)_job->remove();
}
void XeenGameImport::cancel() {_job->cancel=true;}
XeenGameImport::Status XeenGameImport::status() const {
 std::lock_guard<std::mutex> lock(_job->mutex);return _job->status;
}
void XeenGameImport::Job::set(State state,std::string message) {
 std::lock_guard<std::mutex> lock(mutex);status.state=state;status.message=std::move(message);
}
void XeenGameImport::Job::remove() {std::error_code ignored;std::filesystem::remove_all(staging,ignored);}
void XeenGameImport::start(std::unique_ptr<XeenImportSource> source) {
 if(!_job->ended)throw std::logic_error("An import is already running");
 if(_thread.joinable())_thread.join();
 auto job=std::make_shared<Job>();
 static std::atomic<unsigned> count{0};
 job->staging=_base/(stagingName+std::string("-")+std::to_string(++count));job->status.state=State::Copying;
 _thread=std::thread([job,owned=std::shared_ptr<XeenImportSource>(std::move(source))] {
  // Whatever a provider answers after a cancellation, the player asked for it.
  const auto fail=[&](std::string message) {
   job->remove();
   if(job->cancel)job->set(State::Cancelled);else job->set(State::Failed,std::move(message));
  };
  try {job->copy(*owned);job->set(State::Copied);}
  catch(const Cancelled &) {fail({});}
  catch(const std::exception &error) {fail(error.what());}
  catch(...) {fail("The files could not be copied.");}
  job->ended=true;
 });
 _job=std::move(job);
}
void XeenGameImport::Job::copy(XeenImportSource &chosen) {
 Stoppable source(chosen,cancel);
 std::filesystem::remove_all(staging);
 const auto files=xeenImportFiles(source);
 std::uint64_t total=0;for(const auto &file:files)total+=std::uint64_t(std::max<std::int64_t>(0,file.source.size));
 {std::lock_guard<std::mutex> lock(mutex);status.total=total;}
 std::filesystem::create_directories(staging);
 const auto available=std::filesystem::space(staging).available;
 if(available<total || available-total<spareSpace)
  throw std::runtime_error("Not enough space: "+std::to_string((total+spareSpace)/1000000+1)+" MB are needed.");
 std::vector<char> block(1<<20);std::set<Path> folders{staging};
 for(const auto &file:files) {
  const auto target=staging/file.target;
  std::filesystem::create_directories(target.parent_path());folders.insert(target.parent_path());
  const auto name=file.target.filename().u8string();
  const auto read=file.text?textReader(*file.text):source.open(file.source);
  std::ofstream out(target,std::ios::binary|std::ios::trunc);
  if(!out)throw std::runtime_error("Cannot create "+name+".");
  std::uint64_t written=0;
  while(const auto count=read(block.data(),block.size())) {
   if(!out.write(block.data(),std::streamsize(count)))throw std::runtime_error("Cannot write "+name+". Is the phone full?");
   written+=count;
   std::lock_guard<std::mutex> lock(mutex);status.copied+=count;
  }
  out.close();
  if(!out)throw std::runtime_error("Cannot write "+name+". Is the phone full?");
  if(file.source.size>=0 && written!=std::uint64_t(file.source.size))throw std::runtime_error(name+" was not read completely.");
  syncFile(target);
 }
 for(const auto &path:folders)syncFolder(path);
}
bool XeenGameImport::finish(const std::function<void(const Path &)> &check) {
 if(status().state!=State::Copied)throw std::logic_error("No copied game files to check");
 if(_thread.joinable())_thread.join();
 _job->set(State::Idle);
 try {
  if(_job->cancel) {_job->remove();return false;}
  check(_job->staging);
  std::filesystem::remove_all(previous());
  const bool replaces=std::filesystem::exists(folder());
  if(replaces)std::filesystem::rename(folder(),previous());
  try {std::filesystem::rename(_job->staging,folder());}
  catch(...) {if(replaces)std::filesystem::rename(previous(),folder());throw;}
 }catch(...) {_job->remove();throw;}
 // The new copy is in use. Without a certain write the old one stays until the
 // next start, which keeps whichever has the name.
 try {syncFolder(_base);}catch(const std::exception &) {return true;}
 std::error_code ignored;std::filesystem::remove_all(previous(),ignored);
 return true;
}
}
