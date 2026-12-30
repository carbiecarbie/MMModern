#ifndef MMODERN_PLATFORM_XEEN_GAME_IMPORT_H
#define MMODERN_PLATFORM_XEEN_GAME_IMPORT_H
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>
namespace mmodern {
// M129: the folder the player chose, wherever it is. Android gives no paths, only
// documents that a provider lists and opens. Used from the copying thread.
class XeenImportSource {
public:
 struct Entry {
  std::string name,id;
  std::int64_t size=-1; // Unknown when negative.
  bool directory=false;
 };
 // Reads up to that many bytes; 0 at the end. Throws on failure.
 using Reader=std::function<std::size_t(char *,std::size_t)>;
 virtual ~XeenImportSource()=default;
 // The chosen folder has the empty id.
 virtual std::vector<Entry> list(const std::string &id)=0;
 virtual Reader open(const Entry &file)=0;
};
struct XeenImportFile {
 std::filesystem::path target; // Relative to the game folder.
 XeenImportSource::Entry source;
 // Already read, and what the choice of the other files rests on: copied as it is,
 // since a second reading could bring something else.
 std::optional<std::string> text={};
};
// The files the game reads, in either layout of docs/player-guide.md. Throws, with
// a message for the player, when the folder cannot be one of them.
std::vector<XeenImportFile> xeenImportFiles(XeenImportSource &source);

// Copies the game files into base/game. The copy is made and checked beside the
// one in use, which stays until the new one takes its place.
class XeenGameImport {
public:
 enum class State {Idle,Copying,Copied,Failed,Cancelled};
 struct Status {
  State state=State::Idle;
  std::uint64_t copied=0,total=0;
  std::string message; // Of a failure.
 };
 // Finishes or undoes what an interrupted import left.
 explicit XeenGameImport(std::filesystem::path base);
 ~XeenGameImport();
 std::filesystem::path folder() const {return _base/"game";}
 void start(std::unique_ptr<XeenImportSource> source);
 void cancel();
 Status status() const;
 // After Copied: checks the new copy, which throws to refuse it, and puts it in
 // use. A refused copy is removed, and so is one cancelled since, which returns false.
 bool finish(const std::function<void(const std::filesystem::path &)> &check);
private:
 // Shared with the copying thread, which a provider that never answers can keep
 // alive after this object. No other job has its folder, so a late answer
 // cannot touch a newer copy.
 struct Job {
  std::filesystem::path staging;
  mutable std::mutex mutex;
  Status status;
  std::atomic<bool> cancel{false},ended{false};
  void copy(XeenImportSource &source);
  void set(State state,std::string message={});
  void remove();
 };
 std::filesystem::path previous() const {return _base/"game-previous";}
 std::filesystem::path _base;
 std::shared_ptr<Job> _job;
 std::thread _thread;
};
}
#endif
