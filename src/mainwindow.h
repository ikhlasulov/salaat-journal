#pragma once

#include <map>
#include <string>
#include <vector>

#include "engine.h"
#include "journal.h"
#include "settings.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shellapi.h>
#include <commctrl.h>

// Main window built exclusively from standard Windows controls. See
// IMPORTANT.md: no owner-drawn controls, custom colours or custom icons.
class MainWindow {
public:
    MainWindow(HINSTANCE instance, AppSettings *settings, Journal *journal,
               SalaatEngine *engine, std::wstring settingsPath);
    ~MainWindow();

    static const wchar_t *className();
    static UINT showWindowMessage();
    bool create(int showCommand);
    HWND hwnd() const { return m_hwnd; }
    void refresh(bool force = false);

private:
    struct ReminderBeat {
        int beats = 0;
        int64_t next = 0;
    };

    static LRESULT CALLBACK windowProc(HWND hwnd, UINT message, WPARAM wParam,
                                       LPARAM lParam);

    bool onCreate();
    void onDestroy();
    void onSize(int width, int height);
    LRESULT handleMessage(UINT message, WPARAM wParam, LPARAM lParam);
    LRESULT handleNotify(LPARAM lParam);

    void createControls();
    void applyFonts();
    void applyLocalization();
    HMENU buildMenu() const;
    void configureActionBar();
    void layout();
    HWND buttonForCommand(int id) const;
    void layoutToday(const RECT &inner);
    void layoutHistory(const RECT &inner);
    void layoutSummary(const RECT &inner);
    void updateColumnWidths();

    void showTab(int index, bool focusTab = false);
    void updateTabVisibility();
    void refreshWindowTitle();

    void updateButtons();
    void updateStatusBar();
    void updateTodayHeader();
    void updateSummary(bool force);
    void updateTrayTooltip();
    void checkReminders();
    void checkQadaReminder();
    void showTrayMenu();
    void showWindow();
    void executeCommand(int id);

    void confirmSelected();
    void skipSelected();
    void makeUpSelected();
    void confirmCurrentPending();
    void skipCurrentPending();
    bool findCurrentPending(JournalEntry &out, bool skippable) const;
    void deleteSelected();
    void pruneHistory();
    void exportCsv();
    void pickCity();
    void openDataFolder();
    void showSettingsDialog();
    void showQadaDialog();
    void showEditDialog();
    void showInitialQadaDialog();
    void saveWindowState();
    bool saveSettingsWithFeedback();
    void reportJournalError();
    void notifyBalloon(const std::wstring &title, const std::wstring &text);
    int selectedRow() const;
    const JournalEntry *selectedEntry() const;
    std::string statusFilterKey() const;
    int periodFilterDays() const;

    struct TodayInfo;
    TodayInfo computeTodayInfo() const;

    int sx(int px) const;
    void updateMinTrackSize();

    HINSTANCE m_instance = nullptr;
    AppSettings *m_settings = nullptr;
    Journal *m_journal = nullptr;
    SalaatEngine *m_engine = nullptr;
    std::wstring m_settingsPath;

    HWND m_hwnd = nullptr;
    HMENU m_menu = nullptr;
    HWND m_btnConfirm = nullptr;
    HWND m_btnSkip = nullptr;
    HWND m_btnEdit = nullptr;
    HWND m_btnQada = nullptr;
    HWND m_btnDelete = nullptr;
    HWND m_btnSettings = nullptr;
    HWND m_btnExport = nullptr;
    HWND m_toolbarSeparator = nullptr;
    HWND m_toolbarDivider = nullptr;
    HWND m_tab = nullptr;
    HWND m_pagePanel = nullptr;
    HWND m_status = nullptr;

    // Today page.
    HWND m_todayPrimary = nullptr;
    HWND m_todaySecondary = nullptr;
    HWND m_todayDate = nullptr;
    HWND m_todayHijri = nullptr;
    HWND m_todayLocation = nullptr;
    HWND m_todayProgress = nullptr;
    HWND m_todaySeparator = nullptr;
    HWND m_listToday = nullptr;

    // History page.
    HWND m_histSearchLabel = nullptr;
    HWND m_histStatusLabel = nullptr;
    HWND m_histPeriodLabel = nullptr;
    HWND m_histSearch = nullptr;
    HWND m_histStatus = nullptr;
    HWND m_histPeriod = nullptr;
    HWND m_histCount = nullptr;
    HWND m_listHistory = nullptr;

    // Summary page.
    HWND m_summaryStatsGroup = nullptr;
    HWND m_summaryStats = nullptr;
    HWND m_summaryDebtGroup = nullptr;
    HWND m_summaryDebt = nullptr;
    HWND m_summaryTodayGroup = nullptr;
    HWND m_summaryToday = nullptr;

    HFONT m_font = nullptr;

    int m_dpi = 96;
    int m_tabIndex = 0;
    int m_minTrackWidth = 760;
    int m_minTrackHeight = 460;
    int m_toolbarHeight = 34;
    int m_toolbarNaturalWidth = 0;
    int m_buttonHeight = 24;
    int m_toolbarSeparatorX = 0;
    std::vector<int> m_buttonX;
    std::vector<int> m_buttonWidths;
    bool m_refreshing = false;
    bool m_hiddenToTray = false;
    std::string m_selectedId;
    std::string m_signature;
    std::string m_summarySignature;
    std::vector<JournalEntry> m_rows;

    NOTIFYICONDATAW m_nid{};
    HICON m_trayIcon = nullptr;
    bool m_trayAdded = false;
    bool m_startupReminderChecked = false;
    bool m_exiting = false;
    int64_t m_lastMinute = -1;
    int64_t m_lastReminderCheck = 0;
    std::wstring m_lastReportedJournalError;
    std::wstring m_lastTrayTip;
    std::wstring m_tooltipText;
    std::map<std::string, ReminderBeat> m_reminderBeats;
};
