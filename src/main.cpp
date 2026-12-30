#include "core/PathText.h"
#include "app/Application.h"
#include "app/XeenPlayerSupport.h"
#include "app/XeenSetupScreen.h"
#include "formats/xeen/XeenRussianTranslation.h"
#include "MMModernVersion.h"
#include "platform/sdl/SdlWindow.h"
#include "platform/sdl/SdlWindowPlacement.h"
#include "platform/XeenSystemWallClock.h"

#include <cstdint>
#include <iostream>
#include <limits>
#include <string>
#include <vector>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#endif
#ifdef __ANDROID__
#include <SDL.h>
#include <SDL_main.h>
#include "platform/XeenAndroid.h"
#include "platform/sdl/SdlTouch.h"
#include <android/log.h>
#include <cstdlib>
#include <jni.h>
#include <thread>
#include <unistd.h>
#endif

namespace {

void newGameUsage() {
	std::cerr << "Usage: mmodern --new-game <game-dir> [--difficulty adventurer|warrior] [--save-file <path>] [--ui-data <XEEN.DAT>]\n"
		"       mmodern <game-dir> [--ui-data <XEEN.DAT>]\n"
		"Plain launch opens the original title menu.\n"
		"Developer --new-game defaults to Adventurer. F9 requires an explicit save target.\n"
        "Developer modes use a fixed DOS wall clock (0); --wall-clock <u32> overrides it.\n"
		"--russian <folder> plays the identified Russian translation over the CD; plain launch uses settings.ini.\n"
		"--combat-seed is accepted only by --journey-region, --event-fixture and --monster-fixture.\n";
}

bool parseMapId(const char *text, std::uint16_t &mapId) {
	try {
		std::size_t consumed = 0;
		const unsigned long value = std::stoul(text, &consumed, 10);
		if (consumed != std::string(text).size() || value == 0 || value > 9999 ||
				value > std::numeric_limits<std::uint16_t>::max())
			return false;
		mapId = static_cast<std::uint16_t>(value);
		return true;
	} catch (...) {
		return false;
	}
}

bool parseCoordinate(const char *text, int &coordinate) {
	try {
		std::size_t consumed = 0;
		const long value = std::stol(text, &consumed, 10);
		if (consumed != std::string(text).size() || value < 0 || value > 15)
			return false;
		coordinate = static_cast<int>(value);
		return true;
	} catch (...) {
		return false;
	}
}

bool parseEventCoordinate(const char *text, std::uint8_t &coordinate) {
	try {
		std::size_t consumed = 0;
		const unsigned long value = std::stoul(text, &consumed, 10);
		if (consumed != std::string(text).size() || value > 255)
			return false;
		coordinate = static_cast<std::uint8_t>(value);
		return true;
	} catch (...) {
		return false;
	}
}

bool parseDirection(const std::string &text, mmodern::XeenDirection &direction) {
	if (text == "north")
		direction = mmodern::XeenDirection::North;
	else if (text == "east")
		direction = mmodern::XeenDirection::East;
	else if (text == "south")
		direction = mmodern::XeenDirection::South;
	else if (text == "west")
		direction = mmodern::XeenDirection::West;
	else
		return false;
	return true;
}

} // namespace

