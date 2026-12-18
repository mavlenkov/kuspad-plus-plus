#pragma once

// Port extension (stage 74, owner request): the built-in 1C:Enterprise (BSL,
// also OneScript) lexer. The upstream tree has no such language and neither
// Scintilla nor Lexilla may be modified, so the lexer lives entirely in the
// port: a DefaultLexer subclass over the PUBLIC lexlib base, compiled into
// the preview bridge. Self-contained: keyword recognition is Unicode-aware
// (Russian and English operators at once, any letter case, correct Cyrillic
// and Latin identifier boundaries) and needs no word lists, properties or
// IDE features — syntax highlighting only, exactly what was ordered.

#include "../scintilla/include/ILexer.h"
#include "../lexilla/lexlib/LexAccessor.h"
#include "../lexilla/lexlib/DefaultLexer.h"

namespace NppBsl
{

// Style ids of the lexer. BSL is self-contained, so the numbering is ours.
inline constexpr int SCE_BSL_DEFAULT = 0;
inline constexpr int SCE_BSL_COMMENT = 1;
inline constexpr int SCE_BSL_KEYWORD = 2;
inline constexpr int SCE_BSL_LITERAL = 3;
inline constexpr int SCE_BSL_FUNCTION = 4;
inline constexpr int SCE_BSL_STRING = 5;
inline constexpr int SCE_BSL_DATE = 6;
inline constexpr int SCE_BSL_NUMBER = 7;
inline constexpr int SCE_BSL_PREPROCESSOR = 8;
inline constexpr int SCE_BSL_ANNOTATION = 9;
inline constexpr int SCE_BSL_IDENTIFIER = 10;
inline constexpr int SCE_BSL_OPERATOR = 11;

// Russian and English operators simultaneously — the 1C compiler accepts
// both spellings in one module, so the highlighter must too. All lowercase
// UTF-8; the match is a short linear scan, exact for byte comparison.
// The complete operator set of the platform in BOTH spellings — every
// standard pair, one spelling never without the other: условные If/Если,
// циклы For/Для и While/Пока, объявления Procedure/Процедура, обработка
// Try/Попытка с Except/Исключение, асинхронность Async/Асинх и Await/Ждать,
// переход Goto/Перейти, логические And/И, Or/Или, Not/Не.
inline constexpr const char *keywords[] = {
	"addhandler", "and", "async", "await", "break", "continue", "do", "each", "else", "elsif", "enddo",
	"endfunction", "endif", "endprocedure", "endtry", "except", "execute", "export", "for", "function",
	"goto", "if", "in", "new", "not", "or", "procedure", "raise", "removehandler", "return", "then",
	"to", "try", "val", "var", "while",
	"асинх", "вызватьисключение", "возврат", "выполнить", "для", "если", "ждать", "знач", "и", "из", "или", "иначе",
	"иначеесли", "исключение", "каждого", "конецесли", "конецпопытки", "конецпроцедуры", "конеццикла",
	"конецфункции", "не", "новый", "перем", "перейти", "по", "пока", "попытка", "прервать", "продолжить",
	"добавитьобработчик", "процедура", "тогда", "удалитьобработчик", "функция", "цикл", "экспорт",
};

inline constexpr const char *literals[] = {
	"false", "null", "true", "undefined", "истина", "ложь", "неопределено",
};

// The base set of built-in functions of the platform in both spellings.
inline constexpr const char *functions[] = {
	"abs", "acos", "array", "asin", "atan", "boolean", "cos", "currentdate", "date",
	"exp", "find", "format", "int", "left", "log", "log10", "lower", "map", "max",
	"message", "mid", "min", "number", "pow", "right", "round", "sin", "sqrt",
	"strcount", "strfind", "string", "strlen", "strreplace", "structure", "tan", "title",
	"trimall", "triml", "trimr", "type", "upper", "valueisfilled", "valuelist",
	"valuetable", "valuetree", "xmlstring",
	"eval", "isblankstring", "nstr", "strtemplate",
	"year", "month", "day", "hour", "minute", "second",
	"xmlстрока", "врег", "вычислить", "год", "день", "дата", "значениезаполнено", "конецмесяца", "лев",
	"лог", "лог10", "макс", "массив", "мин", "началомесяца", "найти", "нрег", "окр",
	"прав", "соответствие", "сообщить", "списокзначений", "строка", "стрдлина",
	"месяц", "минута", "нстр", "пустаястрока", "секунда", "стрзаменить", "стрнайти",
	"стршаблон", "стрчисловхождений", "структура", "таблицазначений",
	"текущаядата", "тип", "формат", "цел", "число",
};

inline bool member(const char *const *table, size_t count, const char *word, size_t length)
{
	for (size_t i = 0; i < count; ++i)
	{
		const char *entry = table[i];
		size_t j = 0;
		for (; j < length; ++j)
			if (!entry[j] || entry[j] != word[j])
				break;
		if (j == length && entry[length] == '\0')
			return true;
	}
	return false;
}

// Identifier bytes: ASCII letters, underscore and every multibyte lead or
// continuation byte — Cyrillic (and any other script) therefore scans as one
// identifier token with correct UTF-8 boundaries.
inline bool identifierStart(unsigned char ch)
{
	return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || ch == '_' || ch >= 0x80;
}

inline bool identifierPart(unsigned char ch)
{
	return identifierStart(ch) || (ch >= '0' && ch <= '9');
}

inline size_t widthOf(unsigned char ch)
{
	// Only well-formed LEAD bytes earn a multi-byte width. A stray
	// continuation byte (0x80..0xBF) or an impossible lead (0xF8+) is a
	// single invalid byte: widening it could skip a newline or run past the
	// document, and scanning must always make byte-wise progress.
	if (ch < 0x80)
		return 1;
	if (ch < 0xC0)
		return 1;
	if (ch < 0xE0)
		return 2;
	if (ch < 0xF0)
		return 3;
	if (ch < 0xF8)
		return 4;
	return 1;
}

// The width a scan may actually advance at pos: a multi-byte sequence that
// does not fit whole before the line/document boundary is truncated and
// therefore invalid — advance a single byte instead, so the scan never
// skips the newline, never reads a token past the real line end and always
// makes progress even on corrupt input.
inline Sci_PositionU boundedWidth(unsigned char lead, Sci_PositionU pos, Sci_PositionU limit)
{
	const Sci_PositionU width = widthOf(lead);
	return (width > 1 && pos + width > limit) ? 1 : width;
}

// Case folding for the keyword match: ASCII plus the basic Cyrillic block of
// UTF-8. Uppercase А-П (U+0410..U+041F = D0 90..D0 9F) fold inside the D0
// page (second byte + 0x20), uppercase Р-Я (U+0420..U+042F = D0 A0..D0 AF)
// fold into the D1 page (D1 80..D1 8F: second byte - 0x20) because lowercase
// а-я straddles the page boundary, and Ё (D0 81) folds to ё (D1 91). Output
// stays valid UTF-8, so byte comparison against the lowercase tables is
// exact. Returns the folded length; identifiers that do not fit the buffer
// can never match a keyword, which the caller treats as a plain identifier.
inline size_t foldLowercase(Lexilla::LexAccessor &styler, Sci_PositionU start, size_t length, char *out, size_t capacity)
{
	if (length > capacity)
		return 0;
	size_t produced = 0;
	for (size_t i = 0; i < length;)
	{
		const unsigned char ch = static_cast<unsigned char>(styler[start + i]);
		if (ch == 0xD0 && i + 1 < length)
		{
			const unsigned char second = static_cast<unsigned char>(styler[start + i + 1]);
			if (second >= 0x90 && second <= 0x9F)
			{
				out[produced++] = static_cast<char>(0xD0);
				out[produced++] = static_cast<char>(second + 0x20);  // А-П -> а-п
			}
			else if (second >= 0xA0 && second <= 0xAF)
			{
				out[produced++] = static_cast<char>(0xD1);
				out[produced++] = static_cast<char>(second - 0x20);  // Р-Я -> р-я
			}
			else if (second == 0x81)
			{
				out[produced++] = static_cast<char>(0xD1);
				out[produced++] = static_cast<char>(0x91);  // Ё -> ё
			}
			else
			{
				out[produced++] = static_cast<char>(ch);
				out[produced++] = static_cast<char>(second);
			}
			i += 2;
			continue;
		}
		if (ch == 0xD1 && i + 1 < length)
		{
			// Small Cyrillic already lowercase: copy the pair unchanged.
			out[produced++] = static_cast<char>(ch);
			out[produced++] = static_cast<char>(static_cast<unsigned char>(styler[start + i + 1]));
			i += 2;
			continue;
		}
		out[produced++] = (ch >= 'A' && ch <= 'Z') ? static_cast<char>(ch + 0x20) : static_cast<char>(ch);
		++i;
	}
	return produced;
}

inline const Lexilla::LexicalClass bslClasses[] = {
	{SCE_BSL_DEFAULT, "default", "", "White space and unrecognised text"},
	{SCE_BSL_COMMENT, "comment", "", "Line comments introduced by //"},
	{SCE_BSL_KEYWORD, "keyword", "", "Russian and English operators"},
	{SCE_BSL_LITERAL, "literal", "", "True/False/Undefined/NULL literals of both spellings"},
	{SCE_BSL_FUNCTION, "function", "", "Built-in functions of the platform"},
	{SCE_BSL_STRING, "string", "", "String literals with doubled quotes and multiline continuations"},
	{SCE_BSL_DATE, "date", "", "Date literals of the yyyymmddhhmmss form"},
	{SCE_BSL_NUMBER, "number", "", "Numeric literals"},
	{SCE_BSL_PREPROCESSOR, "preprocessor", "", "#Region/#Область and conditional compilation directives"},
	{SCE_BSL_ANNOTATION, "annotation", "", "&НаКлиенте/&AtClient compilation annotations"},
	{SCE_BSL_IDENTIFIER, "identifier", "", "Ordinary identifiers"},
	{SCE_BSL_OPERATOR, "operator", "", "Operators and punctuation"},
};

class Lexer : public Lexilla::DefaultLexer
{
public:
	Lexer() : DefaultLexer("bsl", 0, bslClasses, sizeof(bslClasses) / sizeof(bslClasses[0])) {}

