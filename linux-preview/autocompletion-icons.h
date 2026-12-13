#pragma once

// The completion list type icons of the original, verbatim XPM data of
// PowerEditor/src/ScintillaComponent/AutoCompletion.cpp (light theme variant:
// the port has no DarkMode yet). FUNC_IMG_ID/BOX_IMG_ID values are the
// upstream registration slots; entries carry the type separator 0x1E + id.
// SPDX-License-Identifier: GPL-3.0-or-later

namespace NppAutoCompletionIcons
{
inline constexpr auto FUNC_IMG_ID = 1000;
inline constexpr auto BOX_IMG_ID = 1001;

inline constexpr const char* xpmfn[]{
	/* columns rows colors chars-per-pixel */
	"16 16 36 1 ",
	"u c None",
	"  c #131313",
	". c #252525",
	"X c #161616",
	"o c #202020",
	"O c #393939",
	"+ c #242424",
	"@ c #282828",
	"# c #4E4E4E",
	"$ c #343434",
	"% c #5B5B5B",
	"& c #5F5F5F",
	"* c #626262",
	"= c #404040",
	"- c #686868",
	"; c #434343",
	": c #464646",
	"> c #484848",
	", c #494949",
	"< c #515151",
	"1 c #929292",
	"2 c #9B9B9B",
	"3 c #636363",
	"4 c #656565",
	"5 c #AFAFAF",
	"6 c #B7B7B7",
	"7 c #757575",
	"8 c #CDCDCD",
	"9 c #858585",
	"0 c #868686",
	"q c #DDDDDD",
	"w c #E1E1E1",
	"e c #E9E9E9",
	"r c #EEEEEE",
	"t c #959595",
	"y c #F6F6F6",
	/* pixels */
	"uuuuuuuuuuuuuuuu",
	"uuuuu5o.:uuuuuuu",
	"uuuu8 $:.0uuuuuu",
	"uuuu2 uuuuuuuuuu",
	"uuu6$ 46uuuuuuuu",
	"uuuO   Ouuuuuuuu",
	"uuuu;#uuuuuuuuuu",
	"uuuu##u& 3uu<+uu",
	"uuuu#;0.@X0, >uu",
	"uuuu+>uuuoo >uuu",
	"uuuu >uuu* =uuuu",
	"uuuu 2uu, Xotuuu",
	"uuu# 4u< >9 %ouu",
	"u:,#X0uO>uu1 $ u",
	"u- +7uuuuuuuuuuu",
	"uuuuuuuuuuuuuuuu"
};

inline constexpr const char* xpmbox[]{
	/* columns rows colors chars-per-pixel */
	"16 16 33 1 ",
	"r c None",
	"  c #000000",
	". c #030303",
	"X c #101010",
	"o c #181818",
	"O c #202020",
	"+ c #282828",
	"@ c #191919",
	"# c #222222",
	"$ c #252525",
	"% c #484848",
	"& c #505050",
	"* c #606060",
	"= c #444444",
	"- c #474747",
	"; c #505050",
	": c #535353",
	"> c #565656",
	", c #979797",
	"< c #9A9A9A",
	"1 c #9F9F9F",
	"2 c #A7A7A7",
	"3 c #AFAFAF",
	"4 c #B7B7B7",
	"5 c #757575",
	"6 c #767676",
	"7 c #787878",
	"8 c #818181",
	"9 c #D7D7D7",
	"0 c #DFDFDF",
	"q c #E7E7E7",
	"w c #EFEFEF",
	"e c #979797",
	/* pixels */
	"rrrrrrrrrrrrrrrr",
	"rrrrrrrrrrrrrrrr",
	"rrre4;$  *rrrrrr",
	"r4@ $-rr6;X rrrr",
	"r1oX>rrrrr5+  rr",
	"r1*r%OrrrXO*&;rr",
	"r1*rrr==%rrr1;rr",
	"r1*rrrr$rrrr1;rr",
	"r1*rrrr$rrrr1;rr",
	"r1*rrrr$rrrr1;rr",
	"r1*rrrr$rrrr1;rr",
	"r3o<rrr$rrr8$;rr",
	"rr7#%rr$rr #;rrr",
	"rrrr,o.$.%:rrrrr",
	"rrrrrr7*7rrrrrrr",
	"rrrrrrrrrrrrrrrr"
	};
}
