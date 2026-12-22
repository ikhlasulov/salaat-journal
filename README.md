<p align="center">
  <img src="README/logo.png" alt="Salaat Journal" width="160"/>
</p>

<h1 align="center">Salaat Journal</h1>

<p align="center">
  Muslim prayer journal for Windows XP and later.<br>
  Native Win32 / Common Controls · C++17 · 32-bit.
</p>

<p align="center">
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-GPLv3-blue.svg" alt="License: GPL v3"/></a>
  <a href="https://www.windows.com/"><img src="https://img.shields.io/badge/Windows-XP%2B-0078D6?logo=windows&amp;logoColor=white" alt="Windows XP+"/></a>
  <a href="https://en.cppreference.com/w/cpp/17"><img src="https://img.shields.io/badge/C%2B%2B-17-00599C?logo=c%2B%2B&amp;logoColor=white" alt="C++17"/></a>
  <a href="https://learn.microsoft.com/windows/win32/api/_winmsg/"><img src="https://img.shields.io/badge/UI-Win32%20%2F%20Common%20Controls-6E6E6E" alt="Win32"/></a>
  <a href="https://github.com/ikhlasulov/salaat-journal/releases"><img src="https://img.shields.io/github/v/release/ikhlasulov/salaat-journal?label=release" alt="Latest release"/></a>
</p>

<p align="center">
  <a href="README.md">English</a> · <a href="README.ru.md">Русский</a>
</p>

## Overview

**Salaat Journal** is a free, native Windows application for keeping track of
the five daily prayers. It shows the prayer windows for the current day, lets
you confirm or skip each prayer while its time window is open, tracks missed
prayers as qada debt, keeps a searchable history and exports it to CSV. The
interface uses only standard system controls of the Windows XP–11 era, follows
the system theme, colours and fonts, and works offline.

Prayer times are calculated by a 32-bit engine DLL based on the Islamic Tools
and Libraries (ITL). The journal format is compatible with the Namaz prayer
journal (`tracker.json`, version 1).

<p align="center">
  <img src="README/today.png" alt="Salaat Journal — Today" width="900"/>
</p>

## Features

- **Today view**: compact information block on the dialog face colour
  (next/current prayer or “Prayers for today are complete”, countdown,
  Gregorian/Hijri dates, city and Qibla), a full-height prayer list (Fajr,
  Dhuhr, Asr, Maghrib, Isha and optional Witr) and three local buttons
  (`Confirm` default, `Skip`, `Edit…`).
- **Prayer windows**: confirm or skip a prayer while its window is open;
  `Enter` or double-clicking a row confirms the selected prayer when possible;
  the list context menu contains only applicable commands and marks the
  default action in bold.
- **Statuses**: `pending`, `confirmed`, `auto`, `skipped`, `missed`,
  `made-up`.
- **Qada debt**: initial debt, missed prayers, made-up prayer entries and
  moving old missed prayers to the initial debt when old records are deleted.
  The “Make up” button marks the selected missed prayer as made up in place
  instead of creating a separate qada record; a standalone qada record can
  still be added from “Journal → Add a qada record…”.
- **History**: filters above the full-width list (`Search:`, `Status:`,
  `Period:`), retention for all time or a configured number of days, search,
  manual editing of status, deleting a single entry and deleting records older
  than the retention period; local buttons (`Edit…` default, `Make up`,
  `Delete`) and the result counter in the status bar.
- **Summary**: three sections with bold headings and no group boxes — overall
  statistics, qada debt by prayer and today's status; tables size themselves
  to their rows and numeric columns are right-aligned.
- **Notifications**: tray notifications when a prayer window opens, with a
  configurable delay after the prayer time begins, repeat interval and repeat
  limit; optional reminder at startup for a prayer already in its window
  (can be disabled in Settings); optional automatic completion at the end of
  the window; optional qada debt reminder.
- **Startup and tray**: optional launch at Windows sign-in (current-user
  `Run` registry key), optional start minimized to the notification area,
  minimize to tray on close without a popup notification, exit from the tray
  menu or `Journal → Exit`.
- **CSV export**: UTF-8 with BOM, opens in Excel; localized prayer and status
  names (date, prayer, status, scheduled time, confirmation time, qada flag).
- **Localisation**: English and Russian, switched in Settings without
  restarting the application.
- **Settings property sheet**: five tabs — Location, Calculation, Journal,
  Reminders, Adjustments — with aligned fields, no group frames, and shared
  Language / Defaults / OK / Cancel controls at the bottom.
