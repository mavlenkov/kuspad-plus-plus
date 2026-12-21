# Сверка меню с ресурсами Notepad++

Знаменатель: **369 единиц** — строки-команды главного меню ресурса IDR_M30_MENU (menu-data.py читает Notepad_plus.rc), контекстного меню вкладки по умолчанию (NppNotification.cpp) и наборы команд панелей из fileBrowser_rc.h/ProjectPanel_rc.h (28 определений; определение не означает показанный пункт). Команда, повторённая в нескольких меню, считается один раз. Однотипные семейства сгруппированы: языки IDM_LANG_* (99 строк ресурса) — одна единица, региональные кодировки IDM_FORMAT_* (46 строк) — одна единица; внутри семейства учтён каждый член.

| Счётчик | Единиц |
| --- | ---: |
| есть ссылка в тесте (не доказательство поведения) | 308 |
| ссылка в логике порта, тест не именует | 59 |
| динамическое семейство | 0 |
| согласованное отложенное поведение первого выпуска | 2 |
| пробел: нет обработчика | 0 |
| **всего** | **369** |

«Есть ссылка в тесте» — текстовое совпадение id в сценарном тесте: связь, а не доказательство поведения. Структурные проверки присутствия/порядка (toolbar.cpp), сама эта сверка и упоминания, служащие только позиционным ориентиром indexOf(...), из доказательств исключены. Настоящие пользовательские проверки по группам — в разделе «Поведенческие доказательства по группам» ниже.

## Семейства

Члены вне генеральной регистрации размечены по фактическому статусу строки: «реализован отдельно»/«только ссылка в логике» — с доказательством, «ПРОБЕЛ» — без обработчика. Так общий пункт User-Defined (IDM_LANG_USER) учитывается явно и не может скрыться внутри счётчика семейства.

| Семейство | Покрыто регистрацией | Не покрыто внутри |
| --- | --- | --- |
| Языки (IDM_LANG_*) | 95/99 | IDM_LANG_OPENUDLDIR — вне генератора, только ссылка в логике (window.cpp); IDM_LANG_UDLCOLLECTION_PROJECT_SITE — вне генератора, только ссылка в логике (window.cpp); IDM_LANG_USER — вне генератора, реализован отдельно (languages.cpp, user-defined-languages.cpp); IDM_LANG_USER_DLG — вне генератора, реализован отдельно (ui-language.cpp, user-defined-languages.cpp) |
| Региональные кодировки (IDM_FORMAT_*) | 46/46 | — |

## Контекстное меню редактора

Образец оригинала — CONTEXTMENU_XML_CONTENT (NppConstants.h): команды Edit по именам (Cut, Copy, Paste, Delete, Select all, Begin/End Select, Begin/End Select in Column Mode, UPPERCASE, lowercase, Open File, Search on Internet, Toggle Single Line Comment, Block Comment, Block Uncomment, Hide lines) и числовые id семейства стилей токенов Mark: IDM_SEARCH_CLEARALLMARKS, IDM_SEARCH_MARKALLEXT1, IDM_SEARCH_MARKALLEXT2, IDM_SEARCH_MARKALLEXT3, IDM_SEARCH_MARKALLEXT4, IDM_SEARCH_MARKALLEXT5, IDM_SEARCH_MARKONEEXT1, IDM_SEARCH_MARKONEEXT2, IDM_SEARCH_MARKONEEXT3, IDM_SEARCH_MARKONEEXT4, IDM_SEARCH_MARKONEEXT5, IDM_SEARCH_UNMARKALLEXT1, IDM_SEARCH_UNMARKALLEXT2, IDM_SEARCH_UNMARKALLEXT3, IDM_SEARCH_UNMARKALLEXT4, IDM_SEARCH_UNMARKALLEXT5. Порт больше не зашивает сокращённый список: при первом запуске создаёт только отсутствующий contextMenu.xml с байт-точным шаблоном, при каждом запуске читает пользовательский XML и разрешает numeric id (включая id=0 как разделитель), MenuEntryName/MenuItemName рекурсивно в английском ресурсе, PluginEntryName/PluginCommandItemName через подменю плагина, FolderName/TranslateID и ItemNameAs в исходном порядке. Неразрешённые строки пропускаются; повреждённый XML не перезаписывается и, как в оригинале без пользовательского набора, возвращает детерминированное родное меню Scintilla Undo/Redo/Cut/Copy/Paste/Delete/Select All. Структурно подтверждены все 11 механизмов; поведение EN/RU доказывает tests/editor-context.cpp: стандартный шаблон, XML Tools Pretty print, кириллическое подменю, порядок/разделители/alias, вторая область, Undo, редактирование через обычную вкладку и restart.

