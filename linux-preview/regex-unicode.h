#pragma once

// Unicode character classes for the vendored Boost regex engine. The Windows
// build selects w32_regex_traits: GetStringTypeExW classifies letters and
// decimal digits of every script, so \w matches Cyrillic, Greek, CJK and the
// other alphabets there. On Linux boost selects cpp_regex_traits instead,
// whose classification comes from std::ctype<wchar_t> of the active C++
// locale — the default "C" locale knows ASCII only. This facet supplies the
// Windows-compatible Unicode classification through Qt's Unicode tables
// without touching scintilla/, lexilla/ or boostregex.
//
// std::locale::global is process-wide, so the facet is installed only for the
// synchronous duration of one regex compile/match operation and the previous
// locale is always restored. All users of the scope serialize on one mutex:
// a background file operation can therefore never observe the temporary locale
// in the middle of another thread's restoration, nor restore it underneath an
// active regex. The mutex is recursive because a Function List parse may hold
// the scope while its individual target searches pass through the same helper.
//
// CT_CTYPE1 punctuation is not the Unicode P* category alone: the ASCII
// punctuation range still includes the mathematical/currency signs (+, $ and
// the other printable non-alphanumeric ASCII bytes). The legacy Latin-1 half
// is broader still: every U+00A1..U+00BF character carries C1_PUNCT, even when
// it is simultaneously alphabetic or a digit, as are multiplication/division.
// Soft hyphen is simultaneously C1_CNTRL and C1_PUNCT. Boost's print and graph
// queries are bit intersections over that CT_CTYPE1 value, not exclusions:
// a character with both control and punctuation bits is therefore still print
// and graph. Symbols outside that table (U+20AC, U+2116, U+2122, U+2211 and
// U+02DC among the fixed acceptance corpus) have no CT_CTYPE1 bits and are not
// print/graph merely because Unicode calls them printable.

#include "ScintillaEditBase.h"
#include "BoostRegexSearch.h"

#include <QChar>

#include <locale>
#include <mutex>

namespace NppRegexUnicode
{

constexpr unsigned c1Upper = 0x0001;
constexpr unsigned c1Lower = 0x0002;
constexpr unsigned c1Digit = 0x0004;
constexpr unsigned c1Space = 0x0008;
constexpr unsigned c1Punct = 0x0010;
constexpr unsigned c1Cntrl = 0x0020;
constexpr unsigned c1Blank = 0x0040;
constexpr unsigned c1Xdigit = 0x0080;
constexpr unsigned c1Alpha = 0x0100;
constexpr unsigned c1GraphIntersection = c1Upper | c1Lower | c1Digit | c1Punct | c1Xdigit | c1Alpha;
constexpr unsigned c1PrintIntersection = c1GraphIntersection | c1Space | c1Blank;

inline unsigned windowsCtype1(char32_t u)
{
	unsigned bits = 0;
	if (QChar::isUpper(u) || QChar::isTitleCase(u))
		bits |= c1Upper;
	if (QChar::isLower(u))
		bits |= c1Lower;
	// The Latin-1 superscripts are the historical CT_CTYPE1 digit exceptions;
	// other Unicode numeric-letter characters are not decimal digits here.
	if (QChar::isDigit(u) || u == 0x00b2 || u == 0x00b3 || u == 0x00b9)
		bits |= c1Digit;
	if (QChar::isSpace(u))
		bits |= c1Space;
	const bool asciiPunct = (u >= 0x21 && u <= 0x2f) || (u >= 0x3a && u <= 0x40)
		|| (u >= 0x5b && u <= 0x60) || (u >= 0x7b && u <= 0x7e);
	const bool latin1Punct = (u >= 0x00a1 && u <= 0x00bf) || u == 0x00d7 || u == 0x00f7;
	if (QChar::isPunct(u) || asciiPunct || latin1Punct)
		bits |= c1Punct;
	if (QChar::category(u) == QChar::Other_Control || u == 0x00ad)
		bits |= c1Cntrl;
	if (u == u' ' || u == u'\t' || u == 0x00a0)
		bits |= c1Blank;
	if ((u >= u'0' && u <= u'9') || (u >= u'a' && u <= u'f') || (u >= u'A' && u <= u'F'))
		bits |= c1Xdigit;
	if (QChar::isLetter(u))
		bits |= c1Alpha;
	return bits;
}

class UnicodeCtype final : public std::ctype<wchar_t>
{
protected:
	bool do_is(mask m, char_type c) const override
	{
		const unsigned win32 = windowsCtype1(static_cast<char32_t>(c));
		mask value = 0;
		if (win32 & c1Alpha)
			value |= alpha;
		if (win32 & c1Digit)
			value |= digit;
		if (win32 & c1Lower)
			value |= lower;
		if (win32 & c1Upper)
			value |= upper;
		if (win32 & c1Punct)
			value |= punct;
		if (win32 & c1PrintIntersection)
			value |= print;
		if (win32 & c1Space)
			value |= space;
		if (win32 & c1Cntrl)
			value |= cntrl;
		if (win32 & c1Xdigit)
			value |= xdigit;
		if (win32 & c1Blank)
			value |= blank;
		// libstdc++ defines graph as the composite alnum|punct rather than as
		// an independent bit. ORing that constant into value would make every
		// punctuation character alphanumeric. Answer the composite query before
		// the ordinary intersection instead, exactly as Boost's Win32 mask does.
		if ((m & graph) == graph && (win32 & c1GraphIntersection))
			return true;
		return (value & m) != 0;
	}

