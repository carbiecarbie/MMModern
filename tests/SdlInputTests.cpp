#include "SdlMouseTestSupport.h"
#include "SdlScriptedTestWait.h"
#include "XeenProbeFired.h"
#include "core/PresentationClock.h"
#include "platform/sdl/SdlWindow.h"
#include "platform/sdl/XeenMainScreenInput.h"
#include "games/xeen/XeenDialogView.h"

#define SDL_MAIN_HANDLED
#include <SDL.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <thread>
#include <variant>

using namespace mmodern;

// Deterministic millisecond collision at the production SDL boundary.
static bool fixedTicks=false;
extern "C" Uint32 __real_SDL_GetTicks();
extern "C" Uint32 __wrap_SDL_GetTicks(){if(fixedTicks)probe_fired::hit("SDL_GetTicks");return fixedTicks?100:__real_SDL_GetTicks();}
static bool recordFeedback=false;
static std::uint32_t nativePixel=0;
static std::vector<unsigned> nativePresentSamples,feedbackDelays;
extern "C" void __real_SDL_Delay(Uint32);
extern "C" void __wrap_SDL_Delay(Uint32 ms){if(recordFeedback)feedbackDelays.push_back(ms);else __real_SDL_Delay(ms);}
extern "C" int __real_SDL_UpdateTexture(SDL_Texture *,const SDL_Rect *,const void *,int);
extern "C" int __wrap_SDL_UpdateTexture(SDL_Texture *texture,const SDL_Rect *rect,const void *pixels,int pitch){
 if(recordFeedback)nativePixel=*static_cast<const std::uint32_t *>(pixels);
 return __real_SDL_UpdateTexture(texture,rect,pixels,pitch);
}
static std::function<void(SDL_Renderer *)> beforePresent;
extern "C" void __real_SDL_RenderPresent(SDL_Renderer *);
extern "C" void __wrap_SDL_RenderPresent(SDL_Renderer *renderer){
 if(recordFeedback)nativePresentSamples.push_back(nativePixel&255);
 if(beforePresent)beforePresent(renderer);
 __real_SDL_RenderPresent(renderer);
}