static int runWithArguments(std::vector<std::string> arguments) {
 if(arguments.size()==1) {
  try {
#ifdef __ANDROID__
   mmodern::XeenSetupScreen screen(mmodern::xeenAndroidSetup());
#else
   mmodern::XeenSetupScreen screen;
#endif
   while(const auto folder=screen.run()) {
    const int result=runWithArguments({arguments.front(),folder->u8string()});
    if(result==0)return 0;
    screen.failed(result);
   }
   return 0;
  } catch(const std::exception &e) {std::cerr<<"MMModern setup failed: "<<e.what()<<'\n';return 1;}
 }
 std::vector<char *> pointers;
 int argc=static_cast<int>(arguments.size());
 char **argv=nullptr;
 // UI data is a global source option, removed before entry-mode parsing.
 std::optional<std::filesystem::path> uiData;
 for(std::size_t i=1;i<arguments.size();) {
  if(arguments[i]!="--ui-data") {++i;continue;}
  if(uiData || i+1>=arguments.size() || arguments[i+1].empty() || arguments[i+1].rfind("--",0)==0) {
   std::cerr<<"--ui-data requires one nonempty installed uncompressed English XEEN.DAT path\n";return 1;
  }
  uiData=std::filesystem::u8path(arguments[i+1]);arguments.erase(arguments.begin()+i,arguments.begin()+i+2);
 }
 std::optional<std::filesystem::path> cfg;
 for(std::size_t i=1;i<arguments.size();) {
  if(arguments[i]!="--xeen-cfg") {++i;continue;}
  if(cfg || i+1>=arguments.size() || arguments[i+1].empty() || arguments[i+1].rfind("--",0)==0) {
   std::cerr<<"--xeen-cfg requires one nonempty configuration file path\n";return 1;
  }
  cfg=std::filesystem::u8path(arguments[i+1]);arguments.erase(arguments.begin()+i,arguments.begin()+i+2);
 }
 // M110: the Russian translation folder, a global source option like --ui-data.
 std::optional<std::filesystem::path> russian;
 for(std::size_t i=1;i<arguments.size();) {
  if(arguments[i]!="--russian") {++i;continue;}
  if(russian || i+1>=arguments.size() || arguments[i+1].empty() || arguments[i+1].rfind("--",0)==0) {
   std::cerr<<"--russian requires one nonempty Russian translation folder\n";return 1;
  }
  russian=std::filesystem::u8path(arguments[i+1]);arguments.erase(arguments.begin()+i,arguments.begin()+i+2);
 }
 std::optional<std::uint32_t> wallClock;
 for(std::size_t i=1;i<arguments.size();) {
  if(arguments[i]!="--wall-clock"){++i;continue;}
  bool valid=!wallClock && i+1<arguments.size();std::uint64_t value=0;
  if(valid) {
   const auto &s=arguments[i+1];valid=!s.empty() && s.size()<=10;
   for(char ch:s){if(ch<'0'||ch>'9'){valid=false;break;}value=value*10+unsigned(ch-'0');}
   valid=valid && value<=std::numeric_limits<std::uint32_t>::max();
  }
  if(!valid){std::cerr<<"--wall-clock requires one unsigned 32-bit DOS seconds value\n";return 1;}
  wallClock=static_cast<std::uint32_t>(value);arguments.erase(arguments.begin()+i,arguments.begin()+i+2);
 }
 pointers.clear();for(auto &argument:arguments)pointers.push_back(argument.data());
 argc=static_cast<int>(pointers.size());argv=pointers.data();
 const bool playerTitle=argc>=2 && std::string(argv[1]).rfind("--",0)!=0;
 if(playerTitle && wallClock){std::cerr<<"--wall-clock requires a developer entry mode\n";return 1;}
 std::unique_ptr<mmodern::XeenPlayerLog> playerLog;
 if(playerTitle)playerLog=std::make_unique<mmodern::XeenPlayerLog>();
 if(!playerTitle) mmodern::SdlWindow::useAspectSetting(mmodern::windowPlacementFile());
 try {
 if(argc==2 && arguments[1]=="--version"){std::cout<<"MMModern "<<MMODERN_VERSION<<'\n';return 0;}
 if(arguments.size()>=2 && arguments[1]=="--sound-setup")return mmodern::xeenSoundSetupCommand(arguments);
 if(arguments.size()>=2 && arguments[1]=="--language-setup")return mmodern::xeenLanguageSetupCommand(arguments);
 if(arguments.size()>=2 && arguments[1]=="--diagnostics") {
  if(argc!=3)throw std::runtime_error("Usage: mmodern --diagnostics <game-dir>");
  std::cout<<mmodern::xeenDiagnostics(std::filesystem::u8path(arguments[2]),cfg,uiData.value_or(std::filesystem::path{}));return 0;
 }
 const bool rememberMusic=playerTitle && !cfg;
 if(playerTitle) {
  std::cout<<mmodern::xeenDiagnostics(std::filesystem::u8path(arguments[1]),cfg,uiData.value_or(std::filesystem::path{}));
  cfg=mmodern::xeenPlayerCfg(cfg);
 }
 mmodern::XeenProgramState program{playerTitle?mmodern::xeenSystemWallClock():mmodern::XeenWallClock::fixed(wallClock.value_or(0))};
 if(!playerTitle && wallClock)std::cout<<"Wall clock: fixed "<<*wallClock<<'\n';
 // The option names a folder that must be valid; the setting falls back to
 // English with the refusal in the diagnostics above. Fixed for the process.
 const auto translation=russian?mmodern::XeenRussianTranslation::open(*russian):
  playerTitle?mmodern::xeenPlayerTranslation():nullptr;
 if(translation && !playerTitle)std::cout<<"Language: Russian ("<<translation->folder().u8string()<<")\n";
 const mmodern::Application application(program,uiData.value_or(std::filesystem::path{}),mmodern::xeenSettingsFile(),cfg.value_or(std::filesystem::path{}),translation);
	// Plain launch enters the original title. Overrides require developer entry.
	if (argc >= 2 && (std::string(argv[1]) == "--new-game" ||
			std::string(argv[1]).rfind("--", 0) != 0)) {
		const int path = std::string(argv[1]) == "--new-game" ? 2 : 1;
		if(path==1) {
			if(argc!=2 || std::string(argv[1]).empty()){newGameUsage();return 1;}
			// Only normal play remembers the window mode and size between runs.
			mmodern::SdlWindow::rememberPlacement(mmodern::windowPlacementFile(),rememberMusic);
			return application.run(std::filesystem::u8path(argv[1]));
		}
		bool valid = path < argc && std::string(argv[path]).size() &&
			std::string(argv[path]).rfind("--", 0) != 0;
		auto difficulty = mmodern::XeenDifficulty::Adventurer;
		bool difficultySeen = false;
		std::optional<std::filesystem::path> save;
		for (int i = path + 1; valid && i < argc; i += 2) {
			const std::string option = argv[i];
			if (i + 1 >= argc) { valid = false; break; }
			const std::string value = argv[i + 1];
			if (option == "--difficulty" && !difficultySeen) {
				difficultySeen = true;
				if (value == "warrior") difficulty = mmodern::XeenDifficulty::Warrior;
				else if (value != "adventurer") valid = false;
			} else if (option == "--save-file" && !save && !value.empty() && value.rfind("--", 0) != 0) {
				save = std::filesystem::u8path(value);
			} else valid = false;
		}
		if (!valid) { newGameUsage(); return 1; }
		return application.newGame(std::filesystem::u8path(argv[path]), difficulty, save);
	}
	if (argc >= 2 && std::string(argv[1]) == "--event-fixture") {
		const auto usage=[] {
			std::cerr << "Usage: --event-fixture <game-directory> <map> <x> <y> <north|east|south|west> [--combat-seed <nonzero-u32>] [--ui-data <XEEN.DAT>]\n"
				"Isolated prepared Journey with original resources; default seed 7. Saving and loading are disabled.\n";
			return 1;
		};
		std::uint16_t map=0;int x=0,y=0;mmodern::XeenDirection direction;
		if ((argc!=7 && argc!=9) || !parseMapId(argv[3],map) || !parseDirection(argv[6],direction)) return usage();
		const auto coordinate=[](const char *text,int &value) {
			try {std::size_t n=0;value=std::stoi(text,&n);return n==std::string(text).size() && value>=0 && value<32;} catch (...) {return false;}
		};
		if (!coordinate(argv[4],x) || !coordinate(argv[5],y)) return usage();
		std::uint32_t seed=7;
		if (argc==9) {
			try {std::size_t n=0;const std::string value=argv[8];const auto number=std::stoull(value,&n);
				if (std::string(argv[7])!="--combat-seed" || value.empty() || value[0]=='-' || n!=value.size() || !number || number>std::numeric_limits<std::uint32_t>::max()) return usage();
				seed=static_cast<std::uint32_t>(number);
			} catch (...) {return usage();}
		}
		return application.eventFixture(std::filesystem::u8path(argv[2]),{map,x,y,direction},seed);
	}
	if (argc >= 2 && std::string(argv[1]) == "--monster-fixture") {
		// Developer: --monster-fixture <species> <game-directory> [--record <n>] [--start <x>,<y>,<facing> | --water-edge] [--combat-seed <nonzero-u32>]
		const auto usage=[] {
			std::cerr << "Usage: --monster-fixture <xeen.mon species> <game-directory> [--record <map-23 record>] [--start <x>,<y>,<north|east|south|west> | --water-edge] [--combat-seed <nonzero-u32>] [--ui-data <XEEN.DAT>]\n"
				"Starts the prepared Journey on F3 with that original species placed at a record's spawn, by default 2-3 cells straight ahead of the party; --water-edge starts facing water between them. Saving is disabled.\n";
			return 1;
		};
		const auto number=[](const std::string &text,std::uint64_t limit,std::uint64_t &value) {
			if (text.empty() || text.size()>10) return false;
			value=0;for (char ch:text) { if (ch<'0' || ch>'9') return false; value=value*10+static_cast<unsigned>(ch-'0'); }
			return value<=limit;
		};
		std::uint64_t species=0,record=0,seedValue=0;bool seedSeen=false,recordSeen=false;
		std::optional<mmodern::XeenCamera> start;bool waterEdge=false;
		if (argc<4 || !number(argv[2],255,species) || std::string(argv[3]).empty() || std::string(argv[3]).rfind("--",0)==0) return usage();
		for (int i=4;i<argc;i+=2) {
			if (std::string(argv[i])=="--water-edge" && !waterEdge && !start) { waterEdge=true;--i;continue; }
			if (i+1>=argc) return usage();
			const std::string option=argv[i],value=argv[i+1];
			if (option=="--record" && !recordSeen) { recordSeen=true;if (!number(value,255,record)) return usage(); }
			else if (option=="--combat-seed" && !seedSeen) { seedSeen=true;if (!number(value,std::numeric_limits<std::uint32_t>::max(),seedValue) || !seedValue) return usage(); }
			else if (option=="--start" && !start && !waterEdge) {
				const auto first=value.find(','),second=first==std::string::npos ? first : value.find(',',first+1);
				std::uint64_t x=0,y=0;mmodern::XeenDirection facing=mmodern::XeenDirection::North;
				if (second==std::string::npos || !number(value.substr(0,first),15,x) || !number(value.substr(first+1,second-first-1),15,y) ||
					!parseDirection(value.substr(second+1),facing)) return usage();
				start=mmodern::XeenCamera{23,static_cast<int>(x),static_cast<int>(y),facing};
			}
			else return usage();
		}
		mmodern::XeenMonsterFixture fixture{static_cast<unsigned>(species),{},start,waterEdge};
		if (recordSeen) fixture.record=static_cast<unsigned>(record);
		return application.monsterFixture(std::filesystem::u8path(argv[3]),fixture,
			seedSeen ? std::optional<std::uint32_t>{static_cast<std::uint32_t>(seedValue)} : std::nullopt);
	}
	for (int i=1;i<argc;++i) if (std::string(argv[i]) == "--combat-seed" || std::string(argv[i]) == "--journey-region") {
		const bool regional = argc >= 2 && std::string(argv[1]) == "--journey-region";
		std::optional<std::uint32_t> seed;
		std::optional<std::filesystem::path> save;
		int positional = argc;
		if (argc >= 5 && std::string(argv[argc-2]) == "--save-file") {
			const std::string target = argv[argc-1];
			if (target.empty() || target.rfind("--",0) == 0) {
				std::cerr << "Usage: --journey-region requires a nonempty save path\n"; return 1;
			}
			save = std::filesystem::u8path(target); positional -= 2;
		}
		bool valid = argc >= 3 && regional;
		int path = 2;
		if (valid && positional == 5 && std::string(argv[2]) == "--combat-seed") {
			const std::string text = argv[3];
			std::uint64_t value = 0;
			valid = !text.empty() && text.size() <= 10;
			for (char ch:text) {
				if (ch<'0' || ch>'9') { valid=false; break; }
				value=value*10+static_cast<unsigned>(ch-'0');
			}
			valid = valid && value && value <= std::numeric_limits<std::uint32_t>::max();
			seed=static_cast<std::uint32_t>(value); path=4;
		} else valid = valid && positional == 3;
		valid = valid && path<argc && std::string(argv[path]).size() && std::string(argv[path]).rfind("--",0)!=0;
		if (!valid) { std::cerr << "Usage: " << "--journey-region" << " [--combat-seed <nonzero-u32>] <game-directory> [--save-file <path>] [--ui-data <XEEN.DAT>]\n"; return 1; }
		return application.journeyRegion(std::filesystem::u8path(argv[path]),seed,save);
	}

	if (argc == 3 && std::string(argv[1]) == "--inspect-map")
		return application.inspectMap(argv[2]);
	if (argc == 4 && std::string(argv[1]) == "--inspect-map") {
		std::uint16_t mapId = 0;
		if (!parseMapId(argv[3], mapId)) {
			std::cerr << "Invalid map ID: " << argv[3] << '\n';
			return 1;
		}
		return application.inspectMap(argv[2], mapId);
	}
	if (argc == 3 && std::string(argv[1]) == "--inspect-party")
		return application.inspectParty(argv[2]);
	if (argc == 4 && std::string(argv[1]) == "--inspect-events") {
		std::uint16_t mapId = 0;
		if (!parseMapId(argv[3], mapId)) {
			std::cerr << "Invalid map ID: " << argv[3] << '\n';
			return 1;
		}
		return application.inspectEvents(argv[2], mapId);
	}
	if ((argc == 6 || argc == 7) &&
			std::string(argv[1]) == "--inspect-events") {
		std::uint16_t mapId = 0;
		std::uint8_t x = 0;
		std::uint8_t y = 0;
		if (!parseMapId(argv[3], mapId)) {
			std::cerr << "Invalid map ID: " << argv[3] << '\n';
			return 1;
		}
		if (!parseEventCoordinate(argv[4], x) ||
				!parseEventCoordinate(argv[5], y)) {
			std::cerr << "Invalid event coordinates: use values from 0 through 255.\n";
			return 1;
		}
		std::optional<mmodern::XeenDirection> direction;
		bool allOnly = false;
		if (argc == 7) {
			mmodern::XeenDirection parsed = mmodern::XeenDirection::North;
			if (std::string(argv[6]) == "all") {
				allOnly = true;
			} else if (parseDirection(argv[6], parsed)) {
				direction = parsed;
			} else {
				std::cerr << "Invalid event direction: use north, east, south, west or all.\n";
				return 1;
			}
		}
		return application.inspectEvents(argv[2], mapId, x, y,
			direction, allOnly);
	}
    if (argc >= 2 && std::string(argv[1]) == "--load-game") {
        if (argc != 4 || std::string(argv[2]).empty() || std::string(argv[3]).empty() || std::string(argv[2]).rfind("--", 0) == 0 || std::string(argv[3]).rfind("--", 0) == 0) {
            std::cerr << "Usage: --load-game <game-directory> <save-path>\n"; return 1;
        }
        return application.loadGame(std::filesystem::u8path(argv[2]), std::filesystem::u8path(argv[3]));
    }
    if (argc >= 2 && std::string(argv[1]) == "--render-map") {
        std::uint16_t mapId = 1; int x = 9, y = 6;
        auto direction = mmodern::XeenDirection::South;
        if ((argc != 3 && argc != 7) || std::string(argv[2]).rfind("--", 0) == 0 ||
            (argc == 7 && (!parseMapId(argv[3], mapId) || !parseCoordinate(argv[4], x) ||
                !parseCoordinate(argv[5], y) || !parseDirection(argv[6], direction)))) {
            std::cerr << "Usage: --render-map <game-directory> [<map> <x> <y> <north|east|south|west>]\n";
            return 1;
        }
        return application.renderMap(std::filesystem::u8path(argv[2]), mapId, x, y, direction);
    }
	if (argc != 2 || std::string(argv[1]).rfind("--", 0) == 0) {
		newGameUsage();
		std::cerr << "     " << argv[0] << " --monster-fixture <species> <game-directory> [--record <n>] [--start <x>,<y>,<facing> | --water-edge] [--combat-seed <nonzero-u32>]\n";
		std::cerr << "     " << argv[0] << " --inspect-map <game-directory>\n";
		std::cerr << "     " << argv[0] << " --inspect-map <game-directory> <map-id>\n";
		std::cerr << "     " << argv[0] << " --inspect-party <game-directory>\n";
		std::cerr << "     " << argv[0] << " --inspect-events <game-directory> <map-id>\n";
		std::cerr << "     " << argv[0] << " --inspect-events <game-directory> <map-id> <x> <y> [north|east|south|west|all]\n";
		std::cerr << "     " << argv[0] << " --render-map <game-directory>\n";
		std::cerr << "     " << argv[0] << " --render-map <game-directory> [<map-id> <x> <y> <north|east|south|west>]\n";
		std::cerr << "     " << argv[0] << " --journey-region [--combat-seed <nonzero-u32>] <game-directory> [--save-file <path>] [--ui-data <XEEN.DAT>]\n";
		std::cerr << "     " << argv[0] << " --load-game <game-directory> <save-path>\n";
		return 1;
	}

	return 1;
 } catch(const std::exception &e) {
  std::cerr<<"MMModern failed: "<<mmodern::xeenDiagnosticText(e.what())<<'\n';return 1;
 } catch(...) {
  std::cerr<<"MMModern failed: unknown exception\n";return 1;
 }
}

