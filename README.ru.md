<p align="center">
  <img src="README/logo.png" alt="Salaat Journal" width="160"/>
</p>

<h1 align="center">Salaat Journal</h1>

<p align="center">
  Журнал намазов для Windows XP и новее.<br>
  Нативный Win32 / Common Controls · C++17 · 32-бит.
</p>

<p align="center">
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-GPLv3-blue.svg" alt="Лицензия: GPL v3"/></a>
  <a href="https://www.windows.com/"><img src="https://img.shields.io/badge/Windows-XP%2B-0078D6?logo=windows&amp;logoColor=white" alt="Windows XP+"/></a>
  <a href="https://en.cppreference.com/w/cpp/17"><img src="https://img.shields.io/badge/C%2B%2B-17-00599C?logo=c%2B%2B&amp;logoColor=white" alt="C++17"/></a>
  <a href="https://learn.microsoft.com/windows/win32/api/_winmsg/"><img src="https://img.shields.io/badge/UI-Win32%20%2F%20Common%20Controls-6E6E6E" alt="Win32"/></a>
  <a href="https://github.com/ikhlasulov/salaat-journal/releases"><img src="https://img.shields.io/github/v/release/ikhlasulov/salaat-journal?label=release" alt="Последний релиз"/></a>
</p>

<p align="center">
  <a href="README.md">English</a> · <a href="README.ru.md">Русский</a>
</p>

## Обзор

**Salaat Journal** — бесплатное нативное приложение для Windows, журнал
выполненных намазов. Оно показывает окна молитв на текущий день, позволяет
подтвердить или пропустить намаз, пока открыто его окно, учитывает
пропущенные намазы как долг када, ведёт историю с поиском и экспортирует её
в CSV. Интерфейс построен только на стандартных системных элементах эпохи
Windows XP–11, следует системной теме, цветам и шрифтам и работает без
подключения к сети.

Время молитв рассчитывает 32-битный движок на основе Islamic Tools and
Libraries (ITL). Формат журнала совместим с журналом намазов Namaz
(`tracker.json`, версия 1).

<p align="center">
  <img src="README/today.png" alt="Salaat Journal — Сегодня" width="900"/>
</p>

## Возможности

- **Экран «Сегодня»**: компактный информационный блок на сером фоне
  (следующая/текущая молитва или «Молитвы на сегодня завершены», обратный
  отсчёт, даты по Григорианскому календарю и Хиджре, город и кибла), список
  молитв на всю высоту (Фаджр, Зухр, Аср, Магриб, Иша и опционально Витр) и
  три локальные кнопки («Подтвердить» по умолчанию, «Пропустить»,
  «Изменить…»).
- **Окна молитв**: подтвердить или пропустить молитву, пока открыто её окно;
  `Enter` или двойной щелчок по строке подтверждает выбранный намаз, когда
  это возможно; контекстное меню списка содержит только применимые команды,
  действие по умолчанию выделено полужирным.
- **Статусы**: `pending`, `confirmed`, `auto`, `skipped`, `missed`,
  `made-up`.
- **Долг када**: начальный долг, пропущенные намазы, записи о восполнении и
  перенос старых пропусков в начальный долг при удалении старых записей.
  Кнопка «Восполнить» переводит выбранную пропущенную молитву в статус
  «Восполнено», не создавая отдельную запись када; отдельная запись када
  добавляется через меню «Журнал → Добавить запись када…».
- **История**: фильтры над полноширинным списком («Поиск:», «Статус:»,
  «Период:»), хранение за всё время или заданное число дней, поиск, ручное
  редактирование статуса, удаление записи и записей старше срока хранения;
  локальные кнопки («Изменить…» по умолчанию, «Восполнить», «Удалить») и
  счётчик результатов в статусбаре.
- **Сводка**: три секции с полужирными заголовками без group box — общие
  показатели, долг када по намазам и статус за сегодня; таблицы сами
  подстраивают высоту по строкам, числовые колонки выровнены вправо.
- **Напоминания**: уведомления в области уведомлений при наступлении окна
  молитвы с настраиваемой задержкой после начала времени намаза, интервалом
  и числом повторов; напоминание при запуске для уже открытого окна молитвы
  (можно отключить в параметрах); автоматическое завершение в конце окна;
  напоминание о долге када.
- **Запуск и область уведомлений**: автозапуск при входе в Windows (раздел
  `Run` текущего пользователя), запуск свёрнутым в область уведомлений,
  сворачивание в трей по кнопке закрытия без всплывающего уведомления;
  выход — из меню значка или «Журнал → Выход».
- **Экспорт в CSV**: UTF-8 с BOM, открывается в Excel; названия намазов и
  статусов — на выбранном языке.
- **Локализация**: русский и английский языки, переключаются в параметрах
  без перезапуска приложения.
