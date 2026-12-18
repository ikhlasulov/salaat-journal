#include "util.h"

#include "localize.h"

#include <shlobj.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <iterator>
#include <random>

std::string utf8(const std::wstring &text) {
    if (text.empty()) return {};
    int size = WideCharToMultiByte(CP_UTF8, 0, text.data(),
                                   static_cast<int>(text.size()), nullptr, 0,
                                   nullptr, nullptr);
    if (size <= 0) return {};
    std::string out(static_cast<size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(),
                        static_cast<int>(text.size()), out.data(), size,
                        nullptr, nullptr);
    return out;
}

std::wstring wide(const std::string &text) {
    if (text.empty()) return {};
    int size = MultiByteToWideChar(CP_UTF8, 0, text.data(),
                                    static_cast<int>(text.size()), nullptr, 0);
    if (size <= 0) return {};
    std::wstring out(static_cast<size_t>(size), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(),
                        static_cast<int>(text.size()), out.data(), size);
    return out;
}

std::wstring exePath() {
    wchar_t buffer[MAX_PATH * 4];
    DWORD size = GetModuleFileNameW(nullptr, buffer,
                                    static_cast<DWORD>(std::size(buffer)));
    if (size == 0 || size >= std::size(buffer)) return {};
    return std::wstring(buffer, size);
}

std::wstring exeDirectory() {
    std::wstring path = exePath();
    size_t slash = path.find_last_of(L"\\/");
    if (slash == std::wstring::npos) return L".";
    return path.substr(0, slash);
}

std::wstring getEnvW(const wchar_t *name) {
    DWORD needed = GetEnvironmentVariableW(name, nullptr, 0);
    if (needed == 0) return {};
    std::wstring out(needed, L'\0');
    DWORD written = GetEnvironmentVariableW(name, out.data(), needed);
    if (written == 0) return {};
    out.resize(written);
    return out;
}

