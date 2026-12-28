#include "app/XeenTitleFlow.h"
#include "app/XeenEnhancedControls.h"
#include "formats/xeen/XeenSaveFormat.h"
#include "formats/xeen/XeenAssetSource.h"
#include "games/xeen/XeenEnhancedText.h"
#include "games/xeen/XeenWallClock.h"
#include <algorithm>
#include <cstdio>
#include <stdexcept>
#include <iostream>
namespace mmodern {
namespace {
std::string str(std::string_view value){return std::string(value);}
unsigned lower(unsigned key){return key>='A' && key<='Z'?key+('a'-'A'):key;}
bool animating(XeenTitleFlow::Screen screen) {
 using Screen=XeenTitleFlow::Screen;
 return screen==Screen::Menu || screen==Screen::Background || screen==Screen::Other || screen==Screen::Notice;
}
std::optional<unsigned> buttonIndex(const XeenDosText &text,const char *table,unsigned key) {
 const auto &buttons=text.buttons(table);
 for(unsigned i=0;i<buttons.size();++i)if(lower(buttons[i].key)==key)return buttons[i].slot;
 return {};
}
IndexedFrame text(const IndexedFrame &base,const XeenFontFormat &font,const std::string &value,
 XeenTextRect outer,XeenTextRect inner,bool border,bool startup=true,bool stopAtBottom=false) {
 XeenTextRenderOptions options;options.originalControls=true;options.startupColors=startup;options.bounds=inner;
 options.x=inner.left;options.y=inner.top;options.drawWindow=border;options.windowBounds=outer;
 options.stopAtBottom=stopAtBottom;
 auto result=XeenTextRenderer(font).render(base,value,options);
 if(result.pages.size()!=1 || !result.diagnostics.empty())throw std::runtime_error("Original dialog layout overflow at "+
  std::to_string(inner.left)+","+std::to_string(inner.top)+": "+
  (result.diagnostics.empty()?"unexpected pages":result.diagnostics.front())+"; write position "+
  std::to_string(result.writeX)+","+std::to_string(result.writeY));
 return std::move(result.pages.front());
}
}
XeenTitleFlow::Services XeenTitleFlow::original(XeenAssetSource &assets,const XeenFontFormat &font,
 std::function<std::array<XeenSaveFile::Slot,10>()> slots,std::function<std::filesystem::path(unsigned)> path) {
 const auto &dos=assets.uiText();constexpr auto dark=XeenSceneArchive::DarksideOnly;
 for(unsigned c=0x20;c<=0x7e;++c) {
  const auto glyph=font.glyph(c,XeenFontSize::Normal);
  if(!glyph.advance || (c!=' ' && std::none_of(glyph.pixels.begin(),glyph.pixels.end(),[](auto value){return value!=0;})))
   throw std::runtime_error("CD title font cannot display accepted save-name code "+std::to_string(c));
 }
 assets.loadPalette(str(dos.scalar("TITLE_PALETTE")),dark);
 if(!assets.cursorImage(dark).isValid())throw std::runtime_error("Invalid CD title cursor");
 assets.loadRawFramebuffer(str(dos.scalar("TITLE_BACKGROUND")),dark);
 const auto base=assets.snapshot();std::vector<IndexedFrame> animation;
 unsigned animationResource=0;
 for(const auto &resource:dos.table("TITLE_ANIMATIONS")) {
  const auto count=assets.spriteFrameCount(resource,dark);
  constexpr unsigned expected[]{5,5,3};
  if(animationResource==3 || count!=expected[animationResource++])throw std::runtime_error("Unexpected CD title animation frames");
  for(unsigned index=0;index<count;++index) {
   auto frame=base;assets.drawDialogSprite(frame,resource.c_str(),index,0,0,dark);animation.push_back(std::move(frame));
  }
 }
 for(const auto &role:std::vector<std::pair<const char *,unsigned>>{{"TITLE_BUTTONS",8},{"OTHER_BUTTONS",10},{"DIFFICULTY_BUTTONS",4},{"CHOOSER_SPRITES",6}}) {
  const auto resource=str(dos.scalar(role.first));
  if(assets.spriteFrameCount(resource,dark)!=role.second)throw std::runtime_error("Unexpected CD menu sprite frames");
  for(unsigned i=0;i<role.second;++i){auto scratch=base;assets.drawDialogSprite(scratch,resource.c_str(),i,0,0,dark);}
 }
 if(assets.spriteFrameCount("confirm.icn",dark)!=4)throw std::runtime_error("Unexpected CD confirmation frames");
 assets.loadRawFramebuffer(str(dos.scalar("CREDITS_BACKGROUND")),dark);
 const auto background=assets.snapshot();
 std::vector<IndexedFrame> credits;
 if(dos.language()==XeenLanguage::Russian) {
  // Russian 0xb8ee..0xb94a: one page, its program string, through the same
  // writer, fade and show calls as each CD page (0xbb88..0xbccd).
  credits.push_back(text(background,font,str(dos.scalar("CREDITS_TEXT")),{0,0,320,200},{0,0,320,200},false));
 } else {
  const auto bytes=assets.readArchiveResource(str(dos.scalar("CREDITS_RESOURCE")),dark);
  if(bytes.empty() || bytes.size()>65535)throw std::runtime_error("Malformed CD credits extent");
  std::size_t begin=0;
  for(unsigned i=0;i<bytes.size();++i)if(!bytes[i]) {
   if(credits.size()==4 || begin==i)throw std::runtime_error("Malformed CD credits page boundaries");
   std::string value(reinterpret_cast<const char *>(bytes.data()+begin),i-begin);
   XeenDosText::validateControls(value,font.language());
   credits.push_back(text(background,font,value,{0,0,320,200},{0,0,320,200},false));begin=i+1;
  }
  if(credits.size()!=4 || begin!=bytes.size())throw std::runtime_error("CD credits require four terminated pages");
 }
 return Services{dos,font,base,std::move(animation),std::move(credits),
  [&assets](IndexedFrame &frame,const char *resource,unsigned index,int x,int y){assets.drawDialogSprite(frame,resource,index,x,y,dark);},
  std::move(slots),std::move(path)};
}
XeenTitleFlow::XeenTitleFlow(Services services):_services(std::move(services)) {
 if((!_services.panel && _services.animation.empty()) || !_services.draw || !_services.slots || !_services.path)
  throw std::invalid_argument("Missing title presentation providers");
 if(!_services.background.isValid())throw std::invalid_argument("Invalid title background");
 if(_services.panel){_screen=Screen::Panel;_fadeLevel=128;_firstTitle=false;}
 else _phase%=_services.animation.size();
 for(const auto &frame:_services.animation)if(!frame.isValid())throw std::invalid_argument("Invalid title animation frame");
 if(!_services.panel && _services.credits.empty())throw std::invalid_argument("Missing credits pages");
 if(!_services.panel)for(const auto &frame:_services.credits)if(!frame.isValid())throw std::invalid_argument("Invalid credits page");
 render();
}
void XeenTitleFlow::setScreen(Screen screen) {
 // Modal time is not animation debt. MainMenuContainer resumes with one draw.
 if(!animating(_screen) && animating(screen))_deadline=0;
 if(_screen==Screen::Credits && screen==Screen::Menu){_fadeLevel=0;_fadeStep=2;_fadeAcquired=false;_fadeDeadline=0;_deadline=0;}
 if(screen==Screen::Name)_name.begin();
 _screen=screen;render();
}
// Only variable-length save diagnostics can fall back. Test with the actual
// font and scroll. Do not truncate file paths, parse them as control codes
// or relax the layout checks on original screens and successful saves.
std::string XeenTitleFlow::saveDiagnostic(std::string message,const char *fallback) const {
 if(!message.empty() && std::all_of(message.begin(),message.end(),[](unsigned char c){return c>=32 && c<=126;})) {
  try {
   drawXeenErrorScroll(_services.background,_services.font,message,!_services.panel);
   return message;
  } catch(const std::runtime_error &) {}
 }
 std::cerr<<fallback<<" "<<message<<'\n';
 return fallback;
}
void XeenTitleFlow::notice(std::string message,Screen back) {
 _notice=std::move(message);_noticeReturn=back;setScreen(Screen::Notice);
}
void XeenTitleFlow::returnToTitle() {
 _closed=false;_entry.reset();_selected.reset();_name.clear();_notice.clear();
 _screen=Screen::Background;_phase=1;_firstTitle=true;
 _fadeLevel=0;_fadeStep=4;_fadeAcquired=false;_animationAcquired=false;_fadeDeadline=0;_deadline=0;
 _inputFrame.reset();render();
}void XeenTitleFlow::newSlots() {
 _closed=false;_entry.reset();_selected.reset();_name.clear();_slots=_services.slots();setScreen(Screen::NewSlots);
}
void XeenTitleFlow::publicationFailure(std::string message) {
 if(message!=_services.text.scalar("NEW_SPACE"))message=saveDiagnostic(std::move(message),"Save failed. See the log.");
 _closed=false;_entry.reset();_notice=std::move(message);setScreen(Screen::PublicationFailure);
}
void XeenTitleFlow::cancelPublication() {
 _closed=false;_entry.reset();_slots=_services.slots();setScreen(Screen::NewSlots);
}
void XeenTitleFlow::startupFailure(std::string message) {
 _closed=false;_entry.reset();notice(std::move(message),Screen::LoadSlots);
}
void XeenTitleFlow::loadFailure(std::string message) {
 _entry.reset();notice(saveDiagnostic(std::move(message),"Cannot load save. See the log."),Screen::LoadSlots);
}
void XeenTitleFlow::panelCurrent(unsigned slot,std::string name) {
 _services.currentSlot=slot;_services.currentName=std::move(name);
}
void XeenTitleFlow::panelResult(std::string message,bool success) {
 _entry.reset();
 if(_saveAs)_slots=_services.slots();
 if(!success && message!=_services.text.scalar("SAVE_AS_SPACE"))
  message=saveDiagnostic(std::move(message),"Save failed. See the log.");
 _notice=std::move(message);_noticeReturn=_saveAs?Screen::SaveSlots:Screen::Panel;
 setScreen(success?Screen::SavedNotice:Screen::Notice);
}
std::vector<XeenSessionEntry::Kind> XeenTitleFlow::endingRows() const {
 std::vector<XeenSessionEntry::Kind> rows;
 if(_services.cloudsContext) {
  if(_services.darksideWon)rows.push_back(XeenSessionEntry::Kind::DarksideEnding);
  if(_services.cloudsWon)rows.push_back(XeenSessionEntry::Kind::CloudsEnding);
  if(_services.worldWon)rows.push_back(XeenSessionEntry::Kind::WorldEnding);
 }
 return rows;
}
// Open the panel just above the name of the game for the three host options.
namespace {
constexpr unsigned kInterfaceKey=1100,kSoundKey=1101,kTurningKey=1102; // No keyboard sends these.
constexpr int kPanelUp=24,kPanelDown=28,kPanelBottom=28,kPanelRow=15,kInterfaceLeft=94,kInterfaceRight=238,kInterfaceGap=4;
std::string panelDevice(XeenLanguage language,unsigned id) {
 using T=XeenEnhancedText;
 if(id==4)return "MT-32";
 if(id==5)return "SC-55";
 return xeenEnhancedText(language,id==3?T::Stereo:id==1 || id==2 || id==6?T::Mono:id==7?T::Speaker:T::Silent);
}
int panelOpening(const XeenDosText &dos) {
 const auto &value=dos.scalar("PANEL_TEXT");const auto at=value.rfind('\v');
 if(at==std::string_view::npos || at+3>=value.size())throw std::runtime_error("Unexpected control panel text");
 return int(dos.window(23).y)+8+std::stoi(std::string(value.substr(at+1,3)));
}
// The line's label and button; the longer Russian words take the panel's margins.
struct InterfaceLine {int text,left,right;};
InterfaceLine interfaceLine(const XeenDosText &dos,const XeenFontFormat &font) {
 const XeenTextRenderer renderer(font);
 const auto width=[&](XeenEnhancedText id){return renderer.textWidth(xeenEnhancedText(dos.language(),id),XeenFontSize::Normal);};
 const int button=std::max({66,width(XeenEnhancedText::Enhanced)+8,width(XeenEnhancedText::Original)+8}),label=width(XeenEnhancedText::Interface)+kInterfaceGap;
 if(kInterfaceLeft+label+button<=kInterfaceRight)return {kInterfaceLeft,kInterfaceRight-button,kInterfaceRight};
 return {kInterfaceRight+6-button-label,kInterfaceRight+6-button,kInterfaceRight+6};
}
}
DialogInput XeenTitleFlow::dialog() const {
 DialogInput input;input.keys.push_back(InputKey::Escape);
 const auto add=[&](const XeenDosText::Button &button,unsigned key,const char *resource,unsigned frame) {
  input.keys.push_back(key);input.hits.push_back({int(button.x),int(button.y),int(button.x+button.width),int(button.y+button.height),key,
   resource?std::optional<InputButton>{{resource,frame,int(button.x),int(button.y)}}:std::nullopt});
 };
 if(_screen==Screen::Menu || _screen==Screen::Other) {
  const bool other=_screen==Screen::Other;const auto &buttons=_services.text.buttons(other?"OTHER":"TITLE");
  const char *resource=_services.text.scalar(other?"OTHER_BUTTONS":"TITLE_BUTTONS").data();
  for(unsigned i=0;i<buttons.size();++i)add(buttons[i],lower(buttons[i].key),resource,i*2);
  if(other) {
   unsigned y=103;
   // DAT 0xc2bf..0xc37d: E, V, W packed after fixed D/C, sprite frames 4/6/8.
   for(const auto kind:endingRows()) {
    const bool darkside=kind==XeenSessionEntry::Kind::DarksideEnding, world=kind==XeenSessionEntry::Kind::WorldEnding;
    auto b=_services.text.buttons("OTHER_ENDING").at(darkside?0:world?2:1);b.y=y;y+=25;
    add(b,lower(b.key),resource,darkside?4:world?8:6);
   }
  }
 } else if(_screen==Screen::Panel) {
  // DAT 0x1f006..0x1f047: every key and every click reaches the key switch;
  // a click outside the buttons arrives as zero (0x0e2cc..0x0e533).
  input.anyKey=input.retainKey=true;input.missKey=0;input.keySet="PANEL";
  for(const auto &button:_services.text.buttons("PANEL"))
   add(button,lower(button.key),_services.text.scalar("PANEL_SPRITES").data(),0);
  if(_interfaceLine) {
   for(auto &hit:input.hits){hit.top-=kPanelUp;hit.bottom-=kPanelUp;hit.button->y-=kPanelUp;}
   const int top=panelOpening(_services.text)-kPanelUp+3;
   const auto line=interfaceLine(_services.text,_services.font);
   int row=top;
   for(const unsigned key:{kInterfaceKey,kSoundKey,kTurningKey}) {
    input.hits.push_back({line.left,row,line.right,row+12,key,std::nullopt});row+=kPanelRow;
   }
  }
 } else if(_screen==Screen::NewSlots || _screen==Screen::LoadSlots || _screen==Screen::SaveSlots) {
  const auto &buttons=_services.text.buttons("CHOOSER");
  const char *resource=_services.text.scalar("CHOOSER_SPRITES").data();
  for(unsigned i=0;i<buttons.size();++i) {
   const auto key=lower(buttons[i].key);
   add(buttons[i],key,buttons[i].painted?resource:nullptr,i*2);
  }
  input.keys.push_back(InputKey::Enter);
 } else if(_screen==Screen::Difficulty) {
  const auto &buttons=_services.text.buttons("DIFFICULTY");
  for(unsigned i=0;i<buttons.size();++i)add(buttons[i],lower(buttons[i].key),_services.text.scalar("DIFFICULTY_BUTTONS").data(),i*2);
 } else if(_screen==Screen::Overwrite || _screen==Screen::Quit || _screen==Screen::Wizard)input=xeenConfirmInput();
 else if(_screen==Screen::Name) {input.textEntry=input.stringEntry=true;input.keys.insert(input.keys.end(),{8,InputKey::Enter});}
 else {input.anyKey=input.anyClick=input.keyMouseWait=true;}
 return input;
}
// `panel` is the DOS panel over `base`.
IndexedFrame XeenTitleFlow::drawInterfacePanel(const IndexedFrame &base,const IndexedFrame &panel) const {
 const auto &dos=_services.text;const auto &font=_services.font;const auto &w=dos.window(23);
 const XeenTextRect outer{int(w.x),int(w.y)-kPanelUp,int(w.x+w.width),int(w.y+w.height)+kPanelBottom};
 const XeenTextRect inner{outer.left+8,outer.top+8,outer.right-8,outer.bottom-8};
 auto frame=text(base,font,"",outer,inner,true,false);
 const int first=int(w.y)+8,opening=panelOpening(dos),last=int(w.y+w.height)-8;
 for(int y=first;y<last;++y)std::copy_n(panel.pixels.data()+y*320+inner.left,inner.right-inner.left,
  frame.pixels.data()+(y+(y<opening?-kPanelUp:kPanelDown))*320+inner.left);
 // The panel's own button, stretched at its middle column.
 const auto &sprite=dos.scalar("PANEL_SPRITES");
 std::array<IndexedFrame,2> art;
 for(unsigned n=0;n<2;++n){art[n]=IndexedFrame{320,200,std::vector<std::uint8_t>(320*200,std::uint8_t(n?255:0))};_services.draw(art[n],sprite.data(),0,0,0);}
 const auto opaque=[&](int x,int y){return art[0].pixels[y*320+x]==art[1].pixels[y*320+x];};
 int columns=0,rows=0;
 for(int y=0;y<200;++y)for(int x=0;x<320;++x)if(opaque(x,y)){columns=std::max(columns,x+1);rows=std::max(rows,y+1);}
 const auto hits=dialog().hits;
 const auto row=[&](const auto &hit,XeenEnhancedText label,const std::string &value,bool lit) {
 const int width=hit.right-hit.left;
 for(int y=0;y<rows;++y)for(int x=0;x<width;++x) {
  const int from=x<columns/2?x:x>=width-columns/2?columns-(width-x):columns/2;
  if(opaque(from,y))frame.pixels[(hit.top+y)*320+hit.left+x]=art[0].pixels[y*320+from];
 }
 const auto place=[](int x,int y){char value[16];std::snprintf(value,sizeof value,"\v%03d\t%03d",y,x);return std::string(value);};
 const auto &on=dos.scalar("PANEL_ON");const auto color=on.find('\f');
 frame=text(frame,font,"\x03l"+place(interfaceLine(dos,font).text-inner.left,hit.top+2-inner.top)+xeenEnhancedText(dos.language(),label)+
  "\x03" "c"+place((hit.left+hit.right)/2-inner.left,hit.top+2-inner.top)+(lit?color==std::string_view::npos?"":std::string(on.substr(color,3)):"\f11")+
  value,outer,inner,false,false);
 };
 row(hits[hits.size()-3],XeenEnhancedText::Interface,
  xeenEnhancedText(dos.language(),_panelEnhanced?XeenEnhancedText::Enhanced:XeenEnhancedText::Original),_panelEnhanced);
 row(hits[hits.size()-2],XeenEnhancedText::Sound,panelDevice(dos.language(),_panelDevice),true);
 row(hits.back(),XeenEnhancedText::Turning,
  xeenEnhancedText(dos.language(),_panelSmooth?XeenEnhancedText::Smooth:XeenEnhancedText::Original),_panelSmooth);
 return frame;
}
void XeenTitleFlow::render(bool semantic) {
 if(semantic){++_context;_inputFrame.reset();}
 _interfaceLine=_screen==Screen::Panel && _services.enhanced && _services.switchInterface && _services.soundDevice && _services.switchSound &&
  _services.smoothTurning && _services.switchTurning;
 _panelDevice=_interfaceLine?_services.soundDevice():0;
 _panelEnhanced=_interfaceLine && _services.enhanced();
 _panelSmooth=_interfaceLine && _services.smoothTurning();
 // DOS 0x0bf15..0x0bf23: phase 0 restores the background and draws no world0 frame.
 auto frame=_services.panel?_services.background:_screen==Screen::Credits?_services.credits.at(_page):_firstTitle || _phase==0?_services.background:_services.animation.at(_phase);
 const auto &dos=_services.text;const auto &font=_services.font;
 if(_screen==Screen::Menu || _screen==Screen::Other) {
  const bool other=_screen==Screen::Other;
  const auto count=endingRows().size();
  const auto label=other?xeenDialogFormat(dos.scalar("OPTIONS_TEMPLATE"),{str(dos.scalar("WORLD_LABEL")),std::to_string(67+25*count)}):str(dos.scalar("WORLD_MENU"));
  frame=text(frame,font,label,{72,25,248,other?125+int(25*count):175},{80,33,240,other?117+int(25*count):167},true);
  for(const auto &hit:dialog().hits)if(hit.button){const auto &b=*hit.button;_services.draw(frame,b.resource,b.frame,b.x,b.y);}
 } else if(_screen==Screen::Panel) {
  const auto base=_interfaceLine?frame:IndexedFrame{};
  // DOS window 23: code-segment arrays at 0x3dc2c/8c/ec, 0x3dd4c (80,28,176,140);
  // the Russian program's is 20 pixels shorter (0x3c728: 80,28,176,120).
  const auto &w=dos.window(23);
  const XeenTextRect outer{int(w.x),int(w.y),int(w.x+w.width),int(w.y+w.height)},inner{outer.left+8,outer.top+8,outer.right-8,outer.bottom-8};
  _services.soundOptions.panelRedraw();
  const auto label=[&](bool on){return str(dos.scalar(on?"PANEL_ON":"PANEL_OFF"));};
  const auto o=_services.soundOptions;
  // The Russian panel has no Text and Speech toggles: its button text takes
  // only the Efx and Music states (M110 decision 7).
  std::vector<std::string> states{label(o.efx),label(o.music),label(o.text),label(o.speech)};
  const auto signature=dos.arguments("PANEL_BUTTON_TEXT");
  states.resize(signature.empty()?0:std::count(signature.begin(),signature.end(),',')+1);
  const auto buttons=xeenDialogFormat(dos.scalar("PANEL_BUTTON_TEXT"),states);
  frame=text(frame,font,xeenDialogFormat(dos.scalar("PANEL_TEXT"),{buttons,xeenLiteralText(_services.currentName)}),
   outer,inner,true,false,true);
  for(const auto &hit:dialog().hits)if(hit.button){const auto &b=*hit.button;_services.draw(frame,b.resource,b.frame,b.x,b.y+(_interfaceLine?kPanelUp:0));}
  // DOS draws button backgrounds before its labels.
  frame=text(frame,font,xeenDialogFormat(dos.scalar("PANEL_TEXT"),{buttons,xeenLiteralText(_services.currentName)}),
   outer,inner,false,false,true);
  if(_interfaceLine)frame=drawInterfacePanel(base,frame);
  if(_showClocks) {
   if(!_services.clocks)throw std::logic_error("Missing panel wall clock");
   const auto value=_services.clocks();
   frame=text(frame,font,xeenDialogFormat(dos.scalar("PANEL_CLOCKS"),
    {xeenPanelCivilTime(value.first,dos.scalar("CLOCK_AM"),dos.scalar("CLOCK_PM")),xeenPanelPlayTime(value.second)}),{0,0,320,200},{0,0,320,200},false);
  }
 } else if(_screen==Screen::NewSlots || _screen==Screen::LoadSlots || _screen==Screen::SaveSlots) {
  std::vector<std::string> args{str(dos.scalar(_screen==Screen::NewSlots?"START_LABEL":_screen==Screen::SaveSlots?"SAVE_LABEL":"LOAD_LABEL"))};
  for(unsigned i=0;i<10;++i) {
   const auto &slot=_slots[i];args.push_back(_selected==i?"15":"0");
   if(slot.state==XeenSaveFile::Slot::State::Available && slot.snapshot && slot.snapshot->name) {
    args.push_back(xeenLiteralText(*slot.snapshot->name));
    std::uint64_t level=0;
    // DOS slot metadata calls the current-level getter (file 0xf16f/0x21fc9).
    // Use a wide sum while inspecting untrusted snapshots, before restore.
    for(auto id:slot.snapshot->activeRosterIds) {
     const auto &character=slot.snapshot->characters[id];
     const auto current=std::max<std::int64_t>(0,std::int64_t(character.permanentLevel)+character.temporaryLevel);
     level=std::max(level,static_cast<std::uint64_t>(current));
    }
    args.push_back(xeenDialogFormat(dos.scalar("SLOT_DETAILS"),{std::string(1,dos.characters("SLOT_DIFFICULTY")[slot.snapshot->journey->context->difficulty==XeenDifficulty::Adventurer?0:1]),std::to_string(level)}));
   } else {args.push_back(slot.state==XeenSaveFile::Slot::State::Empty?str(dos.scalar("EMPTY_SLOT")):"Unavailable");args.emplace_back();}
  }
  args.push_back(_selected?xeenDialogFormat(dos.scalar("DOS_FILE_PATTERN"),{std::to_string(*_selected+1)}):"");
  // The chooser uses the same native writer's checked newline termination.
  frame=text(frame,font,xeenDialogFormat(dos.scalar("CHOOSER"),args),{27,6,207,142},{35,14,187,134},true,!_services.panel,true);
  const auto *resource=dos.scalar("CHOOSER_SPRITES").data();
  // Original DOS chooser drawing calls at file offsets 0x20749..0x207a9.
  for(const auto &b:std::array<InputButton,4>{{{resource,4,39,26},{resource,0,187,26},{resource,2,187,111},{resource,5,132,123}}})
   _services.draw(frame,b.resource,b.frame,b.x,b.y);
 } else if(_screen==Screen::Overwrite) {
  const auto &slot=_slots.at(*_selected);
  const auto name=slot.snapshot && slot.snapshot->name?*slot.snapshot->name:"older MMModern save";
  // The native window 21 writer stops before a newline exceeds its bottom.
  frame=drawXeenConfirm(frame,font,xeenDialogFormat(dos.scalar("OVERWRITE_CONFIRM"),{xeenLiteralText(name)}),false,_services.draw,!_services.panel,true);
 } else if(_screen==Screen::Name) {
  XeenTextRenderOptions options;options.originalControls=true;options.startupColors=!_services.panel;
  options.bounds={60,157,260,189};options.x=60;options.y=157;
  options.drawWindow=true;options.windowBounds={52,149,268,197};
  frame=_name.render(frame,font,str(dos.scalar("NAME_PROMPT")),options);
 } else if(_screen==Screen::Quit || _screen==Screen::Wizard) {
  frame=drawXeenConfirm(frame,font,str(dos.scalar(_screen==Screen::Quit?"CONFIRM_QUIT":"MR_WIZARD")),false,_services.draw);
 } else if(_screen==Screen::Difficulty) {
  frame=text(frame,font,str(dos.scalar("DIFFICULTY_TEXT")),{52,149,268,197},{60,157,260,189},true);
  for(const auto &hit:dialog().hits)if(hit.button){const auto &b=*hit.button;_services.draw(frame,b.resource,b.frame,b.x,b.y);}
 } else if(_screen==Screen::SavedNotice) {
  // DOS save routine at 0x1ed5e writes SAVED_NOTICE directly to window 21.
  // Window arrays at 0x3dc28/0x3dc88/0x3dce8/0x3dd48: 99,59,138,82.
  // Its CR/alignment/v010 controls belong to this window, without an error prefix.
  // DOS newline at 0x43dfc returns carry before a line exceeds the inner bottom;
  // writeString then returns. Keep glyph/control overflow diagnostics active.
  frame=text(frame,font,_notice,{99,59,237,141},{107,67,229,133},true,false,true);
 } else if(_screen==Screen::Notice || _screen==Screen::PublicationFailure)frame=drawXeenErrorScroll(frame,font,_notice,!_services.panel);
 if(_fadeLevel<128)frame.scaleVgaPalette(_fadeLevel);
 frame._presentation.reset();auto retained=std::make_shared<IndexedFrame>(frame);frame._presentation=std::move(retained);_frame=std::move(frame);
}
InputContext XeenTitleFlow::inputContext(const IndexedFrame::Presentation &origin) const {
 InputContext context;context.contextId=_context;context.readyForAction=acceptsInput(origin) && !_entry && _fadeLevel==128 && _fadeAcquired && !_firstTitle;
 context.dialog=std::make_shared<DialogInput>(dialog());return context;
}
std::shared_ptr<const EnhancedControls> XeenTitleFlow::enhancedControls(const IndexedFrame &shown) {
 if(_controlsScreen==_screen && _controlsPalette==shown.palette)return _controls;
 const XeenControlArt art{_services.text,_services.font,shown,_services.draw,!_services.panel};
 std::shared_ptr<const EnhancedControls> controls;
 switch(_screen) {
 case Screen::Menu:controls=xeenClickControls(InputKey::Escape);break;
 case Screen::Other:controls=xeenOtherOptionsControls(art,unsigned(endingRows().size()));break;
 case Screen::Difficulty:controls=xeenDifficultyControls(art);break;
 case Screen::PublicationFailure:controls=xeenSaveFailureControls(art);break;
 default:break;
 }
 _controlsScreen=_screen;_controlsPalette=shown.palette;_controls=std::move(controls);
 return _controls;
}
std::optional<MouseHint> XeenTitleFlow::mouseHint(int x,int y,const IndexedFrame &shown,const InputContext &context) {
 return xeenMouseHint(_services.text.language(),_services.font,_services.text.keyboard().get(),enhancedControls(shown).get(),context,x,y);
}
void XeenTitleFlow::presented(const IndexedFrame::Presentation &p) {
 if(!acceptsFrame(p))throw std::logic_error("Stale title presentation");
 _fadeAcquired=true;_animationAcquired=true;
}
void XeenTitleFlow::completeInput(const IndexedFrame::Presentation &p) {
 if(!acceptsFrame(p))throw std::logic_error("Stale title input handoff");_inputFrame=p;
}
void XeenTitleFlow::choose() {
 if(!_selected)return;
 const auto &slot=_slots[*_selected];
 if(slot.state==XeenSaveFile::Slot::State::Protected) {notice(saveDiagnostic(slot.reason,"Protected save. See the log."),_screen);return;}
 if(_screen==Screen::LoadSlots) {
  if(slot.state!=XeenSaveFile::Slot::State::Available || !slot.snapshot) {
   if(slot.state==XeenSaveFile::Slot::State::Older)notice("Unsupported older save format.",Screen::LoadSlots);
   return;
  }
  XeenSessionEntry entry;entry.kind=XeenSessionEntry::Kind::Load;entry.slot=*_selected;
  entry.path=_services.path(*_selected);entry.snapshot=std::make_shared<const XeenSaveSnapshot>(*slot.snapshot);entry.name=*slot.snapshot->name;
  _entry=std::move(entry);return;
 }
 _name.clear();
 setScreen(slot.state==XeenSaveFile::Slot::State::Empty?Screen::Name:Screen::Overwrite);
}
std::optional<IndexedFrame> XeenTitleFlow::handle(const PlayerAction &action,const IndexedFrame::Presentation &origin) {
 if(!acceptsInput(origin) || _entry || _fadeLevel<128 || !_fadeAcquired || _firstTitle)return {};
 if(const auto *typed=std::get_if<TextInputAction>(&action)) {
  if(_screen!=Screen::Name || typed->text.empty())return {};
  // Reject the whole input packet on unsupported codes; preserve accepted case.
  _name.type(typed->text,_services.font);_name.keyRedraw();
  render();return _frame;
 }
 const auto *keyAction=std::get_if<DialogKeyAction>(&action);
 const unsigned key=keyAction?lower(keyAction->key):std::holds_alternative<CancelInteractionAction>(action)?27:0;
 const bool escape=key==27;
 switch(_screen) {
 case Screen::Menu: {
  const auto button=buttonIndex(_services.text,"TITLE",key);
  if(escape)setScreen(Screen::Background);
  else if(button==0)newSlots();
  else if(button==1) {
   _slots=_services.slots();_selected.reset();
   const bool any=std::any_of(_slots.begin(),_slots.end(),[](const auto &s){return s.state!=XeenSaveFile::Slot::State::Empty;});
   if(!any)notice(str(_services.text.scalar("NO_SAVES")),Screen::Menu);else setScreen(Screen::LoadSlots);
  } else if(button==2){_page=0;setScreen(Screen::Credits);}
  else if(button==3)setScreen(Screen::Other);
  else return {};
  break;
 }
 case Screen::Background:
  setScreen(Screen::Menu);break;
 case Screen::Other:
  if(escape)setScreen(Screen::Menu);
  else if(const auto ending=buttonIndex(_services.text,"OTHER_ENDING",key); ending && _services.cloudsContext &&
          ((*ending==0 && _services.darksideWon) || (*ending==1 && _services.cloudsWon) || (*ending==2 && _services.worldWon))) {
   // The rows' program keys: Darkside, Clouds and World (E, V, W on the CD).
   XeenSessionEntry entry;entry.kind=*ending==0?XeenSessionEntry::Kind::DarksideEnding:*ending==2?XeenSessionEntry::Kind::WorldEnding:XeenSessionEntry::Kind::CloudsEnding;
   entry.score=1234567890;_entry=std::move(entry);
  }
  else if(const auto button=buttonIndex(_services.text,"OTHER",key)) {
   if(*button==0 && _services.darksideIntroCheck) {
    const auto error=_services.darksideIntroCheck();
    if(!error.empty())notice(error,Screen::Other);
    else {XeenSessionEntry entry;entry.kind=XeenSessionEntry::Kind::DarksideIntro;_entry=std::move(entry);}
   }else if(*button==1 && _services.cloudsContext && _services.cloudsIntroCheck) {
    const auto error=_services.cloudsIntroCheck();
    if(!error.empty())notice(error,Screen::Other);
    else {XeenSessionEntry entry;entry.kind=XeenSessionEntry::Kind::CloudsIntro;_entry=std::move(entry);}
   }else notice("not supported yet",Screen::Other);
  }else setScreen(Screen::Menu);
  break;
 case Screen::Credits:
  // DOS 0x0bb62..0x0bccd: any accepted input, Escape included, advances exactly one page.
  if(_page+1>=_services.credits.size())setScreen(Screen::Menu);else {++_page;render();}break;
 case Screen::Panel: {
  const auto button=buttonIndex(_services.text,"PANEL",key);
  if(!keyAction && !escape)return {};
  // DAT 0x1f036..0x1f047 dispatches the panel buttons and G/O/B/R; the
  // default at 0x1f2d7 stores Escape for every other key or click.
  if(key==kSoundKey && _interfaceLine){_services.switchSound();render();break;}
  if(key==kInterfaceKey && _interfaceLine){_services.switchInterface();render();break;}
  if(key==kTurningKey && _interfaceLine){_services.switchTurning();render();break;}
  if(escape || (!button && key!='g' && key!='o' && key!='b' && key!='r')){close();return {};}
  // DAT 0x1f2d7 stores Escape when O or B lacks its preceding stages.
  if((key=='o' && !(_clockGate&1)) || (key=='b' && (_clockGate&3)!=3)){close();return {};}
  // DAT 0x1f2a5..0x1f2d5 retains each acquired stage; E remains Efx.
  if(key=='g')_clockGate|=1;
  if(key=='o' && (_clockGate&1))_clockGate|=2;
  if(key=='b' && (_clockGate&3)==3)_clockGate|=4;
  if(key=='r' && _clockGate==7){_showClocks=true;_panelClockDeadline=0;render();break;}
  if(button==5){setScreen(Screen::Quit);break;}
  if(button==8){setScreen(Screen::Wizard);break;}
  if(button==0 || button==1 || button==6 || button==7){_services.soundOptions.toggle(*button);_soundToggle=*button;render();break;}
  if(button!=2 && button!=3 && button!=4)return {};
  const bool load=button==2;
  if(_services.combat){notice(str(_services.text.scalar(load?"NO_LOADING_IN_COMBAT":"NO_SAVING_IN_COMBAT")),Screen::Panel);break;}
  if(!_services.saveable){notice(_services.saveUnavailable,Screen::Panel);break;}
  if(!load && _services.saveRestricted){notice(str(_services.text.scalar("SAVE_RESTRICTED")),Screen::Panel);break;}
  _saveAs=!load && (button==4 || !_services.currentSlot);
  if(button==3 && !_saveAs) {
   XeenSessionEntry entry;entry.kind=XeenSessionEntry::Kind::Save;entry.slot=*_services.currentSlot;
   entry.name=_services.currentName;_entry=std::move(entry);break;
  }
  _slots=_services.slots();_selected.reset();_name.clear();
  if(load && std::none_of(_slots.begin(),_slots.end(),[](const auto &s){return s.state!=XeenSaveFile::Slot::State::Empty;}))
   notice(str(_services.text.scalar("NO_SAVES")),Screen::Panel);
  else setScreen(load?Screen::LoadSlots:Screen::SaveSlots);
  break;
 }
 case Screen::Quit:case Screen::Wizard:
  if(escape){setScreen(Screen::Panel);break;}
  if(const auto answer=xeenConfirmAnswer(key)) {
   if(!*answer)setScreen(Screen::Panel);
   else if(_screen==Screen::Wizard) {XeenSessionEntry entry;entry.kind=XeenSessionEntry::Kind::MrWizard;_entry=std::move(entry);}
   else {XeenSessionEntry entry;entry.kind=XeenSessionEntry::Kind::Exit;_entry=std::move(entry);}
  } else return {};
  break;
 case Screen::NewSlots:case Screen::LoadSlots:case Screen::SaveSlots: {
  const auto button=buttonIndex(_services.text,"CHOOSER",key);
  if(escape || button==12)setScreen(_services.panel?Screen::Panel:Screen::Menu);
  else if(button && *button>=2 && *button<=11) {
   _selected=*button-2;
   if(_slots[*_selected].state==XeenSaveFile::Slot::State::Protected)notice(saveDiagnostic(_slots[*_selected].reason,"Protected save. See the log."),_screen);else render();
  }
  else if(key==InputKey::Enter || button==15)choose();else return {};
  break;
 }
 case Screen::Overwrite:
  if(escape){setScreen(_services.panel?Screen::SaveSlots:Screen::NewSlots);break;}
  if(const auto answer=xeenConfirmAnswer(key)) {if(*answer)setScreen(Screen::Name);else setScreen(_services.panel?Screen::SaveSlots:Screen::NewSlots);}else return {};
  break;
 case Screen::Name:
  if(!keyAction && !escape)return {};
  if(escape)setScreen(_services.panel?Screen::SaveSlots:Screen::NewSlots);
  else if(key==InputKey::Enter && !_name.value().empty()) {
   if(_services.panel){XeenSessionEntry entry;entry.kind=XeenSessionEntry::Kind::Save;entry.slot=*_selected;entry.name=_name.value();_entry=std::move(entry);}
   else setScreen(Screen::Difficulty);
  }else {if(key==8)_name.backspace();_name.keyRedraw();render();}
  break;
 case Screen::Difficulty: {
  const auto button=buttonIndex(_services.text,"DIFFICULTY",key);
  if(escape){setScreen(Screen::NewSlots);break;}
  if(button) {
   XeenSessionEntry entry;entry.kind=XeenSessionEntry::Kind::New;entry.slot=*_selected;entry.path=_services.path(*_selected);
   entry.name=_name.value();entry.difficulty=*button==0?XeenDifficulty::Adventurer:XeenDifficulty::Warrior;_entry=std::move(entry);
  }else return {};
  break;
 }
 case Screen::Notice:case Screen::SavedNotice:setScreen(_noticeReturn);break;
 case Screen::PublicationFailure: {
  XeenSessionEntry entry;entry.kind=escape?XeenSessionEntry::Kind::CancelNew:XeenSessionEntry::Kind::Retry;_entry=std::move(entry);break;
 }
 }
 return _frame;
}
std::optional<IndexedFrame> XeenTitleFlow::animate(std::uint64_t milliseconds) {
 return animateAt(PresentationClock::fromMilliseconds(milliseconds));
}
std::optional<IndexedFrame> XeenTitleFlow::animateAt(std::uint64_t nanoseconds) {
 const auto milliseconds=nanoseconds/1000000;
 if(!_closed && !_entry && _screen==Screen::Name) {
  if(!_name.animate(milliseconds))return {};
  render(false);return _frame;
 }
 if(_services.panel) {
  // Shift+F11, Ctrl+F11 or Alt+F11 while the panel is open.
  if(!_closed && !_entry && _screen==Screen::Panel && _interfaceLine &&
   (_services.enhanced()!=_panelEnhanced || _services.soundDevice()!=_panelDevice || _services.smoothTurning()!=_panelSmooth)){render();return _frame;}
  if(!clocksVisible() || _entry)return {};
  if(!_panelClockDeadline){_panelClockDeadline=PresentationClock::after(nanoseconds,1);return {};}
  if(nanoseconds<_panelClockDeadline)return {};
  _panelClockDeadline=PresentationClock::after(nanoseconds,1);render(false);return _frame;
 }
 if(!_closed && !_entry && _fadeLevel<128) {
  // DAT 0x3fe76/0x43fca: every palette write waits for emulated VGA
  // retrace. A late host acquires every level; it never skips to catch up.
  if(!_fadeAcquired)return {};
  if(!_fadeDeadline){_fadeDeadline=PresentationClock::retraceAfter(nanoseconds);return {};}
  if(nanoseconds<_fadeDeadline)return {};
  _fadeLevel=std::min(128u,_fadeLevel+_fadeStep);
  _fadeDeadline=PresentationClock::retraceAfter(nanoseconds);_fadeAcquired=false;_animationAcquired=false;
  render(false);if(_fadeLevel==128)_deadline=_firstTitle?nanoseconds:PresentationClock::after(nanoseconds,4);return _frame;
 }
 if(_closed || _entry || !animating(_screen))return {};
 if(!_animationAcquired)return {};
 // DAT 0x0bea4 returns directly into 0x0bee7: publish the first phase
 // before its four-tick poll. The initial background fade is not that poll.
 if(_firstTitle) {
  _firstTitle=false;_animationAcquired=false;_deadline=PresentationClock::after(nanoseconds,4);
  render(false);return _frame;
 }
 if(!_deadline){_deadline=PresentationClock::after(nanoseconds,4);return {};}
 if(nanoseconds<_deadline)return {};
 _deadline=PresentationClock::after(nanoseconds,4);
 _phase=(_phase+1)%_services.animation.size();_animationAcquired=false;render(false);return _frame;
}
}

namespace mmodern { void XeenTitleFlow::soundOptions(XeenSoundOptions value) {_services.soundOptions=value;render();} }