- **Property sheet «Параметры»**: пять вкладок — «Местоположение», «Расчёт»,
  «Журнал», «Напоминания», «Поправки» — с выровненными полями, без
  групп-рамок и общими элементами «Язык» / «По умолчанию» / «ОК» / «Отмена»
  внизу.
- **Параметры расчёта**: выбор города со встроенным справочником,
  координаты, часовой пояс и летнее время, метод расчёта (Custom, Egypt,
  Karachi Shafi/Hanafi, ISNA, MWL, Umm al-Qura), мазхаб, округление, правила
  высоких широт (ITL 0…15), углы Фаджра/Иши, поправки по намазам
  (`adjust[]`, `dhuhr_minutes`, `maghrib_minutes`) и Витр.
- **Нативный интерфейс**: только стандартные элементы Win32 / Common
  Controls v6: меню, `SysTabControl32` сразу под меню, `SysListView32`,
  статусбар из двух панелей, локальные кнопки страниц, контекстные меню и
  диалоги из ресурсов (с `SysDateTimePick32`, `msctls_updown32`).
  Используются системные цвета, системный шрифт и системная тема; нет
  тулбара, белой панели страниц, собственной отрисовки и самодельных наборов
  иконок (см. `IMPORTANT.md`). Значок приложения собирается из
  `src/assets/app-icon.png` в `src/assets/app.ico`.
- **Макет и перерисовка**: главное окно по умолчанию имеет размер 920×520,
  чтобы все таблицы сводки помещались целиком; при изменении размера и
  переключении вкладок фон страницы и все элементы перерисовываются без
  шлейфов и задвоенных фрагментов.
- **Конфиденциальность**: без телеметрии, учётных записей и доступа в сеть.

<p align="center">
  <img src="README/history.png" alt="Salaat Journal — История" width="440"/>
  <img src="README/summary.png" alt="Salaat Journal — Сводка" width="440"/>
</p>

<p align="center">
  <img src="README/settings.png" alt="Salaat Journal — Параметры" width="440"/>
  <img src="README/journal-settings.png" alt="Salaat Journal — Журнал и напоминания" width="440"/>
</p>

## Установка

### Установщик