namespace {

void cutsceneControlQuit() {
 for(unsigned mode=0;mode<5;++mode) { // Intro, ending, DAT title/gameplay, deferred EXE poll.
 const bool cutscene=mode<2 || mode==4;
 IndexedFrame frame{1,1,{0}};unsigned cycles=0,delivered=0;bool closed=false;
 SdlWindow::FrameUpdateHandler h=[&](const PlayerAction &a)->std::optional<IndexedFrame>{
  const auto key=std::get_if<DialogKeyAction>(&a);const auto event=std::get_if<ExplorationKeyAction>(&a);
  if((!key || key->key!=17) && (!event || event->key!=17))throw std::runtime_error("DAT Ctrl-Q no longer retains its control code");
  ++delivered;return {};
 };
 h.protectAllKeys=true;h.ignoreMouse=true;h.closed=[&]{closed=true;};
 h.cutsceneControlQuit=cutscene;
 if(mode==4)h.cutsceneControlQuitReady=[&]{return cycles>=3;};
 h.inputContext=[mode](const auto &){InputContext c;c.readyForAction=true;
  if(mode!=3){auto d=std::make_shared<DialogInput>();d->anyKey=true;d->retainKey=true;c.dialog=d;}
  else {c.mainScreen=MainScreen::Exploration;c.retainEventKeys=true;}return c;};
 const auto ok=SdlWindow().showInteractive(frame,"Scoped EXE Ctrl-Q",h,{},[&]()->std::optional<IndexedFrame>{
  ++cycles;SDL_Event event{};
  if(cycles==1){event.type=SDL_KEYDOWN;event.key.keysym.sym=SDLK_q;event.key.keysym.mod=KMOD_CTRL;}
  else if(mode==4){if(cycles>3)throw std::runtime_error("Deferred Ctrl-Q missed its EXE poll");return {};}
  else {if(cutscene || cycles>2)throw std::runtime_error("Ctrl-Q did not quit the EXE presentation");event.type=SDL_QUIT;}
  SDL_PushEvent(&event);return {};
 });
 if(!ok || !closed || (cutscene && (cycles!=(mode==4?3u:1u) || delivered)) || (!cutscene && (cycles!=2 || delivered!=1)))throw std::runtime_error("Ctrl-Q escaped its EXE presentation scope");
 }
}
void semanticBoundaryKeys() {
 IndexedFrame frame;frame.width=frame.height=1;frame.pixels={0};
 unsigned accepted=0,stage=0;std::uint64_t epoch=1;bool queuedOld=false;
 const auto key=[](SDL_Keycode code,Uint32 type=SDL_KEYDOWN,Uint32 stamp=100,Uint8 repeat=0){
  SDL_Event e{};e.type=type;e.key.keysym.sym=code;e.key.timestamp=stamp;e.key.repeat=repeat;
  if(SDL_PeepEvents(&e,1,SDL_ADDEVENT,0,0)!=1)throw std::runtime_error("boundary key queue");
 };
 const auto check=[&](bool v){if(!v)throw std::runtime_error("SDL equal-tick boundary stage="+std::to_string(stage)+" accepted="+std::to_string(accepted));};
 SdlWindow::FrameUpdateHandler handler=[](const PlayerAction &)->std::optional<IndexedFrame>{throw std::runtime_error("unversioned protected dispatch");};
 handler.protectAllKeys=true;handler.displayedInput=[&]{return std::optional<std::uint64_t>{epoch};};
 handler.withDisplayedInput=[&](const PlayerAction &,std::uint64_t supplied)->std::optional<IndexedFrame>{if(supplied!=epoch)return {}; ++accepted;++epoch;return frame;};
 handler.framePresented=[&](const auto &){if(epoch==2&&!queuedOld){queuedOld=true;key(SDLK_UP);key(SDLK_UP,SDL_KEYUP);}};
 fixedTicks=true;
 const bool ok=SdlWindow().showInteractive(frame,"SDL semantic boundary",handler,{},[&]()->std::optional<IndexedFrame>{
  switch(stage++){
  case 0:key(SDLK_RIGHT);key(SDLK_RIGHT,SDL_KEYUP);break;
  case 1:check(accepted==1);break; // First command still awaits presentation.
  case 2:check(accepted==1);key(SDLK_RIGHT);key(SDLK_LEFT);key(SDLK_LEFT,SDL_KEYUP);break;
  case 3:check(accepted==2);break;
  case 4:key(SDLK_RIGHT);key(SDLK_RIGHT,SDL_KEYDOWN,100,1);break;
  case 5:check(accepted==2);key(SDLK_RIGHT,SDL_KEYUP);break;
  case 6:key(SDLK_UP,SDL_KEYDOWN,99);key(SDLK_UP,SDL_KEYUP,99);key(SDLK_RIGHT);key(SDLK_RIGHT,SDL_KEYUP);break;
  default:check(accepted==3);{SDL_Event e{};e.type=SDL_QUIT;SDL_PushEvent(&e);}break;
  }
  return {};
 });
 fixedTicks=false;check(ok&&accepted==3&&queuedOld);
}

// Fake readiness/clock, real production event queue and presentation loop.
struct QueueHarness {
 MainScreen screen=MainScreen::None;
 std::shared_ptr<const DialogInput> dialog;
 bool feedbackEnabled=false;std::vector<unsigned> pressedFrames;
 bool redraw=false,ready=false,queueable=true,restAvailable=false,navigationDrawPending=false,actionDrawPending=false;std::uint64_t context=1,epoch=1,presented=0;
 unsigned stage=0,presentations=0,lastDelivery=0;std::vector<char> delivered;
 std::uint64_t clock=0,clockStep=100000000,drawDeadline=0;
 bool drawPaced=false;std::vector<std::uint64_t> deliveredAt;
 std::function<void()> duringPresentation;
 std::function<void(const PlayerAction &)> observeAction;
 bool retainEventKeys=false;std::uint64_t keyboardClear=0;
 std::function<void(SdlWindow::FrameUpdateHandler &)> extend;
 static void key(SDL_Keycode code,Uint32 type=SDL_KEYDOWN,Uint8 repeat=0,Uint32 stamp=99,Uint16 modifiers=0){
  SDL_Event event{};event.type=type;event.key.keysym.sym=code;event.key.keysym.mod=modifiers;event.key.repeat=repeat;event.key.timestamp=stamp;
  if(SDL_PeepEvents(&event,1,SDL_ADDEVENT,0,0)!=1)throw std::runtime_error("queue fixture key");
 }
 static void tap(SDL_Keycode code,Uint32 stamp=99){key(code,SDL_KEYDOWN,0,stamp);key(code,SDL_KEYUP,0,stamp);}
 static PictureAspect mouseAspect;
 static void click(int x,int y,Uint8 button=SDL_BUTTON_LEFT,Uint32 stamp=100){
  SDL_Event event{};event.type=SDL_MOUSEBUTTONDOWN;event.button.button=button;
  sdl_mouse_test::position(event.button,x,y,mouseAspect);event.button.timestamp=stamp;
  if(SDL_PushEvent(&event)!=1)throw std::runtime_error("queue fixture native click");
  event.type=SDL_MOUSEBUTTONUP;
  sdl_mouse_test::position(event.button,x,y,mouseAspect);
  if(SDL_PushEvent(&event)!=1)throw std::runtime_error("queue fixture native release");
 }
 static void quit(){SDL_Event event{};event.type=SDL_QUIT;SDL_PushEvent(&event);}
 void check(bool value,const char *message){if(!value)throw std::runtime_error(std::string(message)+" stage="+std::to_string(stage)+" actions="+std::string(delivered.begin(),delivered.end()));}
 void run(const char *name,const std::function<void(QueueHarness &)> &script){
  IndexedFrame frame;frame.width=320;frame.height=200;frame.pixels.resize(64000);
  for(unsigned i=0;i<256;++i)frame.palette[i*3+2]=i;
  SdlWindow::FrameUpdateHandler handler=[](const auto &)->std::optional<IndexedFrame>{throw std::runtime_error("unversioned queued action");};
  handler.protectAllKeys=true;handler.displayedInput=[&]{return std::optional<std::uint64_t>{epoch};};
  handler.presentationClock=[&]{return clock;};
  handler.beginCycle=[&](auto){clock+=clockStep;};
  handler.inputContext=[&](const auto &){return InputContext{context,queueable,ready && clock>=drawDeadline && presented==epoch,screen,dialog,false,restAvailable && presented==epoch,false,navigationDrawPending,keyboardClear,retainEventKeys,6,0,actionDrawPending};};
  handler.framePresented=[&](const auto &){presented=epoch;++presentations;const auto hook=duringPresentation;if(hook)hook();};
  if(feedbackEnabled)handler.drawButton=[&](auto &pressed,const InputButton &button){
   pressedFrames.push_back(button.pressedFrame());pressed.pixels[0]=button.pressedFrame();
  };
  handler.withPresentedInput=[&](const PlayerAction &action,auto token,const auto &)->std::optional<IndexedFrame>{
   if(token!=epoch){check(!queueable,"queued key reached a stale frame");return {};}
   const bool immediate=std::holds_alternative<SaveGameAction>(action) || std::holds_alternative<CancelInteractionAction>(action);
   check(!queueable || immediate || ((ready || (restAvailable && std::holds_alternative<RestAction>(action))) && lastDelivery!=presentations),"drained twice or while busy");lastDelivery=presentations;
   if(feedbackEnabled)check(!nativePresentSamples.empty() && nativePresentSamples.back()==0,"button not restored before action dispatch");
   char kind='?';if(const auto *nav=std::get_if<NavigationAction>(&action))kind=*nav==NavigationAction::MoveForward?'W':*nav==NavigationAction::MoveBackward?'S':*nav==NavigationAction::TurnLeft?'A':*nav==NavigationAction::TurnRight?'D':*nav==NavigationAction::StrafeLeft?'L':'T';
   else if(std::holds_alternative<InteractionAction>(action))kind=' ';
   else if(std::holds_alternative<AttackAction>(action))kind='X';
   else if(std::holds_alternative<BlockAction>(action))kind='B';
   else if(std::holds_alternative<ShootAction>(action))kind='F';
   else if(std::holds_alternative<RevisitCompletedAction>(action))kind='R';
   else if(std::holds_alternative<RestAction>(action))kind='R';
   else if(std::holds_alternative<SaveGameAction>(action))kind='9';
   else if(std::holds_alternative<CancelInteractionAction>(action))kind='E';
   else if(std::holds_alternative<QuickFightAction>(action))kind='F';
   else if(std::holds_alternative<QuickFightOptionsAction>(action))kind='O';
   else if(std::holds_alternative<UseItemAction>(action))kind='u';
   else if(std::holds_alternative<CastSpellAction>(action))kind='C';
   else if(std::holds_alternative<UnsupportedMainScreenAction>(action))kind='U';
   else if(std::holds_alternative<ControlPanelAction>(action))kind='P';
   else if(std::holds_alternative<InfoAction>(action))kind='I';
   else if(std::holds_alternative<WaitAction>(action))kind='.';
   else if(std::holds_alternative<DismissAction>(action))kind='D';
   else if(std::holds_alternative<QuickReferenceAction>(action))kind='Q';
   else if(std::holds_alternative<MapAction>(action))kind='M';
   else if(std::holds_alternative<QuestsAction>(action))kind='V';
   else if(std::holds_alternative<ToggleAutomapAction>(action))kind='=';
   else if(std::holds_alternative<AcknowledgeAction>(action))kind='K';
   else if(std::holds_alternative<TextInputAction>(action))kind='t';
   else if(std::holds_alternative<SelectMemberAction>(action))kind='P';
   else if(const auto *item=std::get_if<ItemGestureAction>(&action))kind=item->kind==ItemGestureAction::Kind::Drop?'>':'2';
   else if(const auto *key=std::get_if<DialogKeyAction>(&action))kind=key->key==InputKey::Escape?'E':char(key->key);
   check(!drawPaced || clock>=drawDeadline,"action bypassed draw cadence");
   if(observeAction)observeAction(action);
   delivered.push_back(kind);deliveredAt.push_back(clock);
   if(drawPaced)drawDeadline=PresentationClock::after(clock,2);
   ++epoch;return frame;
  };
  if(extend)extend(handler);
  fixedTicks=true;
  const sdl_test::ScriptedWait wait;
  const bool ok=SdlWindow().showInteractive(frame,name,handler,[]{return true;},[&]()->std::optional<IndexedFrame>{
   check(stage<60,"queue test timeout");redraw=false;script(*this);++stage;return redraw?std::optional<IndexedFrame>{frame}:std::nullopt;
  });
  fixedTicks=false;check(ok,"queue show failed");std::cout<<name<<" passed\n";
 }
};
PictureAspect QueueHarness::mouseAspect = PictureAspect::FourThree;
// Part 0's physical-key table exercised through the production SDL loop.
void dosKeyTable() {
 struct Case {SDL_Keycode key;Uint16 mod;std::optional<PlayerAction> expected;};
 const std::vector<Case> cases{
  {SDLK_w,0,WaitAction{}},{SDLK_PERIOD,0,ExplorationKeyAction{'.'}},
  {SDLK_KP_4,0,NavigationAction::TurnLeft},{SDLK_KP_6,KMOD_NUM,NavigationAction::TurnRight},
  {SDLK_LEFT,KMOD_CTRL,NavigationAction::StrafeLeft},{SDLK_RIGHT,KMOD_CTRL,NavigationAction::StrafeRight},
  {SDLK_UP,KMOD_CTRL,ExplorationKeyAction{0xb2}},{SDLK_DOWN,KMOD_CTRL,ExplorationKeyAction{0xb3}},
  {SDLK_i,KMOD_CTRL,ControlPanelAction{}},{SDLK_i,Uint16(KMOD_CTRL|KMOD_SHIFT),ControlPanelAction{}},
  {SDLK_BACKQUOTE,KMOD_CTRL,InteractionAction{}},{SDLK_w,KMOD_ALT,WaitAction{}},
  {SDLK_F7,0,ExplorationKeyAction{InputKey::F1+6}},{SDLK_F8,0,ExplorationKeyAction{InputKey::F1+7}},
  {SDLK_F9,0,SaveGameAction{}},{SDLK_F10,0,{}},{SDLK_F10,KMOD_SHIFT,{}},
  {SDLK_F10,KMOD_ALT,{}},{SDLK_F10,KMOD_CTRL,ExplorationKeyAction{0x92}},
  {SDLK_F11,0,{}},{SDLK_F12,0,{}},{SDLK_DELETE,0,{}},{SDLK_KP_PERIOD,0,{}},
  {SDLK_u,0,ExplorationKeyAction{'u'}},{SDLK_1,0,ExplorationKeyAction{'1'}},
  {SDLK_RETURN,0,ExplorationKeyAction{13}},{SDLK_BACKSPACE,0,ExplorationKeyAction{8}},
  {SDLK_EQUALS,KMOD_SHIFT,ExplorationKeyAction{'+'}},{SDLK_MINUS,KMOD_SHIFT,ExplorationKeyAction{'-'}},
  {SDLK_INSERT,0,ExplorationKeyAction{0xe0}},{SDLK_HOME,0,ExplorationKeyAction{InputKey::Home}},
  {SDLK_END,0,ExplorationKeyAction{InputKey::End}},{SDLK_PAGEUP,0,ExplorationKeyAction{InputKey::PageUp}},
  {SDLK_PAGEDOWN,0,ExplorationKeyAction{InputKey::PageDown}},
  {SDLK_CAPSLOCK,0,ExplorationKeyAction{0xfc}},{SDLK_SCROLLLOCK,0,ExplorationKeyAction{0xfa}},
  {SDLK_LSHIFT,0,{}},{SDLK_LCTRL,0,{}},{SDLK_LALT,0,{}},{SDLK_RGUI,0,{}},
  {SDLK_LEFTBRACKET,KMOD_CTRL,CancelInteractionAction{}}
 };
 for(std::size_t begin=0;begin<cases.size();begin+=20) {
  QueueHarness h;h.ready=true;h.screen=MainScreen::Exploration;
  std::size_t current=begin,accepted=0;
  h.observeAction=[&](const PlayerAction &actual) {
   const auto &expected=cases[current].expected;
   h.check(expected && expected->index()==actual.index(),("DOS key type at case "+std::to_string(current)).c_str());
   if(const auto *nav=std::get_if<NavigationAction>(&actual))h.check(*nav==std::get<NavigationAction>(*expected),"DOS navigation translation");
   if(const auto *key=std::get_if<ExplorationKeyAction>(&actual))h.check(key->key==std::get<ExplorationKeyAction>(*expected).key,"DOS unmatched code");
   ++accepted;
  };
  h.run("DOS physical translation",[&](auto &h) {
   if(h.stage%2==0) {
    current=begin+h.stage/2;
    if(current>=cases.size() || current>=begin+20){h.quit();return;}
    const auto &c=cases[current];h.key(c.key,SDL_KEYDOWN,0,100,c.mod);h.key(c.key,SDL_KEYUP,0,100,c.mod);accepted=0;
   } else h.check(accepted==unsigned(bool(cases[current].expected)),("DOS pass/no-code at case "+std::to_string(current)).c_str());
  });
 }
 QueueHarness locks;locks.ready=true;locks.screen=MainScreen::Exploration;
 locks.run("NumLock make has a code; its release clears pending makes",[](auto &h){
  if(h.stage==0)h.key(SDLK_NUMLOCKCLEAR,SDL_KEYDOWN,0,100);
  else if(h.stage==1){h.check(h.delivered==std::vector<char>{'?'},"NumLock make missing");h.ready=false;h.tap(SDLK_PERIOD);h.key(SDLK_NUMLOCKCLEAR,SDL_KEYUP);}
  else if(h.stage==2)h.ready=true;
  else if(h.stage==4){h.check(h.delivered.size()==1,"NumLock release made a pass or retained pending makes");h.quit();}
 });
}
void dosRepeatsAndClears() {
 for(const auto key:{SDLK_w,SDLK_PERIOD}) {
  QueueHarness h;h.screen=MainScreen::Exploration;h.ready=true;h.clockStep=0;
  h.run("DOS mapped and unmatched typematic",[key](auto &h){
   if(h.stage==0)h.key(key,SDL_KEYDOWN,0,100);
   else if(h.stage==1){h.check(h.delivered.size()==1,"first make missing");h.clock=499999999;}
   else if(h.stage==2){h.check(h.delivered.size()==1,"repeat before 500ms");h.clock=500000000;}
   else if(h.stage==3){h.check(h.delivered.size()==2,"held non-navigation key did not repeat");h.clock+=1000000000;}
   else if(h.stage==4){h.check(h.delivered.size()==3,"late repeat caught up or missing");h.key(key,SDL_KEYUP,0,100);}
   else if(h.stage==5){h.clock+=1000000000;}
   else if(h.stage==6){h.check(h.delivered.size()==3,"release generated a pass");h.quit();}
  });
 }
 for(bool clear:{false,true}) {
  QueueHarness h;h.screen=MainScreen::Exploration;h.retainEventKeys=true;
  h.run(clear?"DOS explicit clear drops queued makes":"DOS non-modal Event preserves queued taps",[clear](auto &h){
   if(h.stage==0){h.tap(SDLK_PERIOD);h.tap(SDLK_w);}
   else if(h.stage==1){++h.context;if(clear)++h.keyboardClear;h.redraw=true;}
   else if(h.stage==2){++h.context;h.ready=true;h.redraw=true;}
   else if(h.stage==6){h.check(h.delivered==(clear?std::vector<char>{}:std::vector<char>{'?','.'}),"DOS queued-script/clear-site rule");h.quit();}
  });
 }
 // Host events and modifiers never enter the gameplay queue.
 QueueHarness host;host.ready=true;host.screen=MainScreen::Exploration;
 host.run("host events have no DOS pass",[](auto &h){
  if(h.stage==0){h.key(SDLK_RETURN,SDL_KEYDOWN,0,100,KMOD_ALT);h.key(SDLK_RETURN,SDL_KEYUP);
   SDL_Event e{};e.type=SDL_WINDOWEVENT;e.window.event=SDL_WINDOWEVENT_SIZE_CHANGED;SDL_PushEvent(&e);}
  else if(h.stage==2){h.check(h.delivered.empty(),"host action made a pass");h.quit();}
 });
}
void retainedEventRegressions() {
 for(const auto code:{SDLK_ESCAPE,SDLK_F9}) {
  QueueHarness h;h.screen=MainScreen::Exploration;h.retainEventKeys=true;h.clockStep=0;
  h.run("Escape/F9 retain makes and repeat",[code](auto &h){
   if(h.stage==0)h.key(code,SDL_KEYDOWN,0,100);
   else if(h.stage==1){h.check(h.delivered.empty(),"Escape/F9 bypassed Event readiness");h.ready=true;}
   else if(h.stage==2){h.check(h.delivered.size()==1,"Escape/F9 make lost");h.clock=500000000;}
   else if(h.stage==3){h.check(h.delivered.size()==2,"Escape/F9 failed to repeat");h.key(code,SDL_KEYUP,0,100);}
   else if(h.stage==5){h.check(h.delivered.size()==2,"Escape/F9 release made a pass");h.quit();}
  });
 }
 QueueHarness held;held.screen=MainScreen::Exploration;held.retainEventKeys=true;held.ready=true;held.clockStep=0;
 held.run("cleared native makes retain physical hold and future repeat",[](auto &h){
  if(h.stage==0){h.key(SDLK_PERIOD);h.redraw=true;h.duringPresentation=[&h]{h.duringPresentation={};++h.keyboardClear;};}
  else if(h.stage==1){h.check(h.delivered.empty(),"cleared native make delivered");h.clock=499999999;}
  else if(h.stage==2){h.check(h.delivered.empty(),"cleared physical hold repeated early");h.clock=500000000;}
  else if(h.stage==3){h.check(h.delivered==std::vector<char>{'?'},"cleared hold lost its future repeat");h.key(SDLK_PERIOD,SDL_KEYUP);}
  else if(h.stage==5){h.check(h.delivered.size()==1,"release replayed a cleared make");h.quit();}
 });
 QueueHarness mouse;mouse.screen=MainScreen::Exploration;mouse.retainEventKeys=true;
 mouse.run("NumLock keyboard clear preserves mouse",[](auto &h){
  if(h.stage==0){h.click(235,75);h.key(SDLK_NUMLOCKCLEAR);h.key(SDLK_NUMLOCKCLEAR,SDL_KEYUP);}
  else if(h.stage==1)h.ready=true;
  else if(h.stage==4){h.check(h.delivered==std::vector<char>{'F'},"NumLock cleared a mouse click");h.quit();}
 });
 QueueHarness afterLock;afterLock.screen=MainScreen::Exploration;afterLock.retainEventKeys=true;afterLock.ready=true;
 afterLock.run("NumLock release precedes a later make in the same native batch",[](auto &h){
  if(h.stage==0){h.key(SDLK_NUMLOCKCLEAR,SDL_KEYUP);h.tap(SDLK_w);}
  else if(h.stage==3){h.check(h.delivered==std::vector<char>{'.'},"NumLock release discarded the later W tap");h.quit();}
 });
 for(bool textPrompt:{false,true}) {
  QueueHarness h;h.retainEventKeys=true;h.queueable=false;h.ready=true;h.clockStep=0;
  DialogInput input;input.textEntry=textPrompt;input.anyKey=!textPrompt;input.keys={8,13,27};
  h.dialog=std::make_shared<const DialogInput>(input);
  h.run("modifier release preserves held modal text/unmatched repeats",[textPrompt](auto &h){
   if(h.stage==0)h.key(SDLK_z,SDL_KEYDOWN,0,100,KMOD_SHIFT);
   else if(h.stage==1){h.check(h.delivered.size()==1,"modal initial make lost");h.key(SDLK_LSHIFT,SDL_KEYUP,0,100,KMOD_SHIFT);h.clock=500000000;}
   else if(h.stage==2){h.check(h.delivered==std::vector<char>(2,textPrompt?'t':'K'),"modifier release erased the held modal press");h.key(SDLK_z,SDL_KEYUP);}
   else if(h.stage==4){h.check(h.delivered.size()==2,"modal key release made another input");h.quit();}
  });
 }
 QueueHarness fifo;fifo.retainEventKeys=true;fifo.queueable=false;
 DialogInput wait;wait.anyKey=true;fifo.dialog=std::make_shared<const DialogInput>(wait);
 fifo.run("modal Event uses the ten-key FIFO",[](auto &h){
  if(h.stage==0)for(unsigned n=0;n<11;++n)h.tap(SDLK_z);
  else if(h.stage==1)h.ready=true;
  else if(h.stage==14){h.check(h.delivered==std::vector<char>(10,'K'),"modal FIFO must retain ten and drop the eleventh make");h.quit();}
 });
 QueueHarness text;text.screen=MainScreen::Exploration;text.retainEventKeys=true;
 text.run("retained letters enter an Event text prompt",[](auto &h){
  if(h.stage==0){h.tap(SDLK_a);h.tap(SDLK_b);h.tap(SDLK_RETURN);}
  else if(h.stage==1){DialogInput input;input.textEntry=true;input.keys={8,13,27};
   h.dialog=std::make_shared<const DialogInput>(input);h.screen=MainScreen::None;h.queueable=false;++h.context;h.ready=true;h.redraw=true;}
  else if(h.stage==7){h.check(h.delivered==std::vector<char>{'t','t',13},"buffered text or modal completion was lost");h.quit();}
 });
}
void eitherMouseButton() {
 struct Target {MainScreen screen;int x,y;std::shared_ptr<const DialogInput> dialog;};
 DialogInput button;button.keys={'y',InputKey::Escape};button.hits={{10,10,30,30,'y'}};
 DialogInput text;text.textEntry=true;text.keys={8,13,27,127};
 const std::vector<Target> targets{{MainScreen::Exploration,235,75,{}},{MainScreen::Exploration,10,150,{}},
  {MainScreen::Exploration,8,8,{}},{MainScreen::Combat,239,27,{}},
  {MainScreen::None,10,10,std::make_shared<const DialogInput>(button)},
  {MainScreen::None,10,10,std::make_shared<const DialogInput>(text)}};
 for(const auto &t:targets) {
  QueueHarness h;h.ready=true;h.screen=t.screen;h.dialog=t.dialog;h.queueable=!bool(t.dialog);
  std::vector<std::size_t> actions;h.observeAction=[&](const auto &a){actions.push_back(a.index());};
  h.run("either mouse button follows coordinates",[&](auto &h){
   if(h.stage==0)h.click(t.x,t.y,SDL_BUTTON_LEFT,100);
   else if(h.stage==2)h.click(t.x,t.y,SDL_BUTTON_RIGHT,100);
   else if(h.stage==4){h.check(t.dialog && t.dialog->textEntry?actions.empty():actions.size()==2 && actions[0]==actions[1],"DOS right/left parity");
    if(t.dialog && t.dialog->textEntry){h.tap(SDLK_DELETE,100);h.tap(SDLK_F11,100);h.tap(SDLK_F12,100);} }
   else if(h.stage==6){if(t.dialog && t.dialog->textEntry)h.check(actions.empty(),"no-code key reached text input");h.quit();}
  });
 }
 // M116: the F11 typed in the text entry selected the next picture filter instead.
 if(SdlWindow::pictureFilterSetting()!=PictureFilter::CrtVga)throw std::runtime_error("F11 did not select the next filter in text entry");
 SdlWindow::usePictureFilter(PictureFilter::Off);
}
void wordInputBoundaries() {
 QueueHarness h;h.queueable=false;h.ready=true;h.screen=MainScreen::None;
 DialogInput input;input.textEntry=true;input.keys={8,13,27};h.dialog=std::make_shared<const DialogInput>(input);
 h.run("word-input-context-and-queue-boundaries",[](auto &h) {
  const auto type=[](Uint32 stamp) {SDL_Event event{};event.type=SDL_TEXTINPUT;event.text.timestamp=stamp;
   event.text.text[0]='w';event.text.text[1]=0;SDL_PeepEvents(&event,1,SDL_ADDEVENT,0,0);};
  if(h.stage==0)type(99); // Older than the acquired prompt.
  else if(h.stage==1) {h.check(h.delivered.empty(),"stale text entered prompt");type(100);h.tap(SDLK_UP,100);h.tap(SDLK_b,100);}
  else if(h.stage==2) {h.check(h.delivered==std::vector<char>{'t'},"typed letters leaked to gameplay");h.click(60,170,SDL_BUTTON_LEFT,100);}
  else if(h.stage==3) {h.check(h.delivered==std::vector<char>{'t'},"left click submitted text");h.click(60,170,SDL_BUTTON_RIGHT,100);}
  else if(h.stage==4) {h.check(h.delivered==std::vector<char>{'t'},"Part 0: right click must leave text unchanged");
   h.dialog.reset();h.queueable=true;h.screen=MainScreen::Exploration;++h.context;type(100);h.redraw=true;}
  else if(h.stage==5) {h.check(h.delivered==std::vector<char>{'t'},"retired prompt text leaked into exploration");h.tap(SDLK_UP,100);}
  else if(h.stage==7) {h.check(h.delivered==std::vector<char>{'t','W'},"exploration did not regain input");h.quit();}
 });
}
void setupTextAndPaste() {
 QueueHarness h;h.queueable=false;h.ready=true;
 DialogInput input;input.textEntry=true;input.keys={22};h.dialog=std::make_shared<const DialogInput>(input);
 std::string received;
 h.observeAction=[&](const PlayerAction &action) {
  if(const auto *text=std::get_if<TextInputAction>(&action))received+=text->text;
  if(const auto *key=std::get_if<DialogKeyAction>(&action);key && key->key==22) {
   char *value=SDL_GetClipboardText();if(!value)throw std::runtime_error("Clipboard read failed");
   received+=value;SDL_free(value);
  }
 };
 h.run("setup-text-and-paste",[&](auto &h) {
  if(h.stage==0) {
   if(SDL_SetClipboardText("/pasted")!=0)throw std::runtime_error("Clipboard write failed");
   SDL_Event event{};event.type=SDL_TEXTINPUT;event.text.timestamp=100;event.text.text[0]='x';event.text.text[1]=0;SDL_PeepEvents(&event,1,SDL_ADDEVENT,0,0);
  } else if(h.stage==2) {
   h.key(SDLK_SPACE,SDL_KEYDOWN,0,100);SDL_Event event{};event.type=SDL_TEXTINPUT;event.text.timestamp=100;event.text.text[0]=' ';event.text.text[1]=0;SDL_PeepEvents(&event,1,SDL_ADDEVENT,0,0);h.key(SDLK_SPACE,SDL_KEYUP,0,100);
  } else if(h.stage==4) {h.key(SDLK_v,SDL_KEYDOWN,0,100,KMOD_CTRL);h.key(SDLK_v,SDL_KEYUP,0,100,KMOD_CTRL);}
  else if(h.stage==6){h.check(received=="x /pasted","typed or pasted path did not reach the dialog");h.quit();}
 });
}
void inputWaitCompletesBeforeAnotherDraw() {
 for(const auto [code,expected]:std::vector<std::pair<SDL_Keycode,char>>{
     {SDLK_UP,'W'},{SDLK_w,'.'},{SDLK_PERIOD,'?'},{SDLK_F9,'9'},{SDLK_ESCAPE,'E'}})
 for(bool held:{false,true}) {
  QueueHarness h;h.screen=MainScreen::Exploration;h.retainEventKeys=true;
  h.navigationDrawPending=code==SDLK_UP;h.actionDrawPending=code!=SDLK_UP;
  h.duringPresentation=[&] {if(h.presentations==3){h.ready=true;h.navigationDrawPending=h.actionDrawPending=false;}};
  h.run("input-draw-boundary-poll",[held,code,expected](auto &h){
   if(h.stage==0){if(held)h.key(code);else h.tap(code);}
   else {
    h.check(h.delivered==std::vector<char>{expected},"another semantic idle draw ran while input awaited only draw completion");
    h.key(code,SDL_KEYUP);h.quit();
   }
  });
 }
}
void pressedButtonFeedback(){
 const auto verify=[](const QueueHarness &h,const std::vector<unsigned> &expected){
  if(h.pressedFrames!=expected || !feedbackDelays.empty())
   throw std::runtime_error("pressed sprite/immediate restoration mismatch");
  std::vector<unsigned> seen;
  for(std::size_t i=0;i<nativePresentSamples.size();++i)if(nativePresentSamples[i]){
   seen.push_back(nativePresentSamples[i]);
   if(i+1==nativePresentSamples.size() || nativePresentSamples[i+1]!=0)throw std::runtime_error("native pressed pixels not restored");
  }
  if(seen!=expected || h.presentations+2*expected.size()!=nativePresentSamples.size())
   throw std::runtime_error("feedback acquired a semantic frame or failed native display");
 };
 QueueHarness main;main.screen=MainScreen::Exploration;main.ready=true;main.feedbackEnabled=true;
 recordFeedback=true;nativePresentSamples.clear();feedbackDelays.clear();
 main.run("main-key-mouse-pressed/restore/FIFO-unchanged",[](auto &h){
  if(h.stage==0)h.tap(SDLK_UP,100);
  else if(h.stage==1)h.click(235,75,SDL_BUTTON_LEFT,100);
  else if(h.stage==2)h.click(8,8,SDL_BUTTON_LEFT,100); // Viewport Space has no sprite.
  else if(h.stage==3)h.tap(SDLK_q,100);
  else if(h.stage==4){h.check(h.delivered==std::vector<char>{'W','F',' ','Q'},"Quick Reference shortcut missing");h.click(235,169,SDL_BUTTON_LEFT,100);}
  else if(h.stage==5)h.tap(SDLK_i,100);
  else if(h.stage==6){h.check(h.delivered==std::vector<char>{'W','F',' ','Q','L','I'},"feedback changed command trace");h.quit();}
 });
 recordFeedback=false;verify(main,{23,1,17,27,15});
 QueueHarness dialog;dialog.queueable=false;dialog.ready=true;dialog.feedbackEnabled=true;
 DialogInput input;input.hits.push_back({10,10,30,30,'e',InputButton{"items.icn",0,10,10}});input.keys={'e'};
 dialog.dialog=std::make_shared<const DialogInput>(std::move(input));
 recordFeedback=true;nativePresentSamples.clear();feedbackDelays.clear();
 dialog.run("dialog-key-mouse-pressed/ignored-input-no-feedback",[](auto &h){
  if(h.stage==0)h.tap(SDLK_e,100);
  else if(h.stage==1)h.check(h.delivered==std::vector<char>{'e'},"keyboard feedback action"); // Successor awaits acquisition.
  else if(h.stage==2)h.click(10,10,SDL_BUTTON_LEFT,100);
  else if(h.stage==3)h.check(h.delivered==std::vector<char>{'e','e'},"mouse feedback action");
  else if(h.stage==4){h.tap(SDLK_e,99);h.key(SDLK_e,SDL_KEYDOWN,1,100);h.click(10,10,SDL_BUTTON_RIGHT,100);h.click(30,10,SDL_BUTTON_LEFT,100);}
  else if(h.stage==5){h.check(h.delivered==std::vector<char>{'e','e','e'},"Part 0: right press selects the same dialog button");h.quit();}
 });
 recordFeedback=false;verify(dialog,{1,1,1});
 for(auto screen:{MainScreen::Exploration,MainScreen::Combat}){
  for(unsigned index=0;index<16;++index){
   constexpr int columns[]{235,260,286};const int x=index==9?109:columns[index<9?index%3:(index-10)%3];
   const int y=index<9?75+21*(index/3):index==9?137:index<13?148:169;
   const auto button=xeenMainScreenButtonAt(x,y,screen);
   if(!button || button->frame!=index*2 || button->pressedFrame()!=index*2+1 ||
    std::string(button->resource)!=(screen==MainScreen::Combat?"combat.icn":"main.icn"))throw std::runtime_error("main button sprite table");
  }
 }
}
void journalKeys() {
 QueueHarness main;main.ready=true;main.screen=MainScreen::Exploration;
 main.run("main-Quests-key-and-mouse",[](auto &h){
  if(h.stage==0)h.tap(SDLK_v,100);
  else if(h.stage==2)h.click(286,96,SDL_BUTTON_LEFT,100);
  else if(h.stage==4){h.check(h.delivered==std::vector<char>{'V','V'},"main Quests V/mouse route");h.quit();}
 });
 for(bool awards:{false,true}) {
  QueueHarness h;h.queueable=false;h.ready=true;
  h.dialog=std::make_shared<const DialogInput>(xeenJournalInput(awards));
  const std::vector<SDL_Keycode> keys=awards?
   std::vector<SDL_Keycode>{SDLK_UP,SDLK_KP_8,SDLK_DOWN,SDLK_KP_2,SDLK_u,SDLK_d,SDLK_F1,SDLK_HOME,SDLK_ESCAPE}:
   std::vector<SDL_Keycode>{SDLK_UP,SDLK_KP_8,SDLK_DOWN,SDLK_KP_2,SDLK_HOME,SDLK_END,SDLK_PAGEUP,SDLK_PAGEDOWN,SDLK_u,SDLK_d,SDLK_F1,SDLK_ESCAPE};
  h.run("journal-DOS-scroll-keys",[&](auto &h){
   // A strict dialog needs the returned frame acquired before another fresh key.
   if(h.stage<keys.size()*2) {if(h.stage%2==0)h.tap(keys[h.stage/2],100);}
   else {
    std::vector<char> expected{char(InputKey::Up),char(InputKey::Up),char(InputKey::Down),char(InputKey::Down)};
    if(!awards)for(auto k:{InputKey::Home,InputKey::End,InputKey::PageUp,InputKey::PageDown})expected.push_back(char(k));
    expected.push_back('E');
    std::string detail="journal SDL keypad/scroll/ignored keys awards="+std::to_string(awards)+" actual:";
    for(auto k:h.delivered)detail+=" "+std::to_string(static_cast<unsigned char>(k));
    detail+=" expected:";for(auto k:expected)detail+=" "+std::to_string(static_cast<unsigned char>(k));
    h.check(h.delivered==expected,detail.c_str());h.quit();
   }
  });
 }
}
void strictDialogPolicies(){
 QueueHarness h;h.queueable=false;h.ready=true;
 DialogInput input;input.hits.push_back({10,10,30,30,'e'});input.keys={'e',InputKey::Escape};
 h.dialog=std::make_shared<const DialogInput>(std::move(input));
 h.run("dialog-fresh-key-mouse/no-queue/stale-frame/right-outside",[](auto &h){
  if(h.stage==0){h.click(30,15,SDL_BUTTON_LEFT,100);h.tap(SDLK_e,99);h.tap(SDLK_UP,100);}
  else if(h.stage==1){h.check(h.delivered.empty(),"stale/outside dialog input");h.key(SDLK_e,SDL_KEYDOWN,0,100);h.key(SDLK_e,SDL_KEYDOWN,1,100);h.key(SDLK_e,SDL_KEYDOWN,0,100);}
  else if(h.stage==2){h.check(h.delivered==std::vector<char>{'e'},"dialog repeat or duplicate");h.key(SDLK_e,SDL_KEYDOWN,0,100);}
  else if(h.stage==3){h.check(h.delivered.size()==1,"held dialog key");h.key(SDLK_e,SDL_KEYUP,0,100);h.ready=false;h.tap(SDLK_e,100);h.click(15,15,SDL_BUTTON_LEFT,100);}
  else if(h.stage==4){h.check(h.delivered.size()==1,"busy dialog consumed input");h.ready=true;}
  else if(h.stage==5){h.check(h.delivered.size()==1,"busy dialog queued input");h.click(15,15,SDL_BUTTON_LEFT,100);}
  else if(h.stage==6){h.check(h.delivered==std::vector<char>{'e','e'},"fresh mouse differs from key");++h.context;h.redraw=true;h.duringPresentation=[] {QueueHarness::tap(SDLK_e,100);QueueHarness::click(15,15,SDL_BUTTON_LEFT,100);};}
  else if(h.stage==7){h.duringPresentation={};h.check(h.delivered.size()==2,"input from superseded dialog frame");}
  else if(h.stage==8){h.check(h.delivered.size()==2,"stale dialog input replayed");h.tap(SDLK_ESCAPE,100);}
  else if(h.stage==9){h.check(h.delivered==std::vector<char>{'e','e','E'},"dialog Escape response");h.quit();}
 });
}
void mouseQueuePolicies(){
 for(bool mouse:{false,true}) {
  QueueHarness rest;rest.screen=MainScreen::Exploration;rest.restAvailable=true;
  rest.run(mouse?"pending-countdown-mouse-Rest":"pending-countdown-key-Rest",[mouse](auto &h){
   if(h.stage==0){if(mouse)h.click(290,80);else h.tap(SDLK_r);h.tap(SDLK_UP);}
   else if(h.stage==1){h.check(h.delivered==std::vector<char>{'R'},"Rest waited for ordinary countdown readiness");h.queueable=false;h.restAvailable=false;++h.context;}
   else if(h.stage==3){h.check(h.delivered==std::vector<char>{'R'},"Countdown Rest leaked a queued movement");h.quit();}
  });
 }
 QueueHarness h;h.screen=MainScreen::Combat;
 h.run("mouse-key-shared-FIFO-five/enemy-turn-once",[](auto &h){
  if(h.stage==0){h.click(290,80);h.tap(SDLK_b);h.click(261,149);h.tap(SDLK_r);h.click(12,151);h.click(290,80);}
  else if(h.stage<4)h.check(h.delivered.empty(),"busy mouse action drained");
  else if(h.stage==4)h.ready=true;
  else if(h.stage==11){h.check(h.delivered==std::vector<char>{'X','B','W','R','P'},"mixed FIFO/overflow/unsupported action");h.quit();}
 });
 for(const bool panel:{false,true}){
  QueueHarness h;h.screen=MainScreen::Exploration;
  h.run(panel?"mouse-panel-flush":"mouse-combat-transition-flush",[panel](auto &h){
   if(h.stage==0){h.click(261,149);h.tap(SDLK_SPACE);}
   else if(h.stage==1){++h.context;h.ready=true;if(panel){h.queueable=false;h.screen=MainScreen::None;}}
   else if(h.stage==5){h.check(h.delivered.empty(),"mouse context flush");h.quit();}
  });
 }
 for(const auto *name:{"mouse-inventory-ignored","mouse-services-ignored","mouse-dialog-ignored","mouse-casting-ignored"}){
  QueueHarness h;h.ready=true;h.queueable=false;
  h.run(name,[](auto &h){if(h.stage==0){h.click(270,80);h.click(12,151);h.click(100,50,SDL_BUTTON_RIGHT);}
   else if(h.stage==3){h.check(h.delivered.empty(),"strict mouse action");h.quit();}});
 }
 QueueHarness ignore;ignore.screen=MainScreen::Exploration;ignore.ready=true;
 ignore.run("right-click-view-and-letterbox-ignored",[](auto &h){if(h.stage==0){SDL_SetWindowSize(sdl_mouse_test::window(),1000,690);h.click(100,50,SDL_BUTTON_RIGHT);h.click(-1,75);h.click(320,75);}
  else if(h.stage==3){h.check(h.delivered==std::vector<char>{' '},"Part 0: right view click equals left; outside clicks ignored");h.quit();}});
}

// M124: gestures over the item rows of a dialog, which only Enhanced reads.
void itemGestures(){
 using H=QueueHarness;
 const auto mouse=[](Uint32 type,int x,int y,Uint8 button=SDL_BUTTON_LEFT,Uint32 stamp=100){
  SDL_Event event{};event.type=type;event.button.button=button;event.button.timestamp=stamp;
  sdl_mouse_test::position(event.button,x,y,H::mouseAspect);
  // Added as it is: SDL_PushEvent would replace the time.
  if(SDL_PeepEvents(&event,1,SDL_ADDEVENT,0,0)!=1)throw std::runtime_error("item gesture button");
 };
 const auto move=[](int x,int y){
  SDL_Event place{},event{};sdl_mouse_test::position(place.button,x,y,H::mouseAspect);
  event.type=SDL_MOUSEMOTION;event.motion.windowID=place.button.windowID;event.motion.x=place.button.x;event.motion.y=place.button.y;
  if(SDL_PushEvent(&event)!=1)throw std::runtime_error("item gesture motion");
 };
 const auto press=[=](int x,int y,Uint32 stamp=100){mouse(SDL_MOUSEBUTTONDOWN,x,y,SDL_BUTTON_LEFT,stamp);};
 const auto release=[=](int x,int y,Uint32 stamp=100){mouse(SDL_MOUSEBUTTONUP,x,y,SDL_BUTTON_LEFT,stamp);};
 const auto drag=[=](int x,int y,int toX,int toY){press(x,y);move(toX,toY);release(toX,toY);};
 const auto list=[](std::uint64_t first,bool draggable=true){
  DialogInput d;d.keys={'1','2',InputKey::Escape,InputKey::F1,InputKey::F1+1};
  d.hits={{8,20,200,28,'1'},{8,29,200,37,'2'},{10,150,42,182,InputKey::F1},{45,150,77,182,InputKey::F1+1},{235,75,259,95,InputKey::Escape}};
  d.items={{8,20,200,28,'1',first,draggable,34,19,230},{8,29,200,37,'2',first+1,draggable,34,28,230}};
  return std::make_shared<const DialogInput>(d);
 };
 struct Seen {std::vector<std::string> actions;std::vector<std::pair<std::uint64_t,int>> drags,details;};
 const auto play=[&](const char *name,bool enhanced,bool queueable,const std::function<void(H &)> &script,std::shared_ptr<const DialogInput> dialog={},
   const std::function<void(H &,int)> &dragging={}) {
  Seen seen;H h;h.ready=true;h.queueable=queueable;h.dialog=dialog?dialog:list(71);
  SdlWindow::useInterfaceMode(enhanced?InterfaceMode::Enhanced:InterfaceMode::Original);
  h.observeAction=[&](const PlayerAction &action){
   if(const auto *item=std::get_if<ItemGestureAction>(&action))seen.actions.push_back(
    (item->kind==ItemGestureAction::Kind::Drop?"drop:":"double:")+std::to_string(item->item)+(item->portrait?">"+std::to_string(*item->portrait):""));
   else if(const auto *key=std::get_if<DialogKeyAction>(&action))seen.actions.push_back("key:"+std::to_string(key->key));
   else seen.actions.push_back("other");
  };
  h.extend=[&](auto &handler){
   handler.itemDrag=[&](std::uint64_t item,std::optional<unsigned> portrait)->std::optional<ItemDragView>{
    seen.drags.push_back({item,portrait?int(*portrait):-1});ItemDragView view;view.name={2,1,{~0u,~0u}};view.mark=view.dim=~0u;
    if(portrait)view.label={1,1,{~0u}};if(dragging)dragging(h,portrait?int(*portrait):-1);return view;};
   handler.itemDetails=[&](std::uint64_t item,std::optional<unsigned> portrait)->std::optional<ItemDetailsView>{
    seen.details.push_back({item,portrait?int(*portrait):-1});ItemDetailsView view;view.window={2,2,{1,2,3,4}};view.portrait=portrait.value_or(0);return view;};
  };
  h.run(name,script);SdlWindow::useInterfaceMode(InterfaceMode::Original);return seen;
 };
 const auto expect=[](const Seen &seen,std::vector<std::string> actions,const char *what){
  if(seen.actions==actions)return;
  std::string text=std::string("item gesture: ")+what+":";for(const auto &action:seen.actions)text+=" "+action;
  throw std::runtime_error(text);
 };
 // One batch of events, then enough passes for everything it can cause.
 const auto once=[&](const char *name,bool enhanced,bool queueable,const std::function<void()> &events,std::shared_ptr<const DialogInput> dialog={}){
  return play(name,enhanced,queueable,[&](H &h){if(h.stage==0)events();else if(h.stage==8)h.quit();},dialog);
 };
 using K=std::vector<std::string>;
 {   // The whole name of the dragged row fades, past the part that takes the click, and no other.
  struct Pixel {int x,y;bool faded;};
  const std::vector<Pixel> pixels{{34,28,true},{34,36,true},{229,28,true},{229,36,true},{33,32,false},{230,32,false},{34,27,false},{34,37,false},{100,20,false}};
  unsigned held=0,wrong=0;bool dragging=false;
  beforePresent=[&](SDL_Renderer *renderer){
   if(!dragging)return;
   dragging=false;release(120,120);
   int ww,wh,ow,oh;SDL_GetWindowSize(sdl_mouse_test::window(),&ww,&wh);SDL_GetRendererOutputSize(renderer,&ow,&oh);
   ++held;
   for(const auto &at:pixels) {
    const auto p=frameToWindow(at.x,at.y,ww,wh,ow,oh,320,200,PictureAspect::FourThree);std::uint32_t pixel=0;
    const SDL_Rect one{p->first*ow/ww,p->second*oh/wh,1,1};
    if(SDL_RenderReadPixels(renderer,&one,SDL_PIXELFORMAT_ARGB8888,&pixel,4)!=0)throw std::runtime_error("faded name pixel");
    if(((pixel&0xffffffu)==0xffffffu)!=at.faded)++wrong;
   }
  };
  try {
   play("item-name-fades",true,false,[&](H &h){
    if(h.stage==0){press(50,33);move(120,120);}else if(h.stage==8)h.quit();},{},
    [&](H &,int){dragging=!held;});
  } catch(...) {beforePresent={};throw;}
  beforePresent={};
  if(!held || wrong)throw std::runtime_error("dragged name: "+std::to_string(wrong)+" wrong pixels in "+std::to_string(held)+" pictures");
 }
 for(const bool queued:{false,true}) {
  // Original: the press acts at once wherever the pointer goes, as before.
  const auto plain=once("item-rows-in-Original",false,queued,[&]{drag(50,24,50,160);});
  expect(plain,K{"key:49"},"Original press");
  if(!plain.drags.empty() || !plain.details.empty())throw std::runtime_error("Original asked for item views");
  expect(once("item-right-click-in-Original",false,queued,[&]{H::click(50,24,SDL_BUTTON_RIGHT);}),K{"key:49"},"Original right click");
  // Enhanced.
  expect(once("item-click",true,queued,[&]{H::click(50,24);}),K{"key:49"},"click");
  expect(once("item-click-with-a-shaking-hand",true,queued,[&]{drag(50,24,54,27);}),K{"key:49"},"four pixels are still a click");
  const auto given=once("item-drop",true,queued,[&]{drag(50,33,50,160);});
  expect(given,K{"drop:72>1"},"drop on a portrait");
  expect(once("item-drop-on-its-owner",true,queued,[&]{drag(50,24,12,160);}),K{"drop:71>0"},"drop on the owner");
  expect(once("item-drop-elsewhere",true,queued,[&]{drag(50,24,120,100);}),K{},"drop elsewhere");
  expect(once("item-drop-on-a-row",true,queued,[&]{drag(50,24,50,33);}),K{},"drop on another row");
  expect(once("item-drop-back-on-its-row",true,queued,[&]{press(50,24);move(50,160);move(50,24);release(50,24);}),K{},"a drag brought back");
  expect(once("item-drop-outside-the-picture",true,queued,[&]{SDL_SetWindowSize(sdl_mouse_test::window(),1000,690);press(50,24);move(-1,160);release(-1,160);}),K{},"drop outside the picture");
  expect(once("item-second-button",true,queued,[&]{press(50,24);move(50,160);H::click(50,160,SDL_BUTTON_RIGHT);release(50,160);}),K{},"a second button gives up");
  expect(once("item-row-without-an-item",true,queued,[&]{H::click(240,80);}),K{"key:27"},"a button beside the rows");
 }
 // A key pressed right after the click still finds it done first.
 expect(once("item-click-then-member-key",true,true,[&]{H::click(50,33);H::tap(SDLK_F2);}),K{"key:50","key:257"},"click and key order");
 // The held press shows the item under way, and the label of each portrait
 // once. The loop only draws while a button is down, so the views drive it.
 const auto shown=play("item-drag-views",true,false,[&](H &h){if(h.stage==0){press(50,24);move(100,100);}else if(h.stage==6)h.quit();},{},
  [&](H &h,int portrait){h.check(h.delivered.empty(),"a held item acted");if(portrait<0)move(12,160);else if(!portrait)move(50,160);else release(50,160);});
 expect(shown,K{"drop:71>1"},"a slow drag");
 if(shown.drags!=std::vector<std::pair<std::uint64_t,int>>{{71,-1},{71,0},{71,1}})throw std::runtime_error("item drag views");
 // Everything that ends a drag without a drop.
 const auto ended=[&](const char *name,const std::function<void(H &)> &end){
  expect(play(name,true,false,[&](H &h){if(h.stage==0){press(50,24);move(50,160);}else if(h.stage==6)h.quit();},{},
   [&](H &h,int){end(h);release(50,160);}),K{},name);
 };
 ended("item-drag-Escape",[](H &){H::tap(SDLK_ESCAPE);});
 ended("item-drag-focus-loss",[](H &){SDL_Event e{};e.type=SDL_WINDOWEVENT;e.window.event=SDL_WINDOWEVENT_FOCUS_LOST;SDL_PushEvent(&e);});
 ended("item-drag-new-dialog",[&](H &h){++h.context;});
 ended("item-drag-item-gone",[&](H &h){h.dialog=list(81);});
 ended("item-drag-switch-to-Original",[](H &){H::key(SDLK_F11,SDL_KEYDOWN,0,99,KMOD_LSHIFT);H::key(SDLK_F11,SDL_KEYUP);});
 // Double click: the same item, twice, within half a second.
 const auto twice=[&](const char *name,int secondY,Uint32 gap,bool keyBetween,K actions){
  expect(play(name,true,false,[&](H &h){
   if(h.stage==0){press(50,24,100);release(50,24,100);}
   else if(h.stage==3 && keyBetween)H::tap(SDLK_ESCAPE,100);
   else if(h.stage==6){press(50,secondY,100+gap);release(50,secondY,100+gap);}
   else if(h.stage==12)h.quit();
  }),actions,name);
 };
 twice("item-double-click",24,500,false,K{"key:49","double:71"});
 twice("item-two-slow-clicks",24,501,false,K{"key:49","key:49"});
 twice("item-clicks-on-two-items",33,200,false,K{"key:49","key:50"});
 twice("item-key-between-clicks",24,200,true,K{"key:49","key:27","key:49"});
 // Both clicks in one batch: a list that queues its presses gets both; one that
 // keeps a single press gets the double click alone.
 expect(once("item-double-click-in-one-batch",true,false,[&]{H::click(50,24);H::click(50,24);}),K{"double:71"},"double click in one batch");
 expect(once("item-double-click-queued",true,true,[&]{H::click(50,24);H::click(50,24);}),K{"key:49","double:71"},"queued double click");
 expect(once("item-clicks-in-one-batch",true,false,[&]{H::click(50,24);H::click(50,33);}),K{"key:49"},"two items in one batch");
 expect(once("item-click-then-button",true,false,[&]{H::click(50,24);H::click(240,80);}),K{"key:49"},"an item and a button in one batch");
 expect(once("item-second-press-given-up",true,false,[&]{H::click(50,24);press(50,24);move(50,160);H::click(50,160,SDL_BUTTON_RIGHT);release(50,160);}),
  K{"key:49"},"a second button gives up the second press");
 for(const bool queued:{false,true})
  expect(once("item-double-click-then-Original",true,queued,[&]{H::click(50,24);H::click(50,24);H::key(SDLK_F11,SDL_KEYDOWN,0,99,KMOD_LSHIFT);H::key(SDLK_F11,SDL_KEYUP);}),
   queued?K{"key:49"}:K{},"a gesture does not cross into Original");
 // The details opened behind queued input are read again once it has run.
 const auto behind=play("item-details-behind-the-queue",true,true,[&](H &h){
  if(h.stage==0){H::click(50,24);H::tap(SDLK_2);H::click(50,33,SDL_BUTTON_RIGHT);}else if(h.stage==8)h.quit();});
 expect(behind,K{"key:49","key:50"},"details behind the queue");
 // Read when opened and again after each of the two inputs.
 if(behind.details.size()<3 || behind.details.front()!=std::pair<std::uint64_t,int>{72,-1})throw std::runtime_error("details behind the queue were not read again");
 expect(play("item-triple-click",true,false,[&](H &h){
  if(h.stage==0 || h.stage==5 || h.stage==10){press(50,24,100+h.stage);release(50,24,100+h.stage);}else if(h.stage==15)h.quit();
 }),K{"key:49","double:71","key:49"},"triple click");
 // Right button: the details take every key and click, and change nothing.
 const auto details=play("item-details",true,false,[&](H &h){
  if(h.stage==0)H::click(50,33,SDL_BUTTON_RIGHT);
  else if(h.stage==3)H::click(50,160);        // Another member.
  else if(h.stage==5)H::tap(SDLK_F1);
  else if(h.stage==7)H::tap(SDLK_2);          // Taken by the window.
  else if(h.stage==9)H::tap(SDLK_ESCAPE);     // Closes it and nothing else.
  else if(h.stage==12)H::click(50,33,SDL_BUTTON_RIGHT);
  else if(h.stage==14)H::click(240,80);       // So does a click elsewhere.
  else if(h.stage==17){h.check(h.delivered.empty(),"the details window let input through");H::tap(SDLK_2,100);}
  else if(h.stage==20)h.quit();
 });
 expect(details,K{"key:50"},"details window");
 if(details.details!=std::vector<std::pair<std::uint64_t,int>>{{72,-1},{72,1},{72,0},{72,-1}})throw std::runtime_error("item details views");
 // A shop's rows are looked at, not dragged; without rows nothing changes.
 const auto shop=once("shop-item-drag",true,false,[&]{drag(50,24,50,160);},list(71,false));
 expect(shop,K{"key:49"},"a shop's press acts at once");
 DialogInput bare=*list(71);bare.items.clear();
 expect(once("no-item-rows",true,false,[&]{H::click(50,24,SDL_BUTTON_RIGHT);},std::make_shared<const DialogInput>(bare)),K{"key:49"},"dialog without item rows");
 // Input that is not ready yet is refused exactly like the click it could be.
 expect(play("item-press-before-ready",true,false,[&](H &h){
  if(h.stage==0){h.ready=false;drag(50,24,50,160);H::click(50,24,SDL_BUTTON_RIGHT);}
  else if(h.stage==4)h.ready=true;else if(h.stage==8)h.quit();
 }),K{},"press before the list is ready");
}

// M124 Part D: rows whose second click casts, Info, the wheel and the scroll
// box. The list is whatever the dialog declares; the window sends one action.
void scrollLists(){
 using H=QueueHarness;using K=std::vector<std::string>;
 const auto mouse=[](Uint32 type,int x,int y,Uint8 button=SDL_BUTTON_LEFT,Uint32 stamp=100){
  SDL_Event event{};event.type=type;event.button.button=button;event.button.timestamp=stamp;
  sdl_mouse_test::position(event.button,x,y,H::mouseAspect);
  if(SDL_PeepEvents(&event,1,SDL_ADDEVENT,0,0)!=1)throw std::runtime_error("scroll button");
 };
 const auto move=[](int x,int y){
  SDL_Event place{},event{};sdl_mouse_test::position(place.button,x,y,H::mouseAspect);
  event.type=SDL_MOUSEMOTION;event.motion.windowID=place.button.windowID;event.motion.x=place.button.x;event.motion.y=place.button.y;
  if(SDL_PushEvent(&event)!=1)throw std::runtime_error("scroll motion");
 };
 const auto press=[=](int x,int y){mouse(SDL_MOUSEBUTTONDOWN,x,y);};
 const auto release=[=](int x,int y){mouse(SDL_MOUSEBUTTONUP,x,y);};
 // Down is negative, as SDL has it; a flipped wheel says the opposite.
 const auto wheel=[](int y,bool flipped=false){
  SDL_Event event{};event.type=SDL_MOUSEWHEEL;event.wheel.y=y;event.wheel.direction=flipped?SDL_MOUSEWHEEL_FLIPPED:SDL_MOUSEWHEEL_NORMAL;
  if(SDL_PushEvent(&event)!=1)throw std::runtime_error("scroll wheel");
 };
 const auto spells=[](std::size_t count,std::size_t first,std::uint64_t id=9){
  DialogInput d;d.keys={'1','2','i','c',InputKey::Escape,InputKey::PageUp,InputKey::PageDown};
  d.hits={{40,30,180,38,'1'},{40,39,180,47,'2'},{187,35,198,73,InputKey::PageUp},{187,74,198,112,InputKey::PageDown},{261,108,285,128,'i'},{234,108,259,128,'c'}};
  ItemRow one{40,30,180,38,'1',100+first,false},two{40,39,180,47,'2',101+first,false};one.doubleClick=two.doubleClick=true;
  d.items={one,two};d.details=DialogInput::Details{'i',101+first};d.list=ScrollList{id,188,37,197,111,first,count};
  return std::make_shared<const DialogInput>(d);
 };
 struct Seen {K actions;std::vector<std::size_t> shown;std::vector<std::uint64_t> details;};
 const auto play=[&](const char *name,bool enhanced,std::shared_ptr<const DialogInput> dialog,const std::function<void(H &)> &script,
   const std::function<void(H &,std::size_t)> &dragging={},const std::function<void(H &)> &onKey={}) {
  Seen seen;H h;h.ready=true;h.queueable=false;h.dialog=dialog;
  SdlWindow::useInterfaceMode(enhanced?InterfaceMode::Enhanced:InterfaceMode::Original);
  h.observeAction=[&](const PlayerAction &action){
   if(const auto *item=std::get_if<ItemGestureAction>(&action))seen.actions.push_back("double:"+std::to_string(item->item));
   else if(const auto *scroll=std::get_if<ListScrollAction>(&action)) {
    seen.actions.push_back("scroll:"+std::to_string(scroll->list)+":"+std::to_string(scroll->first));h.dialog=spells(h.dialog->list->count,scroll->first,scroll->list);
   } else if(const auto *key=std::get_if<DialogKeyAction>(&action)){seen.actions.push_back("key:"+std::to_string(key->key));if(onKey)onKey(h);}
   else seen.actions.push_back("other");
  };
  h.extend=[&](auto &handler){
   handler.listPicture=[&](std::uint64_t list,std::size_t first,const IndexedFrame &)->std::optional<EnhancedPicture>{
    if(!h.dialog || !h.dialog->list || h.dialog->list->id!=list)return {};
    seen.shown.push_back(first);if(dragging)dragging(h,first);return EnhancedPicture{{2,1,{~0u,~0u}},188,40};};
   handler.itemDetails=[&](std::uint64_t item,std::optional<unsigned> portrait)->std::optional<ItemDetailsView>{
    if(portrait)return {};
    seen.details.push_back(item);ItemDetailsView view;view.window={2,2,{1,2,3,4}};return view;};
  };
  h.run(name,script);SdlWindow::useInterfaceMode(InterfaceMode::Original);return seen;
 };
 const auto expect=[](const Seen &seen,K actions,const std::string &what){
  if(seen.actions==actions)return;
  std::string text="spell list: "+what+":";for(const auto &action:seen.actions)text+=" "+action;throw std::runtime_error(text);
 };
 const auto once=[&](const char *name,bool enhanced,std::shared_ptr<const DialogInput> dialog,const std::function<void()> &events){
  return play(name,enhanced,dialog,[&](H &h){if(h.stage==0)events();else if(h.stage==10)h.quit();});
 };
 // Clicks and Info.
 expect(once("spell-click",true,spells(39,0),[&]{H::click(60,34);}),K{"key:49"},"click");
 expect(once("spell-drag-is-a-click",true,spells(39,0),[&]{press(60,34);move(60,160);release(60,160);}),K{"key:49"},"a spell is not dragged");
 expect(once("spell-double-click",true,spells(39,0),[&]{H::click(60,43);H::click(60,43);}),K{"double:101"},"double click");
 expect(play("spell-double-click-later",true,spells(39,0),[&](H &h){if(h.stage==0 || h.stage==5)H::click(60,43);else if(h.stage==12)h.quit();}),K{"key:50","double:101"},"double click after the first was seen");
 expect(once("spell-double-click-in-Original",false,spells(39,0),[&]{H::click(60,43);H::click(60,43);}),K{"key:50"},"Original");
 for(const bool key:{false,true}) {
  const auto info=play(key?"spell-info-key":"spell-info-button",true,spells(39,0),[&](H &h){
   if(h.stage==0){if(key)H::tap(SDLK_i,100);else H::click(270,115);}
   else if(h.stage==4){wheel(-1);H::click(60,160);} // The wheel is the window's too; the click closes it.
   else if(h.stage==8)H::tap(SDLK_c,100);
   else if(h.stage==12)h.quit();});
  expect(info,K{"key:99"},"Info");if(info.details!=std::vector<std::uint64_t>{101})throw std::runtime_error("Info shows the marked spell once");
 }
 {
  const auto info=once("spell-info-right-click",true,spells(39,0),[&]{H::click(60,34,SDL_BUTTON_RIGHT);});
  expect(info,K{},"right click");if(info.details!=std::vector<std::uint64_t>{100})throw std::runtime_error("a right click shows its spell");
 }
 // The same spell, on another row since the list moved: two clicks.
 const auto movedBetween=[&](const char *name,const std::function<void()> &movement,std::size_t to,K actions){
  auto start=std::make_shared<DialogInput>(*spells(39,0));start->items[1].item=500;
  expect(play(name,true,start,[&](H &h){
   if(h.stage==0){H::click(60,43);if(movement)movement();}
   else if(h.stage==4){auto now=std::make_shared<DialogInput>(*spells(39,to));now->items[0].item=500;now->items[1].item=501;h.dialog=now;}
   else if(h.stage==6)H::click(60,34);
   else if(h.stage==12)h.quit();}),actions,name);
 };
 movedBetween("spell-row-moved",{},1,K{"key:50","key:49"});
 movedBetween("spell-row-moved-by-the-wheel",[&]{wheel(-1);},3,K{"key:50","scroll:9:3","key:49"});
 expect(play("spell-wheel-between-clicks",true,spells(39,0),[&](H &h){
  if(h.stage==0){H::click(60,43);wheel(-1);wheel(1);}else if(h.stage==4)H::click(60,43);else if(h.stage==12)h.quit();}),K{"key:50","key:50"},"the wheel between two clicks");
 expect(play("spell-info-held",true,spells(39,0),[&](H &h){if(h.stage==0){H::key(SDLK_i,SDL_KEYDOWN,1,100);H::key(SDLK_i,SDL_KEYUP,0,100);}else if(h.stage==4)H::tap(SDLK_c,100);else if(h.stage==8)h.quit();}),K{"key:99"},"a repeated Info key opens nothing");
 {   // Without a spell to explain, I is an ordinary key of the game.
  DialogInput none=*spells(0,0);none.items.clear();none.details.reset();
  expect(once("spell-info-without-a-spell",true,std::make_shared<const DialogInput>(none),[&]{H::tap(SDLK_i,100);}),K{"key:105"},"nothing to explain");
 }
 // The wheel: three rows a step, one action for what arrives together.
 expect(once("wheel-down",true,spells(39,0),[&]{wheel(-1);}),K{"scroll:9:3"},"one step");
 expect(once("wheel-up",true,spells(39,20),[&]{wheel(1);}),K{"scroll:9:17"},"one step up");
 expect(once("wheel-flipped",true,spells(39,20),[&]{wheel(1,true);}),K{"scroll:9:23"},"a flipped wheel");
 expect(once("wheel-together",true,spells(39,0),[&]{wheel(-1);wheel(-2);wheel(-1);}),K{"scroll:9:12"},"four steps");
 expect(once("wheel-back-and-forth",true,spells(39,5),[&]{wheel(-1);wheel(1);}),K{},"no movement");
 expect(once("wheel-end",true,spells(39,28),[&]{wheel(-5);}),K{"scroll:9:29"},"the end of the list");
 expect(once("wheel-past-the-end",true,spells(39,29),[&]{wheel(-5);}),K{},"already at the end");
 expect(once("wheel-top",true,spells(39,1),[&]{wheel(4);}),K{"scroll:9:0"},"the top of the list");
 expect(once("wheel-huge",true,spells(39,0),[&]{wheel(-2147483647);}),K{"scroll:9:29"},"a huge step");
 expect(once("wheel-eleven",true,spells(11,0),[&]{wheel(-1);}),K{"scroll:9:1"},"a list of eleven");
 expect(once("wheel-short",true,spells(10,0),[&]{wheel(-1);}),K{},"a list that fits");
 expect(once("wheel-in-Original",false,spells(39,0),[&]{wheel(-1);}),K{},"Original");
 {DialogInput none=*spells(39,0);none.list.reset();expect(once("wheel-elsewhere",true,std::make_shared<const DialogInput>(none),[&]{wheel(-1);}),K{},"another window");}
 expect(play("wheel-before-ready",true,spells(39,0),[&](H &h){
  if(h.stage==0)wheel(-1);else if(h.stage==3){h.ready=false;wheel(-1);}else if(h.stage==5)wheel(-1);else if(h.stage==7)h.ready=true;else if(h.stage==12)h.quit();}),K{"scroll:9:3","scroll:9:9"},"steps wait for the list");
 // Another member's list, not on screen yet: in the batch of its key, or later.
 expect(play("wheel-with-another-members-key",true,spells(39,0),[&](H &h){
  if(h.stage==0){H::tap(SDLK_1,100);wheel(-1);}else if(h.stage==12)h.quit();},{},[&](H &h){h.dialog=spells(39,0,10);}),K{"key:49"},"a step behind another member's key");
 expect(play("wheel-before-the-next-list",true,spells(39,0),[&](H &h){
  if(h.stage==0)wheel(-1);else if(h.stage==3){h.dialog=spells(39,0,10);h.ready=false;wheel(-1);}else if(h.stage==6)h.ready=true;else if(h.stage==12)h.quit();}),K{"scroll:9:3"},"a step before the next list is on screen");
 expect(play("wheel-list-gone",true,spells(39,0),[&](H &h){
  if(h.stage==0){wheel(-1);}else if(h.stage==3){h.ready=false;wheel(-1);}else if(h.stage==5){h.dialog=spells(39,0,10);h.ready=true;}else if(h.stage==10)h.quit();}),K{"scroll:9:3"},"steps for another list");
 // Page Down stops at tens, past the last place of the box.
 expect(once("wheel-down-past-the-last-place",true,spells(11,10),[&]{wheel(-1);}),K{},"down never goes up");
 expect(once("wheel-up-past-the-last-place",true,spells(39,30),[&]{wheel(1);}),K{"scroll:9:27"},"up from the last page");
 expect(once("wheel-then-Original",true,spells(39,0),[&]{wheel(-1);H::key(SDLK_F11,SDL_KEYDOWN,0,99,KMOD_LSHIFT);H::key(SDLK_F11,SDL_KEYUP);}),K{},"a step does not cross into Original");
 // The box: from the middle to the ends, in a picture until the release.
 const ScrollList box{9,188,37,197,111,10,39};const int at=box.boxTop(10)+3;
 const auto drag=[&](const char *name,std::size_t count,std::size_t first,int from,int to,K actions){
  const auto seen=once(name,true,spells(count,first),[&]{press(192,from);move(192,to);release(192,to);});expect(seen,actions,name);
 };
 drag("box-to-the-end",39,10,at,190,K{"scroll:9:29"});
 drag("box-to-the-top",39,10,at,2,K{"scroll:9:0"});
 drag("box-not-moved",39,10,at,at,K{});
 drag("box-eleven",11,0,40,111,K{"scroll:9:1"});
 drag("box-past-the-last-place",11,10,80,80,K{});
 drag("box-past-the-last-place-moved",39,30,105,2,K{"scroll:9:0"});
 for(int y=37;y<111;++y){   // Every row of the box takes hold, whatever the track has there.
  std::size_t first=0;while(first<29 && !(y>=ScrollList{9,188,37,197,111,first,39}.boxTop(first) && y<ScrollList{9,188,37,197,111,first,39}.boxTop(first)+box.boxHeight()))++first;
  if(y==73 || y==74 || y==72)drag("box-over-the-gap",39,first,y,190,K{"scroll:9:29"});
 }
 drag("track-below-the-box",39,0,100,100,K{"key:"+std::to_string(InputKey::PageDown)});
 drag("track-of-a-short-list",10,0,40,40,K{"key:"+std::to_string(InputKey::PageUp)});
 expect(once("box-in-Original",false,spells(39,10),[&]{press(192,at);release(192,at);}),K{"key:"+std::to_string(at<74?InputKey::PageUp:InputKey::PageDown)},"Original track");
 for(std::size_t count=11;count<=39;++count)for(std::size_t first=0;first<=count-10;++first) {
  const ScrollList list{1,188,37,197,111,first,count};const int top=list.boxTop(first);
  if(top<37 || top+list.boxHeight()>111 || list.rowAt(top)!=first)throw std::runtime_error("scroll box of "+std::to_string(count)+" at "+std::to_string(first));
 }
 const auto slow=play("box-pictures",true,spells(39,10),[&](H &h){if(h.stage==0){press(192,at);move(192,at+20);}else if(h.stage==8)h.quit();},
  [&](H &h,std::size_t first){h.check(h.delivered.empty(),"a held box acted");if(first>10 && first<29)move(192,190);else if(first==29)release(192,190);});
 expect(slow,K{"scroll:9:29"},"a slow drag");
 if(slow.shown.size()!=2 || slow.shown.back()!=29)throw std::runtime_error("scroll pictures "+std::to_string(slow.shown.size()));
 const auto ended=[&](const char *name,const std::function<void(H &)> &end){
  expect(play(name,true,spells(39,10),[&](H &h){if(h.stage==0){press(192,at);move(192,at+20);}else if(h.stage==8)h.quit();},
   [&](H &h,std::size_t){end(h);release(192,at+20);}),K{},name);
 };
 ended("box-Escape",[](H &){H::tap(SDLK_ESCAPE);});
 ended("box-focus-loss",[](H &){SDL_Event e{};e.type=SDL_WINDOWEVENT;e.window.event=SDL_WINDOWEVENT_FOCUS_LOST;SDL_PushEvent(&e);});
 ended("box-second-button",[](H &){H::click(60,34,SDL_BUTTON_RIGHT);});
 ended("box-new-dialog",[](H &h){++h.context;});
 ended("box-another-list",[&](H &h){h.dialog=spells(39,10,10);});
 ended("box-switch-to-Original",[](H &){H::key(SDLK_F11,SDL_KEYDOWN,0,99,KMOD_LSHIFT);H::key(SDLK_F11,SDL_KEYUP);});
 expect(play("box-wheel-while-held",true,spells(39,10),[&](H &h){if(h.stage==0){press(192,at);wheel(-1);move(192,190);release(192,190);}else if(h.stage==8)h.quit();}),K{"scroll:9:29"},"the wheel while the box is held");
 {   // The star names its spell; Shift+F11 before its turn drops it.
  const auto star=[&](const char *name,bool leave){
   Seen seen;H h;h.ready=!leave;h.queueable=true;h.screen=MainScreen::Exploration;SdlWindow::useInterfaceMode(InterfaceMode::Enhanced);
   h.observeAction=[&](const PlayerAction &action){const auto *spell=std::get_if<RepeatSpellAction>(&action);seen.actions.push_back(spell?"star:"+std::to_string(spell->spell):"other");};
   auto controls=std::make_shared<EnhancedControls>();
   controls->buttons.push_back({296,139,311,149,RepeatSpellAction{77},{{1,1,{~0u}},296,139},"Repeat","",{}});
   h.extend=[&](auto &handler){handler.enhancedControls=[controls](const IndexedFrame &,const InputContext &){return std::shared_ptr<const EnhancedControls>(controls);};};
   h.run(name,[&](H &h){
    if(h.stage==1)H::click(300,144);
    else if(h.stage==4 && leave){H::key(SDLK_F11,SDL_KEYDOWN,0,99,KMOD_LSHIFT);H::key(SDLK_F11,SDL_KEYUP);}
    else if(h.stage==6)h.ready=true;else if(h.stage==12)h.quit();});
   SdlWindow::useInterfaceMode(InterfaceMode::Original);return seen;
  };
  expect(star("star",false),K{"star:77"},"star");
  expect(star("star-then-Original",true),K{},"a queued star does not cross into Original");
 }
}

// M124 Part B: a damage number stays for a second of the presentation clock,
// gives way to the next one on its victim and never covers a dialog.
void damageNumbers(){
 using H=QueueHarness;
 struct Seen {std::uint64_t clock;bool monster,portrait;std::uint32_t color,above;};
 const auto number=[](std::uint64_t victim,bool portrait,std::uint32_t color=0xffffffffu){
  DamageNumberView v;v.victim=victim;v.portrait=portrait;v.image={8,8,std::vector<std::uint32_t>(64,color)};
  v.x=100;v.y=60;return v;
 };
 const auto play=[&](const char *name,bool enhanced,const std::function<void(H &,DamageNumberViews &)> &script,std::vector<bool> *asked=nullptr,bool hideCursor=false){
  std::vector<Seen> seen;DamageNumberViews views;views.portraits={{2,24,155}};H h;h.ready=true;
  SdlWindow::useInterfaceMode(enhanced?InterfaceMode::Enhanced:InterfaceMode::Original);
  h.extend=[&](auto &handler){
   handler.damageNumbers=[&](bool wanted){if(asked)asked->push_back(wanted);auto result=views;views.added.clear();return result;};
   if(hideCursor)handler.inputContext=[&,base=handler.inputContext](const auto &p){auto context=base(p);context.hideCursor=true;return context;};
  };
  beforePresent=[&](SDL_Renderer *renderer){
   int ww,wh,ow,oh;SDL_GetWindowSize(sdl_mouse_test::window(),&ww,&wh);SDL_GetRendererOutputSize(renderer,&ow,&oh);
   const auto at=[&](int x,int y){
    const auto p=frameToWindow(x,y,ww,wh,ow,oh,320,200,PictureAspect::FourThree);std::uint32_t pixel=0;
    const SDL_Rect one{p->first*ow/ww,p->second*oh/wh,1,1};
    if(SDL_RenderReadPixels(renderer,&one,SDL_PIXELFORMAT_ARGB8888,&pixel,4)!=0)throw std::runtime_error("damage number pixel");
    return pixel&0xffffffu;
   };
   const auto monster=at(104,64),portrait=at(24,159);seen.push_back({h.clock,monster!=0,portrait!=0,monster,at(104,56)});
  };
  const auto stop=[]{beforePresent={};SdlWindow::useInterfaceMode(InterfaceMode::Original);};
  try {h.run(name,[&](H &harness){script(harness,views);if(harness.stage==30)harness.quit();});} catch(...) {stop();throw;}
  stop();return seen;
 };
 const auto count=[](const std::vector<Seen> &seen,bool Seen::*what){return std::count_if(seen.begin(),seen.end(),[&](const Seen &s){return s.*what;});};
 const auto expect=[](bool value,const char *what){if(!value)throw std::runtime_error(std::string("damage numbers: ")+what);};
 std::vector<bool> asked;
 const auto shown=play("damage-numbers",true,[&](H &h,DamageNumberViews &v){if(h.stage==3)v.added={number(1,false),number(2,true)};},&asked);
 const auto lasts=[&](const std::vector<Seen> &seen,bool Seen::*what){
  std::uint64_t first=0,last=0;for(const auto &s:seen)if(s.*what){if(!first)first=s.clock;last=s.clock;}return first?last-first+100000000:0;};
 expect(lasts(shown,&Seen::monster)==1000000000 && lasts(shown,&Seen::portrait)==1000000000,"they last one second");
 expect(!asked.empty() && std::all_of(asked.begin(),asked.end(),[](bool value){return value;}),"the Enhanced interface asks for them");
 // The next number of a victim replaces it and starts its own second.
 const auto replaced=play("damage-number-replaced",true,[&](H &h,DamageNumberViews &v){
  if(h.stage==3)v.added={number(1,false)};if(h.stage==8)v.added={number(1,false,0xffff0000u),number(2,true)};});
 std::vector<std::uint32_t> colors;for(const auto &s:replaced)if(s.monster && (colors.empty() || colors.back()!=s.color))colors.push_back(s.color);
 expect(colors==std::vector<std::uint32_t>{0xffffff,0xff0000} && lasts(replaced,&Seen::monster)==1500000000,"a new number replaces the last");
 // Another view of the party ends the monsters' numbers only.
 const auto moved=play("damage-number-after-a-step",true,[&](H &h,DamageNumberViews &v){
  if(h.stage==3)v.added={number(1,false),number(2,true)};if(h.stage==6)v.place=7;});
 expect(lasts(moved,&Seen::monster)==300000000 && lasts(moved,&Seen::portrait)==1000000000,"a step leaves the monster behind");
 // A window that waits hides them; the portraits stay when it is not over them.
 DialogInput waiting;waiting.anyKey=true;
 for(const bool scene:{false,true})for(const bool clear:{false,true}) {
  const auto hidden=play("damage-numbers-under-a-dialog",true,[&](H &h,DamageNumberViews &v){
   v.sceneClear=scene;v.portraitsClear=clear;h.dialog=std::make_shared<const DialogInput>(waiting);if(h.stage==3)v.added={number(1,false),number(2,true)};});
  expect(bool(count(hidden,&Seen::monster))==scene && bool(count(hidden,&Seen::portrait))==clear,"a dialog that waits");
 }
 // One that no one could see yet starts its second when the window closes.
 const auto late=play("damage-numbers-after-a-dialog",true,[&](H &h,DamageNumberViews &v){
  if(h.stage==3)v.added={number(1,false),number(2,true)};
  h.dialog=h.stage<16?std::make_shared<const DialogInput>(waiting):nullptr;});
 expect(lasts(late,&Seen::monster)==1000000000 && lasts(late,&Seen::portrait)==1000000000,"a covered number waits to be seen");
 // The number follows its member, and leaves with the member.
 const auto exchanged=play("damage-number-of-a-moving-member",true,[&](H &h,DamageNumberViews &v){
  if(h.stage==3){v.portraits={{2,200,155}};v.added={number(2,true)};}
  if(h.stage==5)v.portraits={{2,24,155}};if(h.stage==8)v.portraits={{3,24,155}};});
 expect(lasts(exchanged,&Seen::portrait)==300000000,"a number stays with its member");
 // Two monsters side by side: the second number goes above the first.
 const auto beside=play("damage-numbers-side-by-side",true,[&](H &h,DamageNumberViews &v){
  if(h.stage==3){v.added={number(1,false),number(3,false,0xffff0000u)};}});
 expect(count(beside,&Seen::monster)>0 && std::all_of(beside.begin(),beside.end(),[](const Seen &s){return !s.monster || (s.color==0xffffff && s.above==0xff0000);}),"numbers cover each other");
 const auto animation=play("damage-numbers-in-an-animation",true,[&](H &h,DamageNumberViews &v){
  h.dialog=std::make_shared<const DialogInput>();if(h.stage==3)v.added={number(1,false),number(2,true)};});
 expect(count(animation,&Seen::monster) && count(animation,&Seen::portrait),"an animation is not a dialog that waits");
 const auto scene=play("damage-numbers-without-the-pointer",true,[&](H &h,DamageNumberViews &v){v.sceneClear=v.portraitsClear=true;if(h.stage==3)v.added={number(1,false),number(2,true)};},nullptr,true);
 expect(!count(scene,&Seen::monster) && !count(scene,&Seen::portrait),"scenes that hide the pointer");
 // The Original interface forgets them, and so does the switch.
 asked.clear();
 const auto original=play("damage-numbers-in-Original",false,[&](H &h,DamageNumberViews &v){if(h.stage==3)v.added={number(1,false),number(2,true)};},&asked);
 expect(!count(original,&Seen::monster) && !count(original,&Seen::portrait) && !asked.empty() && std::none_of(asked.begin(),asked.end(),[](bool value){return value;}),"none in the Original interface");
 const auto switched=play("damage-numbers-then-Original",true,[&](H &h,DamageNumberViews &v){
  if(h.stage==3)v.added={number(1,false),number(2,true)};
  if(h.stage==6 || h.stage==8){H::key(SDLK_F11,SDL_KEYDOWN,0,99,KMOD_LSHIFT);H::key(SDLK_F11,SDL_KEYUP);}});
 expect(lasts(switched,&Seen::monster)<=400000000 && lasts(switched,&Seen::portrait)<=400000000,"the switch clears them");
 SdlWindow::useDamageNumbers(false);asked.clear();
 const auto off=play("damage-numbers-turned-off",true,[&](H &h,DamageNumberViews &v){if(h.stage==3)v.added={number(1,false)};},&asked);
 SdlWindow::useDamageNumbers(true);
 expect(!count(off,&Seen::monster) && std::none_of(asked.begin(),asked.end(),[](bool value){return value;}),"the setting turns them off");
}

// M124 Part C: the added buttons take a click as the screen's own do, the
// clicks a screen ignores become its key, and a hint names what the pointer
// rests on. Original has none of it.
void enhancedControls(){
 using H=QueueHarness;
 struct Seen {bool drawn=false,pressed=false,hint=false;std::uint64_t firstHint=0;};
 bool hintNow=false,hintOpen=false,hintAfter=false;
 const auto picture=[](int x,int y,int w,int h,std::uint32_t color){return EnhancedPicture{{w,h,std::vector<std::uint32_t>(std::size_t(w)*h,color)},x,y};};
 const auto made=[&](bool elsewhere=false){
  auto c=std::make_shared<EnhancedControls>();c->pictures.push_back(picture(100,60,20,20,0xff00ff00u));
  c->buttons.push_back({100,60,120,80,WaitAction{},picture(100,60,20,20,0xffff0000u),"Wait","w"});
  if(elsewhere)c->elsewhere=DialogKeyAction{InputKey::Escape};return c;
 };
 const auto play=[&](const char *name,bool enhanced,std::shared_ptr<const EnhancedControls> controls,const std::function<void(H &)> &script,
   const std::string &actions,const std::function<void(SdlWindow::FrameUpdateHandler &)> &extend={}){
  Seen seen;H h;h.ready=true;SdlWindow::useInterfaceMode(enhanced?InterfaceMode::Enhanced:InterfaceMode::Original);
  h.extend=[&](auto &handler){
   handler.enhancedControls=[&](const IndexedFrame &,const InputContext &){return controls;};
   handler.mouseHint=[&](int x,int y,const IndexedFrame &,const InputContext &)->std::optional<MouseHint>{
    if(x<100 || x>=120 || y<60 || y>=80)return {};return MouseHint{100,60,120,80,picture(60,40,20,10,0xff0000feu)};};
   handler.cursorImage=[]{IndexedFrame image;image.width=image.height=2;image.pixels={1,1,1,1};return image;};
   if(extend)extend(handler);
  };
  beforePresent=[&](SDL_Renderer *renderer){
   int ww,wh,ow,oh;SDL_GetWindowSize(sdl_mouse_test::window(),&ww,&wh);SDL_GetRendererOutputSize(renderer,&ow,&oh);
   const auto at=[&](int x,int y){
    const auto p=frameToWindow(x,y,ww,wh,ow,oh,320,200,PictureAspect::FourThree);std::uint32_t pixel=0;
    const SDL_Rect one{p->first*ow/ww,p->second*oh/wh,1,1};
    if(SDL_RenderReadPixels(renderer,&one,SDL_PIXELFORMAT_ARGB8888,&pixel,4)!=0)throw std::runtime_error("enhanced control pixel");return pixel&0xffffffu;};
   const auto control=at(102,62),hint=at(64,44);
   seen.drawn|=control==0x00ff00;seen.pressed|=control==0xff0000;
   hintNow=hint==0x0000fe;
   if(hint==0x0000fe && !seen.hint){seen.hint=true;seen.firstHint=h.clock;}
  };
  const auto stop=[]{beforePresent={};SdlWindow::useInterfaceMode(InterfaceMode::Original);};
  try {h.run(name,[&](H &harness){script(harness);if(harness.stage==20)harness.quit();});} catch(...) {stop();throw;}
  stop();const std::string got(h.delivered.begin(),h.delivered.end());
  if(got!=actions)throw std::runtime_error(std::string(name)+": actions are "+got);
  return seen;
 };
 const auto expect=[](bool value,const char *what){if(!value)throw std::runtime_error(std::string("enhanced controls: ")+what);};
 // Over the view, where the Original interface takes a click as Space.
 const auto once=[](int x,int y){return [x,y](H &h){h.screen=MainScreen::Exploration;if(h.stage==3)H::click(x,y);};};
 const auto pressed=play("enhanced-button",true,made(),once(110,70),".");
 expect(pressed.drawn && pressed.pressed,"a click presses the button");
 play("enhanced-button-right",true,made(),[](H &h){h.screen=MainScreen::Exploration;if(h.stage==3)H::click(110,70,SDL_BUTTON_RIGHT);},".");
 play("enhanced-button-beside",true,made(true),once(130,70)," ");
 const auto original=play("enhanced-button-in-Original",false,made(true),once(110,70)," ");
 expect(!original.drawn && !original.pressed && !original.hint,"the Original interface shows or takes one");
 // Over the game's own buttons, in the queue with their clicks, in order.
 play("enhanced-button-queue",true,made(),[](H &h){h.screen=MainScreen::Exploration;if(h.stage==2)h.ready=false;if(h.stage==3){H::click(110,70);H::click(247,85);H::click(110,70);}if(h.stage==6)h.ready=true;},".F.");
 // A window that waits: the button, and elsewhere its key.
 DialogInput window;window.keys={InputKey::Escape,'s'};window.hits={{150,60,170,80,'s'}};
 const auto dialog=std::make_shared<const DialogInput>(window);
 const auto asks=[&](int x,int y){return [&,x,y](H &h){h.dialog=dialog;h.queueable=false;if(h.stage==3)H::click(x,y);};};
 play("enhanced-button-in-a-window",true,made(true),asks(110,70),".");
 play("enhanced-click-elsewhere",true,made(true),asks(20,20),"E");
 play("enhanced-window-button",true,made(true),asks(160,70),"s");
 play("enhanced-click-ignored",true,made(false),asks(20,20),"");
 // Shift+F11 first: the click is the Original one again.
 play("enhanced-switch-then-click",true,made(true),[](H &h){h.screen=MainScreen::Exploration;
  if(h.stage==3){H::key(SDLK_F11,SDL_KEYDOWN,0,99,KMOD_LSHIFT);H::key(SDLK_F11,SDL_KEYUP);}if(h.stage==6)H::click(110,70);}," ");
 // Released, but not sent yet when the switch comes in the same batch.
 const auto flip=[]{H::key(SDLK_F11,SDL_KEYDOWN,0,99,KMOD_LSHIFT);H::key(SDLK_F11,SDL_KEYUP);};
 play("enhanced-click-then-switch",true,made(true),[&](H &h){h.dialog=dialog;h.queueable=false;if(h.stage==3){H::click(110,70);flip();}},"");
 play("enhanced-elsewhere-then-switch",true,made(true),[&](H &h){h.dialog=dialog;h.queueable=false;if(h.stage==3){H::click(20,20);flip();}},"");
 play("enhanced-window-button-then-switch",true,made(true),[&](H &h){h.dialog=dialog;h.queueable=false;if(h.stage==3){H::click(160,70);flip();}},"s");
 play("enhanced-queued-then-switch",true,made(),[&](H &h){h.screen=MainScreen::Exploration;if(h.stage==2)h.ready=false;
  if(h.stage==3){H::click(110,70);H::click(247,85);flip();}if(h.stage==6)h.ready=true;},"F");
 // Wait has the ten places of its key; the screen's own buttons keep five.
 play("enhanced-queue-room",true,made(),[&](H &h){h.screen=MainScreen::Exploration;if(h.stage==2)h.ready=false;
  if(h.stage==3){for(int n=0;n<7;++n)H::click(247,85);for(int n=0;n<7;++n)H::click(110,70);}if(h.stage==4)h.ready=true;if(h.stage==20)h.stage=21;if(h.stage==40)H::quit();},"FFFFF.....");
 // A window whose picture has no button yet: a click where it will be does
 // nothing, instead of what the original does there.
 {
  std::shared_ptr<const EnhancedControls> table;DialogInput page;page.anyKey=page.anyClick=true;const auto notice=std::make_shared<const DialogInput>(page);const auto ready=made();
  play("enhanced-button-not-drawn-yet",true,{},[&](H &h){h.dialog=notice;h.queueable=false;
   if(h.stage==3)h.duringPresentation=[&]{h.duringPresentation={};H::click(110,70);table=ready;};},"",
   [&](auto &handler){handler.enhancedControls=[&](const IndexedFrame &,const InputContext &){return table;};});
 }
 // The Russian exchange of two attributes: its buttons do nothing in the
 // Original interface and choose the attribute in Enhanced.
 auto russian=std::make_shared<XeenKeyboard>();russian->sets["CREATE_EXCHANGE"].clicks={{'s','x'}};
 DialogInput trade=window;trade.keySet="CREATE_EXCHANGE";const auto trading=std::make_shared<const DialogInput>(trade);
 const auto exchange=[&](H &h){h.dialog=trading;h.queueable=false;if(h.stage==3)H::click(160,70);};
 const auto keyboard=[&](auto &handler){handler.keyboard=russian;};
 play("enhanced-exchange",true,made(),exchange,"s",keyboard);
 play("enhanced-exchange-Original",false,made(),exchange,"x",keyboard);
 // Pages without a mouse: one click is one key, and none where none is taken.
 const auto page=[](auto &handler){handler.ignoreMouse=true;};
 play("enhanced-page-click",true,made(true),once(20,20),"E",page);
 play("enhanced-page-silent",true,made(false),once(20,20),"",page);
 play("enhanced-page-Original",false,made(true),once(20,20),"",page);
 static const auto pointAt=[](int x,int y){SDL_MouseButtonEvent at{};sdl_mouse_test::position(at,x,y);SDL_WarpMouseInWindow(sdl_mouse_test::window(),at.x,at.y);};
 // Hints: after half a second at rest, not while a button is held or off.
 const auto rest=[](int x,int y,unsigned until=100){return [=](H &h){if(h.stage<until)pointAt(x,y);};};
 const auto hint=play("enhanced-hint",true,made(),rest(110,70),"");
 expect(hint.hint && hint.firstHint>=600000000 && hint.firstHint<=900000000,"a hint after half a second");
 expect(!play("enhanced-hint-nowhere",true,made(),rest(20,20),"").hint,"a hint over nothing");
 expect(!play("enhanced-hint-Original",false,made(),rest(110,70),"").hint,"a hint in the Original interface");
 expect(!play("enhanced-hint-moving",true,made(),[&](H &h){pointAt(101+int(h.stage)%18,70);},"").hint,"a hint under a moving pointer");
 const auto moved=play("enhanced-hint-move",true,made(),[&](H &h){pointAt(h.stage<14?110:112,70);if(h.stage==14)hintOpen=hintNow;if(h.stage==16)hintAfter=hintNow;},"");
 expect(moved.hint && hintOpen && !hintAfter,"a move on the same button closes the hint");
 // Combat keeps the input context and gives the same place another button.
 const auto fight=play("enhanced-hint-combat",true,made(),[&](H &h){h.screen=h.stage<14?MainScreen::Exploration:MainScreen::Combat;pointAt(110,70);
  if(h.stage==14)hintOpen=hintNow;if(h.stage==16)hintAfter=hintNow;},"");
 expect(fight.hint && hintOpen && !hintAfter,"combat closes the exploration hint");
 SdlWindow::useMouseHints(false);const auto off=play("enhanced-hint-off",true,made(),rest(110,70),"");SdlWindow::useMouseHints(true);
 expect(!off.hint && off.drawn,"the setting turns only the hints off");
 // A failing provider leaves the Original screen, not a stopped game.
 play("enhanced-controls-failure",true,made(),once(110,70)," ",[](auto &handler){handler.enhancedControls=[](const IndexedFrame &,const InputContext &)->std::shared_ptr<const EnhancedControls>{throw std::runtime_error("test");};});
}

void mouseHitAreas(){
 struct Area {int l,t,r,b;PlayerAction exploration,combat;};
 const auto u=[](const char *s)->PlayerAction{return UnsupportedMainScreenAction{s};};
 const std::vector<Area> areas={
  {235,75,259,95,ShootAction{},QuickFightAction{}},{260,75,284,95,CastSpellAction{},CastSpellAction{}},
  {286,75,310,95,RestAction{},AttackAction{}},{235,96,259,116,BashAction{},UseItemAction{}},
  {260,96,284,116,DismissAction{},RevisitCompletedAction{}},{286,96,310,116,QuestsAction{},BlockAction{}},
  {235,117,259,137,MapAction{},QuickFightOptionsAction{}},{260,117,284,137,InfoAction{},InfoAction{}},
  {286,117,310,137,QuickReferenceAction{},QuickReferenceAction{}},
  {235,148,259,168,NavigationAction::TurnLeft,NavigationAction::TurnLeft},
  {260,148,284,168,NavigationAction::MoveForward,NavigationAction::MoveForward},
  {286,148,310,168,NavigationAction::TurnRight,NavigationAction::TurnRight},
  {235,169,259,189,NavigationAction::StrafeLeft,NavigationAction::StrafeLeft},{260,169,284,189,NavigationAction::MoveBackward,NavigationAction::MoveBackward},
  {286,169,310,189,NavigationAction::StrafeRight,NavigationAction::StrafeRight},
  {10,150,42,182,SelectMemberAction{0},SelectMemberAction{0}},{45,150,77,182,SelectMemberAction{1},SelectMemberAction{1}},
  {81,150,113,182,SelectMemberAction{2},SelectMemberAction{2}},{117,150,149,182,SelectMemberAction{3},SelectMemberAction{3}},
  {153,150,185,182,SelectMemberAction{4},SelectMemberAction{4}},{189,150,221,182,SelectMemberAction{5},SelectMemberAction{5}}
 };
 const auto equal=[](const std::optional<PlayerAction> &actual,const PlayerAction &expected){
  if(!actual || actual->index()!=expected.index())return false;
  if(const auto *v=std::get_if<NavigationAction>(&expected))return *v==std::get<NavigationAction>(*actual);
  if(const auto *v=std::get_if<UnsupportedMainScreenAction>(&expected))return std::string(v->label)==std::get<UnsupportedMainScreenAction>(*actual).label;
  return true;
 };
 const auto check=[](bool value){if(!value)throw std::runtime_error("main-screen hit area/SDL scaling");};
 // Exercise SDL's real event filter at several scales, with centered letterboxes.
 for(const auto size:std::vector<std::pair<int,int>>{{320,200},{640,400},{960,600},{1000,700},{500,350}}){
  check(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_EVENTS)==0);
  auto *window=SDL_CreateWindow("mouse scales",0,0,size.first,size.second,0);check(window);
  auto *renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_SOFTWARE);check(renderer);
  check(SDL_RenderSetLogicalSize(renderer,320,200)==0 && SDL_RenderSetIntegerScale(renderer,SDL_TRUE)==0);
  const int scale=std::min(size.first/320,size.second/200),ox=(size.first-320*scale)/2,oy=(size.second-200*scale)/2;
  const auto logical=[&](int x,int y){
   float cursorX,cursorY;SDL_RenderWindowToLogical(renderer,ox+x*scale,oy+y*scale,&cursorX,&cursorY);
   check(int(cursorX)==x && int(cursorY)==y); // Cursor and clicks share 320x200 scaling.
   SDL_Event event{};event.type=SDL_MOUSEBUTTONDOWN;event.button.windowID=SDL_GetWindowID(window);event.button.button=SDL_BUTTON_LEFT;
   event.button.x=ox+x*scale;event.button.y=oy+y*scale;check(SDL_PushEvent(&event)==1);
   if(SDL_PeepEvents(&event,1,SDL_GETEVENT,SDL_MOUSEBUTTONDOWN,SDL_MOUSEBUTTONDOWN)==1)
    return std::pair<int,int>{event.button.x,event.button.y};
   throw std::runtime_error("SDL scaled click absent");
  };
  for(const auto &area:areas)for(auto screen:{MainScreen::Exploration,MainScreen::Combat}){
   const auto &expected=screen==MainScreen::Combat?area.combat:area.exploration;
   for(const auto point:std::vector<std::pair<int,int>>{{area.l,area.t},{area.r-1,area.t},{area.l,area.b-1},{area.r-1,area.b-1}}){
    const auto p=logical(point.first,point.second);check(p==point);check(equal(xeenMainScreenClick(p.first,p.second,screen),expected));
    check(!xeenMainScreenClick(p.first,p.second,MainScreen::None));
   }
   for(const auto point:std::vector<std::pair<int,int>>{{area.l-1,area.t},{area.r,area.t},{area.l,area.t-1},{area.l,area.b}}){
    const auto p=logical(point.first,point.second);check(p==point);
    check(!equal(xeenMainScreenClick(p.first,p.second,screen),expected));
   }
  }
  for(auto screen:{MainScreen::Exploration,MainScreen::Combat})for(int x:{109,121})for(int y:{137,140,141,146}) {
   const auto p=logical(x,y);const auto click=xeenMainScreenClick(p.first,p.second,screen);
   if(screen==MainScreen::Exploration && y<=140)check(click && std::get<InteractionAction>(*click).openPanel);
   else check(click && std::holds_alternative<ControlPanelAction>(*click));
  }
  for(unsigned row=0;row<3;++row)for(const int x:{239,311})for(const int y:{27+int(row)*10,36+int(row)*10}){
   const auto p=logical(x,y);const auto action=xeenMainScreenClick(p.first,p.second,MainScreen::Combat);
   check(action && std::get<SelectInventorySlotAction>(*action).slot==row);
   if(x<308)check(equal(xeenMainScreenClick(p.first,p.second,MainScreen::Exploration),ToggleAutomapAction{}));
   else check(!xeenMainScreenClick(p.first,p.second,MainScreen::Exploration));
  }
  for(const auto point:std::vector<std::pair<int,int>>{{238,27},{312,27},{239,26},{239,57}}){
   const auto p=logical(point.first,point.second);check(!xeenMainScreenClick(p.first,p.second,MainScreen::Combat));
  }
  for(const auto point:std::vector<std::pair<int,int>>{{8,8},{224,8},{8,135},{224,135}}){
   const auto p=logical(point.first,point.second);check(equal(xeenMainScreenClick(p.first,p.second,MainScreen::Exploration),InteractionAction{}));
  }
  for(const auto point:std::vector<std::pair<int,int>>{{7,8},{8,7},{225,135},{8,136},{8,140}}){
   const auto p=logical(point.first,point.second);check(!xeenMainScreenClick(p.first,p.second,MainScreen::Exploration));
  }
  SDL_DestroyRenderer(renderer);SDL_DestroyWindow(window);SDL_Quit();
 }
 std::cout<<"Main-screen hit areas and SDL native scaling passed\n";
}
void quickFightKeys() {
 QueueHarness h;h.ready=true;h.screen=MainScreen::Combat;
 h.run("Quick-Fight-and-Options-key-mouse-parity",[](auto &h){
  if(h.stage==0)h.tap(SDLK_f,100);
  else if(h.stage==2)h.click(236,76,SDL_BUTTON_LEFT,100);
  else if(h.stage==4)h.tap(SDLK_o,100);
  else if(h.stage==6)h.click(236,118,SDL_BUTTON_LEFT,100);
  else if(h.stage==8){h.check(h.delivered==std::vector<char>{'F','F','O','O'},"Quick Fight/Options parity");h.quit();}
 });
 QueueHarness modal;modal.ready=true;modal.screen=MainScreen::Combat;
 modal.run("Options-held-opener-stale-Next-fresh-Exit",[](auto &h){
  if(h.stage==0)h.key(SDLK_o,SDL_KEYDOWN,0,100);
  else if(h.stage==2){h.dialog=std::make_shared<const DialogInput>(xeenQuickFightInput());h.queueable=false;++h.context;h.redraw=true;}
  else if(h.stage==3){h.key(SDLK_o,SDL_KEYDOWN,1,100);h.key(SDLK_o,SDL_KEYDOWN,0,100);}
  else if(h.stage==4){h.check(h.delivered==std::vector<char>{'O'},"held Options leaked into dialog");h.key(SDLK_o,SDL_KEYUP,0,100);h.tap(SDLK_n,100);}
  else if(h.stage==6)h.click(245,112,SDL_BUTTON_LEFT,100);
  else if(h.stage==8)h.tap(SDLK_RETURN,100);
  else if(h.stage==10){h.check(h.delivered==std::vector<char>{'O','n','n',char(InputKey::Enter)},"Options fresh Next/Return parity");h.quit();}
 });
}
// Every combat button click reaches the flow as its key does; Use (U, the
// potion button) opens the combat Use dialog through the same action.
void combatButtonClicks() {
 QueueHarness h;h.ready=true;h.screen=MainScreen::Combat;
 h.run("combat-button-clicks-and-Use-key-parity",[](auto &h){
  constexpr std::pair<int,int> buttons[]{{236,76},{261,76},{287,76},{236,97},{261,97},{287,97},{236,118},{261,118},{287,118},{110,138}};
  if(h.stage==0)h.tap(SDLK_u,100);
  else if(h.stage>=2 && h.stage<22 && h.stage%2==0)h.click(buttons[(h.stage-2)/2].first,buttons[(h.stage-2)/2].second,SDL_BUTTON_LEFT,100);
  else if(h.stage==24){h.check(h.delivered==std::vector<char>{'u','F','C','X','u','R','B','O','I','Q','P'},"Combat button click lost");h.quit();}
 });
}
void callerEscapeAndAcknowledgment() {
 QueueHarness yes;yes.ready=true;yes.queueable=false;
 DialogInput confirm;confirm.keys={'y','n',InputKey::Escape};
 confirm.hits={{235,75,259,95,'y'},{260,75,284,95,'n'}};
 yes.dialog=std::make_shared<const DialogInput>(confirm);
 yes.run("YesNo-right-Escape-modifier-unrelated-routing",[](auto &h) {
  if(h.stage==0){h.tap(SDLK_LCTRL,100);h.tap(SDLK_RSHIFT,100);h.tap(SDLK_LALT,100);h.tap(SDLK_LGUI,100);h.tap(SDLK_CAPSLOCK,100);h.tap(SDLK_z,100);h.tap(SDLK_RETURN,100);}
  else if(h.stage==1){h.check(h.delivered.empty(),"modifier/unrelated key answered YesNo");h.click(0,0,SDL_BUTTON_RIGHT,100);}
  else if(h.stage==3)h.tap(SDLK_ESCAPE,100);
  else if(h.stage==5){
   SDL_Event event{};event.type=SDL_MOUSEBUTTONDOWN;event.button.button=SDL_BUTTON_RIGHT;
   sdl_mouse_test::position(event.button,235,75);event.button.timestamp=100;
   if(SDL_PushEvent(&event)!=1)throw std::runtime_error("right chord enqueue");
   event.button.button=SDL_BUTTON_LEFT;
   if(SDL_PushEvent(&event)!=1)throw std::runtime_error("left chord enqueue");
   event.type=SDL_MOUSEBUTTONUP;
   if(SDL_PushEvent(&event)!=1)throw std::runtime_error("left chord release");
   event.button.button=SDL_BUTTON_RIGHT;
   if(SDL_PushEvent(&event)!=1)throw std::runtime_error("right chord release");
  }
  else if(h.stage==7){h.check(h.delivered==std::vector<char>{'E','y'},"Part 0: outside right ignored, Escape cancels, either button on Yes selects Yes");h.quit();}
 });
 QueueHarness generic;generic.ready=true;generic.queueable=false;
 DialogInput wait;wait.anyKey=wait.anyClick=wait.keyMouseWait=true;
 generic.dialog=std::make_shared<const DialogInput>(wait);
 generic.run("generic-ordinary-key-either-mouse-and-Escape",[](auto &h) {
  if(h.stage==0){h.tap(SDLK_RALT,100);}
  else if(h.stage==1){h.check(h.delivered.empty(),"modifier acknowledged generic wait");h.tap(SDLK_z,100);}
  else if(h.stage==3)h.click(0,0,SDL_BUTTON_LEFT,100);
  else if(h.stage==5)h.click(319,199,SDL_BUTTON_RIGHT,100);
  else if(h.stage==7)h.tap(SDLK_ESCAPE,100);
  else if(h.stage==9){h.check(h.delivered==std::vector<char>{'K','K','K','K'},"generic wait meanings");h.quit();}
 });
}
void strafeAndSummaryKeys() {
 QueueHarness h;h.ready=true;h.screen=MainScreen::Exploration;
 h.run("strafe-keypad-ctrl-mouse-and-summary-keys",[](auto &h){
  if(h.stage==0)h.tap(SDLK_KP_4,100);
  else if(h.stage==2)h.tap(SDLK_KP_6,100);
  else if(h.stage==4){h.key(SDLK_LEFT,SDL_KEYDOWN,0,100,KMOD_CTRL);h.key(SDLK_LEFT,SDL_KEYUP,0,100);}
  else if(h.stage==6){h.key(SDLK_RIGHT,SDL_KEYDOWN,0,100,KMOD_CTRL);h.key(SDLK_RIGHT,SDL_KEYUP,0,100);}
  else if(h.stage==8)h.click(235,169,SDL_BUTTON_LEFT,100);
  else if(h.stage==10)h.click(286,169,SDL_BUTTON_LEFT,100);
  else if(h.stage==12)h.tap(SDLK_q,100);
  else if(h.stage==14)h.tap(SDLK_i,100);
  else if(h.stage==16)h.tap(SDLK_m,100);
  else if(h.stage==18)h.click(235,117,SDL_BUTTON_LEFT,100);
  else if(h.stage==20)h.tap(SDLK_EQUALS,100);
  else if(h.stage==22)h.tap(SDLK_KP_EQUALS,100);
  else if(h.stage==24)h.click(236,11,SDL_BUTTON_LEFT,100);
  else if(h.stage==26){h.check(h.delivered==std::vector<char>{'A','D','L','T','L','T','Q','I','M','M','=','=','='},("strafe, summaries and Map keyboard/mouse parity: "+std::string(h.delivered.begin(),h.delivered.end())).c_str());h.quit();}
 });
 QueueHarness modal;modal.ready=true;modal.screen=MainScreen::Exploration;
 modal.run("summary-held-opener-and-fresh-dismissal",[](auto &h){
  if(h.stage==0)h.key(SDLK_q,SDL_KEYDOWN,0,100);
  else if(h.stage==2) {
   h.check(h.delivered==std::vector<char>{'Q'},"summary opener missing");
   DialogInput input;input.anyKey=input.anyClick=input.keyMouseWait=true;h.dialog=std::make_shared<const DialogInput>(std::move(input));
   h.queueable=false;++h.context;h.redraw=true;
  } else if(h.stage==3){h.key(SDLK_q,SDL_KEYDOWN,1,100);h.key(SDLK_q,SDL_KEYDOWN,0,100);h.tap(SDLK_LSHIFT,100);}
  else if(h.stage==4){h.check(h.delivered==std::vector<char>{'Q'},"held opener dismissed summary");h.key(SDLK_q,SDL_KEYUP,0,100);h.tap(SDLK_q,100);}
  else if(h.stage==6){h.check(h.delivered==std::vector<char>{'Q','K'},"fresh summary dismissal missing");h.quit();}
 });
 QueueHarness right;right.ready=true;right.queueable=false;
 DialogInput wait;wait.anyKey=wait.anyClick=wait.keyMouseWait=true;right.dialog=std::make_shared<const DialogInput>(std::move(wait));
 right.run("summary-right-click-dismissal",[](auto &h){
  if(h.stage==0)h.click(0,0,SDL_BUTTON_RIGHT,100);
  else if(h.stage==2){h.check(h.delivered==std::vector<char>{'K'},"summary right click did not dismiss");h.quit();}
 });
}
void boundedQueuePolicies(){
 {QueueHarness h;h.screen=MainScreen::Exploration;h.run("Tab/gem queue original panel",[](auto &h){
  if(h.stage==0){h.tap(SDLK_TAB);h.click(114,141);}
  else if(h.stage==1)h.ready=true;
  else if(h.stage==4){h.check(h.delivered==std::vector<char>{'P','P'},"Tab/gem panel mapping");h.quit();}
 });}
 {QueueHarness h;h.screen=MainScreen::Exploration;h.run("modified arrows strafe or retain their refusal",[](auto &h){
  if(h.stage==0)for(auto code:{SDLK_LEFT,SDLK_RIGHT,SDLK_DOWN,SDLK_UP}){h.key(code,SDL_KEYDOWN,0,99,KMOD_CTRL);h.key(code,SDL_KEYUP);}
  else if(h.stage==1)h.ready=true;
  else if(h.stage==6){h.check(h.delivered==std::vector<char>{'L','T','?','?'},"Modified arrow strafe/refusal mapping");h.quit();}
 });}
 QueueHarness{}.run("DOS W waits; A/F unmatched; Dismiss and Shoot",[](auto &h){
  if(h.stage==0)for(auto code:{SDLK_w,SDLK_a,SDLK_d,SDLK_f,SDLK_s})h.tap(code);
  else if(h.stage==1)h.ready=true;
  else if(h.stage==7){h.check(h.delivered==std::vector<char>{'.','D','F'},"Part 0 W Wait, D Dismiss, S Shoot; no movement aliases");h.quit();}
 });
 {QueueHarness h;h.screen=MainScreen::Combat;h.run("original combat A/ignored D-S-Space-Enter",[](auto &h){
  if(h.stage==0)for(auto code:{SDLK_d,SDLK_s,SDLK_SPACE,SDLK_RETURN,SDLK_a}){h.tap(code);h.key(code,SDL_KEYDOWN,1);h.key(code,SDL_KEYUP);}
  else if(h.stage==1)h.ready=true;
  else if(h.stage==4){h.check(h.delivered==std::vector<char>{'X'},"Combat D stays unmatched; Attack context or repeated action");h.quit();}
 });}
 QueueHarness{}.run("FIFO/bound-five/overflow/one-per-ready-frame",[](auto &h){
  if(h.stage==0){for(auto code:{SDLK_UP,SDLK_LEFT,SDLK_DOWN,SDLK_RIGHT,SDLK_SPACE,SDLK_b})h.tap(code);}
  else if(h.stage==1){h.check(h.delivered.empty(),"busy consumed queue");h.ready=true;}
  else if(h.stage<=6){h.check(h.delivered.size()==h.stage-1,"FIFO drain count");if(h.stage==6){h.check(h.delivered==std::vector<char>{'W','A','S','D',' '},"FIFO or overflow");h.quit();}}
 });
 QueueHarness{}.run("six-distinct-taps-no-loss",[](auto &h){
  if(h.stage==0){for(unsigned n=0;n<6;++n)h.tap(SDLK_UP);}
  else if(h.stage==1)h.ready=true;
  else if(h.stage==7){h.check(h.delivered==std::vector<char>(6,'W'),"fresh physical edges were coalesced or overflow accepted");h.quit();}
 });
 QueueHarness{}.run("movement-repeat/single-pending-repeat/physical-edges/held-release",[](auto &h){
  if(h.stage==0){h.key(SDLK_UP);for(unsigned n=0;n<20;++n)h.key(SDLK_UP,SDL_KEYDOWN,1);h.key(SDLK_UP);h.key(SDLK_UP,SDL_KEYUP);h.tap(SDLK_LEFT);h.tap(SDLK_DOWN);h.tap(SDLK_RIGHT);h.tap(SDLK_b);}
  else if(h.stage==1)h.ready=true;
  else if(h.stage==7){h.check(h.delivered==std::vector<char>{'W','A','S','D','B'},"repeat backlog or physical bound");h.quit();}
 });
 QueueHarness{}.run("Space-B-F-R-repeat-ignored",[](auto &h){
  if(h.stage==0){for(auto code:{SDLK_SPACE,SDLK_b,SDLK_s,SDLK_r}){h.key(code);h.key(code,SDL_KEYDOWN,1);h.key(code,SDL_KEYUP);}}
  else if(h.stage==1)h.ready=true;
  else if(h.stage==6){h.check(h.delivered==std::vector<char>{' ','B','F','R'},"command auto repeat");h.quit();}
 });
 for(const auto *name:{"enemy-turn-Space-survives","ATT-projectile-animation-survives","automatic-work-survives","handoff-survives"})QueueHarness{}.run(name,[](auto &h){
  h.redraw=true;
  if(h.stage==0)h.tap(SDLK_SPACE);
  else if(h.stage<6)h.check(h.delivered.empty(),"busy frame consumed Space");
  else if(h.stage==6)h.ready=true;
  else if(h.stage==10){h.check(h.delivered==std::vector<char>{' '},"Space lost/retried after ready refusal");h.quit();}
 });
 QueueHarness{}.run("Escape-clears/F9-immediate-never-replayed",[](auto &h){
  if(h.stage==0){h.tap(SDLK_UP);h.tap(SDLK_F9,100);}
  else if(h.stage==1){h.check(h.delivered==std::vector<char>{'9'},"F9 buffered");h.tap(SDLK_ESCAPE,100);}
  else if(h.stage==2){h.ready=true;h.tap(SDLK_UP);h.key(SDLK_ESCAPE,SDL_KEYDOWN,1,100);}
  else if(h.stage==5){h.check(h.delivered==std::vector<char>{'9','E','W'},"Escape flush/F9 replay");h.quit();}
 });
 QueueHarness{}.run("focus-loss-clears-held-and-queue",[](auto &h){
  if(h.stage==0){h.key(SDLK_UP);SDL_Event event{};event.type=SDL_WINDOWEVENT;event.window.event=SDL_WINDOWEVENT_FOCUS_LOST;SDL_PushEvent(&event);h.key(SDLK_UP,SDL_KEYDOWN,1);h.tap(SDLK_UP);}
  else if(h.stage==1)h.ready=true;
  else if(h.stage==4){h.check(h.delivered==std::vector<char>{'W'},"focus loss stranded held or replayed action");h.quit();}
 });
 for(const auto *name:{"combat-end-flush","dialog-open-flush","map-transition-flush","save-failure-flush"})QueueHarness{}.run(name,[](auto &h){
  if(h.stage==0)h.tap(SDLK_SPACE);
  else if(h.stage==1){++h.context;h.ready=true;}
  else if(h.stage==4){h.check(h.delivered.empty(),"old context replay");h.quit();}
 });
 for(const auto *name:{"service-strict","dialog-strict","reward-strict","inventory-strict","casting-strict"}){
  QueueHarness h;h.queueable=false;h.ready=true;h.run(name,[](auto &h){
   if(h.stage==0)h.tap(SDLK_SPACE); // Pre-ready timestamp stays discarded.
   else if(h.stage==1){h.check(h.delivered.empty(),"strict timestamp bypass");h.tap(SDLK_SPACE,100);}
   else if(h.stage==4){h.check(h.delivered==std::vector<char>{' '},"strict edge changed");h.quit();}
  });
 }
 QueueHarness{}.run("movement-redraw/same-generation-input-buffered",[](auto &h){
  if(h.stage==0){h.duringPresentation=[&h]{h.duringPresentation={};h.tap(SDLK_UP);};h.tap(SDLK_UP);h.ready=true;}
  else if(h.stage==5){h.check(h.delivered==std::vector<char>{'W','W'},"redraw key lost");h.quit();}
 });
}

