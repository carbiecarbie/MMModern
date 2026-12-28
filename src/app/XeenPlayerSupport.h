#pragma once
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>
namespace mmodern {
std::filesystem::path xeenPlayerDirectory();
std::filesystem::path xeenLogFile();
std::filesystem::path xeenMusicRoms();
std::string xeenPrivatePaths(std::string);
std::string xeenPrivatePaths(std::string,const std::filesystem::path &localAppData,const std::filesystem::path &profile);
std::optional<std::filesystem::path> xeenPlayerCfg(const std::optional<std::filesystem::path> &explicitCfg={});
void xeenWriteOwnedCfg(const std::filesystem::path &,const std::vector<std::uint8_t> &);
void xeenResetOwnedCfg(const std::filesystem::path &);
std::string xeenDiagnostics(const std::filesystem::path &,const std::optional<std::filesystem::path> &cfg={},const std::filesystem::path &ui={});
class XeenAudio;
void xeenCycleSound(XeenAudio &);
void xeenSoundFallback(unsigned id);
int xeenSoundSetupCommand(const std::vector<std::string> &);
class XeenRussianTranslation;
// M110: the translation settings.ini selects, or null for English; a refused
// translation leaves English and reports why.
std::shared_ptr<const XeenRussianTranslation> xeenPlayerTranslation(std::string *refusal = nullptr);
int xeenLanguageSetupCommand(const std::vector<std::string> &);
class XeenPlayerLog {
public:
 XeenPlayerLog();
 ~XeenPlayerLog();
private:
 struct Impl;std::unique_ptr<Impl> _impl;
};
}