Скачайте `SalaatJournal-1.0.18-setup.exe` в разделе
[Releases](https://github.com/ikhlasulov/salaat-journal/releases) и запустите
его. Стандартный мастер установит приложение для всех пользователей:

- на 64-битной Windows — в `C:\Program Files (x86)\Salaat Journal`;
- на 32-битной Windows — в `C:\Program Files\Salaat Journal`.

В папке установки находятся только `SalaatJournal.exe`, `SalaatTime.dll` и
стандартный деинсталлятор (`unins000.exe` / `unins000.dat`). Создаётся ярлык
в меню «Пуск»; ярлык на рабочем столе можно включить дополнительно. Удалить
программу можно через «Установка и удаление программ» / «Программы и
компоненты».

### Переносимый архив

Либо скачайте последний архив в разделе
[Releases](https://github.com/ikhlasulov/salaat-journal/releases), распакуйте
в любую папку и запустите `SalaatJournal.exe`:

```text
SalaatJournal-1.0.18-win32\
  SalaatJournal.exe
  SalaatTime.dll
  LICENSE
  NOTICE
```

Файл `SalaatTime.dll` должен лежать рядом с `SalaatJournal.exe`. Исполняемый
файл статически слинкован с библиотекой MinGW и не требует дополнительных
библиотек на Windows XP и новее (32- и 64-битная Windows).

Данные хранятся в `%APPDATA%\SalaatJournal`. Папку можно переопределить
переменной `SALAAT_JOURNAL_DATA_DIR`, путь к движку — переменной
`SALAAT_TIME_DLL`.

## Сборка из исходников

Требования: MinGW-w64 (`i686-w64-mingw32-g++`, `i686-w64-mingw32-windres`),
`make` и DLL движка из
[salaattime-engine](https://github.com/ikhlasulov/salaattime-engine).

```bash
git clone https://github.com/ikhlasulov/salaat-journal.git
git clone https://github.com/ikhlasulov/salaattime-engine.git
cd salaattime-engine
./build.sh
cd ../salaat-journal
./build.sh
```

`build.sh` собирает приложение и тесты и создаёт:

```text
dist/SalaatJournal.exe   — 32-битное GUI-приложение
dist/SalaatTime.dll      — движок расчёта времени рядом с приложением
build/test_journal.exe   — консольные тесты ядра
```

Установщик собирается в Inno Setup 5.5.9 Unicode (совместим с Windows XP+)
из `installer/SalaatJournal.iss`:

```text
ISCC.exe installer\SalaatJournal.iss
```

На выходе получается `dist/SalaatJournal-1.0.18-setup.exe`.

Другой путь к движку задаётся так:
`ENGINE_DLL=/path/SalaatTime.dll ./build.sh`. Также доступны цели `make app`,
`make test-dll` и `make clean`.

## Тестирование

Тесты ядра и движка под Wine:

```bash
make test-dll
(cd build && wine test_journal.exe)
```

Ожидаемый результат: `348 passed, 0 failed`.

Скрипт `./test-wine.sh` запускает те же тесты и smoke-тест GUI с Xvfb
(классическое оформление Wine: winecfg → Desktop Integration → No Theme) и
сохраняет RU/EN-скриншоты в `tests/out/`: «Сегодня», «История», «Сводка»,
контекстные меню, «Изменить запись», «Добавить запись када», «Начальный долг
када», «Выбор города», «О программе» и все пять страниц «Параметров» (нужны
`wine`, `xvfb-run`, `xdotool` и ImageMagick или ffmpeg).

Ручной запуск под Xvfb или портативным Wine:

```bash
export DISPLAY=:99
WINEPREFIX=/tmp/wineprefix WINEDEBUG=-all WINEDLLOVERRIDES="mscoree,mshtml=" \
  wine dist/SalaatJournal.exe
```

Для изолированного запуска задайте `SALAAT_JOURNAL_DATA_DIR`.

## Данные

- `%APPDATA%\SalaatJournal\settings.json` — параметры приложения.
- `%APPDATA%\SalaatJournal\tracker.json` — журнал в схеме Namaz
  `version: 1` (`settings`, `qada`, `days`, `last_day`). Записи содержат
  снимок (`scheduled`, `start_epoch`, `notify_epoch`, `deadline_epoch`),
  поэтому смена города, метода или часового пояса не переписывает историю.
- Настройки других приложений не читаются и не изменяются.

Запись файлов атомарная: временный файл, `FlushFileBuffers`, затем
`MoveFileEx(MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)`.

## Окна молитв

- Фаджр: Фаджр → восход.
- Зухр: Зухр → Аср.
- Аср: Аср → Магриб.
- Магриб: Магриб → Иша.
- Иша: Иша → следующий Фаджр.
- Витр (если включён): последняя треть ночи от Магриба до следующего
  Фаджра.

Поправка `dst` сдвигает местное время так же, как в движке
(`gmtDiff + dst`); `adjust[]`, `dhuhr_minutes` и `maghrib_minutes`
применяются после расчёта движка. Задержка напоминания сдвигает только
момент показа уведомления; сохранённое окно молитвы не меняется.

## Структура проекта

```text
src/
  main.cpp           точка входа, загрузка настроек/движка/журнала
  mainwindow.*       главное окно Win32, ListView, трей, напоминания, диалоги
  dialogs.*          диалоги из ресурсов и страницы параметров
  journal.*          ядро журнала: окна, статусы, када, история, CSV, JSON
  engine.*           динамическая загрузка SalaatTime.dll и вызов getPrayer
  settings.*         settings.json и параметры журнала
  json.*             минимальный JSON-парсер/сериализатор
  util.*             даты, UTF-8/UTF-16, атомарная запись файлов
  localize.*         переключение языка интерфейса (русский/английский)
  hijri.*, hijri_ru.* конвертация и форматирование дат Хиджры
  cities.*           справочник городов из встроенного ресурса
  salaat_time.h      ABI SalaatTime.dll
  app.rc, app.manifest, resource.h
  third_party/hijri/ оригинальная библиотека Hijri (Arabeyes)
tests/
  test_journal.cpp   тесты ядра и движка
  Containerfile.wine описание контейнера для тестов под Wine
installer/
  SalaatJournal.iss  скрипт установщика Inno Setup
README/              логотип и снимки интерфейса
tools/
  gen_app_ico.py     собирает src/assets/app.ico из app-icon.png
IMPORTANT.md         обязательные правила интерфейса
```

## Благодарности

- **Движок расчёта времени**: отдельный проект
  [salaattime-engine](https://github.com/ikhlasulov/salaattime-engine),
  обёртка над [Islamic Tools and Libraries
  (ITL)](https://github.com/arabeyes-org/ITL) (Arabeyes / Thamer Mahmoud,
  LGPL-2.1-or-later).
- **Конвертация Хиджры**: библиотека Hijri (Arabeyes, Nadim Shaikli,
  LGPL-2.1-or-later).
- **Формат журнала**: совместимость с Namaz `tracker.json` версии 1.
- **Значок приложения**: на основе [набора иконок Tango](https://commons.wikimedia.org/wiki/Tango_icons) (Tango Desktop
  Project).

Подробности — в [THIRD_PARTY.md](THIRD_PARTY.md).

## Лицензия

Copyright (C) 2026 Ikhlasulov.

Salaat Journal — свободное программное обеспечение: его можно
распространять и/или изменять на условиях **GNU General Public License,
версия 3 или новее**. Полный текст — в [LICENSE](LICENSE). Сторонние
компоненты описаны в [THIRD_PARTY.md](THIRD_PARTY.md).

## Автор

**Ikhlasulov** — [github.com/ikhlasulov](https://github.com/ikhlasulov)

Сообщения об ошибках и предложения приветствуются.
