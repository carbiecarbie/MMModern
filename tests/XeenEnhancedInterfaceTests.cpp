// M124 Part A: the Enhanced interface over original resources - automatic
// swap, comparison, item gestures against the equivalent keys, and the new
// pictures in both languages.
#include "XeenTestInstallation.h"
#include "XeenEquipmentTestSupport.h"
#include "XeenPurchaseTestSupport.h"
#include "app/XeenTitleFlow.h"
#include "games/xeen/XeenCharacterRules.h"
#include "games/xeen/XeenDialogView.h"
#include "games/xeen/XeenEnhancedItems.h"
#include "formats/xeen/XeenRussianTranslation.h"
#include <fstream>
#include <iostream>
using namespace mmodern;
using namespace purchase_test;
namespace fs=std::filesystem;
namespace {
using C=XeenInventoryCategory;
using S=XeenEquipmentStatus;
using T=XeenEnhancedText;
fs::path pictures; // Optional last argument: where to write what is drawn.

void picture(const IndexedFrame &frame,const std::string &name,const std::vector<std::tuple<const OverlayImage *,int,int>> &overlays={}) {
    if(pictures.empty())return;
    std::vector<unsigned char> rgb;rgb.reserve(320*200*3);
    for(const auto pixel:frame.pixels)for(unsigned c=0;c<3;++c)rgb.push_back(frame.palette[pixel*3+c]);
    for(const auto &[image,left,top]:overlays)for(int y=0;y<image->height;++y)for(int x=0;x<image->width;++x) {
        const auto value=image->pixels[std::size_t(y)*image->width+x];
        if(!(value>>24) || left+x<0 || left+x>=320 || top+y<0 || top+y>=200)continue;
        for(unsigned c=0;c<3;++c)rgb[(std::size_t(top+y)*320+left+x)*3+c]=static_cast<unsigned char>(value>>(16-8*c));
    }
    std::ofstream out(pictures/(name+".ppm"),std::ios::binary);out<<"P6\n320 200\n255\n";
    out.write(reinterpret_cast<const char *>(rgb.data()),std::streamsize(rgb.size()));
}
XeenCharacter knight() {
    XeenCharacter c;c.rosterId=0;c.name="Test";c.characterClass=XeenCharacterClass::Knight;
    c.birthYear=592;c.permanentLevel=5;c.currentHp=20;c.endurance.permanent=15;c.intellect.permanent=c.personality.permanent=10;return c;
}
bool same(const XeenEquipmentEffect &a,const XeenEquipmentEffect &b) {
    return a.toHit==b.toHit && a.damageMin==b.damageMin && a.damageMax==b.damageMax && a.armorClass==b.armorClass &&
        a.elemental==b.elemental && a.resistance==b.resistance && a.attributes==b.attributes;
}
void swaps() {
    constexpr std::uint32_t year=610;
    using P=std::vector<XeenEquipmentPosition>;
    const auto prepared=[&](const XeenCharacter &c,C category,std::size_t slot,S status,std::size_t removed) {
        const auto before=c;const auto swap=xeenPrepareEquipmentSwap(c,year,category,slot);
        check(equipment_test::characterFields(before)==equipment_test::characterFields(c),"preparing a swap changed the member");
        check(swap.result.status==status && swap.removed.size()==removed,"swap status or removals");
        // The same end as doing it by hand, step by step.
        XeenPartyState hand,once;hand.party=once.party=XeenParty::fromRosterIds({0});
        for(auto *party:{&hand,&once}) {for(unsigned i=0;i<30;++i)party->roster.at(i).rosterId=std::uint8_t(i);party->roster.at(0)=c;}
        const auto untouched=once;
        const auto result=xeenEquipWithSwap(once,0,category,slot);
        check(result.status==status,"published swap status");
        if(status!=S::Success) {equipment_test::sameParty(once,untouched);return;}
        for(const auto &place:swap.removed)check(xeenSetEquipment(hand,0,place.category,place.physicalSlot,XeenEquipmentOperation::Remove).status==S::Success,"manual removal");
        check(xeenSetEquipment(hand,0,category,slot,XeenEquipmentOperation::Equip).status==S::Success,"manual equip");
        equipment_test::sameParty(once,hand);
    };
    auto c=knight();
    c.weapons[0]={0,1,0,1};c.weapons[1]={38,3,0,0};c.weapons[2]={0,20,0,0};c.weapons[3]={0,30,0,4};
    c.armor[0]={0,8,0,2};c.armor[1]={0,2,0,0};
    c.accessories[0]={42,1,0,8};c.accessories[1]={43,1,0,8};c.accessories[2]={44,1,0,0};
    prepared(c,C::Weapons,1,S::Success,1);        // One weapon for another; the bow stays.
    prepared(c,C::Weapons,2,S::Success,2);        // Two-handed: weapon and shield.
    prepared(c,C::Armor,1,S::Success,0);          // Nothing in the way.
    prepared(c,C::Accessories,2,S::RingLimit,0);  // The game cannot choose.
    prepared(c,C::Weapons,0,S::NoChange,0);
    auto cursedShield=c;cursedShield.armor[0].state=0x40;
    prepared(cursedShield,C::Weapons,2,S::Cursed,1); // Removed in private, never published.
    auto cursedWeapon=c;cursedWeapon.weapons[0].state=0x40;
    prepared(cursedWeapon,C::Weapons,1,S::Cursed,0);
    auto twoHanded=c;twoHanded.weapons[0].frame=0;twoHanded.weapons[2].frame=13;twoHanded.armor[0].frame=0;
    prepared(twoHanded,C::Armor,0,S::Success,1);  // The shield displaces it.
    prepared(twoHanded,C::Weapons,1,S::Success,1);
    auto sorcerer=c;sorcerer.characterClass=XeenCharacterClass::Sorcerer;sorcerer.weapons[0].frame=sorcerer.weapons[3].frame=sorcerer.armor[0].frame=0;
    prepared(sorcerer,C::Weapons,2,S::NotProficient,0);
    check(xeenEquipmentInPlace(c,C::Weapons,20).size()==2 && xeenEquipmentInPlace(c,C::Weapons,31).size()==1 &&
        xeenEquipmentInPlace(c,C::Accessories,1).size()==2 && xeenEquipmentInPlace(c,C::Armor,2).empty(),"items in the same place");
    std::cout<<"Automatic swap passed\n";
}
void comparisons() {
    constexpr std::uint32_t year=610;
    auto c=knight();
    // Fire weapon worn; the new one is steel. Values from the rules' tables.
    c.weapons[0]={4,3,0,1};c.weapons[1]={0,7,0,0};c.weapons[1].material=46;
    const auto metal=xeenCompareItem(c,year,C::Weapons,c.weapons[1],1);
    check(metal.choices.size()==1 && metal.choices[0].status==S::Success && metal.choices[0].worn.size()==1 && metal.choices[0].change,"one weapon against another");
    {
        auto after=c;after.weapons[0].frame=0;after.weapons[1].frame=1;
        const auto gain=*metal.choices[0].change,before=xeenEquipmentEffect(c,false),then=xeenEquipmentEffect(after,false);
        check(gain.toHit==then.toHit-before.toHit && gain.damageMin==then.damageMin-before.damageMin && gain.damageMax==then.damageMax-before.damageMax,"weapon gains");
        // By hand: 3d4 of fire against 1d3, plain (metal 46) and with +6 to hit and +10 (45).
        check(!gain.toHit && gain.damageMin==-2 && gain.damageMax==-9,"numbers of a plain metal");
        auto fine=c;fine.weapons[1].material=45;
        const auto better=*xeenCompareItem(fine,year,C::Weapons,fine.weapons[1],1).choices[0].change;
        check(better.toHit==6 && better.damageMin==8 && better.damageMax==1,"numbers of a fine metal");
        check(before.elemental[0]==5 && then.elemental[0]==0 && gain.elemental[0]==-5,"lost fire damage");
    }
    // What the attributes add is part of the change, by the sheet's rules.
    {
        XeenCombatInputs inputs;inputs.might={12,0};inputs.speed={12,0};inputs.accuracy={12,0};
        const auto change=[&](C category,XeenItem item){return *xeenCompareItem(knight(),year,category,item,{},&inputs).choices.at(0).change;};
        const auto swift=change(C::Accessories,{85,1,0,0}),strong=change(C::Weapons,{59,2,0,0}),plain=change(C::Weapons,{0,2,0,0});
        check(swift.attributes[4]==2 && swift.armorClass==1 && !swift.toHit && !swift.damageMax,"Speed 12 to 14 is one Armor Class");
        check(strong.attributes[0]==2 && strong.damageMin==plain.damageMin+1 && strong.damageMax==plain.damageMax+1,"Might 12 to 14 is one damage");
        inputs.might={1,0};const auto weak=xeenEquipmentEffect([&]{auto w=knight();w.weapons[0]={0,2,0,1};return w;}(),false);
        check(change(C::Weapons,{0,2,0,0}).damageMin<weak.damageMin && change(C::Weapons,{0,2,0,0}).damageMin==0,"a blow never does less than nothing");
        check(xeenCompareItem(knight(),year,C::Accessories,{85,1,0,0},{}).choices[0].change->armorClass==0,"without live values only the item counts");
    }
    // Broken and cursed: the smith shows the bonus, the rules give none.
    auto broken=c;broken.weapons[1].state=0x80;
    const auto weak=xeenEquipmentEffect([&]{auto w=broken;w.weapons[0].frame=0;w.weapons[1].frame=1;return w;}(),false);
    check(weak.toHit==0 && weak.damageMin==1 && weak.damageMax==3,"broken weapon keeps only its dice");
    // Material 36 gives armor a resistance that the smith leaves out.
    c.armor[0]={36,2,0,0};
    const auto armor=xeenCompareItem(c,year,C::Armor,c.armor[0],0);
    check(armor.choices[0].change && armor.choices[0].change->resistance[5]==20 && armor.choices[0].change->armorClass==4,"material 36 resistance");
    check(!xeenItemElement(C::Armor,36) && xeenItemElement(C::Weapons,36)->value==25,"smith's material 36 boundary");
    // A two-handed weapon also loses the shield.
    c.armor[1]={0,8,0,2};c.weapons[2]={0,20,0,0};
    const auto both=xeenCompareItem(c,year,C::Weapons,c.weapons[2],2);
    check(both.choices.size()==1 && both.choices[0].worn.size()==2 && both.choices[0].change->armorClass==-4,"two-handed weapon loses the shield");
    // Two rings: one comparison each; a cursed one cannot be taken off.
    c.accessories[0]={59,1,0,8};c.accessories[1]={1,1,0x40,8};c.accessories[2]={3,1,0,0};
    const auto rings=xeenCompareItem(c,year,C::Accessories,c.accessories[2],2);
    check(rings.choices.size()==2 && rings.choices[0].change && rings.choices[0].change->attributes[0]==-2 && rings.choices[0].change->resistance[0]==9 &&
        rings.choices[1].status==S::Cursed && !rings.choices[1].change,"two rings");
    // Another member's or a shop's item, with a full pack, and a refusal.
    auto full=knight();for(auto &item:full.weapons)item={0,1,0,0};full.weapons[0].frame=1;
    const auto offered=xeenCompareItem(full,year,C::Weapons,{38,3,0,0},{});
    check(offered.choices.size()==1 && offered.choices[0].change,"full pack hides the comparison");
    auto sorcerer=knight();sorcerer.characterClass=XeenCharacterClass::Sorcerer;
    check(xeenCompareItem(sorcerer,year,C::Weapons,{0,20,0,0},{}).choices[0].status==S::NotProficient,"class refusal");
    check(xeenCompareItem(c,year,C::Weapons,c.weapons[0],0).choices[0].status==S::NoChange,"worn item");
    check(xeenCompareItem(c,year,C::Miscellaneous,{1,1,1,0},{}).choices.empty(),"miscellaneous items are not compared");
    check(same(xeenEquipmentEffect(knight(),false),XeenEquipmentEffect{}),"nothing worn, nothing added");
    std::cout<<"Comparison passed\n";
}
// Every kind of item fits its window in this language.
void layouts(XeenAssetSource &assets,const XeenLearnedSpellNames &names,const std::string &language) {
    assets.loadPalette("mm4.pal",XeenSceneArchive::Clouds);
    const auto frame=assets.snapshot();
    const XeenFontFormat font(assets.readArchiveResource("fnt",XeenSceneArchive::DarksideOnly),assets.language());
    const auto catalog=loadXeenItemCatalog(assets).catalog;
    const XeenItemPictures art{assets.uiText(),font,catalog,frame.palette};
    const XeenTextRenderer renderer(font);
    for(unsigned id=0;id<=unsigned(T::SpellsLast);++id)
        check(!xeenEnhancedText(assets.language(),T(id)).empty() && renderer.textWidth(xeenEnhancedText(assets.language(),T(id)),XeenFontSize::Reduced)>0,"missing word");
    auto c=knight();
    c.weapons[0]={66,1,3,1};c.armor[0]={86,8,0,2};c.armor[1]={35,2,0,3};
    c.accessories[0]={59,1,0,8};c.accessories[1]={20,1,0x40,8};c.accessories[2]={110,3,0,7};
    unsigned shown=0;
    for(unsigned category=0;category<4;++category) {
        const unsigned ids=category==0?34:category==1?13:category==2?10:73,materials=category==3?22:131;
        // Each material with a changing item, then each item with a changing one.
        for(unsigned n=0;n<ids+materials;++n) {
            const unsigned id=n<materials?1+n%ids:1+n-materials,material=n<materials?n:(n*7)%materials;
            for(const unsigned state:{n%7,0x40u|n%7,0x80u}) {
                const XeenItem item{std::uint8_t(category==3 && !material?1:material),std::uint8_t(id),std::uint8_t(state),0};
                const auto view=xeenItemDetailsView(art,names,c,C(category),item,xeenCompareItem(c,610,C(category),item,{}));
                check(view.window.width==320 && view.window.height==131 && view.x==0 && view.y==7,"details window size");
                const auto drag=xeenItemDragView(art,C(category),item,T::Give);
                check(drag.name.width>8 && drag.name.width<=320 && drag.name.pixels.size()==std::size_t(drag.name.width)*drag.name.height,"dragged name");
                ++shown;
            }
        }
    }
    const auto show=[&](const char *name,C category,XeenItem item,std::optional<std::size_t> slot={}) {
        const auto view=xeenItemDetailsView(art,names,c,category,item,xeenCompareItem(c,610,category,item,slot));
        picture(frame,language+"-"+name,{{&view.window,view.x,view.y}});
    };
    show("weapon",C::Weapons,{46,3,2,0});show("two-handed",C::Weapons,{12,20,0,0});show("armor",C::Armor,{71,4,0,0});
    show("ring",C::Accessories,{30,1,0,0});show("worn",C::Weapons,c.weapons[0],0);show("misc",C::Miscellaneous,{3,10,5,0});
    {   // A ring that moves a blow shows it, although rings have no such row.
        XeenCombatInputs inputs;inputs.might={12,0};inputs.speed={12,0};inputs.accuracy={12,0};
        const XeenItem ring{62,1,0,0};
        const auto view=xeenItemDetailsView(art,names,c,C::Accessories,ring,xeenCompareItem(c,610,C::Accessories,ring,{},&inputs));
        const auto without=xeenItemDetailsView(art,names,c,C::Accessories,ring,xeenCompareItem(c,610,C::Accessories,ring,{}));
        check(view.window.pixels!=without.window.pixels,"derived damage of a ring is not shown");
        picture(frame,language+"-ring-might",{{&view.window,view.x,view.y}});
    }
    show("bow",C::Weapons,{44,30,0x80,0});
    auto sorcerer=c;sorcerer.characterClass=XeenCharacterClass::Sorcerer;std::swap(c,sorcerer);show("class",C::Weapons,{44,20,0,0});std::swap(c,sorcerer);
    if(!pictures.empty()) {
        std::vector<ItemDragView> labels;std::vector<std::tuple<const OverlayImage *,int,int>> drawn;
        for(unsigned id=unsigned(T::Equip);id<=unsigned(T::AlreadyWorn);++id)labels.push_back(xeenItemDragView(art,C::Weapons,{46,3,2,0},T(id)));
        int y=5;for(const auto &label:labels){drawn.push_back({&label.label,10,y});drawn.push_back({&label.name,120,y});y+=18;}
        picture(frame,language+"-labels",drawn);
        for(unsigned n=0;n<40;++n) {
            XeenTextRenderOptions o;o.originalControls=true;o.bounds={0,0,320,200};o.x=8+int(n/20)*150;o.y=2+int(n%20)*10;o.colorIndex=std::uint8_t(n);
            static IndexedFrame chart;if(!n){chart=frame;std::fill(chart.pixels.begin(),chart.pixels.end(),0x99);}
            chart=renderer.render(chart,"Color "+std::to_string(n),o).pages.front();if(n==39)picture(chart,language+"-colors");
        }
    }
    std::cout<<language<<": "<<shown<<" item windows fit\n";
}
// The game's Control Panel is the original one with the Interface, Sound and Turning lines.
void panel(XeenAssetSource &assets,const std::string &language) {
    assets.loadPalette("mm4.pal",XeenSceneArchive::Clouds);
    const XeenFontFormat font(assets.readArchiveResource("fnt",XeenSceneArchive::DarksideOnly),assets.language());
    bool enhanced=false,smooth=false;unsigned switched=0,device=3;
    const auto services=[&](bool hooks) {
        XeenTitleFlow::Services s{assets.uiText(),font,assets.snapshot(),{}, {},
            [&](auto &frame,const char *name,unsigned index,int x,int y){assets.drawDialogSprite(frame,name,index,x,y);},
            []{return std::array<XeenSaveFile::Slot,10>{};},[](unsigned slot){return fs::path("panel-test")/std::to_string(slot);}};
        s.panel=true;s.currentSlot=0;s.currentName="Test";
        s.clocks=[]{return std::make_pair(std::uint32_t(0),std::uint32_t(100));};
        if(hooks){s.soundDevice=[&]{return device;};s.switchSound=[&]{device=2;};s.enhanced=[&]{return enhanced;};s.switchInterface=[&]{enhanced=!enhanced;++switched;};
            s.smoothTurning=[&]{return smooth;};s.switchTurning=[&]{smooth=!smooth;};}
        return s;
    };
    const auto present=[](XeenTitleFlow &flow){flow.presented(flow.frame().presentation());flow.completeInput(flow.frame().presentation());};
    const auto dialog=[](XeenTitleFlow &flow){return flow.inputContext(flow.frame().presentation()).dialog;};
    XeenTitleFlow original(services(false)),flow(services(true));present(original);present(flow);
    check(!flow.animateAt(1000000000),"Original panel redraws by itself");
    enhanced=true; // Shift+F11 with the panel open.
    const auto off=flow.frame();picture(off,language+"-panel-original");
    check(flow.animateAt(2000000000).has_value(),"panel ignores the switch");present(flow);
    picture(flow.frame(),language+"-panel");
    const auto was=dialog(original)->hits,now=dialog(flow)->hits;
    check(now.size()==was.size()+3 && !now.back().button,"Interface, Sound and Turning lines");
    for(std::size_t n=0;n<was.size();++n)
        check(now[n].key==was[n].key && now[n].top==was[n].top-24 && now[n].bottom==was[n].bottom-24 && now[n].left==was[n].left &&
            now[n].button->y==was[n].button->y-24,"moved panel button");
    // Every original pixel of the panel's inside is still there, moved.
    const auto &w=assets.uiText().window(23);const int top=int(w.y)+8,bottom=int(w.y+w.height)-8,split=now[was.size()].top+21;
    for(int y=top;y<bottom;++y) {
        const int at=y<split?y-24:y+28;
        for(int x=int(w.x)+8;x<int(w.x+w.width)-8;++x)
            check(flow.frame().pixels[at*320+x]==original.frame().pixels[y*320+x],"panel content changed");
    }
    // The two interfaces differ only in the word on the line's button.
    const auto button=now[was.size()];bool word=false;
    for(int y=0;y<200;++y)for(int x=0;x<320;++x)if(off.pixels[y*320+x]!=flow.frame().pixels[y*320+x]) {
        word=true;check(x>=button.left && x<button.right && y>=button.top && y<button.bottom,"the interfaces have different panels");
    }
    check(word,"the line does not say which interface is on");
    // Keys keep their meaning, and the line changes the interface both ways.
    for(const unsigned key:{was[0].key,was[1].key}) { // The two sound buttons, in either language.
        const auto sound=flow.soundOptions();flow.handle(*dialog(flow)->key(key),flow.frame().presentation());present(flow);
        check(!(flow.soundOptions()==sound) && flow.screen()==XeenTitleFlow::Screen::Panel,"panel key in Enhanced");
    }
    const auto sound=dialog(flow)->hits[was.size()+1];
    flow.handle(*dialog(flow)->click(sound.left+2,sound.top+2),flow.frame().presentation());present(flow);
    check(device==2 && enhanced && flow.current(),"Sound click");
    for(unsigned id:{0,1,3,4,5,6,7,8,9}) {
        device=id;check(flow.animateAt(3000000000).has_value(),"panel ignores device change");present(flow);
    }
    // The Turning line changes only its own word, by click and by Alt+F11.
    const auto turning=dialog(flow)->hits.back();
    for(const bool click:{true,false}) {
        const auto before=flow.frame();const bool to=!smooth;
        if(click)flow.handle(*dialog(flow)->click(turning.left+2,turning.top+2),flow.frame().presentation());
        else {smooth=to;check(flow.animateAt(4000000000).has_value(),"panel ignores Alt+F11");}
        present(flow);check(smooth==to && enhanced && flow.current(),"Turning line");
        if(to)picture(flow.frame(),language+"-panel-smooth");
        bool said=false;
        for(int y=0;y<200;++y)for(int x=0;x<320;++x)if(before.pixels[y*320+x]!=flow.frame().pixels[y*320+x]) {
            said=true;check(x>=turning.left && x<turning.right && y>=turning.top && y<turning.bottom,"Turning changes only its button");
        }
        check(said,"the line does not say how the view turns");
    }
    const auto line=dialog(flow)->hits[was.size()];
    flow.handle(*dialog(flow)->click(line.left+2,line.top+2),flow.frame().presentation());present(flow);
    check(switched==1 && !enhanced && flow.current() && dialog(flow)->hits.size()==now.size(),"Interface line returns to Original");
    flow.handle(*dialog(flow)->click(line.left+2,line.top+2),flow.frame().presentation());present(flow);
    check(switched==2 && enhanced && flow.current(),"Interface line turns Enhanced on");
    flow.handle(*dialog(flow)->key(InputKey::Escape),flow.frame().presentation());check(!flow.current(),"Escape leaves the panel");
    std::cout<<language<<": Control Panel passed\n";
}
struct Fixture:purchase_test::Fixture {
    std::vector<std::string> notices;
    Fixture(Inputs &in,const XeenSaveSnapshot &s,const XeenItemCatalog &catalog):purchase_test::Fixture(in,s,false,&catalog) {
        // Without the developer status, which every input reports.
        flow->reportText=[this](const std::string &text){if(text.rfind("(",0)!=0)notices.push_back(text);};
    }
    std::shared_ptr<const DialogInput> dialog(){return flow->inputContext(flow->frame().presentation()).dialog;}
    void key(unsigned value){const auto action=dialog()->key(value);check(action.has_value(),"missing key");act(*action);}
    void items(unsigned member,unsigned category){act(SelectMemberAction{member});key('i');key(category);}
    std::uint64_t item(unsigned row){const auto shown=dialog();for(const auto &entry:shown->items)if(entry.key=='1'+row)return entry.item;throw std::runtime_error("item row is not declared");}
    void drop(unsigned row,unsigned portrait){act(ItemGestureAction{ItemGestureAction::Kind::Drop,item(row),portrait});}
    void doubleClick(unsigned row){act(ItemGestureAction{ItemGestureAction::Kind::DoubleClick,item(row),{}});}
};
XeenSaveSnapshot pack(Inputs &in) {
    auto s=service(in);
    for(unsigned member=0;member<s.activeRosterIds.size();++member) {
        auto &c=s.characters[s.activeRosterIds[member]];c.weapons={};c.armor={};c.accessories={};c.miscellaneous={};
    }
    auto &c=s.characters[s.activeRosterIds[0]];c.characterClass=XeenCharacterClass::Knight;
    c.weapons={{{0,1,0,1},{46,3,0,0},{0,20,0,0},{0,2,0x40,0}}};c.armor={{{0,8,0,2},{71,2,0,0}}};
    c.accessories={{{42,1,0,8},{43,1,0,8},{44,1,0,0}}};c.miscellaneous={{{3,10,5,0}}};
    auto &full=s.characters[s.activeRosterIds[2]];for(auto &item:full.weapons)item={0,1,0,0};
    return s;
}
// A dragged name fades whole: every pixel of the names is in its own row's part.
void fadedNames(Inputs &in) {
    const auto catalog=loadXeenItemCatalog(in.assets).catalog;auto source=pack(in);
    // In Russian its name runs past the part of the row that takes the click.
    source.characters[source.activeRosterIds[0]].weapons[1]={50,25,2,0};
    for(const unsigned category:{'w','a','c','m'}) {
        Fixture f(in,source,catalog);f.items(0,category);
        const auto rows=f.dialog()->items;check(!rows.empty(),"item rows");
        const auto &frame=f.flow->frame();const auto &first=rows.front(),&last=rows.back();
        const auto parchment=frame.pixels[std::size_t(last.bottom+4)*320+last.nameLeft];
        unsigned ink=0;
        for(int y=first.nameTop-1;y<last.bottom+4;++y)for(int x=first.nameLeft-1;x<312;++x) { // up to the window's frame
            if(frame.pixels[std::size_t(y)*320+x]==parchment)continue;
            ++ink;
            check(std::count_if(rows.begin(),rows.end(),[&](const auto &row){return x>=row.nameLeft && x<row.nameRight && y>=row.nameTop && y<row.bottom;})==1,("part of a dragged name does not fade: "+std::to_string(category)+" at "+std::to_string(x)+","+std::to_string(y)).c_str());
        }
        check(ink>50*rows.size(),"no names to fade");
    }
}
// A gesture ends exactly where the keys it stands for end: same items, game
// time, random numbers and notice.
void gestures(Inputs &in) {
    const auto catalog=loadXeenItemCatalog(in.assets).catalog;const auto source=pack(in);
    using Steps=std::function<void(Fixture &)>;
    const auto equal=[&](const char *what,unsigned category,const Steps &keys,const Steps &gesture,bool changes) {
        Fixture a(in,source,catalog),b(in,source,catalog);
        a.items(0,category);b.items(0,category);keys(a);gesture(b);
        for(auto *f:{&a,&b})while(f->flow->inventoryOpen()){const auto dialog=f->dialog();f->act(*dialog->key(InputKey::Escape));}
        if(a.notices!=b.notices)throw std::runtime_error(std::string(what)+": notice differs");
        const auto first=XeenSaveFormat::encode(a.snapshot()),second=XeenSaveFormat::encode(b.snapshot());
        if(first!=second)throw std::runtime_error(std::string(what)+": saved game differs from the keys");
        if((XeenSaveFormat::encode(Fixture(in,source,catalog).snapshot())!=second)!=changes)throw std::runtime_error(std::string(what)+": unexpected change");
        if(b.dialog() && !b.dialog()->items.empty())throw std::runtime_error("rows outside the item list");
    };
    const auto keys=[](std::initializer_list<unsigned> values){const std::vector<unsigned> list(values);return [list](Fixture &f){for(const auto value:list)f.key(value);};};
    equal("give a weapon",'w',keys({'2',InputKey::F1+1}),[](Fixture &f){f.drop(1,1);},true);
    equal("give a worn weapon",'w',keys({'1',InputKey::F1+1}),[](Fixture &f){f.drop(0,1);},true);
    equal("give a charge item",'m',keys({'1',InputKey::F1+1}),[](Fixture &f){f.drop(0,1);},true);
    equal("equip armor by dropping",'a',keys({'e','2'}),[](Fixture &f){f.drop(1,0);},true);
    equal("equip armor by double click",'a',keys({'e','2'}),[](Fixture &f){f.doubleClick(1);},true);
    equal("remove by double click",'a',keys({'r','1'}),[](Fixture &f){f.doubleClick(0);},true);
    equal("swap weapons",'w',keys({'r','1','e','2'}),[](Fixture &f){f.drop(1,0);},true);
    equal("two-handed swap",'w',keys({'r','1','a','r','1','w','e','3'}),[](Fixture &f){f.doubleClick(2);},true);
    // Refusals keep the original notices.
    equal("cursed item given",'w',keys({'4',InputKey::F1+1}),[](Fixture &f){f.drop(3,1);},false);
    equal("full pack",'w',keys({'2',InputKey::F1+2}),[](Fixture &f){f.drop(1,2);},false);
    equal("two rings worn",'c',keys({'e','3'}),[](Fixture &f){f.doubleClick(2);},false);
    // Nothing happens where the design says so, or when the item is gone.
    const auto nothing=[](Fixture &){};
    equal("worn item on its owner",'w',nothing,[](Fixture &f){f.drop(0,0);},false);
    equal("charge item on its owner",'m',nothing,[](Fixture &f){f.drop(0,0);},false);
    equal("double click on a charge item",'m',nothing,[](Fixture &f){f.doubleClick(0);},false);
    equal("portrait without a member",'w',nothing,[&](Fixture &f){f.act(ItemGestureAction{ItemGestureAction::Kind::Drop,f.item(1),7});},false);
    equal("stale item",'w',nothing,[](Fixture &f){const auto item=f.item(1);f.key('a');f.act(ItemGestureAction{ItemGestureAction::Kind::Drop,item,1u});},false);
    equal("used twice",'w',keys({'2',InputKey::F1+1}),[](Fixture &f){const auto item=f.item(1);for(int n=0;n<2;++n)f.act(ItemGestureAction{ItemGestureAction::Kind::Drop,item,1u});},true);

    // The pictures of a drag and of the details change nothing.
    Fixture f(in,source,catalog);f.items(0,'w');
    const auto before=XeenSaveFormat::encode([&]{Fixture g(in,source,catalog);return g.snapshot();}());
    const auto rows=f.dialog()->items;check(rows.size()==4,"item rows");
    for(const auto &row:rows) {
        check(row.draggable && f.flow->itemDragView(row.item,{}) && !f.flow->itemDragView(row.item,{})->label.width,"drag over nothing");
        for(unsigned portrait=0;portrait<6;++portrait) {
            const auto drag=f.flow->itemDragView(row.item,portrait);const auto view=f.flow->itemDetailsView(row.item,portrait);
            check(drag && drag->label.width>0 && view && view->portrait==portrait,"gesture pictures");
        }
        check(f.flow->itemDetailsView(row.item,{})->portrait==0u,"details start with the list's member");
    }
    check(!f.flow->itemDragView(12345,{}) && !f.flow->itemDetailsView(12345,{}),"pictures of an unknown item");
    f.key('d');check(f.dialog()->items.empty(),"rows declared while an option waits for one");f.key(InputKey::Escape);
    while(f.flow->inventoryOpen())f.key(InputKey::Escape);
    check(XeenSaveFormat::encode(f.snapshot())==before,"the pictures changed the game");
    std::cout<<"Item gestures equal their keys\n";
}
// The smith's lists open the details without paying or marking anything.
void smith(Inputs &in) {
    const auto catalog=loadXeenItemCatalog(in.assets).catalog;const auto source=pack(in);
    Fixture a(in,source,catalog),b(in,source,catalog);
    for(auto *f:{&a,&b}) {
        f->enter();
        for(const unsigned key:{unsigned('b'),unsigned('s'),unsigned('i'),unsigned('f')}) {
            f->key(key);
            for(const unsigned category:{'w','a','c','m'}) {
                f->key(category);
                if(f==&a)continue;
                const auto rows=f->dialog()->items;
                if(key=='b')check(!rows.empty(),"wares are not declared");
                for(const auto &row:rows) {
                    check(!row.draggable && !f->flow->itemDragView(row.item,0u),"a shop's item can be dragged");
                    for(unsigned portrait=0;portrait<6;++portrait)check(f->flow->itemDetailsView(row.item,portrait)->portrait==portrait,"ware compared with a member");
                }
            }
        }
        f->key(InputKey::Escape);f->leave();
    }
    check(XeenSaveFormat::encode(a.snapshot())==XeenSaveFormat::encode(b.snapshot()),"looking at the wares changed the game");
    std::cout<<"Smith details passed\n";
}
}
int main(int argc,char **argv) {
    try {
        swaps();comparisons();
        if(argc==1)return 0;
        if(argc>4)throw std::runtime_error("Usage: mmodern_enhanced_interface_tests [<cd-game-dir> [<russian-dir> [pictures-dir]]]");
        if(argc==4){pictures=fs::u8path(argv[3]);fs::create_directories(pictures);}
        const auto english=xeenTestInstallationDetector().detect(fs::u8path(argv[1]));
        check(english && english->uiModule && !english->translation,"CD installation");
        Inputs in(*english);
        layouts(in.assets,in.names,"english");panel(in.assets,"english");
        fadedNames(in);gestures(in);smith(in);
        if(argc>2) {
            auto russian=*english;russian.translation=XeenRussianTranslation::open(fs::u8path(argv[2]));
            XeenAssetSource assets(russian,320,200);
            const auto names=XeenLearnedSpellNames::parse(*assets.readLearnedSpellNamesFromDarkArchive());
            layouts(assets,names,"russian");panel(assets,"russian");
            Inputs translated(russian);
            translated.font=XeenFontFormat(translated.assets.readArchiveResource("fnt"),translated.assets.language());
            fadedNames(translated);
        }
        return 0;
    } catch(const std::exception &error) {std::cerr<<error.what()<<'\n';return 1;}
}
