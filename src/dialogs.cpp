#include "dialogs.h"

#include "cities.h"
#include "hijri_ru.h"
#include "localize.h"
#include "resource.h"
#include "util.h"
#include "version.h"

#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <iterator>
#include <string>
#include <vector>

namespace {

const wchar_t *const kAppVersion = APP_VERSION;

std::vector<std::wstring> methodNames() {
    return {
        tr(L"Пользовательский (свои углы)",
           L"Custom (own angles)"),
        tr(L"Египет (19.5° / 17.5°)",
           L"Egypt (19.5° / 17.5°)"),
        tr(L"Карачи, Шафии (18° / 18°)",
           L"Karachi, Shafi'i (18° / 18°)"),
        tr(L"Карачи, Ханафи (18° / 18°)",
           L"Karachi, Hanafi (18° / 18°)"),
        tr(L"ISNA, Северная Америка (15° / 15°)",
           L"ISNA, North America (15° / 15°)"),
        tr(L"MWL, Всемирная исламская лига (18° / 17°)",
           L"MWL, Muslim World League (18° / 17°)"),
        tr(L"Умм аль-Кура (18.5°, Иша через 90 мин)",
           L"Umm al-Qura (18.5°, Isha after 90 min)"),
    };
}

std::vector<std::wstring> mathhabNames() {
    return {
        tr(L"Шафии (стандарт)", L"Shafi'i (standard)"),
        tr(L"Ханафи (Аср позже)", L"Hanafi (later Asr)"),
    };
}

std::vector<std::wstring> roundNames() {
    return {
        tr(L"0 — без округления", L"0 — no rounding"),
        tr(L"1 — обычное", L"1 — normal"),
        tr(L"2 — специальное (по умолчанию)",
           L"2 — special (default)"),
        tr(L"3 — агрессивное", L"3 — aggressive"),
    };
}

std::vector<std::wstring> extremeNames() {
    return {
        tr(L"0 — без коррекции", L"0 — no correction"),
        tr(L"1 — ближайшая широта (все молитвы)",
           L"1 — nearest latitude (all prayers)"),
        tr(L"2 — ближайшая широта (Фаджр/Иша)",
           L"2 — nearest latitude (Fajr/Isha)"),
        tr(L"3 — ближайшая широта при сбое (Фаджр/Иша)",
           L"3 — nearest latitude on failure (Fajr/Isha)"),
        tr(L"4 — ближайший хороший день (все молитвы)",
           L"4 — nearest good day (all prayers)"),
        tr(L"5 — ближайший хороший день при сбое (по умолчанию)",
           L"5 — nearest good day on failure (default)"),
        tr(L"6 — 1/7 ночи (все молитвы)",
           L"6 — 1/7 of night (all prayers)"),
        tr(L"7 — 1/7 ночи при сбое",
           L"7 — 1/7 of night on failure"),
        tr(L"8 — 1/7 дня (все молитвы)",
           L"8 — 1/7 of day (all prayers)"),
        tr(L"9 — 1/7 дня при сбое",
           L"9 — 1/7 of day on failure"),
        tr(L"10 — половина ночи (все молитвы)",
           L"10 — half of night (all prayers)"),
        tr(L"11 — половина ночи при сбое",
           L"11 — half of night on failure"),
        tr(L"12 — минимум от восхода/заката (все молитвы)",
           L"12 — minimum from sunrise/sunset (all prayers)"),
        tr(L"13 — минимум от восхода/заката при сбое",
           L"13 — minimum from sunrise/sunset on failure"),
        tr(L"14 — ближайший хороший день (при любом сбое)",
           L"14 — nearest good day (on any failure)"),
        tr(L"15 — по углу при сбое",
           L"15 — by angle on failure"),
    };
}

std::wstring windowText(HWND control) {
    if (!control) return {};
    int length = GetWindowTextLengthW(control);
    if (length <= 0) return {};
    std::wstring text(static_cast<size_t>(length) + 1, L'\0');
    GetWindowTextW(control, text.data(), length + 1);
    text.resize(static_cast<size_t>(length));
    return text;
}

std::wstring itemText(HWND parent, int id) {
    return windowText(GetDlgItem(parent, id));
}

void setItemText(HWND parent, int id, const std::wstring &text) {
    SetDlgItemTextW(parent, id, text.c_str());
}

void setCaption(HWND dlg, const std::wstring &text) {
    SetWindowTextW(dlg, text.c_str());
}

std::wstring formatNumber(double value) {
    wchar_t buffer[64];
    std::swprintf(buffer, std::size(buffer), L"%.9g", value);
    return buffer;
}

bool parseDoubleText(std::wstring text, double &out) {
    for (wchar_t &c : text) {
        if (c == L',') c = L'.';
    }
    const wchar_t *start = text.c_str();
    while (*start == L' ' || *start == L'\t') ++start;
    if (*start == L'\0') return false;
    wchar_t *end = nullptr;
    double value = std::wcstod(start, &end);
    if (end == start) return false;
    while (*end == L' ' || *end == L'\t') ++end;
    if (*end != L'\0' || !std::isfinite(value)) return false;
    out = value;
    return true;
}

bool parseDoubleItem(HWND parent, int id, double &out) {
    return parseDoubleText(itemText(parent, id), out);
}

bool parseIntText(const std::wstring &text, int &out) {
    const wchar_t *start = text.c_str();
    while (*start == L' ' || *start == L'\t') ++start;
    if (*start == L'\0') return false;
    wchar_t *end = nullptr;
    long value = std::wcstol(start, &end, 10);
    if (end == start) return false;
    while (*end == L' ' || *end == L'\t') ++end;
    if (*end != L'\0') return false;
    if (value < -1000000000L || value > 1000000000L) return false;
    out = static_cast<int>(value);
    return true;
}

bool parseIntItem(HWND parent, int id, int &out) {
    return parseIntText(itemText(parent, id), out);
}

void addComboItem(HWND parent, int id, const std::wstring &text) {
    SendDlgItemMessageW(parent, id, CB_ADDSTRING, 0,
                        reinterpret_cast<LPARAM>(text.c_str()));
}

void selectCombo(HWND parent, int id, int index) {
    SendDlgItemMessageW(parent, id, CB_SETCURSEL, static_cast<WPARAM>(index),
                        0);
}

int comboSelection(HWND parent, int id) {
    LRESULT value = SendDlgItemMessageW(parent, id, CB_GETCURSEL, 0, 0);
    return value == CB_ERR ? -1 : static_cast<int>(value);
}

bool checked(HWND parent, int id) {
    return IsDlgButtonChecked(parent, id) == BST_CHECKED;
}

void setChecked(HWND parent, int id, bool value) {
    CheckDlgButton(parent, id, value ? BST_CHECKED : BST_UNCHECKED);
}

void setDialogIcons(HWND dlg, HINSTANCE instance) {
    HICON icon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_APP));
    if (icon) {
        SendMessageW(dlg, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(icon));
        SendMessageW(dlg, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(icon));
    }
}

std::wstring prettyIso(const std::string &iso) {
    if (iso.empty()) return L"—";
    std::wstring text = wide(iso);
    if (text.size() > 10 && text[10] == L'T') text[10] = L' ';
    if (text.size() > 16) text.resize(16);
    return text;
}

// ---------------------------------------------------------------------------
// Settings dialog

HFONT derivedBoldFont(HWND control, int scaleNum, int scaleDen);

struct SettingsState {
    const DialogHost *host = nullptr;
    AppSettings draft;
    HWND dlg = nullptr;
    HWND tab = nullptr;
    HWND pages[5] = {nullptr, nullptr, nullptr, nullptr, nullptr};
    int current = 0;
    HFONT headingFont = nullptr;
};

void localizeLocationPage(HWND page) {
    setItemText(page, IDC_LOC_INTRO,
                tr(L"Выберите город из списка или введите координаты вручную.",
                   L"Choose a city from the list or enter coordinates "
                   L"manually."));
    setItemText(page, IDC_LOC_CITY_LABEL, tr(L"&Город:", L"&City:"));
    setItemText(page, IDC_CITY_PICK,
                tr(L"&Выбрать город…", L"Ch&oose city…"));
    setItemText(page, IDC_LOC_LAT_LABEL,
                tr(L"&Широта, °:", L"&Latitude, °:"));
    setItemText(page, IDC_LOC_LON_LABEL,
                tr(L"&Долгота, °:", L"Lon&gitude, °:"));
    setItemText(page, IDC_LOC_TZ_LABEL,
                tr(L"Часовой &пояс (UTC):", L"Time &zone (UTC):"));
    setItemText(page, IDC_DST, tr(L"&Летнее время (+1 ч)",
                                  L"&Daylight saving time (+1 h)"));
    setItemText(page, IDC_LOC_DIR_TEXT,
                tr(L"Встроенный справочник содержит города и их часовые "
                   L"пояса; координаты можно вводить с точкой или запятой.",
                   L"The built-in directory contains cities and their time "
                   L"zones; coordinates may use a dot or a comma."));
}

void localizeCalcPage(HWND page) {
    setItemText(page, IDC_CALC_INTRO,
                tr(L"Выберите метод расчёта и правила для высоких широт.",
                   L"Choose the calculation method and high-latitude rules."));
    setItemText(page, IDC_CALC_METHOD_LABEL,
                tr(L"&Метод расчёта:", L"&Calculation method:"));
    setItemText(page, IDC_CALC_MATHHAB_LABEL,
                tr(L"Ма&зхаб (Аср):", L"&Madhhab (Asr):"));
    setItemText(page, IDC_CALC_ROUND_LABEL,
                tr(L"&Округление:", L"&Rounding:"));
    setItemText(page, IDC_CALC_EXTREME_LABEL,
                tr(L"&Высокие широты:", L"&High latitudes:"));
    setItemText(page, IDC_CALC_FAJR_LABEL,
                tr(L"Угол &Фаджра, °:", L"&Fajr angle, °:"));
    setItemText(page, IDC_CALC_ISHA_LABEL,
                tr(L"Угол &Иши, °:", L"&Isha angle, °:"));
    setItemText(page, IDC_CALC_NEAREST_LABEL,
                tr(L"Широта для &правил, °:", L"Latitude for r&ules, °:"));
    setItemText(page, IDC_CALC_NEAREST_HINT,
                tr(L"Используется методами «ближайшая широта» и аналогичными "
                   L"(обычно 48.5).",
                   L"Used by the nearest-latitude and similar methods "
                   L"(usually 48.5)."));
}

