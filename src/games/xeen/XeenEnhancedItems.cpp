#include "games/xeen/XeenEnhancedItems.h"
#include "games/xeen/XeenCharacterRules.h"
#include "games/xeen/XeenCombatRules.h"
#include "games/xeen/XeenDialogView.h"
#include "games/xeen/XeenItemTransfer.h"
#include "games/xeen/XeenTextRenderer.h"
#include "games/xeen/detail/XeenItemTables.h"
#include <algorithm>
#include <cstdio>
#include <stdexcept>
namespace mmodern {
namespace {
using C=XeenInventoryCategory;
using S=XeenEquipmentStatus;
using T=XeenEnhancedText;
XeenEquipmentEffect difference(const XeenEquipmentEffect &after,const XeenEquipmentEffect &before) {
    auto result=after;
    result.toHit-=before.toHit;result.damageMin-=before.damageMin;result.damageMax-=before.damageMax;
    result.armorClass-=before.armorClass;
    for(unsigned i=0;i<6;++i) {result.elemental[i]-=before.elemental[i];result.resistance[i]-=before.resistance[i];}
    for(unsigned i=0;i<result.attributes.size();++i)result.attributes[i]-=before.attributes[i];
    return result;
}
constexpr bool missileWeapon(C category,unsigned id) {return category==C::Weapons && id>=30 && id<=33;}

// Font color codes (\f), dark on the window's parchment.
constexpr const char *kHeader="\f37",*kGain="\f16",*kLoss="\f33",*kPlain="\f00";
constexpr XeenTextRect kWindow{0,7,320,138},kInner{8,15,312,130};
constexpr int kLabelX=12,kThisX=133,kWornX=202,kChangeX=278,kColumnWidth=68,kLabelWidth=78;
// Host colors over the finished frame, the same in every palette.
constexpr std::uint32_t kMark=0xffffff50,kNameColor=0xffffff78,kBlack=0xff000000;
constexpr unsigned kParchment=0x99;

std::uint32_t argb(const XeenItemPictures &p,unsigned index) {
    return 0xff000000u|std::uint32_t(p.palette[index*3])<<16|std::uint32_t(p.palette[index*3+1])<<8|p.palette[index*3+2];
}
std::string position(char code,int value) {
    char text[8];std::snprintf(text,sizeof text,"%c%03d",code,value);return text;
}
class Sheet {
public:
    explicit Sheet(const XeenItemPictures &p):pictures_(p),renderer_(p.font) {}
    int width(const std::string &text,XeenFontSize size=XeenFontSize::Normal) const {return renderer_.textWidth(text,size);}
    // The text in the size that fits. When neither does, a value of three words
    // ("+13 from Energy" in Russian) loses the middle one before it is cut.
    std::string fit(const std::string &text,int room) const {
        if(width(text)<=room)return text;
        auto shorter=text;
        if(width(shorter,XeenFontSize::Reduced)>room && std::count(text.begin(),text.end(),' ')==2)
            shorter.erase(shorter.find(' '),shorter.rfind(' ')-shorter.find(' '));
        if(width(shorter,XeenFontSize::Reduced)>room) {
            while(!shorter.empty() && width(shorter+"...",XeenFontSize::Reduced)>room)shorter.pop_back();
            shorter+="...";
        }
        return "\x02"+shorter+"\x01";
    }
    bool fits(const std::string &text,int room) const {return width(text,XeenFontSize::Reduced)<=room;}
    void left(int x,int y,const std::string &text,int room,const char *color=kPlain) {
        body_+=std::string("\x03l")+position('\v',y-kInner.top)+position('\t',x-kInner.left)+color+fit(text,room);
    }
    void center(int x,int y,const std::string &text,int room,const char *color=kPlain) {
        body_+=std::string("\x03" "c")+position('\v',y-kInner.top)+position('\t',x-kInner.left)+color+fit(text,room);
    }
    OverlayImage image() const {
        // Drawn over two backgrounds: what differs is the frame's own gaps.
        std::array<IndexedFrame,2> frames;
        for(unsigned n=0;n<2;++n) {
            XeenTextRenderOptions options;options.originalControls=options.drawWindow=true;
            options.windowBounds=kWindow;options.bounds=kInner;options.x=kInner.left;options.y=kInner.top;
            auto result=renderer_.render(IndexedFrame{320,200,std::vector<std::uint8_t>(320*200,std::uint8_t(n?255:0))},body_,options);
            if(result.pages.size()!=1 || !result.diagnostics.empty())throw std::runtime_error("Item details do not fit their window");
            frames[n]=std::move(result.pages.front());
        }
        OverlayImage image{kWindow.right-kWindow.left,kWindow.bottom-kWindow.top,{}};
        image.pixels.reserve(std::size_t(image.width)*image.height);
        for(int y=kWindow.top;y<kWindow.bottom;++y)for(int x=kWindow.left;x<kWindow.right;++x) {
            const auto at=std::size_t(y)*320+x;
            image.pixels.push_back(frames[0].pixels[at]==frames[1].pixels[at]?argb(pictures_,frames[0].pixels[at]):0u);
        }
        return image;
    }
private:
    const XeenItemPictures &pictures_;
    XeenTextRenderer renderer_;
    std::string body_;
};
// One line of text as a mask, `margin` pixels away from every edge.
struct Mask {
    int width,height;
    std::vector<bool> pixels;
    bool at(int x,int y) const {return x>=0 && y>=0 && x<width && y<height && pixels[std::size_t(y)*width+x];}
};
Mask mask(const XeenFontFormat &font,const std::string &text,int margin) {
    const XeenTextRenderer renderer(font);
    const auto size=renderer.textWidth(text,XeenFontSize::Normal)<=220?XeenFontSize::Normal:XeenFontSize::Reduced;
    const int width=std::min(renderer.textWidth(text,size)+2*margin,320),height=9+2*margin; // 8 rows and the lowered g, p, q, y
    XeenTextRenderOptions options;options.originalControls=true;options.size=size;options.colorIndex=1;
    options.bounds={0,0,320,20};options.x=options.y=margin;
    const auto page=renderer.render(IndexedFrame{320,20,std::vector<std::uint8_t>(320*20,0)},text,options).pages.front();
    Mask result{width,height,{}};
    for(int y=0;y<height;++y)for(int x=0;x<width;++x)result.pixels.push_back(page.pixels[std::size_t(y)*320+x]!=0);
    return result;
}
// Text one pixel away from every edge, over a black outline.
OverlayImage outlined(const Mask &text,std::uint32_t color) {
    OverlayImage image{text.width,text.height,{}};
    for(int y=0;y<text.height;++y)for(int x=0;x<text.width;++x) {
        bool edge=false;
        for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx)edge=edge||text.at(x+dx,y+dy);
        image.pixels.push_back(text.at(x,y)?color:edge?kBlack:0u);
    }
    return image;
}
std::string signedNumber(int value) {return (value>0?"+":"")+std::to_string(value);}
// "+5 / -3", each number in the color of its gain or loss.
std::string changes(const std::vector<int> &values) {
    std::string result;
    for(const int value:values) {
        if(!result.empty())result+=std::string(kPlain)+" / ";
        result+=(value>0?kGain:value<0?kLoss:kPlain)+signedNumber(value);
    }
    return result;
}
template<class Values> std::vector<int> changed(const Values &values) {
    std::vector<int> result;
    for(const int value:values)if(value)result.push_back(value);
    std::stable_partition(result.begin(),result.end(),[](int value){return value>0;});
    return result;
}
}
XeenEquipmentEffect xeenEquipmentEffect(const XeenCharacter &c,bool missile) {
    XeenEquipmentEffect result;
    // XeenPhysicalPlayerCandidate::service: each weapon of the attack adds its
    // dice; the material of a good one is assigned, not added.
    int metal=0;unsigned element=0;
    for(const auto &item:c.weapons) {
        if(!item.id || (missile?item.frame!=4:item.frame!=1 && item.frame!=13))continue;
        if(!(item.state&0xc0)) {
            const unsigned material=item.material;
            if(material<37)element=material;
            else if(material<59) {result.toHit=item_tables::metalHit[material-37];metal=item_tables::metalDamage[material-37];}
        }
        const auto dice=xeenOrdinaryWeaponDice(item.id);
        result.damageMin+=int(dice.count);result.damageMax+=int(dice.count*dice.sides);
    }
    if(result.damageMax) {
        result.damageMin=std::max(result.damageMin+metal,0);result.damageMax=std::max(result.damageMax+metal,0);
    }
    if(const auto power=xeenItemElement(C::Weapons,element))result.elemental[power->element]=power->value;
    // Resistance queries count Cold and Electricity the other way around.
    constexpr unsigned elements[]{0,2,1,3,4,5};
    for(unsigned i=0;i<6;++i)result.resistance[elements[i]]=XeenCharacterRules::sheetResistance(c,nullptr,i);
    result.armorClass=XeenCharacterRules::equipmentArmorClass(c);
    for(unsigned i=0;i<result.attributes.size();++i)if(i!=9)result.attributes[i]=XeenCharacterRules::equipmentBonus(c,int(i));
    return result;
}
XeenEnhancedText xeenEquipReason(XeenEquipmentStatus status) {
    switch(status) {
    case S::Success: return T::Equip;
    case S::NoChange: return T::AlreadyWorn;
    case S::NotProficient: return T::WrongClass;
    case S::Cursed: return T::Cursed;
    case S::RingLimit: return T::TwoRings;
    case S::MedalLimit: return T::TwoMedals;
    default: return T::NotWearable;
    }
}
XeenItemComparison xeenCompareItem(const XeenCharacter &member,std::uint32_t year,
        XeenInventoryCategory category,const XeenItem &item,std::optional<std::size_t> slot,const XeenCombatInputs *inputs) {
    XeenItemComparison result;
    if(category==C::Miscellaneous) return result;
    auto owner=member;
    auto &items=*xeenInventoryItems(owner,category);
    if(!slot) {
        // A full pack does not matter to the comparison: at most six items of
        // a category are worn, so a place that changes nothing always exists.
        std::size_t free=0;
        while(free<items.size() && items[free].id)++free;
        if(free==items.size())for(free=0;free<items.size() && items[free].frame;)++free;
        if(free==items.size())return result;
        slot=free;items[free]=item;items[free].frame=0;
    }
    const bool missile=missileWeapon(category,item.id);
    const auto effect=[&](const XeenCharacter &c) {
        auto total=xeenEquipmentEffect(c,missile);
        if(!inputs)return total;
        // XeenPhysicalPlayerCandidate: Accuracy joins the roll; Might joins each
        // melee blow, which never does less than nothing.
        using R=XeenCharacterRules;using A=R::PhysicalAttribute;
        const auto bonus=[&](A attribute){return R::physicalBonus(R::effectivePhysical(c,*inputs,attribute,{year}));};
        total.toHit+=bonus(A::Accuracy);
        if(!missile)for(int *damage:{&total.damageMin,&total.damageMax})*damage=std::max(*damage+bonus(A::Might),0);
        total.armorClass=R::sheetArmorClass(c,inputs,{year});
        return total;
    };
    const auto before=effect(owner);
    const auto choice=[&](const std::vector<XeenEquipmentPosition> &places,const XeenEquipmentSwap &swap) {
        XeenItemComparison::Choice entry{{},swap.result.status,{}};
        for(const auto &place:places)entry.worn.push_back({place.category,(*xeenInventoryItems(owner,place.category))[place.physicalSlot]});
        if(swap.result.status==S::Success)entry.change=difference(effect(swap.character),before);
        result.choices.push_back(std::move(entry));
    };
    if(items[*slot].frame) {
        XeenEquipmentSwap worn;worn.result.status=S::NoChange;
        choice({{category,*slot}},worn);return result;
    }
    const auto places=xeenEquipmentInPlace(owner,category,item.id);
    const auto swap=xeenPrepareEquipmentSwap(owner,year,category,*slot);
    if(swap.result.status!=S::RingLimit && swap.result.status!=S::MedalLimit) {choice(places,swap);return result;}
    for(const auto &place:places) {
        auto without=owner;auto &worn=(*xeenInventoryItems(without,place.category))[place.physicalSlot];
        XeenEquipmentSwap one;
        if(worn.state&0x40)one.result.status=S::Cursed;
        else {worn.frame=0;one=xeenPrepareEquipmentSwap(without,year,category,*slot);}
        choice({place},one);
    }
    return result;
}
OverlayImage xeenDamageNumberImage(const XeenFontFormat &font,const XeenDamageNumber &number) {
    return outlined(mask(font,std::to_string(number.amount),1),number.healing?0xff50f050u:number.critical?0xffff961eu:
        number.monster?0xffffffffu:0xffff3c3cu);
}
ItemDragView xeenItemDragView(const XeenItemPictures &p,XeenInventoryCategory category,const XeenItem &item,
        std::optional<XeenEnhancedText> label) {
    ItemDragView view;view.mark=kMark;view.dim=(argb(p,kParchment)&0xffffffu)|0xa6000000u;
    view.name=outlined(mask(p.font,p.catalog.describe(category,item).displayName,1),kNameColor);
    if(!label)return view;
    const bool allowed=*label==T::Equip || *label==T::Give;
    const auto words=mask(p.font,xeenEnhancedText(p.text.language(),*label),3);
    const int height=words.height-3;
    view.label={words.width,height,{}};
    for(int y=0;y<height;++y)for(int x=0;x<words.width;++x) {
        const bool border=!x || !y || x==words.width-1 || y==height-1;
        view.label.pixels.push_back(border?0xff382018u:words.at(x,y+1)?(allowed?0xff3c3c3cu:0xffa00808u):
            y==1?0xffe8b898u:argb(p,kParchment));
    }
    return view;
}
ItemDetailsView xeenItemDetailsView(const XeenItemPictures &p,const XeenLearnedSpellNames &names,
        const XeenCharacter &member,XeenInventoryCategory category,const XeenItem &item,const XeenItemComparison &comparison) {
    Sheet sheet(p);
    const auto word=[&](T id)->const std::string & {return xeenEnhancedText(p.text.language(),id);};
    const auto name=[&](C where,const XeenItem &value) {return p.catalog.describe(where,value).displayName;};
    const std::string none(p.text.scalar("FIELD_NONE"));
    // The smith's fields after the classes, with the element in fewer words.
    using Fields=std::array<std::string,7>;
    const auto fields=[&](C where,const XeenItem &value) {
        const auto all=xeenIdentifiedFields(p.text,member,where,value,names);
        Fields result;std::copy(all.begin()+1,all.end(),result.begin());
        if(const auto power=where==C::Weapons && result[2]!=none?xeenItemElement(where,value.material):std::nullopt)
            result[2]=xeenDialogFormat(p.text.scalar("ATTR_XY_BONUS"),{std::to_string(power->value),p.text.table("ELEMENTAL_NAMES")[power->element]});
        return result;
    };
    constexpr T rows[]{T::ToHit,T::Damage,T::Elemental,T::Resistance,T::ArmorClass,T::Attributes,T::Special};
    const auto own=fields(category,item);
    sheet.center(160,16,name(category,item),296);
    const auto classes=word(T::Classes)+" "+xeenIdentifiedFields(p.text,member,category,item,names)[0];
    if(category==C::Miscellaneous) {
        sheet.left(kLabelX,38,word(T::Special),kLabelWidth);sheet.left(100,38,own[6],208);
        sheet.left(kLabelX,110,classes,296);
    } else {
        sheet.center(kThisX,28,word(T::ThisOne),kColumnWidth,kHeader);
        sheet.center(kWornX,28,word(T::Equipped),kColumnWidth,kHeader);
        sheet.center(kChangeX,28,word(T::Change),kColumnWidth,kHeader);
        const auto wornLine=[&](const XeenItemComparison::Choice &choice,int y) {
            std::string worn;
            for(const auto &entry:choice.worn)worn+=(worn.empty()?"":", ")+name(entry.first,entry.second);
            sheet.left(kLabelX,y,word(T::EquippedNow)+" "+(worn.empty()?none:worn),296);
        };
        const auto block=[&](const XeenItemComparison::Choice &choice,int y,const std::vector<unsigned> &shown) {
            std::vector<Fields> worn;
            for(const auto &entry:choice.worn)worn.push_back(fields(entry.first,entry.second));
            const int first=y;
            for(const unsigned row:shown) {
                sheet.left(kLabelX,y,word(rows[row]),kLabelWidth);
                sheet.center(kThisX,y,own[row],kColumnWidth);
                // A two-handed weapon can meet a weapon and a shield with the
                // same kind of bonus; their numbers alone fit side by side.
                std::string both,numbers;
                for(const auto &value:worn)if(value[row]!=none) {
                    both+=(both.empty()?"":" / ")+value[row];
                    numbers+=(numbers.empty()?"":" / ")+value[row].substr(0,value[row].find(' '));
                }
                if(!worn.empty())sheet.center(kWornX,y,both.empty()?none:sheet.fits(both,kColumnWidth) || worn.size()<2?both:numbers,kColumnWidth);
                if(choice.change) {
                    const auto &change=*choice.change;std::vector<int> values;
                    switch(row) {
                    case 0: values=changed(std::array{change.toHit});break;
                    case 1: if(change.damageMin || change.damageMax)values={change.damageMin,change.damageMax};break;
                    case 2: values=changed(change.elemental);break;
                    case 3: values=changed(change.resistance);break;
                    case 4: values=changed(std::array{change.armorClass});break;
                    case 5: values=changed(change.attributes);break;
                    default: break;
                    }
                    sheet.center(kChangeX,y,changes(values),kColumnWidth);
                }
                y+=10;
            }
            if(!choice.change && choice.status!=S::NoChange)
                sheet.center(kChangeX,first,word(xeenEquipReason(choice.status)),kColumnWidth,kLoss);
        };
        if(comparison.choices.size()==2) {
            // Rings and medals fill only the last three of these rows; To Hit or
            // Damage takes a place that stays the same when the attribute moves it.
            for(unsigned n=0;n<2;++n) {
                std::vector<unsigned> rows;
                if(const auto &change=comparison.choices[n].change) {
                    const auto any=[](const auto &values){return std::any_of(values.begin(),values.end(),[](int value){return value!=0;});};
                    if(change->toHit)rows.push_back(0);
                    if(change->damageMin || change->damageMax)rows.push_back(1);
                    if(any(change->resistance))rows.push_back(3);
                    if(change->armorClass)rows.push_back(4);
                    if(any(change->attributes))rows.push_back(5);
                }
                for(const unsigned row:{5u,3u,4u})if(rows.size()<3 && std::find(rows.begin(),rows.end(),row)==rows.end())rows.push_back(row);
                std::sort(rows.begin(),rows.end());rows.resize(3);
                wornLine(comparison.choices[n],38+int(n)*40);
                block(comparison.choices[n],48+int(n)*40,rows);
            }
            sheet.left(kLabelX,120,classes,296);
        } else {
            const auto choice=comparison.choices.empty()?XeenItemComparison::Choice{{},S::UnsupportedItem,{}}:comparison.choices.front();
            block(choice,38,{0,1,2,3,4,5,6});
            sheet.left(kLabelX,110,classes,296);wornLine(choice,120);
        }
    }
    ItemDetailsView view;view.window=sheet.image();view.x=kWindow.left;view.y=kWindow.top;view.mark=kMark;
    return view;
}
XeenSpellFacts xeenSpellFacts(XeenLanguage language,const XeenLearnedSpellNames &names,const std::vector<std::string> &descriptions,
        std::uint8_t spell,unsigned level) {
    XeenSpellFacts result{names.names.at(spell),xeenCorrectedSpellText(language,spell,descriptions.at(spell)),{},XeenLearnedSpellRules::cost(spell,level)};
    if(const auto known=XeenLearnedSpellRules::supported(spell))result.amounts=xeenSpellAmounts(*known,level);
    return result;
}
std::vector<std::string> xeenSpellFactLines(XeenLanguage language,const XeenSpellFacts &facts) {
    const auto word=[&](T id)->const std::string & {return xeenEnhancedText(language,id);};
    std::vector<std::string> lines;
    const auto amount=[&](T label,const std::optional<XeenSpellAmount> &value,bool upTo) {
        if(!value)return;
        lines.push_back(std::string(kPlain)+word(label)+"  "+kLoss+(upTo?word(T::UpTo)+" ":"")+std::to_string(value->low)+
            (value->high!=value->low?"-"+std::to_string(value->high):""));
    };
    amount(T::Damage,facts.amounts.damage,facts.amounts.upTo);
    amount(T::Heals,facts.amounts.healing,false);
    lines.push_back(std::string(kPlain)+word(T::SpellCost)+"  "+std::to_string(facts.cost.sp)+" "+word(T::SpellPoints)+" / "+
        std::to_string(facts.cost.gems)+" "+word(T::Gems));
    return lines;
}
ItemDetailsView xeenSpellDetailsView(const XeenItemPictures &p,const XeenSpellFacts &facts) {
    const XeenTextRenderer renderer(p.font);
    constexpr int left=24,right=212,margin=12;
    // The texts on a page of their own, each below the last.
    IndexedFrame page{320,200,std::vector<std::uint8_t>(64000)};
    const auto write=[&](const std::string &value,int y) {
        XeenTextRenderOptions options;options.originalControls=true;
        options.bounds={left+margin,0,right-margin,200};options.x=options.bounds.left;options.y=y;
        auto result=renderer.render(page,value,options);
        if(result.pages.size()!=1 || !result.diagnostics.empty())throw std::runtime_error("Spell description does not fit its window");
        page=std::move(result.pages.front());return result.writeY;
    };
    write(std::string("\x03" "c")+kLoss+facts.name,7);
    int line=write("\x02\x03" "c"+std::string(kPlain)+facts.description,23)+3;
    for(const auto &fact:xeenSpellFactLines(p.text.language(),facts))write("\x02\x03l"+fact,line+=10);
    const int width=right-left,height=line+14;
    ItemDetailsView view;view.x=left;view.y=std::max(4,70-height/2);
    view.window={width,height,{}};view.window.pixels.reserve(std::size_t(width)*height);
    for(int y=0;y<height;++y)for(int x=0;x<width;++x) {
        const auto pixel=page.pixels[std::size_t(y)*320+left+x];
        const int edge=std::min({x,y,width-1-x,height-1-y});
        view.window.pixels.push_back(edge==0?0xff382018u:edge==1 && (x==width-2 || y==height-2)?0xff784830u:edge==1?0xfff0c4a0u:
            pixel?argb(p,pixel):argb(p,kParchment));
    }
    return view;
}
}
