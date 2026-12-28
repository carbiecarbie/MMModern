#include "games/xeen/XeenSpeaker.h"
#include <algorithm>
#include <stdexcept>
namespace mmodern {
namespace {
unsigned reload(unsigned value){return value?value:65536;}
}
unsigned XeenSpeaker::word(std::size_t at) const {
 return data->at(at)+256u*data->at(at+1);
}
XeenSpeaker::XeenSpeaker(PromusDriver::Bytes resource):data(std::move(resource)) {
 if(!data || data->size()<0x14b5+2*tracks.size())throw std::runtime_error("Invalid ibmmus resource");
 for(unsigned i=0;i<tracks.size();++i) {
  const auto at=word(0x14b5+2*i);
  const auto kind=data->at(at-1);
  if(kind==2)tracks[i]=generate(at);
  else if(kind==3) {
   const auto size=word(at);
   if(size>2002)throw std::runtime_error("Speaker effect too long");
   for(unsigned j=0;j<size;++j)tracks[i].push_back(word(at+2+2*j));
  }else if(kind>3)throw std::runtime_error("Unknown speaker effect type");
 }
}
// Type 2 routines compute the same pairs that type 3 stores. Evaluate
// just their integer loops into a bounded table before playback. No native
// execution, addressable memory or I/O. Only the output words survive.
XeenSpeaker::Track XeenSpeaker::generate(std::size_t at) const {
 Track result;
 std::uint16_t ax=0,bx=0,cx=0,dx=0,si=0;
 int comparison=0;
 const auto next=[&](){return data->at(at++);};
 const auto immediate=[&](){const auto v=word(at);at+=2;return v;};
 const auto invalid=[](){throw std::runtime_error("Invalid ibmmus tone generator");};
 for(unsigned budget=0;budget<65536 && result.size()<=2002;++budget) {
  const auto op=next();
  switch(op) {
  case 0x51:case 0x52:case 0x53:case 0x56:case 0x59:case 0x5a:case 0x5b:case 0x5e:
  case 0x90:case 0x99:break; // Saved caller registers, padding, sign extension for division.
  case 0xb8:ax=immediate();break;
  case 0xb9:cx=immediate();break;
  case 0xba:dx=immediate();break;
  case 0xbb:bx=immediate();break;
  case 0xbe:si=immediate();break;
  case 0x8b:
   switch(next()) {
   case 0xc6:ax=si;break;
   case 0xc1:ax=cx;break;
   case 0xc2:ax=dx;break;
   case 0xd6:dx=si;break;
   default:invalid();
   }break;
  case 0xab:result.push_back(ax);break;
  case 0x05:ax+=immediate();break;
  case 0x03:{const auto r=next();if(r==0xf0)si+=ax;else if(r==0xc2)ax+=dx;else invalid();break;}
  case 0x2b:if(next()!=0xd0)invalid();dx-=ax;break;
  case 0x33:{const auto r=next();if(r==0xc0)ax=0;else if(r==0xc9)cx=0;else if(r==0xf6)si=0;else invalid();break;}
  case 0x0b:if(next()!=0xf6)invalid();comparison=std::int16_t(si);break;
  case 0xd1:if(next()!=0xe8)invalid();ax>>=1;break;
  case 0xf7:
   switch(next()) {
   case 0xfb:if(!bx)invalid();ax=std::int16_t(ax)/std::int16_t(bx);break;
   case 0xea:ax=unsigned(ax)*dx;break;
   case 0xd8:ax=-ax;break;
   default:invalid();
   }break;
  case 0x41:++cx;break;
  case 0x46:++si;break;
  case 0x4e:--si;break;
  case 0x81:case 0x83:{
   const auto r=next();
   const int n=op==0x83?std::int8_t(next()):std::int16_t(immediate());
   switch(r) {
   case 0xfe:comparison=std::int16_t(si)-n;break;
   case 0xf9:comparison=std::int16_t(cx)-n;break;
   case 0xee:si-=n;break;
   case 0xe9:cx-=n;break;
   case 0xc6:si+=n;break;
   case 0xc1:cx+=n;break;
   default:invalid();
   }break;
  }
  case 0xeb:case 0x7c:case 0x7d:case 0x7e:case 0x7f:{
   const int delta=std::int8_t(next());
   if(op==0xeb || (op==0x7c && comparison<0) || (op==0x7d && comparison>=0) ||
      (op==0x7e && comparison<=0) || (op==0x7f && comparison>0))at+=delta;
   break;
  }
  case 0xc3:if(result.size()%2 || result.size()<2 || result[result.size()-2])invalid();return result;
  default:invalid();
  }
 }
 throw std::runtime_error("Speaker tone generator exceeded its bound");
}
void XeenSpeaker::reset(){type=255;period=0;interval=16390;until=phase=0;last=filtered=0;}
void XeenSpeaker::effect(unsigned value) {
 if(value>=tracks.size() || word(15)==2 || (playing() && value>=7 && value<=10))return;
 id=value;cursor=start=word(0x14b5+2*id);type=data->at(cursor-1);
 pulse=type<2;period=phase=remaining=0;
 if(pulse){looping=false;step=widthStep=0;segment();}
 else {interval=1193;pattern=0xffff;cursor=0;}
 until=interval;
}
void XeenSpeaker::segment() {
 // 0x135b. FFFE counts complete passes, FFFF stops new pulses.
 auto divisor=word(cursor);cursor+=2;
 if(divisor==0xfffe) {
  if(!looping){looping=true;repeat=reload(word(cursor));}
  if(--repeat){cursor=start;divisor=word(cursor);cursor+=2;}
  else divisor=0xffff;
 }
 if(divisor==0xffff){interval=16390;type=255;return;}
 interval=reload(divisor);width=data->at(cursor++);
 if(!type){step=word(cursor);cursor+=2;widthStep=data->at(cursor++);}
 remaining=reload(word(cursor));cursor+=2;
}
void XeenSpeaker::setTone(unsigned divisor) {
 period=divisor;
 if(!period || phase>=period)phase=0;
}
void XeenSpeaker::interrupt() {
 if(pulse) {
  width=(width+widthStep)&255;period=width;phase=0;
  interval=reload((interval+step)&65535);
  if(!--remaining)segment();
 }else if(remaining) {
  --remaining;
  if(pattern==0xffff)return;
  const auto delta=word(pattern+2*(remaining&15));
  if(delta==0x8001)setTone(0);
  else setTone(reload(delta==0x8000?base/2:(base+delta)&65535));
 }else {
  const auto &track=tracks[id];
  base=track.at(cursor++);
  if(base==0xffff){cursor=0;return;}
  if(!base){type=255;interval=16390;setTone(0);return;}
  remaining=track.at(cursor++);
  if(base==2){pattern=remaining==0xffff?0xffff:word(0xff6+remaining*2);remaining=0;return;}
  setTone(base==1?0:base);
 }
}
std::int16_t XeenSpeaker::sample() {
 // Integrate the gate over a native sample, then remove the DC component.
 constexpr unsigned rate=PromusDriver::rate;
 static_assert(PromusDriver::pit/rate<32);
 // Fractional PIT phase is independent of effect starts.
 const unsigned total=fraction+PromusDriver::pit;
 fraction=total%rate;
 const unsigned cycles=total/rate;
 int sum=0;
 for(unsigned i=0;i<cycles;++i) {
  if(period) {
   if(pulse){--period;sum-=1;}
   else {sum+=phase<(period+1)/2?1:-1;if(++phase==period)phase=0;}
  }
  if(playing() && !--until){interrupt();until=interval;}
 }
 const int level=sum*12000/int(cycles);
 filtered=level-last+filtered*63/64;last=level;
 return std::int16_t(std::clamp(filtered,-32768,32767));
}
}
