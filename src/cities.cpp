#include "cities.h"

#include "resource.h"
#include "util.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>

namespace {

std::vector<City> g_cities;
bool g_loaded = false;

std::string lowerAscii(const std::string &text) {
    std::string out = text;
    for (char &c : out) {
        unsigned char u = static_cast<unsigned char>(c);
        if (u >= 'A' && u <= 'Z') c = static_cast<char>(u - 'A' + 'a');
    }
    return out;
}

std::string decodeEntities(const std::string &value) {
    if (value.find('&') == std::string::npos) return value;
    std::string out;
    out.reserve(value.size());
    for (size_t i = 0; i < value.size(); ++i) {
        if (value[i] != '&') {
            out.push_back(value[i]);
            continue;
        }
        size_t semi = value.find(';', i + 1);
        if (semi == std::string::npos) {
            out.push_back(value[i]);
            continue;
        }
        std::string entity = value.substr(i + 1, semi - i - 1);
        if (entity == "amp") out.push_back('&');
        else if (entity == "lt") out.push_back('<');
        else if (entity == "gt") out.push_back('>');
        else if (entity == "quot") out.push_back('"');
        else if (entity == "apos") out.push_back('\'');
        else {
            out += value.substr(i, semi - i + 1);
        }
        i = semi;
    }
    return out;
}

std::string attrName(const std::string &text, size_t from, size_t end,
                     size_t &attrEnd) {
    size_t pos = text.find("name=\"", from);
    if (pos == std::string::npos || pos >= end) {
        attrEnd = from;
        return {};
    }
    pos += 6;
    size_t close = text.find('"', pos);
    if (close == std::string::npos || close > end) {
        attrEnd = from;
        return {};
    }
    attrEnd = close + 1;
    return decodeEntities(text.substr(pos, close - pos));
}

std::string tagText(const std::string &block, const char *tag) {
    std::string open = std::string("<") + tag + ">";
    std::string close = std::string("</") + tag + ">";
    size_t a = block.find(open);
    if (a == std::string::npos) return {};
    a += open.size();
    size_t b = block.find(close, a);
    if (b == std::string::npos) return {};
    return trim(block.substr(a, b - a));
}

bool parseNumber(const std::string &text, double &out) {
    if (text.empty()) return false;
    char *end = nullptr;
    double value = std::strtod(text.c_str(), &end);
    if (end == text.c_str()) return false;
    out = value;
    return true;
}

void parseXml(const std::string &xml) {
    g_cities.clear();
    g_cities.reserve(10000);
    size_t pos = 0;
    while (true) {
        size_t countryOpen = xml.find("<country", pos);
        if (countryOpen == std::string::npos) break;
        size_t nameStart = xml.find("name=\"", countryOpen);
        size_t tagEnd = xml.find('>', countryOpen);
        if (nameStart == std::string::npos || tagEnd == std::string::npos
            || nameStart > tagEnd) {
            pos = tagEnd + 1;
            continue;
        }
        size_t attrEnd = 0;
        std::string country = attrName(xml, countryOpen, tagEnd, attrEnd);
        size_t countryClose = xml.find("</country>", tagEnd);
        if (countryClose == std::string::npos) countryClose = xml.size();
        size_t cityPos = tagEnd + 1;
        while (cityPos < countryClose) {
            size_t cityOpen = xml.find("<city", cityPos);
            if (cityOpen == std::string::npos || cityOpen >= countryClose) break;
            size_t cityTagEnd = xml.find('>', cityOpen);
            if (cityTagEnd == std::string::npos || cityTagEnd >= countryClose) {
                break;
            }
            if (cityTagEnd > cityOpen && xml[cityTagEnd - 1] == '/') {
                cityPos = cityTagEnd + 1;
                continue;
            }
            size_t cityClose = xml.find("</city>", cityTagEnd);
            if (cityClose == std::string::npos || cityClose > countryClose) {
                cityClose = countryClose;
            }
            std::string cityName =
                attrName(xml, cityOpen, cityTagEnd, attrEnd);
            std::string block = xml.substr(cityTagEnd + 1,
                                           cityClose - cityTagEnd - 1);
            City city;
            city.country = country;
            city.name = cityName;
            city.state = tagText(block, "state");
            double lat = 0, lon = 0, tz = 0, dst = 0;
            if (!city.name.empty()
                && parseNumber(tagText(block, "latitude"), lat)
                && parseNumber(tagText(block, "longitude"), lon)
                && parseNumber(tagText(block, "timezone"), tz)) {
                // SalaatTime.xml stores degrees * 10000 and hours * 100.
                city.latitude = lat / 10000.0;
                city.longitude = lon / 10000.0;
                city.timezone = tz / 100.0;
                if (parseNumber(tagText(block, "daylight"), dst)) {
                    city.dst = dst != 0.0 ? 1 : 0;
                }
                g_cities.push_back(std::move(city));
            }
            cityPos = cityClose + 7;
        }
        pos = countryClose + 10;
    }
}

bool loadExternal(const std::wstring &path, std::string &out) {
    if (path.empty()) return false;
    DWORD attributes = GetFileAttributesW(path.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES
        || (attributes & FILE_ATTRIBUTE_DIRECTORY)) {
        return false;
    }
    return readFileUtf8(path, out);
}

void loadCities() {
    if (g_loaded) return;
    g_loaded = true;
    std::string xml;
    std::wstring env = getEnvW(L"SALAAT_TIME_XML");
    if (!loadExternal(env, xml)) {
        std::wstring local = exeDirectory() + L"\\SalaatTime.xml";
        if (!loadExternal(local, xml)) {
            HRSRC resource = FindResourceW(nullptr,
                                           MAKEINTRESOURCEW(IDR_CITIES),
                                           RT_RCDATA);
            if (resource) {
                HGLOBAL global = LoadResource(nullptr, resource);
                DWORD size = SizeofResource(nullptr, resource);
                const void *data = global ? LockResource(global) : nullptr;
                if (data && size > 0) {
                    xml.assign(static_cast<const char *>(data), size);
                }
            }
        }
    }
    if (!xml.empty()) parseXml(xml);
}

}  // namespace

std::wstring City::wideLabel() const {
    return wide(label());
}

const std::vector<City> &allCities() {
    loadCities();
    return g_cities;
}

void clearCityCache() {
    g_cities.clear();
    g_loaded = false;
}

void searchCities(const std::string &query, std::vector<const City *> &out) {
    const std::vector<City> &cities = allCities();
    std::vector<std::string> tokens;
    std::string current;
    for (char c : lowerAscii(query)) {
        if (std::isspace(static_cast<unsigned char>(c))) {
            if (!current.empty()) {
                tokens.push_back(current);
                current.clear();
            }
        } else {
            current.push_back(c);
        }
    }
    if (!current.empty()) tokens.push_back(current);

    out.clear();
    out.reserve(cities.size());
    for (const City &city : cities) {
        if (!tokens.empty()) {
            std::string haystack = lowerAscii(
                city.name + " " + city.state + " " + city.country);
            bool match = true;
            for (const std::string &token : tokens) {
                if (haystack.find(token) == std::string::npos) {
                    match = false;
                    break;
                }
            }
            if (!match) continue;
        }
        out.push_back(&city);
    }
}

const City *findCityByLabel(const std::string &label) {
    for (const City &city : allCities()) {
        if (city.label() == label) return &city;
    }
    return nullptr;
}