- **Calculation settings**: city picker with an embedded city database,
  coordinates, time zone and daylight saving time, calculation method
  (Custom, Egypt, Karachi Shafi/Hanafi, ISNA, MWL, Umm al-Qura), madhhab,
  rounding, high-latitude rules (ITL 0…15), Fajr/Isha angles, per-prayer
  adjustments (`adjust[]`, `dhuhr_minutes`, `maghrib_minutes`) and Witr.
- **Native interface**: standard Win32 / Common Controls v6 controls only:
  menu, `SysTabControl32` directly under the menu, `SysListView32`, two-panel
  status bar, local page buttons, context menus and resource dialogs (with
  `SysDateTimePick32`, `msctls_updown32`). System colours, system font and
  system theme are used; there is no toolbar, no white page panel, no custom
  drawing and no custom icon set (see `IMPORTANT.md`). The application icon is
  built from `src/assets/app-icon.png` into `src/assets/app.ico`.
- **Layout and repaint**: the main window defaults to 920×520 so every
  Summary table fits comfortably; resizing and switching tabs repaint the
  whole page background and all controls without trails or duplicated
  fragments.
- **Privacy**: no telemetry, no account and no network access.

<p align="center">
  <img src="README/history.png" alt="Salaat Journal — History" width="440"/>
  <img src="README/summary.png" alt="Salaat Journal — Summary" width="440"/>
</p>

<p align="center">
  <img src="README/settings.png" alt="Salaat Journal — Settings" width="440"/>
  <img src="README/journal-settings.png" alt="Salaat Journal — Journal settings" width="440"/>
</p>

## Installation

### Installer