## Согласованное отложенное поведение первого выпуска (2)

Не пробелы и не реализация: решение пользователя — обновление установкой нового пакета в тот же префикс, встроенная проверка обновлений не переносится в первом выпуске.

| Команда | Меню | Строка ресурса | Основание |
| --- | --- | --- | --- |
| IDM_CONFUPDATERPROXY | &? | Set Updater Proxy... | настройка proxy встроенного обновлятора — отложена вместе с WinGUp |
| IDM_UPDATE_NPP | &? | Update Notepad++ | встроенная проверка обновлений WinGUp отложена решением пользователя; согласованный путь — установка нового пакета в тот же префикс (tests/upgrade.py) |

## Открытые пробелы без обработчика (0 команд, семейства учтены выше)

| Команда | Меню | Строка ресурса | Сочетание по умолчанию |
| --- | --- | --- | --- |

## Ссылка в логике без именующего теста (58 отдельных команд, без семейств)

Сводный счётчик выше считает единицами: всего logic-only единиц 59 — 58 отдельных команд (перечислены ниже) и 1 сгруппированных семейств по одной единице каждое, чьё покрытие отчитано разделом «Семейства», а не построчно.

| Команда | Меню | Строка ресурса | Связь |
| --- | --- | --- | --- |
| IDM_EDIT_SPLIT_LINES | &Edit › &Line Operations | Split Lines | edit-commands.h |
| IDM_EDIT_CURRENTDIRTOCLIP | &Edit › Cop&y to Clipboard | Copy Current Dir. Path | window.cpp |
| IDM_EDIT_FILENAMETOCLIP | &Edit › Cop&y to Clipboard | Copy Current Filename | window.cpp |
| IDM_EDIT_FULLPATHTOCLIP | &Edit › Cop&y to Clipboard | Copy Current Full File path | window.cpp |
| IDM_FOCUS_ON_FOUND_RESULTS | &Search | Search Results &Window | window.cpp |
| IDM_SEARCH_NEXT_BOOKMARK | &Search › &Bookmark | Next Bookmark | bookmarks.h |
| IDM_SEARCH_PREV_BOOKMARK | &Search › &Bookmark | Previous Bookmark | bookmarks.h |
| IDM_VIEW_SYNSCROLLV | &View | Sy&nchronize Vertical Scrolling | window.cpp |
| IDM_VIEW_SYNSCROLLH | &View | Syn&chronize Horizontal Scrolling | window.cpp |
| IDM_VIEW_ZOOMOUT | &View › &Zoom | Zoom &Out (Ctrl+Mouse Wheel Down) | shortcut-mapper.h, window.cpp |
| IDM_VIEW_FOLD_1 | &View › Fold Level | 1 | folding.h |
| IDM_VIEW_FOLD_2 | &View › Fold Level | 2 | folding.h |
| IDM_VIEW_FOLD_3 | &View › Fold Level | 3 | folding.h |
| IDM_VIEW_FOLD_4 | &View › Fold Level | 4 | folding.h |
| IDM_VIEW_FOLD_5 | &View › Fold Level | 5 | folding.h |
| IDM_VIEW_FOLD_6 | &View › Fold Level | 6 | folding.h |
| IDM_VIEW_FOLD_7 | &View › Fold Level | 7 | folding.h |
| IDM_VIEW_FOLD_8 | &View › Fold Level | 8 | folding.h |
| IDM_VIEW_TAB3 | &View › Ta&b | 3rd Tab | арифметический цикл по диапазону id |
| IDM_VIEW_TAB4 | &View › Ta&b | 4th Tab | арифметический цикл по диапазону id |
| IDM_VIEW_TAB5 | &View › Ta&b | 5th Tab | арифметический цикл по диапазону id |
| IDM_VIEW_TAB6 | &View › Ta&b | 6th Tab | арифметический цикл по диапазону id |
| IDM_VIEW_TAB7 | &View › Ta&b | 7th Tab | арифметический цикл по диапазону id |
| IDM_VIEW_TAB8 | &View › Ta&b | 8th Tab | арифметический цикл по диапазону id |
| IDM_VIEW_TAB9 | &View › Ta&b | 9th Tab | арифметический цикл по диапазону id |
| IDM_VIEW_TAB_COLOUR_2 | &View › Ta&b | Apply Color 2 | арифметический цикл по диапазону id |
| IDM_VIEW_TAB_COLOUR_4 | &View › Ta&b | Apply Color 4 | арифметический цикл по диапазону id |
| IDM_VIEW_TAB_COLOUR_5 | &View › Ta&b | Apply Color 5 | window.cpp |
| IDM_VIEW_TAB_START | &View › Ta&b | First Tab | window.cpp |
| IDM_VIEW_TAB_END | &View › Ta&b | Last Tab | window.cpp |
| IDM_VIEW_TAB_MOVEBACKWARD | &View › Ta&b | Move Tab Backward | window.cpp |
| IDM_VIEW_TAB_MOVEFORWARD | &View › Ta&b | Move Tab Forward | window.cpp |
| IDM_VIEW_GOTO_END | &View › Ta&b | Move to End | window.cpp |
| IDM_VIEW_UNFOLD_1 | &View › Unfold Level | 1 | folding.h |
| IDM_VIEW_UNFOLD_2 | &View › Unfold Level | 2 | folding.h |
| IDM_VIEW_UNFOLD_3 | &View › Unfold Level | 3 | folding.h |
| IDM_VIEW_UNFOLD_4 | &View › Unfold Level | 4 | folding.h |
| IDM_VIEW_UNFOLD_5 | &View › Unfold Level | 5 | folding.h |
| IDM_VIEW_UNFOLD_6 | &View › Unfold Level | 6 | folding.h |
| IDM_VIEW_UNFOLD_7 | &View › Unfold Level | 7 | folding.h |
| IDM_VIEW_UNFOLD_8 | &View › Unfold Level | 8 | folding.h |
| IDM_WINDOW_SORT_FS_ASC | &Window › Sort By | Content Length Ascending | арифметический цикл по диапазону id |
| IDM_WINDOW_SORT_FS_DSC | &Window › Sort By | Content Length Descending | арифметический цикл по диапазону id |
| IDM_WINDOW_SORT_FD_ASC | &Window › Sort By | Modified Time Ascending | арифметический цикл по диапазону id |
| IDM_WINDOW_SORT_FN_DSC | &Window › Sort By | Name Z to A | арифметический цикл по диапазону id |
| IDM_WINDOW_SORT_FP_ASC | &Window › Sort By | Path A to Z | арифметический цикл по диапазону id |
| IDM_WINDOW_SORT_FP_DSC | &Window › Sort By | Path Z to A | арифметический цикл по диапазону id |
| IDM_WINDOW_SORT_FT_ASC | &Window › Sort By | Type A to Z | арифметический цикл по диапазону id |
| IDM_WINDOW_SORT_FT_DSC | &Window › Sort By | Type Z to A | арифметический цикл по диапазону id |
| IDM_FILEBROWSER_ADDROOT | Папка как Проект | IDM_FILEBROWSER_ADDROOT | workspace-panel.h |
| IDM_FILEBROWSER_CMDHERE | Папка как Проект | IDM_FILEBROWSER_CMDHERE | workspace-panel.h |
| IDM_FILEBROWSER_COPYFILENAME | Папка как Проект | IDM_FILEBROWSER_COPYFILENAME | workspace-panel.h |
| IDM_FILEBROWSER_COPYPATH | Папка как Проект | IDM_FILEBROWSER_COPYPATH | workspace-panel.h |
| IDM_FILEBROWSER_EXPLORERHERE | Папка как Проект | IDM_FILEBROWSER_EXPLORERHERE | workspace-panel.h |
| IDM_FILEBROWSER_OPENINNPP | Папка как Проект | IDM_FILEBROWSER_OPENINNPP | workspace-panel.h |
| IDM_FILEBROWSER_REMOVEALLROOTS | Папка как Проект | IDM_FILEBROWSER_REMOVEALLROOTS | workspace-panel.h |
| IDM_FILEBROWSER_REMOVEROOTFOLDER | Папка как Проект | IDM_FILEBROWSER_REMOVEROOTFOLDER | workspace-panel.h |
| IDM_PROJECT_SAVEACOPYASWS | Проект | IDM_PROJECT_SAVEACOPYASWS | project-panel.h |

