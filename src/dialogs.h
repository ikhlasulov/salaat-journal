#pragma once

#include <string>

#include "engine.h"
#include "journal.h"
#include "settings.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

struct DialogHost {
    HINSTANCE instance = nullptr;
    HWND owner = nullptr;
    AppSettings *settings = nullptr;
    Journal *journal = nullptr;
    SalaatEngine *engine = nullptr;
    std::wstring settingsPath;
};

// All dialogs save their own changes and tick the journal.
bool showSettingsDialog(const DialogHost &host);
bool showQadaDialog(const DialogHost &host);
bool showEditDialog(const DialogHost &host, const std::string &entryId);
bool showInitialQadaDialog(const DialogHost &host);
void showAboutDialog(const DialogHost &host);

// Used by the settings dialog as well.
bool pickCityInteractive(HWND owner, HINSTANCE instance, AppSettings &settings);
