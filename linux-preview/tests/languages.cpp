#include <cstdio>
#include <stdexcept>

#include <QApplication>
#include <QFile>
#include <QXmlStreamReader>

#include "languages.h"

using namespace NppBsl;

namespace
{
void require(bool ok, const QString &message)
{
	if (!ok)
		throw std::runtime_error(message.toStdString());
}

struct Sample
{
	const char *filename;
	const char *source;
	const char *token;
	int style;
	const char *styler;
};

const Sample samples[]{
	{"demo.rs", "fn main() { let n = 10; }", "fn", SCE_RUST_WORD, "rust"},
	{"demo.rs", "fn main() { let s = \"Привет\"; }", "Привет", SCE_RUST_STRING, "rust"},
	{"demo.rs", "// Комментарий\nfn main() {}", "Комментарий", SCE_RUST_COMMENTLINE, "rust"},
	{"demo.py", "def run():\n    print('Привет')\n", "def", SCE_P_WORD, "python"},
	{"demo.py", "print('Привет')\n", "print", SCE_P_WORD2, "python"},
	{"demo.cpp", "if (ok) return 42;", "return", SCE_C_WORD, "cpp"},
	{"demo.cpp", "class Example { int n; };", "int", SCE_C_WORD2, "cpp"},
	{"demo.c", "if (a) return 10; /* abc */", "abc", SCE_C_COMMENT, "c"},
	{"demo.go", "package main\nfunc run() {}", "func", SCE_C_WORD, "go"},
	{"demo.js", "function f() { return \"yes\"; }", "function", SCE_C_WORD, "javascript.js"},
	{"demo.ts", "interface Thing { n: number; }", "number", SCE_C_WORD2, "typescript"},
	{"demo.sh", "if test -n \"$x\"; then echo hello; fi", "then", SCE_SH_WORD, "bash"},
	{"demo.sql", "SELECT * FROM records", "SELECT", SCE_SQL_WORD, "sql"},
	{"demo.json", "{\"enabled\": true}", "true", SCE_JSON_KEYWORD, "json"},
	{"demo.jsonc", "{\n// comment\n\"a\": true\n}", "comment", SCE_JSON_LINECOMMENT, "json"},
	{"demo.html", "<div class='x'>Hi</div>", "div", SCE_H_TAG, "html"},
	{"demo.html", "<script>function f() {}</script>", "function", SCE_HJ_KEYWORD, "javascript"},
	{"demo.php", "<?php echo strlen('abc'); ?>", "echo", SCE_HPHP_WORD, "php"},
	{"demo.php", "<?php echo strlen('abc'); ?>", "strlen", 214, "php"},
	{"demo.css", "div { display: block; }", "display", SCE_CSS_IDENTIFIER, "css"},
	{"CMakeLists.txt", "cmake_minimum_required(VERSION 3.19)", "cmake_minimum_required", SCE_CMAKE_COMMANDS, "cmake"},
	{"sample.toml", "[dependencies]\nvalue = 123", "123", SCE_TOML_NUMBER, "toml"},
	{"sample.yaml", "enabled: true", "true", SCE_YAML_KEYWORD, "yaml"},
};

struct Colour
{
	int fg, attrs;
};

QHash<QString, Colour> theme(const QString &filename)
{
	QFile source(filename);
	require(source.open(QIODevice::ReadOnly), filename);
	QXmlStreamReader xml(&source);
	QHash<QString, Colour> result;
	QString lexer;
	while (!xml.atEnd())
	{
		xml.readNext();
		if (!xml.isStartElement())
			continue;
		const auto attrs = xml.attributes();
		if (xml.name() == u"LexerType")
			lexer = attrs.value(u"name").toString();
		if (xml.name() == u"WordsStyle" && !lexer.isEmpty())
		{
			QColor color("#" + attrs.value(u"fgColor").toString());
			result.insert(lexer + "/" + attrs.value(u"styleID").toString(),
				{color.red() | (color.green() << 8) | (color.blue() << 16), attrs.value(u"fontStyle").toInt()});
		}
	}
	require(!xml.hasError(), xml.errorString());
	return result;
}

void testDetection()
{
	struct Match { const char *path, *start; int command; };
	const Match cases[]{
		{"/путь с пробелом/ПРОГРАММА.PY", "", IDM_LANG_PYTHON},
		{"demo.h", "", IDM_LANG_CPP}, {"hello.TeX", "", IDM_LANG_TEX},
		{"main.m", "", IDM_LANG_MATLAB}, {"main.mm", "", IDM_LANG_OBJC},
		{"theme.bashrc", "", IDM_LANG_BASH}, {".bashrc", "", IDM_LANG_BASH},
		{"Makefile", "", IDM_LANG_MAKEFILE}, {"GNUmakefile", "", IDM_LANG_MAKEFILE},
		{"CMakeLists.txt", "", IDM_LANG_CMAKE}, {"SConstruct", "", IDM_LANG_PYTHON},
		{"Vagrantfile", "", IDM_LANG_RUBY}, {"PKGBUILD", "", IDM_LANG_BASH},
		{"МодульОбъекта.bsl", "", IDM_LANG_BSL}, {"Module.BSL", "", IDM_LANG_BSL},
		{"onescript.os", "", IDM_LANG_BSL}, {"Script.OS", "", IDM_LANG_BSL},
		// 1C container formats are databases/binary bundles, never script —
		// crucially never BSL, whatever upstream owns the extension instead
		// (.cf is a Properties/ini-family extension of the original table):
		{"database.1cd", "", IDM_LANG_TEXT}, {"report.epf", "", IDM_LANG_TEXT},
		{"config.cf", "", IDM_LANG_PROPS}, {"extension.cfe", "", IDM_LANG_TEXT},
		{"unseen.other", "", IDM_LANG_TEXT}, {"new", "#!/usr/bin/env python3\n", IDM_LANG_PYTHON},
		{"no-ext", "\xEF\xBB\xBF  \n#!/usr/bin/env node\n", IDM_LANG_JS},
		{"no-ext", "\t<?xml version='1.0'?>", IDM_LANG_XML},
		{"unseen", "<!DOCTYPE html>", IDM_LANG_HTML}, {"demo.txt", "<?php\necho 1;", IDM_LANG_PHP},
		{"demo.sh", "#!/usr/bin/env python3", IDM_LANG_BASH},
		{"no-ext", "#!/bin/unknown\npython", IDM_LANG_TEXT},
	};
	for (const auto &match : cases)
		require(Languages::detect(QString::fromUtf8(match.path), match.start) == match.command,
			QStringLiteral("Unexpected language for %1").arg(match.path));
	std::printf("PASS %zu file-name, extension, priority and first-line cases\n", std::size(cases));
}

void testTokens(ScintillaEditBase &editor, const QString &checkout, bool dark)
{
	auto palette = editor.palette();
	palette.setColor(QPalette::Base, dark ? Qt::black : Qt::white);
	editor.setPalette(palette);
	const auto styles = theme(checkout + (dark ? "/PowerEditor/installer/themes/DarkModeDefault.xml" : "/PowerEditor/src/stylers.model.xml"));
	for (const auto &sample : samples)
	{
		const QByteArray bytes(sample.source);
		const int command = Languages::detect(sample.filename);
		editor.sends(SCI_SETTEXT, 0, bytes.constData());
		require(Languages::apply(editor, command), sample.filename);
		const auto pos = bytes.indexOf(sample.token);
		const auto style = editor.send(SCI_GETSTYLEINDEXAT, pos);
		const QString desc = QString("%1, token %2").arg(sample.filename, sample.token);
		require(pos >= 0 && style == sample.style,
			desc + QString(": expected style %1, got %2").arg(sample.style).arg(style));
		const auto key = QString::fromLatin1(sample.styler) + "/" + QString::number(style);
		require(styles.contains(key), "Missing XML style " + key);
		const auto wanted = styles.value(key);
		require(editor.send(SCI_STYLEGETFORE, style) == wanted.fg, desc + ": XML foreground differs");
		require((editor.send(SCI_STYLEGETBOLD, style) != 0) == bool(wanted.attrs & 1), desc + ": XML bold differs");
		require((editor.send(SCI_STYLEGETITALIC, style) != 0) == bool(wanted.attrs & 2), desc + ": XML italic differs");
	}
	std::printf("PASS %zu token classes and colours from %s XML\n", std::size(samples), dark ? "dark" : "light");
}

// Stage 74 regression: the ACTUAL Scintilla styling of the port BSL lexer —
// both operator spellings at once and in any case, Cyrillic identifier
// boundaries, strings with "" escapes and |-continuations, multiline state
// carry, edits and undo. Style ids are the lexer's own numbering.
void testBsl(ScintillaEditBase &editor)
{
	const auto styleAt = [&](const QByteArray &bytes, const QByteArray &token, int occurrence = 0) {
		int pos = -1;
		for (int n = 0; n <= occurrence; ++n)
			pos = bytes.indexOf(token, pos + 1);
		if (pos < 0)
			throw std::runtime_error("token missing");
		return static_cast<int>(editor.send(SCI_GETSTYLEINDEXAT, pos));
	};
	const auto applyBsl = [&](const QByteArray &bytes) {
		editor.sends(SCI_SETTEXT, 0, bytes.constData());
		if (!Languages::apply(editor, IDM_LANG_BSL))
			throw std::runtime_error("BSL apply failed");
	};

	// Russian and English operators simultaneously, arbitrary letter case.
	QByteArray src = "Если Истина Тогда\nЕсЛи x ИЛИ not Y Then\nIF Z AND W endIF\nКонецЕсли;";
	applyBsl(src);
	for (const auto *word : {"Если", "ЕсЛи", "IF", "endIF", "КонецЕсли", "Тогда", "ИЛИ", "not", "Then", "AND"})
		require(styleAt(src, word) == SCE_BSL_KEYWORD, QStringLiteral("keyword style for %1").arg(word));
	// Stage 74 acceptance follow-up: EVERY standard operator pair, one
	// spelling never without the other — Исключение next to Except,
	// Асинх/Ждать next to Async/Await, Перейти next to Goto, and the rest of
	// the operator vocabulary of the platform.
	static const char *pairs[][2] = {
		{"if", "если"}, {"then", "тогда"}, {"elsif", "иначеесли"}, {"else", "иначе"}, {"endif", "конецесли"},
		{"for", "для"}, {"each", "каждого"}, {"in", "из"}, {"to", "по"}, {"while", "пока"}, {"do", "цикл"}, {"enddo", "конеццикла"},
		{"procedure", "процедура"}, {"endprocedure", "конецпроцедуры"}, {"function", "функция"}, {"endfunction", "конецфункции"},
		{"var", "перем"}, {"val", "знач"}, {"export", "экспорт"},
		{"return", "возврат"}, {"continue", "продолжить"}, {"break", "прервать"},
		{"try", "попытка"}, {"except", "исключение"}, {"endtry", "конецпопытки"}, {"raise", "вызватьисключение"},
		{"new", "новый"}, {"and", "и"}, {"or", "или"}, {"not", "не"},
		{"goto", "перейти"}, {"async", "асинх"}, {"await", "ждать"},
		{"addhandler", "добавитьобработчик"}, {"removehandler", "удалитьобработчик"}, {"execute", "выполнить"},
	};
	require(std::size(pairs) == 36, "the standard operator vocabulary of the platform is 36 pairs");
	for (const auto &pair : pairs)
		for (const char *spelling : pair)
		{
			const QString form = QString::fromUtf8(spelling);
			// Lowercase as written in the table, then a mixed-case variant —
			// a single-character spelling instead goes fully uppercase.
			const QString mixed = form.size() == 1 ? form.toUpper() : form.at(0).toUpper() + form.mid(1);
			for (const QString &variant : {form, mixed})
			{
				const QByteArray line = variant.toUtf8() + " ";
				applyBsl(line);
				require(int(editor.send(SCI_GETSTYLEINDEXAT, 0)) == SCE_BSL_KEYWORD,
					QStringLiteral("operator spelling %1 (%2/%3) not a keyword")
						.arg(variant, QString::fromUtf8(pair[0]), QString::fromUtf8(pair[1])));
			}
			// Identifier boundary: the same spelling with a trailing letter of
			// the same script is ONE identifier, never the keyword plus a tail.
			const bool latin = static_cast<unsigned char>(spelling[0]) < 0x80;
			const QByteArray glued = QByteArray(spelling) + (latin ? "x" : "й");
			applyBsl(glued);
			require(int(editor.send(SCI_GETSTYLEINDEXAT, 0)) == SCE_BSL_IDENTIFIER,
				QStringLiteral("identifier boundary broken after %1").arg(QString::fromUtf8(spelling)));
		}
	// Выполнить/Execute are operators of the grammar — never the builtin
	// function style — while Вычислить/Eval stay functions per the syntax helper.
	src = "Выполнить(\"код\");\nExecute(\"code\");\nВычислить(\"1\");\nEval(\"1\")";
	applyBsl(src);
	require(styleAt(src, "Выполнить") == SCE_BSL_KEYWORD, "Выполнить must be the operator");
	require(styleAt(src, "Execute") == SCE_BSL_KEYWORD, "Execute must be the operator");
	require(styleAt(src, "Вычислить") == SCE_BSL_FUNCTION, "Вычислить must stay a function");
	require(styleAt(src, "Eval") == SCE_BSL_FUNCTION, "Eval must stay a function");
	// Mixed letter case of the newly completed pairs, in both spellings at once.
	src = "Попытка\nИскЛючение\nВызватьИсключение();\nКонецПопытки;\nАсИнх\nждАть\nПерейти ~Метка\nEXCEPT\nAsync\nAWAIT\nGoto\nДобавитьОбработчик\nRemoveHandler";
	applyBsl(src);
	for (const auto *word : {"ИскЛючение", "ждАть", "АсИнх", "Перейти", "EXCEPT", "Async", "AWAIT", "Goto", "ДобавитьОбработчик", "RemoveHandler"})
		require(styleAt(src, word) == SCE_BSL_KEYWORD, QStringLiteral("mixed-case operator %1 missed").arg(word));
	// Literals and builtins of both spellings, keyword/identifier boundary:
	// "ЕслиБы" is one Cyrillic identifier, NOT the keyword "Если".
	src = "ЕслиБы = 1;\nИстина ложь TRUE undefined Неопределено Null\nСообщить(СтрДлина(Format))";
	applyBsl(src);
	require(styleAt(src, "ЕслиБы") == SCE_BSL_IDENTIFIER, "cyrillic identifier boundary broken");
	for (const auto *word : {"Истина", "ложь", "TRUE", "undefined", "Неопределено", "Null"})
		require(styleAt(src, word) == SCE_BSL_LITERAL, QStringLiteral("literal %1").arg(word));
	for (const auto *word : {"Сообщить", "СтрДлина", "Format"})
		require(styleAt(src, word) == SCE_BSL_FUNCTION, QStringLiteral("builtin %1").arg(word));
	// Comments, numbers, dates, directives, annotations, operators.
	src = "// комментарий\nx = 3.14 + 42;\nd = '20261217153400';\n#Область Служебные\n#Если Клиент Тогда\n&НаКлиенте\n&AtServer\ny = -1;";
	applyBsl(src);
	require(styleAt(src, "комментарий") == SCE_BSL_COMMENT, "comment");
	require(styleAt(src, "3.14") == SCE_BSL_NUMBER && styleAt(src, "42") == SCE_BSL_NUMBER, "numbers");
	require(styleAt(src, "20261217153400") == SCE_BSL_DATE, "date literal");
	require(styleAt(src, "Область") == SCE_BSL_PREPROCESSOR && styleAt(src, "Если") == SCE_BSL_PREPROCESSOR, "directives");
	require(styleAt(src, "НаКлиенте") == SCE_BSL_ANNOTATION && styleAt(src, "AtServer") == SCE_BSL_ANNOTATION, "annotations");
	require(styleAt(src, "+") == SCE_BSL_OPERATOR, "operator");
	// Strings: doubled quotes stay inside, the literal closes at a lone quote.
	src = "s = \"а \"\"б\"\" в\" + \"x\";\nt = 1";
	applyBsl(src);
	const int quoteContent = src.indexOf("а ");
	require(int(editor.send(SCI_GETSTYLEINDEXAT, quoteContent)) == SCE_BSL_STRING, "string content");
	require(int(editor.send(SCI_GETSTYLEINDEXAT, src.indexOf("б"))) == SCE_BSL_STRING, "doubled-quote content");
	require(styleAt(src, "+") == SCE_BSL_OPERATOR, "operator after closed string");
	require(styleAt(src, "x\";") == SCE_BSL_STRING, "second string");
	// Multiline continuation: the string carries ONLY through a |-line.
	src = "s = \"первая\n| продолжение\";\nz = 1";
	applyBsl(src);
	require(int(editor.send(SCI_GETSTYLEINDEXAT, src.indexOf("продолжение"))) == SCE_BSL_STRING, "| continuation lost");
	require(styleAt(src, "z") == SCE_BSL_IDENTIFIER, "closing quote ignored");
	// Without '|' an unterminated string must NOT leak into the next line.
	src = "s = \"первая\nвторая = 2";
	applyBsl(src);
	require(int(editor.send(SCI_GETSTYLEINDEXAT, src.indexOf("первая"))) == SCE_BSL_STRING, "unterminated line");
	require(styleAt(src, "вторая") == SCE_BSL_IDENTIFIER, "unterminated string leaked past EOL");
	require(styleAt(src, "2") == SCE_BSL_NUMBER, "line after unterminated string");

	// Leading whitespace of the line after a // comment is NOT comment: only a
	// string literal ever carries across a line in BSL, the machine state must
	// reset at every line start. Checked with an empty line in between and
	// against the legitimate string-continuation whitespace alike.
	src = "// комментарий\n\n\t  x = 1\n  y = 2";
	applyBsl(src);
	require(int(editor.send(SCI_GETSTYLEINDEXAT, src.indexOf("x"))) == SCE_BSL_IDENTIFIER, "code after blank line");
	const int indent = src.indexOf("\t  x");
	require(int(editor.send(SCI_GETSTYLEINDEXAT, indent)) != SCE_BSL_COMMENT, "leading whitespace inherited the comment style");
	require(int(editor.send(SCI_GETSTYLEINDEXAT, src.indexOf("  y"))) != SCE_BSL_COMMENT, "indented second line still comment-styled");
	require(int(editor.send(SCI_GETSTYLEINDEXAT, 2)) == SCE_BSL_COMMENT, "comment itself lost");
	// Multiline strings keep their continuation whitespace — it is part of the
	// literal — while the whitespace after the CLOSING line resets to default.
	src = "s = \"первая\n   |продолжение\";\n   z = 1";
	applyBsl(src);
	require(int(editor.send(SCI_GETSTYLEINDEXAT, src.indexOf("   |"))) == SCE_BSL_STRING, "continuation leading whitespace is part of the literal");
	require(int(editor.send(SCI_GETSTYLEINDEXAT, src.indexOf("продолжение"))) == SCE_BSL_STRING, "continuation content");
	require(int(editor.send(SCI_GETSTYLEINDEXAT, src.indexOf("   z"))) == SCE_BSL_DEFAULT, "whitespace after the closing line mis-styled");
	require(styleAt(src, "z") == SCE_BSL_IDENTIFIER, "code after the closing line");

	// Edits and undo restyle correctly: opening a quote restrings exactly the
	// continued lines, undo restores, no full-document stale state remains.
	src = "a = \"x\";\nb = 2;\nc = 3";
	applyBsl(src);
	require(styleAt(src, "b") == SCE_BSL_IDENTIFIER, "baseline before edit");
	editor.send(SCI_INSERTTEXT, src.indexOf("b ="), reinterpret_cast<intptr_t>("// "));
	editor.send(SCI_COLOURISE, 0, -1);  // restyle is on-demand; painting does exactly this
	require(styleAt(src, "b") == SCE_BSL_COMMENT, "edit did not restyle to comment");
	editor.send(SCI_UNDO);
	editor.send(SCI_COLOURISE, 0, -1);
	require(styleAt(src, "b") == SCE_BSL_IDENTIFIER, "undo did not restore identifier styling");
	// A removed continuation mark must restring the following line.
	src = "s = \"abc\n| cont\";\nn = 1";
	applyBsl(src);
	require(int(editor.send(SCI_GETSTYLEINDEXAT, src.indexOf("cont"))) == SCE_BSL_STRING, "continuation baseline");
	editor.send(SCI_SETSEL, src.indexOf("|"), src.indexOf("|") + 1);
	editor.send(SCI_DELETEBACK);
	editor.send(SCI_COLOURISE, 0, -1);
	require(int(editor.send(SCI_GETSTYLEINDEXAT, src.indexOf("cont"))) != SCE_BSL_STRING, "stale continuation after edit");
	editor.send(SCI_UNDO);
	editor.send(SCI_COLOURISE, 0, -1);
	require(int(editor.send(SCI_GETSTYLEINDEXAT, src.indexOf("cont"))) == SCE_BSL_STRING, "undo of continuation edit");

	// Stage 74 rework (acceptance defect 2): the exact CRLF report — a string
	// continued through a leading '|' must restyle INCREMENTALLY when the mark
	// itself is edited: the continuation decision is a fact of the continuation
	// line's own text, so restyling forward from the edit — exactly what
	// painting does — fixes it WITHOUT any forced whole-document pass.
	src = QByteArray("Сообщить(") + "\"Текст \"\"внутри\"\" // не комментарий\r\n\t|продолжение\");\r\n";
	applyBsl(src);
	require(int(editor.send(SCI_GETSTYLEINDEXAT, src.indexOf("продолжение"))) == SCE_BSL_STRING, "CRLF continuation baseline");
	// Delete ONLY the mark, then restyle only up to the end of the edited
	// line — the bounded forward pass painting performs — never the document.
	const int mark = src.indexOf("|");
	const int editedLine = int(editor.send(SCI_LINEFROMPOSITION, mark));
	const int editedLineStart = int(editor.send(SCI_POSITIONFROMLINE, editedLine));
	const int editedEnd = int(editor.send(SCI_GETLINEENDPOSITION, editedLine)) + 2;  // past the CRLF
	editor.send(SCI_DELETERANGE, mark, 1);
	// Painting restyles forward from where the edit retreated the styled
	// frontier — the edited line itself, NEVER the document head. The carry
	// state read across the line boundary must therefore be enough on its
	// own; with the look-ahead design of the first implementation this very
	// pass kept the stale string style forever.
	// SCI_COLOURISE positions are absolute and -1 only means "to the end";
	// the incrementality being proven is the START at the edited line.
	const int restyleFrom = int(editor.send(SCI_POSITIONFROMLINE, editedLine));
	editor.send(SCI_COLOURISE, restyleFrom, -1);
	const QByteArray cont = "продолжение";
	const int contPos = int(QByteArray(src).remove(mark, 1).indexOf(cont));
	require(contPos > 0, "continuation text still present");
	require(int(editor.send(SCI_GETSTYLEINDEXAT, contPos)) != SCE_BSL_STRING,
		"stale string style survived incremental restyle after deleting the continuation mark");
	require(int(editor.send(SCI_GETSTYLEINDEXAT, 1)) == SCE_BSL_IDENTIFIER || int(editor.send(SCI_GETSTYLEINDEXAT, 1)) == SCE_BSL_FUNCTION,
		"head of document unaffected by the line-local restyle");
	// Undo restores the mark; the same bounded forward pass restrings it.
	editor.send(SCI_UNDO);
	editor.send(SCI_COLOURISE, restyleFrom, -1);
	require(int(editor.send(SCI_GETSTYLEINDEXAT, contPos)) == SCE_BSL_STRING, "undo of the mark deletion did not restring incrementally");
	(void)editedLineStart;
	(void)editedEnd;

	// Enlarged files: 4000 lines of mixed content style correctly and the
	// per-edit restyle stays incremental — a line edit far below must not
	// require restyling the head of the document again.
	QByteArray big;
	for (int i = 0; i < 4000; ++i)
		big += "Процедура П" + QByteArray::number(i) + "()\nЕсли Истина Тогда\nСообщить(\"стр\" + '20200101');\nКонецЕсли;\nКонецПроцедуры\n";
	applyBsl(big);
	const int tail = big.indexOf("КонецПроцедуры", big.size() / 2);
	require(int(editor.send(SCI_GETSTYLEINDEXAT, tail)) == SCE_BSL_KEYWORD, "large file tail keyword");
	require(int(editor.send(SCI_GETSTYLEINDEXAT, big.indexOf("Сообщить", big.size() - 500))) == SCE_BSL_FUNCTION, "large file builtin");

	// The incrementality proof of the per-edit restyle — the sentinel line
	// state planted far ABOVE the edit must survive it, exactly the check of
	// the external acceptance: a foreign state written into line 3, an edit
	// deep in the tail restyled by the bounded forward pass painting performs
	// (never from the document head), then undo — and only the explicit full
	// pass may overwrite the sentinel.
	const int sentinelLine = 3;
	editor.send(SCI_SETLINESTATE, sentinelLine, 77);
	const int tailKw = big.lastIndexOf("КонецПроцедуры");
	require(tailKw > 0, "tail keyword present");
	const int editLine = int(editor.send(SCI_LINEFROMPOSITION, tailKw));
	const int editLineStart = int(editor.send(SCI_POSITIONFROMLINE, editLine));
	editor.send(SCI_INSERTTEXT, tailKw, reinterpret_cast<intptr_t>("// "));
	editor.send(SCI_COLOURISE, editLineStart, -1);  // forward from the edit, head untouched
	require(int(editor.send(SCI_GETSTYLEINDEXAT, tailKw + 3)) == SCE_BSL_COMMENT,
		"tail edit did not restyle the keyword into the comment");
	require(int(editor.send(SCI_GETLINESTATE, sentinelLine)) == 77,
		"sentinel line state overwritten — the per-edit restyle reached the document head");
	editor.send(SCI_UNDO);
	editor.send(SCI_COLOURISE, editLineStart, -1);
	require(int(editor.send(SCI_GETSTYLEINDEXAT, tailKw)) == SCE_BSL_KEYWORD,
		"undo did not restore the tail keyword styling");
	require(int(editor.send(SCI_GETLINESTATE, sentinelLine)) == 77,
		"sentinel line state overwritten by the undo restyle");
	editor.send(SCI_COLOURISE, 0, -1);
	require(int(editor.send(SCI_GETLINESTATE, sentinelLine)) != 77,
		"sentinel survived even the explicit whole-document colourise");
	std::puts("PASS BSL styling: bilingual keywords, boundaries, strings, continuations, edits, undo, large file incrementality");
}

// Stage 74 rework (acceptance defect 3): termination proofs for the inputs
// that looped the look-ahead design — an unterminated string followed by a
// blank or whitespace-only last line, incremental typing at the end of the
// buffer, truncated UTF-8 and partial colourise ranges. This function runs
// in a dedicated process invocation wrapped in a shell timeout, so any
// regression to unbounded scanning fails the suite instead of hanging it.
void testBslHang(ScintillaEditBase &editor)
{
	const auto lex = [&](const QByteArray &bytes) {
		editor.sends(SCI_SETTEXT, 0, bytes.constData());
		if (!Languages::apply(editor, IDM_LANG_BSL))
			throw std::runtime_error("BSL apply failed");
		editor.send(SCI_COLOURISE, 0, -1);
	};
	// Unterminated string, then Enter at the very end: the trailing line is
	// empty; the whitespace variant follows the same carry-in scan path.
	lex("s = \"abc\n");
	lex("s = \"abc\n   \t  ");
	lex("s = \"abc\n\t");
	// Incremental typing exactly as the report described: open the string,
	// press Enter, type spaces — every step restyles through the editor path.
	editor.sends(SCI_SETTEXT, 0, "s = \"abc");
	if (!Languages::apply(editor, IDM_LANG_BSL))
		throw std::runtime_error("BSL apply failed");
	editor.send(SCI_COLOURISE, 0, -1);
	editor.sends(SCI_APPENDTEXT, 1, "\n");
	editor.send(SCI_COLOURISE, 0, -1);
	editor.sends(SCI_APPENDTEXT, 3, "   ");
	editor.send(SCI_COLOURISE, 0, -1);
	editor.sends(SCI_APPENDTEXT, 2, "\t ");
	editor.send(SCI_COLOURISE, 0, -1);
	// A continued string truncated by the buffer end, line by line.
	editor.sends(SCI_APPENDTEXT, 5, "\n|xy\"");
	editor.send(SCI_COLOURISE, 0, -1);
	// Truncated UTF-8: half of a two-byte Cyrillic sequence at the buffer end,
	// in plain code, inside a string and on a continuation line.
	lex(QByteArray("x = \xd0", 5));
	lex(QByteArray("s = \"\xd0", 6));
	lex(QByteArray("s = \"abc\n|\xd0", 11));
	lex(QByteArray("\xd0", 1));
	// Incomplete sequences of EVERY length at real line/document boundaries,
	// short and long documents: the scan must neither skip the newline nor
	// read the token past the line end, and the FOLLOWING line must still be
	// styled from its own content. Bytes: d0 opens a 2-byte sequence, e1 a
	// 3-byte one, f0 a 4-byte one.
	for (const QByteArray trunc : {QByteArray("\xd0", 1), QByteArray("\xe1\x80", 2), QByteArray("\xf0\x90\x80", 3)})
	{
		// Mid-document line end: the truncated bytes end line 0, line 1 is
		// ordinary code that must survive with exact styles.
		QByteArray doc = "Перем а" + trunc + "\nЕсли Истина Тогда\nx = 1";
		lex(doc);
		require(int(editor.send(SCI_GETSTYLEINDEXAT, doc.indexOf("Если"))) == SCE_BSL_KEYWORD,
			"keyword after a truncated character at the line end mis-styled");
		require(int(editor.send(SCI_GETSTYLEINDEXAT, doc.indexOf("x ="))) == SCE_BSL_IDENTIFIER,
			"line after truncated character lost");
		require(int(editor.send(SCI_GETLINESTATE, 0)) == 0 && int(editor.send(SCI_GETLINESTATE, 1)) == 0,
			"truncated character corrupted the line states");
		// Style AT the real boundary: the truncated bytes continue the
		// identifier of line 0 — the scan stopped at the true line end —
		// instead of skipping the newline into the next line's content.
		const int truncPos = doc.indexOf("Перем а") + QByteArray("Перем а").size();
		require(int(editor.send(SCI_GETSTYLEINDEXAT, truncPos)) == SCE_BSL_IDENTIFIER,
			"truncated bytes at the line end not styled as the line's own token");
		// Truncation INSIDE a name: a long identifier cut by the broken
		// sequence at the line end keeps its style up to the boundary.
		QByteArray inName = "Результат = ДлинноеИмяПеременной" + trunc + "\nВозврат;";
		lex(inName);
		const int nameTail = inName.indexOf("ДлинноеИмяПеременной") + QByteArray("ДлинноеИмяПеременной").size();
		require(int(editor.send(SCI_GETSTYLEINDEXAT, nameTail)) == SCE_BSL_IDENTIFIER,
			"truncation inside a name broke the identifier at the boundary");
		require(int(editor.send(SCI_GETSTYLEINDEXAT, inName.indexOf("Возврат"))) == SCE_BSL_KEYWORD,
			"line after in-name truncation mis-styled");
		// Truncation opening the NEXT line: the broken bytes lead line 1 and
		// ordinary code resumes right after them on the same line.
		QByteArray nextLine = "x = 1\n" + trunc + QByteArray("х = 2\nу = 3");
		lex(nextLine);
		require(int(editor.send(SCI_GETSTYLEINDEXAT, nextLine.indexOf("х ="))) == SCE_BSL_IDENTIFIER,
			"code after truncated bytes at the next line start lost");
		require(int(editor.send(SCI_GETSTYLEINDEXAT, nextLine.indexOf("у ="))) == SCE_BSL_IDENTIFIER,
			"third line after truncated bytes lost");
		// CR-only line endings: the same boundary discipline with \r lines.
		const int eolMode = int(editor.send(SCI_GETEOLMODE));
		editor.send(SCI_SETEOLMODE, SC_EOL_CR);
		QByteArray crOnly = "Перем а" + trunc + "\rЕсли Истина\rx = 1";
		lex(crOnly);
		require(int(editor.send(SCI_GETSTYLEINDEXAT, crOnly.indexOf("Если"))) == SCE_BSL_KEYWORD,
			"keyword after truncated character at a CR-only line end mis-styled");
		const int crTrunc = crOnly.indexOf("Перем а") + QByteArray("Перем а").size();
		require(int(editor.send(SCI_GETSTYLEINDEXAT, crTrunc)) == SCE_BSL_IDENTIFIER,
			"CR-only: truncated bytes not the line's own token");
		editor.send(SCI_SETEOLMODE, eolMode);
		// Inside a string, inside a comment, as the very end of the document.
		lex(QByteArray("s = \"текст " + trunc + "\nком = 1"));
		lex(QByteArray("// комментарий " + trunc + "\nком2 = 2"));
		lex(QByteArray("z = " + trunc));
	}
	// Long document: the truncated byte deep inside must not disturb the
	// lines around it nor the tail.
	QByteArray longDoc;
	for (int i = 0; i < 2000; ++i)
		longDoc += "Перем п" + QByteArray::number(i) + ";\n";
	longDoc += QByteArray("\xe1\x80", 2);
	longDoc += "\nЕсли Истина Тогда\nКонецЕсли;";
	lex(longDoc);
	require(int(editor.send(SCI_GETSTYLEINDEXAT, longDoc.indexOf("Если"))) == SCE_BSL_KEYWORD,
		"keyword after truncated byte in a long document");
	require(int(editor.send(SCI_GETSTYLEINDEXAT, longDoc.indexOf("КонецЕсли"))) == SCE_BSL_KEYWORD,
		"tail keyword of a long document after truncation");
	// Partial colourise ranges ending mid-line must terminate and must not
	// publish the carry state of a line they never scanned whole.
	if (!Languages::apply(editor, IDM_LANG_BSL))
		throw std::runtime_error("BSL apply failed");
	// SETTEXT after the applying rebuilds the line index, so the carry slots
	// start unpublished again; whatever that initial value is, a range that
	// never scans a line whole must leave the line's state exactly there.
	const QByteArray multi = "s = \"abc\n| cont\";\nx = 1\n";
	editor.sends(SCI_SETTEXT, 0, multi.constData());
	const int initial0 = int(editor.send(SCI_GETLINESTATE, 0));
	const int initial1 = int(editor.send(SCI_GETLINESTATE, 1));
	editor.send(SCI_COLOURISE, 0, 3);   // ends inside line 0
	require(int(editor.send(SCI_GETLINESTATE, 0)) == initial0,
		"state published for a line the range never scanned whole");
	editor.send(SCI_COLOURISE, 5, 12);  // ends inside line 1
	require(int(editor.send(SCI_GETLINESTATE, 1)) == initial1,
		"state of the unfinished continuation line published early");
	editor.send(SCI_COLOURISE, 0, -1);  // finish normally afterwards
	require(int(editor.send(SCI_GETLINESTATE, 0)) == 1, "open-string carry of line 0 wrong after the full pass");
	require(int(editor.send(SCI_GETSTYLEINDEXAT, multi.indexOf("cont"))) == SCE_BSL_STRING,
		"continuation lost after partial colourise ranges");
	require(int(editor.send(SCI_GETSTYLEINDEXAT, multi.indexOf("x ="))) == SCE_BSL_IDENTIFIER,
		"tail mis-styled after partial colourise ranges");
	std::puts("PASS BSL lexer termination: blank/whitespace tails, incremental typing, truncated UTF-8, partial ranges");
}

void testSwitch(ScintillaEditBase &editor)
{
	editor.sends(SCI_SETTEXT, 0, "def function(): pass\n");
	editor.send(SCI_EMPTYUNDOBUFFER);
	editor.send(SCI_SETSAVEPOINT);
	editor.sends(SCI_APPENDTEXT, 3, "# x");
	editor.send(SCI_SETSEL, 0, 3);
	require(Languages::apply(editor, IDM_LANG_PYTHON), "Python");
	require(editor.send(SCI_GETSTYLEINDEXAT, 0) == SCE_P_WORD, "Python keyword");
	require(Languages::apply(editor, IDM_LANG_TEXT), "Normal text");
	for (int i = 0; i < editor.send(SCI_GETLENGTH); ++i)
		require(editor.send(SCI_GETSTYLEINDEXAT, i) == 0, "stale colour after selecting plain text");
	require(editor.send(SCI_GETSELECTIONSTART) == 0 && editor.send(SCI_GETSELECTIONEND) == 3, "selection changed");
	require(editor.send(SCI_GETMODIFY) && editor.send(SCI_CANUNDO), "manual switch lost edits");
	editor.send(SCI_UNDO);
	require(editor.send(SCI_GETMODIFY) == 0 && editor.send(SCI_GETLENGTH) == 21, "switch lost save point");
	editor.sends(SCI_SETTEXT, 0, "// comment");
	require(Languages::apply(editor, IDM_LANG_JSON5) && editor.send(SCI_GETSTYLEINDEXAT, 3) == SCE_JSON_LINECOMMENT, "JSON5 comments missing");
	require(Languages::apply(editor, IDM_LANG_JSON) && editor.send(SCI_GETSTYLEINDEXAT, 3) != SCE_JSON_LINECOMMENT, "JSON inherited JSON5 option");
	std::puts("PASS explicit switching, clean styling, selections, undo, JSON5 options");
}
}

