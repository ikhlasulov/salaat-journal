#include "settings.h"

#include "util.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cwchar>

namespace {

constexpr int kLayoutVersion = 4;

}  // namespace

Json settingsToJson(const AppSettings &s) {
    Json root = Json::makeObject();
    root.set("city", s.city);
    root.set("latitude", s.latitude);
    root.set("longitude", s.longitude);
    root.set("timezone", s.timezone);
    root.set("dst", s.dst);
    root.set("method", s.method);
    root.set("mathhab", s.mathhab);
    root.set("round", s.round);
    root.set("extreme", s.extreme);
    root.set("fajr_angle", s.fajrAngle);
    root.set("ishaa_angle", s.ishaaAngle);
    Json adjust = Json::makeArray();
    for (double value : s.adjust) adjust.push(value);
    root.set("adjust", adjust);
    root.set("dhuhr_minutes", s.dhuhrMinutes);
    root.set("maghrib_minutes", s.maghribMinutes);
    root.set("witr", s.witr);
    root.set("notify", s.notify);
    root.set("notify_on_startup", s.notifyOnStartup);
    root.set("auto_confirm", s.autoConfirm);
    root.set("enabled", s.enabled);
    root.set("notify_buttons", s.notifyButtons);
    root.set("history_days", s.historyDays);
    root.set("notify_delay_minutes", s.notifyDelayMinutes);
    root.set("repeat_minutes", s.repeatMinutes);
    root.set("repeat_limit", s.repeatLimit);
    root.set("qada_reminder", s.qadaReminder);
    root.set("last_qada_reminder", s.lastQadaReminder);
    root.set("nearest_lat", s.nearestLat);
    root.set("close_to_tray", s.closeToTray);
    root.set("autostart", s.autostart);
    root.set("start_minimized", s.startMinimized);
    root.set("active_tab", s.activeTab);
    root.set("language", s.language);
    root.set("layout_version", kLayoutVersion);
    if (s.windowSaved) {
        root.set("window_x", s.windowX);
        root.set("window_y", s.windowY);
        root.set("window_w", s.windowW);
        root.set("window_h", s.windowH);
        root.set("window_maximized", s.windowMaximized);
    }
    return root;
}

void settingsFromJson(const Json &root, AppSettings &s) {
    if (!root.isObject()) return;
    if (root.get("city").isString()) s.city = root.get("city").asString();
    if (root.get("latitude").isNumber())
        s.latitude = root.get("latitude").asDouble();
    if (root.get("longitude").isNumber())
        s.longitude = root.get("longitude").asDouble();
    if (root.get("timezone").isNumber())
        s.timezone = root.get("timezone").asDouble();
    if (root.get("dst").isNumber()) s.dst = root.get("dst").asInt();

    if (root.get("method").isNumber())
        s.method = std::clamp(root.get("method").asInt(), 0, 6);
    if (root.get("mathhab").isNumber())
        s.mathhab = root.get("mathhab").asInt() == 2 ? 2 : 1;
    if (root.get("round").isNumber())
        s.round = std::clamp(root.get("round").asInt(), 0, 3);
    if (root.get("extreme").isNumber())
        s.extreme = std::clamp(root.get("extreme").asInt(), 0, 15);
    if (root.get("fajr_angle").isNumber())
        s.fajrAngle = root.get("fajr_angle").asDouble();
    if (root.get("ishaa_angle").isNumber())
        s.ishaaAngle = root.get("ishaa_angle").asDouble();

    const Json &adjust = root.get("adjust");
    if (adjust.isArray()) {
        for (int i = 0; i < 6 && i < static_cast<int>(adjust.array().size());
             ++i) {
            s.adjust[i] = adjust.array()[static_cast<size_t>(i)].asDouble();
        }
    }
    if (root.get("dhuhr_minutes").isNumber())
        s.dhuhrMinutes = root.get("dhuhr_minutes").asInt();
    if (root.get("maghrib_minutes").isNumber())
        s.maghribMinutes = root.get("maghrib_minutes").asInt();

    if (root.get("witr").isBool()) s.witr = root.get("witr").asBool();
    if (root.get("notify").isBool()) s.notify = root.get("notify").asBool();
    if (root.get("notify_on_startup").isBool())
        s.notifyOnStartup = root.get("notify_on_startup").asBool();
    if (root.get("auto_confirm").isBool())
        s.autoConfirm = root.get("auto_confirm").asBool();
    if (root.get("enabled").isBool())
        s.enabled = root.get("enabled").asBool();
    if (root.get("notify_buttons").isBool())
        s.notifyButtons = root.get("notify_buttons").asBool();
    if (root.get("history_days").isNumber()) {
        s.historyDays = std::max(0, root.get("history_days").asInt());
    }
    if (root.get("notify_delay_minutes").isNumber()) {
        s.notifyDelayMinutes =
            std::clamp(root.get("notify_delay_minutes").asInt(), 0, 1440);
    }
    if (root.get("repeat_minutes").isNumber()) {
        s.repeatMinutes = std::max(0, root.get("repeat_minutes").asInt());
    }
    if (root.get("repeat_limit").isNumber()) {
        s.repeatLimit = std::max(0, root.get("repeat_limit").asInt());
    }
    if (root.get("qada_reminder").isNumber()) {
        s.qadaReminder = std::max(0, root.get("qada_reminder").asInt());
    }
    if (root.get("last_qada_reminder").isString()) {
        s.lastQadaReminder = root.get("last_qada_reminder").asString();
    }
    if (root.get("nearest_lat").isNumber()) {
        s.nearestLat = std::clamp(root.get("nearest_lat").asDouble(), 0.0, 90.0);
    }
    if (root.get("close_to_tray").isBool()) {
        s.closeToTray = root.get("close_to_tray").asBool();
    }
    if (root.get("autostart").isBool()) {
        s.autostart = root.get("autostart").asBool();
    }
    if (root.get("start_minimized").isBool()) {
        s.startMinimized = root.get("start_minimized").asBool();
    }
    if (root.get("active_tab").isNumber()) {
        s.activeTab = std::clamp(root.get("active_tab").asInt(), 0, 2);
    }
    if (root.get("language").isString()) {
        s.language = root.get("language").asString() == "en" ? "en" : "ru";
    }
    if (root.get("window_x").isNumber() && root.get("window_y").isNumber()
        && root.get("window_w").isNumber()
        && root.get("window_h").isNumber()) {
        s.windowSaved = true;
        s.windowX = root.get("window_x").asInt();
        s.windowY = root.get("window_y").asInt();
        s.windowW = std::max(720, root.get("window_w").asInt());
        s.windowH = std::max(500, root.get("window_h").asInt());
        if (root.get("window_maximized").isBool()) {
            s.windowMaximized = root.get("window_maximized").asBool();
        }
    }

    s.latitude = std::clamp(s.latitude, -90.0, 90.0);
    s.longitude = std::clamp(s.longitude, -180.0, 180.0);
    s.timezone = std::clamp(s.timezone, -12.0, 14.0);
    s.fajrAngle = std::clamp(s.fajrAngle, 0.0, 30.0);
    s.ishaaAngle = std::clamp(s.ishaaAngle, 0.0, 30.0);
    for (double &value : s.adjust) value = std::clamp(value, -60.0, 60.0);
    s.dhuhrMinutes = std::clamp(s.dhuhrMinutes, -60, 60);
    s.maghribMinutes = std::clamp(s.maghribMinutes, -60, 60);
}

