#pragma once

#include <string>

#include "json.h"

struct AppSettings {
    std::string city = "Makkah";
    double latitude = 21.423333;
    double longitude = 39.823333;
    double timezone = 3.0;
    int dst = 0;

    int method = 6;   // 0 custom, 1 Egypt, 2 Karachi Shafi, 3 Karachi Hanafi,
                      // 4 ISNA, 5 MWL, 6 Umm al-Qura
    int mathhab = 1;  // 1 Shafi, 2 Hanafi
    int round = 2;    // ITL rounding 0..3
    int extreme = 5;  // ITL extreme latitude method 0..15
    double nearestLat = 48.5; // ITL nearest latitude for extreme methods
    double fajrAngle = 18.5;
    double ishaaAngle = 18.0;
    double adjust[6] = {0, 0, 0, 0, 0, 0};
    int dhuhrMinutes = 0;
    int maghribMinutes = 0;

    bool witr = false;
    bool notify = true;
    bool notifyOnStartup = true;
    bool autoConfirm = false;
    bool enabled = true;
    bool notifyButtons = true;
    bool closeToTray = true;
    bool autostart = false;
    bool startMinimized = false;
    int historyDays = 365;
    int notifyDelayMinutes = 0;
    int repeatMinutes = 5;
    int repeatLimit = 12;
    int qadaReminder = 0;
    std::string lastQadaReminder;
    std::string language = "ru";

    // Window placement and UI state persisted between runs.
    bool windowSaved = false;
    int windowX = 0;
    int windowY = 0;
    int windowW = 920;
    int windowH = 520;
    bool windowMaximized = false;
    int activeTab = 0;

    double effectiveOffset() const {
        return timezone + (dst ? 1.0 : 0.0);
    }

    bool load(const std::wstring &path);
    bool save(const std::wstring &path,
              std::wstring *error = nullptr) const;
    Json toJournalSettings() const;
};

Json settingsToJson(const AppSettings &settings);
void settingsFromJson(const Json &root, AppSettings &settings);

// Registers or removes the application in HKCU\...\Run for the current user.
bool setAutostartEnabled(bool enabled);
bool isAutostartEnabled();
