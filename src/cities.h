#pragma once

#include <cstddef>
#include <string>
#include <vector>

struct City {
    std::string country;
    std::string name;
    std::string state;
    double latitude = 0.0;
    double longitude = 0.0;
    double timezone = 0.0;
    int dst = 0;

    std::string label() const { return name + ", " + country; }
    std::wstring wideLabel() const;
};

// Loads the Salaat Time city database (SalaatTime.xml). The default copy is
// embedded as an RCDATA resource; SALAAT_TIME_XML or SalaatTime.xml next to
// the executable can override it. Results are cached.
const std::vector<City> &allCities();
void clearCityCache();

// Case-insensitive search over city, state and country (all words must match).
void searchCities(const std::string &query, std::vector<const City *> &out);
const City *findCityByLabel(const std::string &label);