## Переводы команд (nativeLang)

Выборка: команды главного меню с числовым id (без панелей и вкладки — они в других разделах XML, без сгруппированных семейств и динамики). Для строки, которой нет в <Commands> самого оригинала, действует исходный fallback — английский текст ресурса меню; это НЕ недостающий перевод, а устройство оригинала.

| Ресурс | Строк в <Commands> | Из выборки имеют запись | Без записи в оригинале (fallback) |
| --- | ---: | ---: | --- |
| english.xml | 339 | 318/338 | 20: IDM_VIEW_FOLD_1, IDM_VIEW_FOLD_2, IDM_VIEW_FOLD_3, IDM_VIEW_FOLD_4, IDM_VIEW_FOLD_5, IDM_VIEW_FOLD_6… |
| russian.xml | 341 | 318/338 | 20: IDM_VIEW_FOLD_1, IDM_VIEW_FOLD_2, IDM_VIEW_FOLD_3, IDM_VIEW_FOLD_4, IDM_VIEW_FOLD_5, IDM_VIEW_FOLD_6… |

Выборки EN и RU по наличию записи совпадают полностью — языкового расхождения нет. Совпадение самих подписей проверяется живой сверкой tests/menu-parity.

## Поведенческие доказательства по группам

| Группа | Сценарии |
| --- | --- |
| Файл: открытие/сохранение/сессии | documents.cpp, system-readonly.cpp, sessions.py, absent-files.py — открытие, правка, сохранение по байтам, POSIX write bits с консервативным восстановлением, авария и восстановление черновиков; binary-asis.cpp — явная запись невалидных байтов UTF-8 как есть по выбору пользователя при Save As после предупреждения EN/RU (отмена default/Esc, выбор каждый раз, точные байты буфера без BOM/EOL/NUL-обрезки, защита цели и ревизии, смена цели или содержимого во время вопроса — отказ без затирания, клон чист по новому пути), при этом обычное сохранение именованного файла, Save a Copy и autosave сохраняют прежний отказ |
| Правка строк/пробелы/сортировка | line-sort.cpp (16 команд на эталонах), blank-operations.cpp (8 команд, ожидания выведены из обработчиков оригинала), comments.cpp (5 команд по langs.model.xml), column-editor.cpp, edit-commands.cpp |
| Буфер обмена | clipboard-history.cpp — история и вставка из панели |
| Панель «Таблица символов ASCII» | character-panel.cpp — шесть столбцов nativeLang, строки 0..255, Enter/двойной щелчок, два шага Undo с выделением, NUL, &amp;, read-only, Windows-1251 и отказ непредставимой записи |
| Поиск и замена | find-in-files.py, replace-in-files.py, mark-dialog.cpp, mark-styles.cpp — включая пакетную замену с отменой; search-extras.cpp — инкрементальный поиск, поиск символов в диапазоне 0–255 с NUL, Change History (навигация, undo/redo, обе области, очистка без потери dirty) |
| Кодировки и концы строк | encodings.cpp, file-language.cpp, sessions.py (CP932/CP950 по байтам), documents.cpp (EOL), data-safety.cpp — Convert/выбор UTF-16 LE/BE с реальными сохранениями по BOM и байтам, CR/CRLF с NUL и повторным чтением пяти файлов |
| Языки Lexilla | languages.cpp — выбор языка меняет подсветку и сохраняется |
| Определяемые пользователем языки (UDL) | user-defined-languages.cpp — именованные языки из реальных XML: определение по расширению и -udl, динамическое меню, клон в двух областях, стили токенов LexUser, Function List по эталонам оригинала, правка/переименование/удаление/импорт/экспорт через modeless-панель с отказами по свежести и сохранностью foreign XML, конкурентные процессы, restart; общий пункт User-Defined (IDM_LANG_USER): всегда видимая и активная команда меню в пустой и непустой коллекции EN/RU, галочка и ручной выбор, живой предпросмотр безымянного scratch-определения без записи профиля, сохранность байтов/Undo/выделения/dirty, независимость соседних вкладок, клон, сессия с локализованной подписью и восстановление обычным текстом (NppIO.cpp:2586), коллизия имени с подписью общего пункта по приоритету текущей локализации (getLangFromMenuName), manualLanguage не переживает понижение ни в XML-импорте, ни во внутреннем снимке (числовой id сначала применяет конфликтующий именной язык, подпись понижает — флаг снимается) — Save As после перезапуска определяет язык заново в обеих ветках коллизии, явные встроенные выборы и уцелевший под другим языком интерфейса именной язык сохраняются; сопоставление имён UDL для сессии чувствительно к регистру (lstrcmp оригинала) |
| Вкладки и две области | tab-context.cpp, split-views.py, pinned-tabs.cpp, windows-dialog.cpp, data-safety.cpp — Close All Unchanged/To Right настоящими командами: промпты, отмена без отката, клон, Undo; Set/Clear Read-Only for All в обеих областях |
| Панель «Папка как Проект» | workspace.py — корни, контекстные команды, терминал/PowerShell |
| Проект-панели | project-panel.py — XML-области, команды редактирования, сохранение копии, wstree — связный сценарий команд дерева реальными QAction в EN/RU (новая область/проект/папка/переименование, добавление файлов и из каталога с hidden/cycle-защитой, отмена, удаление с отказом/подтверждением, сохранение и повторное открытие), wsrelocalize — перевод диалога изменения пути файла |
| Панель «Карта документа» | document-map.cpp — миниатюра общего документа, клик/перетаскивание и колесо прокручивают редактор, обратная синхронизация зоны, клон в двух областях, сохранность выделения/Undo/байтов, восстановление после перезапуска в EN/RU |
| Панель «Список Функций» | function-list.cpp — разбор штатными XML оригинала через Scintilla-regex: структуры C++/Python в EN/RU, ложные объявления в комментариях/строках, навигация Enter/двойной щелчок после сдвига строк dirty-буфера с независимым Undo, исчезновение удалённого, фильтр/сортировка/перезагрузка, большой файл, приоритет пользовательского парсера, keep-state через Preferences, граница -nosession; покрытие 36/36 не-UDL пар PowerEditor/Test/FunctionList видимым деревом против эталонного JSON |
| Внешние программы | desktop-folders.py — терминал/PowerShell/стандартное приложение через реальные запуски-рекордеры |
| Переводы интерфейса | ui-language.cpp, preferences-language.cpp, file-language.cpp — подписи против nativeLang, живой перевод уже созданных Find/GoTo/IncrementalFind/FindCharsInRange/ColumnEditor и панели UDL: точные строки EN/DE/RU видимых и скрытых поверхностей, сохранность ввода и байт-в-байт неизменный seeded mini.xml |
| Макросы | macros.cpp — запись физических клавиш и команд Scintilla, воспроизведение на другой вкладке, одиночное Undo всего прохода, read-only без изменений, режим до конца файла с защитой от отсутствия продвижения, совместимость формата shortcuts.xml (Ctrl+Shift+F9, экранированный &, SCI_REPLACESEL/SCI_CHARLEFT, нормализация CR/LF в SCI_NEWLINE), сохранение нового макроса с чужими секциями |
| Shortcut Mapper | shortcut-mapper.cpp — 5 вкладок nativeLang EN/RU (Основные, Макросы, Команды Запуска, Плагины, Scintilla), фильтр и очистка, обнаружение конфликтов между вкладками, живое переназначение и очистка QAction/Scintilla/XML Tools, сохранение shortcuts.xml с чужими секциями и восстановление после перезапуска, отказ перезаписи битого shortcuts.xml |
| Style Configurator и темы | style-configurator.cpp/.h + приёмка packaging.py — EN/RU меню и вложенные подписи, живой предпросмотр SCI_STYLEGETFORE/BACK/FONT в двух областях, отмена/Yes-No переключения тем, импорт XML из кириллического каталога с пробелами, отказ перезаписи при совпадении имени и неисправном каталоге, foreign XML, Document map и theme WordsStyle keywords после перезапуска |
| Плагины | xmltools.py, plugin-import.cpp, desktop-folders.py + приёмка packaging.py/upgrade.py на X11/Wayland — XML Tools Pretty print по эталону QuickXml, импорт native `.so` только с экспортом nppPluginEntry, snapshot байтов при подтверждении, отказы changed/in-place/missing, rootlink и Config/disabled/hidden имён, Open Plugins Folder через FileManager1, отсутствие дублей, сохранность пользовательского плагина при upgrade |
| Группы пробелов из раздела выше | доказательств нет — команды не обслуживаются |

## Воспроизводимая сверка живого меню

tests/menu-parity.cpp (зонд LD_PRELOAD) выводит реальное установленное меню построчно (id, глубина, путь, подпись с легендой, ВСЕ сочетания QAction, enabled/visible) в EN и RU; tests/menu-parity.py сравнивает с ресурсами: точная упорядоченная числовая последовательность с кратностью (не distinct и не подпоследовательность), подписи байт-в-байт с мнемониками & против nativeLang Commands/Item либо исходного fallback, заголовки попапов против Entries/SubEntries nativeLang, полные наборы привязок включая альтернативные (реализованная команда резервирует все клавиши ресурса независимо от временного enabled; нереализованная не резервирует клавиши, но показывает легенду — критерий различения Ctrl+P против Ctrl+S). Динамические строки плагинов отделены явным семейством, сканируемым из регистрации самого плагина. Отрицательные контроли компаратора на копии выгрузки: неверная клавиша, лишний/пропущенный/переставленный id, потеря альтернативной клавиши и мнемоники — все обнаруживаются.
