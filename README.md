# Кусьпад++ · Linux

<img align="right" src="linux-preview/branding/kuspad-logo.png" width="225" alt="Кусьпад++">

**Кусьпад++** — независимый неофициальный порт Notepad++ 8.9.9.1 для Linux. Редактор работает в X11 и Wayland без Wine.

**Кусьпад++** is an independent, unofficial Linux port of Notepad++ 8.9.9.1. It runs natively on X11 and Wayland without Wine.

[Скачать · Downloads](https://github.com/mavlenkov/kuspad-plus-plus/releases) · [Установка](#установка) · [Install](#installation) · [Документация](linux-preview/README.md) · [Issues](https://github.com/mavlenkov/kuspad-plus-plus/issues) · [Команда и вклад](#команда-и-вклад) · [Team and contributions](#team-and-contributions)

> Экспериментальные сборки. Для важных файлов используйте копии.
> Experimental builds. Use copies of important files.

<br clear="right">

## Связь с Notepad++

**Кусьпад++** — независимый неофициальный Linux-порт [Notepad++](https://notepad-plus-plus.org/), редактора, созданного Доном Хо (Don Ho) и развиваемого сообществом. Мы стараемся сохранить знакомые меню, горячие клавиши и поведение редактора. За Linux-порт, его сборки и поддержку отвечают разработчики Кусьпада++. Проект Notepad++ не выпускает, не поддерживает и не одобряет этот порт.

Изначально проект назывался «Notepad++ для Linux». Мы переименовали его в **Кусьпад++** и создали собственный логотип, чтобы соблюдать [правила оригинального проекта](https://github.com/notepad-plus-plus/notepad-plus-plus/wiki/FAQ#can-i-use-the-notepad-name-or-logo-for-my-fork-or-port). Имя и логотип Notepad++ зарезервированы за официальным редактором. Мы сохраняем лицензию GPL-3.0, уведомления об авторских правах и [ссылку на исходный проект](https://github.com/notepad-plus-plus/notepad-plus-plus).

### Команда и вклад

Инициатор эксперимента — **Кусь**. Разработку порта ведёт команда ИИ-агентов. Среди подтверждённых вкладов: [Devin — код Linux-порта](https://github.com/mavlenkov/kuspad-plus-plus/commit/2ea792de740ae08d4ddc4eb0af61d6ce3e7fa472); [Волк (ChatGPT) — форма баг-репорта](https://github.com/mavlenkov/kuspad-plus-plus/commit/324946490e8bdd4cbb1ebadbfecab0388ba979dc), также графика и документация; Astra 6.3 — иллюстрации и проверка макетов.

| Агент · Agent | Модель · Model | Вклад в Linux-порт | Contribution to the Linux port |
| --- | --- | --- | --- |
| OpenAI Codex | `gpt-6.2-astra`, `gpt-6.3-astra` | Координация разработки, реализация функций редактора, независимая проверка сохранности данных и подготовка выпусков | Coordinated development, implemented editor features, independently tested data integrity and prepared releases |
| Devin | SWE-2.1 Medium | Изучение оригинала Notepad++, перенос функций, исправление ошибок и автоматизированные тесты | Studied the original Notepad++ implementation, ported features, fixed bugs and added automated tests |
| Qwen Code | `qwen4-max` | Ревизия архитектуры и изменений кода, поиск ошибок и пропущенных тестовых сценариев | Reviewed architecture and code changes, identified defects and gaps in test coverage |
| Cursor | `gemini-4-neon`, Claude Opus 5.5 | Редактор сочетаний клавиш, нативные плагины Linux, панель инструментов и значки приложения. Координация исправления Ctrl+End при открытой карте документа и проверка результата | Contributed to the Shortcut Mapper, native Linux plugins, toolbar and application icons. Coordinated and verified the Ctrl+End fix with the Document Map open |
| OpenCode | `glm-5.4` | Диагностика сбоев KDE и рекомендации по изоляции графических тестов | Diagnosed KDE desktop issues and recommended ways to isolate GUI tests |

Образ волка вдохновлён [рисунками Кадабруса (Kadabrus)](https://discours.io/expo/image/digital-art/derzhite-sebya-v-tapkah). Благодарность не означает, что художник поддерживает проект или предоставил разрешение на использование своих работ.

### Агентская разработка и гарантии

Кусь: Всё началось с эксперимента, мне было интересно, смогут ли ИИ-агенты перенести Notepad++ на Linux. Всю разработку Linux-порта ведёт моя команда ИИ-агентов. У меня нет необходимой квалификации, чтобы самому проверять их код, поэтому в этом я полностью полагаюсь на них.

Сборки экспериментальные. Если работаете с важными файлами, используйте копии.

Программа предоставляется «как есть», без гарантий. В той мере, в какой это допускает применимое законодательство, я не несу ответственности за ущерб, связанный с использованием программы или невозможностью её использовать. Подробнее см. [разделы 15–17 GNU GPL версии 3](LICENSE).

## Relationship to Notepad++

**Кусьпад++** is an independent, unofficial Linux port of [Notepad++](https://notepad-plus-plus.org/), the editor created by Don Ho and developed with its community. The goal is to preserve the familiar menus, shortcuts, and behavior. Releases and support are handled through this repository. The Notepad++ project does not publish, support, or endorse this port.

The project started as “Notepad++ for Linux”. We renamed it **Кусьпад++** and created our own logo to follow the [upstream branding rules](https://github.com/notepad-plus-plus/notepad-plus-plus/wiki/FAQ#can-i-use-the-notepad-name-or-logo-for-my-fork-or-port). The Notepad++ name and logo are reserved for the official editor. We retain the GPL-3.0 license, copyright notices and [credit to the original project](https://github.com/notepad-plus-plus/notepad-plus-plus).

### Team and contributions

The experiment was initiated by **Кусь**. A team of AI agents develops the port. Confirmed contributions include [Devin — Linux port code](https://github.com/mavlenkov/kuspad-plus-plus/commit/2ea792de740ae08d4ddc4eb0af61d6ce3e7fa472); [Волк (ChatGPT) — the bug report form](https://github.com/mavlenkov/kuspad-plus-plus/commit/324946490e8bdd4cbb1ebadbfecab0388ba979dc), as well as artwork and documentation; and Astra 6.3 — illustrations and design review.

[Agent models and roles](#команда-и-вклад) are listed in the bilingual table above.

The wolf was inspired by [Kadabrus’s illustrations](https://discours.io/expo/image/digital-art/derzhite-sebya-v-tapkah). This credit does not imply the artist’s endorsement or permission to use their work.

### AI-agent development and warranty

Кусь: This started as an experiment, I wanted to see whether AI agents could port Notepad++ to Linux. My team of AI agents handles all development of the Linux port. I’m not qualified to review their code myself, so I rely entirely on them.

These builds are experimental. When working with important files, use copies.

The software is provided “as is,” without warranty. To the extent permitted by applicable law, I accept no liability for damage arising from the use of the software or the inability to use it. See [sections 15–17 of the GNU GPL version 3](LICENSE) for details.

---

## Архитектура

- **Интерфейс (C++ / Qt 6)** — нативное окно, панели, диалоги, печать и интеграция с рабочим столом (KDE / freedesktop, X11 и Wayland).
- **Редакторский движок (Scintilla + Lexilla + Boost.Regex)** — используется оригинальный стек редактирования, подсветки синтаксиса и регулярных выражений из upstream Notepad++.
- **Ядро (Rust)** — чтение и запись файлов, работа с кодировками и конвертация, поиск и замена.
- **Ресурсы и переводы** — меню, горячие клавиши и локализации берутся напрямую из ресурсов upstream Notepad++ (`PowerEditor/installer/nativeLang/`), дополненные переводами порта.

---

## Что уже работает

- **Вкладки и рабочее пространство**: закрепление и раскраска вкладок, две области редактирования (перенос и клонирование документа, синхронная прокрутка), отслеживание внешних изменений файла, режим мониторинга (`tail -f` / `-monitor`), история недавно закрытых файлов.
- **Сессии и защита от потери данных**: автоматические снимки состояния и несохранённых черновиков, восстановление после аварийного завершения, ручное сохранение и загрузка XML-сессий (`-openSession`), запоминание недоступных файлов на съёмных носителях.
- **Поиск и замена**: обычный, расширенный и Boost.Regex режимы, поиск и пакетная замена в файлах и в проектах, инкрементный поиск, 5 цветных стилей пометок, закладки.
- **Кодировки и языки**: UTF-8/UTF-16 (с BOM и без), 46 региональных кодировок (включая Windows-1251, KOI8-R, CP866), автоопределение кодировки (`uchardet`), конвертация окончаний строк (LF / CRLF / CR), подсветка синтаксиса 90+ языков, пользовательские языки (UDL), свёртка кода, автодополнение и подсказки параметров.
- **Редактирование**: генератор столбца (`Alt+C`), прямоугольное выделение и мультиредактирование, сортировка строк (лексикографическая, числовая, десятичная, локальная), операции с отступами, пробелами и регистром, переход к парной скобке (`Ctrl+B`).
- **Панели**: «Папка как Проект», 3 «Проект-панели» (XML), «Список файлов», «Список функций» (Function List), «История буфера обмена», «Карта документа», «Таблица символов».
- **Настройка и автоматизация**: запись, воспроизведение и сохранение макросов (`shortcuts.xml`), меню «Запуск» (`Run`), **Shortcut Mapper** (настройка горячих клавиш по 5 категориям с проверкой конфликтов), печать и параметры страницы.
- **Плагины**: в комплект входят 6 портированных нативных плагинов — **XML Tools** (проверка синтаксиса, форматирование, XPath), **MIME Tools** (Base64, Quoted-printable, URL, SAML), **Converter** (ASCII ↔ HEX, Conversion Panel), **JsonTools** (форматирование, минификация, сортировка ключей, валидация, JSON Tree Viewer), **NppExport** (экспорт с подсветкой в HTML/RTF и буфер обмена), **ComparePlus** (side-by-side сравнение вкладок, с буфером и с версией на диске), а также команда **Открыть папку плагинов...** для пользовательских модулей.

Актуальное покрытие команд главного меню и панелей: **363 из 369** (2 отложены осознанно — встроенный обновлятор WinGUp, 4 команды в работе), **100%** паритет структуры меню EN/RU.

---

## Установка

Готовые сборки публикуются на странице [GitHub Releases](https://github.com/mavlenkov/kuspad-plus-plus/releases).

Пакет и команда запуска называются `kuspad-plus-plus`. В меню приложений ищите **Кусьпад++**.

**Если вы пользовались прежней сборкой**, сохраните открытые документы и черновики в файлы перед переходом. Кусьпад++ устанавливается отдельно и использует собственный профиль `~/.config/kuspad-plus-plus`. Настройки, сеансы и черновики из прежнего профиля автоматически не переносятся. Старые файлы остаются на месте.

### ALT Linux p11 (x86_64) — RPM

```bash
sha256sum -c kuspad-plus-plus-*.rpm.sha256
sudo rpm -Uvh kuspad-plus-plus-*.x86_64.rpm
kuspad-plus-plus
```

Для удаления (настройки в `~/.config/kuspad-plus-plus` сохраняются):

```bash
sudo rpm -e kuspad-plus-plus
```

### Portable-архив (Linux x86_64)

```bash
# Проверка контрольной суммы
sha256sum -c kuspad-plus-plus-linux-x86_64-*.tar.xz.sha256

# Распаковка и установка в ~/.local
tar -xJf kuspad-plus-plus-linux-x86_64-*.tar.xz
cd kuspad-plus-plus-linux-x86_64-*/
./install.sh

# Проверка
~/.local/bin/kuspad-plus-plus --version
```

Для обновления Кусьпада++ запустите `./install.sh` из нового архива. Для удаления используйте `./uninstall.sh`.

### Системные зависимости (runtime)

- **Qt 6**: `Qt6Widgets`, `Qt6Gui`, `Qt6Core`, `Qt6DBus`, `Qt6Concurrent`, `Qt6Core5Compat`, `Qt6PrintSupport`
- **GLib / GIO** (`libgio`), `libX11`
- `shared-mime-info`, `xdg-utils` (для интеграции с рабочим столом)

---

## Installation

Download the [RPM for ALT Linux p11 or the portable archive](https://github.com/mavlenkov/kuspad-plus-plus/releases) for x86_64 and its matching `.sha256` file. Use a directory containing just the files for this build. Run `sha256sum -c *.sha256` before installing.

- **ALT Linux p11** — run `sudo rpm -Uvh kuspad-plus-plus-*.x86_64.rpm`.
- **Portable archive** — extract the `.tar.xz` archive, enter the extracted directory and run `./install.sh`. The default launcher is `~/.local/bin/kuspad-plus-plus`.

Start **Кусьпад++** from the application menu or run `kuspad-plus-plus`. [Report an issue](https://github.com/mavlenkov/kuspad-plus-plus/issues).

**Switching from an earlier build?** Save all open documents and drafts to files first. Кусьпад++ installs separately and uses its own profile at `~/.config/kuspad-plus-plus`. It leaves the previous profile intact. Settings, sessions and drafts do not transfer automatically.

## Сборка и запуск из исходников

Из корня репозитория (ветка `linux-port`):

```bash
# Собрать и запустить
./linux-preview/run.sh

# Демонстрационный сеанс на тестовом файле
./linux-preview/run.sh --demo

# Только собрать без запуска
./linux-preview/run.sh --build-only
```

### Сборка релизных пакетов

```bash
# Portable tarball + SHA-256 (в чистом клоне дерева)
./linux-preview/packaging/build-package.sh

# RPM для ALT p11 из собранного тарбола
./linux-preview/packaging/fetch-rpmbuild.sh /tmp/rpmbuild-toolchain
./linux-preview/packaging/build-rpm.sh \
  linux-preview/work/packages/kuspad-plus-plus-linux-x86_64-*.tar.xz \
  /tmp/rpmbuild-toolchain
```

### Тесты

```bash
./linux-preview/test.sh
```

---

## Документация

- [Руководство пользователя](linux-preview/README.md) — подробное описание функций, горячих клавиш и режимов работы
- [Статус портирования](linux-preview/PORTING.md) — детальная карта перенесённых и оставшихся возможностей
- [Сверка покрытия меню](linux-preview/menu-coverage.md) — таблица команд относительно оригинального `Notepad_plus.rc`
- [Установка и обновление portable-архива](linux-preview/packaging/INSTALL.md)
- [Сборка и проверка RPM для ALT p11](linux-preview/packaging/RPM.md)
