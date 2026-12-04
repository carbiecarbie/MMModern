#include "games/xeen/XeenServiceEconomy.h"
#include "games/xeen/XeenMerchantTables.h"
#include <algorithm>
#include <memory>
#include <stdexcept>
namespace mmodern {
namespace {
bool within(unsigned value,merchant::Interval range,unsigned offset=0) noexcept { return value>=range.lo+offset && value<=range.hi+offset; }
bool empty(const XeenItem &i) noexcept { return !i.material && !i.id && !i.state && !i.frame; }
bool materialPossible(unsigned level,unsigned value) noexcept {
	if(level==1)return value==0;
	const auto column=level-2;
	if(within(value,merchant::material[0][column],36) || within(value,merchant::material[1][column],45))return true;
	for(unsigned row=0;row<6;++row)if(within(value,merchant::elements[row][column],merchant::elementOffsets[row]))return true;
	for(unsigned row=0;row<10;++row)if(within(value,merchant::attributes[row][column],58+merchant::attributeOffsets[row]))return true;
	return false;
}
constexpr unsigned index(unsigned w,unsigned a,unsigned x,unsigned m) noexcept { return ((w*9+a)*9+x)*9+m; }
bool anyPossible(unsigned level,unsigned category) noexcept {
	return (category!=2 || level>1) && (category!=3 || level<6);
}
std::array<unsigned,4> shape(const XeenMerchantWares::Shop &shop) {
	std::array<unsigned,4> lengths{};
	for(unsigned category=0;category<4;++category) {
		bool tail=false;
		for(unsigned slot=0;slot<9;++slot) {
			const auto &item=shop[category][slot];
			if(!item.id) {
				if(!empty(item))throw std::invalid_argument("Invalid merchant empty record");
				tail=true;continue;
			}
			if(tail || slot>=8 || item.frame || (item.state&0xc0))
				throw std::invalid_argument("Invalid merchant occupied prefix");
			++lengths[category];
		}
	}
	return lengths;
}
bool completeShop(const XeenMerchantWares::Shop &stock,unsigned side,unsigned shop) {
	const auto lengths=shape(stock);
	std::array<bool,6561> current{},next{};current[0]=true;
	for(unsigned band=0;band<4;++band)for(unsigned call=0;call<merchant::counts[side][band][shop];++call) {
		next.fill(false);const auto level=merchant::level(side,shop,band);
		for(unsigned w=0;w<=lengths[0];++w)for(unsigned a=0;a<=lengths[1];++a)
		for(unsigned x=0;x<=lengths[2];++x)for(unsigned m=0;m<=lengths[3];++m) {
			std::array<unsigned,4> consumed{{w,a,x,m}};
			if(!current[index(w,a,x,m)])continue;
			for(unsigned category=0;category<4;++category) {
				const unsigned count=consumed[category];
				if(count==8) { if(anyPossible(level,category))next[index(w,a,x,m)]=true; }
				else if(count<lengths[category] && xeenPossibleMerchantItem(level,category,stock[category][count])) {
					++consumed[category];next[index(consumed[0],consumed[1],consumed[2],consumed[3])]=true;--consumed[category];
				}
			}
		}
		current=next;
	}
	return current[index(lengths[0],lengths[1],lengths[2],lengths[3])];
}
bool purchaseDepletedShop(const XeenMerchantWares::Shop &stock,unsigned side,unsigned shop) {
    const auto lengths=shape(stock);
    constexpr unsigned drawCount = 20;
    static_assert([] {
        for (unsigned s = 0; s < 2; ++s) for (unsigned p = 0; p < 4; ++p) {
            unsigned total = 0;
            for (const auto &band : merchant::counts[s]) total += band[p];
            if (total != drawCount) return false;
        }
        return true;
    }());
    using Cursor = std::uint8_t;
    constexpr Cursor unreachable = drawCount + 1;
    std::array<unsigned, 5> bandEnds{};
    for (unsigned band = 0; band < 4; ++band)
        bandEnds[band + 1] = bandEnds[band] + merchant::counts[side][band][shop];

    // From each cursor, jump to just after the first draw that could have
    // produced this record. Missing draws can be skipped across any band.
    std::array<std::array<std::array<Cursor, unreachable + 1>, 8>, 4> afterMatch;
    for (unsigned category = 0; category < 4; ++category) {
        for (unsigned slot = 0; slot < lengths[category]; ++slot) {
            auto &after = afterMatch[category][slot];
            after[unreachable] = after[drawCount] = unreachable;
            for (unsigned end = 4; end > 0; --end) {
                const auto first = bandEnds[end - 1], last = bandEnds[end];
                if (first == last) continue;
                const auto level = merchant::level(side, shop, end - 1);
                if (xeenPossibleMerchantItem(level, category, stock[category][slot])) {
                    for (unsigned cursor = first; cursor < last; ++cursor) after[cursor] = cursor + 1;
                } else {
                    std::fill(after.begin() + first, after.begin() + last, after[last]);
                }
            }
        }
    }

    // An earlier cursor for a prefix tuple can skip to every later cursor
    // for that tuple. Consider each category as the last retained draw and
    // keep just the earliest cursor for all four ordered prefixes together.
    std::array<Cursor, 6561> earliest;
    earliest[0] = 0;
    for (unsigned w = 0; w <= lengths[0]; ++w) for (unsigned a = 0; a <= lengths[1]; ++a)
    for (unsigned x = 0; x <= lengths[2]; ++x) for (unsigned m = 0; m <= lengths[3]; ++m) {
        const auto state = index(w, a, x, m);
        if (state == 0) continue;
        Cursor after = unreachable;
        if (w) after = std::min(after, afterMatch[0][w - 1][earliest[state - index(1, 0, 0, 0)]]);
        if (a) after = std::min(after, afterMatch[1][a - 1][earliest[state - index(0, 1, 0, 0)]]);
        if (x) after = std::min(after, afterMatch[2][x - 1][earliest[state - index(0, 0, 1, 0)]]);
        if (m) after = std::min(after, afterMatch[3][m - 1][earliest[state - index(0, 0, 0, 1)]]);
        earliest[state] = after;
    }
    return earliest[index(lengths[0], lengths[1], lengths[2], lengths[3])] != unreachable;
}
}
bool xeenPossibleMerchantItem(unsigned level,unsigned category,const XeenItem &item) noexcept {
	if(level<1 || level>6 || category>3 || item.frame || !item.id)return false;
	if(category==3) {
		// Stored v13 stock includes pre-correction 1..2 charges. Generation
		// itself produces 3..10; restoring stock never regenerates it.
		return level<6 && item.material>=1 && item.material<=9 && item.state>=1 && item.state<=10 &&
			within(item.id,merchant::specials[level-1]);
	}
	if(category==2 && level==1)return false;
	const unsigned maximum=category==0?(level==6?29:33):category==1?(level==1?7:13):10;
	if(item.id>maximum || (category==0?(item.state>6 || (level==1 && item.state)):bool(item.state)))return false;
	return materialPossible(level,item.material);
}
void xeenValidateMerchantWares(const XeenMerchantWares &wares) {
	const auto require=[](bool value) { if(!value)throw std::invalid_argument("Invalid generated merchant wares"); };
	// Two fixed sets of 9^4 consumed-prefix states. No draw, allocation,
	// history search or serialized generation metadata is involved.
	for(unsigned side=0;side<2;++side)for(unsigned shop=0;shop<4;++shop) {
		require(completeShop(wares[side][shop],side,shop));
	}
}
void xeenValidateCurrentServiceEconomy(const XeenServiceEconomy &economy) {

	for(unsigned side=0;side<2;++side)for(unsigned shop=0;shop<4;++shop) {
		const bool valid=purchaseDepletedShop(economy.wares[side][shop],side,shop);
		if(!valid)throw std::invalid_argument("Invalid current merchant economy");
	}
}
std::uint32_t xeenBankInterest(std::uint32_t balance) noexcept { return static_cast<std::uint32_t>(std::uint64_t(balance)+balance/100); }
XeenBankBalances xeenPrepareBankInterest(const XeenBankBalances &before) noexcept {
	XeenBankBalances after;after.gold=xeenBankInterest(before.gold);after.gems=xeenBankInterest(before.gems);return after;
}
}
