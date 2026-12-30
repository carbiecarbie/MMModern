#include "app/XeenCutsceneFlow.h"
#include "app/XeenEnhancedControls.h"
#include "app/XeenAudio.h"
#include "formats/xeen/XeenAssetSource.h"
#include "formats/xeen/XeenCompressedFrame.h"
#include "games/xeen/XeenDialogView.h"
#include "games/xeen/XeenTextRenderer.h"
#include <algorithm>
#include <stdexcept>
namespace mmodern {
XeenCutsceneFlow::Services XeenCutsceneFlow::original(XeenAssetSource &assets,const XeenFontFormat &font,XeenAudio &audio,PresentationClock::Source clock,bool digital,XeenSceneArchive archive) {
 auto retained=std::make_shared<std::map<std::string,XeenAudio::RetainedDigital>>();
 auto selected=std::make_shared<XeenSceneArchive>(archive);
 Services s;s.clock=std::move(clock);s.font=&font;
 s.archive=[selected](auto value){*selected=value;};
 s.read=[&assets,selected](const auto &name){return assets.readArchiveResource(name,*selected);};
 s.prepare=[&assets,selected](const auto &name){
  try{assets.spriteFrameCount(name,*selected);}
  catch(const std::exception &e){throw std::runtime_error("Cutscene sprite "+name+": "+e.what());}
 };
 s.draw=[&assets,selected](auto &frame,const auto &sprite){assets.drawDialogSprite(frame,sprite.resource.c_str(),sprite.frame,sprite.x,sprite.y,*selected,sprite.scale,sprite.flags);};
 s.audio=[&audio,retained,digital,selected](const auto &a,auto now) {
  using A=XeenCutscene::Audio;
  switch(a.kind) {
   case A::Song:audio.requestSong(a.song(audio.deviceId()),*selected,0,now);audio.advance(now);break;
   case A::FadeSong:audio.fadeSong(a.value,now);break;
   case A::Fm:audio.effect(a.value,now);break;
   case A::RetainDigital:if(digital)(*retained)[a.resource]=audio.retainDigital(a.resource,*selected);break;
   case A::Digital:if(digital)audio.startDigital(retained->at(a.resource),now);break;
   case A::StopDigital:audio.stopDigital(now);retained->clear();break;
   case A::Mixer:audio.mixer(a.value,now);break;
  }
 };
 s.digitalBusy=[&audio,digital](auto now){return digital && audio.digitalBusy(now);};
 s.songFading=[&audio](auto now){return audio.songFading(now);};
 s.digitalDeadline=[&audio,digital](auto now){return digital?audio.digitalDeadline(now):std::nullopt;};return s;
}
XeenCutsceneFlow::XeenCutsceneFlow(XeenCutscene scene,Services services):_scene(std::move(scene)),_services(std::move(services)) {
 if(_scene.segments.empty() || !_services.clock || !_services.read || !_services.draw || !_services.audio || !_services.digitalBusy)
  throw std::invalid_argument("Missing cutscene presentation providers");
 if(_services.initial){_canvas=*_services.initial;_palette=_canvas.palette;}
 begin();publish();
}
XeenCutscene::Context XeenCutsceneFlow::context(std::uint64_t now) const {
 const auto tick=PresentationClock::tick(now);
 const bool song=_segment<_scene.segments.size() && _scene.segments[_segment].songFadeWait && _services.songFading && _services.songFading(now);
 return {_iteration,tick,tick-_reset,_services.digitalBusy(now),song};
}
void XeenCutsceneFlow::trace(const char *event) {
 if(_services.trace){const auto now=_services.clock();_services.trace({event,_segment<_scene.segments.size()?segmentName():"",_iteration,now,PresentationClock::tick(now),_reset});}
}
void XeenCutsceneFlow::execute(const XeenCutscene::Frame &operations,bool deferAudio) {
 using C=XeenCutscene;
 for(const auto &op:operations)std::visit([&](const auto &value) {
  using T=std::decay_t<decltype(value)>;
  if constexpr(std::is_same_v<T,C::Raw>) {
   auto b=_services.read(value.resource);if(b.size()!=64000)throw std::runtime_error("Invalid cutscene RAW: "+value.resource);_canvas.pixels=std::move(b);
  }else if constexpr(std::is_same_v<T,C::PrepareCompressed>) {
   if(!_compressed.count(value.resource))_compressed[value.resource]=_services.read(value.resource);
  }else if constexpr(std::is_same_v<T,C::Compressed>) {
   if(!_compressed.count(value.resource))_compressed[value.resource]=_services.read(value.resource);
   _canvas.pixels=decodeXeenCompressedFrame(_compressed.at(value.resource));
  }else if constexpr(std::is_same_v<T,C::Palette>) {
   auto b=_services.read(value.resource);if(b.size()!=768 || std::any_of(b.begin(),b.end(),[](auto c){return c>63;}))throw std::runtime_error("Invalid cutscene palette: "+value.resource);
   for(unsigned i=0;i<768;++i)_palette[i]=b[i]<<2;
  }else if constexpr(std::is_same_v<T,C::Restore>)_canvas.pixels=_slots.at(value.slot).pixels;
  else if constexpr(std::is_same_v<T,C::Store>)_slots[value.slot]=_canvas;
  else if constexpr(std::is_same_v<T,C::Sprite>) {
   if(value.bottom>200 || value.top>value.bottom)throw std::invalid_argument("Cutscene sprite clipping boundary");
   const auto first=_canvas.pixels.begin()+320*value.bottom;
   std::vector<std::uint8_t> clipped(first,_canvas.pixels.end()),above(_canvas.pixels.begin(),_canvas.pixels.begin()+320*value.top);
   _services.draw(_canvas,value);
   std::copy(clipped.begin(),clipped.end(),_canvas.pixels.begin()+320*value.bottom);
   std::copy(above.begin(),above.end(),_canvas.pixels.begin());
  }
  else if constexpr(std::is_same_v<T,C::Prepare>) {if(_services.prepare)_services.prepare(value.resource);}
  else if constexpr(std::is_same_v<T,C::Load>) {(void)_services.read(value.resource);}
  else if constexpr(std::is_same_v<T,C::Archive>) {if(_services.archive)_services.archive(value.selection);}
  else if constexpr(std::is_same_v<T,C::Merge>) {
   if(value.offset>200)throw std::invalid_argument("Cutscene page merge offset");
   const auto &first=_slots.at(value.first).pixels,&second=_slots.at(value.second).pixels;
   const auto tail=(200-value.offset)*320;
   std::copy_n(first.begin()+value.offset*320,tail,_canvas.pixels.begin());
   std::copy_n(second.begin(),value.offset*320,_canvas.pixels.begin()+tail);
  }else if constexpr(std::is_same_v<T,C::HorizontalMerge> || std::is_same_v<T,C::Rotate>) {
   unsigned offset;const std::vector<std::uint8_t> *a,*b;
   if constexpr(std::is_same_v<T,C::Rotate>) {offset=value.columns%320;a=b=&_slots.at(value.slot).pixels;}
   else {offset=value.offset;if(offset>320)throw std::invalid_argument("Cutscene horizontal merge offset");a=&_slots.at(value.first).pixels;b=&_slots.at(value.second).pixels;}
   for(unsigned y=0;y<200;++y) {
    std::copy_n(a->begin()+y*320+offset,320-offset,_canvas.pixels.begin()+y*320);
    std::copy_n(b->begin()+y*320,offset,_canvas.pixels.begin()+y*320+320-offset);
   }
  }else if constexpr(std::is_same_v<T,C::Scroll>) {
   _canvas=drawXeenScroll(_slots.at("scroll-base"),value.index,[&](auto &f,const char *name,unsigned frame,int x,int y){
    _services.draw(f,{name,frame,x,y,0,value.index>14 && name[0]=='h'?0x800u:0u});
   });
  }else if constexpr(std::is_same_v<T,C::Text>) {
   if(!_services.font)throw std::logic_error("Cutscene text needs a font");
   XeenTextRenderOptions o;o.bounds={value.left,value.top,value.right,value.bottom};o.originalControls=true;o.startupColors=true;o.x=value.x;o.y=value.y;o.alignment=_textAlignment;
   auto rendered=XeenTextRenderer(*_services.font).render(_canvas,value.value,o);
   if(rendered.pages.size()!=1 || !rendered.diagnostics.empty())throw std::runtime_error("Cutscene text layout: "+(rendered.diagnostics.empty()?std::string("multiple pages"):rendered.diagnostics.front()));
   _textAlignment=rendered.writeAlignment;
   _canvas=std::move(rendered.pages.front());
  }else if constexpr(std::is_same_v<T,C::Level>)_level=value.value;
  else if constexpr(std::is_same_v<T,C::Audio>) {
   if(deferAudio)_after.push_back(value);else _services.audio(value,_services.clock());
  }
 },op);
}
void XeenCutsceneFlow::publish() {
 _frame=_canvas;_frame.palette=_palette;_frame.scaleVgaPalette(_level);
 _frame._presentation.reset();_frame._presentation=std::make_shared<const IndexedFrame>(_frame);
 _acquired=false;_publicationReady=true;_prepared=false;
}
void XeenCutsceneFlow::begin() {
 // Empty composers are deliberately omitted content (no-digital later slots).
 while(_segment<_scene.segments.size() && !_scene.segments[_segment].compose)++_segment;
 if(_segment==_scene.segments.size()){_done=true;return;}
 const auto &s=_scene.segments[_segment];_iteration=0;_terminal=false;_fade=false;_fadePending=false;_afterSent=false;_after.clear();
 _acknowledged=false;
 if(s.input==XeenCutscene::Segment::Input::Keyboard &&
    (!_segment || !s.keyboardGroup || _scene.segments[_segment-1].keyboardGroup!=s.keyboardGroup))_keys.clear();
 _input.reset();
 if(s.reset!=XeenCutscene::Segment::Reset::Previous)_reset=PresentationClock::tick(_services.clock());
 if(s.entering)s.entering(context(_services.clock()));
 execute(s.enter);
 if(!s.resetBeforeEnter && s.reset!=XeenCutscene::Segment::Reset::Previous)_reset=PresentationClock::tick(_services.clock());
 trace("entry reset");compose();
}
void XeenCutsceneFlow::compose() {
 const auto &s=_scene.segments[_segment];const auto now=_services.clock();
 if(s.reset==XeenCutscene::Segment::Reset::BeforeCompose)_reset=PresentationClock::tick(now);
 trace("compose");auto c=context(now);_after.clear();_afterSent=false;
 _holdUpdateTick=c.tick;_holdPublication=false;_held=false;
 execute(s.compose(c),!s.audioBeforeFlip);
 _holdTicks=s.threshold?s.threshold(c):s.ticks;
 if(_iteration==0 && s.fadeAfterFirst)_level=0;
 _deadline=PresentationClock::retraceAfter(_services.clock());
 if(s.holdBeforeFlip)_deadline=PresentationClock::retraceAfter(std::max(_services.clock(),PresentationClock::boundary(_reset+_holdTicks)));
 _acquired=false;_polled=false;_publicationReady=false;_prepared=false;
}
void XeenCutsceneFlow::presented(const IndexedFrame::Presentation &p) {
 if(!acceptsFrame(p))throw std::logic_error("Stale cutscene presentation");
 if(!_publicationReady)return; // A redraw of the previous upload cannot acquire prepared content.
 if(_acquired)return;_acquired=true;_shown=_segment;trace("flip");
 const auto &s=_scene.segments[_segment];const auto now=_services.clock();
 // M129: a fade level is due one retrace after the previous one was, not after a
 // slower screen showed it, so the fade loses no more time than that screen makes
 // it. After an interruption the pace starts again instead of catching up.
 const auto due=now-_flipped>50000000?now:std::min(_deadline,now);_flipped=now;
 if(_holdPublication){_holdPublication=false;return;}
 if(_fade) {
  if(_fadeLevel==128)_fade=false;
  _deadline=PresentationClock::retraceAfter(due);return;
 }
 if(s.reset==XeenCutscene::Segment::Reset::AfterFlip){_reset=PresentationClock::tick(now);trace("flip reset");}
 if(!_terminal && s.published)s.published(context(now));
 if(!_terminal && _iteration==0 && s.fadeAfterFirst) {
  _fade=s.input==XeenCutscene::Segment::Input::Scroll;_fadePending=!_fade;
  _fadeLevel=0;_deadline=PresentationClock::retraceAfter(now);
 }
 // M129: a palette fade that waits for nothing but the retrace has its next level
 // ready at once. Left to update(), the window drew the old one again meanwhile and
 // each level lasted two refreshes of the screen: 33 ms at 60 Hz instead of 14.
 // No level is left out.
 using C=XeenCutscene::Segment;
 if((s.input==C::Input::Unpolled || s.input==C::Input::Ignore) && s.reset==C::Reset::Entry && !s.ticks && !s.threshold && !s.finished && !s.totalTicks && !s.untilDigitalIdle &&
    !s.afterHold && !s.fadeAfterFirst && !_terminal && _after.empty() && _iteration+1<s.frames) {
  ++_iteration;compose();_prepared=true;_deadline=PresentationClock::retraceAfter(due);
 }
}
InputContext XeenCutsceneFlow::inputContext(const IndexedFrame::Presentation &p) const {
 InputContext c;c.contextId=1;c.acceptsQueuedInput=true;c.readyForAction=acceptsInput(p) && !_done;c.hideCursor=true;
 if(!_done && _scene.segments[_segment].input==XeenCutscene::Segment::Input::Keyboard) {
  const auto group=_scene.segments[_segment].keyboardGroup;
  c.contextId=group?group:_segment+2;c.acceptsQueuedInput=false;
 }
 auto d=std::make_shared<DialogInput>();d->anyKey=true;d->retainKey=true;c.dialog=std::move(d);return c;
}
bool XeenCutsceneFlow::controlQuitReady() const {
 if(_done || _closed || !(_acquired || _prepared) || _fade)return false;
 const auto &s=_scene.segments[_segment];using I=XeenCutscene::Segment::Input;
 if(s.input==I::Unpolled)return false;
 if(s.continuousKeyPoll)return true;
 if(s.input==I::Keyboard)return context(_services.clock()).elapsed>=_holdTicks;
 return !_polled;
}
std::optional<IndexedFrame> XeenCutsceneFlow::handle(const PlayerAction &action,const IndexedFrame::Presentation &p) {
 if(!acceptsInput(p) || _done)return {};
 if(_scene.segments[_segment].input==XeenCutscene::Segment::Input::Ignore)return {};
 if(auto k=std::get_if<DialogKeyAction>(&action))_keys.push_back(k->key);
 else if(std::holds_alternative<CancelInteractionAction>(action))_keys.push_back(27);
 return {};
}
std::shared_ptr<const EnhancedControls> XeenCutsceneFlow::enhancedControls() const {
 static const std::shared_ptr<const EnhancedControls> escape=xeenClickControls(InputKey::Escape),any=xeenClickControls(InputKey::Enter);
 if(_done || _closed)return {};
 // A click answers what is on screen, never the page still to be shown.
 const auto input=_scene.segments[_segment].input;
 if(_shown!=_segment && (input!=XeenCutscene::Segment::Input::Escape || _scene.segments[_shown].input!=input))return {};
 switch(input) {
 case XeenCutscene::Segment::Input::Escape:return _segment<_scene.closing?escape:nullptr;
 case XeenCutscene::Segment::Input::Keyboard:case XeenCutscene::Segment::Input::BoundaryHold:return any;
 case XeenCutscene::Segment::Input::Scroll:return _terminal?nullptr:any;
 default:return {};
 }
}
bool XeenCutsceneFlow::poll() {
 using I=XeenCutscene::Segment::Input;const auto &s=_scene.segments[_segment];
 if(_keys.empty() || s.input==I::Ignore || s.input==I::Unpolled)return false;
 const auto key=_keys.front();_keys.pop_front();
 if(s.input==I::Keyboard || s.input==I::BoundaryHold){_acknowledged=key!=0;return false;}
 if(s.input==I::Scroll && !_terminal) {
  execute(s.terminal);_terminal=true;_after.clear();_acquired=false;_publicationReady=false;_input.reset();_deadline=PresentationClock::retraceAfter(_services.clock());return true;
 }
 if(s.input==I::Escape && key==27 && _segment<_scene.closing) {
  trace("escape");_segment=_scene.closing;begin();return true;
 }return false;
}
void XeenCutsceneFlow::next() {
 if(++_segment==_scene.segments.size()){_done=true;_keys.clear();_input.reset();trace("done");return;}
 while(_segment<_scene.closing && !_scene.segments[_segment].compose)++_segment;
 if(_segment==_scene.closing)execute(_scene.completion);
 begin();
}
std::optional<IndexedFrame> XeenCutsceneFlow::update() {
 if(_done || _closed)return {};
 const auto now=_services.clock();
 if(_fade) {
  if(!_acquired || now<_deadline)return {};
  _fadeLevel=std::min(128u,_fadeLevel+_scene.segments[_segment].fadeAfterFirst);_level=_fadeLevel;
  publish();return _frame;
 }
 if(!_acquired) {
  if(_publicationReady)return {}; // An upload must be acquired before further work.
  if(now<_deadline)return {};
  publish();return _frame;
 }
 const auto &s=_scene.segments[_segment];
 auto c=context(now);
 const bool waiting=!s.holdBeforeFlip && c.elapsed<_holdTicks && (!s.untilDigitalIdle || c.digitalBusy) && !(s.input==XeenCutscene::Segment::Input::BoundaryHold && _acknowledged);
 if((!_polled || s.input==XeenCutscene::Segment::Input::Keyboard || s.input==XeenCutscene::Segment::Input::BoundaryHold) && (!s.pollAfterHold || !waiting)) {
  _polled=true;if(poll())return {}; // Scroll endpoint/closing publishes on its next retrace.
 }
 if(_fadePending && (s.firstFadeOrder==XeenCutscene::Segment::FirstFadeOrder::AfterPublish || !waiting)){_fadePending=false;_fade=true;_deadline=PresentationClock::retraceAfter(now);return {};}
 if(!_afterSent){for(const auto &a:_after)_services.audio(a,now);_afterSent=true;}
 c=context(now);
 if(s.input==XeenCutscene::Segment::Input::Keyboard && !_acknowledged && s.frames)return {};
 if(waiting && s.duringHold && s.holdInterval && c.tick-_holdUpdateTick>=s.holdInterval) {
  _holdUpdateTick=c.tick;execute(s.duringHold(c));_holdPublication=true;
  _acquired=false;_publicationReady=false;_deadline=PresentationClock::retraceAfter(now);return {};
 }
 if(waiting && !(s.input==XeenCutscene::Segment::Input::BoundaryHold && _acknowledged))return {};
 if(!_held){_held=true;if(s.afterHold)execute(s.afterHold(c));}
 const bool ended=_terminal || (s.input==XeenCutscene::Segment::Input::Keyboard && _acknowledged) || (s.frames && _iteration+1>=s.frames) || (s.totalTicks && c.elapsed>=s.totalTicks) ||
  (s.finished && s.finished(c)) || (s.untilDigitalIdle && !s.finished && !c.digitalBusy);
 if(ended) {
  if(!_terminal && !s.terminal.empty()){execute(s.terminal);_terminal=true;_acquired=false;_publicationReady=false;_input.reset();_deadline=PresentationClock::retraceAfter(now);return {};}
  next();return {};
 }
 ++_iteration;compose();return {};
}
std::optional<std::uint64_t> XeenCutsceneFlow::nextPresentationDeadline() const {
 if(_done || _closed)return {};
 const auto now=_services.clock();if(!_acquired || _fade)return _deadline;
 // Only evidence-selected stages fade immediately after publication.
 // Other stages complete their first hold before starting the fade.
 if(_fadePending && _scene.segments[_segment].firstFadeOrder==XeenCutscene::Segment::FirstFadeOrder::AfterPublish)return now;
 const auto &s=_scene.segments[_segment];const auto c=context(now);
 if(s.input==XeenCutscene::Segment::Input::BoundaryHold && !_keys.empty())return now;
 if(s.input==XeenCutscene::Segment::Input::Keyboard && s.frames && !_acknowledged && _keys.empty())return {};
 if(!s.holdBeforeFlip && c.elapsed<_holdTicks && (!s.untilDigitalIdle || c.digitalBusy)) {
  auto end=PresentationClock::boundary(_reset+_holdTicks);
  if(s.duringHold && s.holdInterval)end=std::min(end,PresentationClock::boundary(_holdUpdateTick+s.holdInterval));
  if(s.untilDigitalIdle && _services.digitalDeadline)if(auto voice=_services.digitalDeadline(now))end=std::min(end,*voice);
  return end;
 }return now;
}
}