void localizeJournalPage(HWND page) {
    setItemText(page, IDC_ENABLED,
                tr(L"&Вести журнал молитв", L"&Track prayer journal"));
    setItemText(page, IDC_WITR,
                tr(L"&Отслеживать Витр (последняя треть ночи)",
                   L"Track &Witr (last third of the night)"));
    setItemText(page, IDC_STARTUP_HEADING,
                tr(L"Запуск и область уведомлений",
                   L"Startup and notification area"));
    setItemText(page, IDC_AUTOSTART,
                tr(L"&Запускать при входе в Windows",
                   L"&Launch at Windows startup"));
    setItemText(page, IDC_START_MINIMIZED,
                tr(L"Запускать свёрнутым в &область уведомлений",
                   L"Start &minimized to the notification area"));
    setItemText(page, IDC_CLOSE_TRAY,
                tr(L"Сворачи&вать в область уведомлений по кнопке закрытия",
                   L"Minimize to the notification area when &closed"));
    setItemText(page, IDC_HISTORY_DAYS_LABEL,
                tr(L"&Хранить историю, дней (0 — не ограничивать):",
                   L"&Keep history, days (0 = unlimited):"));
}

void localizeRemindPage(HWND page) {
    setItemText(page, IDC_NOTIFY,
                tr(L"&Напоминать о наступлении молитвы",
                   L"&Remind when a prayer time begins"));
    setItemText(page, IDC_AUTO,
                tr(L"&Автоматически отмечать выполненной в конце окна",
                   L"Automatically mark as &completed at the end of the window"));
    setItemText(page, IDC_STARTUP_NOTIFY,
                tr(L"&Показывать напоминание о молитве при запуске",
                   L"&Show prayer reminder at startup"));
    setItemText(page, IDC_NOTIFY_DELAY_LABEL,
                tr(L"&Задержка напоминания, мин:",
                   L"&Delay reminder, min:"));
    setItemText(page, IDC_REPEAT_LABEL,
                tr(L"&Интервал повтора, мин:", L"Repeat &interval, min:"));
    setItemText(page, IDC_REPEAT_LIMIT_LABEL, tr(L"&Раз:", L"&Times:"));
    setItemText(page, IDC_QADA_REMINDER_LABEL,
                tr(L"Напоминать о &долге када (дней, 0 — выкл.):",
                   L"Remind about &qada debt (days, 0 = off):"));
    setItemText(page, IDC_JOURNAL_HINT,
                tr(L"Задержка 0 мин — напомнить сразу при начале; повтор 0 мин "
                   L"или 0 раз отключает повторы.",
                   L"0 min delay = remind immediately when it starts; 0 min or "
                   L"0 repeats disables repeats."));
}

void localizeAdjustPage(HWND page) {
    setItemText(page, IDC_ADJ_INTRO,
                tr(L"Поправки прибавляются к рассчитанному времени молитв "
                   L"(от −60 до 60 минут):",
                   L"Adjustments are added to the calculated prayer times "
                   L"(−60 to 60 minutes):"));
    const int labelIds[6] = {
        IDC_ADJ_FAJR_LABEL, IDC_ADJ_DHUHR_LABEL, IDC_ADJ_ASR_LABEL,
        IDC_ADJ_MAGHRIB_LABEL, IDC_ADJ_ISHA_LABEL, IDC_ADJ_WITR_LABEL,
    };
    const std::wstring names[6] = {
        tr(L"&Фаджр:", L"&Fajr:"), tr(L"Зу&хр:", L"D&huhr:"),
        tr(L"&Аср:", L"&Asr:"), tr(L"Маг&риб:", L"Ma&ghrib:"),
        tr(L"&Иша:", L"&Isha:"), tr(L"&Витр:", L"&Witr:"),
    };
    for (int i = 0; i < 6; ++i) setItemText(page, labelIds[i], names[i]);
    setItemText(page, IDC_ADJ_DHUHR_MIN_LABEL,
                tr(L"Дополнительно к &Зухру, мин:",
                   L"Extra for &Dhuhr, min:"));
    setItemText(page, IDC_ADJ_MAGHRIB_MIN_LABEL,
                tr(L"Дополнительно к &Магрибу, мин:",
                   L"Extra for &Maghrib, min:"));
    setItemText(page, IDC_ADJ_RESET,
                tr(L"С&бросить поправки", L"&Reset adjustments"));
    setItemText(page, IDC_ADJ_NOTE,
                tr(L"Поправка Витра сдвигает начало последней трети ночи, "
                   L"но не границу окна до Фаджра.",
                   L"The Witr adjustment shifts the start of the last third "
                   L"of the night, but not the window end at Fajr."));
    setItemText(page, IDC_ADJ_BOTTOM_HINT,
                tr(L"Поправки хранятся отдельно для каждого намаза.",
                   L"Each prayer has its own adjustment."));
}

void loadLocationPage(SettingsState *st, HWND page) {
    const AppSettings &s = st->draft;
    setItemText(page, IDC_CITY, wide(s.city));
    setItemText(page, IDC_LAT, formatNumber(s.latitude));
    setItemText(page, IDC_LON, formatNumber(s.longitude));
    setItemText(page, IDC_TZ, formatNumber(s.timezone));
    setChecked(page, IDC_DST, s.dst != 0);
}

void updateAngleState(HWND page) {
    int method = comboSelection(page, IDC_METHOD);
    BOOL custom = method == 0 ? TRUE : FALSE;
    EnableWindow(GetDlgItem(page, IDC_FAJR_ANGLE), custom);
    EnableWindow(GetDlgItem(page, IDC_ISHA_ANGLE), custom);
    setItemText(page, IDC_ANGLE_HINT,
                custom
                    ? tr(L"Углы Фаджра и Иши применяются для пользовательского "
                         L"метода.",
                         L"The Fajr and Isha angles apply to the custom "
                         L"method.")
                    : tr(L"Углы заданы выбранным методом; поля доступны только "
                         L"для пользовательского.",
                         L"The selected method sets the angles; these fields "
                         L"are available only for the custom method."));
}

void loadCalcPage(SettingsState *st, HWND page) {
    const AppSettings &s = st->draft;
    selectCombo(page, IDC_METHOD, std::clamp(s.method, 0, 6));
    selectCombo(page, IDC_MATHHAB, s.mathhab == 2 ? 1 : 0);
    selectCombo(page, IDC_ROUND, std::clamp(s.round, 0, 3));
    selectCombo(page, IDC_EXTREME, std::clamp(s.extreme, 0, 15));
    setItemText(page, IDC_FAJR_ANGLE, formatNumber(s.fajrAngle));
    setItemText(page, IDC_ISHA_ANGLE, formatNumber(s.ishaaAngle));
    setItemText(page, IDC_NEAREST_LAT, formatNumber(s.nearestLat));
    updateAngleState(page);
}

void loadJournalPage(SettingsState *st, HWND page) {
    const AppSettings &s = st->draft;
    setChecked(page, IDC_ENABLED, s.enabled);
    setChecked(page, IDC_WITR, s.witr);
    setChecked(page, IDC_CLOSE_TRAY, s.closeToTray);
    setChecked(page, IDC_AUTOSTART, s.autostart);
    setChecked(page, IDC_START_MINIMIZED, s.startMinimized);
    setItemText(page, IDC_HISTORY_DAYS, std::to_wstring(s.historyDays));
}

void loadRemindPage(SettingsState *st, HWND page) {
    const AppSettings &s = st->draft;
    setChecked(page, IDC_NOTIFY, s.notify);
    setChecked(page, IDC_AUTO, s.autoConfirm);
    setChecked(page, IDC_STARTUP_NOTIFY, s.notifyOnStartup);
    setItemText(page, IDC_NOTIFY_DELAY, std::to_wstring(s.notifyDelayMinutes));
    setItemText(page, IDC_REPEAT_MIN, std::to_wstring(s.repeatMinutes));
    setItemText(page, IDC_REPEAT_LIMIT, std::to_wstring(s.repeatLimit));
    setItemText(page, IDC_QADA_REMINDER, std::to_wstring(s.qadaReminder));
}

void loadAdjustPage(SettingsState *st, HWND page) {
    const AppSettings &s = st->draft;
    const int ids[6] = {IDC_ADJ_FAJR, IDC_ADJ_DHUHR, IDC_ADJ_ASR,
                        IDC_ADJ_MAGHRIB, IDC_ADJ_ISHA, IDC_ADJ_WITR};
    for (int i = 0; i < 6; ++i) {
        setItemText(page, ids[i], formatNumber(s.adjust[i]));
    }
    setItemText(page, IDC_DHUHR_MIN, std::to_wstring(s.dhuhrMinutes));
    setItemText(page, IDC_MAGHRIB_MIN, std::to_wstring(s.maghribMinutes));
}

void reloadSettingsPages(SettingsState *st) {
    loadLocationPage(st, st->pages[0]);
    loadCalcPage(st, st->pages[1]);
    loadJournalPage(st, st->pages[2]);
    loadRemindPage(st, st->pages[3]);
    loadAdjustPage(st, st->pages[4]);
    if (st->dlg) {
        selectCombo(st->dlg, IDC_LANGUAGE,
                    st->draft.language == "en" ? 1 : 0);
    }
}

