#include "engine.h"
#include "journal.h"
#include "localize.h"
#include "mainwindow.h"
#include "resource.h"
#include "settings.h"
#include "util.h"

#include <commctrl.h>
#include <objbase.h>

#include <string>

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int showCommand) {
    HANDLE mutex = CreateMutexW(nullptr, FALSE, L"Local\\SalaatJournalSingleInstance");
    if (mutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND existing = FindWindowW(MainWindow::className(), nullptr);
        if (existing) {
            const UINT showMessage = MainWindow::showWindowMessage();
            if (showMessage != 0) {
                PostMessageW(existing, showMessage, 0, 0);
            }
            if (IsIconic(existing)) ShowWindow(existing, SW_RESTORE);
            else ShowWindow(existing, SW_SHOW);
            SetForegroundWindow(existing);
        }
        CloseHandle(mutex);
        return 0;
    }

    HRESULT comResult = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    INITCOMMONCONTROLSEX controls{};
    controls.dwSize = sizeof(controls);
    controls.dwICC = ICC_LISTVIEW_CLASSES | ICC_TAB_CLASSES | ICC_BAR_CLASSES
        | ICC_DATE_CLASSES | ICC_STANDARD_CLASSES | ICC_WIN95_CLASSES;
    InitCommonControlsEx(&controls);

    const std::wstring dataDir = dataDirectory();
    const std::wstring settingsPath = dataDir + L"\\settings.json";
    const std::wstring trackerPath = dataDir + L"\\tracker.json";

    AppSettings settings;
    settings.load(settingsPath);
    setUiLanguage(settings.language);

    SalaatEngine engine;
    std::wstring engineError;
    const std::wstring dllPath = SalaatEngine::findDllPath();
    if (!engine.load(dllPath, &engineError)) {
        (void)engineError;
        const std::wstring message = tr(
            L"Salaat Journal не смог загрузить компонент расчёта времени "
            L"молитв.\n\nПереустановите программу или обратитесь к автору.",
            L"Salaat Journal could not load the prayer-time calculation "
            L"component.\n\nReinstall the program or contact the author.");
        MessageBoxW(nullptr, message.c_str(), L"Salaat Journal",
                    MB_OK | MB_ICONWARNING);
    }

    Journal journal(&settings, &engine);
    journal.setStoragePath(trackerPath);
    // First launch or unreadable journal: load() returns false, tick() starts
    // an empty in-memory state and creates today's entries.
    journal.load();
    journal.tick();

    MainWindow window(instance, &settings, &journal, &engine, settingsPath);
    if (!window.create(showCommand)) {
        if (mutex) CloseHandle(mutex);
        if (SUCCEEDED(comResult)) CoUninitialize();
        return 1;
    }

    HACCEL accelerators =
        LoadAcceleratorsW(instance, MAKEINTRESOURCEW(IDR_ACCEL));

    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        if (accelerators
            && TranslateAcceleratorW(window.hwnd(), accelerators, &message)) {
            continue;
        }
        if (!IsDialogMessageW(window.hwnd(), &message)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }
    if (accelerators) DestroyAcceleratorTable(accelerators);

    if (mutex) CloseHandle(mutex);
    if (SUCCEEDED(comResult)) CoUninitialize();
    return static_cast<int>(message.wParam);
}
