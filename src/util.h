#pragma once

#include <cstdint>
#include <string>
#include <vector>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

struct CivilDate {
    int year = 1970;
    int month = 1;
    int day = 1;
};

struct CivilTime {
    int hour = 0;
    int minute = 0;
    int second = 0;
};

std::string utf8(const std::wstring &text);
std::wstring wide(const std::string &text);

std::wstring exePath();
std::wstring exeDirectory();
std::wstring dataDirectory();
bool ensureDirectory(const std::wstring &path);
std::wstring getEnvW(const wchar_t *name);

bool readFileUtf8(const std::wstring &path, std::string &out);
bool writeFileAtomicUtf8(const std::wstring &path, const std::string &data);

int64_t daysFromCivil(int year, unsigned month, unsigned day);
CivilDate civilFromDays(int64_t z);
CivilDate addDays(CivilDate date, int delta);
CivilDate todayCivil(int64_t epoch, double localOffsetHours);
bool validCivilDate(const CivilDate &date);
int compareDates(const CivilDate &a, const CivilDate &b);
std::string isoDate(const CivilDate &date);
bool parseIsoDate(const std::string &text, CivilDate &date);
int64_t epochFromCivil(const CivilDate &date, int hour, int minute, int second,
                       double localOffsetHours);
int64_t epochFromLocalCivil(const CivilDate &date, const CivilTime &time,
                            double localOffsetHours);
CivilDate civilFromEpochLocal(int64_t epoch, double localOffsetHours);
CivilTime timeFromEpochLocal(int64_t epoch, double localOffsetHours);
std::string isoLocalDateTime(int64_t epoch, double localOffsetHours);
std::wstring formatTimeHM(int64_t epoch, double localOffsetHours);
std::wstring formatDateTimeLocal(int64_t epoch, double localOffsetHours);

std::string prayerKey(int index);
int prayerIndex(const std::string &key);
std::wstring prayerNameRu(int index);
std::wstring prayerName(int index);
std::wstring statusLabelRu(const std::string &status);
std::wstring statusLabel(const std::string &status);
const char *statusKeyConfirmed();
const char *statusKeyPending();
const char *statusKeySkipped();
const char *statusKeyMissed();
const char *statusKeyAuto();
const char *statusKeyMadeUp();

std::string newId();
std::string trim(const std::string &value);