void showSettingsPage(SettingsState *st, int index) {
    index = std::clamp(index, 0, 4);
    st->current = index;
    for (int i = 0; i < 5; ++i) {
        ShowWindow(st->pages[i], i == index ? SW_SHOW : SW_HIDE);
    }
    if (st->tab) {
        TabCtrl_SetCurSel(st->tab, index);
        InvalidateRect(st->tab, nullptr, TRUE);
    }
}

void positionSettingsPages(SettingsState *st) {
    if (!st->tab || !st->dlg) return;
    RECT rect{};
    GetClientRect(st->tab, &rect);
    TabCtrl_AdjustRect(st->tab, FALSE, &rect);
    POINT origin{rect.left, rect.top};
    MapWindowPoints(st->tab, st->dlg, &origin, 1);
    int width = std::max(100, static_cast<int>(rect.right - rect.left));
    int height = std::max(100, static_cast<int>(rect.bottom - rect.top));
    for (int i = 0; i < 5; ++i) {
        HWND page = st->pages[i];
        if (page) {
            MoveWindow(page, origin.x, origin.y, width, height, TRUE);
        }
    }
}

bool collectLocation(SettingsState *st, HWND page, int *failedId) {
    *failedId = 0;
    double lat = 0, lon = 0, tz = 0;
    if (!parseDoubleItem(page, IDC_LAT, lat)) {
        *failedId = IDC_LAT;
    } else if (!parseDoubleItem(page, IDC_LON, lon)) {
        *failedId = IDC_LON;
    } else if (!parseDoubleItem(page, IDC_TZ, tz)) {
        *failedId = IDC_TZ;
    }
    if (*failedId) {
        const std::wstring message = tr(
            L"Широта, долгота и часовой пояс должны быть числами.\n"
            L"Дробную часть можно отделять точкой или запятой.",
            L"Latitude, longitude, and time zone must be numbers.\n"
            L"Use a dot or a comma as the decimal separator.");
        MessageBoxW(page, message.c_str(),
                    tr(L"Параметры", L"Settings").c_str(),
                    MB_OK | MB_ICONWARNING);
        return false;
    }
    if (lat < -90.0 || lat > 90.0) *failedId = IDC_LAT;
    else if (lon < -180.0 || lon > 180.0) *failedId = IDC_LON;
    else if (tz < -12.0 || tz > 14.0) *failedId = IDC_TZ;
    if (*failedId) {
        const std::wstring message = tr(
            L"Значение вне допустимого диапазона:\n"
            L"широта от −90 до 90, долгота от −180 до 180, "
            L"часовой пояс от −12 до 14.",
            L"Value out of range:\n"
            L"latitude −90 to 90, longitude −180 to 180, "
            L"time zone −12 to 14.");
        MessageBoxW(page, message.c_str(),
                    tr(L"Параметры", L"Settings").c_str(),
                    MB_OK | MB_ICONWARNING);
        return false;
    }
    std::string city = utf8(itemText(page, IDC_CITY));
    if (city.empty()) city = "Makkah";
    st->draft.city = city;
    st->draft.latitude = lat;
    st->draft.longitude = lon;
    st->draft.timezone = tz;
    st->draft.dst = checked(page, IDC_DST) ? 1 : 0;
    return true;
}

bool collectCalc(SettingsState *st, HWND page, int *failedId) {
    *failedId = 0;
    double fajr = 0, isha = 0, nearest = 0;
    if (!parseDoubleItem(page, IDC_FAJR_ANGLE, fajr)) {
        *failedId = IDC_FAJR_ANGLE;
    } else if (!parseDoubleItem(page, IDC_ISHA_ANGLE, isha)) {
        *failedId = IDC_ISHA_ANGLE;
    } else if (!parseDoubleItem(page, IDC_NEAREST_LAT, nearest)) {
        *failedId = IDC_NEAREST_LAT;
    }
    if (*failedId) {
        const std::wstring message = tr(
            L"Углы Фаджра/Иши и широта для высоких широт должны быть числами.",
            L"Fajr/Isha angles and the high-latitude value must be numbers.");
        MessageBoxW(page, message.c_str(),
                    tr(L"Параметры", L"Settings").c_str(),
                    MB_OK | MB_ICONWARNING);
        return false;
    }
    if (fajr < 0.0 || fajr > 30.0) {
        *failedId = IDC_FAJR_ANGLE;
        MessageBoxW(page,
                    tr(L"Углы Фаджра и Иши должны быть в пределах 0…30°.",
                       L"Fajr and Isha angles must be between 0° and 30°.")
                        .c_str(),
                    tr(L"Параметры", L"Settings").c_str(),
                    MB_OK | MB_ICONWARNING);
        return false;
    }
    if (isha < 0.0 || isha > 30.0) {
        *failedId = IDC_ISHA_ANGLE;
        MessageBoxW(page,
                    tr(L"Углы Фаджра и Иши должны быть в пределах 0…30°.",
                       L"Fajr and Isha angles must be between 0° and 30°.")
                        .c_str(),
                    tr(L"Параметры", L"Settings").c_str(),
                    MB_OK | MB_ICONWARNING);
        return false;
    }
    if (nearest < 1.0 || nearest > 90.0) {
        *failedId = IDC_NEAREST_LAT;
        MessageBoxW(page,
                    tr(L"Широта для правила высоких широт должна быть в "
                       L"пределах 1…90°.",
                       L"The high-latitude value must be between 1° and 90°.")
                        .c_str(),
                    tr(L"Параметры", L"Settings").c_str(),
                    MB_OK | MB_ICONWARNING);
        return false;
    }
    int method = comboSelection(page, IDC_METHOD);
    int mathhab = comboSelection(page, IDC_MATHHAB);
    int round = comboSelection(page, IDC_ROUND);
    int extreme = comboSelection(page, IDC_EXTREME);
    if (method >= 0) st->draft.method = method;
    if (mathhab >= 0) st->draft.mathhab = mathhab == 1 ? 2 : 1;
    if (round >= 0) st->draft.round = round;
    if (extreme >= 0) st->draft.extreme = extreme;
    st->draft.fajrAngle = fajr;
    st->draft.ishaaAngle = isha;
    st->draft.nearestLat = nearest;
    return true;
}

bool collectJournal(SettingsState *st, HWND page, int *failedId) {
    *failedId = 0;
    int historyDays = 0;
    if (!parseIntItem(page, IDC_HISTORY_DAYS, historyDays)) {
        *failedId = IDC_HISTORY_DAYS;
        const std::wstring message = tr(
            L"Срок хранения истории должен быть целым числом.",
            L"The history retention period must be a whole number.");
        MessageBoxW(page, message.c_str(),
                    tr(L"Параметры", L"Settings").c_str(),
                    MB_OK | MB_ICONWARNING);
        return false;
    }
    if (historyDays < 0 || historyDays > 36500) {
        *failedId = IDC_HISTORY_DAYS;
        const std::wstring message = tr(
            L"Срок хранения истории должен быть в пределах 0…36500 дней.",
            L"History retention must be between 0 and 36,500 days.");
        MessageBoxW(page, message.c_str(),
                    tr(L"Параметры", L"Settings").c_str(),
                    MB_OK | MB_ICONWARNING);
        return false;
    }
    st->draft.enabled = checked(page, IDC_ENABLED);
    st->draft.witr = checked(page, IDC_WITR);
    st->draft.closeToTray = checked(page, IDC_CLOSE_TRAY);
    st->draft.autostart = checked(page, IDC_AUTOSTART);
    st->draft.startMinimized = checked(page, IDC_START_MINIMIZED);
    st->draft.historyDays = historyDays;
    return true;
}

bool collectRemind(SettingsState *st, HWND page, int *failedId) {
    *failedId = 0;
    int delay = 0, repeatMin = 0, repeatLimit = 0, qadaReminder = 0;
    if (!parseIntItem(page, IDC_NOTIFY_DELAY, delay)) {
        *failedId = IDC_NOTIFY_DELAY;
    } else if (!parseIntItem(page, IDC_REPEAT_MIN, repeatMin)) {
        *failedId = IDC_REPEAT_MIN;
    } else if (!parseIntItem(page, IDC_REPEAT_LIMIT, repeatLimit)) {
        *failedId = IDC_REPEAT_LIMIT;
    } else if (!parseIntItem(page, IDC_QADA_REMINDER, qadaReminder)) {
        *failedId = IDC_QADA_REMINDER;
    }
    if (*failedId) {
        const std::wstring message = tr(
            L"Поля задержки и повтора напоминаний и напоминания о када должны "
            L"быть целыми числами.",
            L"Notification delay, repeat, and qada reminder fields must be "
            L"whole numbers.");
        MessageBoxW(page, message.c_str(),
                    tr(L"Параметры", L"Settings").c_str(),
                    MB_OK | MB_ICONWARNING);
        return false;
    }
    if (delay < 0 || delay > 1440) *failedId = IDC_NOTIFY_DELAY;
    else if (repeatMin < 0 || repeatMin > 1440) *failedId = IDC_REPEAT_MIN;
    else if (repeatLimit < 0 || repeatLimit > 1000) *failedId = IDC_REPEAT_LIMIT;
    else if (qadaReminder < 0 || qadaReminder > 3650) {
        *failedId = IDC_QADA_REMINDER;
    }
    if (*failedId) {
        const std::wstring message = tr(
            L"Значение вне допустимого диапазона. Задержка: 0…1440 мин, "
            L"повтор: 0…1440 мин, число повторов: 0…1000, када: 0…3650 дней.",
            L"Value out of range. Delay: 0–1440 min, repeat: 0–1440 min, "
            L"repeat count: 0–1000, qada: 0–3650 days.");
        MessageBoxW(page, message.c_str(),
                    tr(L"Параметры", L"Settings").c_str(),
                    MB_OK | MB_ICONWARNING);
        return false;
    }
    st->draft.notify = checked(page, IDC_NOTIFY);
    st->draft.autoConfirm = checked(page, IDC_AUTO);
    st->draft.notifyOnStartup = checked(page, IDC_STARTUP_NOTIFY);
    st->draft.notifyDelayMinutes = delay;
    st->draft.repeatMinutes = repeatMin;
    st->draft.repeatLimit = repeatLimit;
    st->draft.qadaReminder = qadaReminder;
    return true;
}

