#pragma once
#include "games/xeen/PromusDriver.h"
#include <filesystem>
#include <fstream>
#include <stdexcept>
namespace xeen_capture {
using mmodern::PromusDriver;
using Bytes=std::vector<std::uint8_t>;
struct Captured {std::uint64_t ms;Bytes bytes;};
static std::uint32_t be32(const Bytes &b,std::size_t at) {
 if(at>b.size() || b.size()-at<4)throw std::runtime_error("Truncated MIDI header");
 return unsigned(b[at])<<24|unsigned(b[at+1])<<16|unsigned(b[at+2])<<8|b[at+3];
}
static unsigned vlq(const Bytes &b,std::size_t &at) {
 unsigned result=0;
 for(unsigned i=0;i<4;++i){if(at>=b.size())throw std::runtime_error("Truncated MIDI quantity");const auto c=b[at++];result=(result<<7)|(c&127);if(!(c&128))return result;}
 throw std::runtime_error("Invalid MIDI quantity");
}
static std::vector<Captured> midi(const std::filesystem::path &path) {
 std::ifstream in(path,std::ios::binary);Bytes b((std::istreambuf_iterator<char>(in)),{});
 if(b.size()<22 || std::string(b.begin(),b.begin()+4)!="MThd" || be32(b,4)!=6 || b[8] || b[9] || b[10] || b[11]!=1 || b[12]!=1 || b[13]!=0xf4 ||
    std::string(b.begin()+14,b.begin()+18)!="MTrk" || be32(b,18)!=b.size()-22)throw std::runtime_error("Invalid DOSBox MIDI capture");
 std::size_t at=22;std::uint64_t ms=0;unsigned running=0;std::vector<Captured> out;
 while(at<b.size()) {
  ms+=vlq(b,at);if(at>=b.size())throw std::runtime_error("Truncated MIDI event");
  unsigned status=b[at];if(status&128){++at;if(status<0xf0)running=status;}else status=running;
  if(status==0xff){if(at>=b.size())throw std::runtime_error("Truncated MIDI meta event");++at;const auto n=vlq(b,at);if(n>b.size()-at)throw std::runtime_error("Truncated MIDI meta data");at+=n;continue;}
  if(status==0xf0 || status==0xf7){const auto n=vlq(b,at);if(n>b.size()-at)throw std::runtime_error("Truncated MIDI SysEx");Bytes e{std::uint8_t(status)};e.insert(e.end(),b.begin()+at,b.begin()+at+n);at+=n;out.push_back({ms,std::move(e)});continue;}
  if(status<0x80 || status>=0xf0)throw std::runtime_error("Unsupported MIDI status");
  const unsigned n=(status&0xe0)==0xc0?1:2;if(n>b.size()-at)throw std::runtime_error("Truncated MIDI channel event");
  Bytes e{std::uint8_t(status)};e.insert(e.end(),b.begin()+at,b.begin()+at+n);at+=n;out.push_back({ms,std::move(e)});
 }
 return out;
}
static Bytes message(const PromusDriver::MidiWrite &m){return Bytes(m.bytes.begin(),m.bytes.begin()+m.size);}
}
