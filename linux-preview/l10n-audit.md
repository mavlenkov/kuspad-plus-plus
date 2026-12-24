# Аудит языковых каталогов интерфейса (96 каталогов)

Генерируется `python3 -B tests/l10n-audit.py --update`, проверяется `--check` в штатном test.sh. Исходные данные — upstream `PowerEditor/installer/nativeLang/*.xml` этого дерева, дополнения порта `translations/*.json` (abkhazian, afrikaans, albanian, arabic, aragonese, aranese, azerbaijani, basque, belarusian, bengali, bosnian, brazilian_portuguese, breton, bulgarian, catalan, chineseSimplified, corsican, croatian, czech, danish, dutch, english, estonian, extremaduran, farsi, finnish, french, friulian, galician, georgian, german, greek, gujarati, hebrew, hindi, hongKongCantonese, hungarian, indonesian, irish, italian, japanese, kabyle, kannada, kazakh, korean, kurdish, kyrgyz, lao, latvian, ligurian, lithuanian, luxembourgish, macedonian, malay, malayalam, marathi, mongolian, nepali, norwegian, nynorsk, occitan, polish, portuguese, punjabi, romanian, russian, samogitian, sardinian, serbian, serbianCyrillic, sinhala, slovak, slovenian, spanish, spanish_ar, swedish, tagalog, taiwaneseMandarin, tajikCyrillic, tamil, tatar, telugu, thai, turkish, ukrainian, urdu, uyghur, uzbek, uzbekCyrillic, venetian, vietnamese, welsh, zulu; 197 ключей `port/` в каждом). Аудит сравнивает перегенерированные JSON-каталоги с файлами `work/ui-languages/*.json` — промежуточными данными сборки; сам поставляемый бинарный `ui-languages.rcc` напрямую не инспектируется (он упаковывает те же JSON штатным rcc).

## Методика

