#pragma once
#include "games/xeen/PromusDriver.h"
#include <filesystem>
#include <string>

namespace mmodern {
// No emulator headers cross the C++17 boundary.
class XeenSc55 {
public:
 static constexpr unsigned rate=64000;
 static bool identify(const std::filesystem::path &directory={});
 explicit XeenSc55(const std::filesystem::path &directory={});
 ~XeenSc55();
 const std::string &notice() const;
 bool hasHeadroom(std::size_t bytes) const;
 void send(const PromusDriver::MidiWrite &);
 void prime();
 void render(std::int16_t *stereo,std::size_t frames);
private:
 struct Impl;
 std::unique_ptr<Impl> _impl;
};
}