	void SCI_METHOD Lex(Sci_PositionU startPos, Sci_Position lengthDoc, int initStyle, Scintilla::IDocument *pAccess) override
	{
		Lexilla::LexAccessor styler(pAccess);
		const Sci_PositionU endPos = startPos + lengthDoc;
		const Sci_PositionU docLength = static_cast<Sci_PositionU>(styler.Length());
		Sci_Position line = styler.GetLine(startPos);
		// Per-line carry state, exactly one bit: line N stores whether its scan
		// ENDED inside an open string literal. The continuation decision itself
		// is NEVER taken here — a string in BSL carries onto the next line only
		// when that line's first non-blank character is '|', and that is a fact
		// of the NEXT line's own text. Therefore the decision is made when the
		// continuation line itself is scanned: the carry of line N never depends
		// on the content of line N+1, so editing the continuation mark re-lexes
		// exactly the edited line forward — Scintilla's usual incremental
		// propagation, no stale state, no full-document restyle per character.
		bool openAtLineEnd = line > 0 && styler.GetLineState(line - 1) == 1;
		Sci_PositionU pos = static_cast<Sci_PositionU>(styler.LineStart(line));
		int state = SCE_BSL_DEFAULT;
		styler.StartAt(pos);
		styler.StartSegment(pos);

		auto colourBefore = [&](Sci_PositionU at, int style) {
			// ColourTo takes an inclusive end where -1 means an empty range,
			// and the styling cursor only ever moves forward — so the signed
			// at-1 must be passed exactly, never clamped to 0: clamping would
			// colour byte 0 twice and desynchronise the style stream.
			// The upper side is clamped to the range end instead: a truncated
			// multi-byte character at the buffer end advances the scan past the
			// document, and ColourTo rightfully rejects painting past Length().
			const Sci_PositionU clamped = at > endPos ? endPos : at;
			styler.ColourTo(static_cast<Sci_PositionU>(static_cast<Sci_Position>(clamped) - 1), style);
		};
		auto switchState = [&](int next, Sci_PositionU at) {
			if (next == state)
				return;
			colourBefore(at, state);
			styler.StartSegment(at);
			state = next;
		};

		bool inString = false;
		bool lineStartPending = true;  // continuation of this line not resolved yet
		while (pos < endPos)
		{
			const Sci_PositionU lineEnd = static_cast<Sci_PositionU>(styler.LineEnd(line));
			if (lineStartPending)
			{
				lineStartPending = false;
				inString = false;
				if (openAtLineEnd)
				{
					// The previous line ended inside an open string. This line
					// continues it ONLY when its own first non-blank character is
					// the continuation mark '|'; the scan is bounded by this line's
					// end, so a trailing blank-only line at end of document can
					// never loop (a look-ahead past the buffer end would answer
					// blanks forever).
					Sci_PositionU scan = pos;
					while (scan < lineEnd)
					{
						const unsigned char blank = static_cast<unsigned char>(styler[scan]);
						if (blank != ' ' && blank != '\t')
							break;
						++scan;
					}
					if (scan < lineEnd && static_cast<unsigned char>(styler[scan]) == '|')
					{
						inString = true;
						// Leading blanks and the mark itself are part of the
						// continued literal's surface.
						switchState(SCE_BSL_STRING, pos);
						pos = scan + 1;
					}
					// Without the mark the literal ended unterminated at the
					// previous line end; this line scans as ordinary code.
				}
				if (!inString && state != SCE_BSL_DEFAULT)
					// Only a string literal ever carries across a line in BSL, so any
					// non-default machine state at a line start is a leftover of the
					// previous line — an open literal whose continuation this line
					// did not confirm, or a line comment that ran into the newline.
					// Without the reset the leading whitespace of this very line
					// would inherit that foreign style. The switch at the exact
					// segment start paints nothing.
					switchState(SCE_BSL_DEFAULT, pos);
				if (pos >= endPos)
					break;
			}
			if (pos >= lineEnd)
			{
				// The newline bytes themselves keep the current segment; then the
				// carry state of this FULLY scanned line is committed and the scan
				// resumes at the start of the next one.
				const Sci_PositionU nextStart = static_cast<Sci_PositionU>(styler.LineStart(line + 1));
				const Sci_PositionU painted = nextStart < endPos ? nextStart : endPos;
				colourBefore(painted, state);
				styler.SetLineState(line, inString ? 1 : 0);
				openAtLineEnd = inString;
				++line;
				pos = nextStart;
				lineStartPending = true;
				if (pos < endPos)
					styler.StartSegment(pos);
				continue;
			}

			const unsigned char ch = static_cast<unsigned char>(styler[pos]);
			if (inString)
			{
				// "" is an escaped quote, a lone " closes the literal.
				if (ch == '"')
				{
					if (static_cast<unsigned char>(styler.SafeGetCharAt(pos + 1)) == '"')
					{
						pos += 2;
						continue;
					}
					++pos;
					inString = false;
					switchState(SCE_BSL_DEFAULT, pos);
					continue;
				}
				pos += boundedWidth(ch, pos, lineEnd);
				continue;
			}

			if (ch == '/' && static_cast<unsigned char>(styler.SafeGetCharAt(pos + 1)) == '/')
			{
				switchState(SCE_BSL_COMMENT, pos);
				pos = lineEnd;
				continue;
			}
			if (ch == '"')
			{
				switchState(SCE_BSL_STRING, pos);
				inString = true;
				++pos;
				continue;
			}
			if (ch == '\'')
			{
				// Date literals are the only single-quoted tokens of BSL and
				// never cross a line.
				switchState(SCE_BSL_DATE, pos);
				++pos;
				while (pos < lineEnd && styler[pos] != '\'')
					++pos;
				if (pos < lineEnd)
					++pos;
				switchState(SCE_BSL_DEFAULT, pos);
				continue;
			}
			if (ch == '#')
			{
				switchState(SCE_BSL_PREPROCESSOR, pos);
				++pos;
				while (pos < lineEnd && identifierPart(static_cast<unsigned char>(styler[pos])))
					pos += boundedWidth(static_cast<unsigned char>(styler[pos]), pos, lineEnd);
				switchState(SCE_BSL_DEFAULT, pos);
				continue;
			}
			if (ch == '&')
			{
				switchState(SCE_BSL_ANNOTATION, pos);
				++pos;
				while (pos < lineEnd && identifierPart(static_cast<unsigned char>(styler[pos])))
					pos += boundedWidth(static_cast<unsigned char>(styler[pos]), pos, lineEnd);
				switchState(SCE_BSL_DEFAULT, pos);
				continue;
			}
			if (ch >= '0' && ch <= '9')
			{
				switchState(SCE_BSL_NUMBER, pos);
				++pos;
				while (pos < lineEnd)
				{
					const unsigned char d = static_cast<unsigned char>(styler[pos]);
					const unsigned char next = static_cast<unsigned char>(styler.SafeGetCharAt(pos + 1));
					if ((d >= '0' && d <= '9') || (d == '.' && next >= '0' && next <= '9'))
						++pos;
					else
						break;
				}
				switchState(SCE_BSL_DEFAULT, pos);
				continue;
			}
			if (identifierStart(ch))
			{
				const Sci_PositionU wordStart = pos;
				while (pos < lineEnd && identifierPart(static_cast<unsigned char>(styler[pos])))
					pos += boundedWidth(static_cast<unsigned char>(styler[pos]), pos, lineEnd);
				const size_t length = static_cast<size_t>(pos - wordStart);
				char folded[192];
				const size_t foldedLength = foldLowercase(styler, wordStart, length, folded, sizeof(folded));
				int kind = SCE_BSL_IDENTIFIER;
				if (foldedLength)
				{
					if (member(keywords, sizeof(keywords) / sizeof(keywords[0]), folded, foldedLength))
						kind = SCE_BSL_KEYWORD;
					else if (member(literals, sizeof(literals) / sizeof(literals[0]), folded, foldedLength))
						kind = SCE_BSL_LITERAL;
					else if (member(functions, sizeof(functions) / sizeof(functions[0]), folded, foldedLength))
						kind = SCE_BSL_FUNCTION;
				}
				switchState(kind, wordStart);
				switchState(SCE_BSL_DEFAULT, pos);
				continue;
			}
			if (ch == '+' || ch == '-' || ch == '*' || ch == '/' || ch == '=' || ch == '<' || ch == '>' ||
				ch == '(' || ch == ')' || ch == '[' || ch == ']' || ch == ',' || ch == ';' || ch == ':' ||
				ch == '.' || ch == '?' || ch == '%')
			{
				switchState(SCE_BSL_OPERATOR, pos);
				++pos;
				switchState(SCE_BSL_DEFAULT, pos);
				continue;
			}
			pos += boundedWidth(ch, pos, lineEnd);
		}

		// Tail: commit whatever the range ended with. The line state is written
		// ONLY for lines fully scanned inside this range — a line the range
		// leaves unfinished keeps its previous state until a later pass scans
		// it whole, so no state of an unprocessed line is ever published.
		if (static_cast<Sci_Position>(endPos) > static_cast<Sci_Position>(styler.GetStartSegment()))
			colourBefore(endPos, state);
		if (pos >= static_cast<Sci_PositionU>(styler.LineEnd(line)) && endPos <= docLength)
			if (static_cast<Sci_PositionU>(styler.LineStart(line)) < endPos)
				styler.SetLineState(line, inString ? 1 : 0);
		styler.Flush();
		(void)initStyle;
	}
	// Region/conditional folding and query-parser constructs are deliberately
	// NOT part of the stage — the order covers highlighting only.
};

inline Scintilla::ILexer5 *createLexer()
{
	return new Lexer();
}

}