bool collectAdjust(SettingsState *st, HWND page, int *failedId) {
    *failedId = 0;
    const int ids[6] = {IDC_ADJ_FAJR, IDC_ADJ_DHUHR, IDC_ADJ_ASR,
                        IDC_ADJ_MAGHRIB, IDC_ADJ_ISHA, IDC_ADJ_WITR};
    double values[6] = {};
    for (int i = 0; i < 6; ++i) {
        if (!parseDoubleItem(page, ids[i], values[i])) {
            *failedId = ids[i];
            const std::wstring message =
                tr(L"Все поправки должны быть числами.",
                   L"All adjustments must be numbers.");
            MessageBoxW(page, message.c_str(),
                        tr(L"Параметры", L"Settings").c_str(),
                        MB_OK | MB_ICONWARNING);
            return false;
        }
        if (values[i] < -60.0 || values[i] > 60.0) {
            *failedId = ids[i];
            const std::wstring message =
                tr(L"Поправки должны быть в пределах −60…60 минут.",
                   L"Adjustments must be between −60 and 60 minutes.");
            MessageBoxW(page, message.c_str(),
                        tr(L"Параметры", L"Settings").c_str(),
                        MB_OK | MB_ICONWARNING);
            return false;
        }
    }
    int dhuhr = 0, maghrib = 0;
    if (!parseIntItem(page, IDC_DHUHR_MIN, dhuhr)) {
        *failedId = IDC_DHUHR_MIN;
    } else if (!parseIntItem(page, IDC_MAGHRIB_MIN, maghrib)) {
        *failedId = IDC_MAGHRIB_MIN;
    }
    if (*failedId) {
        const std::wstring message = tr(
            L"Дополнительные поправки к Зухру и Магрибу должны быть целыми "
            L"числами.",
            L"Extra adjustments for Dhuhr and Maghrib must be whole numbers.");
        MessageBoxW(page, message.c_str(),
                    tr(L"Параметры", L"Settings").c_str(),
                    MB_OK | MB_ICONWARNING);
        return false;
    }
    if (dhuhr < -60 || dhuhr > 60) *failedId = IDC_DHUHR_MIN;
    else if (maghrib < -60 || maghrib > 60) *failedId = IDC_MAGHRIB_MIN;
    if (*failedId) {
        const std::wstring message = tr(
            L"Дополнительные поправки должны быть в пределах −60…60 минут.",
            L"Extra adjustments must be between −60 and 60 minutes.");
        MessageBoxW(page, message.c_str(),
                    tr(L"Параметры", L"Settings").c_str(),
                    MB_OK | MB_ICONWARNING);
        return false;
    }
    for (int i = 0; i < 6; ++i) st->draft.adjust[i] = values[i];
    st->draft.dhuhrMinutes = dhuhr;
    st->draft.maghribMinutes = maghrib;
    return true;
}

INT_PTR CALLBACK locationPageProc(HWND dlg, UINT message, WPARAM wParam,
                                  LPARAM lParam) {
    auto *st = reinterpret_cast<SettingsState *>(
        GetWindowLongPtrW(dlg, DWLP_USER));
    switch (message) {
    case WM_INITDIALOG:
        st = reinterpret_cast<SettingsState *>(lParam);
        SetWindowLongPtrW(dlg, DWLP_USER, reinterpret_cast<LONG_PTR>(st));
        localizeLocationPage(dlg);
        loadLocationPage(st, dlg);
        return TRUE;
    case WM_APP + 1:
        loadLocationPage(st, dlg);
        return TRUE;
    case WM_COMMAND: {
        int id = LOWORD(wParam);
        if (id == IDOK) {
            PostMessageW(GetParent(GetParent(dlg)), WM_COMMAND, IDOK, 0);
            return TRUE;
        }
        if (id == IDCANCEL) {
            PostMessageW(GetParent(GetParent(dlg)), WM_COMMAND, IDCANCEL, 0);
            return TRUE;
        }
        if (id == IDC_CITY_PICK && HIWORD(wParam) == BN_CLICKED && st) {
            HWND owner = GetParent(GetParent(dlg));
            if (pickCityInteractive(owner ? owner : dlg, st->host->instance,
                                    st->draft)) {
                loadLocationPage(st, dlg);
            }
            return TRUE;
        }
        break;
    }
    default:
        break;
    }
    return FALSE;
}

INT_PTR CALLBACK calcPageProc(HWND dlg, UINT message, WPARAM wParam,
                              LPARAM lParam) {
    auto *st = reinterpret_cast<SettingsState *>(
        GetWindowLongPtrW(dlg, DWLP_USER));
    switch (message) {
    case WM_INITDIALOG:
        st = reinterpret_cast<SettingsState *>(lParam);
        SetWindowLongPtrW(dlg, DWLP_USER, reinterpret_cast<LONG_PTR>(st));
        localizeCalcPage(dlg);
        for (const std::wstring &name : methodNames()) {
            addComboItem(dlg, IDC_METHOD, name);
        }
        for (const std::wstring &name : mathhabNames()) {
            addComboItem(dlg, IDC_MATHHAB, name);
        }
        for (const std::wstring &name : roundNames()) {
            addComboItem(dlg, IDC_ROUND, name);
        }
        for (const std::wstring &name : extremeNames()) {
            addComboItem(dlg, IDC_EXTREME, name);
        }
        loadCalcPage(st, dlg);
        return TRUE;
    case WM_APP + 1:
        loadCalcPage(st, dlg);
        return TRUE;
    case WM_COMMAND: {
        int id = LOWORD(wParam);
        if (id == IDOK) {
            PostMessageW(GetParent(GetParent(dlg)), WM_COMMAND, IDOK, 0);
            return TRUE;
        }
        if (id == IDCANCEL) {
            PostMessageW(GetParent(GetParent(dlg)), WM_COMMAND, IDCANCEL, 0);
            return TRUE;
        }
        if (id == IDC_METHOD && HIWORD(wParam) == CBN_SELCHANGE) {
            updateAngleState(dlg);
            return TRUE;
        }
        break;
    }
    default:
        break;
    }
    return FALSE;
}

INT_PTR CALLBACK journalPageProc(HWND dlg, UINT message, WPARAM wParam,
                                 LPARAM lParam) {
    auto *st = reinterpret_cast<SettingsState *>(
        GetWindowLongPtrW(dlg, DWLP_USER));
    switch (message) {
    case WM_INITDIALOG: {
        st = reinterpret_cast<SettingsState *>(lParam);
        SetWindowLongPtrW(dlg, DWLP_USER, reinterpret_cast<LONG_PTR>(st));
        localizeJournalPage(dlg);
        HWND heading = GetDlgItem(dlg, IDC_STARTUP_HEADING);
        if (heading) {
            st->headingFont = derivedBoldFont(heading, 1, 1);
            if (st->headingFont) {
                SendMessageW(heading, WM_SETFONT,
                             reinterpret_cast<WPARAM>(st->headingFont), TRUE);
            }
        }
        loadJournalPage(st, dlg);
        return TRUE;
    }
    case WM_APP + 1:
        loadJournalPage(st, dlg);
        return TRUE;
    case WM_COMMAND: {
        int id = LOWORD(wParam);
        if (id == IDOK) {
            PostMessageW(GetParent(GetParent(dlg)), WM_COMMAND, IDOK, 0);
            return TRUE;
        }
        if (id == IDCANCEL) {
            PostMessageW(GetParent(GetParent(dlg)), WM_COMMAND, IDCANCEL, 0);
            return TRUE;
        }
        break;
    }
    default:
        break;
    }
    return FALSE;
}

INT_PTR CALLBACK remindPageProc(HWND dlg, UINT message, WPARAM wParam,
                                LPARAM lParam) {
    auto *st = reinterpret_cast<SettingsState *>(
        GetWindowLongPtrW(dlg, DWLP_USER));
    switch (message) {
    case WM_INITDIALOG:
        st = reinterpret_cast<SettingsState *>(lParam);
        SetWindowLongPtrW(dlg, DWLP_USER, reinterpret_cast<LONG_PTR>(st));
        localizeRemindPage(dlg);
        loadRemindPage(st, dlg);
        return TRUE;
    case WM_APP + 1:
        loadRemindPage(st, dlg);
        return TRUE;
    case WM_COMMAND: {
        int id = LOWORD(wParam);
        if (id == IDOK) {
            PostMessageW(GetParent(GetParent(dlg)), WM_COMMAND, IDOK, 0);
            return TRUE;
        }
        if (id == IDCANCEL) {
            PostMessageW(GetParent(GetParent(dlg)), WM_COMMAND, IDCANCEL, 0);
            return TRUE;
        }
        break;
    }
    default:
        break;
    }
    return FALSE;
}

INT_PTR CALLBACK adjustPageProc(HWND dlg, UINT message, WPARAM wParam,
                                LPARAM lParam) {
    auto *st = reinterpret_cast<SettingsState *>(
        GetWindowLongPtrW(dlg, DWLP_USER));
    switch (message) {
    case WM_INITDIALOG:
        st = reinterpret_cast<SettingsState *>(lParam);
        SetWindowLongPtrW(dlg, DWLP_USER, reinterpret_cast<LONG_PTR>(st));
        localizeAdjustPage(dlg);
        loadAdjustPage(st, dlg);
        return TRUE;
    case WM_APP + 1:
        loadAdjustPage(st, dlg);
        return TRUE;
    case WM_COMMAND: {
        int id = LOWORD(wParam);
        if (id == IDOK) {
            PostMessageW(GetParent(GetParent(dlg)), WM_COMMAND, IDOK, 0);
            return TRUE;
        }
        if (id == IDCANCEL) {
            PostMessageW(GetParent(GetParent(dlg)), WM_COMMAND, IDCANCEL, 0);
            return TRUE;
        }
        if (id == IDC_ADJ_RESET && HIWORD(wParam) == BN_CLICKED) {
            const int ids[6] = {IDC_ADJ_FAJR, IDC_ADJ_DHUHR, IDC_ADJ_ASR,
                                IDC_ADJ_MAGHRIB, IDC_ADJ_ISHA, IDC_ADJ_WITR};
            for (int i = 0; i < 6; ++i) setItemText(dlg, ids[i], L"0");
            setItemText(dlg, IDC_DHUHR_MIN, L"0");
            setItemText(dlg, IDC_MAGHRIB_MIN, L"0");
            return TRUE;
        }
        break;
    }
    default:
        break;
    }
    return FALSE;
}

