#ifndef MMODERN_XEEN_AUDIO_H
#define MMODERN_XEEN_AUDIO_H
#include "games/xeen/PromusDriver.h"
#include "games/xeen/XeenSoundOptions.h"
#include "core/GameInstallation.h"
#include "games/xeen/XeenMapIdentity.h"
#include "formats/xeen/XeenCdAudio.h"
#include "formats/xeen/XeenAudioConfig.h"
#include "formats/xeen/XeenSpriteDrawOptions.h"
#include <string>
#include <optional>
#include <array>
namespace mmodern {
class XeenAssetSource;class XeenFmSource;struct XeenMapGeometry;
struct XeenVocSample;
// Program state, independent of every session and save snapshot.
class XeenAudio {
public:
 using CdDecoder=std::function<std::vector<std::int16_t>(const XeenCdRequest &)>;
 using Loader=std::function<std::vector<std::uint8_t>(const std::string &,XeenSceneArchive)>;
 XeenAudio(unsigned deviceId,PromusDriver::Bytes driver,Loader,std::vector<std::uint8_t> module,
  std::uint64_t start,bool device=true,PromusDriver::Sink trace={},std::shared_ptr<XeenFmSource> output={},CdDecoder decoder=decodeXeenCdCue);
 XeenAudio(XeenAudioConfig,PromusDriver::Bytes driver,Loader,std::vector<std::uint8_t> module,
  std::uint64_t start,bool device=true,PromusDriver::Sink trace={},std::shared_ptr<XeenFmSource> output={},CdDecoder decoder=decodeXeenCdCue,std::filesystem::path romDirectory={});
 ~XeenAudio();
 static std::shared_ptr<XeenAudio> installed(const GameInstallation &,XeenAssetSource &,std::uint64_t now,bool device=true,std::filesystem::path romDirectory={});
 unsigned deviceId() const;
 unsigned selectedDevice() const;
 unsigned cycleDevice();
 // False if this choice cannot override the installed device.
 bool selectDevice(unsigned);
 void onDeviceFailure(std::function<void(unsigned)>);

 unsigned digitalDeviceId() const;
 bool hasDmaDigital() const;
 unsigned digitalDma() const;
 bool entranceCaptions(bool efx) const;
 bool unavailableExeDigital() const;
 bool outputActive() const;
 std::string darksideMapSong(unsigned ordinal) const;
 std::string mapSong(const XeenMapGeometry &) const;
 std::string locationSong(unsigned action, XeenSide side=XeenSide::Clouds) const;
 void requestSong(std::string,XeenSceneArchive,unsigned fade,std::uint64_t now);
 // EXE presentation commands; a fade does not queue or reload a song.
 void fadeSong(unsigned command,std::uint64_t now);
 // EXE song command 0xffe0 (0x11c48): true while a promus fade remains.
 bool songFading(std::uint64_t now);
 void mixer(unsigned level,std::uint64_t now);
 // Card mixer, docs/rules/audio.md. A fresh process starts at the SB16 reset
 // levels and runs one program start with the installed XEEN.CFG +0x14 flag.
 void processMixer(bool initFlag);
 // EXE or DAT start: its music driver init rewrites the mixer from that flag.
 void startProgram(std::uint64_t now);
 bool startProgram(std::uint64_t now,XeenAudioProgram);
 // Construction initializes the first program's driver. A developer entry
 // that runs gameplay without startProgram marks that init as used here.
 void constructionStartedProgram();
 std::array<float,6> mixerGains() const;
 using DigitalSample=std::shared_ptr<const XeenVocSample>;
 struct RetainedDigital {std::string name;XeenSceneArchive archive;DigitalSample sample;};
 RetainedDigital retainDigital(const std::string &,XeenSceneArchive);
 std::uint64_t digitalDuration(const std::string &,XeenSceneArchive);
 void startDigital(const RetainedDigital &,std::uint64_t now);
 void requestMap(const XeenMapGeometry &,std::uint64_t now);
 // World load has already selected any random song. Audio is only a consumer.
 void requestMap(XeenMapIdentity,const XeenMapGeometry &,std::optional<std::uint8_t>,std::uint64_t now,unsigned fade=207);
 void requestLocation(unsigned action,std::uint64_t now, XeenSide side=XeenSide::Clouds);
 void requestInn(std::uint64_t now, XeenSide side=XeenSide::Clouds);
 void enterTitle(std::uint64_t now);
 void leaveTitle(std::uint64_t now);
 bool titleTeardownReady(std::uint64_t now);
 void effect(unsigned,std::uint64_t now);
 // Observe admitted requests after the Efx gate; never drives gameplay.
 using EffectSink=std::function<void(unsigned)>;
 void effectSink(EffectSink);
 void weaponEffect(unsigned weapon,std::uint64_t now);
 void missEffect(std::uint64_t now);
 void eventVoice(unsigned index,std::uint64_t now);
 // prosnd wrapper: replacement, no queue. Efx off masks all three commands
 // without stopping a voice already playing. PCM is decoded before publication.
 void startDigital(const std::string &,XeenSceneArchive,std::uint64_t now);
 void stopDigital(std::uint64_t now);
 bool digitalBusy(std::uint64_t now) const;
 std::optional<std::uint64_t> digitalDeadline(std::uint64_t now) const;
 using DigitalSink=std::function<void(const std::string &,XeenSceneArchive)>;
 void digitalSink(DigitalSink);
 void cdTracks(std::vector<XeenCdExtent>);
 void selectCdDisc(unsigned,std::uint64_t now);
 void retainCdCue(XeenEventCdSpeech);
 std::optional<XeenEventCdSpeech> retainedCdCue() const;
 // False means known unavailable media; accepted requests decode on a worker.
 // Later decode failures are reported once by takeCdNotice, without changing timing.
 bool startCd(std::uint64_t now);
 void stopCd(std::uint64_t now);
 bool cdBusy(std::uint64_t now) const;
 std::optional<std::uint64_t> cdDeadline(std::uint64_t now) const;
 std::string takeCdNotice();
 // Called with the callback stopped, automatically on open/reopen. Keeps source
 // state, discarding the converter's small queued tail. False keeps silence.
 bool prepareRender(int deviceRate);
 // Single consumer: device callback, or a prepared device-free renderer. Never
 // call concurrently with the device. Logical busy never consults this path.
 void render(std::int16_t *stereo,std::size_t frames,int deviceRate);
 void observeOptions(XeenSoundOptions);
 XeenSoundOptions soundOptions() const;
 void toggleMusic(bool on,std::uint64_t now);
 void advance(std::uint64_t now);
 // At a session/title clock-source handoff, retain elapsed driver time and
 // fractional phase while accepting the next source's independent epoch.
 void rebaseClock(std::uint64_t sourceNow) noexcept;
 std::optional<std::uint64_t> deadline() const;
 const std::string &currentName() const;
 const std::string &loadedName() const;
 std::uint64_t ticks() const;
 // Presentation-clock position, never taken from the device.
 std::uint64_t samples() const;
 bool pending() const;
private:
 friend struct XeenCdAudioTestAccess;
 friend struct XeenAudioTestAccess;
 void latchDigitalFailureForTest();
 static std::vector<std::uint8_t> readProgramResource(const std::filesystem::path &,const std::string &,XeenSceneArchive,const Loader &);
 bool cdDecodePending() const;
 struct Impl;std::unique_ptr<Impl> _impl;
};
}
#endif