void navigationObligations() {
 QueueHarness{}.run("eight-fresh-taps-behind-unacquired-frame",[](auto &h) {
  if(h.stage==0) {
   ++h.epoch;h.redraw=true;
   h.duringPresentation=[&h] {h.duringPresentation={};for(unsigned i=0;i<8;++i)h.tap(SDLK_UP);};
  } else if(h.stage==2)h.ready=true;
  else if(h.stage==11){h.check(h.delivered==std::vector<char>(8,'W'),"unacquired frame lost a distinct tap");h.quit();}
 });
 QueueHarness{}.run("held-demand-release-batch-preserves-distinct-taps",[](auto &h) {
  if(h.stage==0)h.key(SDLK_UP);
  else if(h.stage==1)h.ready=true;
  else if(h.stage==2)h.clock+=500000000;
  else if(h.stage==3) {
   h.check(h.delivered==std::vector<char>{'W','W'},"held demand must repeat without OS makes");
   for(unsigned i=0;i<30;++i)h.key(SDLK_UP,SDL_KEYDOWN,1);
   h.key(SDLK_UP,SDL_KEYUP);h.tap(SDLK_LEFT);h.tap(SDLK_UP);
  } else if(h.stage==7){h.check(h.delivered==std::vector<char>{'W','W','A','W'},"release retained repeats or discarded fresh taps");h.quit();}
 });
 {QueueHarness h;h.screen=MainScreen::Exploration;
 h.run("held-turn-modifier-changes-and-release",[](auto &h) {
  if(h.stage==0)h.key(SDLK_LEFT);
  else if(h.stage==1)h.ready=true;
  else if(h.stage==2){h.clock+=500000000;h.key(SDLK_LCTRL,SDL_KEYDOWN,0,100,KMOD_LCTRL);}
  else if(h.stage==3)h.key(SDLK_LCTRL,SDL_KEYUP,0,100,0);
  else if(h.stage==4)h.key(SDLK_LEFT,SDL_KEYUP);
  else if(h.stage==6){h.check(h.delivered==std::vector<char>{'A','L','A'},"held physical key lost modifier/release identity");h.quit();}
 });}
 QueueHarness{}.run("physical-break-survives-keysym-change",[](auto &h) {
  const auto key=[](SDL_Keycode symbol,SDL_Scancode scan,Uint32 type,Uint8 repeat=0) {
   SDL_Event e{};e.type=type;e.key.keysym.sym=symbol;e.key.keysym.scancode=scan;e.key.repeat=repeat;e.key.timestamp=100;
   if(SDL_PeepEvents(&e,1,SDL_ADDEVENT,0,0)!=1)throw std::runtime_error("physical-key fixture enqueue");
  };
  if(h.stage==0)key(SDLK_LEFT,SDL_SCANCODE_KP_4,SDL_KEYDOWN);
  else if(h.stage==1)h.ready=true;
  else if(h.stage==2)h.clock+=500000000;
  else if(h.stage==3) {
   key(SDLK_KP_4,SDL_SCANCODE_KP_4,SDL_KEYUP);
   for(unsigned n=0;n<20;++n)key(SDLK_LEFT,SDL_SCANCODE_KP_4,SDL_KEYDOWN,1);
   key(SDLK_UP,SDL_SCANCODE_KP_8,SDL_KEYDOWN);key(SDLK_KP_8,SDL_SCANCODE_KP_8,SDL_KEYUP);
  } else if(h.stage==7){h.check(h.delivered==std::vector<char>{'A','A','W'},"keysym change stranded held physical key");h.quit();}
 });

}

