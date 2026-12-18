#include "hijri_ru.h"

#include "localize.h"

#include <cstdlib>
#include <cstring>
#include <cwchar>

extern "C" {
#include "hijri.h"
}

namespace {

const wchar_t *const kWeekdaysRu[7] = {
    L"Понедельник", L"Вторник", L"Среда", L"Четверг",
    L"Пятница", L"Суббота", L"Воскресенье",
};

const wchar_t *const kMonthsGenitiveRu[12] = {
    L"января", L"февраля", L"марта", L"апреля", L"мая", L"июня",
    L"июля", L"августа", L"сентября", L"октября", L"ноября", L"декабря",
};

const wchar_t *const kHijriMonthsRu[12] = {
    L"Мухаррам", L"Сафар", L"Раби аль-авваль", L"Раби ас-сани",
    L"Джумада аль-уля", L"Джумада ас-сания", L"Раджаб", L"Шаабан",
    L"Рамадан", L"Шавваль", L"Зуль-каада", L"Зуль-хиджа",
};

const wchar_t *const kWeekdaysEn[7] = {
    L"Monday", L"Tuesday", L"Wednesday", L"Thursday",
    L"Friday", L"Saturday", L"Sunday",
};

const wchar_t *const kMonthsEn[12] = {
    L"January", L"February", L"March", L"April", L"May", L"June",
    L"July", L"August", L"September", L"October", L"November", L"December",
};

const wchar_t *const kHijriMonthsEn[12] = {
    L"Muharram", L"Safar", L"Rabi al-Awwal", L"Rabi al-Thani",
    L"Jumada al-Ula", L"Jumada al-Akhirah", L"Rajab", L"Sha'ban",
    L"Ramadan", L"Shawwal", L"Dhu al-Qa'dah", L"Dhu al-Hijjah",
};

bool hijriDate(const CivilDate &date, sDate &hijri) {
    if (!validCivilDate(date)) return false;
    hijri = {};
    const int result = h_date(&hijri, date.day, date.month, date.year);
    // h_date allocates the event pointer array even when there are no events.
    std::free(hijri.event);
    hijri.event = nullptr;
    return result == 0 && hijri.month >= 1 && hijri.month <= 12
        && hijri.day >= 1 && hijri.day <= 30;
}

}  // namespace

std::wstring formatDateRu(const CivilDate &date) {
    wchar_t buffer[32];
    std::swprintf(buffer, std::size(buffer), L"%02d.%02d.%04d", date.day,
                  date.month, date.year);
    return buffer;
}

std::wstring formatLongDateRu(const CivilDate &date) {
    if (!validCivilDate(date)) return L"";
    int64_t z = daysFromCivil(date.year, static_cast<unsigned>(date.month),
                              static_cast<unsigned>(date.day));
    int weekday = static_cast<int>(((z + 3) % 7 + 7) % 7);
    std::wstring out = kWeekdaysRu[weekday];
    out += L", ";
    out += std::to_wstring(date.day);
    out += L" ";
    out += kMonthsGenitiveRu[date.month - 1];
    out += L" ";
    out += std::to_wstring(date.year);
    return out;
}

std::wstring formatHijriRu(const CivilDate &date) {
    sDate hijri{};
    if (!hijriDate(date, hijri)) return L"";
    std::wstring out = std::to_wstring(hijri.day);
    out += L" ";
    out += kHijriMonthsRu[hijri.month - 1];
    out += L" ";
    out += std::to_wstring(hijri.year);
    out += hijri.units && std::strcmp(hijri.units, "B.H") == 0
        ? L" г. до х."
        : L" г. х.";
    return out;
}

std::wstring formatLongDate(const CivilDate &date) {
    if (uiEnglish()) {
        if (!validCivilDate(date)) return L"";
        int64_t z = daysFromCivil(date.year,
                                  static_cast<unsigned>(date.month),
                                  static_cast<unsigned>(date.day));
        int weekday = static_cast<int>(((z + 3) % 7 + 7) % 7);
        std::wstring out = kWeekdaysEn[weekday];
        out += L", ";
        out += std::to_wstring(date.day);
        out += L" ";
        out += kMonthsEn[date.month - 1];
        out += L" ";
        out += std::to_wstring(date.year);
        return out;
    }
    return formatLongDateRu(date);
}

std::wstring formatHijri(const CivilDate &date) {
    if (uiEnglish()) {
        sDate hijri{};
        if (!hijriDate(date, hijri)) return L"";
        std::wstring out = std::to_wstring(hijri.day);
        out += L" ";
        out += kHijriMonthsEn[hijri.month - 1];
        out += L" ";
        out += std::to_wstring(hijri.year);
        out += hijri.units && std::strcmp(hijri.units, "B.H") == 0
            ? L" BH"
            : L" AH";
        return out;
    }
    return formatHijriRu(date);
}
