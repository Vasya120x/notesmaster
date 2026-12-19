# NotesMaster

**NotesMaster** — настольный менеджер заметок на **C++20 / Qt6 Widgets**.

A desktop note-taking application built with **C++20 / Qt6 Widgets**.

## Возможности / Features

- 🌳 **Дерево с вкладками** — заметки организуются в дерево, каждая вкладка — отдельное дерево.
  **Tree with tabs** — notes are organized in a tree; each tab holds its own tree.
- 📝 **Редактор в стиле MS Word** — форматирование текста, таблицы, списки, вставка изображений.
  **MS Word-style editor** — rich text formatting, tables, lists, image insertion.
- 🔍 **Полнотекстовый поиск FTS5** — мгновенный поиск по всем заметкам через SQLite FTS5.
  **FTS5 full-text search** — instant search across all notes via SQLite FTS5.
- 🏷️ **Теги** — маркировка и фильтрация заметок по тегам.
  **Tags** — label and filter notes by tags.
- 🔐 **Шифрование AES-256 + PBKDF2** — защита баз заметок паролем.
  **AES-256 + PBKDF2 encryption** — password protection for note databases.
- 🌐 **English / Русский** — переключение интерфейса на лету.
  **English / Russian** — switch the interface on the fly.

## Скачивание / Download

Готовые пакеты доступны на странице релизов: **https://github.com/Vasya120x/notesmaster/releases**

Ready-made packages are available on the releases page: **https://github.com/Vasya120x/notesmaster/releases**

| ОС / OS | Пакет / Package |
|---|---|
| Windows | `NotesMaster-Windows-x64.zip` |
| Linux | `NotesMaster-Linux-x64.tar.gz` |
| macOS | `NotesMaster-macOS.dmg` |

## Локальная сборка / Local Build

### Windows

```bat
deploy_win.bat
```

Скрипт настраивает CMake, собирает Release-версию и упаковывает приложение с DLL в папку `release/`.

The script configures CMake, builds the Release version and packages the application with its DLLs into the `release/` folder.

### Linux (AppImage)

```bash
./build_linux_appimage.sh
```

Скрипт собирает приложение и создаёт переносимый `NotesMaster-x86_64.AppImage` (требуются Qt6 и `libfuse2`).

The script builds the application and produces a portable `NotesMaster-x86_64.AppImage` (requires Qt6 and `libfuse2`).

### macOS

```bash
brew install cmake ninja qt@6
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$(brew --prefix qt@6)"
cmake --build build --parallel
```

Установите зависимости через Homebrew, соберите проект CMake'ом и упакуйте в `.dmg` с помощью `macdeployqt`.

Install the dependencies via Homebrew, build the project with CMake and package it into a `.dmg` using `macdeployqt`.

## Требования / Requirements

- Компилятор с поддержкой C++20 / C++20-capable compiler
- Qt 6 (Widgets, Sql)
- CMake 3.16+

---

## ❤️ Поддержка проекта / Support

Программа распространяется бесплатно с открытым исходным кодом.

This software is free and open-source.

**Донат (Bitcoin / BTC):**

`bc1q5fxgky50cmck5pxyt6rzl9f9xw8mytnkd0n7hl`

**Почта для пожеланий, предложений и комментариев / Feedback & comments:**

`status.off@mail.ru`