Download `SalaatJournal-1.0.13-setup.exe` from
[Releases](https://github.com/ikhlasulov/salaat-journal/releases) and run it.
The standard wizard installs the application for all users:

- on 64-bit Windows — to `C:\Program Files (x86)\Salaat Journal`;
- on 32-bit Windows — to `C:\Program Files\Salaat Journal`.

The installation folder contains only `SalaatJournal.exe`, `SalaatTime.dll`
and the standard uninstaller (`unins000.exe` / `unins000.dat`). A Start Menu
shortcut is created; a desktop shortcut is optional. The installer can be
removed later from «Add or Remove Programs» / «Programs and Features».

### Portable archive

Alternatively, download the latest archive from
[Releases](https://github.com/ikhlasulov/salaat-journal/releases), extract it
to any folder and run `SalaatJournal.exe`:

```text
SalaatJournal-1.0.13-win32\
  SalaatJournal.exe
  SalaatTime.dll
  LICENSE
  NOTICE
```

Keep `SalaatTime.dll` next to `SalaatJournal.exe`. The executable is statically
linked with the MinGW runtime and needs no additional runtime libraries on
Windows XP or later (32-bit and 64-bit Windows).

Data is stored in `%APPDATA%\SalaatJournal`. Override the folder with the
`SALAAT_JOURNAL_DATA_DIR` environment variable; override the engine DLL path
with `SALAAT_TIME_DLL`.

## Building from source

Requirements: MinGW-w64 (`i686-w64-mingw32-g++`, `i686-w64-mingw32-windres`),
`make` and the engine DLL from
[salaattime-engine](https://github.com/ikhlasulov/salaattime-engine).

```bash
git clone https://github.com/ikhlasulov/salaat-journal.git
git clone https://github.com/ikhlasulov/salaattime-engine.git
cd salaattime-engine
./build.sh
cd ../salaat-journal
./build.sh
```

`build.sh` builds the application and tests and produces:

```text
dist/SalaatJournal.exe   — 32-bit GUI application
dist/SalaatTime.dll      — prayer-time engine beside the application
build/test_journal.exe   — core test runner
```

The installer is built with Inno Setup 5.5.9 Unicode (Windows XP+ compatible)
from `installer/SalaatJournal.iss`:

```text
ISCC.exe installer\SalaatJournal.iss
```

It produces `dist/SalaatJournal-1.0.13-setup.exe`.

Pass another engine path with `ENGINE_DLL=/path/SalaatTime.dll ./build.sh`.
`make app`, `make test-dll` and `make clean` are available as well.

## Testing

Core and engine tests under Wine:

```bash
make test-dll
(cd build && wine test_journal.exe)
```

Expected result: `348 passed, 0 failed`.

`./test-wine.sh` runs the same tests and a GUI smoke test with Xvfb (classic
Wine appearance: winecfg → Desktop Integration → No Theme) and writes RU/EN
screenshots to `tests/out/`: Today, History, Summary, context menus, Edit,
Add qada record, Initial qada debt, City picker, About and all five Settings
pages (needs `wine`, `xvfb-run`, `xdotool` and ImageMagick or ffmpeg).

Manual launch under Xvfb or a portable Wine:

```bash
export DISPLAY=:99
WINEPREFIX=/tmp/wineprefix WINEDEBUG=-all WINEDLLOVERRIDES="mscoree,mshtml=" \
  wine dist/SalaatJournal.exe
```

Use `SALAAT_JOURNAL_DATA_DIR` for an isolated data folder when testing.

## Data

- `%APPDATA%\SalaatJournal\settings.json` — application settings.
- `%APPDATA%\SalaatJournal\tracker.json` — journal in the Namaz `version: 1`
  schema (`settings`, `qada`, `days`, `last_day`). Entries store a snapshot
  (`scheduled`, `start_epoch`, `notify_epoch`, `deadline_epoch`), so changing
  the city, method or time zone does not rewrite history.
- Other applications' settings are never read or modified.

Files are written atomically: a temporary file, `FlushFileBuffers`, then
`MoveFileEx(MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)`.

## Prayer windows

- Fajr: Fajr → sunrise.
- Dhuhr: Dhuhr → Asr.
- Asr: Asr → Maghrib.
- Maghrib: Maghrib → Isha.
- Isha: Isha → next Fajr.
- Witr (optional): the last third of the night, from Maghrib to the next
  Fajr.

The `dst` flag shifts local time exactly as the engine expects
(`gmtDiff + dst`); `adjust[]`, `dhuhr_minutes` and `maghrib_minutes` are
applied after the engine calculation. The notification delay shifts only the
time at which the reminder is shown; the stored prayer window is unchanged.

## Project structure

```text
src/
  main.cpp           entry point, settings/engine/journal loading
  mainwindow.*       Win32 main window, ListView, tray, reminders, dialogs
  dialogs.*          resource dialogs and settings pages
  journal.*          journal core: windows, statuses, qada, history, CSV, JSON
  engine.*           dynamic loading of SalaatTime.dll and getPrayer calls
  settings.*         settings.json and journal settings
  json.*             minimal JSON parser/serializer
  util.*             dates, UTF-8/UTF-16, atomic file writing
  localize.*         UI language switching (Russian / English)
  hijri.*, hijri_ru.* Gregorian/Hijri conversion and formatting
  cities.*           city database loaded from the embedded resource
  salaat_time.h      SalaatTime.dll ABI
  app.rc, app.manifest, resource.h
  third_party/hijri/ original Arabeyes Hijri library
tests/
  test_journal.cpp   core and engine tests
  Containerfile.wine Wine test container definition
installer/
  SalaatJournal.iss  Inno Setup script for the Windows installer
README/              logo and interface screenshots
tools/
  gen_app_ico.py     builds src/assets/app.ico from app-icon.png
IMPORTANT.md         mandatory UI rules
```

## Credits

- **Prayer-time engine**: the separate
  [salaattime-engine](https://github.com/ikhlasulov/salaattime-engine)
  project wrapping the [Islamic Tools and Libraries
  (ITL)](https://github.com/arabeyes-org/ITL) by Arabeyes / Thamer Mahmoud
  (LGPL-2.1-or-later).
- **Hijri conversion**: Arabeyes Hijri library by Nadim Shaikli
  (LGPL-2.1-or-later).
- **Journal format**: compatible with the Namaz `tracker.json` version 1
  schema.
- **Application icon**: based on the [Tango icon theme](https://commons.wikimedia.org/wiki/Tango_icons) (Tango Desktop
  Project).

See [THIRD_PARTY.md](THIRD_PARTY.md) for details.

## License

Copyright (C) 2026 Ikhlasulov.

Salaat Journal is free software: you can redistribute it and/or modify it
under the terms of the **GNU General Public License, version 3 or later**.
See [LICENSE](LICENSE) for the full text. Third-party components are described
in [THIRD_PARTY.md](THIRD_PARTY.md).

## Author

**Ikhlasulov** — [github.com/ikhlasulov](https://github.com/ikhlasulov)

Bug reports and contributions are welcome.
