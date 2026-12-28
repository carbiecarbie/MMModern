// M124 Part C: the buttons, number pads, hints and wider Info of the Enhanced
// interface over original resources. Every window fits in both languages, and
// a button ends exactly where the key it stands for ends.
#include "XeenTestInstallation.h"
#include "XeenTrainingTestSupport.h"
#include "app/XeenEnhancedControls.h"
#include "app/XeenTitleFlow.h"
#include "formats/xeen/XeenRussianTranslation.h"
#include "formats/xeen/XeenVoc.h"
#include "games/xeen/XeenCharacterRules.h"
#include "games/xeen/XeenLearnedSpellRules.h"
#include "platform/sdl/XeenMainScreenInput.h"
#include "games/xeen/XeenEnhancedItems.h"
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
    return std::holds_alternative<WaitAction>(action)?'w':std::holds_alternative<MapAction>(action)?'m':std::holds_alternative<ToggleAutomapAction>(action)?'=':std::holds_alternative<RepeatSpellAction>(action)?'*':'?';
}
void layout(const std::string &name,const IndexedFrame &frame,const XeenControls &controls,const std::string &codes) {
    expect(bool(controls),name+": no controls");
    std::string found;std::vector<const EnhancedPicture *> drawn;
    for(const auto &p:controls->pictures){expect(inside(p),name+": window outside the screen");drawn.push_back(&p);}
    picture(frame,name,drawn);
    for(const auto &b:controls->buttons) {
        found+=code(b.action);
        expect(b.left>=0 && b.top>=0 && b.right<=320 && b.bottom<=200 && b.right-b.left>=(code(b.action)=='*'?14:20) && b.bottom-b.top>=10,name+": button place");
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
    // The star, with the longest names it can have, and the list's own window.
    const XeenStripSpell star{1,"Protection from Elements","WWWWWWWWWWWWWWW"};
    layout(language+"-wait-star",frame,xeenStripControls(art,false,true,1,star),"w*");
    layout(language+"-combat-star",frame,xeenStripControls(art,true,true,1,star),"m=*");
    for(const std::size_t count:{0u,10u,11u,39u})for(const std::size_t first:{std::size_t(0),std::size_t(count>10?count-10:0)}) {
        const auto controls=xeenSpellControls(art,&frame,xeenSpellScroll(1,first,count));
        expect(controls->pictures.size()==(count>10?2u:1u) && controls->buttons.empty(),language+": spell window");
        for(const auto &p:controls->pictures)expect(inside(p),language+": spell window outside the screen");
        // The game's own buttons stay in sight, to show their press.
        const auto &p=controls->pictures[0];
        for(int y=108;y<128;++y)for(int x=234;x<259;++x)expect(!p.image.pixels[std::size_t(y-p.y)*p.image.width+x-p.x],"the Cast button is covered");
    }
    for(const auto spell:{XeenEnhancedText::SpellInfo})expect(!xeenEnhancedText(assets.language(),spell).empty(),"Info has no word");
    // Every description of the Guild fits its window.
    {
        const auto texts=xeenSpellDescriptions(assets.readArchiveResource("spldesc.bin"),assets.language());
        const auto names=XeenLearnedSpellNames::parse(*assets.readLearnedSpellNamesFromDarkArchive());
        const auto catalog=XeenItemCatalog::unavailable();
        for(unsigned id=0;id<76 && id<texts.size();++id) {
            const auto facts=xeenSpellFacts(assets.language(),names,texts,std::uint8_t(id),255);
            // Only three descriptions change, and only in the wrong words.
            const bool wrong=id==unsigned(S::DeadlySwarm) || id==unsigned(S::MoonRay) || id==unsigned(S::StarBurst);
            expect((facts.description!=texts[id])==wrong,language+": corrected description "+std::to_string(id));
            // Exactly the wrong words, in the words of each language (cp866).
            const auto swapped=[&](std::string english,std::string right,std::string russian,std::string correct) {
                const bool other=assets.language()==XeenLanguage::Russian;const auto &from=other?russian:english,&to=other?correct:right;
                auto text=texts[id];const auto at=text.find(from);expect(at!=std::string::npos,language+": the wrong words are not there");return text.replace(at,from.size(),to);
            };
            if(id==unsigned(S::DeadlySwarm))expect(facts.description==swapped(" 25 "," 40 "," 25 "," 40 "),language+": Deadly Swarm");
            if(id==unsigned(S::MoonRay))expect(facts.description==swapped("member of 30 ","member of 1 to 30 "," 30 \xa5\xa4\xa8\xad\xa8\xe6"," \xae\xe2 1 \xa4\xae 30 \xa5\xa4\xa8\xad\xa8\xe6"),language+": Moon Ray");
            if(id==unsigned(S::StarBurst))expect(facts.description==swapped(" Physical "," Fire "," \x94\xa8\xa7\xa8\xe7\xa5\xe1\xaa\xae\xa3\xae "," \x8e\xa3\xad\xa5\xad\xad\xae\xa3\xae "),language+": Star Burst");
            if(wrong)for(const std::string kept:{"another text","a 25 b 25 c member of 30 , member of 30 , Physical Physical"})
                expect(xeenCorrectedSpellText(assets.language(),id,kept)==kept,language+": another text was corrected");
            const auto view=xeenSpellDetailsView({assets.uiText(),font,catalog,frame.palette},facts);
            const EnhancedPicture window{view.window,view.x,view.y};
            expect(inside(window),language+": description window "+std::to_string(id));
            picture(frame,language+"-spell-"+std::to_string(id),{&window});
            for(const bool info:{true,false}) {
                const auto guild=xeenGuildSpellControls(art,facts,999999,info);
                expect(guild->pictures.size()==1 && guild->buttons.empty() && inside(guild->pictures[0]),language+": Guild window "+std::to_string(id));
                const auto &p=guild->pictures[0];
                // It covers the original window, but for the buttons.
                for(int y=23;y<163;++y)for(int x=65;x<250;++x) {
                    const bool button=!info && y>=133 && y<153 && ((x>=120 && x<144) || (x>=176 && x<200));
                    if(button==bool(p.image.pixels[std::size_t(y-p.y)*p.image.width+x-p.x]))
                        expect(x<73 || x>=242 || y<31 || y>=155,language+": Guild window with a hole or without a button");
                }
                picture(frame,language+(info?"-guild-":"-buy-")+std::to_string(id),{&p});
            }
        }
    }
    {
        const auto names=XeenLearnedSpellNames::parse(*assets.readLearnedSpellNamesFromDarkArchive());const std::vector<std::string> texts(76,"text");
        const auto lines=[&](S spell,unsigned level) {
            std::string all;
            for(const auto &line:xeenSpellFactLines(XeenLanguage::English,xeenSpellFacts(XeenLanguage::English,names,texts,std::uint8_t(spell),level)))
                {for(std::size_t n=0;n<line.size();++n)if(line[n]=='\f')n+=2;else all+=line[n];all+='|';}
            return all;
        };
        const auto same=[&](S spell,unsigned level,const std::string &wanted){const auto got=lines(spell,level);expect(got==wanted,"spell lines: "+got);};
        same(S::ColdRay,30,"Damage  60-120|Cost  60 SP / 4 gems|");same(S::ColdRay,29,"Damage  58-116|Cost  58 SP / 4 gems|");
        same(S::MoonRay,30,"Damage  30|Heals  1-30|Cost  60 SP / 10 gems|");same(S::FingerOfDeath,30,"Damage  up to 50|Cost  10 SP / 4 gems|");
        same(S::FirstAid,30,"Heals  6|Cost  1 SP / 0 gems|");same(S::Light,30,"Cost  1 SP / 0 gems|");
        same(S::HolyWord,30,"Cost  100 SP / 20 gems|");same(S::RaiseDead,30,"Cost  50 SP / 10 gems|");
    }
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
        InputContext input;input.mainScreen=screen;unsigned count=0;
        XeenStripSpell shownStar=star;if(screen==MainScreen::Combat)shownStar.caster.clear();
        const auto strip=xeenStripControls(art,screen==MainScreen::Combat,true,1,shownStar);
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
        expect(count>=(screen==MainScreen::Combat?14u:18u),"hints of a screen: "+std::to_string(count));
        for(std::size_t n=0;n<shown.size();++n)picture(frame,language+(screen==MainScreen::Combat?"-hint-combat-":"-hint-")+std::to_string(n),{&shown[n]});
        input.dialog=std::make_shared<const DialogInput>();
        expect(!xeenMouseHint(assets.language(),font,keyboard.get(),nullptr,input,246,85),"hint under a window");
    }
    expect(images.size()>=20,"hints repeat");
    // The star names any spell on the screen; the caster gives way first.
    const auto spellNames=XeenLearnedSpellNames::parse(*assets.readLearnedSpellNamesFromDarkArchive());
    InputContext exploring;exploring.mainScreen=MainScreen::Exploration;
    const auto width=[&](const std::string &spell,const std::string &caster) {
        const auto strip=xeenStripControls(art,false,true,1,XeenStripSpell{1,spell,caster});const auto &b=strip->buttons.back();
        const auto hint=xeenMouseHint(assets.language(),font,keyboard.get(),strip.get(),exploring,b.left+2,b.top+2);
        expect(hint && inside(hint->picture) && hint->picture.image.width<=316,"the star's hint for "+spell);return hint->picture.image.width;
    };
    for(unsigned id=0;id<76;++id)if(!spellNames.names[id].empty())
        expect(width(spellNames.names[id],"Rebecca")>width(spellNames.names[id],""),"the hint has no caster for "+spellNames.names[id]);
    width("Protection from Elements","WWWWWWWWWWWWWWW");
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
// The amounts of a description are the bounds of what the rules deal to a target
// that resists nothing, and asking for them draws nothing.
void spellAmounts(Inputs &in) {
    Play f(in,in.base());XeenCombatRandom random(7);
    const std::set<S> none{S::Sleep,S::BeastMaster,S::Hypnotize,S::DragonSleep,S::MassDistortion,S::HolyWord};
    unsigned hurting=0,healing=0;
    for(unsigned id=0;id<76;++id)for(const unsigned level:{0u,1u,7u,30u,200u,510u}) {
        const auto spell=XeenLearnedSpellRules::supported(std::uint8_t(id));expect(spell.has_value(),"unknown spell");
        const auto amounts=xeenSpellAmounts(*spell,level);const auto what="spell "+std::to_string(id)+" at level "+std::to_string(level);
        const auto same=[&](const std::optional<XeenSpellAmount> &shown,const std::function<unsigned()> &roll,const char *kind) {
            expect(shown.has_value(),what+": no "+kind);
            unsigned low=~0u,high=0;for(unsigned n=0;n<300;++n){const auto value=roll();low=std::min(low,value);high=std::max(high,value);}
            expect(shown->low==low && shown->high==high,what+": "+kind+" "+std::to_string(shown->low)+"-"+std::to_string(shown->high)+", dealt "+std::to_string(low)+"-"+std::to_string(high));
        };
        const auto draw=[&]{return XeenConsequenceDraw{random,1000};};
        const bool contact=XeenLearnedSpellRules::target(std::uint8_t(id))==XeenSpellTarget::Contact;
        expect(amounts.damage.has_value()==(contact && !none.count(*spell)),what+": damage shown or missing");
        expect(amounts.upTo==(*spell==S::FingerOfDeath),what+": limit");
        if(amounts.damage) {
            ++hurting;
            same(amounts.damage,[&]() -> unsigned {
                XeenSpellDamagePreparation prepared(*spell,level);auto d=draw();while(!prepared.service(d));
                if(*spell==S::PoisonVolley)return unsigned(prepared.damage);
                const unsigned species=*spell==S::InsectSpray?2:*spell==S::TurnUndead?4:*spell==S::GolemStopper?5:1;
                XeenSpellDamageCandidate hit(level,0,0,0,*spell,0,XeenActorStatus::Physical,species,&prepared,20000);
                while(!hit.service(d));
                return unsigned(hit.damage);
            },"damage");
        }
        if(!amounts.healing)continue;
        ++healing;
        auto &target=f.p.roster.at(f.p.party.activeRosterIds()[0]);const auto before=target;target.currentHp=-20000;const auto year=f.p.encounterContext->year;
        same(amounts.healing,[&]() -> unsigned {
            auto d=draw();std::optional<XeenSpellPreparation> done;
            if(*spell==S::PowerCure)while(!(done=XeenLearnedSpellRules::preparePowerCure(f.p,0,year,level,d)));
            else if(*spell==S::MoonRay) {XeenMoonRayHealing moon;while(!moon.service(d,f.p,year));done=moon.result;}
            else done=XeenLearnedSpellRules::prepareEffect(*spell,f.p,std::size_t(0),year);
            return unsigned(done->effects.at(0).hp+20000);
        },"healing");
        target=before;
    }
    expect(hurting==6*30 && healing==6*5,"spells with amounts: "+std::to_string(hurting/6)+" and "+std::to_string(healing/6));
    // The temporary level counts, as in the rules.
    auto caster=f.p.roster.at(f.p.party.activeRosterIds()[0]);caster.permanentLevel=20;caster.temporaryLevel=10;
    const auto cold=xeenSpellAmounts(S::ColdRay,caster.currentLevel());expect(cold.damage->low==60 && cold.damage->high==120,"temporary level");
}
// Part D: the casting window that stays on its list, against the Original's
// keys. Both end in the same game, whatever the spell asks or answers.
struct Caster:Play {
    bool enhanced;
    Caster(Inputs &in,const XeenSaveSnapshot &save,bool on,const XeenEventFile *city=nullptr):Play(in,save,city),enhanced(on) {
        flow->enhancedInterface=[this]{return enhanced;};
        flow->drawGuildArt=[&in](auto &image){in.assets.drawGuild(image);};
        flow->loadRestDream=[&in]{return in.assets.restDreamImage();};
        flow->loadSampleDuration=[&in](const char *name,XeenSceneArchive archive){return xeenVocDurationNanoseconds(in.assets.readArchiveResource(name,archive));};
    }
    const XeenCombat *combat(){return flow->encounter()->combat();}
    void key(unsigned k){act(DialogKeyAction{k});}
    const XeenCharacter &member(unsigned n=0){return p.roster.at(p.party.activeRosterIds()[n]);}
    std::vector<std::size_t> rows(unsigned n=0){return XeenLearnedSpellRules::castRows(member(n),p.encounterContext->year,c.mapId);}
    std::shared_ptr<const DialogInput> dialog(){return input().dialog;}
    bool lists(){const auto d=dialog();return d && d->list && d->details;}
    // The identity of a row in sight, by its digit.
    std::uint64_t row(unsigned digit){const auto shown=dialog();for(const auto &item:shown->items)if(item.key==digit)return item.item;throw std::runtime_error("no such row in the list");}
    static unsigned digit(std::size_t row){return row==9?'0':unsigned('1'+row);}
    std::size_t place(std::size_t slot,unsigned n=0){const auto all=rows(n);const auto at=std::find(all.begin(),all.end(),slot);expect(at!=all.end(),"the spell is not in the list");return std::size_t(at-all.begin());}
    void twice(std::uint64_t id){act(ItemGestureAction{ItemGestureAction::Kind::DoubleClick,id,{}});}
    // Another spell than the ready one, from the closed window to its result:
    // in Enhanced by a double click, or marked and cast with C.
    void cast(std::size_t slot,unsigned n=0,bool marked=false) {
        act(CastSpellAction{});if(!combat())act(SelectMemberAction{n});
        const auto at=place(slot,n);
        if(enhanced) {
            expect(lists(),"Enhanced did not open on the list");
            const auto list=*dialog()->list;const auto top=std::min(at,list.last());
            if(top!=list.first)act(ListScrollAction{list.id,top});
            expect(dialog()->list->first==top,"the list did not scroll");
            if(marked){key(digit(at-top));key('c');}else twice(row(digit(at-top)));
        } else {
            key('n');std::size_t top=0;for(;at>=top+10;++top)key(InputKey::Down);
            key(digit(at-top));key('s');key('c');
        }
    }
    void again() {
        if(!enhanced){act(CastSpellAction{});key('c');return;}
        press('*',"star");
    }
    std::optional<std::uint64_t> star() {
        const auto shown=controls();if(shown)for(const auto &b:shown->buttons)if(const auto *repeat=std::get_if<RepeatSpellAction>(&b.action))return repeat->spell;
        return {};
    }
    // The others and the monsters, until the first member's next turn.
    bool nextTurn() {
        for(unsigned n=0;n<40 && combat();++n) {
            for(unsigned p=0;p<3000 && combat() && !(combat()->phase()==XeenCombatPhase::PlayerReady && !combat()->cast());++p)pulse();
            if(!combat())return false;
            if(n && !combat()->participant())return true;
            act(BlockAction{});
        }
        return false;
    }
    std::vector<std::uint8_t> saved(){return flow->canSave()?XeenSaveFormat::encode(snapshot()):std::vector<std::uint8_t>{};}
    void closed(){for(unsigned n=0;n<20 && dialog() && dialog()->waits() && (combat()?bool(combat()->cast()):!flow->canSave());++n)key(InputKey::Escape);}
    void fight() {
        act(NavigationAction::MoveForward);quiet("walk");act(ShootAction{});quiet("shot");act(NavigationAction::MoveForward);turn();
    }
    void turn(){for(unsigned n=0;n<3000;++n){if(combat() && combat()->phase()==XeenCombatPhase::PlayerReady && !combat()->cast())return;pulse();}throw std::runtime_error("no turn in combat");}
    // The same fight to its end, so that a different draw shows.
    void finish() {
        for(unsigned n=0;n<6000 && combat();++n) {
            if(combat()->phase()==XeenCombatPhase::PlayerReady && !combat()->cast())act(AttackAction{});
            else {if(const auto d=input().dialog;d && d->anyKey)act(AcknowledgeAction{});pulse();}
        }
        for(unsigned n=0;n<2000 && !flow->canSave();++n) {
            const auto d=dialog();if(d && d->key('y'))key('y');else if(d)act(AcknowledgeAction{});pulse();
        }
        expect(flow->canSave(),"the fight did not end");
    }
    std::vector<int> state() {
        std::vector<int> all{int(p.encounterContext->minutes),int(p.purse->gems),combat()?int(combat()->participant()):-1};
        if(combat()){const auto drawn=combat()->random();all.push_back(int(drawn.state()));all.push_back(int(drawn.position()));}
        for(auto owner:p.party.activeRosterIds()){const auto &m=p.roster.at(owner);all.insert(all.end(),{m.currentHp,m.currentSp,int(m.currentSpell)});}
        return all;
    }
};
XeenSaveSnapshot spells(XeenSaveSnapshot s,XeenCharacterClass cls,int ready) {
    auto &c=s.characters[s.activeRosterIds[0]];
    c.characterClass=cls;c.weapons={};c.armor={};c.accessories={};c.miscellaneous={};c.miscellaneous[0]={1,3,2,0};c.hasSpells=true;c.learnedSpells.emplace();c.learnedSpells->fill(1);
    c.conditions.fill(0);c.currentHp=1000;c.currentSp=300;c.currentSpell=std::uint8_t(ready);s.journey->purse->gems=1000;return s;
}
XeenSaveSnapshot peaceful(Inputs &in) {
    auto s=in.service();
    for(auto &m:s.maps)if(m.monsters)for(auto &a:m.monsters->slots){a.x=a.y=-128;a.lifecycle=XeenActorLifecycle::Defeated;a.accounted=true;}
    return s;
}
XeenSaveSnapshot fighters(Inputs &in) {
    auto s=in.base();
    for(unsigned n=0;n<s.activeRosterIds.size();++n){const auto owner=s.activeRosterIds[n];s.journey->supplements[owner].inputs.speed={n?30:100,0};s.characters[owner].currentHp=1000;}
    return s;
}
constexpr auto kSorcerer=XeenCharacterClass::Sorcerer,kCleric=XeenCharacterClass::Cleric,kDruid=XeenCharacterClass::Druid;
void casting(Inputs &in) {
    // Every spell of each kind of caster, answered in turn by the first member
    // and by Escape, and once more by the star.
    unsigned cast=0,refused=0,asked=0;
    for(const bool fight:{false,true})for(const auto cls:{kSorcerer,kCleric,kDruid}) {
        const auto source=spells(fight?fighters(in):peaceful(in),cls,0);
        const auto slots=[&]{Caster look(in,source,false);return look.rows();}();
        for(const auto slot:slots)for(const bool escape:{false,true}) {
            // Only a spell that asks something can be answered with Escape.
            const auto id=*XeenLearnedSpellRules::spellForSlot(*XeenLearnedSpellRules::categoryForClass(cls),slot);
            const auto target=XeenLearnedSpellRules::target(id);
            if(escape && (target==XeenSpellTarget::Contact || target==XeenSpellTarget::Party))continue;
            const std::string what=std::string(fight?"combat":"exploration")+", class "+std::to_string(int(cls))+", spell slot "+std::to_string(slot)+(escape?", Escape":", first member");
            Caster keys(in,source,false),clicks(in,source,true);
            if(fight){keys.fight();clicks.fight();}
            for(const bool again:{false,true}) {
                bool gone=false;
                for(auto *play:{&keys,&clicks}) {
                    if(!again)play->cast(slot,0,(slot+escape)%2);
                    else {if(fight && (slot%3 || !play->nextTurn())){gone=true;continue;}if(!fight && !play->flow->canSave()){gone=true;continue;}play->again();}
                    // Whatever the spell asks: one answer for both.
                    for(unsigned n=0;n<400;++n) {
                        const auto d=play->dialog();
                        if(d && d->waits() && !play->lists() && !d->anyKey) {
                            if(play==&clicks && !n)++asked;
                            if(d->key('n') && d->key('c'))break; // The Original's own Cast window.
                            play->key(!escape && d->key(InputKey::F1) && n<3?unsigned(InputKey::F1):unsigned(InputKey::Escape));
                        } else if(d && d->anyKey && !play->lists()) {if(play==&clicks)++refused;play->act(AcknowledgeAction{});}
                        else if(d && d->waits())break;
                        else if(fight?!play->combat() || (play->combat()->phase()==XeenCombatPhase::PlayerReady && !play->combat()->cast()):play->flow->canSave())break;
                        play->pulse();
                    }
                    play->closed();
                }
                if(gone)break;
                if(keys.state()!=clicks.state() || keys.saved()!=clicks.saved())throw std::runtime_error(what+(again?", repeated":"")+": the game differs from the keys");
                ++cast;
            }
            if(slot%13==0) {
                if(fight){keys.finish();clicks.finish();}else {keys.quiet(what);clicks.quiet(what);}
                expect(XeenSaveFormat::encode(keys.snapshot())==XeenSaveFormat::encode(clicks.snapshot()),what+": the saved game differs from the keys");
            }
        }
    }
    const std::string tried="spells cast "+std::to_string(cast)+", refused "+std::to_string(refused)+", asked "+std::to_string(asked);
    expect(cast>=400 && refused>=20 && asked>=60,tried);std::cerr<<tried<<'\n';
}
void unchangedCost(Caster &play,const std::vector<int> &before,const std::string &where) {
    if(play.state()!=before)throw std::runtime_error(where+": a failed preparation changed the game");
}
void castingWindow(Inputs &in) {
    // What stops a cast is said over the list, and closing it goes back there.
    for(const bool fight:{false,true}) {
        const std::string where=fight?"combat, ":"exploration, ";
        const auto source=[&](int ready){return spells(fight?fighters(in):peaceful(in),kSorcerer,ready);};
        const auto start=[&](Caster &play){if(fight)play.fight();};
        const auto open=[&](Caster &play){play.act(CastSpellAction{});if(!fight)play.act(SelectMemberAction{0});};
        const auto unchanged=[&](Caster &play,const std::vector<int> &before,const std::string &what){if(play.state()!=before)throw std::runtime_error(where+what+": the game changed");};
        {   // Neither points nor gems.
            for(const bool points:{true,false}) {
                auto s=source(0);if(points)s.characters[s.activeRosterIds[0]].currentSp=0;else s.journey->purse->gems=0;
                Caster play(in,s,true);start(play);open(play);expect(play.lists(),where+"list");
                const auto rows=play.rows();std::size_t dear=0;
                for(std::size_t n=0;n<rows.size();++n)if(XeenLearnedSpellRules::cost(*XeenLearnedSpellRules::spellForSlot(XeenSpellCategory::Wizardry,rows[n]),50).gems)dear=n;
                const auto list=*play.dialog()->list;const auto top=std::min(dear,list.last());play.act(ListScrollAction{list.id,top});
                const auto before=play.state();play.twice(play.row(Caster::digit(dear-top)));
                expect(!play.lists() && play.dialog() && play.dialog()->anyKey,where+"no refusal");
                const auto under=play.controls();expect(under && under->pictures.size()>=2 && under->buttons.empty() && !play.flow->listPicture(list.id,0,play.flow->frame()),where+"the window changed under a refusal");
                play.act(AcknowledgeAction{});expect(play.lists() && play.dialog()->list->first<=dear,where+"the refusal did not return to the list");
                auto after=play.state();const auto ready=fight?7u:5u;after[ready]=before[ready];if(after!=before)throw std::runtime_error(where+"a refused spell was paid");
                // Its spell is the ready one now, as S and C leave it.
                expect(std::size_t(play.member().currentSpell)==rows[dear],where+"the refused spell is not ready");
                play.key(InputKey::Escape);expect(!play.dialog() || !play.lists(),where+"Escape did not close the window");
            }
        }
        {   // Marks, keys, scrolling and what no longer names a row.
            Caster play(in,source(0),true);start(play);open(play);
            const auto before=play.state();const auto rows=play.rows();const auto id=play.dialog()->list->id;
            expect(rows.size()==39 && play.dialog()->list->first==0 && play.dialog()->details->item==play.row('1'),where+"the ready spell is not in sight");
            play.key('3');expect(play.dialog()->details->item==play.row('3'),where+"digit");
            expect(bool(play.flow->itemDetailsView(play.row('3'),{})) && !play.flow->itemDetailsView(play.row('3'),1u),where+"details");
            const auto third=play.row('3');
            play.act(ListScrollAction{id,20});expect(play.dialog()->list->first==20 && play.dialog()->details->item==third,where+"scroll");
            expect(bool(play.flow->itemDetailsView(third,{})),where+"details of a spell out of sight");
            play.twice(third);unchanged(play,before,"a row scrolled away");expect(play.lists(),where+"window");
            play.act(ListScrollAction{id+1,0});expect(play.dialog()->list->first==20,where+"another list's scroll");
            play.act(ListScrollAction{id,1000});expect(play.dialog()->list->first==29,where+"end of the list");
            for(const std::size_t first:{0u,14u,29u,1000u}) {
                const auto shown=play.flow->listPicture(id,first,play.flow->frame());expect(shown && inside(*shown),where+"moving list");
                picture(play.flow->frame(),std::string(fight?"combat":"exploration")+"-scroll-"+std::to_string(first),{&*shown});
            }
            expect(!play.flow->listPicture(id+1,0,play.flow->frame()),where+"picture of another list");
            unchanged(play,before,"a scroll");
            std::vector<const EnhancedPicture *> drawn;const auto controls=play.controls();for(const auto &p:controls->pictures)drawn.push_back(&p);
            picture(play.flow->frame(),std::string(fight?"combat":"exploration")+"-spells",drawn);
            play.key('n');expect(play.dialog()->list->first==0 && play.dialog()->details->item==play.row('1'),where+"N");
            play.key('2');play.key('s');expect(play.lists() && play.member().currentSpell==rows[1],where+"S leaves the list");
            // A switch to the Original finds its own window, and back.
            play.enhanced=false;expect(!play.lists() && !play.dialog()->list && play.dialog()->key('s'),where+"Original list");
            play.key(InputKey::Escape);expect(play.dialog()->key('c') && play.dialog()->key('n'),where+"Original Cast window");
            play.enhanced=true;expect(!play.lists(),where+"the Cast window before a key");play.key('n');expect(play.lists(),where+"back on the list");
            play.key(InputKey::Escape);expect(fight?!play.combat()->cast():play.flow->canSave(),where+"Escape");
        }
        {   // Nobody's list.
            Caster play(in,source(255),true);start(play);open(play);
            expect(play.lists()==false && play.dialog()->list && !play.dialog()->details,where+"nothing is ready");
            const auto before=play.state();play.key('c');play.key('i');unchanged(play,before,"nothing to cast");
            play.key(InputKey::Escape);
            const auto strip=play.controls();
            expect(std::none_of(strip->buttons.begin(),strip->buttons.end(),[](const auto &b){return code(b.action)=='*';}),where+"star without a spell");
        }
        {   // The star is C and then C, for the spell and the member it showed.
            Caster play(in,source(0),true);start(play);const auto before=play.state();
            const auto strip=play.controls();const EnhancedButton *star=nullptr;for(const auto &b:strip->buttons)if(code(b.action)=='*')star=&b;
            if(!fight) {
                // Before the first cast, the last member with spells.
                play.act(CastSpellAction{});play.act(SelectMemberAction{0});play.key(InputKey::Escape);play.quiet("closed window");
                const auto now=play.controls();star=nullptr;for(const auto &b:now->buttons)if(code(b.action)=='*')star=&b;
                expect(star && !star->note.empty(),"star without its caster");
                const auto wanted=std::get<RepeatSpellAction>(star->action).spell;
                play.act(RepeatSpellAction{wanted+1});expect(play.flow->canSave(),"a stale star left something behind");unchanged(play,before,"a star for another spell");expect(!play.dialog(),"a stale star opened the window");
                play.enhanced=false;play.act(RepeatSpellAction{wanted});expect(!play.dialog(),"the star works in the Original");
            } else {
                expect(star && star->note.empty(),"star in combat");
                const auto wanted=std::get<RepeatSpellAction>(star->action).spell;
                play.act(RepeatSpellAction{wanted+256});unchanged(play,before,"a star for another member");expect(!play.combat()->cast(),"a stale star opened the window");
                play.enhanced=false;play.act(RepeatSpellAction{wanted});expect(!play.combat()->cast(),"the star works in the Original");
                // The same member, spell and points, a turn later.
                play.enhanced=true;expect(play.star()==wanted && play.nextTurn(),"the next turn");
                const auto later=play.state();play.act(RepeatSpellAction{wanted});unchanged(play,later,"the last turn's star");expect(!play.combat()->cast(),"the last turn's star opened the window");
                const auto now=play.star();expect(now && *now!=wanted,"this turn has the last one's star");
                play.act(RepeatSpellAction{*now});expect(play.state()!=later,"this turn's star did nothing");
            }
        }
    }
    // In combat the names, read again at some steps, fail once at each of them: nothing is
    // paid before the spell is, and the game goes on.
    unsigned failures=0;
    for(const bool star:{false,true})for(unsigned at=1;at<20;++at) {
        const std::string where=std::string("combat, ")+(star?"star":"double click")+", failure "+std::to_string(at);
        Caster play(in,spells(fighters(in),kSorcerer,17),true);play.fight();
        const auto before=play.state();in.failNames=at;
        if(star)play.again();else {play.act(CastSpellAction{});if(play.lists())play.twice(play.dialog()->details->item);}
        const bool failed=!in.failNames;in.failNames=0;if(!failed)break;
        ++failures;unchangedCost(play,before,where);
        for(unsigned n=0;n<6 && play.dialog();++n){if(play.dialog()->anyKey)play.act(AcknowledgeAction{});else play.key(InputKey::Escape);play.pulse();}
        expect(!play.dialog() && play.combat() && !play.combat()->cast(),where+": the window did not close");
        const auto ready=play.state();play.again();expect(play.state()!=ready,where+": nothing works afterwards");
    }
    expect(failures>=2,"no failed preparation: "+std::to_string(failures));
    // F1 to F6 while exploring: each member's own list, and a member without one.
    auto s=spells(peaceful(in),kSorcerer,30);
    {
        auto &other=s.characters[s.activeRosterIds[1]];other=s.characters[s.activeRosterIds[1]];other.characterClass=kCleric;other.hasSpells=true;other.learnedSpells.emplace();other.learnedSpells->fill(1);other.currentSpell=2;other.weapons={};other.armor={};other.accessories={};
        auto &none=s.characters[s.activeRosterIds[2]];none.characterClass=XeenCharacterClass::Knight;none.hasSpells=false;none.weapons={};none.armor={};none.accessories={};
    }
    Caster play(in,s,true);play.act(CastSpellAction{});play.act(SelectMemberAction{0});
    expect(play.lists() && play.dialog()->list->first>0,"a ready spell far down is in sight");
    const auto old=play.row('1');play.act(SelectMemberAction{1});
    expect(play.lists() && play.dialog()->list->first==0 && play.dialog()->details->item==play.row('3'),"the other member's ready spell");
    const auto before=play.state();play.twice(old);if(play.state()!=before)throw std::runtime_error("a double click for the last member's row");
    play.act(SelectMemberAction{2});expect(play.dialog()->list && !play.dialog()->list->count && !play.lists(),"a member without spells");
    play.key('c');play.key('1');if(play.state()!=before)throw std::runtime_error("a member without spells cast");
    play.key(InputKey::Escape);expect(play.flow->canSave(),"Escape");
}
void guildScroll(Inputs &in) {
    // Castleview's Guild teaches twenty sorcerer spells.
    auto s=spells(in.base(),kSorcerer,0);const XeenMapIdentity town{XeenSide::Darkside,29};bool found=false;
    auto &c=s.characters[s.activeRosterIds[0]];c.learnedSpells->fill(0);c.awards[83]=1;
    for(const auto &e:in.events.load(town).records)if(!found && e.opcode==17 && e.line==0 && e.parameters==std::vector<std::uint8_t>{2}) {
        found=true;s.camera={town,e.x,e.y,e.direction<4?XeenDirection(e.direction):XeenDirection::North};
    }
    expect(found,"Castleview has a Guild");
    s.darksideSong=7*xeenMapMusicRow(in.maps.loadGeometryMap(in.assets,town).geometry);
    const auto actors=XeenActorApproach::actorsFromResources(in.maps.loadObjects(in.assets,town),XeenMonsterFormat::parse(*in.assets.readMonsterStatistics(XeenSide::Darkside)));
    auto &table=s.map(town).monsters;table=XeenSaveMonsterTable{std::uint16_t(actors.size()),{}};
    for(const auto &a:actors) {
        if(a.lifecycle==XeenActorLifecycle::Present)table->slots.push_back({-128,-128,XeenActorLifecycle::Defeated,XeenActorStatus::Physical,true,-1});
        else table->slots.push_back({a.x,a.y,a.lifecycle,a.status,false,-1});
    }
    s.journey->context->day=8;s.journey->context->minutes=600;s.journey->purse->gold=1000000;s.soundOptions={true,false,true,false};
    const auto visit=[&](bool enhanced,bool scroll) {
        Caster play(in,s,enhanced);play.flow->drawGuildArt=[&in](auto &image){in.assets.drawGuild(image,XeenSceneArchive::DarksideOnly);};
        play.act(InteractionAction{});play.until("Guild",[&]{const auto d=play.dialog();return d && d->key('b');});
        play.key('b');
        if(enhanced) {
            const auto d=play.dialog();expect(d->list && d->list->scrolls() && !d->details && d->items.empty(),"Guild list of "+std::to_string(d->list?int(d->list->count):-1));
            const auto controls=play.controls();expect(controls && controls==play.controls() && controls->pictures.size()==1 && controls->buttons.empty(),"Guild scroll box");
            picture(play.flow->frame(),"guild",{&controls->pictures[0]});
            if(scroll) {
                play.act(ListScrollAction{d->list->id+1,3});expect(play.dialog()->list->first==0,"another list in the Guild");
                play.act(ListScrollAction{d->list->id,3});expect(play.dialog()->list->first==3,"Guild scroll");
                const auto shown=play.flow->listPicture(d->list->id,1000,play.flow->frame());expect(shown && inside(*shown),"moving Guild list");
                play.act(ListScrollAction{d->list->id,1000});expect(play.dialog()->list->first==d->list->last(),"end of the Guild's list");
                play.act(ListScrollAction{d->list->id,3});
            }
        } else expect(!play.dialog()->list,"a scroll box in the Original");
        if(!scroll || !enhanced)for(unsigned n=0;n<3;++n)play.key(InputKey::Down);
        play.key('1');
        // The question before a purchase carries the amounts and the cost.
        {const auto shown=play.controls();expect(enhanced?shown && shown->pictures.size()==1 && shown->buttons.empty():!shown,"the Guild's description");
            if(enhanced)picture(play.flow->frame(),"guild-buy",{&shown->pictures[0]});}
        play.key('y');play.key(InputKey::Escape);
        for(unsigned n=0;n<100 && !play.flow->canSave();++n){if(const auto d=play.input().dialog;d && d->anyKey)play.act(AcknowledgeAction{});if(!play.flow->canSave())play.act(CancelInteractionAction{});if(!play.flow->canSave())play.pulse();}
        play.quiet("Guild");expect(std::count(play.member().learnedSpells->begin(),play.member().learnedSpells->end(),1)==1,"nothing was bought");
        const auto snapshot=play.snapshot();return snapshot.characters[s.activeRosterIds[0]].learnedSpells;
    };
    {
        // The window follows the spell, the member and the interface on screen.
        auto two=s;auto &other=two.characters[two.activeRosterIds[1]];
        {const auto &first=two.characters[two.activeRosterIds[0]];other.characterClass=first.characterClass;other.hasSpells=true;other.learnedSpells=first.learnedSpells;other.awards=first.awards;other.currentSpell=first.currentSpell;other.conditions.fill(0);other.currentHp=1000;}
        other.weapons={};other.armor={};other.accessories={};other.miscellaneous={};
        two.characters[two.activeRosterIds[0]].permanentLevel=30;two.characters[two.activeRosterIds[0]].temporaryLevel=0;other.permanentLevel=12;other.temporaryLevel=5;
        two.journey->purse->gold=0;
        Caster play(in,two,true);play.flow->drawGuildArt=[&in](auto &image){in.assets.drawGuild(image,XeenSceneArchive::DarksideOnly);};
        unsigned reads=0;const auto load=play.flow->loadSpellDescriptions;play.flow->loadSpellDescriptions=[&,load]{++reads;return load();};
        const auto names=XeenLearnedSpellNames::parse(*in.assets.readLearnedSpellNamesFromDarkArchive());
        const auto texts=xeenSpellDescriptions(load(),in.assets.language());const XeenFontFormat font(in.assets.readArchiveResource("fnt",XeenSceneArchive::DarksideOnly),in.assets.language());
        const auto open=[&](unsigned member,unsigned level,bool info) {
            const auto rows=XeenLearnedSpellRules::rows(play.member(member),true,info,town);std::size_t row=0;
            const auto spell=[&]{return *XeenLearnedSpellRules::spellForSlot(XeenSpellCategory::Wizardry,rows[row]);};
            while(XeenLearnedSpellRules::cost(spell(),30).sp==XeenLearnedSpellRules::cost(spell(),17).sp)++row; // One that the level changes.
            expect(row<10,"no such spell in sight");play.key(Caster::digit(row));
            const auto shown=play.controls();const auto wanted=xeenGuildSpellControls({in.assets.uiText(),font,play.flow->frame(),{}},
                xeenSpellFacts(in.assets.language(),names,texts,spell(),level),XeenLearnedSpellRules::purchasePrice(spell(),kSorcerer),info);
            const auto what="the Guild's window of member "+std::to_string(member)+(info?", Info":", purchase");
            expect(shown && shown->pictures.size()==1 && shown->pictures[0].y==wanted->pictures[0].y && shown->pictures[0].image.pixels==wanted->pictures[0].image.pixels,what);
            play.enhanced=false;expect(!play.controls(),what+" in Original");play.enhanced=true;
            const auto again=play.controls();expect(again && again->pictures[0].image.pixels==wanted->pictures[0].image.pixels,what+" after the switch");
        };
        const auto closed=[&](const std::string &what){const auto shown=play.controls();expect(!shown || shown->pictures.empty() || shown->pictures[0].image.width<100,what+": the window stayed");};
        play.act(InteractionAction{});play.until("Guild",[&]{const auto d=play.dialog();return d && d->key('b');});
        play.key('s');open(0,30,true);play.act(AcknowledgeAction{});closed("Info");
        play.act(SelectMemberAction{1});open(1,17,true);play.act(AcknowledgeAction{});closed("Info of another member");
        play.key(InputKey::Escape);play.key('b');open(1,17,false);play.key('n');closed("No");
        play.act(SelectMemberAction{0});open(0,30,false);play.key('y');closed("refusal");
        expect(play.dialog()->anyKey && !play.p.purse->gold,"the refusal without gold");
        expect(reads==1,"the descriptions were read "+std::to_string(reads)+" times");
    }
    const auto bought=visit(false,false);expect(bought==visit(true,false) && bought==visit(true,true),"the scrolled Guild sold another spell");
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
        if(argc<2 || argc>4)throw std::runtime_error("Usage: mmodern_enhanced_controls_tests <cd-game-dir> [<russian-dir or -> [pictures-dir]]");
        if(argc==4){pictures=fs::u8path(argv[3]);fs::create_directories(pictures);}
        const auto english=xeenTestInstallationDetector().detect(fs::u8path(argv[1]));
        expect(english && english->uiModule && !english->translation,"CD installation");
        if(argc==2 || std::string(argv[2])=="-") {
            Inputs in(*english);layouts(in.assets,"english");title(in.assets,"english");
            // The game's own status lines are not part of the result.
            std::ostringstream captured;auto *out=std::cout.rdbuf(captured.rdbuf());
            try {spellAmounts(in);mainScreen(in);screens(in);castingWindow(in);guildScroll(in);casting(in);} catch(...) {std::cout.rdbuf(out);throw;}
            std::cout.rdbuf(out);std::cout<<"Every new button equals its key\n";
        } else {
            auto russian=*english;russian.translation=XeenRussianTranslation::open(fs::u8path(argv[2]));
            XeenAssetSource assets(russian,320,200);layouts(assets,"russian");title(assets,"russian");
            if(!pictures.empty()){XeenAssetSource first(*english,320,200);layouts(first,"english");}
        }
        return 0;
    } catch(const std::exception &error) {std::cerr<<error.what()<<'\n';return 1;}
}