INT_PTR CALLBACK settingsProc(HWND dlg, UINT message, WPARAM wParam,
                              LPARAM lParam) {
    SettingsState *st = reinterpret_cast<SettingsState *>(
        GetWindowLongPtrW(dlg, DWLP_USER));
    switch (message) {
    case WM_INITDIALOG: {
        st = reinterpret_cast<SettingsState *>(lParam);
        SetWindowLongPtrW(dlg, DWLP_USER, reinterpret_cast<LONG_PTR>(st));
        st->dlg = dlg;
        st->tab = GetDlgItem(dlg, IDC_SETTABS);
        setDialogIcons(dlg, st->host->instance);
        setCaption(dlg, tr(L"Параметры Salaat Journal",
                           L"Salaat Journal Settings"));
        setItemText(dlg, IDC_SET_LANGUAGE_LABEL,
                    tr(L"&Язык:", L"&Language:"));
        addComboItem(dlg, IDC_LANGUAGE, L"Русский");
        addComboItem(dlg, IDC_LANGUAGE, L"English");
        selectCombo(dlg, IDC_LANGUAGE, st->draft.language == "en" ? 1 : 0);
        setItemText(dlg, IDC_SET_DEFAULTS,
                    tr(L"&По умолчанию", L"&Defaults"));
        setItemText(dlg, IDOK, tr(L"ОК", L"OK"));
        setItemText(dlg, IDCANCEL, tr(L"Отмена", L"Cancel"));
        const std::wstring titles[5] = {
            tr(L"Местоположение", L"Location"),
            tr(L"Расчёт", L"Calculation"),
            tr(L"Журнал", L"Journal"),
            tr(L"Напоминания", L"Reminders"),
            tr(L"Поправки", L"Adjustments"),
        };
        for (int i = 0; i < 5; ++i) {
            TCITEMW item{};
            item.mask = TCIF_TEXT;
            item.pszText = const_cast<wchar_t *>(titles[i].c_str());
            TabCtrl_InsertItem(st->tab, i, &item);
        }
        const int ids[5] = {IDD_SETTINGS_LOCATION, IDD_SETTINGS_CALC,
                            IDD_SETTINGS_JOURNAL, IDD_SETTINGS_REMIND,
                            IDD_SETTINGS_ADJUST};
        const DLGPROC procs[5] = {locationPageProc, calcPageProc,
                                  journalPageProc, remindPageProc,
                                  adjustPageProc};
        for (int i = 0; i < 5; ++i) {
            st->pages[i] = CreateDialogParamW(
                st->host->instance, MAKEINTRESOURCEW(ids[i]), dlg,
                procs[i], reinterpret_cast<LPARAM>(st));
        }
        positionSettingsPages(st);
        showSettingsPage(st, 0);
        return TRUE;
    }
    case WM_NOTIFY: {
        auto *header = reinterpret_cast<NMHDR *>(lParam);
        if (st && header->hwndFrom == st->tab
            && header->code == TCN_SELCHANGE) {
            showSettingsPage(st, TabCtrl_GetCurSel(st->tab));
            return TRUE;
        }
        break;
    }
    case WM_COMMAND: {
        if (!st) break;
        int id = LOWORD(wParam);
        if (id == IDOK) {
            const int lang = comboSelection(dlg, IDC_LANGUAGE);
            st->draft.language = lang == 1 ? "en" : "ru";
            struct CollectStep {
                bool (*fn)(SettingsState *, HWND, int *);
                int pageIndex;
            };
            const CollectStep steps[5] = {
                {collectLocation, 0}, {collectCalc, 1},
                {collectJournal, 2}, {collectRemind, 3},
                {collectAdjust, 4},
            };
            for (const CollectStep &step : steps) {
                int failedId = 0;
                if (!step.fn(st, st->pages[step.pageIndex], &failedId)) {
                    showSettingsPage(st, step.pageIndex);
                    if (failedId) {
                        HWND field = GetDlgItem(st->pages[step.pageIndex],
                                                failedId);
                        if (field) {
                            SendMessageW(field, EM_SETSEL, 0, -1);
                            SetFocus(field);
                        }
                    }
                    return TRUE;
                }
            }
            if ((st->draft.autostart || st->host->settings->autostart)
                && !setAutostartEnabled(st->draft.autostart)) {
                MessageBoxW(
                    dlg,
                    tr(L"Не удалось изменить автозапуск в реестре Windows.",
                       L"Could not update Windows startup in the registry.")
                        .c_str(),
                    tr(L"Параметры", L"Settings").c_str(),
                    MB_OK | MB_ICONERROR);
                return TRUE;
            }
            const AppSettings previous = *st->host->settings;
            AppSettings saved = st->draft;
            std::wstring saveError;
            if (!saved.save(st->host->settingsPath, &saveError)) {
                *st->host->settings = previous;
                setUiLanguage(previous.language);
                const std::wstring message = tr(
                    L"Не удалось сохранить параметры:\n",
                    L"Could not save settings:\n")
                    + st->host->settingsPath + L"\n\n" + saveError;
                MessageBoxW(dlg, message.c_str(),
                            tr(L"Параметры", L"Settings").c_str(),
                            MB_OK | MB_ICONERROR);
                return TRUE;
            }
            *st->host->settings = saved;
            setUiLanguage(st->host->settings->language);
            if (st->host->journal) {
                if (!st->host->journal->tick()
                    && !st->host->journal->lastError().empty()) {
                    MessageBoxW(dlg, st->host->journal->lastError().c_str(),
                                tr(L"Журнал", L"Journal").c_str(),
                                MB_OK | MB_ICONERROR);
                }
            }
            EndDialog(dlg, IDOK);
            return TRUE;
        }
        if (id == IDCANCEL) {
            EndDialog(dlg, IDCANCEL);
            return TRUE;
        }
        if (id == IDC_SET_DEFAULTS && HIWORD(wParam) == BN_CLICKED) {
            const std::wstring question = tr(
                L"Сбросить параметры расчёта, напоминаний и поправок к "
                L"значениям по умолчанию?\n"
                L"Местоположение и включение журнала сохранятся.",
                L"Reset calculation, reminder, and adjustment settings to "
                L"defaults?\nLocation and journal tracking will be kept.");
            if (MessageBoxW(dlg, question.c_str(),
                            tr(L"Параметры", L"Settings").c_str(),
                            MB_YESNO | MB_ICONQUESTION) != IDYES) {
                return TRUE;
            }
            const int lang = comboSelection(dlg, IDC_LANGUAGE);
            st->draft.language = lang == 1 ? "en" : "ru";
            AppSettings defaults;
            defaults.city = st->draft.city;
            defaults.latitude = st->draft.latitude;
            defaults.longitude = st->draft.longitude;
            defaults.timezone = st->draft.timezone;
            defaults.dst = st->draft.dst;
            defaults.enabled = st->draft.enabled;
            defaults.language = st->draft.language;
            st->draft = defaults;
            reloadSettingsPages(st);
            return TRUE;
        }
        break;
    }
    case WM_DESTROY:
        if (st && st->headingFont) {
            DeleteObject(st->headingFont);
            st->headingFont = nullptr;
        }
        return FALSE;
    default:
        break;
    }
    return FALSE;
}

// ---------------------------------------------------------------------------
// City picker
// ---------------------------------------------------------------------------

struct CityDialogState {
    HINSTANCE instance = nullptr;
    AppSettings *target = nullptr;
    std::vector<const City *> matches;
    std::wstring cell;
    HWND list = nullptr;
    HWND search = nullptr;
    HWND count = nullptr;
    HWND ok = nullptr;
};

std::wstring formatUtcOffset(double tz) {
    int total = static_cast<int>(std::llround(tz * 60.0));
    wchar_t sign = total < 0 ? L'−' : L'+';
    int absMinutes = std::abs(total);
    int hours = absMinutes / 60;
    int minutes = absMinutes % 60;
    wchar_t buffer[32];
    if (minutes == 0) {
        std::swprintf(buffer, std::size(buffer), L"UTC%c%d", sign, hours);
    } else {
        std::swprintf(buffer, std::size(buffer), L"UTC%c%d:%02d", sign, hours,
                      minutes);
    }
    return buffer;
}

void fillCityList(CityDialogState *st) {
    std::wstring query = windowText(st->search);
    searchCities(utf8(query), st->matches);
    ListView_SetItemState(st->list, -1, 0, LVIS_SELECTED | LVIS_FOCUSED);
    ListView_SetItemCountEx(st->list, static_cast<int>(st->matches.size()),
                            LVSICF_NOSCROLL);
    if (!st->matches.empty()) ListView_EnsureVisible(st->list, 0, FALSE);
    std::wstring count = tr(L"Найдено: ", L"Found: ")
        + std::to_wstring(st->matches.size())
        + tr(L" из ", L" of ")
        + std::to_wstring(allCities().size());
    SetWindowTextW(st->count, count.c_str());
    if (st->ok) EnableWindow(st->ok, FALSE);
    InvalidateRect(st->list, nullptr, TRUE);
}