#ifdef __ANDROID__
// GameActivity's, called on the phone's interface thread. Here because the library
// exports only this file's symbols.
extern "C" JNIEXPORT void JNICALL Java_org_mmodern_game_GameActivity_cancelTouch(JNIEnv *,jclass,jint finger) {
 mmodern::SdlTouch::instance().cancel(finger);
}
extern "C" JNIEXPORT void JNICALL Java_org_mmodern_game_GameActivity_safeArea(JNIEnv *,jclass,jint left,jint top,jint right,jint bottom) {
 mmodern::SdlTouch::instance().safeArea(left,top,right,bottom);
}
namespace {
// Android discards standard output: copy it to the system log.
void copyOutputToLog() {
 static int ends[2];
 if(pipe(ends)!=0)return;
 setvbuf(stdout,nullptr,_IOLBF,0);setvbuf(stderr,nullptr,_IONBF,0);
 dup2(ends[1],STDOUT_FILENO);dup2(ends[1],STDERR_FILENO);
 std::thread([] {
  std::string line;char text[512];ssize_t count;
  while((count=read(ends[0],text,sizeof(text)))>0)for(ssize_t i=0;i<count;++i) {
   if(text[i]!='\n'){line+=text[i];continue;}
   __android_log_write(ANDROID_LOG_INFO,"MMModern",line.c_str());line.clear();
  }
 }).detach();
}
}
#endif