void navigationTypematic() {
 for(const auto key:std::vector<std::pair<SDL_Keycode,Uint16>>{{SDLK_UP,0},{SDLK_LEFT,0},{SDLK_RIGHT,0},{SDLK_LEFT,KMOD_LCTRL}})
  for(bool drawPaced:{false,true}) {
   QueueHarness h;h.screen=MainScreen::Exploration;h.ready=true;h.clockStep=0;h.drawPaced=drawPaced;
   h.run("navigation-initial-delay-rate-draw-cap-and-release",[&](auto &h) {
    const auto third=drawPaced?PresentationClock::boundary(11):591666667ULL;
    if(h.stage==0)h.key(key.first,SDL_KEYDOWN,0,100,key.second);
    else if(h.stage==1){
     h.check(h.delivered.size()==1 && h.deliveredAt[0]==0,"first press must act without typematic delay");
     h.clock=499999999;
     for(unsigned i=0;i<20;++i)h.key(key.first,SDL_KEYDOWN,1,100,key.second);
    } else if(h.stage==2){h.check(h.delivered.size()==1,"OS repeats or held state bypassed initial delay");h.clock=500000000;}
    else if(h.stage==3){h.check(h.delivered.size()==2 && h.deliveredAt[1]==500000000,"hold did not repeat at initial deadline");h.clock=third-1;}
    else if(h.stage==4){h.check(h.delivered.size()==2,"typematic period or draw floor bypassed");h.clock=third;}
    else if(h.stage==5){h.check(h.delivered.size()==3 && h.deliveredAt[2]==third,"repeat rate must be capped by drawing");h.clock+=1000000000;}
    else if(h.stage==6)h.check(h.delivered.size()==4,"late wake replayed repeats");
    else if(h.stage==7){
     h.check(h.delivered.size()==4,"same-time observation repeated an action");
     h.key(key.first,SDL_KEYUP,0,100,key.second);h.clock+=2000000000;
    } else if(h.stage==8){h.check(h.delivered.size()==4,"release retained typematic demand");for(unsigned i=0;i<8;++i)h.tap(SDLK_UP);}
    else if(h.stage<17)h.clock+=110000000;
    else if(h.stage==17){h.check(h.delivered.size()==12,"distinct taps lost or gained actions after hold release");h.quit();}
   });
  }
}