	const char_type *do_scan_is(mask m, const char_type *lo, const char_type *hi) const override
	{
		while (lo != hi && !do_is(m, *lo))
			++lo;
		return lo;
	}

	const char_type *do_scan_not(mask m, const char_type *lo, const char_type *hi) const override
	{
		while (lo != hi && do_is(m, *lo))
			++lo;
		return lo;
	}

	char_type do_toupper(char_type c) const override
	{
		const char32_t converted = QChar::toUpper(static_cast<char32_t>(c));
		return converted <= 0x10ffff ? static_cast<char_type>(converted) : c;
	}

	const char_type *do_toupper(char_type *lo, const char_type *hi) const override
	{
		for (; lo != hi; ++lo)
			*lo = do_toupper(*lo);
		return hi;
	}

	char_type do_tolower(char_type c) const override
	{
		const char32_t converted = QChar::toLower(static_cast<char32_t>(c));
		return converted <= 0x10ffff ? static_cast<char_type>(converted) : c;
	}

	const char_type *do_tolower(char_type *lo, const char_type *hi) const override
	{
		for (; lo != hi; ++lo)
			*lo = do_tolower(*lo);
		return hi;
	}

	char_type do_widen(char c) const override
	{
		return static_cast<unsigned char>(c);
	}

	const char *do_widen(const char *lo, const char *hi, char_type *dest) const override
	{
		while (lo != hi)
			*dest++ = do_widen(*lo++);
		return hi;
	}

	char do_narrow(char_type c, char dfault) const override
	{
		return c <= 0xff ? static_cast<char>(c) : dfault;
	}

	const char_type *do_narrow(const char_type *lo, const char_type *hi, char dfault, char *dest) const override
	{
		while (lo != hi)
			*dest++ = do_narrow(*lo++, dfault);
		return hi;
	}
};

class RegexUnicodeLocaleScope final
{
public:
	RegexUnicodeLocaleScope()
		: _lock(serialization()), _previous(std::locale::global(regexLocale()))
	{}
	~RegexUnicodeLocaleScope()
	{
		std::locale::global(_previous);
	}

private:
	static std::recursive_mutex &serialization()
	{
		static std::recursive_mutex mutex;
		return mutex;
	}
	static std::locale regexLocale()
	{
		static const std::locale locale(std::locale::classic(), new UnicodeCtype);
		return locale;
	}
	std::unique_lock<std::recursive_mutex> _lock;
	std::locale _previous;
};

inline bool regexMessage(ScintillaEditBase *editor, unsigned int id, uintptr_t value)
{
	if (id == SCI_REPLACETARGETRE)
		return true;
	if ((id == SCI_SEARCHNEXT || id == SCI_SEARCHPREV) && (value & SCFIND_REGEXP))
		return true;
	return id == SCI_SEARCHINTARGET
		&& (editor->send(SCI_GETSEARCHFLAGS, 0, 0) & SCFIND_REGEXP);
}

// Send one potentially regex-powered Scintilla message with the Windows
// classification active. Non-regex messages keep the ordinary process locale
// and pay no synchronization cost.
inline sptr_t send(ScintillaEditBase *editor, unsigned int id, uintptr_t value, sptr_t data)
{
	if (!regexMessage(editor, id, value))
		return editor->send(id, value, data);
	const RegexUnicodeLocaleScope unicodeClasses;
	return editor->send(id, value, data);
}

}
