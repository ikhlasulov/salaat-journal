#pragma once

#include <string>

#include "settings.h"
#include "util.h"

struct PrayerTimesDay {
    bool valid[6] = {false, false, false, false, false, false};
    int hour[6] = {};
    int minute[6] = {};
    int second[6] = {};
    bool extreme[6] = {};
};

class SalaatEngine {
public:
    SalaatEngine() = default;
    ~SalaatEngine();
    SalaatEngine(const SalaatEngine &) = delete;
    SalaatEngine &operator=(const SalaatEngine &) = delete;

    static std::wstring findDllPath();
    bool load(const std::wstring &dllPath, std::wstring *error = nullptr);
    void unload();
    bool loaded() const { return m_getPrayer != nullptr; }
    const std::wstring &path() const { return m_path; }

    PrayerTimesDay calculate(const AppSettings &settings,
                             const CivilDate &date) const;
    // Direction to the Kaaba clockwise from true north, in degrees [0, 360).
    // Returns -1 when the engine is not loaded.
    double qiblaDegrees(const AppSettings &settings) const;

private:
    using GetPrayerFn = void(__stdcall *)(void *out, const void *location,
                                           void *method, const void *date,
                                           int prayerIndex, int methodIndex);
    using GetQiblaFn = double(__stdcall *)(const void *location);

    HMODULE m_module = nullptr;
    GetPrayerFn m_getPrayer = nullptr;
    GetQiblaFn m_getNorthQibla = nullptr;
    std::wstring m_path;
};
