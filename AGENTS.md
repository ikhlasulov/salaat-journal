# Инструкция для ИИ-агентов

Тулчейн и скрипты сборки лежат в соседнем каталоге **`../dev-garage`**
(полный путь: `/var/home/ikhlasulov/Userland/Текст/Проекты/Программирование/dev-garage`).
Не ищите компилятор и Wine в `/tmp/opencode`.

- MinGW-w64, make, Xvfb, xdotool, ffmpeg, zip — в toolbox-контейнере `salaat-dev`;
  скрипты гаража сами перезапускаются в нём.
- Portable Wine — `../dev-garage/wine/bin/wine`.
- Inno Setup 5.5.9 (`ISCC.exe`) — в общем префиксе
  `../dev-garage/wineprefix/drive_c/Inno/ISCC.exe`.
- Инструкция: `../dev-garage/README.md`.

Основные команды:

```bash
../dev-garage/scripts/build.sh .
../dev-garage/scripts/test.sh .
../dev-garage/scripts/smoke.sh .
../dev-garage/scripts/installer.sh .
../dev-garage/scripts/zip.sh .
../dev-garage/scripts/make-release.sh .
../dev-garage/scripts/gui.sh .
```


## Интерфейс (после редизайна)

Полные правила — в `IMPORTANT.md`. Кратко:

- Структура: меню → `SysTabControl32` («Сегодня», «История», «Сводка»)
  сразу под меню (тулбара нет) → белые списки на серой поверхности →
  статусбар из двух панелей (контекст + «Долг када: N»). Заголовок окна
  всегда `Salaat Journal`.
- «Сегодня»: компактный серый блок статуса без прогрессбара, список на всё
  окно и три локальные кнопки справа внизу (`Подтвердить` default,
  `Пропустить`, `Изменить…`); контекстное меню с применимыми пунктами.
- «История»: фильтры сверху, полноширинный список (`Када` перед
  `Отмечено`), три кнопки (`Изменить…` default, `Восполнить`, `Удалить`),
  счётчик — в статусбаре.
- «Сводка»: три секции с полужирными заголовками без group box; таблицы без
  внутренней прокрутки, высоты пересчитываются; числовые колонки справа.
- Параметры — property sheet из 5 вкладок («Местоположение», «Расчёт»,
  «Журнал», «Напоминания», «Поправки»), без групп-рамок; внизу язык +
  `По умолчанию`/`ОК`/`Отмена` одинаковой ширины. Диалоги: город, када,
  изменение записи, начальный долг, «О программе» (без кнопки папки данных).
- Удалены `kToolDefs`, `configureActionBar`, `m_toolbar*`, `m_pagePanel`,
  `m_todayProgress`, `m_histCount`, group box сводки; `m_titleFont` не
  добавлять (есть только `m_font`/`m_boldFont`).
- Все строки RU/EN — через `tr(ru, en)`; после смены языка пересчитывать
  раскладку и ширины колонок. Smoke-тест запускает Wine с No Theme
  (winecfg → Desktop Integration → No Theme) и снимает RU/EN скриншоты.

## Общая база

Модули `json`, `atomic_file`, `text_util` (и `search_text` в quran/isnad)
лежат в `third_party/win32-common/src` и синхронизируются из соседнего
репозитория `../win32-common` командой `python3 ../win32-common/tools/sync_common.py`.
Не редактируйте копии внутри `third_party/win32-common` вручную.
Версия приложения берётся из `VERSION`; `tools/gen_version.py` генерирует
`build/gen/version.h`, `version.rc`, `version.iss` и манифест.
