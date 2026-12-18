#include "engine.h"

#include "salaat_time.h"

#include <cstring>

SalaatEngine::~SalaatEngine() {
    unload();
}

std::wstring SalaatEngine::findDllPath() {
    std::wstring overridePath = getEnvW(L"SALAAT_TIME_DLL");
    if (!overridePath.empty()) {
        DWORD attributes = GetFileAttributesW(overridePath.c_str());
        if (attributes != INVALID_FILE_ATTRIBUTES
            && !(attributes & FILE_ATTRIBUTE_DIRECTORY)) {
            return overridePath;
        }
    }

    wchar_t buffer[MAX_PATH * 4];
    DWORD size = GetModuleFileNameW(nullptr, buffer,
                                    static_cast<DWORD>(std::size(buffer)));
    if (size > 0 && size < std::size(buffer)) {
        std::wstring path(buffer, size);
        size_t slash = path.find_last_of(L"\\/");
        if (slash != std::wstring::npos) {
            std::wstring local = path.substr(0, slash + 1) + L"SalaatTime.dll";
            DWORD attributes = GetFileAttributesW(local.c_str());
            if (attributes != INVALID_FILE_ATTRIBUTES
                && !(attributes & FILE_ATTRIBUTE_DIRECTORY)) {
                return local;
            }
        }
    }

    std::wstring localCurrent = L"SalaatTime.dll";
    DWORD attributes = GetFileAttributesW(localCurrent.c_str());
    if (attributes != INVALID_FILE_ATTRIBUTES
        && !(attributes & FILE_ATTRIBUTE_DIRECTORY)) {
        return localCurrent;
    }

    std::wstring programFilesX86 = getEnvW(L"ProgramFiles(x86)");
    if (!programFilesX86.empty()) {
        std::wstring candidate =
            programFilesX86 + L"\\Salaat Time\\SalaatTime.dll";
        attributes = GetFileAttributesW(candidate.c_str());
        if (attributes != INVALID_FILE_ATTRIBUTES
            && !(attributes & FILE_ATTRIBUTE_DIRECTORY)) {
            return candidate;
        }
    }
    std::wstring programFiles = getEnvW(L"ProgramFiles");
    if (!programFiles.empty()) {
        std::wstring candidate =
            programFiles + L"\\Salaat Time\\SalaatTime.dll";
        attributes = GetFileAttributesW(candidate.c_str());
        if (attributes != INVALID_FILE_ATTRIBUTES
            && !(attributes & FILE_ATTRIBUTE_DIRECTORY)) {
            return candidate;
        }
    }
    return {};
}

bool SalaatEngine::load(const std::wstring &dllPath, std::wstring *error) {
    unload();
    if (dllPath.empty()) {
        if (error) *error = L"SalaatTime.dll не найден рядом с приложением.";
        return false;
    }
    m_module = LoadLibraryW(dllPath.c_str());
    if (!m_module) {
        if (error) {
            wchar_t buffer[256];
            std::swprintf(buffer, std::size(buffer),
                          L"Не удалось загрузить SalaatTime.dll (код %lu).",
                          GetLastError());
            *error = buffer;
        }
        return false;
    }
    m_getPrayer = reinterpret_cast<GetPrayerFn>(
        reinterpret_cast<void *>(GetProcAddress(m_module, "getPrayer")));
    m_getNorthQibla = reinterpret_cast<GetQiblaFn>(
        reinterpret_cast<void *>(GetProcAddress(m_module, "getNorthQibla")));
    if (!m_getPrayer || !m_getNorthQibla) {
        if (error) *error = L"В SalaatTime.dll отсутствуют нужные экспорты.";
        FreeLibrary(m_module);
        m_module = nullptr;
        m_getPrayer = nullptr;
        m_getNorthQibla = nullptr;
        return false;
    }
    m_path = dllPath;
    return true;
}

void SalaatEngine::unload() {
    if (m_module) {
        FreeLibrary(m_module);
        m_module = nullptr;
    }
    m_getPrayer = nullptr;
    m_getNorthQibla = nullptr;
    m_path.clear();
}

PrayerTimesDay SalaatEngine::calculate(const AppSettings &settings,
                                       const CivilDate &date) const {
    PrayerTimesDay result;
    if (!m_getPrayer) return result;

    SalaatLocation location{};
    location.degreeLong = settings.longitude;
    location.degreeLat = settings.latitude;
    location.gmtDiff = settings.timezone;
    location.dst = settings.dst;
    location.seaLevel = 0.0;
    location.pressure = 1010.0;
    location.temperature = 10.0;

    SalaatMethod base{};
    base.fajrAng = settings.fajrAngle;
    base.ishaaAng = settings.ishaaAngle;
    base.imsaakAng = 1.5;
    base.fajrInv = 0;
    base.ishaaInv = 0;
    base.imsaakInv = 0;
    base.round = settings.round;
    base.mathhab = settings.mathhab;
    base.nearestLat = settings.nearestLat > 0.0 ? settings.nearestLat : 48.5;
    base.extreme = settings.extreme;
    base.extremeLat = 0.0;
    base.offset = 0;
    for (double &offset : base.offList) offset = 0.0;

    SalaatDate engineDate{date.day, date.month, date.year};
    for (int index = 0; index < 6; ++index) {
        SalaatMethod method = base;
        SalaatPrayerOut out{-1, -1, -1, 0};
        m_getPrayer(&out, &location, &method, &engineDate, index + 1,
                    settings.method);
        bool valid = out.hour >= 0 && out.hour <= 23 && out.minute >= 0
            && out.minute <= 59 && out.second >= 0 && out.second <= 59;
        result.valid[index] = valid;
        result.hour[index] = out.hour;
        result.minute[index] = out.minute;
        result.second[index] = out.second;
            result.extreme[index] = out.isExtreme != 0;
    }
    return result;
}

double SalaatEngine::qiblaDegrees(const AppSettings &settings) const {
    if (!m_getNorthQibla) return -1.0;
    SalaatLocation location{};
    location.degreeLong = settings.longitude;
    location.degreeLat = settings.latitude;
    location.gmtDiff = settings.timezone;
    location.dst = settings.dst;
    location.seaLevel = 0.0;
    location.pressure = 1010.0;
    location.temperature = 10.0;
    double q = m_getNorthQibla(&location);
    if (!(q == q)) return -1.0;  // NaN
    // Engine returns the signed angle expected by Salaat Time: negative values
    // are already clockwise, positive values count down from 360 degrees.
    double clockwise = q <= 0.0 ? -q : 360.0 - q;
    while (clockwise < 0.0) clockwise += 360.0;
    while (clockwise >= 360.0) clockwise -= 360.0;
    return clockwise;
}
