#include "app/XeenEnhancedControls.h"
#include "games/xeen/XeenEnhancedText.h"
#include "platform/sdl/XeenMainScreenInput.h"
#include "platform/sdl/XeenProgramKeys.h"
#include <algorithm>
#include <array>
#include <stdexcept>
namespace mmodern {
namespace {
using T=XeenEnhancedText;
// Host colors, the same in every palette.
constexpr std::uint32_t kKeyFace=0xff1020c8u,kKeyLight=0xff6070f0u,kKeyShadow=0xff201818u,kKeyText=0xffb0d0ffu,
    kKeyPressed=0xff0c1890u,kTag=0xffd09878u,kTagEdge=0xff382018u,kTagLight=0xffe8b898u,kTagName=0xff3c3c3cu,kTagKey=0xffa00808u;
constexpr int kEscWidth=24,kEscHeight=20;

// What the program writes on its first line of `text`, without its controls.
std::string firstLine(std::string_view text) {
    std::string result;
    for(std::size_t i=0;i<text.size();++i) {
        const char c=text[i];
        if(static_cast<unsigned char>(c)>=32) {result+=c;continue;}
        if(!result.empty() && (c=='\n' || c=='\v' || c=='\t' || c==2))break;
        if(c=='\v' || c=='\t')i+=3;
        else if(c=='\f')i+=i+1<text.size() && text[i+1]=='d'?1:2;
        else if(c==3)++i;
    }
    return result;
}
std::string position(char code,int value) {
    std::string digits=std::to_string(value);
    return code+std::string(3-std::min<std::size_t>(3,digits.size()),'0')+digits;
}
// A 320x200 layer over the shown frame. The program's windows, text and
// sprites are drawn over two backgrounds: what does not differ is theirs.
class Layer {
public:
    explicit Layer(const XeenControlArt &art):_art(art),_renderer(art.font),_pixels(64000,0u) {}
    int width(const std::string &text,XeenFontSize size) const {return _renderer.textWidth(text,size);}
    void window(XeenTextRect outer) {
        XeenTextRenderOptions options;options.drawWindow=true;options.windowBounds=outer;
        write("",{outer.left+8,outer.top+8,outer.right-8,outer.bottom-8},options);
    }
    // The program's text codes work as in its own windows.
    void text(const std::string &value,XeenTextRect inner) {write(value,inner,{});}
    // The row below the last line of `value`.
    int below(const std::string &value,XeenTextRect inner,int height) const {
        XeenTextRenderOptions options;options.originalControls=true;options.bounds=inner;options.x=inner.left;options.y=inner.top;
        return _renderer.render(IndexedFrame{320,200,std::vector<std::uint8_t>(64000)},value,options).writeY+height;
    }
    void sprite(const char *resource,unsigned frame,int x,int y) {
        if(!_art.draw)return;
        both([&](IndexedFrame &base){_art.draw(base,resource,frame,x,y);});
    }
    void fill(std::uint32_t color,XeenTextRect r) {
        for(int y=r.top;y<r.bottom;++y)for(int x=r.left;x<r.right;++x)_pixels[std::size_t(y)*320+x]=color;
    }
    void words(const std::string &value,XeenFontSize size,int x,int y,std::uint32_t color) {
        XeenTextRenderOptions options;options.originalControls=true;options.size=size;options.colorIndex=1;
        options.bounds={0,0,320,200};options.x=x;options.y=y;
        const auto result=_renderer.render(IndexedFrame{320,200,std::vector<std::uint8_t>(64000)},value,options);
        for(std::size_t i=0;i<_pixels.size();++i)if(result.pages.at(0).pixels[i])_pixels[i]=color;
    }
    void copy(const IndexedFrame &from,XeenTextRect r) {
        for(int y=r.top;y<r.bottom;++y)for(int x=r.left;x<r.right;++x)_pixels[std::size_t(y)*320+x]=argb(from.pixels[std::size_t(y)*320+x]);
    }
    EnhancedPicture picture(XeenTextRect r) const {
        EnhancedPicture result{{r.right-r.left,r.bottom-r.top,{}},r.left,r.top};
        for(int y=r.top;y<r.bottom;++y)result.image.pixels.insert(result.image.pixels.end(),
            _pixels.begin()+std::ptrdiff_t(y)*320+r.left,_pixels.begin()+std::ptrdiff_t(y)*320+r.right);
        return result;
    }
private:
    std::uint32_t argb(unsigned index) const {
        const auto &p=_art.shown.palette;
        return 0xff000000u|std::uint32_t(p[index*3])<<16|std::uint32_t(p[index*3+1])<<8|p[index*3+2];
    }
    template<class Draw> void both(const Draw &draw) {
        std::array<IndexedFrame,2> frames;
        for(unsigned n=0;n<2;++n) {frames[n]=IndexedFrame{320,200,std::vector<std::uint8_t>(64000,std::uint8_t(n?255:0))};draw(frames[n]);}
        for(std::size_t i=0;i<_pixels.size();++i)if(frames[0].pixels[i]==frames[1].pixels[i])_pixels[i]=argb(frames[0].pixels[i]);
    }
    void write(const std::string &value,XeenTextRect inner,XeenTextRenderOptions options) {
        options.originalControls=true;options.startupColors=_art.startupColors;options.bounds=inner;options.x=inner.left;options.y=inner.top;
        both([&](IndexedFrame &base) {
            auto result=_renderer.render(base,value,options);
            if(result.pages.size()!=1 || !result.diagnostics.empty())throw std::runtime_error("Enhanced window layout overflow");
            base=std::move(result.pages.front());
        });
    }
    const XeenControlArt &_art;
    XeenTextRenderer _renderer;
    std::vector<std::uint32_t> _pixels;
};
struct Builder {
    const XeenControlArt &art;
    Layer layer;
    XeenControls controls=std::make_shared<EnhancedControls>();
    explicit Builder(const XeenControlArt &value):art(value),layer(value) {}
    const std::string &word(T id) const {return xeenEnhancedText(art.text.language(),id);}
    void add(XeenTextRect r,PlayerAction action,EnhancedPicture pressed,std::string name={},std::string key={}) {
        controls->buttons.push_back({r.left,r.top,r.right,r.bottom,std::move(action),std::move(pressed),std::move(name),std::move(key)});
    }
    // The ESC button of the spell window, with its label.
    void escape(int x,int y) {
        layer.sprite("cast.icn",4,x,y);
        layer.text("\x02\x03" "c"+position('\t',18)+"ESC",{x-5,y+kEscHeight+2,x+31,y+kEscHeight+12});
        escapeOver(x,y,"cast.icn");
    }
    // Only its press, over a button that the screen already draws.
    void escapeOver(int x,int y,const char *resource) {
        Layer pressed(art);pressed.sprite(resource,5,x,y);
        const XeenTextRect r{x,y,x+kEscWidth,y+kEscHeight};
        add(r,DialogKeyAction{InputKey::Escape},pressed.picture(r));
    }
    void numberKey(int x,int y,int width,int height,const std::string &label,PlayerAction action) {
        const auto draw=[&](Layer &on,bool pressed) {
            const int shift=pressed?1:0;
            on.fill(kKeyShadow,{x+1,y+1,x+width+2,y+height+2});
            on.fill(pressed?kKeyPressed:kKeyFace,{x+shift,y+shift,x+width+1+shift,y+height+1+shift});
            if(!pressed)on.fill(kKeyLight,{x,y,x+width+1,y+1});
            on.words(label,XeenFontSize::Normal,x+width/2+1-on.width(label,XeenFontSize::Normal)/2+shift,y+3+(height-13)/2+shift,kKeyText);
        };
        draw(layer,false);Layer pressed(art);draw(pressed,true);
        const XeenTextRect r{x,y,x+width+2,y+height+2};
        add({x,y,x+width+1,y+height+1},std::move(action),pressed.picture(r));
    }
    void digit(int x,int y,char value) {numberKey(x,y,19,13,std::string(1,value),TextInputAction{std::string(1,value)});}
    void erase(int x,int y,int height) {numberKey(x,y,19,height,"Del",DialogKeyAction{8});}
    void confirm(int x,int y,int width,int height) {numberKey(x,y,width,height,"OK",DialogKeyAction{InputKey::Enter});}
    // A larger window around what the original one shows in `kept`.
    XeenControls grown(XeenTextRect outer,XeenTextRect kept) {
        layer.fill(0,kept);
        controls->pictures.push_back(layer.picture(outer));
        return std::move(controls);
    }
    XeenControls done(XeenTextRect outer) {
        controls->pictures.push_back(layer.picture(outer));
        return std::move(controls);
    }
};
std::string centered(const std::string &line) {return "\x03" "c"+line;}
}
XeenControls xeenStripControls(const XeenControlArt &art,bool combat,bool armed,double light,const std::optional<XeenStripSpell> &spell) {
    Builder b(art);
    const auto gray=[&](unsigned value) {
        const auto v=std::uint32_t(std::clamp(value*light,0.0,255.0));return 0xff000000u|v<<16|v<<8|v;
    };
    // Without a label, the star.
    const auto button=[&](int left,int right,std::optional<T> label,PlayerAction action,const std::string &name,const char *key) {
        const XeenTextRect r{left,kXeenStrip.top,right,kXeenStrip.bottom};
        const auto draw=[&](Layer &on,bool pressed) {
            on.fill(gray(16),r);
            for(int y=r.top;y<r.bottom-1;++y)for(int x=r.left;x<r.right-1;++x)
                on.fill(gray(((x*7+y*13)%5?168:152)-(pressed?32:0)),{x,y,x+1,y+1});
            const auto high=gray(pressed?88:224),low=gray(pressed?200:88);
            on.fill(high,{r.left,r.top,r.right-1,r.top+1});on.fill(high,{r.left,r.top,r.left+1,r.bottom-1});
            on.fill(low,{r.left+1,r.bottom-2,r.right-1,r.bottom-1});on.fill(low,{r.right-2,r.top+1,r.right-1,r.bottom-1});
            const int shift=pressed?1:0;
            if(!label) {
                constexpr const char *star[]{"     #     ","     #     ","#   ###   #","  ### ###  ","#   ###   #","     #     ","     #     "};
                const int x0=(r.left+r.right-1)/2-5+shift,y0=r.top+1+shift;
                for(int y=0;y<7;++y)for(int x=0;x<11;++x)if(star[y][x]=='#')on.fill(gray(spell?8:112),{x0+x,y0+y,x0+x+1,y0+y+1});
                if(spell)on.fill(gray(240),{x0+5,y0+3,x0+6,y0+4});
                return;
            }
            const auto &text=b.word(*label);
            on.words(text,XeenFontSize::Reduced,(r.left+r.right-1)/2-on.width(text,XeenFontSize::Reduced)/2+shift,r.top+1+shift,gray(8));
        };
        draw(b.layer,false);
        if(!armed || (!label && !(spell && spell->id)))return;
        Layer pressed(art);draw(pressed,true);b.add(r,std::move(action),pressed.picture(r),name,key);
    };
    constexpr int middle=264,end=295;
    if(combat) {
        button(234,middle,T::Map,MapAction{},b.word(T::Map),"m");
        button(middle+1,end,T::Auto,ToggleAutomapAction{},b.word(T::Automap),"=");
    } else button(234,end,T::Wait,WaitAction{},b.word(T::Wait),"w");
    button(end+1,311,{},RepeatSpellAction{spell?spell->id:0},spell?b.word(T::Repeat)+" "+spell->name:std::string(),"");
    if(armed && spell && spell->id && !spell->caster.empty())b.controls->buttons.back().note="- "+spell->caster;
    return b.done(kXeenStrip);
}
namespace {
void scrollBox(Layer &on,const ScrollList &list,std::size_t first,bool held) {
    const int top=list.boxTop(first);const XeenTextRect r{list.left,top,list.right,top+list.boxHeight()};
    on.fill(0xff382018u,r);
    on.fill(0xff784830u,{r.left+1,r.top+1,r.right-1,r.bottom-1});
    on.fill(0xfff0c4a0u,{r.left+1,r.top+1,r.right-2,r.bottom-2});
    on.fill(held?0xfffadc78u:0xffe08848u,{r.left+2,r.top+2,r.right-2,r.bottom-2});
}
}
XeenControls xeenSpellControls(const XeenControlArt &art,const IndexedFrame *panel,const ScrollList &list) {
    Builder b(art);
    if(panel) {
        constexpr XeenTextRect inner{234,8,311,138};
        b.layer.copy(*panel,inner);
        // The buttons stay the game's, so that their press shows.
        for(const auto &hit:xeenCastInput(false).hits)b.layer.fill(0,{hit.left,hit.top,hit.right,hit.bottom});
        b.controls->pictures.push_back(b.layer.picture(inner));
    }
    if(list.scrolls()) {
        scrollBox(b.layer,list,list.first,false);
        b.controls->pictures.push_back(b.layer.picture({list.left,list.top,list.right,list.bottom}));
    }
    return b.controls;
}
EnhancedPicture xeenListPicture(const XeenControlArt &art,const IndexedFrame &frame,ScrollList list,std::size_t first) {
    Layer layer(art);constexpr XeenTextRect rows{39,26,199,122};
    layer.copy(frame,rows);scrollBox(layer,list,first,true);
    return layer.picture(rows);
}
XeenControls xeenGuildSpellControls(const XeenControlArt &art,const XeenSpellFacts &facts,std::uint32_t price,bool info) {
    constexpr XeenTextRect outer{65,23,250,163},inner{73,31,242,155};
    const auto lines=xeenSpellFactLines(art.text.language(),facts);
    const auto buttons=xeenSpellConfirmInput(false).hits;
    for(const bool reduced:{false,true}) {
        const auto description=reduced?"\x02"+facts.description+"\x01":facts.description;
        auto text=info?xeenDialogFormat(art.text.scalar("SPELL_INFO"),{facts.name,description}):
            xeenDialogFormat(art.text.scalar("SPELL_PURCHASE"),{description,facts.name,std::to_string(price)});
        // "Press a Key!", at its own row, or the buttons stay where they are.
        std::string closing;int limit=buttons.front().top-1;
        if(info) {
            const auto at=text.rfind('\v');
            if(at==std::string::npos || at+4>=text.size())throw std::runtime_error("Unexpected spell information text");
            closing=text.substr(at);limit=inner.top+std::stoi(text.substr(at+1,3));text.resize(at);
        }
        Builder b(art);
        const int end=b.layer.below(text,{inner.left,inner.top,inner.right,200},reduced?9:10)+3;
        const int up=std::max(0,end+10*int(lines.size())-limit);
        if(up>outer.top)continue;
        b.layer.window({outer.left,outer.top-up,outer.right,outer.bottom});
        b.layer.text(text,{inner.left,inner.top-up,inner.right,inner.bottom});
        for(std::size_t n=0;n<lines.size();++n) {
            const int y=end-up+10*int(n);b.layer.text("\x02\x03l"+lines[n],{inner.left,y,inner.right,y+10});
        }
        if(!closing.empty())b.layer.text("\x03" "c\t000"+closing,inner);
        // The buttons stay the game's, so that their press shows.
        else for(const auto &hit:buttons)b.layer.fill(0,{hit.left,hit.top,hit.right,hit.bottom});
        return b.done({outer.left,outer.top-up,outer.right,outer.bottom});
    }
    throw std::runtime_error("Spell description does not fit the Guild's window");
}
XeenControls xeenOnWhomControls(const XeenControlArt &art) {
    Builder b(art);constexpr XeenTextRect outer{228,106,319,146};
    b.layer.window(outer);b.layer.text(firstLine(art.text.scalar("ON_WHO")),{235,114,288,138});
    b.escape(288,109);
    return b.done(outer);
}
XeenControls xeenElementControls(const XeenControlArt &art) {
    Builder b(art);constexpr XeenTextRect outer{50,71,212,129};
    b.layer.window(outer);b.layer.text(centered(firstLine(art.text.scalar("WHICH_ELEMENT2"))),{58,79,204,121});
    b.escape(180,92);
    return b.grown(outer,{58,91,174,121});
}
XeenControls xeenWhoWillControls(const XeenControlArt &art,std::size_t members) {
    // The program's last line, "F1 - Fn", moves to the left of the button.
    const auto text=art.text.scalar("WHO_WILL");const auto at=text.rfind('\v');
    if(at==std::string_view::npos || at+4>=text.size())throw std::runtime_error("Unexpected who-will text");
    const int row=101+std::stoi(std::string(text.substr(at+1,3)));
    Builder b(art);constexpr XeenTextRect outer{225,93,319,188};
    b.layer.window(outer);b.layer.text(xeenDialogFormat(text.substr(at+4),{std::to_string(members)}),{234,row,284,row+12});
    b.escape(284,150);
    // The button's top row reaches beside that line, so only what is above
    // the line is the original's.
    return b.grown(outer,{233,101,311,std::min(row,150)});
}
XeenControls xeenBeaconControls(const XeenControlArt &art) {
    Builder b(art);constexpr XeenTextRect outer{226,0,319,182};
    b.layer.window(outer);b.escape(260,143);
    return b.grown(outer,{234,8,311,138});
}
XeenControls xeenTravelPadControls(const XeenControlArt &art,bool townPortal) {
    Builder b(art);
    const XeenTextRect outer{226,townPortal?37:28,319,146};
    b.layer.window(outer);
    const int x=outer.left+13,y=outer.top+10,last=y+(townPortal?38:56);
    for(int i=0;i<(townPortal?5:9);++i)b.digit(x+(i%3)*23,y+(i/3)*18,char('1'+i));
    if(townPortal) {b.erase(x+46,y+18,13);b.confirm(x,last,42,18);}
    else {b.erase(x,last,18);b.confirm(x+23,last,19,18);}
    b.escape(x+45,last);
    return b.done(outer);
}
XeenControls xeenArenaPadControls(const XeenControlArt &art) {
    Builder b(art);constexpr XeenTextRect outer{226,14,319,148}; // Down to the arrows, over the stone buttons.
    b.layer.window(outer);
    constexpr int x=239,y=24;
    for(int i=0;i<9;++i)b.digit(x+(i%3)*23,y+(i/3)*18,char('1'+i));
    b.erase(x,y+54,13);b.digit(x+23,y+54,'0');b.confirm(x+46,y+54,19,13);
    b.escape(x+22,y+74);
    return b.done(outer);
}
XeenControls xeenBankPadControls(const XeenControlArt &art) {
    Builder b(art);constexpr XeenTextRect outer{142,46,226,136};
    b.layer.window(outer);
    constexpr int x=152,y=55;
    for(int i=0;i<9;++i)b.digit(x+(i%3)*23,y+(i/3)*18,char('1'+i));
    b.erase(x,y+54,13);b.digit(x+23,y+54,'0');b.confirm(x+46,y+54,19,13);
    b.escapeOver(288,108,"bank2.icn");
    return b.done(outer);
}
XeenControls xeenOtherOptionsControls(const XeenControlArt &art,unsigned endings) {
    Builder b(art);const int more=int(25*endings);const XeenTextRect outer{72,25,278,125+more};
    b.layer.window(outer);b.escape(244,53);
    return b.grown(outer,{80,33,240,117+more});
}
namespace {
XeenControls bottomScroll(const XeenControlArt &art) {
    Builder b(art);constexpr XeenTextRect outer{52,149,298,197};
    b.layer.window(outer);b.escape(264,156);
    return b.grown(outer,{60,157,260,189});
}
}
XeenControls xeenDifficultyControls(const XeenControlArt &art) {return bottomScroll(art);}
XeenControls xeenSaveFailureControls(const XeenControlArt &art) {return bottomScroll(art);}
XeenControls xeenClickControls(unsigned key) {
    auto controls=std::make_shared<EnhancedControls>();controls->elsewhere=DialogKeyAction{key};return controls;
}
XeenControls xeenInfoControls(const XeenControlArt &art,const IndexedFrame &under,const XeenGameplayContext &context,const std::string &wizardEye) {
    struct Row {std::string name;unsigned value;};
    std::vector<Row> rows;
    const auto word=[&](T id)->const std::string & {return xeenEnhancedText(art.text.language(),id);};
    const auto add=[&](const std::string &name,unsigned value) {if(value)rows.push_back({name,value});};
    add(word(T::Light),context.lightAndResistances[0]);
    add(word(T::Levitate),context.effects[XeenPartyEffect::Levitate]);
    add(word(T::WalkOnWater),context.effects[XeenPartyEffect::WalkOnWater]);
    add(word(T::Clairvoyance),context.effects[XeenPartyEffect::Clairvoyance]);
    add(wizardEye,context.effects[XeenPartyEffect::WizardEye]);
    add(word(T::Bless),context.effects[XeenPartyEffect::Bless]);
    add(word(T::Heroism),context.effects[XeenPartyEffect::Heroism]);
    add(word(T::HolyBonus),context.effects[XeenPartyEffect::HolyBonus]);
    add(word(T::PowerShield),context.effects[XeenPartyEffect::PowerShield]);
    constexpr T resistance[]{T::FireResistance,T::ElectricityResistance,T::ColdResistance,T::PoisonResistance};
    for(unsigned i=0;i<4;++i)add(word(resistance[i]),context.lightAndResistances[i+2]);
    if(rows.empty())return {};
    const auto original=xeenInfoPopup(art.text,context);
    const int lines=int(rows.size()+1)/2,closing=87+9*lines;
    const XeenTextRect outer{37,16,283,closing+16};
    Builder b(art);
    // What the original window covers below this one shows the game again.
    if(original.bounds.bottom>outer.bottom)
        b.layer.copy(under,{original.bounds.left,outer.top,original.bounds.right,original.bounds.bottom});
    b.layer.window(outer);
    // The program's own heading, without its list: five lines, closer together.
    auto bare=context;for(unsigned i=0;i<6;++i)bare.lightAndResistances[i]=0;
    for(const auto effect:kXeenPartyEffects)bare.effects[effect]=0;
    const auto heading=xeenInfoPopup(art.text,bare).text;
    constexpr int top[]{28,38,52,64,73};
    std::size_t line=0;
    for(std::size_t begin=0;begin<heading.size();) {
        const auto end=std::min(heading.find('\n',begin),heading.size());
        auto value=heading.substr(begin,end-begin);begin=end+1;
        if(const auto placed=value.find('\v');placed!=std::string::npos)value.erase(placed,4);
        value.erase(std::remove(value.begin(),value.end(),'\r'),value.end());
        if(firstLine(value).empty() && value.find('\t')==std::string::npos)continue;
        if(line==std::size(top))throw std::runtime_error("Unexpected Info heading");
        // The three columns of the clock spread with the wider window.
        if(line>2)for(auto tab=value.find('\t');tab!=std::string::npos && tab+3<value.size();tab=value.find('\t',tab+4))
            value.replace(tab,4,position('\t',100+(std::stoi(value.substr(tab+1,3))-72)*3/2));
        const int left=line>2?60:88;
        b.layer.text(centered(value),{left,top[line],320-left,top[line]+12});++line;
    }
    if(line!=std::size(top))throw std::runtime_error("Unexpected Info heading");
    const auto fit=[&](const std::string &text,int room) {
        if(b.layer.width(text,XeenFontSize::Normal)<=room)return text;
        if(b.layer.width(text,XeenFontSize::Reduced)>room)throw std::runtime_error("Info row too long: "+text);
        return "\x02"+text;
    };
    for(std::size_t i=0;i<rows.size();++i) {
        const int left=int(i)<lines?45:165,y=84+9*(int(i)%lines);
        const auto value=std::to_string(rows[i].value);
        b.layer.text(fit(rows[i].name,106-4-b.layer.width(value,XeenFontSize::Normal)),{left,y,left+110,y+12});
        b.layer.text("\x03r"+position('\t',0)+"\f16"+value,{left,y,left+106,y+12});
    }
    const auto &last=word(T::SpellsLast);
    b.layer.text(centered("\f33"+fit(last,230)),{45,closing,275,closing+12});
    auto shown=outer;shown.bottom=std::max(outer.bottom,original.bounds.bottom);
    return b.done(shown);
}
std::optional<MouseHint> xeenMouseHint(XeenLanguage language,const XeenFontFormat &font,const XeenKeyboard *keyboard,
        const EnhancedControls *controls,const InputContext &context,int x,int y) {
    std::string name,key,note;XeenTextRect area{};
    const auto word=[&](T id)->const std::string & {return xeenEnhancedText(language,id);};
    // What the player types for the program's key, or nothing when it has none.
    const auto typed=[&](unsigned code) {
        const bool letter=code>='a' && code<='z';
        if(keyboard)if(const auto *name=xeenContextKeySet(context))
            if(const auto set=keyboard->sets.find(name);set!=keyboard->sets.end())
                for(const auto &[from,to]:set->second.aliases)if(to==code)return std::string(1,char(xeenRussianShift(from)));
        if(keyboard && (letter || code>=0x80))return std::string();
        return std::string(1,char(letter?code-('a'-'A'):code));
    };
    if(const auto *button=controls?controls->at(x,y):nullptr) {
        name=button->name;note=button->note;
        if(!name.empty() && !button->key.empty())key=typed(static_cast<unsigned char>(button->key[0]));
        area={button->left,button->top,button->right,button->bottom};
    } else if(!context.dialog && context.mainScreen!=MainScreen::None) {
        const auto button=xeenMainScreenButtonAt(x,y,context.mainScreen);
        const auto action=xeenMainScreenClick(x,y,context.mainScreen);
        if(!button || !action)return {};
        const bool combat=context.mainScreen==MainScreen::Combat;const unsigned index=button->frame/2;
        struct Entry {T name;unsigned key;};
        constexpr Entry exploring[]{{T::Shoot,'s'},{T::Cast,'c'},{T::Rest,'r'},{T::Bash,'b'},{T::Dismiss,'d'},{T::Quests,'v'},{T::Map,'m'},{T::Info,'i'},{T::QuickReference,'q'}};
        constexpr Entry fighting[]{{T::QuickFight,'f'},{T::Cast,'c'},{T::Attack,'a'},{T::Use,'u'},{T::Run,'r'},{T::Block,'b'},{T::QuickFightOptions,'o'},{T::Info,'i'},{T::QuickReference,'q'}};
        if(index<9) {const auto &entry=(combat?fighting:exploring)[index];name=word(entry.name);key=typed(entry.key);}
        else if(index==9) {if(!std::holds_alternative<ControlPanelAction>(*action))return {};name=word(T::ControlPanel);key="Tab";}
        else {
            // In combat only the turns work.
            if(combat && index!=10 && index!=12)return {};
            constexpr T names[]{T::TurnLeft,T::Forward,T::TurnRight,T::StepLeft,T::Back,T::StepRight};
            constexpr T arrows[]{T::Left,T::Up,T::Right,T::Left,T::Down,T::Right};
            name=word(names[index-10]);
            if(index!=13 && index!=15)key=word(arrows[index-10]);
            else key=keyboard?typed(index==13?0xb0:0xb1):"Ctrl+"+word(arrows[index-10]);
        }
        area={button->x,button->y,button->x+(index==9?13:24),button->y+(index==9?10:20)};
    }
    if(name.empty())return {};
    // Dark name and red key on a small parchment tag above the button.
    const XeenTextRenderer renderer(font);
    const auto plain=[](std::string value) {return xeenLiteralText(value);};
    // Two long names do not fit together.
    if(!note.empty() && renderer.textWidth(plain(name+" "+note),XeenFontSize::Normal)+8>316)note.clear();
    const std::string second=!note.empty()?note:key.empty()?key:"("+key+")",first=second.empty()?name:name+" ";
    const int left=renderer.textWidth(plain(first),XeenFontSize::Normal),width=left+renderer.textWidth(plain(second),XeenFontSize::Normal)+8;
    constexpr int height=12;
    MouseHint hint{area.left,area.top,area.right,area.bottom,{{width,height,{}},0,0}};
    XeenTextRenderOptions options;options.originalControls=true;options.colorIndex=1;options.bounds={0,0,320,20};options.x=4;options.y=2;
    const auto draw=[&](const std::string &value,int at) {
        options.x=at;
        return renderer.render(IndexedFrame{320,20,std::vector<std::uint8_t>(320*20)},plain(value),options).pages.at(0);
    };
    const auto names=draw(first,4),keys=draw(second,4+left);
    for(int row=0;row<height;++row)for(int column=0;column<width;++column) {
        const auto at=std::size_t(row)*320+column;
        const bool edge=!row || !column || row==height-1 || column==width-1;
        hint.picture.image.pixels.push_back(edge?kTagEdge:names.pixels[at]?kTagName:keys.pixels[at]?kTagKey:row==1?kTagLight:kTag);
    }
    hint.picture.x=std::clamp(area.left+8-width,2,318-width);
    hint.picture.y=area.top>=height?area.top-height:area.bottom+1;
    return hint;
}
}
