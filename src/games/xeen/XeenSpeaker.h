#pragma once
#include "games/xeen/PromusDriver.h"
namespace mmodern {
// INTRO ibmmus. PIT channel 0 schedules effects only, channel 2 drives
// the speaker. Neither interrupt changes the game's presentation clock.
class XeenSpeaker {
public:
 explicit XeenSpeaker(PromusDriver::Bytes resource);
 void effect(unsigned id);
 void reset();
 std::int16_t sample();
 bool playing() const {return type!=255;}
 unsigned timer() const {return interval;}
 unsigned tone() const {return period;}
private:
 using Track=std::vector<std::uint16_t>;
 std::array<Track,71> tracks;
 PromusDriver::Bytes data;
 std::size_t cursor=0,start=0;
 unsigned type=255,id=0,interval=16390,until=0,phase=0;
 unsigned fraction=0,period=0,remaining=0,repeat=0,pattern=0xffff,base=0;
 unsigned width=0,widthStep=0,step=0;
 bool looping=false,pulse=false;
 int last=0,filtered=0;
 unsigned word(std::size_t at) const;
 Track generate(std::size_t at) const;
 void segment();
 void interrupt();
 void setTone(unsigned divisor);
};
}