* Порядок разрешения в рантайме: выбранный язык → английский каталог → компилированный fallback вызывающего кода. Поэтому пропущенный или пустой ключ не даёт гарантированно пустого места в UI — чаще всего пользователь видит английский текст. Колонки таблицы — мера покрытия каталога upstream-переводом, а не доказанные дефекты переноса.
* **Нет в XML** — ключ есть в upstream english.xml, но в XML языка отсутствует вовсе; был ли перевод когда-либо написан и затем удалён upstream или не писался никогда — аудит по текущему дереву не определяет.
* **Пустые** — атрибут присутствует в XML языка, но без текста; рантайм трактует как отсутствующий. Незавершённый это перевод или сознательная очистка upstream — аудит не различает.
* **Фильтр** — ключ отброшен штатным фильтром параметров генератора: множество `$TOKENS$`/`%1` перевода отличается от английского, поэтому вместо него подставляется корректно форматируемый английский (то же правило ui-language-data.py, сравнение множеств, а не кратностей). Судьба такого ключа в Windows-сборке оригинала аудитом не проверялась.
* **Лишние** — ключи, которых нет в english.xml. Их достижимость из приложения аудит не анализирует: часть может быть устаревшими строками upstream, часть — использоваться ветками, не перенесёнными в порт.
* **port/** — ключи специфики Linux-переноса из supplements; языки без supplement получают их английской подстановкой (abkhazian, afrikaans, albanian, arabic, aragonese, aranese, azerbaijani, basque, belarusian, bengali, bosnian, brazilian_portuguese, breton, bulgarian, catalan, chineseSimplified, corsican, croatian, czech, danish, dutch, english, estonian, extremaduran, farsi, finnish, french, friulian, galician, georgian, german, greek, gujarati, hebrew, hindi, hongKongCantonese, hungarian, indonesian, irish, italian, japanese, kabyle, kannada, kazakh, korean, kurdish, kyrgyz, lao, latvian, ligurian, lithuanian, luxembourgish, macedonian, malay, malayalam, marathi, mongolian, nepali, norwegian, nynorsk, occitan, polish, portuguese, punjabi, romanian, russian, samogitian, sardinian, serbian, serbianCyrillic, sinhala, slovak, slovenian, spanish, spanish_ar, swedish, tagalog, taiwaneseMandarin, tajikCyrillic, tamil, tatar, telugu, thai, turkish, ukrainian, urdu, uyghur, uzbek, uzbekCyrillic, venetian, vietnamese, welsh, zulu имеют по 197 — паритет подтверждён инвариантом теста).
* Текст, совпадающий с английским, НЕ считается непереведённым: имена, аббревиатуры и числа совпадают законно.
* Колонка **Ключей** — размер финального сгенерированного каталога после всех слоёв (XML + supplements + бренд + фильтр); включает лишние и port/ ключи, поэтому само по себе не мера качества перевода.
* **Кандидаты англ. подстановки** — ОЦЕНКА, а не граница: пересечение единого кандидатского множества с ключами, отсутствующими в финальном каталоге языка. Множество собрано один раз из трёх каналов с заведомыми ограничениями: (1) литеральные lookup'ы misc/message/dialog/panel, commandCaption и combo() из исходников — точные, но не видят динамически собираемые ключи; combo() с литеральным индексом даёт точный ключ dialog/Section/id/index, с вычисляемым индексом — ЭВРИСТИЧЕСКИ разворачивается по вариантам Element english.xml: создающий цикл ограничен константой в исходнике (window.cpp перебирает position < 4 безусловно) и не читает XML, поэтому совпадение разворота с реальными lookup'ами — сегодняшнее совпадение двух независимых чисел, а не гарантия; фиктивные ключи при этом не создаются никогда; (2) ВСЕ ключи menu/ базовой линии — допущение полного зеркалирования меню завышает оценку там, где строки обслуживаются динамически или ветка не перенесена; (3) контрольные id caption-фабрик, сопоставленные по числу вне секции, — возможны как ложные срабатывания (совпадение числа в чужой секции), так и пропуски (динамические lookup'ы вне охвата regex-скана). Ноль в колонке не доказывает полноту, ненулевое число не доказывает дефект.

## Сводная таблица

| Язык | Ключей | Нет в XML | Пустые | Фильтр | Лишние | port/ | Кандидаты англ. подстановки |
| --- | --- | --- | --- | --- | --- | --- | --- |
| abkhazian | 1552 | 444 | 0 | 0 | 62 | 197 | 224 |
| afrikaans | 633 | 1388 | 0 | 0 | 87 | 197 | 627 |
| albanian | 993 | 1007 | 0 | 0 | 66 | 197 | 444 |
| arabic | 1293 | 698 | 0 | 0 | 57 | 197 | 329 |
| aragonese | 914 | 1081 | 0 | 0 | 61 | 197 | 498 |
| aranese | 495 | 1502 | 0 | 0 | 59 | 197 | 692 |
| azerbaijani | 1805 | 154 | 0 | 1 | 26 | 197 | 59 |
| basque | 1564 | 410 | 1 | 0 | 41 | 197 | 207 |
| belarusian | 1615 | 366 | 0 | 0 | 44 | 197 | 182 |
| bengali | 961 | 1036 | 0 | 0 | 63 | 197 | 464 |
| bosnian | 676 | 1350 | 0 | 0 | 89 | 197 | 586 |
| brazilian_portuguese | 1933 | 1 | 0 | 0 | 0 | 197 | 1 |
| breton | 1302 | 693 | 0 | 0 | 61 | 197 | 325 |
| bulgarian | 1936 | 1 | 0 | 0 | 3 | 197 | 1 |
| catalan | 1325 | 676 | 0 | 5 | 72 | 197 | 312 |
| chineseSimplified | 1927 | 10 | 0 | 2 | 4 | 197 | 8 |
| corsican | 1936 | 0 | 0 | 0 | 2 | 197 | 0 |
| croatian | 1948 | 0 | 0 | 0 | 14 | 197 | 0 |
| czech | 1976 | 6 | 0 | 0 | 48 | 197 | 0 |
| danish | 1701 | 284 | 0 | 0 | 51 | 197 | 131 |
| dutch | 1929 | 7 | 0 | 0 | 2 | 197 | 4 |
| english | 1934 | 0 | 0 | 0 | 0 | 197 | 0 |
| english_customizable | 1736 | 1 | 0 | 0 | 0 | 0 | 1 |
| esperanto | 780 | 1032 | 0 | 0 | 75 | 0 | 463 |
| estonian | 1050 | 930 | 0 | 0 | 46 | 197 | 406 |
| extremaduran | 568 | 1443 | 0 | 0 | 77 | 197 | 671 |
| farsi | 1026 | 954 | 0 | 0 | 46 | 197 | 419 |
| finnish | 1613 | 400 | 0 | 1 | 80 | 197 | 202 |
| french | 1933 | 1 | 0 | 0 | 0 | 197 | 1 |
| friulian | 700 | 1326 | 0 | 0 | 92 | 197 | 565 |
| galician | 1926 | 12 | 0 | 0 | 4 | 197 | 9 |
| georgian | 779 | 1240 | 0 | 0 | 85 | 197 | 548 |
| german | 1936 | 0 | 0 | 0 | 2 | 197 | 0 |
| greek | 1470 | 510 | 0 | 0 | 46 | 197 | 251 |
| gujarati | 961 | 1036 | 0 | 0 | 63 | 197 | 464 |
| hebrew | 537 | 1478 | 0 | 0 | 81 | 197 | 654 |
| hindi | 1297 | 697 | 0 | 0 | 60 | 197 | 328 |
| hongKongCantonese | 1931 | 54 | 0 | 1 | 49 | 197 | 24 |
| hungarian | 1935 | 0 | 0 | 0 | 1 | 197 | 0 |
| indonesian | 1693 | 297 | 0 | 0 | 56 | 197 | 141 |
| irish | 1384 | 609 | 0 | 0 | 59 | 197 | 308 |
| italian | 1924 | 9 | 0 | 2 | 0 | 197 | 6 |
| japanese | 1938 | 0 | 0 | 0 | 4 | 197 | 0 |
| kabyle | 961 | 1038 | 0 | 0 | 65 | 197 | 466 |
| kannada | 975 | 1026 | 0 | 0 | 67 | 197 | 462 |
| kazakh | 642 | 1410 | 0 | 0 | 118 | 197 | 628 |
| korean | 1909 | 30 | 0 | 0 | 2 | 197 | 12 |
| kurdish | 1058 | 922 | 0 | 0 | 46 | 197 | 401 |
| kyrgyz | 688 | 1342 | 0 | 0 | 96 | 197 | 583 |
| lao | 1912 | 26 | 0 | 0 | 4 | 197 | 9 |
| latvian | 988 | 1015 | 0 | 0 | 69 | 197 | 451 |
| ligurian | 708 | 1322 | 0 | 0 | 96 | 197 | 563 |
| lithuanian | 1222 | 767 | 0 | 0 | 55 | 197 | 362 |
| luxembourgish | 608 | 1416 | 0 | 0 | 90 | 197 | 651 |
| macedonian | 636 | 1388 | 0 | 0 | 87 | 197 | 627 |
| malay | 593 | 1422 | 0 | 0 | 81 | 197 | 657 |
| malayalam | 1886 | 49 | 0 | 1 | 2 | 197 | 15 |
| marathi | 704 | 1322 | 0 | 0 | 92 | 197 | 562 |
| mongolian | 975 | 1033 | 0 | 0 | 74 | 197 | 468 |
| nepali | 1239 | 775 | 0 | 9 | 89 | 197 | 347 |
| norwegian | 1798 | 159 | 0 | 1 | 24 | 197 | 60 |
| nynorsk | 792 | 1247 | 0 | 0 | 105 | 197 | 527 |
| occitan | 1188 | 802 | 0 | 5 | 61 | 197 | 366 |
| piglatin | 1735 | 2 | 0 | 0 | 0 | 0 | 1 |
| polish | 1875 | 65 | 0 | 1 | 4 | 197 | 31 |
| portuguese | 1890 | 51 | 0 | 0 | 4 | 197 | 22 |
| punjabi | 1001 | 995 | 0 | 0 | 62 | 197 | 437 |
| romanian | 1918 | 69 | 0 | 1 | 54 | 197 | 32 |
| russian | 1969 | 3 | 0 | 0 | 35 | 197 | 0 |
| samogitian | 334 | 1623 | 0 | 0 | 19 | 197 | 760 |
| sardinian | 783 | 1256 | 0 | 0 | 105 | 197 | 528 |
| serbian | 1895 | 44 | 0 | 0 | 2 | 197 | 18 |
| serbianCyrillic | 1895 | 44 | 0 | 0 | 2 | 197 | 18 |
| sinhala | 779 | 1240 | 0 | 0 | 85 | 197 | 548 |
| slovak | 1932 | 4 | 0 | 0 | 0 | 197 | 0 |
| slovenian | 1772 | 190 | 0 | 1 | 26 | 197 | 76 |
| spanish | 1928 | 12 | 0 | 0 | 4 | 197 | 9 |
| spanish_ar | 958 | 1043 | 0 | 0 | 64 | 197 | 470 |
| swedish | 1934 | 0 | 0 | 0 | 0 | 197 | 0 |
| tagalog | 633 | 1388 | 0 | 0 | 87 | 197 | 627 |
| taiwaneseMandarin | 1934 | 1 | 0 | 0 | 1 | 197 | 1 |
| tajikCyrillic | 991 | 1011 | 0 | 0 | 68 | 197 | 447 |
| tamil | 1908 | 27 | 0 | 1 | 2 | 197 | 11 |
| tatar | 1055 | 946 | 0 | 0 | 67 | 197 | 412 |
| telugu | 701 | 1325 | 0 | 0 | 92 | 197 | 565 |
| thai | 701 | 1325 | 0 | 0 | 92 | 197 | 565 |
| turkish | 1925 | 6 | 0 | 5 | 2 | 197 | 6 |
| ukrainian | 1931 | 6 | 0 | 0 | 2 | 197 | 4 |
| urdu | 390 | 1578 | 0 | 0 | 30 | 197 | 723 |
| uyghur | 756 | 1273 | 0 | 0 | 95 | 197 | 551 |
| uzbek | 1332 | 679 | 0 | 0 | 77 | 197 | 321 |
| uzbekCyrillic | 643 | 1384 | 0 | 0 | 93 | 197 | 624 |
| venetian | 1786 | 168 | 0 | 2 | 22 | 197 | 71 |
| vietnamese | 1889 | 48 | 0 | 1 | 4 | 197 | 22 |
| welsh | 975 | 1026 | 0 | 0 | 67 | 197 | 462 |
| zulu | 1229 | 754 | 0 | 6 | 55 | 197 | 362 |

Итого: базовых ключей english.xml **1737**, отсутствующих в XML суммарно 61240, пустых 1, отброшенных фильтром параметров 46, лишних 4483. Кандидатское множество — 844 ключей (литеральные 291, menu/ 455, id-совпадения 113; каналы пересекаются). Разброс полноты между каталогами — свойство upstream-переводов этого дерева; сравнительных рейтингов аудит не строит, потому что размер каталога включает лишние и port/ ключи.

## Каталоги с supplement'ами — детализация

### abkhazian

Ключей в финальном каталоге 1552, из них port/ 197; нет в upstream XML 444, пустых 0, отброшено фильтром 0, лишних 62, кандидаты англ. подстановки 224.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### afrikaans

Ключей в финальном каталоге 633, из них port/ 197; нет в upstream XML 1388, пустых 0, отброшено фильтром 0, лишних 87, кандидаты англ. подстановки 627.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### albanian

Ключей в финальном каталоге 993, из них port/ 197; нет в upstream XML 1007, пустых 0, отброшено фильтром 0, лишних 66, кандидаты англ. подстановки 444.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### arabic

Ключей в финальном каталоге 1293, из них port/ 197; нет в upstream XML 698, пустых 0, отброшено фильтром 0, лишних 57, кандидаты англ. подстановки 329.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### aragonese

Ключей в финальном каталоге 914, из них port/ 197; нет в upstream XML 1081, пустых 0, отброшено фильтром 0, лишних 61, кандидаты англ. подстановки 498.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### aranese

Ключей в финальном каталоге 495, из них port/ 197; нет в upstream XML 1502, пустых 0, отброшено фильтром 0, лишних 59, кандидаты англ. подстановки 692.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### azerbaijani

Ключей в финальном каталоге 1805, из них port/ 197; нет в upstream XML 154, пустых 0, отброшено фильтром 1, лишних 26, кандидаты англ. подстановки 59.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### basque

Ключей в финальном каталоге 1564, из них port/ 197; нет в upstream XML 410, пустых 1, отброшено фильтром 0, лишних 41, кандидаты англ. подстановки 207.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### belarusian

Ключей в финальном каталоге 1615, из них port/ 197; нет в upstream XML 366, пустых 0, отброшено фильтром 0, лишних 44, кандидаты англ. подстановки 182.

Заполнение supplement'ом upstream-пробелов (не тени поверх существующего перевода): `dialog/NetworkPathWarning/6`, `misc/networkpathwarning-serverwhitelist-tip`, `misc/replace-and-stop-tip`.

### bengali

Ключей в финальном каталоге 961, из них port/ 197; нет в upstream XML 1036, пустых 0, отброшено фильтром 0, лишних 63, кандидаты англ. подстановки 464.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### bosnian

Ключей в финальном каталоге 676, из них port/ 197; нет в upstream XML 1350, пустых 0, отброшено фильтром 0, лишних 89, кандидаты англ. подстановки 586.

Заполнение supplement'ом upstream-пробелов (не тени поверх существующего перевода): `dialog/NetworkPathWarning/6`, `misc/networkpathwarning-serverwhitelist-tip`, `misc/replace-and-stop-tip`.

### brazilian_portuguese

Ключей в финальном каталоге 1933, из них port/ 197; нет в upstream XML 1, пустых 0, отброшено фильтром 0, лишних 0, кандидаты англ. подстановки 1.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### breton

Ключей в финальном каталоге 1302, из них port/ 197; нет в upstream XML 693, пустых 0, отброшено фильтром 0, лишних 61, кандидаты англ. подстановки 325.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### bulgarian

Ключей в финальном каталоге 1936, из них port/ 197; нет в upstream XML 1, пустых 0, отброшено фильтром 0, лишних 3, кандидаты англ. подстановки 1.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### catalan

Ключей в финальном каталоге 1325, из них port/ 197; нет в upstream XML 676, пустых 0, отброшено фильтром 5, лишних 72, кандидаты англ. подстановки 312.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### chineseSimplified

Ключей в финальном каталоге 1927, из них port/ 197; нет в upstream XML 10, пустых 0, отброшено фильтром 2, лишних 4, кандидаты англ. подстановки 8.

Заполнение supplement'ом upstream-пробелов (не тени поверх существующего перевода): `misc/replace-and-stop-tip`.

### corsican

Ключей в финальном каталоге 1936, из них port/ 197; нет в upstream XML 0, пустых 0, отброшено фильтром 0, лишних 2, кандидаты англ. подстановки 0.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### croatian

Ключей в финальном каталоге 1948, из них port/ 197; нет в upstream XML 0, пустых 0, отброшено фильтром 0, лишних 14, кандидаты англ. подстановки 0.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### czech

Ключей в финальном каталоге 1976, из них port/ 197; нет в upstream XML 6, пустых 0, отброшено фильтром 0, лишних 48, кандидаты англ. подстановки 0.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### danish

Ключей в финальном каталоге 1701, из них port/ 197; нет в upstream XML 284, пустых 0, отброшено фильтром 0, лишних 51, кандидаты англ. подстановки 131.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### dutch

Ключей в финальном каталоге 1929, из них port/ 197; нет в upstream XML 7, пустых 0, отброшено фильтром 0, лишних 2, кандидаты англ. подстановки 4.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### english

Ключей в финальном каталоге 1934, из них port/ 197; нет в upstream XML 0, пустых 0, отброшено фильтром 0, лишних 0, кандидаты англ. подстановки 0.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### estonian

Ключей в финальном каталоге 1050, из них port/ 197; нет в upstream XML 930, пустых 0, отброшено фильтром 0, лишних 46, кандидаты англ. подстановки 406.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### extremaduran

Ключей в финальном каталоге 568, из них port/ 197; нет в upstream XML 1443, пустых 0, отброшено фильтром 0, лишних 77, кандидаты англ. подстановки 671.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### farsi

Ключей в финальном каталоге 1026, из них port/ 197; нет в upstream XML 954, пустых 0, отброшено фильтром 0, лишних 46, кандидаты англ. подстановки 419.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### finnish

Ключей в финальном каталоге 1613, из них port/ 197; нет в upstream XML 400, пустых 0, отброшено фильтром 1, лишних 80, кандидаты англ. подстановки 202.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### french

Ключей в финальном каталоге 1933, из них port/ 197; нет в upstream XML 1, пустых 0, отброшено фильтром 0, лишних 0, кандидаты англ. подстановки 1.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### friulian

Ключей в финальном каталоге 700, из них port/ 197; нет в upstream XML 1326, пустых 0, отброшено фильтром 0, лишних 92, кандидаты англ. подстановки 565.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### galician

Ключей в финальном каталоге 1926, из них port/ 197; нет в upstream XML 12, пустых 0, отброшено фильтром 0, лишних 4, кандидаты англ. подстановки 9.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### georgian

Ключей в финальном каталоге 779, из них port/ 197; нет в upstream XML 1240, пустых 0, отброшено фильтром 0, лишних 85, кандидаты англ. подстановки 548.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### german

Ключей в финальном каталоге 1936, из них port/ 197; нет в upstream XML 0, пустых 0, отброшено фильтром 0, лишних 2, кандидаты англ. подстановки 0.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### greek

Ключей в финальном каталоге 1470, из них port/ 197; нет в upstream XML 510, пустых 0, отброшено фильтром 0, лишних 46, кандидаты англ. подстановки 251.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### gujarati

Ключей в финальном каталоге 961, из них port/ 197; нет в upstream XML 1036, пустых 0, отброшено фильтром 0, лишних 63, кандидаты англ. подстановки 464.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### hebrew

Ключей в финальном каталоге 537, из них port/ 197; нет в upstream XML 1478, пустых 0, отброшено фильтром 0, лишних 81, кандидаты англ. подстановки 654.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### hindi

Ключей в финальном каталоге 1297, из них port/ 197; нет в upstream XML 697, пустых 0, отброшено фильтром 0, лишних 60, кандидаты англ. подстановки 328.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### hongKongCantonese

Ключей в финальном каталоге 1931, из них port/ 197; нет в upstream XML 54, пустых 0, отброшено фильтром 1, лишних 49, кандидаты англ. подстановки 24.

Заполнение supplement'ом upstream-пробелов (не тени поверх существующего перевода): `dialog/NetworkPathWarning/6`, `misc/networkpathwarning-serverwhitelist-tip`, `misc/replace-and-stop-tip`.

### hungarian

Ключей в финальном каталоге 1935, из них port/ 197; нет в upstream XML 0, пустых 0, отброшено фильтром 0, лишних 1, кандидаты англ. подстановки 0.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### indonesian

Ключей в финальном каталоге 1693, из них port/ 197; нет в upstream XML 297, пустых 0, отброшено фильтром 0, лишних 56, кандидаты англ. подстановки 141.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### irish

Ключей в финальном каталоге 1384, из них port/ 197; нет в upstream XML 609, пустых 0, отброшено фильтром 0, лишних 59, кандидаты англ. подстановки 308.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### italian

Ключей в финальном каталоге 1924, из них port/ 197; нет в upstream XML 9, пустых 0, отброшено фильтром 2, лишних 0, кандидаты англ. подстановки 6.

Заполнение supplement'ом upstream-пробелов (не тени поверх существующего перевода): `misc/replace-and-stop-tip`.

### japanese

Ключей в финальном каталоге 1938, из них port/ 197; нет в upstream XML 0, пустых 0, отброшено фильтром 0, лишних 4, кандидаты англ. подстановки 0.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### kabyle

Ключей в финальном каталоге 961, из них port/ 197; нет в upstream XML 1038, пустых 0, отброшено фильтром 0, лишних 65, кандидаты англ. подстановки 466.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### kannada

Ключей в финальном каталоге 975, из них port/ 197; нет в upstream XML 1026, пустых 0, отброшено фильтром 0, лишних 67, кандидаты англ. подстановки 462.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### kazakh

Ключей в финальном каталоге 642, из них port/ 197; нет в upstream XML 1410, пустых 0, отброшено фильтром 0, лишних 118, кандидаты англ. подстановки 628.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### korean

Ключей в финальном каталоге 1909, из них port/ 197; нет в upstream XML 30, пустых 0, отброшено фильтром 0, лишних 2, кандидаты англ. подстановки 12.

Заполнение supplement'ом upstream-пробелов (не тени поверх существующего перевода): `dialog/NetworkPathWarning/6`, `misc/networkpathwarning-serverwhitelist-tip`, `misc/replace-and-stop-tip`.

### kurdish

Ключей в финальном каталоге 1058, из них port/ 197; нет в upstream XML 922, пустых 0, отброшено фильтром 0, лишних 46, кандидаты англ. подстановки 401.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### kyrgyz

Ключей в финальном каталоге 688, из них port/ 197; нет в upstream XML 1342, пустых 0, отброшено фильтром 0, лишних 96, кандидаты англ. подстановки 583.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### lao

Ключей в финальном каталоге 1912, из них port/ 197; нет в upstream XML 26, пустых 0, отброшено фильтром 0, лишних 4, кандидаты англ. подстановки 9.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### latvian

Ключей в финальном каталоге 988, из них port/ 197; нет в upstream XML 1015, пустых 0, отброшено фильтром 0, лишних 69, кандидаты англ. подстановки 451.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### ligurian

Ключей в финальном каталоге 708, из них port/ 197; нет в upstream XML 1322, пустых 0, отброшено фильтром 0, лишних 96, кандидаты англ. подстановки 563.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### lithuanian

Ключей в финальном каталоге 1222, из них port/ 197; нет в upstream XML 767, пустых 0, отброшено фильтром 0, лишних 55, кандидаты англ. подстановки 362.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### luxembourgish

Ключей в финальном каталоге 608, из них port/ 197; нет в upstream XML 1416, пустых 0, отброшено фильтром 0, лишних 90, кандидаты англ. подстановки 651.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### macedonian

Ключей в финальном каталоге 636, из них port/ 197; нет в upstream XML 1388, пустых 0, отброшено фильтром 0, лишних 87, кандидаты англ. подстановки 627.

Заполнение supplement'ом upstream-пробелов (не тени поверх существующего перевода): `dialog/NetworkPathWarning/6`, `misc/networkpathwarning-serverwhitelist-tip`, `misc/replace-and-stop-tip`.

### malay

Ключей в финальном каталоге 593, из них port/ 197; нет в upstream XML 1422, пустых 0, отброшено фильтром 0, лишних 81, кандидаты англ. подстановки 657.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### malayalam

Ключей в финальном каталоге 1886, из них port/ 197; нет в upstream XML 49, пустых 0, отброшено фильтром 1, лишних 2, кандидаты англ. подстановки 15.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### marathi

Ключей в финальном каталоге 704, из них port/ 197; нет в upstream XML 1322, пустых 0, отброшено фильтром 0, лишних 92, кандидаты англ. подстановки 562.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### mongolian

Ключей в финальном каталоге 975, из них port/ 197; нет в upstream XML 1033, пустых 0, отброшено фильтром 0, лишних 74, кандидаты англ. подстановки 468.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### nepali

Ключей в финальном каталоге 1239, из них port/ 197; нет в upstream XML 775, пустых 0, отброшено фильтром 9, лишних 89, кандидаты англ. подстановки 347.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### norwegian

Ключей в финальном каталоге 1798, из них port/ 197; нет в upstream XML 159, пустых 0, отброшено фильтром 1, лишних 24, кандидаты англ. подстановки 60.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### nynorsk

Ключей в финальном каталоге 792, из них port/ 197; нет в upstream XML 1247, пустых 0, отброшено фильтром 0, лишних 105, кандидаты англ. подстановки 527.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### occitan

Ключей в финальном каталоге 1188, из них port/ 197; нет в upstream XML 802, пустых 0, отброшено фильтром 5, лишних 61, кандидаты англ. подстановки 366.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### polish

Ключей в финальном каталоге 1875, из них port/ 197; нет в upstream XML 65, пустых 0, отброшено фильтром 1, лишних 4, кандидаты англ. подстановки 31.

Заполнение supplement'ом upstream-пробелов (не тени поверх существующего перевода): `dialog/NetworkPathWarning/6`, `misc/networkpathwarning-serverwhitelist-tip`, `misc/replace-and-stop-tip`.

### portuguese

Ключей в финальном каталоге 1890, из них port/ 197; нет в upstream XML 51, пустых 0, отброшено фильтром 0, лишних 4, кандидаты англ. подстановки 22.

Заполнение supplement'ом upstream-пробелов (не тени поверх существующего перевода): `dialog/NetworkPathWarning/6`, `misc/networkpathwarning-serverwhitelist-tip`, `misc/replace-and-stop-tip`.

### punjabi

Ключей в финальном каталоге 1001, из них port/ 197; нет в upstream XML 995, пустых 0, отброшено фильтром 0, лишних 62, кандидаты англ. подстановки 437.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### romanian

Ключей в финальном каталоге 1918, из них port/ 197; нет в upstream XML 69, пустых 0, отброшено фильтром 1, лишних 54, кандидаты англ. подстановки 32.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### russian

Ключей в финальном каталоге 1969, из них port/ 197; нет в upstream XML 3, пустых 0, отброшено фильтром 0, лишних 35, кандидаты англ. подстановки 0.

Заполнение supplement'ом upstream-пробелов (не тени поверх существующего перевода): `dialog/NetworkPathWarning/6`, `misc/networkpathwarning-serverwhitelist-tip`, `misc/replace-and-stop-tip`.

### samogitian

Ключей в финальном каталоге 334, из них port/ 197; нет в upstream XML 1623, пустых 0, отброшено фильтром 0, лишних 19, кандидаты англ. подстановки 760.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### sardinian

Ключей в финальном каталоге 783, из них port/ 197; нет в upstream XML 1256, пустых 0, отброшено фильтром 0, лишних 105, кандидаты англ. подстановки 528.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### serbian

Ключей в финальном каталоге 1895, из них port/ 197; нет в upstream XML 44, пустых 0, отброшено фильтром 0, лишних 2, кандидаты англ. подстановки 18.

Заполнение supplement'ом upstream-пробелов (не тени поверх существующего перевода): `dialog/NetworkPathWarning/6`, `misc/networkpathwarning-serverwhitelist-tip`, `misc/replace-and-stop-tip`.

### serbianCyrillic

Ключей в финальном каталоге 1895, из них port/ 197; нет в upstream XML 44, пустых 0, отброшено фильтром 0, лишних 2, кандидаты англ. подстановки 18.

Заполнение supplement'ом upstream-пробелов (не тени поверх существующего перевода): `dialog/NetworkPathWarning/6`, `misc/networkpathwarning-serverwhitelist-tip`, `misc/replace-and-stop-tip`.

### sinhala

Ключей в финальном каталоге 779, из них port/ 197; нет в upstream XML 1240, пустых 0, отброшено фильтром 0, лишних 85, кандидаты англ. подстановки 548.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### slovak

Ключей в финальном каталоге 1932, из них port/ 197; нет в upstream XML 4, пустых 0, отброшено фильтром 0, лишних 0, кандидаты англ. подстановки 0.

Заполнение supplement'ом upstream-пробелов (не тени поверх существующего перевода): `dialog/NetworkPathWarning/6`, `misc/networkpathwarning-serverwhitelist-tip`.

### slovenian

Ключей в финальном каталоге 1772, из них port/ 197; нет в upstream XML 190, пустых 0, отброшено фильтром 1, лишних 26, кандидаты англ. подстановки 76.

Заполнение supplement'ом upstream-пробелов (не тени поверх существующего перевода): `dialog/NetworkPathWarning/6`, `misc/networkpathwarning-serverwhitelist-tip`, `misc/replace-and-stop-tip`.

### spanish

Ключей в финальном каталоге 1928, из них port/ 197; нет в upstream XML 12, пустых 0, отброшено фильтром 0, лишних 4, кандидаты англ. подстановки 9.

Заполнение supplement'ом upstream-пробелов (не тени поверх существующего перевода): `misc/networkpathwarning-serverwhitelist-tip`, `misc/replace-and-stop-tip`.

### spanish_ar

Ключей в финальном каталоге 958, из них port/ 197; нет в upstream XML 1043, пустых 0, отброшено фильтром 0, лишних 64, кандидаты англ. подстановки 470.

Заполнение supplement'ом upstream-пробелов (не тени поверх существующего перевода): `dialog/NetworkPathWarning/6`, `misc/networkpathwarning-serverwhitelist-tip`, `misc/replace-and-stop-tip`.

### swedish

Ключей в финальном каталоге 1934, из них port/ 197; нет в upstream XML 0, пустых 0, отброшено фильтром 0, лишних 0, кандидаты англ. подстановки 0.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### tagalog

Ключей в финальном каталоге 633, из них port/ 197; нет в upstream XML 1388, пустых 0, отброшено фильтром 0, лишних 87, кандидаты англ. подстановки 627.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### taiwaneseMandarin

Ключей в финальном каталоге 1934, из них port/ 197; нет в upstream XML 1, пустых 0, отброшено фильтром 0, лишних 1, кандидаты англ. подстановки 1.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### tajikCyrillic

Ключей в финальном каталоге 991, из них port/ 197; нет в upstream XML 1011, пустых 0, отброшено фильтром 0, лишних 68, кандидаты англ. подстановки 447.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### tamil

Ключей в финальном каталоге 1908, из них port/ 197; нет в upstream XML 27, пустых 0, отброшено фильтром 1, лишних 2, кандидаты англ. подстановки 11.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### tatar

Ключей в финальном каталоге 1055, из них port/ 197; нет в upstream XML 946, пустых 0, отброшено фильтром 0, лишних 67, кандидаты англ. подстановки 412.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### telugu

Ключей в финальном каталоге 701, из них port/ 197; нет в upstream XML 1325, пустых 0, отброшено фильтром 0, лишних 92, кандидаты англ. подстановки 565.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### thai

Ключей в финальном каталоге 701, из них port/ 197; нет в upstream XML 1325, пустых 0, отброшено фильтром 0, лишних 92, кандидаты англ. подстановки 565.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### turkish

Ключей в финальном каталоге 1925, из них port/ 197; нет в upstream XML 6, пустых 0, отброшено фильтром 5, лишних 2, кандидаты англ. подстановки 6.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### ukrainian

Ключей в финальном каталоге 1931, из них port/ 197; нет в upstream XML 6, пустых 0, отброшено фильтром 0, лишних 2, кандидаты англ. подстановки 4.

Заполнение supplement'ом upstream-пробелов (не тени поверх существующего перевода): `misc/replace-and-stop-tip`.

### urdu

Ключей в финальном каталоге 390, из них port/ 197; нет в upstream XML 1578, пустых 0, отброшено фильтром 0, лишних 30, кандидаты англ. подстановки 723.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### uyghur

Ключей в финальном каталоге 756, из них port/ 197; нет в upstream XML 1273, пустых 0, отброшено фильтром 0, лишних 95, кандидаты англ. подстановки 551.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### uzbek

Ключей в финальном каталоге 1332, из них port/ 197; нет в upstream XML 679, пустых 0, отброшено фильтром 0, лишних 77, кандидаты англ. подстановки 321.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### uzbekCyrillic

Ключей в финальном каталоге 643, из них port/ 197; нет в upstream XML 1384, пустых 0, отброшено фильтром 0, лишних 93, кандидаты англ. подстановки 624.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### venetian

Ключей в финальном каталоге 1786, из них port/ 197; нет в upstream XML 168, пустых 0, отброшено фильтром 2, лишних 22, кандидаты англ. подстановки 71.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### vietnamese

Ключей в финальном каталоге 1889, из них port/ 197; нет в upstream XML 48, пустых 0, отброшено фильтром 1, лишних 4, кандидаты англ. подстановки 22.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### welsh

Ключей в финальном каталоге 975, из них port/ 197; нет в upstream XML 1026, пустых 0, отброшено фильтром 0, лишних 67, кандидаты англ. подстановки 462.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.

### zulu

Ключей в финальном каталоге 1229, из них port/ 197; нет в upstream XML 754, пустых 0, отброшено фильтром 6, лишних 55, кандидаты англ. подстановки 362.

Passthrough-заполнений нет — upstream XML языка обслуживает все проверенные ключи сам.


Замечания по русскому каталогу: `dialog/Preference/Scintillas/6280` — реально используемая строка порта: чекбокс `wordWrapByDefault` страницы Editing настроек читает её через `dialog("Preference/Scintillas", id)` с вычисляемым id; с upstream b8038606a русское значение приходит из самого nativeLang russian.xml, а заполнение supplement'а снято как ставшее тенью. Фактические заполнения supplement'ов этого дерева (belarusian: `dialog/NetworkPathWarning/6`; belarusian: `misc/networkpathwarning-serverwhitelist-tip`; belarusian: `misc/replace-and-stop-tip`; bosnian: `dialog/NetworkPathWarning/6`; bosnian: `misc/networkpathwarning-serverwhitelist-tip`; bosnian: `misc/replace-and-stop-tip`; chineseSimplified: `misc/replace-and-stop-tip`; hongKongCantonese: `dialog/NetworkPathWarning/6`; hongKongCantonese: `misc/networkpathwarning-serverwhitelist-tip`; hongKongCantonese: `misc/replace-and-stop-tip`; italian: `misc/replace-and-stop-tip`; korean: `dialog/NetworkPathWarning/6`; korean: `misc/networkpathwarning-serverwhitelist-tip`; korean: `misc/replace-and-stop-tip`; macedonian: `dialog/NetworkPathWarning/6`; macedonian: `misc/networkpathwarning-serverwhitelist-tip`; macedonian: `misc/replace-and-stop-tip`; polish: `dialog/NetworkPathWarning/6`; polish: `misc/networkpathwarning-serverwhitelist-tip`; polish: `misc/replace-and-stop-tip`; portuguese: `dialog/NetworkPathWarning/6`; portuguese: `misc/networkpathwarning-serverwhitelist-tip`; portuguese: `misc/replace-and-stop-tip`; russian: `dialog/NetworkPathWarning/6`; russian: `misc/networkpathwarning-serverwhitelist-tip`; russian: `misc/replace-and-stop-tip`; serbian: `dialog/NetworkPathWarning/6`; serbian: `misc/networkpathwarning-serverwhitelist-tip`; serbian: `misc/replace-and-stop-tip`; serbianCyrillic: `dialog/NetworkPathWarning/6`; serbianCyrillic: `misc/networkpathwarning-serverwhitelist-tip`; serbianCyrillic: `misc/replace-and-stop-tip`; slovak: `dialog/NetworkPathWarning/6`; slovak: `misc/networkpathwarning-serverwhitelist-tip`; slovenian: `dialog/NetworkPathWarning/6`; slovenian: `misc/networkpathwarning-serverwhitelist-tip`; slovenian: `misc/replace-and-stop-tip`; spanish: `misc/networkpathwarning-serverwhitelist-tip`; spanish: `misc/replace-and-stop-tip`; spanish_ar: `dialog/NetworkPathWarning/6`; spanish_ar: `misc/networkpathwarning-serverwhitelist-tip`; spanish_ar: `misc/replace-and-stop-tip`; ukrainian: `misc/replace-and-stop-tip`) — запасные строки неперенесённых upstream-веток: живых читателей в порте у них сегодня нет. Прочие кандидаты требуют поведенческой проверки, оценка сама по себе не доказательство.

## Причины расхождений

1. **Неполнота upstream-переводов** — подавляющее большинство расхождений: XML языка не содержит части строк (или содержит пустые оболочки). Перенос эти строки не добавляет и не удаляет.
2. **Фильтр неверных плейсхолдеров** — штатная защита генератора: отличающееся множество `$TOKENS$`/`%1` в переводе отбрасывается, иначе форматирование счётчиков и подстановок выдало бы мусор.
3. **Собственные строки Linux** — ключи `port/` (197 на язык в 93 supplement'ах: abkhazian, afrikaans, albanian, arabic, aragonese, aranese, azerbaijani, basque, belarusian, bengali, bosnian, brazilian_portuguese, breton, bulgarian, catalan, chineseSimplified, corsican, croatian, czech, danish, dutch, english, estonian, extremaduran, farsi, finnish, french, friulian, galician, georgian, german, greek, gujarati, hebrew, hindi, hongKongCantonese, hungarian, indonesian, irish, italian, japanese, kabyle, kannada, kazakh, korean, kurdish, kyrgyz, lao, latvian, ligurian, lithuanian, luxembourgish, macedonian, malay, malayalam, marathi, mongolian, nepali, norwegian, nynorsk, occitan, polish, portuguese, punjabi, romanian, russian, samogitian, sardinian, serbian, serbianCyrillic, sinhala, slovak, slovenian, spanish, spanish_ar, swedish, tagalog, taiwaneseMandarin, tajikCyrillic, tamil, tatar, telugu, thai, turkish, ukrainian, urdu, uyghur, uzbek, uzbekCyrillic, venetian, vietnamese, welsh, zulu). Остальные 3 языков получают их английскими — осознанное решение владельца с обязательным покрытием всех 96 каталогов до стабильного выпуска.
4. **Пределы аудита**: проверяемые инварианты `--check` (паритет ключей и параметров всех supplements с английским, отсутствие дублирующихся JSON-ключей в каждом файле, присутствие каждого referenced `port/`-ключа, отсутствие пустых и whitespace-only значений во ВСЕХ записях всех supplements, известность каждой passthrough-записи upstream english.xml и кратность её параметров оригиналу, точное двустороннее равенство фактических совпадений с английским объявленным исключениям english-equivalents.json, обслуживание каждого port/ ключа собственным значением supplement'а в сгенерированном каталоге, целостность фильтра плейсхолдеров по правилу множеств, отсутствие пустых значений в финальных каталогах, байтовая воспроизводимость JSON с work/ui-languages) в текущем дереве выполняются — в пределах этого охвата дефектов не выявлено. Это НЕ доказательство отсутствия дефектов переноса вообще: статический охват частичен — 47 обращений dialog()/combo() с неразрешённой СЕКЦИЕЙ или id контроля (вычисляемая переменная или нестандартный аргумент — напр. file-status-preferences.h передаёт общую section) regex-скан не разрешает числом, их ключи вне кандидатского множества. Это количество СОВПАДЕНИЙ РАСПОЗНАННЫХ ШАБЛОНОВ (квалифицированные NppUiLanguage::-обращения с вычисляемым первым аргументом — включая форму section.constData() из hash-tools.h — плюс литеральные вызовы с неразрешимой константой контроля), а не гарантия охвата всех динамических вызовов: прочие формы обхода сканера возможны, весь C++ не анализируется, динамическая сборка ключей не разрешается, поведенческая проверка UI — за пределами аудита данных.


Литеральные и разрешённые обращения исходников ВНЕ базовой линии english.xml: **6** — `dialog/CommandLineArgs/@title`, `dialog/Find/@title`, `dialog/Preference/Delimiter/6257`, `dialog/Preference/Delimiter/6258`, `dialog/Preference/Language/6503`, `dialog/Preference/Language/6504`. Попадание в этот список — сигнал к обзору, а не доказанный дефект: lookup отсутствующего ключа по дизайну деградирует к compiled-in fallback вызывающего кода, и статический скан не судит уместность этого fallback.
