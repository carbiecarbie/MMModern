// M124 Part C: the buttons, number pads, hints and wider Info of the Enhanced
// interface over original resources. Every window fits in both languages, and
// a button ends exactly where the key it stands for ends.
#include "XeenTestInstallation.h"
#include "XeenTrainingTestSupport.h"
#include "app/XeenEnhancedControls.h"
#include "app/XeenTitleFlow.h"
#include "formats/xeen/XeenRussianTranslation.h"
#include "platform/sdl/XeenMainScreenInput.h"
#include "games/xeen/XeenEnhancedText.h"
#include <fstream>
#include <iostream>
#include <set>
#include <sstream>
using namespace training_test;
namespace fs=std::filesystem;
namespace {
using S=XeenLearnedSpell;
using Actions=std::vector<PlayerAction>;
fs::path pictures; // Optional last argument: where to write what is drawn.

void expect(bool value,const std::string &what){if(!value)throw std::runtime_error(what);}
void picture(const IndexedFrame &frame,const std::string &name,std::vector<const EnhancedPicture *> over) {
    if(pictures.empty())return;
    std::vector<unsigned char> rgb;rgb.reserve(320*200*3);
    for(const auto pixel:frame.pixels)for(unsigned c=0;c<3;++c)rgb.push_back(frame.palette[pixel*3+c]);
    for(const auto *p:over)for(int y=0;y<p->image.height;++y)for(int x=0;x<p->image.width;++x)
        if(const auto value=p->image.pixels[std::size_t(y)*p->image.width+x])for(unsigned c=0;c<3;++c)
            rgb[(std::size_t(p->y+y)*320+p->x+x)*3+c]=static_cast<unsigned char>(value>>(16-8*c));
    std::ofstream out(pictures/(name+".ppm"),std::ios::binary);out<<"P6\n320 200\n255\n";
    out.write(reinterpret_cast<const char *>(rgb.data()),std::streamsize(rgb.size()));
}
bool inside(const EnhancedPicture &p) {
    return p.image.width>0 && p.image.height>0 && p.x>=0 && p.y>=0 && p.x+p.image.width<=320 && p.y+p.image.height<=200 &&
        p.image.pixels.size()==std::size_t(p.image.width)*p.image.height;
}
// "e" is Escape, "d" Backspace, "o" Enter and a digit itself.
char code(const PlayerAction &action) {
    if(const auto *text=std::get_if<TextInputAction>(&action))return text->text.size()==1?text->text[0]:'?';
    if(const auto *key=std::get_if<DialogKeyAction>(&action))return key->key==InputKey::Escape?'e':key->key==InputKey::Enter?'o':key->key==8?'d':'?';
    return std::holds_alternative<WaitAction>(action)?'w':std::holds_alternative<MapAction>(action)?'m':std::holds_alternative<ToggleAutomapAction>(action)?'=':'?';
}
void layout(const std::string &name,const IndexedFrame &frame,const XeenControls &controls,const std::string &codes) {
    expect(bool(controls),name+": no controls");
    std::string found;std::vector<const EnhancedPicture *> drawn;
    for(const auto &p:controls->pictures){expect(inside(p),name+": window outside the screen");drawn.push_back(&p);}
    picture(frame,name,drawn);
    for(const auto &b:controls->buttons) {
        found+=code(b.action);
        expect(b.left>=0 && b.top>=0 && b.right<=320 && b.bottom<=200 && b.right-b.left>=20 && b.bottom-b.top>=10,name+": button place");
        expect(inside(b.pressed),name+": pressed picture");
        // Pressing shows, and the whole button and nothing else answers.
        expect(std::any_of(b.pressed.image.pixels.begin(),b.pressed.image.pixels.end(),[](auto p){return p!=0;}),name+": press is invisible");
        for(int y=b.top;y<b.bottom;++y)for(int x=b.left;x<b.right;++x)expect(controls->at(x,y)==&b,name+": buttons overlap");
        drawn.push_back(&b.pressed);
    }
    expect(!controls->at(0,0) && !controls->at(319,199),name+": a click elsewhere hits a button");
    expect(found==codes,name+": actions are "+found);
    if(!controls->buttons.empty())picture(frame,name+"-pressed",drawn);
}
void layouts(XeenAssetSource &assets,const std::string &language) {
    assets.loadPalette("mm4.pal",XeenSceneArchive::Clouds);
    const auto frame=assets.snapshot();
    const XeenFontFormat font(assets.readArchiveResource("fnt",XeenSceneArchive::DarksideOnly),assets.language());
    const XeenControlArt art{assets.uiText(),font,frame,[&](auto &on,const char *name,unsigned index,int x,int y){assets.drawDialogSprite(on,name,index,x,y);}};
    const XeenTextRenderer renderer(font);
    for(unsigned id=0;id<=unsigned(XeenEnhancedText::SpellsLast);++id)
        expect(renderer.textWidth(xeenEnhancedText(assets.language(),XeenEnhancedText(id)),XeenFontSize::Reduced)>0,"missing word");
    layout(language+"-wait",frame,xeenStripControls(art,false,true,1),"w");
    layout(language+"-combat",frame,xeenStripControls(art,true,true,1),"m=");
    expect(xeenStripControls(art,true,false,1)->buttons.empty() && xeenStripControls(art,true,false,1)->pictures[0].image.pixels==xeenStripControls(art,true,true,1)->pictures[0].image.pixels,"buttons that only show");
    layout(language+"-on-whom",frame,xeenOnWhomControls(art),"e");
    layout(language+"-element",frame,xeenElementControls(art),"e");
    for(unsigned members=1;members<=6;++members)layout(language+"-who-will",frame,xeenWhoWillControls(art,members),"e");
    layout(language+"-beacon",frame,xeenBeaconControls(art),"e");
    layout(language+"-town-portal",frame,xeenTravelPadControls(art,true),"12345doe");
    layout(language+"-teleport",frame,xeenTravelPadControls(art,false),"123456789doe");
    layout(language+"-arena",frame,xeenArenaPadControls(art),"123456789d0oe");
    layout(language+"-bank",frame,xeenBankPadControls(art),"123456789d0oe");
    layout(language+"-difficulty",frame,xeenDifficultyControls(art),"e");
    layout(language+"-save-failure",frame,xeenSaveFailureControls(art),"e");
    for(unsigned endings=0;endings<=3;++endings)layout(language+"-other-"+std::to_string(endings),frame,xeenOtherOptionsControls(art,endings),"e");
    // A window that grows leaves what the original shows in sight.
    const auto element=xeenElementControls(art);const auto &grown=element->pictures[0];
    for(int y=91;y<121;++y)for(int x=58;x<174;++x)expect(!grown.image.pixels[std::size_t(y-grown.y)*grown.image.width+x-grown.x],"the elements are covered");
    // Info: each number of rows, and the widest numbers.
    XeenGameplayContext context;context.day=8;context.year=610;context.minutes=480;
    expect(!xeenInfoControls(art,frame,context,"Wizard Eye"),"Info without a spell is the original one");
    std::vector<std::function<void()>> set;
    for(const unsigned i:{0u,2u,3u,4u,5u})set.push_back([&context,i]{context.lightAndResistances[i]=255;});
    for(const auto effect:{XeenPartyEffect::Levitate,XeenPartyEffect::WalkOnWater,XeenPartyEffect::Clairvoyance,XeenPartyEffect::WizardEye,
        XeenPartyEffect::Bless,XeenPartyEffect::Heroism,XeenPartyEffect::HolyBonus,XeenPartyEffect::PowerShield})set.push_back([&context,effect]{context.effects[effect]=255;});
    int last=0;
    for(std::size_t n=0;n<set.size();++n) {
        set[n]();const auto info=xeenInfoControls(art,frame,context,"Wizard Eye");
        layout(language+"-info-"+std::to_string(n+1),frame,info,"");
        const auto original=xeenInfoPopup(assets.uiText(),context).bounds;const auto &p=info->pictures[0];
        expect(p.x<=original.left && p.y<=original.top && p.x+p.image.width>=original.right && p.y+p.image.height>=original.bottom,"the original Info still shows");
        expect(p.image.height>=last || n<6,"Info shrinks");last=p.image.height;
    }
    // Hints: every button of the main screen has a name, and the key that the
    // program of this language takes.
    const auto &keyboard=assets.uiText().keyboard();
    std::set<std::vector<std::uint32_t>> images;
    for(const auto screen:{MainScreen::Exploration,MainScreen::Combat}) {
        InputContext input;input.mainScreen=screen;const auto strip=xeenStripControls(art,screen==MainScreen::Combat,true,1);unsigned count=0;
        std::set<std::pair<int,int>> places;std::vector<EnhancedPicture> shown;
        for(int y=0;y<200;++y)for(int x=0;x<320;++x) {
            const auto button=xeenMainScreenButtonAt(x,y,screen);const auto *added=strip->at(x,y);
            if(!button && !added)continue;
            if(!places.insert(added?std::make_pair(added->left,added->top):std::make_pair(button->x,button->y)).second)continue;
            const auto hint=xeenMouseHint(assets.language(),font,keyboard.get(),strip.get(),input,x,y);
            // The top of the compass is still the view, and combat has no steps.
            if(!hint) {
                expect(button && ((button->frame==18 && y<=140) || screen==MainScreen::Combat),"button without a name");
                places.erase({button->x,button->y});continue;
            }
            ++count;expect(inside(hint->picture) && x>=hint->left && x<hint->right && y>=hint->top && y<hint->bottom,"hint place");
            // It never covers the button that it names.
            expect(hint->picture.y+hint->picture.image.height<=hint->top || hint->picture.y>=hint->bottom,"hint over its button");
            shown.push_back(hint->picture);images.insert(hint->picture.image.pixels);
        }
        expect(count>=(screen==MainScreen::Combat?13u:17u),"hints of a screen: "+std::to_string(count));
        for(std::size_t n=0;n<shown.size();++n)picture(frame,language+(screen==MainScreen::Combat?"-hint-combat-":"-hint-")+std::to_string(n),{&shown[n]});
        input.dialog=std::make_shared<const DialogInput>();
        expect(!xeenMouseHint(assets.language(),font,keyboard.get(),nullptr,input,246,85),"hint under a window");
    }
    expect(images.size()>=20,"hints repeat");
    std::cout<<language<<": buttons, pads, Info and hints fit\n";
}
// Runs one screen as the window does.
struct Play:Fixture {
    Play(Inputs &in,const XeenSaveSnapshot &save,const XeenEventFile *city=nullptr):Fixture(in,save,false,city) {
        flow->mapName=[&in](auto id){return in.assets.mapName(id);};
        flow->drawBankArt=[&in](auto &image){in.assets.drawBank(image);};
    }
    InputContext input(){return flow->inputContext(flow->frame().presentation());}
    std::shared_ptr<const EnhancedControls> controls(){return flow->enhancedControls(flow->frame(),input());}
    void pulse(){now+=125;flow->beginCycle(++cycle);if(auto image=flow->updatePresentation())present(*image);}
    void quiet(const std::string &what){for(unsigned n=0;n<1000 && !flow->canSave();++n){if(const auto d=input().dialog;d && d->anyKey)act(AcknowledgeAction{});pulse();}expect(flow->canSave(),what+": did not settle");}
    void until(const std::string &what,const std::function<bool()> &done){for(unsigned n=0;n<1000 && !done();++n)pulse();expect(done(),what+": never came");}
    void press(char wanted,const std::string &what) {
        const auto shown=controls();expect(bool(shown) && shown==controls(),what+": controls missing or redrawn without need");
        for(const auto &b:shown->buttons)if(code(b.action)==wanted) {
            const auto *hit=shown->at((b.left+b.right)/2,(b.top+b.bottom)/2);expect(hit==&b,what+": hit");act(b.action);return;
        }
        throw std::runtime_error(what+": no button "+wanted);
    }
};
PlayerAction key(char c) {
    return c=='e'?PlayerAction{DialogKeyAction{InputKey::Escape}}:c=='o'?PlayerAction{DialogKeyAction{InputKey::Enter}}:c=='d'?PlayerAction{DialogKeyAction{8}}:PlayerAction{TextInputAction{std::string(1,c)}};
}
// The same steps with the keys and with the new buttons end in the same game.
void equal(Inputs &in,const std::string &what,const XeenSaveSnapshot &source,const std::function<void(Play &)> &reach,const std::string &steps,bool changes,
        const XeenEventFile *city=nullptr,const std::function<void(Play &)> &leave={}) {
    Play keys(in,source,city),buttons(in,source,city);
    const auto start=XeenSaveFormat::encode(keys.snapshot());
    reach(keys);reach(buttons);
    for(const char step:steps){keys.act(key(step));buttons.press(step,what);}
    const auto magic=[](Play &p){return std::pair<int,int>(p.p.roster.at(p.p.party.activeRosterIds()[0]).currentSp,int(p.p.purse->gems));};
    expect(magic(keys)==magic(buttons),what+": the cost differs from the keys");
    if(leave){leave(keys);leave(buttons);}
    keys.quiet(what);buttons.quiet(what);
    const auto first=XeenSaveFormat::encode(keys.snapshot()),second=XeenSaveFormat::encode(buttons.snapshot());
    expect(first==second,what+": the saved game differs from the keys");
    expect((start!=second)==changes,what+": unexpected change");
}
XeenSaveSnapshot caster(Inputs &in,S spell) {
    auto s=in.service();
    for(auto &m:s.maps)if(m.monsters)for(auto &a:m.monsters->slots){a.x=a.y=-128;a.lifecycle=XeenActorLifecycle::Defeated;a.accounted=true;}
    const auto id=unsigned(spell);
    const auto cls=XeenLearnedSpellRules::slotForSpell(XeenSpellCategory::Wizardry,id)?XeenCharacterClass::Sorcerer:XeenCharacterClass::Cleric;
    auto &c=s.characters[s.activeRosterIds[0]];
    c.characterClass=cls;c.weapons={};c.armor={};c.accessories={};c.hasSpells=true;c.learnedSpells.emplace();c.learnedSpells->fill(1);
    c.currentSp=300;c.currentSpell=std::uint8_t(*XeenLearnedSpellRules::slotForSpell(*XeenLearnedSpellRules::categoryForClass(cls),id));
    s.journey->purse->gems=1000;return s;
}
void screens(Inputs &in) {
    const auto cast=[](Play &p){p.act(CastSpellAction{});p.act(SelectMemberAction{0});p.act(DialogKeyAction{'c'});
        p.until("cast",[&]{const auto c=p.input();return c.readyForAction && c.dialog && c.dialog->waits() && p.controls() && !p.controls()->buttons.empty();});};
    // A cancelled spell keeps its cost, as with the key.
    equal(in,"On whom",caster(in,S::FirstAid),cast,"e",true);
    equal(in,"Which element",caster(in,S::ProtectionFromElements),cast,"e",true);
    equal(in,"Lloyd's Beacon",caster(in,S::LloydsBeacon),cast,"e",true);
    equal(in,"Town Portal cancelled",caster(in,S::TownPortal),cast,"3de",true);
    equal(in,"Teleport cancelled",caster(in,S::Teleport),cast,"7e",true);
    equal(in,"Teleport",caster(in,S::Teleport),cast,"9d1o",true);
    // Bank: 105 of gold, then a cancelled amount.
    XeenSaveSnapshot bank=in.service();
    for(const auto &record:in.city.records)if(record.x==26 && record.y==17 && record.line==0)
        bank.camera={28,26,17,record.direction==4?XeenDirection::North:XeenDirection(record.direction)};
    const auto amount=[](Play &p) {
        p.act(InteractionAction{});p.until("Bank",[&]{const auto c=p.input();return c.dialog && c.dialog->key('d');});
        p.act(DialogKeyAction{'d'});p.act(DialogKeyAction{'o'});expect(p.input().dialog->textEntry,"Bank amount");
    };
    const auto depart=[](Play &p){for(unsigned n=0;n<100 && !p.flow->canSave();++n){if(const auto d=p.input().dialog;d && d->anyKey)p.act(AcknowledgeAction{});if(!p.flow->canSave())p.act(CancelInteractionAction{});if(!p.flow->canSave())p.pulse();}};
    equal(in,"Bank",bank,amount,"1045dd5o",true,nullptr,depart);
    equal(in,"Bank cancelled",bank,amount,"12e",true,nullptr,depart);
    // An Event that asks who will do it.
    auto here=in.service();
    const auto record=[&](unsigned line,unsigned opcode,std::vector<std::uint8_t> values){XeenEventRecord r;r.x=here.camera.x;r.y=here.camera.y;r.direction=4;r.line=std::uint8_t(line);r.opcode=std::uint8_t(opcode);r.parameters=std::move(values);r.lengthField=std::uint8_t(5+r.parameters.size());r.fileOffset=line*10;return r;};
    const XeenEventFile city{28,"maze0028.evt",true,{record(0,0x20,{0,0}),record(1,0x0c,{0,0,104,3}),record(2,0x12,{})}};
    const auto ask=[](Play &p){p.act(InteractionAction{});p.until("who will",[&]{return p.controls() && !p.controls()->buttons.empty() && p.input().dialog;});};
    equal(in,"Who will",here,ask,"e",false,&city);
}
void mainScreen(Inputs &in) {
    auto source=caster(in,S::FirstAid);
    source.journey->context->effects[XeenPartyEffect::Bless]=12;source.journey->context->lightAndResistances[0]=3;
    Play keys(in,source),buttons(in,source);
    keys.act(WaitAction{});keys.quiet("wait");buttons.press('w',"Wait");buttons.quiet("Wait");
    expect(XeenSaveFormat::encode(keys.snapshot())==XeenSaveFormat::encode(buttons.snapshot()),"Wait differs from its key");
    // Asking for the pictures changes nothing, and Info only shows.
    const auto before=XeenSaveFormat::encode(buttons.snapshot());
    buttons.act(InfoAction{});keys.act(InfoAction{});
    const auto info=buttons.controls();
    expect(info && info==buttons.controls() && !info->pictures.empty() && info->buttons.empty(),"Info with a spell in force");
    expect(buttons.flow->frame().pixels==keys.flow->frame().pixels,"the game's own Info changed");
    expect(buttons.flow->mouseHint(246,85,buttons.flow->frame(),buttons.input())==std::nullopt,"hint under Info");
    buttons.act(AcknowledgeAction{});
    expect(XeenSaveFormat::encode(buttons.snapshot())==before,"the controls changed the game");
}
void title(XeenAssetSource &assets,const std::string &language) {
    using Screen=XeenTitleFlow::Screen;
    const XeenFontFormat font(assets.readArchiveResource("fnt",XeenSceneArchive::DarksideOnly),assets.language());
    auto services=XeenTitleFlow::original(assets,font,[]{return std::array<XeenSaveFile::Slot,10>{};},[](unsigned slot){return fs::path("controls-test")/std::to_string(slot);});
    XeenTitleFlow flow(services);std::uint64_t now=1;
    const auto present=[&]{flow.presented(flow.frame().presentation());flow.completeInput(flow.frame().presentation());};
    const auto settle=[&]{present();for(unsigned n=0;n<80 && !flow.inputContext(flow.frame().presentation()).readyForAction;++n){now+=20;flow.animate(now);present();}};
    const auto send=[&](const PlayerAction &action){flow.handle(action,flow.frame().presentation());settle();};
    settle();
    expect(!flow.enhancedControls(flow.frame()),language+": the background takes no new click");
    send(DialogKeyAction{InputKey::Escape});expect(flow.screen()==Screen::Menu,language+": title menu");
    const auto menu=flow.enhancedControls(flow.frame());
    expect(menu && menu->pictures.empty() && menu->buttons.empty() && menu->elsewhere && code(*menu->elsewhere)=='e',language+": a click beside the menu");
    send(*menu->elsewhere);expect(flow.screen()==Screen::Background,language+": the menu closes");
    send(DialogKeyAction{InputKey::Escape});
    const auto wanted=[&](std::size_t row){const auto hits=flow.inputContext(flow.frame().presentation()).dialog->hits;send(*flow.inputContext(flow.frame().presentation()).dialog->click(hits.at(row).left+2,hits.at(row).top+2));};
    wanted(3);expect(flow.screen()==Screen::Other,language+": Other Options");
    const auto other=flow.enhancedControls(flow.frame());
    layout(language+"-title-other",flow.frame(),xeenOtherOptionsControls({assets.uiText(),font,flow.frame(),services.draw,true},0),"e");
    expect(other && other==flow.enhancedControls(flow.frame()) && other->buttons.size()==1,language+": Other Options button");
    for(const auto &hit:flow.inputContext(flow.frame().presentation()).dialog->hits)
        expect(!other->at(hit.left,hit.top) && !other->at(hit.right-1,hit.bottom-1),language+": ESC over a row");
    send(other->buttons[0].action);expect(flow.screen()==Screen::Menu,language+": Other Options closes");
    std::cout<<language<<": title passed\n";
}
}
int main(int argc,char **argv) {
    try {
        if(argc<2 || argc>4)throw std::runtime_error("Usage: mmodern_enhanced_controls_tests <cd-game-dir> [<russian-dir> [pictures-dir]]");
        if(argc==4){pictures=fs::u8path(argv[3]);fs::create_directories(pictures);}
        const auto english=xeenTestInstallationDetector().detect(fs::u8path(argv[1]));
        expect(english && english->uiModule && !english->translation,"CD installation");
        if(argc==2) {
            Inputs in(*english);layouts(in.assets,"english");title(in.assets,"english");
            // The game's own status lines are not part of the result.
            std::ostringstream captured;auto *out=std::cout.rdbuf(captured.rdbuf());
            try {mainScreen(in);screens(in);} catch(...) {std::cout.rdbuf(out);throw;}
            std::cout.rdbuf(out);std::cout<<"Every new button equals its key\n";
        } else {
            auto russian=*english;russian.translation=XeenRussianTranslation::open(fs::u8path(argv[2]));
            XeenAssetSource assets(russian,320,200);layouts(assets,"russian");title(assets,"russian");
            if(!pictures.empty()){XeenAssetSource first(*english,320,200);layouts(first,"english");}
        }
        return 0;
    } catch(const std::exception &error) {std::cerr<<error.what()<<'\n';return 1;}
}
