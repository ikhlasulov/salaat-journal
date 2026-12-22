#include "engine.h"
#include "journal.h"
#include "localize.h"
#include "mainwindow.h"
#include "resource.h"
#include "settings.h"
#include "util.h"

#include <commctrl.h>
#include <objbase.h>
#include <shellapi.h>

#include <cstdio>
#include <string>

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int showCommand) {
    HANDLE mutex = CreateMutexW(nullptr, FALSE, L"Local\\SalaatJournalSingleInstance");
    if (mutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND existing = nullptr;
        for (int attempt = 0; attempt < 60; ++attempt) {
            existing = FindWindowW(MainWindow::className(), nullptr);
            if (existing) break;
            Sleep(50);
        }
        if (existing) {
            const UINT showMessage = MainWindow::showWindowMessage();
            if (showMessage != 0) {
                PostMessageW(existing, showMessage, 0, 0);
            }
            if (IsIconic(existing)) ShowWindow(existing, SW_RESTORE);
            else ShowWindow(existing, SW_SHOW);
            SetForegroundWindow(existing);
        } else {
            MessageBoxW(nullptr,
                        L"Salaat Journal уже запущен.",
                        L"Salaat Journal", MB_OK | MB_ICONINFORMATION);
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
    // Keep the Run registry entry in sync with the saved setting, including
    // removing stale entries left by older versions or reset configs.
    (void)setAutostartEnabled(settings.autostart);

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
    std::string loadError;
    const JournalLoadResult loadResult = journal.load(&loadError);
    if (loadResult == JournalLoadResult::CorruptOrUnreadable) {
        const std::wstring errorText =
            loadError.empty() ? std::wstring() : wide(loadError);
        const std::wstring question = uiEnglish()
            ? (L"Could not read the journal file:\n" + trackerPath
               + L"\n\n" + errorText
               + L"\n\nThe journal was not modified to protect your data.\n\n"
               L"Yes — create a new journal (the old file will be renamed to "
               L"a backup copy).\n"
               L"No — open the folder containing the file.\n"
               L"Cancel — exit the program.")
            : (L"Не удалось прочитать файл журнала:\n" + trackerPath
               + L"\n\n" + errorText
               + L"\n\nЧтобы не потерять данные, журнал не изменялся.\n\n"
               L"Да — создать новый журнал (старый файл будет переименован "
               L"в резервную копию).\n"
               L"Нет — открыть папку с файлом.\n"
               L"Отмена — выйти из программы.");
        for (;;) {
            const int choice = MessageBoxW(
                nullptr, question.c_str(), L"Salaat Journal",
                MB_YESNOCANCEL | MB_ICONERROR);
            if (choice == IDCANCEL || choice == 0) {
                if (mutex) CloseHandle(mutex);
                if (SUCCEEDED(comResult)) CoUninitialize();
                return 1;
            }
            if (choice == IDNO) {
                std::wstring folder = trackerPath;
                const size_t slash = folder.find_last_of(L"\\/");
                if (slash != std::wstring::npos) folder.resize(slash);
                ShellExecuteW(nullptr, L"open", folder.c_str(), nullptr,
                              nullptr, SW_SHOWNORMAL);
                continue;
            }
            const std::wstring confirmText = tr(
                L"Создать новый журнал? Текущий файл будет переименован в "
                L"tracker.corrupt-…json и сохранён.",
                L"Create a new journal? The current file will be renamed to "
                L"tracker.corrupt-…json and preserved.");
            if (MessageBoxW(nullptr, confirmText.c_str(), L"Salaat Journal",
                            MB_YESNO | MB_ICONWARNING) != IDYES) {
                continue;
            }
            SYSTEMTIME st{};
            GetLocalTime(&st);
            wchar_t suffix[64];
            std::swprintf(suffix, std::size(suffix),
                          L".corrupt-%04d%02d%02d-%02d%02d%02d.json",
                          st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute,
                          st.wSecond);
            std::wstring renamed = trackerPath;
            const size_t dot = renamed.rfind(L'.');
            const size_t sep = renamed.find_last_of(L"\\/");
            if (dot != std::wstring::npos
                && (sep == std::wstring::npos || dot > sep)) {
                renamed = renamed.substr(0, dot) + suffix;
            } else {
                renamed += suffix;
            }
            if (!MoveFileW(trackerPath.c_str(), renamed.c_str())) {
                const std::wstring moveError = tr(
                    L"Не удалось переименовать файл журнала: ",
                    L"Could not rename the journal file: ")
                    + systemErrorText(GetLastError());
                MessageBoxW(nullptr, moveError.c_str(), L"Salaat Journal",
                            MB_OK | MB_ICONERROR);
                if (mutex) CloseHandle(mutex);
                if (SUCCEEDED(comResult)) CoUninitialize();
                return 1;
            }
            break;
        }
    } else if (loadResult == JournalLoadResult::NotFound) {
        // Normal first launch.
    }
    if (!journal.tick() && !journal.lastError().empty()) {
        MessageBoxW(nullptr, journal.lastError().c_str(), L"Salaat Journal",
                    MB_OK | MB_ICONERROR);
    }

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