INT_PTR CALLBACK cityProc(HWND dlg, UINT message, WPARAM wParam,
                          LPARAM lParam) {
    auto *st = reinterpret_cast<CityDialogState *>(
        GetWindowLongPtrW(dlg, DWLP_USER));
    switch (message) {
    case WM_INITDIALOG: {
        st = reinterpret_cast<CityDialogState *>(lParam);
        SetWindowLongPtrW(dlg, DWLP_USER, reinterpret_cast<LONG_PTR>(st));
        setDialogIcons(dlg, st->instance ? st->instance
            : reinterpret_cast<HINSTANCE>(
                  GetWindowLongPtrW(dlg, GWLP_HINSTANCE)));
        setCaption(dlg, tr(L"Выбор города", L"Choose a city"));
        setItemText(dlg, IDC_CITY_PROMPT, tr(L"&Поиск:", L"&Search:"));
        setItemText(dlg, IDC_CITY_NOTE,
                    tr(L"Все слова должны совпадать.",
                       L"All words must match."));
        setItemText(dlg, IDOK, tr(L"ОК", L"OK"));
        setItemText(dlg, IDCANCEL, tr(L"Отмена", L"Cancel"));
        st->list = GetDlgItem(dlg, IDC_CITY_LIST);
        st->search = GetDlgItem(dlg, IDC_CITY_SEARCH);
        st->count = GetDlgItem(dlg, IDC_CITY_COUNT);
        st->ok = GetDlgItem(dlg, IDOK);
        EnableWindow(st->ok, FALSE);
        ListView_SetExtendedListViewStyle(
            st->list, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
        auto addColumn = [st](int index, const std::wstring &title,
                              int width) {
            LVCOLUMNW column{};
            column.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
            column.pszText = const_cast<wchar_t *>(title.c_str());
            column.cx = width;
            column.iSubItem = index;
            ListView_InsertColumn(st->list, index, &column);
        };
        addColumn(0, tr(L"Страна", L"Country"), 96);
        addColumn(1, tr(L"Город", L"City"), 138);
        addColumn(2, tr(L"Широта", L"Latitude"), 64);
        addColumn(3, tr(L"Долгота", L"Longitude"), 68);
        addColumn(4, tr(L"Пояс", L"Time zone"), 80);
        addColumn(5, tr(L"Летнее время", L"DST"), 96);
#ifndef EM_SETCUEBANNER
#define EM_SETCUEBANNER 0x1501
#endif
        const std::wstring cue = tr(
            L"страна, город или регион",
            L"country, city, or region");
        SendMessageW(st->search, EM_SETCUEBANNER, TRUE,
                     reinterpret_cast<LPARAM>(cue.c_str()));

        fillCityList(st);
        // Preselect the current city when it is present in the database.
        for (size_t i = 0; i < st->matches.size(); ++i) {
            if (st->matches[i]->label() == st->target->city) {
                ListView_SetItemState(st->list, static_cast<int>(i),
                                      LVIS_SELECTED | LVIS_FOCUSED,
                                      LVIS_SELECTED | LVIS_FOCUSED);
                ListView_EnsureVisible(st->list, static_cast<int>(i), FALSE);
                if (st->ok) EnableWindow(st->ok, TRUE);
                break;
            }
        }
        return TRUE;
    }
    case WM_NOTIFY: {
        if (!st) break;
        auto *header = reinterpret_cast<NMHDR *>(lParam);
        if (header->hwndFrom != st->list) break;
        if (header->code == LVN_ITEMCHANGED) {
            if (st->ok) {
                const int selected =
                    ListView_GetNextItem(st->list, -1, LVNI_SELECTED);
                EnableWindow(st->ok, selected >= 0 ? TRUE : FALSE);
            }
            return TRUE;
        }
        if (header->code == LVN_GETDISPINFOW) {
            auto *info = reinterpret_cast<NMLVDISPINFOW *>(lParam);
            if (!(info->item.mask & LVIF_TEXT)) return TRUE;
            int row = info->item.iItem;
            if (row < 0 || row >= static_cast<int>(st->matches.size())) {
                return TRUE;
            }
            const City &city = *st->matches[static_cast<size_t>(row)];
            wchar_t buffer[128];
            switch (info->item.iSubItem) {
            case 0: st->cell = wide(city.country); break;
            case 1: st->cell = wide(city.name); break;
            case 2:
                std::swprintf(buffer, std::size(buffer), L"%.4f",
                              city.latitude);
                st->cell = buffer;
                break;
            case 3:
                std::swprintf(buffer, std::size(buffer), L"%.4f",
                              city.longitude);
                st->cell = buffer;
                break;
            case 4: st->cell = formatUtcOffset(city.timezone); break;
            case 5: st->cell = city.dst ? tr(L"Да", L"Yes")
                                        : tr(L"Нет", L"No");
                    break;
            default: st->cell.clear(); break;
            }
            info->item.pszText = const_cast<wchar_t *>(st->cell.c_str());
            info->item.cchTextMax = static_cast<int>(st->cell.size());
            return TRUE;
        }
        if (header->code == NM_DBLCLK) {
            int selected = ListView_GetNextItem(st->list, -1, LVNI_SELECTED);
            if (selected >= 0
                && selected < static_cast<int>(st->matches.size())) {
                SendMessageW(dlg, WM_COMMAND, IDOK, 0);
            }
            return TRUE;
        }
        break;
    }
    case WM_COMMAND: {
        if (!st) break;
        int id = LOWORD(wParam);
        if (id == IDC_CITY_SEARCH && HIWORD(wParam) == EN_CHANGE) {
            fillCityList(st);
            return TRUE;
        }
        if (id == IDOK) {
            int selected = ListView_GetNextItem(st->list, -1, LVNI_SELECTED);
            if (selected < 0
                || selected >= static_cast<int>(st->matches.size())) {
                MessageBoxW(
                    dlg,
                    tr(L"Выберите город из списка.",
                       L"Select a city from the list.").c_str(),
                    tr(L"Выбор города", L"Choose a city").c_str(),
                    MB_OK | MB_ICONWARNING);
                return TRUE;
            }
            const City &city = *st->matches[static_cast<size_t>(selected)];
            st->target->city = city.label();
            st->target->latitude = city.latitude;
            st->target->longitude = city.longitude;
            st->target->timezone = city.timezone;
            st->target->dst = city.dst;
            EndDialog(dlg, IDOK);
            return TRUE;
        }
        if (id == IDCANCEL) {
            EndDialog(dlg, IDCANCEL);
            return TRUE;
        }
        break;
    }
    default:
        break;
    }
    return FALSE;
}

// ---------------------------------------------------------------------------
// Qada dialog
// ---------------------------------------------------------------------------

struct QadaDialogState {
    const DialogHost *host = nullptr;
    HWND dlg = nullptr;
    std::vector<int> prayers;
};

void updateQadaDebt(QadaDialogState *st) {
    int selection = comboSelection(st->dlg, IDC_QADA_PRAYER);
    if (selection < 0
        || selection >= static_cast<int>(st->prayers.size())) {
        return;
    }
    const int prayer = st->prayers[static_cast<size_t>(selection)];
    const int64_t debt = st->host->journal->qadaDebt(prayer);
    setItemText(st->dlg, IDC_QADA_DEBT,
                tr(L"Текущий долг када: ", L"Current qada debt: ")
                    + std::to_wstring(debt));
}

INT_PTR CALLBACK qadaProc(HWND dlg, UINT message, WPARAM wParam,
                          LPARAM lParam) {
    auto *st = reinterpret_cast<QadaDialogState *>(
        GetWindowLongPtrW(dlg, DWLP_USER));
    switch (message) {
    case WM_INITDIALOG: {
        st = reinterpret_cast<QadaDialogState *>(lParam);
        SetWindowLongPtrW(dlg, DWLP_USER, reinterpret_cast<LONG_PTR>(st));
        st->dlg = dlg;
        setDialogIcons(dlg, st->host->instance);
        setCaption(dlg, tr(L"Добавить запись када",
                           L"Add qada record"));
        setItemText(dlg, IDC_QADA_PRAYER_LABEL,
                    tr(L"&Намаз:", L"&Prayer:"));
        setItemText(dlg, IDC_QADA_DATE_LABEL, tr(L"&Дата:", L"&Date:"));
        setItemText(dlg, IDC_QADA_COUNT_LABEL,
                    tr(L"&Количество:", L"&Count:"));
        setItemText(dlg, IDOK, tr(L"&Добавить", L"&Add"));
        setItemText(dlg, IDCANCEL, tr(L"Отмена", L"Cancel"));
        {
            HWND countEdit = GetDlgItem(dlg, IDC_QADA_COUNT);
            HWND countSpin = GetDlgItem(dlg, IDC_QADA_COUNT_SPIN);
            if (countEdit && countSpin) {
                SendMessageW(countSpin, UDM_SETBUDDY,
                             reinterpret_cast<WPARAM>(countEdit), 0);
                SendMessageW(countSpin, UDM_SETRANGE32, 1, 100000);
                SendMessageW(countSpin, UDM_SETPOS32, 0, 1);
            }
        }
        st->prayers.clear();
        for (int i = 0; i < 6; ++i) {
            if (!st->host->journal->tracked(i)) continue;
            st->prayers.push_back(i);
            addComboItem(dlg, IDC_QADA_PRAYER, prayerName(i));
        }
        selectCombo(dlg, IDC_QADA_PRAYER, 0);
        CivilDate today = todayCivil(st->host->journal->nowEpoch(),
                                     st->host->settings->effectiveOffset());
        SYSTEMTIME systime{};
        systime.wYear = static_cast<WORD>(today.year);
        systime.wMonth = static_cast<WORD>(today.month);
        systime.wDay = static_cast<WORD>(today.day);
        SendDlgItemMessageW(dlg, IDC_QADA_DATE, DTM_SETSYSTEMTIME, GDT_VALID,
                            reinterpret_cast<LPARAM>(&systime));
        setItemText(dlg, IDC_QADA_COUNT, L"1");
        updateQadaDebt(st);
        return TRUE;
    }
    case WM_COMMAND: {
        if (!st) break;
        int id = LOWORD(wParam);
        if (id == IDC_QADA_PRAYER && HIWORD(wParam) == CBN_SELCHANGE) {
            updateQadaDebt(st);
            return TRUE;
        }
        if (id == IDOK) {
            const int selection = comboSelection(dlg, IDC_QADA_PRAYER);
            int prayer = -1;
            if (selection >= 0
                && selection < static_cast<int>(st->prayers.size())) {
                prayer = st->prayers[static_cast<size_t>(selection)];
            }
            SYSTEMTIME systime{};
            LRESULT result = SendDlgItemMessageW(
                dlg, IDC_QADA_DATE, DTM_GETSYSTEMTIME, 0,
                reinterpret_cast<LPARAM>(&systime));
            int count = 1;
            if (prayer < 0 || prayer >= 6 || result != GDT_VALID) {
                MessageBoxW(
                    dlg, tr(L"Выберите намаз и дату.",
                            L"Select a prayer and a date.").c_str(),
                    tr(L"Добавить запись када",
                       L"Add qada record").c_str(),
                    MB_OK | MB_ICONWARNING);
                return TRUE;
            }
            if (!parseIntItem(dlg, IDC_QADA_COUNT, count) || count < 1
                || count > 100000) {
                MessageBoxW(
                    dlg,
                    tr(L"Укажите количество от 1 до 100000.",
                       L"Enter a count between 1 and 100,000.").c_str(),
                    tr(L"Добавить запись када",
                       L"Add qada record").c_str(),
                    MB_OK | MB_ICONWARNING);
                if (HWND edit = GetDlgItem(dlg, IDC_QADA_COUNT)) {
                    SendMessageW(edit, EM_SETSEL, 0, -1);
                    SetFocus(edit);
                }
                return TRUE;
            }
            CivilDate date{static_cast<int>(systime.wYear),
                           static_cast<int>(systime.wMonth),
                           static_cast<int>(systime.wDay)};
            if (!validCivilDate(date)) {
                MessageBoxW(
                    dlg, tr(L"Некорректная дата.", L"Invalid date.").c_str(),
                    tr(L"Добавить запись када",
                       L"Add qada record").c_str(),
                    MB_OK | MB_ICONWARNING);
                return TRUE;
            }
            if (!st->host->journal->addQada(prayerKey(prayer), date, "",
                                            count)) {
                std::wstring message = tr(
                    L"Не удалось сохранить запись.",
                    L"Could not save the record.");
                if (!st->host->journal->lastError().empty()) {
                    message += L"\n" + st->host->journal->lastError();
                }
                MessageBoxW(dlg, message.c_str(),
                            tr(L"Добавить запись када",
                               L"Add qada record").c_str(),
                            MB_OK | MB_ICONERROR);
                return TRUE;
            }
            EndDialog(dlg, IDOK);
            return TRUE;
        }
        if (id == IDCANCEL) {
            EndDialog(dlg, IDCANCEL);
            return TRUE;
        }
        break;
    }
    default:
        break;
    }
    return FALSE;
}

// ---------------------------------------------------------------------------
// Edit entry dialog
// ---------------------------------------------------------------------------

struct EditDialogState {
    const DialogHost *host = nullptr;
    std::string entryId;
};

INT_PTR CALLBACK editProc(HWND dlg, UINT message, WPARAM wParam,
                          LPARAM lParam) {
    auto *st = reinterpret_cast<EditDialogState *>(
        GetWindowLongPtrW(dlg, DWLP_USER));
    switch (message) {
    case WM_INITDIALOG: {
        st = reinterpret_cast<EditDialogState *>(lParam);
        SetWindowLongPtrW(dlg, DWLP_USER, reinterpret_cast<LONG_PTR>(st));
        setDialogIcons(dlg, st->host->instance);
        setCaption(dlg, tr(L"Изменить запись", L"Edit entry"));
        setItemText(dlg, IDC_EDIT_WINDOW_LABEL, tr(L"&Окно:", L"&Window:"));
        setItemText(dlg, IDC_EDIT_CONFIRMED_LABEL,
                    tr(L"&Отмечено:", L"&Marked at:"));
        setItemText(dlg, IDC_EDIT_STATUS_LABEL,
                    tr(L"&Статус:", L"&Status:"));
        setItemText(dlg, IDOK, tr(L"ОК", L"OK"));
        setItemText(dlg, IDCANCEL, tr(L"Отмена", L"Cancel"));
        JournalEntry entry = st->host->journal->entry(st->entryId);
        if (entry.id.empty()) {
            EndDialog(dlg, IDCANCEL);
            return FALSE;
        }
        int index = prayerIndex(entry.prayer);
        CivilDate date{};
        parseIsoDate(entry.date, date);
        std::wstring info = prayerName(index) + L"  ·  "
            + formatDateRu(date);
        if (entry.qada) info += tr(L"  ·  када", L"  ·  qada");
        SetDlgItemTextW(dlg, IDC_EDIT_INFO, info.c_str());

        const char *statuses[] = {"pending", "confirmed", "auto",
                                  "skipped", "missed", "made-up"};
        int selected = 0;
        for (int i = 0; i < 6; ++i) {
            addComboItem(dlg, IDC_EDIT_STATUS, statusLabel(statuses[i]));
            if (entry.status == statuses[i]) selected = i;
        }
        selectCombo(dlg, IDC_EDIT_STATUS, selected);

        std::wstring scheduled = L"—";
        if (!entry.scheduled.empty()) {
            scheduled = prettyIso(entry.scheduled);
        } else if (entry.start > 0) {
            scheduled = formatDateTimeLocal(
                entry.start, st->host->settings->effectiveOffset());
        }
        SetDlgItemTextW(dlg, IDC_EDIT_SCHEDULED, scheduled.c_str());
        SetDlgItemTextW(dlg, IDC_EDIT_CONFIRMED,
                        prettyIso(entry.confirmedAt).c_str());
        return TRUE;
    }
    case WM_COMMAND: {
        if (!st) break;
        int id = LOWORD(wParam);
        if (id == IDOK) {
            const char *statuses[] = {"pending", "confirmed", "auto",
                                      "skipped", "missed", "made-up"};
            int status = comboSelection(dlg, IDC_EDIT_STATUS);
            if (status < 0 || status >= 6) status = 0;
            JournalEntry updated =
                st->host->journal->entry(st->entryId);
            if (updated.id.empty()) {
                EndDialog(dlg, IDCANCEL);
                return TRUE;
            }
            updated.status = statuses[status];
            if (st->host->journal->updateEntry(updated)) {
                EndDialog(dlg, IDOK);
            } else {
                std::wstring message = tr(
                    L"Не удалось сохранить изменения.",
                    L"Could not save changes.");
                if (!st->host->journal->lastError().empty()) {
                    message += L"\n" + st->host->journal->lastError();
                }
                MessageBoxW(
                    dlg, message.c_str(),
                    tr(L"Изменить запись", L"Edit entry").c_str(),
                    MB_OK | MB_ICONERROR);
            }
            return TRUE;
        }
        if (id == IDCANCEL) {
            EndDialog(dlg, IDCANCEL);
            return TRUE;
        }
        break;
    }
    default:
        break;
    }
    return FALSE;
}

// ---------------------------------------------------------------------------
// Initial qada dialog
// ---------------------------------------------------------------------------

INT_PTR CALLBACK initialQadaProc(HWND dlg, UINT message, WPARAM wParam,
                                 LPARAM lParam) {
    auto *host = reinterpret_cast<const DialogHost *>(
        GetWindowLongPtrW(dlg, DWLP_USER));
    switch (message) {
    case WM_INITDIALOG: {
        host = reinterpret_cast<const DialogHost *>(lParam);
        SetWindowLongPtrW(dlg, DWLP_USER, reinterpret_cast<LONG_PTR>(host));
        setDialogIcons(dlg, host->instance);
        setCaption(dlg, tr(L"Начальный долг када", L"Initial qada debt"));
        setItemText(dlg, IDC_INIT_INTRO,
                    tr(L"Укажите число пропущенных молитв до начала ведения "
                       L"журнала. Текущий долг када показан справа.",
                       L"Enter the number of missed prayers before journaling "
                       L"began. The current qada debt is shown on the right."));
        setItemText(dlg, IDC_INIT_COL_PRAYER, tr(L"Намаз", L"Prayer"));
        setItemText(dlg, IDC_INIT_COL_INITIAL,
                    tr(L"Начальный долг", L"Initial debt"));
        setItemText(dlg, IDC_INIT_COL_CURRENT,
                    tr(L"Текущий долг", L"Current debt"));
        const int labelIds[6] = {
            IDC_INIT_FAJR_LABEL, IDC_INIT_DHUHR_LABEL, IDC_INIT_ASR_LABEL,
            IDC_INIT_MAGHRIB_LABEL, IDC_INIT_ISHA_LABEL,
            IDC_INIT_WITR_LABEL,
        };
        for (int i = 0; i < 6; ++i) {
            setItemText(dlg, labelIds[i], L"&" + prayerName(i) + L":");
        }
        setItemText(dlg, IDC_INIT_FORMULA,
                    tr(L"Долг када = начальный долг + пропущенные − "
                       L"восполненные.",
                       L"Qada debt = initial debt + missed − made up."));
        setItemText(dlg, IDOK, tr(L"ОК", L"OK"));
        setItemText(dlg, IDCANCEL, tr(L"Отмена", L"Cancel"));
        const int ids[6] = {IDC_INIT_FAJR, IDC_INIT_DHUHR, IDC_INIT_ASR,
                            IDC_INIT_MAGHRIB, IDC_INIT_ISHA, IDC_INIT_WITR};
        const int curIds[6] = {IDC_INIT_CUR_FAJR, IDC_INIT_CUR_DHUHR,
                               IDC_INIT_CUR_ASR, IDC_INIT_CUR_MAGHRIB,
                               IDC_INIT_CUR_ISHA, IDC_INIT_CUR_WITR};
        for (int i = 0; i < 6; ++i) {
            if (!host->journal->tracked(i)) {
                EnableWindow(GetDlgItem(dlg, ids[i]), FALSE);
                setItemText(dlg, ids[i], L"0");
                setItemText(dlg, curIds[i], L"—");
                continue;
            }
            setItemText(dlg, ids[i],
                        std::to_wstring(host->journal->initialQada(i)));
            setItemText(dlg, curIds[i],
                        std::to_wstring(host->journal->qadaDebt(i)));
        }
        return TRUE;
    }
    case WM_COMMAND: {
        if (!host) break;
        int id = LOWORD(wParam);
        if (id == IDOK) {
            const int ids[6] = {IDC_INIT_FAJR, IDC_INIT_DHUHR, IDC_INIT_ASR,
                                IDC_INIT_MAGHRIB, IDC_INIT_ISHA,
                                IDC_INIT_WITR};
            int values[6] = {};
            int previous[6] = {};
            for (int i = 0; i < 6; ++i) {
                previous[i] = static_cast<int>(host->journal->initialQada(i));
                if (!host->journal->tracked(i)) {
                    values[i] = previous[i];
                    continue;
                }
                if (!parseIntItem(dlg, ids[i], values[i]) || values[i] < 0
                    || values[i] > 1000000) {
                    MessageBoxW(
                        dlg,
                        tr(L"Введите целое неотрицательное число (0…1000000).",
                           L"Enter a non-negative whole number (0–1,000,000).")
                            .c_str(),
                        tr(L"Начальный долг када", L"Initial qada debt")
                            .c_str(),
                        MB_OK | MB_ICONWARNING);
                    return TRUE;
                }
            }
            for (int i = 0; i < 6; ++i) {
                if (values[i] == previous[i]) continue;
                if (!host->journal->setInitialQada(i, values[i])) {
                    for (int j = 0; j < i; ++j) {
                        if (values[j] != previous[j]) {
                            (void)host->journal->setInitialQada(j, previous[j]);
                        }
                    }
                    std::wstring message = tr(
                        L"Не удалось сохранить начальный долг.",
                        L"Could not save the initial debt.");
                    if (!host->journal->lastError().empty()) {
                        message += L"\n" + host->journal->lastError();
                    }
                    MessageBoxW(dlg, message.c_str(),
                                tr(L"Начальный долг када",
                                   L"Initial qada debt").c_str(),
                                MB_OK | MB_ICONERROR);
                    return TRUE;
                }
            }
            EndDialog(dlg, IDOK);
            return TRUE;
        }
        if (id == IDCANCEL) {
            EndDialog(dlg, IDCANCEL);
            return TRUE;
        }
        break;
    }
    default:
        break;
    }
    return FALSE;
}

// ---------------------------------------------------------------------------
// About dialog
// ---------------------------------------------------------------------------

struct AboutState {
    const DialogHost *host = nullptr;
    HICON icon = nullptr;
    HFONT titleFont = nullptr;
};

HFONT derivedBoldFont(HWND control, int scaleNum, int scaleDen) {
    HFONT base = reinterpret_cast<HFONT>(
        SendMessageW(control, WM_GETFONT, 0, 0));
    LOGFONTW lf{};
    if (!base || !GetObjectW(base, sizeof(lf), &lf)) return nullptr;
    lf.lfWeight = FW_BOLD;
    lf.lfWidth = 0;
    lf.lfHeight = MulDiv(lf.lfHeight, scaleNum, scaleDen);
    return CreateFontIndirectW(&lf);
}

INT_PTR CALLBACK aboutProc(HWND dlg, UINT message, WPARAM wParam,
                           LPARAM lParam) {
    auto *st = reinterpret_cast<AboutState *>(
        GetWindowLongPtrW(dlg, DWLP_USER));
    switch (message) {
    case WM_INITDIALOG: {
        st = reinterpret_cast<AboutState *>(lParam);
        SetWindowLongPtrW(dlg, DWLP_USER, reinterpret_cast<LONG_PTR>(st));
        setDialogIcons(dlg, st->host->instance);
        setCaption(dlg, tr(L"О программе Salaat Journal",
                           L"About Salaat Journal"));
        setItemText(dlg, IDC_ABOUT_SUBTITLE,
                    tr(L"Журнал выполненных намазов, долга када и истории",
                       L"Journal of completed prayers, qada debt, and "
                       L"history"));
        setItemText(dlg, IDOK, tr(L"ОК", L"OK"));
        st->icon = reinterpret_cast<HICON>(LoadImageW(
            st->host->instance, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON, 32, 32,
            LR_DEFAULTCOLOR));
        if (st->icon) {
            SendDlgItemMessageW(dlg, IDC_ABOUT_ICON, STM_SETICON,
                                reinterpret_cast<WPARAM>(st->icon), 0);
        }
        if (HWND title = GetDlgItem(dlg, IDC_ABOUT_TITLE)) {
            st->titleFont = derivedBoldFont(title, 1, 1);
            if (st->titleFont) {
                SendMessageW(title, WM_SETFONT,
                             reinterpret_cast<WPARAM>(st->titleFont), TRUE);
            }
        }
        std::wstring info;
        if (uiEnglish()) {
            info += L"Version " + std::wstring(kAppVersion)
                + L" · Windows XP or later (32-bit)\n\n";
            info += L"Prayer journal: completion tracking, qada debt, history, "
                    L"reminders, and CSV export. The journal format is "
                    L"compatible with Namaz (tracker.json, version 1).\n\n";
            info += L"Prayer times are calculated from the city, coordinates, "
                    L"time zone, calculation method, madhhab, and "
                    L"adjustments. Settings of other applications are never "
                    L"changed.\n\n";
            info += L"Hotkeys: Ctrl+1/2/3 — tabs, Ctrl+Q — make up a prayer, "
                    L"Ctrl+E — export, Ctrl+F — search, F2 — edit, "
                    L"Del — delete, F5 — refresh.\n\n";
            info += L"Data folder: " + dataDirectory() + L"\n";
            info += L"License: GPL-3.0-or-later · calculation engine: "
                    L"ITL (LGPL-2.1)";
        } else {
            info += L"Версия " + std::wstring(kAppVersion)
                + L" · Windows XP и новее (32-бит)\n\n";
            info += L"Журнал выполненных намазов: отметки выполнения, долг "
                    L"када, история, напоминания и экспорт в CSV. Формат "
                    L"журнала совместим с Namaz (tracker.json, version 1)."
                    L"\n\n";
            info += L"Время молитв рассчитывается по городу, координатам, "
                    L"часовому поясу, методу расчёта, мазхабу и поправкам. "
                    L"Настройки других приложений не изменяются.\n\n";
            info += L"Горячие клавиши: Ctrl+1/2/3 — вкладки, Ctrl+Q — "
                    L"восполнить намаз, Ctrl+E — экспорт, Ctrl+F — поиск, "
                    L"F2 — изменить, Del — удалить, F5 — обновить.\n\n";
            info += L"Папка данных: " + dataDirectory() + L"\n";
            info += L"Лицензия: GPL-3.0-or-later · модуль расчёта: "
                    L"ITL (LGPL-2.1)";
        }
        SetDlgItemTextW(dlg, IDC_ABOUT_INFO, info.c_str());
        return TRUE;
    }
    case WM_COMMAND: {
        if (!st) break;
        int id = LOWORD(wParam);
        if (id == IDOK || id == IDCANCEL) {
            EndDialog(dlg, IDOK);
            return TRUE;
        }
        break;
    }
    case WM_NCDESTROY:
        if (st) {
            if (st->icon) DestroyIcon(st->icon);
            if (st->titleFont) DeleteObject(st->titleFont);
        }
        break;
    default:
        break;
    }
    return FALSE;
}

}  // namespace