void pushKey(std::atomic<bool> &finished, SDL_Keycode key, std::uint8_t repeat,
		std::uint32_t type = SDL_KEYDOWN) {
	for (int attempt = 0; attempt < 100 && !finished; ++attempt) {
		std::this_thread::sleep_for(std::chrono::milliseconds(10));
		SDL_Event event{};
		event.type = type;
		event.key.state = type == SDL_KEYUP ? SDL_RELEASED : SDL_PRESSED;
		event.key.repeat = repeat;
		event.key.keysym.sym = key;
		if (SDL_PushEvent(&event) == 1)
			return;
	}
	throw std::runtime_error("could not push SDL test event");
}

} // namespace

int main(int argc,char **) {
	probe_fired::expect("SDL_GetTicks");
 if(argc>1){journalKeys();itemGestures();scrollLists();damageNumbers();enhancedControls();mouseHitAreas();mouseQueuePolicies();strictDialogPolicies();pressedButtonFeedback();strafeAndSummaryKeys();quickFightKeys();combatButtonClicks();callerEscapeAndAcknowledgment();
  const auto directory=std::filesystem::temp_directory_path() / ("mmodern-square-mouse-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  const auto settings=directory/"window.ini";
  if(!writeWindowPlacement(settings,{false,960,600,PictureAspect::Square}))throw std::runtime_error("square fixture settings");
  SdlWindow::rememberPlacement(settings);QueueHarness::mouseAspect=PictureAspect::Square;
  combatButtonClicks();
  // M116: with a picture filter on, clicks at real window coordinates reach the same frame pixels.
  SdlWindow::usePictureFilter(PictureFilter::CrtVga);combatButtonClicks();
  QueueHarness::mouseAspect=PictureAspect::FourThree;SdlWindow::rememberPlacement(std::nullopt);
  SdlWindow::useAspectSetting(std::nullopt);SdlWindow::usePictureFilter(PictureFilter::CrtPhosphor);combatButtonClicks();SdlWindow::usePictureFilter(PictureFilter::Off);
  std::error_code ignored;std::filesystem::remove_all(directory,ignored);return 0;}
 dosKeyTable();
 // M116: the F11 of the key table selected the next picture filter and no game key.
 if(SdlWindow::pictureFilterSetting()!=PictureFilter::CrtVga)throw std::runtime_error("F11 did not select the next filter");
 SdlWindow::usePictureFilter(PictureFilter::Off);
 dosRepeatsAndClears();retainedEventRegressions();eitherMouseButton();
 semanticBoundaryKeys();cutsceneControlQuit();
 boundedQueuePolicies();
 navigationObligations();
 navigationTypematic();
 wordInputBoundaries();setupTextAndPaste();inputWaitCompletesBeforeAnotherDraw();
	std::atomic<bool> finished{false};
	std::atomic<int> interactions{0};
	std::atomic<int> navigation{0};
	std::atomic<int> acknowledgments{0};
	std::atomic<int> yes{0};
	std::atomic<int> no{0};
	std::atomic<int> selections{0};
	std::atomic<int> cancellations{0};
	std::atomic<int> inspections{0};
	std::atomic<int> slots{0}, transfers{0}, equipment{0}, uses{0}, shots{0}, casts{0};
	std::atomic<bool> canCancel{true};
	std::exception_ptr senderError;
	std::thread sender([&] {
		try {
			pushKey(finished, SDLK_s, 0);
            pushKey(finished, SDLK_s, 1);
			pushKey(finished, SDLK_s, 0, SDL_KEYUP);
			pushKey(finished, SDLK_c, 0);
			pushKey(finished, SDLK_c, 1);
			pushKey(finished, SDLK_c, 0, SDL_KEYUP);
			pushKey(finished, SDLK_SPACE, 0);
			pushKey(finished, SDLK_i, 0);
			pushKey(finished, SDLK_i, 1);
			pushKey(finished, SDLK_t, 0);
			pushKey(finished, SDLK_t, 1);
			pushKey(finished, SDLK_t, 0, SDL_KEYUP);
			pushKey(finished, SDLK_e, 0);
			pushKey(finished, SDLK_e, 1);
			pushKey(finished, SDLK_e, 0, SDL_KEYUP);
			pushKey(finished, SDLK_u, 0);
			pushKey(finished, SDLK_u, 1);
			pushKey(finished, SDLK_u, 0, SDL_KEYUP);
			for (int i=0;i<9;++i) {
				pushKey(finished, SDLK_1+i, 0);
				pushKey(finished, SDLK_1+i, 1);
				pushKey(finished, SDLK_1+i, 0, SDL_KEYUP);
			}
			pushKey(finished, SDLK_SPACE, 1);
			pushKey(finished, SDLK_SPACE, 0, SDL_KEYUP);
			pushKey(finished, SDLK_SPACE, 0);
			pushKey(finished, SDLK_UP, 0);
			pushKey(finished, SDLK_RETURN, 0);
			pushKey(finished, SDLK_y, 1);
			pushKey(finished, SDLK_y, 0);
			pushKey(finished, SDLK_n, 0);
			for (int i=0; i<6; ++i) {
				pushKey(finished, SDLK_F1+i, 0);
				pushKey(finished, SDLK_F1+i, 1);
			}
			pushKey(finished, SDLK_ESCAPE, 0);
			pushKey(finished, SDLK_ESCAPE, 1);
			pushKey(finished, SDLK_RIGHT, 0); // proves held Escape did not exit
			pushKey(finished, SDLK_ESCAPE, 0, SDL_KEYUP);
			pushKey(finished, SDLK_ESCAPE, 0); // nothing to cancel: ignored, never quits
			pushKey(finished, SDLK_ESCAPE, 0, SDL_KEYUP);
			pushKey(finished, SDLK_LEFT, 0); // proves that Escape did not exit
			for (int attempt = 0; attempt < 100 && !finished; ++attempt) {
				std::this_thread::sleep_for(std::chrono::milliseconds(10));
				SDL_Event quit{};
				quit.type = SDL_QUIT;
				if (SDL_PushEvent(&quit) == 1) break;
			}
		} catch (...) {
			senderError = std::current_exception();
		}
	});

	IndexedFrame frame;
	frame.width = 1;
	frame.height = 1;
	frame.pixels = {0};
	const bool result = SdlWindow().showInteractive(frame, "MMModern input test",
		[&](const PlayerAction &action) -> std::optional<IndexedFrame> {
			if (std::holds_alternative<ShootAction>(action)) ++shots;
			else if (std::holds_alternative<CastSpellAction>(action)) ++casts;
            else if (std::holds_alternative<InteractionAction>(action))
				++interactions;
			else if (std::holds_alternative<NavigationAction>(action))
				++navigation;
			else if (std::holds_alternative<AcknowledgeAction>(action))
				++acknowledgments;
			else if (std::holds_alternative<YesAction>(action))
				++yes;
			else if (std::holds_alternative<NoAction>(action))
				++no;
			else if (std::holds_alternative<InfoAction>(action))
				++inspections;
			else if (std::holds_alternative<TransferInventoryAction>(action)) ++transfers;
			else if (std::holds_alternative<EquipmentInventoryAction>(action)) ++equipment;
			else if (std::holds_alternative<UseItemAction>(action)) ++uses;
			else if (const auto *slot=std::get_if<SelectInventorySlotAction>(&action)) {
				if (slot->slot!=static_cast<std::size_t>(slots++)) throw std::runtime_error("1-9 slot mapping");
			}
			else if (const auto *selection=std::get_if<SelectMemberAction>(&action)) {
				if (selection->partyIndex!=static_cast<std::size_t>(selections.load()))
					throw std::runtime_error("F1-F6 active index mapping");
				++selections;
			} else if (std::holds_alternative<CancelInteractionAction>(action)) {
				++cancellations;
				canCancel=false;
			}
			return std::nullopt;
		}, [&] { return canCancel.load(); });
	finished = true;
	sender.join();
	if (senderError)
		std::rethrow_exception(senderError);
	if (!result || interactions != 2 || navigation != 3 || acknowledgments != 1 ||
			yes != 1 || no != 1 || selections != 6 || cancellations != 1 || inspections != 1 || slots != 9 || transfers != 0 || equipment != 0 || uses != 1 || shots != 1 || casts != 1) {
		std::cerr << "Space dispatch/repeat filtering failed: interactions="
			<< interactions << " navigation=" << navigation
			<< " acknowledgments=" << acknowledgments << " yes=" << yes
			<< " no=" << no << '\n';
		return 1;
	}
	std::cout << "SDL action dispatch and key-repeat filtering OK\n";
	return 0;
}
