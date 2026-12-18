#pragma once

#include <string>

#include "util.h"

// Russian long date: "Суббота, 19 декабря 2026".
std::wstring formatLongDateRu(const CivilDate &date);
// Tabular Hijri date from ITL: "7 Раджаб 1448 г. х.".
std::wstring formatHijriRu(const CivilDate &date);
// Short date: "19.12.2026".
std::wstring formatDateRu(const CivilDate &date);
// Localized variants selected by the current UI language.
std::wstring formatLongDate(const CivilDate &date);
std::wstring formatHijri(const CivilDate &date);