int main(int argc, char *argv[]) {
#ifdef __ANDROID__
 // M129: saves, settings, the log and the game files are in private storage.
 copyOutputToLog();
 const char *internal=SDL_AndroidGetInternalStoragePath();
 if(!internal){std::cerr<<"Application storage unavailable: "<<SDL_GetError()<<'\n';return 1;}
 setenv("HOME",internal,1);setenv("XDG_DATA_HOME",internal,1);
 SDL_SetHint(SDL_HINT_ORIENTATIONS,"LandscapeLeft LandscapeRight");
 // Only a debug build's activity passes arguments.
 std::vector<std::string> values(argv,argv+argc);
 if(values.empty())values.push_back("mmodern");
 const int result=runWithArguments(std::move(values));
 std::cout<<"MMModern ended with code "<<result<<std::endl;
 return result;
#endif
#ifdef _WIN32
 int count=0;
 wchar_t **wide=CommandLineToArgvW(GetCommandLineW(),&count);
 if(!wide)return 1;
 std::vector<std::string> arguments;
 for(int i=0;i<count;++i) {
  const int size=WideCharToMultiByte(CP_UTF8,0,wide[i],-1,nullptr,0,nullptr,nullptr);
  std::string text(size,'\0');
  WideCharToMultiByte(CP_UTF8,0,wide[i],-1,text.data(),size,nullptr,nullptr);
  text.pop_back();arguments.push_back(std::move(text));
 }
 LocalFree(wide);
 return runWithArguments(std::move(arguments));
#else
 return runWithArguments(std::vector<std::string>(argv,argv+argc));
#endif
}