bool AppSettings::load(const std::wstring &path) {
    std::string text;
    if (!readFileUtf8(path, text)) return false;
    std::string error;
    Json root = Json::parse(text, &error);
    bool compatible = root.isObject();
    if (compatible) {
        const Json &layout = root.get("layout_version");
        compatible = layout.isNumber() && layout.asInt() == kLayoutVersion;
    }
    if (!compatible) {
        // Recreate an incompatible or damaged config with safe defaults.
        *this = AppSettings{};
        save(path);
        return false;
    }
    settingsFromJson(root, *this);
    return true;
}

bool AppSettings::save(const std::wstring &path, std::wstring *error) const {
    return writeFileAtomicUtf8(path, settingsToJson(*this).dump(2), error);
}

Json AppSettings::toJournalSettings() const {
    Json root = Json::makeObject();
    root.set("enabled", enabled);
    root.set("witr", witr);
    Json notifyMap = Json::makeObject();
    Json autoMap = Json::makeObject();
    const char *keys[6] = {"fajr", "dhuhr", "asr",
                           "maghrib", "isha", "witr"};
    for (int i = 0; i < 6; ++i) {
        notifyMap.set(keys[i], notify);
        autoMap.set(keys[i], autoConfirm);
    }
    root.set("notify", notifyMap);
    root.set("auto_confirm", autoMap);
    root.set("notify_buttons", notifyButtons);
    root.set("qada_reminder", qadaReminder);
    root.set("history_days", historyDays);
    root.set("notify_delay_minutes", notifyDelayMinutes);
    root.set("repeat_minutes", repeatMinutes);
    root.set("repeat_limit", repeatLimit);
    return root;
}

namespace {
const wchar_t *const kRunKey =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
const wchar_t *const kRunValue = L"SalaatJournal";

bool readAutostartValue(std::wstring &out) {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunKey, 0, KEY_QUERY_VALUE, &key)
        != ERROR_SUCCESS) {
        return false;
    }
    DWORD type = 0;
    DWORD bytes = 0;
    LONG result = RegQueryValueExW(key, kRunValue, nullptr, &type, nullptr,
                                   &bytes);
    if (result != ERROR_SUCCESS || type != REG_SZ || bytes == 0
        || bytes > 8192) {
        RegCloseKey(key);
        return false;
    }
    out.resize(bytes / sizeof(wchar_t) + 1, L'\0');
    result = RegQueryValueExW(key, kRunValue, nullptr, &type,
                              reinterpret_cast<BYTE *>(out.data()), &bytes);
    RegCloseKey(key);
    if (result != ERROR_SUCCESS) return false;
    out.resize(wcslen(out.c_str()));
    return true;
}
}  // namespace

bool setAutostartEnabled(bool enabled) {
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kRunKey, 0, nullptr, 0,
                        KEY_SET_VALUE, nullptr, &key, nullptr)
        != ERROR_SUCCESS) {
        return false;
    }
    LONG result = ERROR_SUCCESS;
    if (enabled) {
        std::wstring path = exePath();
        if (path.empty()) {
            RegCloseKey(key);
            return false;
        }
        const std::wstring command = L"\"" + path + L"\"";
        result = RegSetValueExW(
            key, kRunValue, 0, REG_SZ,
            reinterpret_cast<const BYTE *>(command.c_str()),
            static_cast<DWORD>((command.size() + 1) * sizeof(wchar_t)));
    } else {
        result = RegDeleteValueW(key, kRunValue);
        if (result == ERROR_FILE_NOT_FOUND) result = ERROR_SUCCESS;
    }
    RegCloseKey(key);
    return result == ERROR_SUCCESS;
}

bool isAutostartEnabled() {
    std::wstring value;
    if (!readAutostartValue(value)) return false;
    std::wstring path = exePath();
    if (path.empty()) return false;
    const std::wstring expected = L"\"" + path + L"\"";
    return _wcsicmp(value.c_str(), expected.c_str()) == 0;
}