bool ensureDirectory(const std::wstring &path) {
    if (path.empty()) return false;
    DWORD attributes = GetFileAttributesW(path.c_str());
    if (attributes != INVALID_FILE_ATTRIBUTES
        && (attributes & FILE_ATTRIBUTE_DIRECTORY)) {
        return true;
    }
    for (size_t pos = 0; pos <= path.size();) {
        size_t next = path.find_first_of(L"\\/", pos);
        std::wstring prefix = next == std::wstring::npos
            ? path : path.substr(0, next);
        if (prefix.size() == 2 && prefix[1] == L':') {
            // Drive root ("C:") cannot be created.
        } else if (!prefix.empty()) {
            CreateDirectoryW(prefix.c_str(), nullptr);
        }
        if (next == std::wstring::npos) break;
        pos = next + 1;
    }
    attributes = GetFileAttributesW(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES
        && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

std::wstring dataDirectory() {
    std::wstring overridePath = getEnvW(L"SALAAT_JOURNAL_DATA_DIR");
    if (!overridePath.empty()) {
        wchar_t full[MAX_PATH * 4];
        DWORD n = GetFullPathNameW(overridePath.c_str(),
                                   static_cast<DWORD>(std::size(full)), full,
                                   nullptr);
        if (n > 0 && n < std::size(full)) {
            overridePath.assign(full, n);
        }
        ensureDirectory(overridePath);
        return overridePath;
    }
    std::wstring appData = getEnvW(L"APPDATA");
    if (appData.empty()) {
        wchar_t buffer[MAX_PATH * 4];
        if (SUCCEEDED(SHGetFolderPathW(nullptr, 0x001a /*CSIDL_APPDATA*/,
                                       nullptr, 0, buffer))) {
            appData = buffer;
        }
    }
    if (appData.empty()) {
        appData = exeDirectory();
    }
    std::wstring path = appData + L"\\SalaatJournal";
    ensureDirectory(path);
    return path;
}

bool readFileUtf8(const std::wstring &path, std::string &out) {
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ,
                              FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(file, &size) || size.QuadPart < 0
        || size.QuadPart > 64 * 1024 * 1024) {
        CloseHandle(file);
        return false;
    }
    out.resize(static_cast<size_t>(size.QuadPart));
    DWORD read = 0;
    bool ok = true;
    if (!out.empty()) {
        ok = ReadFile(file, out.data(), static_cast<DWORD>(out.size()), &read,
                      nullptr) != 0 && read == out.size();
    }
    CloseHandle(file);
    if (!ok) out.clear();
    return ok;
}

bool writeFileAtomicUtf8(const std::wstring &path, const std::string &data) {
    size_t slash = path.find_last_of(L"\\/");
    if (slash != std::wstring::npos) {
        ensureDirectory(path.substr(0, slash));
    }
    std::wstring temp = path + L".tmp";
    HANDLE file = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr,
                              CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    bool ok = true;
    if (!data.empty()) {
        ok = WriteFile(file, data.data(), static_cast<DWORD>(data.size()),
                       &written, nullptr) != 0
            && written == data.size();
    }
    if (ok) ok = FlushFileBuffers(file) != 0;
    CloseHandle(file);
    if (!ok) {
        DeleteFileW(temp.c_str());
        return false;
    }
    if (!MoveFileExW(temp.c_str(), path.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(temp.c_str());
        return false;
    }
    return true;
}

int64_t daysFromCivil(int y, unsigned m, unsigned d) {
    y -= m <= 2;
    const int64_t era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = static_cast<unsigned>(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + static_cast<int64_t>(doe) - 719468;
}

CivilDate civilFromDays(int64_t z) {
    z += 719468;
    const int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    const unsigned doe = static_cast<unsigned>(z - era * 146097);
    const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const int64_t y = static_cast<int64_t>(yoe) + era * 400;
    const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const unsigned mp = (5 * doy + 2) / 153;
    const unsigned d = doy - (153 * mp + 2) / 5 + 1;
    const unsigned m = mp + (mp < 10 ? 3 : -9);
    CivilDate out;
    out.year = static_cast<int>(y + (m <= 2));
    out.month = static_cast<int>(m);
    out.day = static_cast<int>(d);
    return out;
}

CivilDate addDays(CivilDate date, int delta) {
    int64_t z = daysFromCivil(date.year, static_cast<unsigned>(date.month),
                              static_cast<unsigned>(date.day));
    return civilFromDays(z + delta);
}

bool validCivilDate(const CivilDate &date) {
    if (date.year < 1900 || date.year > 2200 || date.month < 1
        || date.month > 12 || date.day < 1 || date.day > 31) {
        return false;
    }
    CivilDate round = civilFromDays(daysFromCivil(
        date.year, static_cast<unsigned>(date.month),
        static_cast<unsigned>(date.day)));
    return round.year == date.year && round.month == date.month
        && round.day == date.day;
}

int compareDates(const CivilDate &a, const CivilDate &b) {
    int64_t za = daysFromCivil(a.year, static_cast<unsigned>(a.month),
                               static_cast<unsigned>(a.day));
    int64_t zb = daysFromCivil(b.year, static_cast<unsigned>(b.month),
                               static_cast<unsigned>(b.day));
    return za < zb ? -1 : (za > zb ? 1 : 0);
}

CivilDate todayCivil(int64_t epoch, double localOffsetHours) {
    return civilFromEpochLocal(epoch, localOffsetHours);
}

std::string isoDate(const CivilDate &date) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%04d-%02d-%02d", date.year,
                  date.month, date.day);
    return buffer;
}

bool parseIsoDate(const std::string &text, CivilDate &date) {
    int y = 0, m = 0, d = 0;
    if (std::sscanf(text.c_str(), "%4d-%2d-%2d", &y, &m, &d) != 3) {
        return false;
    }
    CivilDate parsed{y, m, d};
    if (!validCivilDate(parsed)) return false;
    date = parsed;
    return true;
}

int64_t epochFromCivil(const CivilDate &date, int hour, int minute, int second,
                       double localOffsetHours) {
    int64_t days = daysFromCivil(date.year, static_cast<unsigned>(date.month),
                                 static_cast<unsigned>(date.day));
    int64_t localSeconds = days * 86400 + static_cast<int64_t>(hour) * 3600
        + static_cast<int64_t>(minute) * 60 + second;
    int64_t offset = static_cast<int64_t>(
        localOffsetHours >= 0 ? localOffsetHours * 3600.0 + 0.5
                              : localOffsetHours * 3600.0 - 0.5);
    return localSeconds - offset;
}

int64_t epochFromLocalCivil(const CivilDate &date, const CivilTime &time,
                            double localOffsetHours) {
    return epochFromCivil(date, time.hour, time.minute, time.second,
                          localOffsetHours);
}

CivilDate civilFromEpochLocal(int64_t epoch, double localOffsetHours) {
    int64_t offset = static_cast<int64_t>(
        localOffsetHours >= 0 ? localOffsetHours * 3600.0 + 0.5
                              : localOffsetHours * 3600.0 - 0.5);
    int64_t local = epoch + offset;
    int64_t days = local >= 0 ? local / 86400 : (local - 86399) / 86400;
    return civilFromDays(days);
}

CivilTime timeFromEpochLocal(int64_t epoch, double localOffsetHours) {
    int64_t offset = static_cast<int64_t>(
        localOffsetHours >= 0 ? localOffsetHours * 3600.0 + 0.5
                              : localOffsetHours * 3600.0 - 0.5);
    int64_t local = epoch + offset;
    int64_t seconds = local % 86400;
    if (seconds < 0) seconds += 86400;
    CivilTime out;
    out.hour = static_cast<int>(seconds / 3600);
    out.minute = static_cast<int>((seconds % 3600) / 60);
    out.second = static_cast<int>(seconds % 60);
    return out;
}

std::string isoLocalDateTime(int64_t epoch, double localOffsetHours) {
    CivilDate date = civilFromEpochLocal(epoch, localOffsetHours);
    CivilTime time = timeFromEpochLocal(epoch, localOffsetHours);
    char buffer[40];
    std::snprintf(buffer, sizeof(buffer), "%04d-%02d-%02dT%02d:%02d:%02d",
                  date.year, date.month, date.day, time.hour, time.minute,
                  time.second);
    return buffer;
}

std::wstring formatTimeHM(int64_t epoch, double localOffsetHours) {
    CivilTime time = timeFromEpochLocal(epoch, localOffsetHours);
    wchar_t buffer[16];
    std::swprintf(buffer, std::size(buffer), L"%02d:%02d", time.hour,
                  time.minute);
    return buffer;
}

std::wstring formatDateTimeLocal(int64_t epoch, double localOffsetHours) {
    CivilDate date = civilFromEpochLocal(epoch, localOffsetHours);
    CivilTime time = timeFromEpochLocal(epoch, localOffsetHours);
    wchar_t buffer[48];
    std::swprintf(buffer, std::size(buffer), L"%04d-%02d-%02d %02d:%02d",
                  date.year, date.month, date.day, time.hour, time.minute);
    return buffer;
}

static const char *const kPrayerKeys[6] = {
    "fajr", "dhuhr", "asr", "maghrib", "isha", "witr",
};

std::string prayerKey(int index) {
    if (index < 0 || index >= 6) return {};
    return kPrayerKeys[index];
}

int prayerIndex(const std::string &key) {
    for (int i = 0; i < 6; ++i) {
        if (key == kPrayerKeys[i]) return i;
    }
    return -1;
}

std::wstring prayerNameRu(int index) {
    switch (index) {
    case 0: return L"Фаджр";
    case 1: return L"Зухр";
    case 2: return L"Аср";
    case 3: return L"Магриб";
    case 4: return L"Иша";
    case 5: return L"Витр";
    default: return L"";
    }
}

std::wstring prayerName(int index) {
    if (!uiEnglish()) return prayerNameRu(index);
    switch (index) {
    case 0: return L"Fajr";
    case 1: return L"Dhuhr";
    case 2: return L"Asr";
    case 3: return L"Maghrib";
    case 4: return L"Isha";
    case 5: return L"Witr";
    default: return L"";
    }
}

std::wstring statusLabelRu(const std::string &status) {
    if (status == "confirmed") return L"Подтверждено";
    if (status == "auto") return L"Авто-подтверждено";
    if (status == "skipped") return L"Пропущено";
    if (status == "missed") return L"Просрочено";
    if (status == "made-up") return L"Восполнено";
    return L"Ожидает";
}

std::wstring statusLabel(const std::string &status) {
    if (!uiEnglish()) return statusLabelRu(status);
    if (status == "confirmed") return L"Confirmed";
    if (status == "auto") return L"Auto-confirmed";
    if (status == "skipped") return L"Skipped";
    if (status == "missed") return L"Missed";
    if (status == "made-up") return L"Made up";
    return L"Pending";
}

const char *statusKeyConfirmed() { return "confirmed"; }
const char *statusKeyPending() { return "pending"; }
const char *statusKeySkipped() { return "skipped"; }
const char *statusKeyMissed() { return "missed"; }
const char *statusKeyAuto() { return "auto"; }
const char *statusKeyMadeUp() { return "made-up"; }

std::string newId() {
    static std::mt19937_64 generator([] {
        LARGE_INTEGER counter{};
        QueryPerformanceCounter(&counter);
        return static_cast<uint64_t>(counter.QuadPart)
            ^ (static_cast<uint64_t>(GetCurrentProcessId()) << 32)
            ^ static_cast<uint64_t>(GetTickCount())
            ^ static_cast<uint64_t>(std::random_device{}());
    }());
    std::uniform_int_distribution<uint32_t> dist(0, 0xffffffffu);
    char buffer[40];
    std::snprintf(buffer, sizeof(buffer), "%08x-%04x-%04x-%04x-%08x%04x",
                  dist(generator), dist(generator) & 0xffff,
                  (dist(generator) & 0x0fff) | 0x4000,
                  (dist(generator) & 0x3fff) | 0x8000, dist(generator),
                  dist(generator) & 0xffff);
    return buffer;
}

std::string trim(const std::string &value) {
    size_t begin = value.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos) return {};
    size_t end = value.find_last_not_of(" \t\r\n");
    return value.substr(begin, end - begin + 1);
}