bool showSettingsDialog(const DialogHost &host) {
    SettingsState st;
    st.host = &host;
    st.draft = *host.settings;
    return DialogBoxParamW(host.instance, MAKEINTRESOURCEW(IDD_SETTINGS),
                           host.owner, settingsProc,
                           reinterpret_cast<LPARAM>(&st)) == IDOK;
}

bool pickCityInteractive(HWND owner, HINSTANCE instance, AppSettings &settings) {
    CityDialogState st;
    st.instance = instance;
    st.target = &settings;
    return DialogBoxParamW(instance, MAKEINTRESOURCEW(IDD_CITY), owner,
                           cityProc, reinterpret_cast<LPARAM>(&st)) == IDOK;
}

bool showQadaDialog(const DialogHost &host) {
    if (!host.settings->enabled) {
        MessageBoxW(
            host.owner,
            tr(L"Журнал отключён в параметрах.",
               L"The journal is disabled in Settings.").c_str(),
            tr(L"Добавить запись када", L"Add qada record").c_str(),
            MB_OK | MB_ICONINFORMATION);
        return false;
    }
    QadaDialogState st;
    st.host = &host;
    return DialogBoxParamW(host.instance, MAKEINTRESOURCEW(IDD_QADA),
                           host.owner, qadaProc,
                           reinterpret_cast<LPARAM>(&st)) == IDOK;
}

bool showEditDialog(const DialogHost &host, const std::string &entryId) {
    EditDialogState st;
    st.host = &host;
    st.entryId = entryId;
    return DialogBoxParamW(host.instance, MAKEINTRESOURCEW(IDD_EDIT),
                           host.owner, editProc,
                           reinterpret_cast<LPARAM>(&st)) == IDOK;
}

bool showInitialQadaDialog(const DialogHost &host) {
    return DialogBoxParamW(host.instance, MAKEINTRESOURCEW(IDD_INITIAL_QADA),
                           host.owner, initialQadaProc,
                           reinterpret_cast<LPARAM>(&host)) == IDOK;
}

void showAboutDialog(const DialogHost &host) {
    AboutState st;
    st.host = &host;
    DialogBoxParamW(host.instance, MAKEINTRESOURCEW(IDD_ABOUT), host.owner,
                    aboutProc, reinterpret_cast<LPARAM>(&st));
}