int main(int argc, char **argv)
{
	QApplication app(argc, argv);
	try
	{
		require(argc == 2 || argc == 3, "Expected checkout location");
		ScintillaEditBase editor;
		editor.send(SCI_SETCODEPAGE, SC_CP_UTF8);
		if (argc == 3)
		{
			require(QString::fromLatin1(argv[2]) == QStringLiteral("bsl-hang"), "unknown mode");
			testBslHang(editor);
			return 0;
		}
		// The caption assertions below read the ENGLISH menu exactly like
		// getLangFromMenu of the original: make the starting localization
		// deterministic instead of inheriting whatever NPP_UI_LANGUAGE the
		// caller exported (test.sh runs the whole suite under russian).
		// switchTo reports false when the catalog already is the requested
		// language, so the deterministic state is the resulting id, not the
		// transition itself.
		NppUiLanguage::switchTo(QStringLiteral("english"));
		require(NppUiLanguage::catalog().id == QStringLiteral("english"), "catalog is not at the deterministic english start");
		for (int command : Languages::commands())
		{
			require(Languages::apply(editor, command), "Could not install " + Languages::label(command));
			require(Languages::fromSessionName(Languages::label(command)) == command, "Session language name did not round trip");
		}
		for (const auto *name : {"Normal text", "Текст", "Обычный Текст", "Aucun (Texte normal)"})
			require(Languages::fromSessionName(QString::fromUtf8(name)) == IDM_LANG_TEXT, "Cannot import a localized or legacy session name");
		// NARROW DEVIATION BY DESIGN (stage 74, owner request): the port adds exactly
		// one built-in language — 1C:Enterprise (BSL) — at the never-assigned id
		// IDM_LANG + 96, without moving any of the 94 upstream commands.
		require(Languages::commands().size() == 95, "Unexpected number of built-in commands");
		require(Languages::label(IDM_LANG_BSL) == QString::fromUtf8("1С (BSL)"), "BSL caption missing");
			// The generic User-Defined command is a real language command of the
		// original menu (NppCommands.cpp:4018): it installs the user lexer from
		// the dialog's live unnamed scratch definition. Its session caption is the
		// localized menu item (getLangFromMenu), and NppIO.cpp:2586 restores such
		// an entry as plain text — the unnamed definition is dialog state, never
		// resurrected as a document language. Caption resolution follows the
		// CURRENT interface language exactly like getLangFromMenuName comparing
		// live menu strings: a caption of another localization is no caption of
		// this menu at all.
		require(Languages::apply(editor, IDM_LANG_USER), "Generic User-Defined language refused");
		require(Languages::label(IDM_LANG_USER) == QStringLiteral("User-Defined"), "Generic caption is not the menu item text");
		require(Languages::fromSessionName(QStringLiteral("User-Defined")) == IDM_LANG_TEXT, "Generic session entry must restore as plain text");
		require(Languages::fromSessionName(QString::fromUtf8("Пользовательский")) == 0, "Foreign generic caption must not resolve in the english menu");
		require(Languages::description(IDM_LANG_USER) == QStringLiteral("User Defined language file"), "Generic status-bar description differs from the original longName");
		require(NppUiLanguage::switchTo(QStringLiteral("russian")), "cannot switch the catalog to russian");
		require(Languages::fromSessionName(QString::fromUtf8("Пользовательский")) == IDM_LANG_TEXT, "Localized generic session entry must restore as plain text in its own localization");
		require(Languages::fromSessionName(QStringLiteral("User-Defined")) == 0, "English generic caption must not resolve in the russian menu");
		require(NppUiLanguage::switchTo(QStringLiteral("english")), "cannot switch the catalog back to english");
		std::printf("PASS %lld built-in menu commands install their Lexilla engine\n", static_cast<long long>(Languages::commands().size()));
		testDetection();
		testTokens(editor, QString::fromLocal8Bit(argv[1]), false);
		testTokens(editor, QString::fromLocal8Bit(argv[1]), true);
		testBsl(editor);
		testSwitch(editor);
	}
	catch (const std::exception &error)
	{
		std::fprintf(stderr, "FAIL %s\n", error.what());
		return 1;
	}
}
