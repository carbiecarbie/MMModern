#include "XeenImportFolder.h"
#include <chrono>
#include <functional>
#include <future>
#include <iostream>
#include <iterator>
#include <set>
using namespace mmodern;
namespace fs = std::filesystem;
using State = XeenGameImport::State;
namespace {
void check(bool value, const std::string &message) { if (!value) throw std::runtime_error(message); }
void write(const fs::path &path, const std::string &text) {
	fs::create_directories(path.parent_path());
	std::ofstream out(path, std::ios::binary); out << text; check(bool(out), "fixture");
}
std::string read(const fs::path &path) {
	std::ifstream input(path, std::ios::binary);
	return {std::istreambuf_iterator<char>(input), {}};
}
std::string refusal(const std::function<void()> &action) {
	try { action(); } catch (const std::exception &error) { return error.what(); }
	return {};
}
State wait(XeenGameImport &import) {
	for (int i = 0; i < 2000 && import.status().state == State::Copying; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(5));
	return import.status().state;
}
void program(const fs::path &root) {
	write(root / "World" / "Xeen.dat", "program"); write(root / "World" / "XEEN.CFG", "sound"); write(root / "World" / "XEEN.EXE", "intros");
	write(root / "World" / "SPHINX13.VOC", "a sample that replaces the archives'"); write(root / "World" / "Saves" / "x", "unused");
}
void discs(const fs::path &root) {
	program(root);
	write(root / "GAME1.INS", "FILE \"game1.gog\" BINARY\r\n  TRACK 01 MODE1/2352\r\nFILE \"music\\xeen02.ogg\" MP3\r\nFILE \"music\\xeen03.ogg\" MP3\r\n");
	write(root / "GAME1.GOG", std::string(3000000, 'd')); write(root / "MUSIC" / "XEEN02.OGG", "music");
	write(root / "XEEN.CC", "floppy"); write(root / "manual.pdf", "unused");
}
std::set<std::string> targets(const fs::path &root) {
	XeenImportFolder source(root); std::set<std::string> result;
	for (const auto &file : xeenImportFiles(source)) result.insert(file.target.generic_u8string());
	return result;
}
std::string missing(const fs::path &root) { return refusal([&] { targets(root); }); }

void selection(const fs::path &scratch) {
	const auto gog = scratch / "gog", copy = scratch / "copy";
	discs(gog);
	// A track the cue names and the folder lacks only silences that track.
	check(targets(gog) == std::set<std::string>{"World/Xeen.dat", "World/XEEN.CFG", "World/XEEN.EXE", "World/SPHINX13.VOC", "GAME1.INS", "GAME1.GOG", "MUSIC/XEEN02.OGG"},
		"GOG layout takes only the game's files, never the floppy archives");
	fs::remove(gog / "GAME1.GOG"); check(missing(gog) == "game1.gog is missing.", "missing disc image");
	for (const char *type : {"MODE1/2352", "AUDIO"}) {
		write(gog / "GAME1.INS", std::string("FILE \"..\\outside.gog\" BINARY\n TRACK 01 ") + type + "\n"); write(scratch / "outside.gog", "x");
		check(missing(gog) == "GAME1.INS names a file outside this folder.", "a cue sheet reached outside the folder");
	}
	// What makes a file necessary is its track, as for the detector, not its type.
	write(gog / "GAME1.INS", "FILE \"music\\xeen02.ogg\" BINARY\nTRACK 01 MODE1/2352\nFILE \"track09.bin\" BINARY\nTRACK 09 AUDIO\n");
	check(targets(gog).count("MUSIC/XEEN02.OGG"), "a missing audio track stopped the import");
	write(gog / "GAME1.INS", std::string(1100000, ' ')); check(missing(gog).find("not a disc description") != std::string::npos, "oversized cue");
	program(copy); check(missing(copy).find("neither .INS files nor a GAME folder") != std::string::npos, "no archives at all");
	write(copy / "game" / "Xeen.cc", "1"); write(copy / "game" / "dark.cc", "2");
	check(missing(copy) == "The GAME folder has no INTRO.CC.", "incomplete GAME folder");
	write(copy / "game" / "intro.cc", "3");
	check(targets(copy).count("game/Xeen.cc") && targets(copy).size() == 7, "CD copy layout");
	// Descriptions that name each other are copied as they were read, whichever comes
	// first, and no folder is asked for twice.
	{
		const auto crossed = scratch / "crossed"; program(crossed); write(crossed / "World" / "track.ogg", "music");
		write(crossed / "A.INS", "FILE \"b.ins\" BINARY\nFILE \"world\\track.ogg\" MP3\n"); write(crossed / "B.INS", "FILE \"a.ins\" BINARY\n");
		struct Once : XeenImportFolder {
			using XeenImportFolder::XeenImportFolder;
			std::set<std::string> asked;
			std::vector<Entry> list(const std::string &id) override { check(asked.insert(id).second, "a folder was listed twice"); return XeenImportFolder::list(id); }
		} once(crossed);
		int cues = 0;
		for (const auto &file : xeenImportFiles(once)) if (file.target.extension() == ".INS") {
			++cues; check(file.text == read(crossed / file.target), "a disc description would be read again");
		}
		check(cues == 2, "crossed descriptions");
	}
	fs::remove(copy / "World" / "XEEN.EXE"); check(missing(copy) == "The WORLD folder has no XEEN.EXE.", "missing program");
	check(missing(copy / "World") == "This folder has no WORLD folder.", "the WORLD folder itself");

	// Names a provider may invent never become paths.
	struct Hostile : XeenImportFolder {
		using XeenImportFolder::XeenImportFolder;
		std::vector<Entry> list(const std::string &id) override {
			auto entries = XeenImportFolder::list(id);
			if (id.empty()) entries.push_back({"../../evil.ins", "x", 1, false});
			return entries;
		}
	} hostile(copy);
	write(copy / "World" / "XEEN.EXE", "intros");
	check(!refusal([&] { xeenImportFiles(hostile); }).empty(), "a path as a file name");
	struct Twice : XeenImportFolder {
		using XeenImportFolder::XeenImportFolder;
		std::vector<Entry> list(const std::string &id) override {
			auto entries = XeenImportFolder::list(id);
			if (id.empty()) entries.push_back({"WORLD", "x", -1, true});
			return entries;
		}
	} twice(copy);
	check(refusal([&] { xeenImportFiles(twice); }) == "Two entries are named world.", "ambiguous names");
}

struct Failing : XeenImportFolder {
	std::function<std::size_t(std::size_t)> filter;
	Failing(fs::path root, std::function<std::size_t(std::size_t)> f) : XeenImportFolder(std::move(root)), filter(std::move(f)) {}
	Reader open(const Entry &file) override {
		auto reader = XeenImportFolder::open(file);
		if (file.name != "GAME1.GOG") return reader;
		return [this, reader](char *data, std::size_t size) { return filter(reader(data, size)); };
	}
};

void copies(const fs::path &scratch) {
	const auto gog = scratch / "source", base = scratch / "base";
	discs(gog); fs::create_directories(base);
	const auto clean = [&] { return std::distance(fs::directory_iterator(base), {}) == int(fs::exists(base / "game")); };
	const auto accept = [](const fs::path &) {};
	{
		XeenGameImport import(base);
		import.start(std::make_unique<XeenImportFolder>(gog));
		check(wait(import) == State::Copied, import.status().message);
		const auto status = import.status();
		check(status.copied == status.total && status.total > 3000000, "progress");
		check(!fs::exists(import.folder()), "in use before the check");
		import.finish([&](const fs::path &folder) { check(folder != import.folder() && read(folder / "GAME1.GOG") == read(gog / "GAME1.GOG"), "checked copy"); });
		check(clean() && read(import.folder() / "MUSIC" / "XEEN02.OGG") == "music", "first import");
		check(!refusal([&] { import.finish(accept); }).empty(), "finished twice");
	}
	const auto kept = [&](const char *data, const char *what) { check(clean() && read(base / "game" / "World" / "Xeen.dat") == data, what); };
	write(gog / "World" / "Xeen.dat", "another");
	{
		XeenGameImport import(base);
		import.start(std::make_unique<XeenImportFolder>(gog)); wait(import);
		check(refusal([&] { import.finish([](const fs::path &) { throw std::runtime_error("not English"); }); }) == "not English", "refusal reason");
		kept("program", "a refused copy replaced the one in use");
		import.start(std::make_unique<Failing>(gog, [](std::size_t) -> std::size_t { throw std::runtime_error("cable"); }));
		check(wait(import) == State::Failed && import.status().message == "cable", "read failure");
		kept("program", "after a read failure");
		import.start(std::make_unique<Failing>(gog, [](std::size_t) { return std::size_t(0); }));
		check(wait(import) == State::Failed && import.status().message.find("not read completely") != std::string::npos, "short read");
		kept("program", "after a short read");
		// More than any disk holds: refused before anything is copied.
		struct Huge : XeenImportFolder {
			using XeenImportFolder::XeenImportFolder;
			std::vector<Entry> list(const std::string &id) override {
				auto entries = XeenImportFolder::list(id);
				for (auto &entry : entries) if (entry.name == "GAME1.GOG") entry.size = std::int64_t(1) << 60;
				return entries;
			}
		};
		import.start(std::make_unique<Huge>(gog));
		check(wait(import) == State::Failed && import.status().message.find("Not enough space") == 0 && !import.status().copied, "no space");
		kept("program", "after no space");
		std::promise<void> reading; auto started = reading.get_future(); bool first = true;
		import.start(std::make_unique<Failing>(gog, [&](std::size_t count) {
			if (first) { first = false; reading.set_value(); }
			std::this_thread::sleep_for(std::chrono::milliseconds(20)); return count ? count : std::size_t(1);
		}));
		started.wait(); check(!refusal([&] { import.start(std::make_unique<XeenImportFolder>(gog)); }).empty(), "two imports at once");
		import.cancel(); check(wait(import) == State::Cancelled, "cancellation"); kept("program", "after a cancellation");
		import.start(std::make_unique<XeenImportFolder>(gog)); check(wait(import) == State::Copied, "import after a cancellation");
		import.cancel(); check(!import.finish([](const fs::path &) { throw std::logic_error("checked"); }), "cancelled after the copy"); kept("program", "after a late cancellation");
		import.start(std::make_unique<XeenImportFolder>(gog)); wait(import);
		import.finish(accept); check(clean() && read(base / "game" / "World" / "Xeen.dat") == "another", "replacement");
	}
	// What the player cancelled is not a failure, whatever the provider says then.
	{
		XeenGameImport import(base); std::promise<void> asked, answer; auto answered = answer.get_future().share(); bool first = true;
		import.start(std::make_unique<Failing>(gog, [&](std::size_t) -> std::size_t {
			if (first) { first = false; asked.set_value(); }
			answered.wait(); throw std::runtime_error("disconnected");
		}));
		asked.get_future().wait(); import.cancel(); answer.set_value();
		check(wait(import) == State::Cancelled, "a cancelled import failed instead"); kept("another", "after a cancelled provider failed");
	}
	// The files were chosen by the disc description that was read: a provider that
	// gives another one later does not get it into the copy.
	{
		struct Changing : XeenImportFolder {
			using XeenImportFolder::XeenImportFolder;
			int cues = 0;
			Reader open(const Entry &file) override {
				if (file.name != "GAME1.INS" || !cues++) return XeenImportFolder::open(file);
				auto text = std::make_shared<std::string>(std::size_t(file.size), 'x');
				return [text](char *data, std::size_t size) { const auto count = text->copy(data, size); text->erase(0, count); return count; };
			}
		};
		XeenGameImport import(base); import.start(std::make_unique<Changing>(gog)); check(wait(import) == State::Copied, import.status().message);
		import.finish([&](const fs::path &folder) { check(read(folder / "GAME1.INS") == read(gog / "GAME1.INS"), "a disc description nobody checked"); });
		kept("another", "after a changing provider");
	}
	// A provider that does not answer does not keep the application open, and its
	// late answer does not reach the copy made since.
	struct Late : XeenImportFolder {
		std::shared_future<void> answer; std::promise<void> &asked, &gone;
		Late(const fs::path &root, std::shared_future<void> a, std::promise<void> &p, std::promise<void> &g) : XeenImportFolder(root), answer(std::move(a)), asked(p), gone(g) {}
		~Late() override { gone.set_value(); }
		Reader open(const Entry &file) override {
			if (file.name == "GAME1.GOG") { asked.set_value(); answer.wait(); }
			return XeenImportFolder::open(file);
		}
	};
	std::promise<void> asked, answer, gone;
	const auto closing = std::chrono::steady_clock::now();
	{ XeenGameImport import(base); import.start(std::make_unique<Late>(gog, answer.get_future().share(), asked, gone)); asked.get_future().wait(); }
	check(std::chrono::steady_clock::now() - closing < std::chrono::seconds(10), "closing waited for the provider");
	{
		XeenGameImport import(base); import.start(std::make_unique<XeenImportFolder>(gog)); check(wait(import) == State::Copied, import.status().message);
		answer.set_value(); gone.get_future().wait();
		import.finish([&](const fs::path &folder) { check(read(folder / "GAME1.GOG") == read(gog / "GAME1.GOG"), "an old import reached the new copy"); });
		kept("another", "after an old import ended");
	}
	// The application stopped at each point of a replacement.
	write(base / "game-import-1" / "GAME1.GOG", "half"); write(base / "game-import-12" / "x", "older"); XeenGameImport{base}; check(clean() && fs::exists(base / "game"), "stopped while copying");
	fs::rename(base / "game", base / "game-previous"); write(base / "game-import-3" / "x", "new");
	XeenGameImport{base}; check(clean() && read(base / "game" / "World" / "Xeen.dat") == "another", "stopped between the two renames");
	write(base / "game-previous" / "old", "old"); XeenGameImport{base}; check(clean() && fs::exists(base / "game" / "World"), "stopped before the old copy was removed");
}
}
int main() {
	const auto scratch = fs::temp_directory_path() / ("mmodern-import-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
	int result = 0;
	try { selection(scratch / "selection"); copies(scratch / "copies"); std::cout << "Game file import passed\n"; }
	catch (const std::exception &error) { std::cerr << "FAILED: " << error.what() << '\n'; result = 1; }
	std::error_code ignored; fs::remove_all(scratch, ignored);
	return result;
}
