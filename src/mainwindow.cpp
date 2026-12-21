#include "mainwindow.h"

#include "dialogs.h"
#include "hijri_ru.h"
#include "localize.h"
#include "resource.h"
#include "util.h"

#include <commctrl.h>
#include <commdlg.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <string>
#include <vector>

namespace {

constexpr UINT WM_TRAY_CALLBACK = WM_APP + 1;
constexpr UINT_PTR TIMER_ID = 1;
constexpr UINT TRAY_ICON_ID = 1;

#ifndef EM_SETCUEBANNER
#define EM_SETCUEBANNER 0x1501
#endif

struct ToolDef {
    int id;
    const wchar_t *textRu;
    const wchar_t *textEn;
    const wchar_t *tipRu;
    const wchar_t *tipEn;
};

const ToolDef kToolDefs[] = {
    {IDC_BTN_CONFIRM, L"Подтвердить", L"Confirm",
     L"Подтвердить выбранную молитву", L"Confirm the selected prayer"},
    {IDC_BTN_SKIP, L"Пропустить", L"Skip",
     L"Отметить выбранную молитву пропущенной",
     L"Mark the selected prayer as skipped"},
    {IDC_BTN_EDIT, L"Изменить", L"Edit",
     L"Изменить выбранную запись (F2)", L"Edit the selected entry (F2)"},
    {IDC_BTN_QADA, L"Восполнить", L"Make up",
     L"Отметить выбранный пропущенный намаз восполненным (Ctrl+Q)",
     L"Mark the selected missed prayer as made up (Ctrl+Q)"},
    {IDC_BTN_DELETE, L"Удалить", L"Delete",
     L"Удалить выбранную запись (Del)", L"Delete the selected entry (Del)"},
    {IDC_BTN_SETTINGS, L"Параметры", L"Settings",
     L"Параметры журнала и расчёта", L"Journal and calculation settings"},
    {IDC_BTN_EXPORT, L"Экспорт", L"Export",
     L"Экспортировать журнал в CSV (Ctrl+E)",
     L"Export the journal to CSV (Ctrl+E)"},
};

std::wstring toolText(const ToolDef &def) {
    return tr(def.textRu, def.textEn);
}

std::wstring toolTip(const ToolDef &def) {
    return tr(def.tipRu, def.tipEn);
}

const int kToolCount = static_cast<int>(sizeof(kToolDefs) / sizeof(kToolDefs[0]));

const char *const kHistoryStatuses[] = {
    "pending", "confirmed", "auto", "skipped", "missed", "made-up",
};

std::wstring windowText(HWND control) {
    if (!control) return {};
    int length = GetWindowTextLengthW(control);
    if (length <= 0) return {};
    std::wstring text(static_cast<size_t>(length) + 1, L'\0');
    GetWindowTextW(control, text.data(), length + 1);
    text.resize(static_cast<size_t>(length));
    return text;
}

void setControlText(HWND control, const std::wstring &text) {
    if (!control) return;
    if (windowText(control) == text) return;
    SetWindowTextW(control, text.c_str());
}

std::wstring prettyConfirmed(const std::string &iso) {
    if (iso.empty()) return L"—";
    std::wstring text = wide(iso);
    if (text.size() > 10 && text[10] == L'T') text[10] = L' ';
    if (text.size() > 16) text.resize(16);
    return text;
}

std::wstring prettyDate(const std::string &iso) {
    if (iso.size() >= 10) {
        return wide(iso.substr(8, 2) + "." + iso.substr(5, 2) + "."
                    + iso.substr(0, 4));
    }
    return wide(iso);
}

bool scheduledHm(const std::string &iso, std::wstring &out) {
    if (iso.size() < 16 || iso[10] != 'T') return false;
    for (size_t i = 0; i < 16; ++i) {
        if (i == 10) continue;
        if (i == 13) continue;
        if (iso[i] < '0' || iso[i] > '9') return false;
    }
    out = wide(iso.substr(11, 5));
    return true;
}

std::wstring statusForDisplay(const JournalEntry &entry) {
    if (entry.qada) return tr(L"Восполнено (када)", L"Made up (qada)");
    return statusLabel(entry.status);
}

std::wstring formatCountdown(int64_t seconds) {
    if (seconds < 0) seconds = 0;
    const int64_t hours = seconds / 3600;
    const int64_t minutes = (seconds % 3600) / 60;
    const int64_t secs = seconds % 60;
    wchar_t buffer[64];
    if (hours > 0) {
        std::swprintf(buffer, std::size(buffer), L"%lld:%02lld:%02lld",
                      static_cast<long long>(hours),
                      static_cast<long long>(minutes),
                      static_cast<long long>(secs));
    } else {
        std::swprintf(buffer, std::size(buffer), L"%02lld:%02lld",
                      static_cast<long long>(minutes),
                      static_cast<long long>(secs));
    }
    return buffer;
}

bool parseIsoToCivil(const std::string &iso, CivilDate &date) {
    return parseIsoDate(iso, date);
}

int measureTextWidth(HDC dc, HFONT font, const std::wstring &text) {
    HGDIOBJ oldFont = SelectObject(dc, font);
    SIZE size{};
    GetTextExtentPoint32W(dc, text.c_str(), static_cast<int>(text.size()),
                          &size);
    SelectObject(dc, oldFont);
    return size.cx;
}

int measureFontHeight(HDC dc, HFONT font) {
    HGDIOBJ oldFont = SelectObject(dc, font);
    TEXTMETRICW metrics{};
    GetTextMetricsW(dc, &metrics);
    SelectObject(dc, oldFont);
    return metrics.tmHeight;
}

const ToolDef *findTool(int id) {
    for (const ToolDef &def : kToolDefs) {
        if (def.id == id) return &def;
    }
    return nullptr;
}

void addListColumn(HWND list, int index, const wchar_t *title, int width) {
    LVCOLUMNW column{};
    column.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT | LVCF_SUBITEM;
    column.pszText = const_cast<wchar_t *>(title);
    column.cx = width;
    column.fmt = LVCFMT_LEFT;
    column.iSubItem = index;
    ListView_InsertColumn(list, index, &column);
}

void addListRow(HWND list, int row, const std::vector<std::wstring> &values) {
    if (!list || values.empty()) return;
    LVITEMW item{};
    item.mask = LVIF_TEXT;
    item.iItem = row;
    item.iSubItem = 0;
    item.pszText = const_cast<wchar_t *>(values[0].c_str());
    ListView_InsertItem(list, &item);
    for (size_t i = 1; i < values.size(); ++i) {
        ListView_SetItemText(list, row, static_cast<int>(i),
                             const_cast<wchar_t *>(values[i].c_str()));
    }
}

LRESULT CALLBACK pagePanelProc(HWND hwnd, UINT message, WPARAM wParam,
                               LPARAM lParam) {
    switch (message) {
    case WM_ERASEBKGND: {
        HDC dc = reinterpret_cast<HDC>(wParam);
        RECT rc{};
        GetClientRect(hwnd, &rc);
        FillRect(dc, &rc, GetSysColorBrush(COLOR_WINDOW));
        return 1;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps{};
        HDC dc = BeginPaint(hwnd, &ps);
        RECT rc{};
        GetClientRect(hwnd, &rc);
        FillRect(dc, &rc, GetSysColorBrush(COLOR_WINDOW));
        EndPaint(hwnd, &ps);
        return 0;
    }
    default:
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }
}

void clearList(HWND list) {
    if (!list) return;
    ListView_DeleteAllItems(list);
    while (ListView_DeleteColumn(list, 0)) {}
}

}  // namespace

// Today header model ---------------------------------------------------------
struct MainWindow::TodayInfo {
    bool journalDisabled = false;
    bool engineMissing = false;
    bool hasPrayer = false;
    bool current = false;
    bool tomorrow = false;
    bool allDone = false;
    int prayerIndex = -1;
    double progress = 0.0;
    std::wstring primary;
    std::wstring secondary;
    std::wstring dateLine;
    std::wstring hijriLine;
    std::wstring locationLine;
};

MainWindow::MainWindow(HINSTANCE instance, AppSettings *settings,
                       Journal *journal, SalaatEngine *engine,
                       std::wstring settingsPath)
    : m_instance(instance),
      m_settings(settings),
      m_journal(journal),
      m_engine(engine),
      m_settingsPath(std::move(settingsPath)) {}

MainWindow::~MainWindow() = default;

const wchar_t *MainWindow::className() {
    return L"SalaatJournalMainWindow";
}

UINT MainWindow::showWindowMessage() {
    return RegisterWindowMessageW(L"SalaatJournalShowWindow");
}

int MainWindow::sx(int px) const {
    return MulDiv(px, m_dpi, 96);
}

bool MainWindow::create(int showCommand) {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = &MainWindow::windowProc;
    wc.hInstance = m_instance;
    wc.hIcon = reinterpret_cast<HICON>(LoadImageW(
        m_instance, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON,
        GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON),
        LR_DEFAULTCOLOR | LR_SHARED));
    wc.hIconSm = reinterpret_cast<HICON>(LoadImageW(
        m_instance, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON),
        LR_DEFAULTCOLOR | LR_SHARED));
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = className();
    if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return false;
    }

    WNDCLASSEXW panelClass{};
    panelClass.cbSize = sizeof(panelClass);
    panelClass.style = CS_HREDRAW | CS_VREDRAW;
    panelClass.lpfnWndProc = &pagePanelProc;
    panelClass.hInstance = m_instance;
    panelClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    panelClass.lpszClassName = L"SalaatJournalPagePanel";
    RegisterClassExW(&panelClass);

    HMENU menu = buildMenu();

    HDC screen = GetDC(nullptr);
    int screenDpi = screen ? GetDeviceCaps(screen, LOGPIXELSX) : 96;
    if (screen) ReleaseDC(nullptr, screen);
    if (screenDpi < 72 || screenDpi > 480) screenDpi = 96;
    int width = MulDiv(m_settings->windowW, screenDpi, 96);
    int height = MulDiv(m_settings->windowH, screenDpi, 96);
    int x = CW_USEDEFAULT;
    int y = CW_USEDEFAULT;
    if (m_settings->windowSaved && m_settings->windowW >= 480
        && m_settings->windowH >= 360) {
        const int savedX = MulDiv(m_settings->windowX, screenDpi, 96);
        const int savedY = MulDiv(m_settings->windowY, screenDpi, 96);
        RECT proposed{savedX, savedY, savedX + width, savedY + height};
        HMONITOR monitor = MonitorFromRect(&proposed, MONITOR_DEFAULTTONEAREST);
        MONITORINFO info{};
        info.cbSize = sizeof(info);
        if (monitor && GetMonitorInfoW(monitor, &info)) {
            RECT visible{};
            IntersectRect(&visible, &proposed, &info.rcWork);
            const int visibleW = visible.right - visible.left;
            const int visibleH = visible.bottom - visible.top;
            if (visibleW >= MulDiv(200, screenDpi, 96)
                && visibleH >= MulDiv(120, screenDpi, 96)) {
                x = savedX;
                y = savedY;
            } else {
                x = info.rcWork.left
                    + std::max(0, static_cast<int>(
                          ((info.rcWork.right - info.rcWork.left) - width) / 2));
                y = info.rcWork.top
                    + std::max(0, static_cast<int>(
                          ((info.rcWork.bottom - info.rcWork.top) - height) / 2));
            }
        } else {
            x = savedX;
            y = savedY;
        }
    }

    m_hwnd = CreateWindowExW(
        0, className(), L"Salaat Journal",
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, x, y, width, height, nullptr,
        menu, m_instance, this);
    if (!m_hwnd) {
        if (menu) DestroyMenu(menu);
        return false;
    }
    m_menu = menu;

    if (m_settings->windowMaximized && showCommand != SW_SHOWMINIMIZED
        && showCommand != SW_SHOWMINNOACTIVE) {
        showCommand = SW_SHOWMAXIMIZED;
    }
    if (m_settings->startMinimized) {
        showCommand = SW_HIDE;
        m_hiddenToTray = true;
    }
    ShowWindow(m_hwnd, showCommand);
    UpdateWindow(m_hwnd);
    return true;
}

LRESULT CALLBACK MainWindow::windowProc(HWND hwnd, UINT message, WPARAM wParam,
                                        LPARAM lParam) {
    MainWindow *self = nullptr;
    if (message == WM_NCCREATE) {
        auto *createStruct = reinterpret_cast<CREATESTRUCTW *>(lParam);
        self = static_cast<MainWindow *>(createStruct->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA,
                          reinterpret_cast<LONG_PTR>(self));
        self->m_hwnd = hwnd;
    } else {
        self = reinterpret_cast<MainWindow *>(
            GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (!self) return DefWindowProcW(hwnd, message, wParam, lParam);
    return self->handleMessage(message, wParam, lParam);
}

bool MainWindow::onCreate() {
    HDC screen = GetDC(nullptr);
    int dpi = screen ? GetDeviceCaps(screen, LOGPIXELSX) : 96;
    if (screen) ReleaseDC(nullptr, screen);
    if (dpi < 72 || dpi > 480) dpi = 96;
    m_dpi = dpi;

    m_tabIndex = std::clamp(m_settings->activeTab, 0, 2);
    updateMinTrackSize();

    createControls();
    applyFonts();
    applyLocalization();
    configureActionBar();
    updateTabVisibility();

    m_nid.cbSize = sizeof(m_nid);
    m_nid.hWnd = m_hwnd;
    m_nid.uID = TRAY_ICON_ID;
    m_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    m_nid.uCallbackMessage = WM_TRAY_CALLBACK;
    m_trayIcon = reinterpret_cast<HICON>(LoadImageW(
        m_instance, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON),
        LR_DEFAULTCOLOR | LR_SHARED));
    m_nid.hIcon = m_trayIcon;
    std::wcsncpy(m_nid.szTip, L"Salaat Journal",
                 std::size(m_nid.szTip) - 1);
    m_nid.szTip[std::size(m_nid.szTip) - 1] = L'\0';
    m_trayAdded = Shell_NotifyIconW(NIM_ADD, &m_nid) != FALSE;

    layout();
    SetTimer(m_hwnd, TIMER_ID, 1000, nullptr);
    refresh(true);
    return true;
}

void MainWindow::onDestroy() {
    KillTimer(m_hwnd, TIMER_ID);
    saveWindowState();
    if (m_trayAdded) {
        Shell_NotifyIconW(NIM_DELETE, &m_nid);
        m_trayAdded = false;
    }
    if (m_font
        && reinterpret_cast<HGDIOBJ>(m_font) != GetStockObject(DEFAULT_GUI_FONT)) {
        DeleteObject(m_font);
    }
    m_font = nullptr;
    m_hwnd = nullptr;
    m_menu = nullptr;
}

void MainWindow::onSize(int width, int height) {
    (void)width;
    (void)height;
    layout();
    updateStatusBar();
    // Repaint the whole page area and all controls, otherwise sibling
    // controls moved by layout() can leave stale pixels behind.
    RedrawWindow(m_hwnd, nullptr, nullptr,
                 RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

HMENU MainWindow::buildMenu() const {
    HMENU menu = CreateMenu();
    if (!menu) return nullptr;
    auto append = [](HMENU parent, UINT flags, UINT_PTR id,
                     const std::wstring &text) {
        AppendMenuW(parent, flags, id, text.c_str());
    };
    auto addSubmenu = [&](const std::wstring &title) {
        HMENU sub = CreatePopupMenu();
        AppendMenuW(menu, MF_POPUP | MF_STRING,
                    reinterpret_cast<UINT_PTR>(sub), title.c_str());
        return sub;
    };

    HMENU journal = addSubmenu(tr(L"Журнал", L"Journal"));
    append(journal, MF_STRING, IDM_CONFIRM,
           tr(L"Подтвердить", L"Confirm"));
    append(journal, MF_STRING, IDM_SKIP, tr(L"Пропустить", L"Skip"));
    append(journal, MF_SEPARATOR, 0, L"");
    append(journal, MF_STRING, IDM_MAKE_UP,
           tr(L"Восполнить выбранный намаз",
              L"Mark selected prayer as made up"));
    append(journal, MF_STRING, IDM_QADA,
           tr(L"Добавить запись када…",
              L"Add a qada record…"));
    append(journal, MF_STRING, IDM_INITIAL_QADA,
           tr(L"Начальный долг када…", L"Initial qada debt…"));
    append(journal, MF_SEPARATOR, 0, L"");
    append(journal, MF_STRING, IDM_EXPORT,
           tr(L"Экспорт в CSV…", L"Export to CSV…"));
    append(journal, MF_STRING, IDM_PRUNE,
           tr(L"Удалить старые записи…", L"Delete old records…"));
    append(journal, MF_SEPARATOR, 0, L"");
    append(journal, MF_STRING, IDM_EXIT, tr(L"Выход", L"Exit"));

    HMENU edit = addSubmenu(tr(L"Правка", L"Edit"));
    append(edit, MF_STRING, IDM_EDIT,
           tr(L"Изменить запись…", L"Edit entry…"));
    append(edit, MF_STRING, IDM_DELETE,
           tr(L"Удалить запись", L"Delete entry"));
    append(edit, MF_SEPARATOR, 0, L"");
    append(edit, MF_STRING, IDM_SEARCH, tr(L"Поиск", L"Search"));
    append(edit, MF_STRING, IDM_REFRESH,
           tr(L"Обновить", L"Refresh"));

    HMENU view = addSubmenu(tr(L"Вид", L"View"));
    append(view, MF_STRING, IDM_TAB_TODAY, tr(L"Сегодня", L"Today"));
    append(view, MF_STRING, IDM_TAB_HISTORY, tr(L"История", L"History"));
    append(view, MF_STRING, IDM_TAB_SUMMARY, tr(L"Сводка", L"Summary"));

    HMENU tools = addSubmenu(tr(L"Сервис", L"Tools"));
    append(tools, MF_STRING, IDM_SETTINGS,
           tr(L"Параметры…", L"Settings…"));
    append(tools, MF_STRING, IDM_PICK_CITY,
           tr(L"Выбрать город…", L"Choose city…"));
    append(tools, MF_STRING, IDM_OPEN_DATA,
           tr(L"Открыть папку данных", L"Open data folder"));
    append(tools, MF_SEPARATOR, 0, L"");
    append(tools, MF_STRING, IDM_ABOUT,
           tr(L"О программе Salaat Journal", L"About Salaat Journal"));
    return menu;
}

void MainWindow::applyLocalization() {
    if (!m_hwnd) return;
    HMENU fresh = buildMenu();
    if (fresh) {
        HMENU old = GetMenu(m_hwnd);
        SetMenu(m_hwnd, fresh);
        if (old && old != fresh) DestroyMenu(old);
        m_menu = fresh;
        DrawMenuBar(m_hwnd);
    }

    for (const ToolDef &def : kToolDefs) {
        setControlText(buttonForCommand(def.id), toolText(def));
    }

    if (m_tab) {
        const std::wstring titles[3] = {
            tr(L"Сегодня", L"Today"),
            tr(L"История", L"History"),
            tr(L"Сводка", L"Summary"),
        };
        for (int i = 0; i < 3; ++i) {
            TCITEMW item{};
            item.mask = TCIF_TEXT;
            item.pszText = const_cast<wchar_t *>(titles[i].c_str());
            TabCtrl_SetItem(m_tab, i, &item);
        }
    }

    setControlText(m_histSearchLabel, tr(L"Поиск:", L"Search:"));
    setControlText(m_histStatusLabel, tr(L"Статус:", L"Status:"));
    setControlText(m_histPeriodLabel, tr(L"Период:", L"Period:"));
    if (m_histSearch) {
        const std::wstring cue = tr(
            L"намаз, статус, дата…",
            L"prayer, status, date…");
        SendMessageW(m_histSearch, EM_SETCUEBANNER, TRUE,
                     reinterpret_cast<LPARAM>(cue.c_str()));
    }

    auto refillCombo = [](HWND combo, const std::vector<std::wstring> &items) {
        if (!combo) return;
        const LRESULT previous = SendMessageW(combo, CB_GETCURSEL, 0, 0);
        SendMessageW(combo, CB_RESETCONTENT, 0, 0);
        for (const std::wstring &text : items) {
            SendMessageW(combo, CB_ADDSTRING, 0,
                         reinterpret_cast<LPARAM>(text.c_str()));
        }
        const LRESULT selection =
            previous == CB_ERR ? 0 : previous;
        SendMessageW(combo, CB_SETCURSEL, static_cast<WPARAM>(selection), 0);
    };
    refillCombo(m_histStatus, {
        tr(L"Все статусы", L"All statuses"),
        statusLabel("pending"),
        statusLabel("confirmed"),
        statusLabel("auto"),
        statusLabel("skipped"),
        statusLabel("missed"),
        tr(L"Восполнено", L"Made up"),
        tr(L"Только када", L"Qada only"),
    });
    refillCombo(m_histPeriod, {
        tr(L"Всё время", L"All time"),
        tr(L"Сегодня", L"Today"),
        tr(L"7 дней", L"7 days"),
        tr(L"30 дней", L"30 days"),
        tr(L"90 дней", L"90 days"),
        tr(L"365 дней", L"365 days"),
    });

    setControlText(m_summaryStatsGroup,
                   tr(L"Общие показатели", L"Overall statistics"));
    setControlText(m_summaryDebtGroup,
                   tr(L"Долг када по намазам", L"Qada debt by prayer"));
    setControlText(m_summaryTodayGroup, tr(L"Сегодня", L"Today"));
    m_lastTrayTip.clear();
}

void MainWindow::updateMinTrackSize() {
    m_minTrackWidth = std::max(sx(760), m_toolbarNaturalWidth + sx(24));
    m_minTrackHeight = sx(460);
}

void MainWindow::createControls() {
    auto createButton = [this](int id, const wchar_t *text) {
        return CreateWindowExW(
            0, L"BUTTON", text,
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_CLIPSIBLINGS
                | BS_PUSHBUTTON,
            0, 0, 0, 0, m_hwnd,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), m_instance,
            nullptr);
    };
    auto createToolButton = [this, &createButton](const ToolDef &def) {
        const std::wstring text = toolText(def);
        return createButton(def.id, text.c_str());
    };
    m_btnConfirm = createToolButton(kToolDefs[0]);
    m_btnSkip = createToolButton(kToolDefs[1]);
    m_btnEdit = createToolButton(kToolDefs[2]);
    m_btnQada = createToolButton(kToolDefs[3]);
    m_btnDelete = createToolButton(kToolDefs[4]);
    m_btnSettings = createToolButton(kToolDefs[5]);
    m_btnExport = createToolButton(kToolDefs[6]);
    m_toolbarSeparator = CreateWindowExW(
        0, L"STATIC", L"",
        WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | SS_ETCHEDVERT,
        0, 0, 0, 0, m_hwnd, nullptr, m_instance, nullptr);
    m_toolbarDivider = CreateWindowExW(
        0, L"STATIC", L"",
        WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | SS_ETCHEDHORZ,
        0, 0, 0, 0, m_hwnd, nullptr, m_instance, nullptr);

    m_tab = CreateWindowExW(
        0, WC_TABCONTROLW, L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_CLIPSIBLINGS,
        0, 0, 0, 0, m_hwnd,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_TAB)), m_instance,
        nullptr);
    const std::wstring tabTitles[3] = {
        tr(L"Сегодня", L"Today"),
        tr(L"История", L"History"),
        tr(L"Сводка", L"Summary"),
    };
    for (int i = 0; i < 3; ++i) {
        TCITEMW item{};
        item.mask = TCIF_TEXT;
        item.pszText = const_cast<wchar_t *>(tabTitles[i].c_str());
        TabCtrl_InsertItem(m_tab, i, &item);
    }
    TabCtrl_SetCurSel(m_tab, m_tabIndex);

    // Opaque page background between the tab control and page controls.
    m_pagePanel = CreateWindowExW(
        0, L"SalaatJournalPagePanel", L"",
        WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN,
        0, 0, 0, 0, m_hwnd, nullptr, m_instance, nullptr);

    // Today page ------------------------------------------------------------
    auto createStatic = [this](const wchar_t *text, DWORD style) {
        return CreateWindowExW(
            0, L"STATIC", text,
            WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | style, 0, 0, 0, 0,
            m_hwnd, nullptr, m_instance, nullptr);
    };
    m_todayPrimary = createStatic(
        L"", SS_LEFT | SS_NOPREFIX | SS_CENTERIMAGE | SS_ENDELLIPSIS);
    m_todaySecondary = createStatic(
        L"", SS_LEFT | SS_NOPREFIX | SS_CENTERIMAGE | SS_ENDELLIPSIS);
    m_todayDate = createStatic(
        L"", SS_RIGHT | SS_NOPREFIX | SS_CENTERIMAGE | SS_ENDELLIPSIS);
    m_todayHijri = createStatic(
        L"", SS_RIGHT | SS_NOPREFIX | SS_CENTERIMAGE | SS_ENDELLIPSIS);
    m_todayLocation = createStatic(
        L"", SS_RIGHT | SS_NOPREFIX | SS_CENTERIMAGE | SS_ENDELLIPSIS);
    m_todayProgress = CreateWindowExW(
        0, PROGRESS_CLASSW, L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS
            | PBS_SMOOTH,
        0, 0, 0, 0, m_hwnd, nullptr, m_instance, nullptr);
    if (m_todayProgress) {
        SendMessageW(m_todayProgress, PBM_SETRANGE32, 0, 1000);
        SendMessageW(m_todayProgress, PBM_SETPOS, 0, 0);
    }
    m_todaySeparator = createStatic(L"", SS_ETCHEDHORZ);
    m_listToday = CreateWindowExW(
        WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_CLIPSIBLINGS | LVS_REPORT
            | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
        0, 0, 0, 0, m_hwnd,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_LIST_TODAY)),
        m_instance, nullptr);
    ListView_SetExtendedListViewStyle(
        m_listToday, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);

    // History page ----------------------------------------------------------
    m_histSearchLabel =
        createStatic(tr(L"Поиск:", L"Search:").c_str(),
                     SS_LEFT | SS_CENTERIMAGE);
    m_histStatusLabel =
        createStatic(tr(L"Статус:", L"Status:").c_str(),
                     SS_LEFT | SS_CENTERIMAGE);
    m_histPeriodLabel =
        createStatic(tr(L"Период:", L"Period:").c_str(),
                     SS_LEFT | SS_CENTERIMAGE);
    m_histSearch = CreateWindowExW(
        WS_EX_CLIENTEDGE, L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_CLIPSIBLINGS | ES_AUTOHSCROLL,
        0, 0, 0, 0, m_hwnd,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_HIST_SEARCH)),
        m_instance, nullptr);
    const std::wstring searchCue = tr(
        L"намаз, статус, дата…",
        L"prayer, status, date…");
    SendMessageW(m_histSearch, EM_SETCUEBANNER, TRUE,
                 reinterpret_cast<LPARAM>(searchCue.c_str()));
    SendMessageW(m_histSearch, EM_LIMITTEXT, 120, 0);

    m_histStatus = CreateWindowExW(
        WS_EX_CLIENTEDGE, L"COMBOBOX", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_CLIPSIBLINGS | WS_VSCROLL
            | CBS_DROPDOWNLIST,
        0, 0, 0, 0, m_hwnd,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_HIST_STATUS)),
        m_instance, nullptr);

    m_histPeriod = CreateWindowExW(
        WS_EX_CLIENTEDGE, L"COMBOBOX", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_CLIPSIBLINGS | WS_VSCROLL
            | CBS_DROPDOWNLIST,
        0, 0, 0, 0, m_hwnd,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_HIST_PERIOD)),
        m_instance, nullptr);

    m_histCount = createStatic(L"", SS_RIGHT | SS_NOPREFIX | SS_CENTERIMAGE);
    m_listHistory = CreateWindowExW(
        WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_CLIPSIBLINGS | LVS_REPORT
            | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
        0, 0, 0, 0, m_hwnd,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_LIST_HISTORY)),
        m_instance, nullptr);
    ListView_SetExtendedListViewStyle(
        m_listHistory, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);

    // Summary page ----------------------------------------------------------
    auto createGroup = [this](const wchar_t *text) {
        return CreateWindowExW(
            0, L"BUTTON", text,
            WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | BS_GROUPBOX, 0, 0, 0, 0,
            m_hwnd, nullptr, m_instance, nullptr);
    };
    m_summaryStatsGroup =
        createGroup(tr(L"Общие показатели", L"Overall statistics").c_str());
    m_summaryDebtGroup =
        createGroup(tr(L"Долг када по намазам", L"Qada debt by prayer").c_str());
    m_summaryTodayGroup =
        createGroup(tr(L"Сегодня", L"Today").c_str());

    auto createSummaryList = [this](int id) {
        HWND list = CreateWindowExW(
            WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_CLIPSIBLINGS | LVS_REPORT
                | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
            0, 0, 0, 0, m_hwnd,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), m_instance,
            nullptr);
        ListView_SetExtendedListViewStyle(
            list, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
        return list;
    };
    m_summaryStats = createSummaryList(IDC_SUMMARY_STATS);
    m_summaryDebt = createSummaryList(IDC_SUMMARY_DEBT);
    m_summaryToday = createSummaryList(IDC_SUMMARY_TODAY);

    m_status = CreateWindowExW(
        0, STATUSCLASSNAMEW, L"", WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP, 0, 0,
        0, 0, m_hwnd,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_STATUS)), m_instance,
        nullptr);

    // Ensure the summary lists stay above their group boxes so they remain
    // visible and clickable, then keep the tab control at the very bottom.
    for (HWND list : {m_summaryStats, m_summaryDebt, m_summaryToday}) {
        if (list) {
            SetWindowPos(list, HWND_TOP, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        }
    }
    if (m_tab) {
        // Top to bottom: page controls, opaque page panel, tab control.
        if (m_pagePanel) {
            SetWindowPos(m_pagePanel, HWND_BOTTOM, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            SetWindowPos(m_tab, m_pagePanel, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        } else {
            SetWindowPos(m_tab, HWND_BOTTOM, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        }
    }
}

void MainWindow::applyFonts() {
    HFONT baseFont = nullptr;
    NONCLIENTMETRICSW metrics{};
    metrics.cbSize = sizeof(metrics);
    if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(metrics),
                              &metrics, 0)) {
        baseFont = CreateFontIndirectW(&metrics.lfMessageFont);
    }
    if (!baseFont) {
        baseFont = reinterpret_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
    }
    m_font = baseFont;

    HWND controls[] = {
        m_btnConfirm, m_btnSkip, m_btnEdit, m_btnQada, m_btnDelete,
        m_btnSettings, m_btnExport, m_toolbarSeparator, m_toolbarDivider,
        m_tab, m_status,
        m_todayPrimary, m_todaySecondary, m_todayDate, m_todayHijri,
        m_todayLocation, m_todayProgress, m_todaySeparator, m_listToday,
        m_histSearchLabel, m_histStatusLabel, m_histPeriodLabel, m_histSearch,
        m_histStatus, m_histPeriod, m_histCount, m_listHistory,
        m_summaryStatsGroup, m_summaryDebtGroup, m_summaryTodayGroup,
        m_summaryStats, m_summaryDebt, m_summaryToday,
    };
    for (HWND control : controls) {
        if (control) {
            SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(m_font),
                         TRUE);
        }
    }
}

void MainWindow::configureActionBar() {
    HDC dc = GetDC(m_hwnd);
    const int fontHeight = dc ? measureFontHeight(dc, m_font) : sx(15);
    m_buttonHeight = std::max(sx(23), fontHeight + sx(9));

    m_buttonX.clear();
    m_buttonWidths.clear();
    int x = sx(8);
    m_toolbarSeparatorX = 0;
    for (int i = 0; i < kToolCount; ++i) {
        if (i == 5) {
            x += sx(4);
            m_toolbarSeparatorX = x;
            x += sx(2) + sx(4);
        } else if (i > 0) {
            x += sx(4);
        }
        const int textWidth = dc
            ? measureTextWidth(dc, m_font, toolText(kToolDefs[i])) : sx(60);
        const int width = std::max(sx(76), textWidth + sx(24));
        m_buttonX.push_back(x);
        m_buttonWidths.push_back(width);
        x += width;
    }
    if (dc) ReleaseDC(m_hwnd, dc);
    m_toolbarNaturalWidth = x + sx(8);
    const int dividerY = sx(4) + m_buttonHeight + sx(4);
    m_toolbarHeight = dividerY + sx(2) + sx(3);
    updateMinTrackSize();
}

HWND MainWindow::buttonForCommand(int id) const {
    switch (id) {
    case IDC_BTN_CONFIRM: return m_btnConfirm;
    case IDC_BTN_SKIP: return m_btnSkip;
    case IDC_BTN_EDIT: return m_btnEdit;
    case IDC_BTN_QADA: return m_btnQada;
    case IDC_BTN_DELETE: return m_btnDelete;
    case IDC_BTN_SETTINGS: return m_btnSettings;
    case IDC_BTN_EXPORT: return m_btnExport;
    default: return nullptr;
    }
}

void MainWindow::updateTabVisibility() {
    const bool today = m_tabIndex == 0;
    const bool history = m_tabIndex == 1;
    const bool summary = m_tabIndex == 2;

    ShowWindow(m_todayPrimary, today ? SW_SHOW : SW_HIDE);
    ShowWindow(m_todaySecondary, today ? SW_SHOW : SW_HIDE);
    ShowWindow(m_todayDate, today ? SW_SHOW : SW_HIDE);
    ShowWindow(m_todayHijri, today ? SW_SHOW : SW_HIDE);
    ShowWindow(m_todayLocation, today ? SW_SHOW : SW_HIDE);
    ShowWindow(m_todaySeparator, today ? SW_SHOW : SW_HIDE);
    ShowWindow(m_listToday, today ? SW_SHOW : SW_HIDE);
    if (today) {
        updateTodayHeader();
    } else {
        ShowWindow(m_todayProgress, SW_HIDE);
    }

    ShowWindow(m_histSearchLabel, history ? SW_SHOW : SW_HIDE);
    ShowWindow(m_histStatusLabel, history ? SW_SHOW : SW_HIDE);
    ShowWindow(m_histPeriodLabel, history ? SW_SHOW : SW_HIDE);
    ShowWindow(m_histSearch, history ? SW_SHOW : SW_HIDE);
    ShowWindow(m_histStatus, history ? SW_SHOW : SW_HIDE);
    ShowWindow(m_histPeriod, history ? SW_SHOW : SW_HIDE);
    ShowWindow(m_histCount, history ? SW_SHOW : SW_HIDE);
    ShowWindow(m_listHistory, history ? SW_SHOW : SW_HIDE);

    ShowWindow(m_summaryStatsGroup, summary ? SW_SHOW : SW_HIDE);
    ShowWindow(m_summaryStats, summary ? SW_SHOW : SW_HIDE);
    ShowWindow(m_summaryDebtGroup, summary ? SW_SHOW : SW_HIDE);
    ShowWindow(m_summaryDebt, summary ? SW_SHOW : SW_HIDE);
    ShowWindow(m_summaryTodayGroup, summary ? SW_SHOW : SW_HIDE);
    ShowWindow(m_summaryToday, summary ? SW_SHOW : SW_HIDE);
}

void MainWindow::layout() {
    if (!m_hwnd || !m_tab || !m_status) return;
    RECT client{};
    GetClientRect(m_hwnd, &client);
    const int width = client.right - client.left;
    const int height = client.bottom - client.top;
    if (width <= 0 || height <= 0) return;

    RECT statusRect{};
    GetWindowRect(m_status, &statusRect);
    int statusHeight = statusRect.bottom - statusRect.top;
    if (statusHeight <= 0) statusHeight = sx(24);
    MoveWindow(m_status, 0, height - statusHeight, width, statusHeight, TRUE);

    const int actionTop = sx(4);
    for (int i = 0; i < kToolCount; ++i) {
        HWND button = buttonForCommand(kToolDefs[i].id);
        if (button && i < static_cast<int>(m_buttonX.size())
            && i < static_cast<int>(m_buttonWidths.size())) {
            MoveWindow(button, m_buttonX[static_cast<size_t>(i)], actionTop,
                       m_buttonWidths[static_cast<size_t>(i)], m_buttonHeight,
                       TRUE);
        }
    }
    if (m_toolbarSeparator) {
        MoveWindow(m_toolbarSeparator, m_toolbarSeparatorX,
                   actionTop + sx(3), sx(2),
                   std::max(sx(8), m_buttonHeight - sx(6)), TRUE);
    }
    if (m_toolbarDivider) {
        MoveWindow(m_toolbarDivider, 0,
                   actionTop + m_buttonHeight + sx(4), width, sx(2), TRUE);
    }

    const int tabX = sx(8);
    const int tabY = m_toolbarHeight + sx(4);
    const int tabW = std::max(sx(100), width - tabX * 2);
    const int tabH =
        std::max(sx(100), height - statusHeight - tabY - sx(4));
    MoveWindow(m_tab, tabX, tabY, tabW, tabH, TRUE);

    RECT content{0, 0, tabW, tabH};
    TabCtrl_AdjustRect(m_tab, FALSE, &content);
    POINT origin{content.left, content.top};
    MapWindowPoints(m_tab, m_hwnd, &origin, 1);
    const int cx = origin.x;
    const int cy = origin.y;
    const int cw =
        std::max(sx(50), static_cast<int>(content.right - content.left));
    const int ch =
        std::max(sx(50), static_cast<int>(content.bottom - content.top));

    if (m_pagePanel) {
        MoveWindow(m_pagePanel, cx, cy, cw, ch, TRUE);
    }

    layoutToday(RECT{cx, cy, cx + cw, cy + ch});
    layoutHistory(RECT{cx, cy, cx + cw, cy + ch});
    layoutSummary(RECT{cx, cy, cx + cw, cy + ch});
    updateColumnWidths();

    m_minTrackWidth = std::max(sx(760), m_toolbarNaturalWidth + sx(24));
}

void MainWindow::layoutToday(const RECT &inner) {
    const int x = inner.left;
    const int y = inner.top;
    const int w = inner.right - inner.left;
    const int h = inner.bottom - inner.top;
    if (w <= 0 || h <= 0) return;

    HDC dc = GetDC(m_hwnd);
    const int fontHeight = dc ? measureFontHeight(dc, m_font) : sx(15);
    if (dc) ReleaseDC(m_hwnd, dc);

    const int pad = sx(8);
    const int left = x + pad;
    const int right = x + w - pad;
    const int lineH = std::max(sx(18), fontHeight + sx(4));
    const int rightW =
        std::clamp(static_cast<int>(w * 38 / 100), sx(250), sx(430));
    const int leftW = std::max(sx(180), right - left - rightW - sx(16));

    const int top = y + sx(6);
    MoveWindow(m_todayPrimary, left, top, leftW, lineH, TRUE);
    MoveWindow(m_todayDate, right - rightW, top, rightW, lineH, TRUE);

    const int row2 = top + lineH + sx(2);
    MoveWindow(m_todaySecondary, left, row2, leftW, lineH, TRUE);
    MoveWindow(m_todayHijri, right - rightW, row2, rightW, lineH, TRUE);

    const int row3 = row2 + lineH + sx(5);
    const int progressH = sx(14);
    MoveWindow(m_todayProgress, left, row3 + (lineH - progressH) / 2,
               std::min(sx(280), leftW), progressH, TRUE);
    MoveWindow(m_todayLocation, right - rightW, row3, rightW, lineH, TRUE);

    const int separatorY = row3 + lineH + sx(6);
    MoveWindow(m_todaySeparator, x + pad, separatorY, w - pad * 2, sx(2),
               TRUE);
    const int listTop = separatorY + sx(7);
    const int available = std::max(sx(60), y + h - listTop);
    const int rowCount = m_listToday ? ListView_GetItemCount(m_listToday) : 0;
    const int rowHeight = std::max(sx(18), fontHeight + sx(7));
    int headerHeight = sx(25);
    HWND header = m_listToday ? ListView_GetHeader(m_listToday) : nullptr;
    if (header) {
        RECT headerRect{};
        if (GetWindowRect(header, &headerRect)) {
            headerHeight = std::max(sx(20),
                                    static_cast<int>(headerRect.bottom
                                                     - headerRect.top));
        }
    }
    const int needed = headerHeight + rowCount * rowHeight + sx(4);
    const int listHeight = std::clamp(needed, sx(64), available);
    MoveWindow(m_listToday, x, listTop, w, listHeight, TRUE);
}

void MainWindow::layoutHistory(const RECT &inner) {
    const int x = inner.left;
    const int y = inner.top;
    const int w = inner.right - inner.left;
    const int h = inner.bottom - inner.top;
    if (w <= 0 || h <= 0) return;

    HDC dc = GetDC(m_hwnd);
    const int fontHeight = dc ? measureFontHeight(dc, m_font) : sx(15);
    const int searchLabelW = dc
        ? measureTextWidth(dc, m_font, tr(L"Поиск:", L"Search:")) + sx(6)
        : sx(42);
    const int statusLabelW = dc
        ? measureTextWidth(dc, m_font, tr(L"Статус:", L"Status:")) + sx(6)
        : sx(48);
    const int periodLabelW = dc
        ? measureTextWidth(dc, m_font, tr(L"Период:", L"Period:")) + sx(6)
        : sx(52);
    if (dc) ReleaseDC(m_hwnd, dc);

    const int pad = sx(8);
    const int gap = sx(6);
    const int top = y + sx(6);
    const int rowH = std::max(sx(24), fontHeight + sx(10));
    const int editH = std::max(sx(22), fontHeight + sx(6));
    const int statusW = sx(150);
    const int periodW = sx(120);
    const int countW = sx(130);
    const int innerW = w - pad * 2;
    int searchW = innerW - searchLabelW - statusLabelW - periodLabelW
        - statusW - periodW - countW - gap * 5;
    searchW = std::max(sx(110), searchW);

    int cursor = x + pad;
    MoveWindow(m_histSearchLabel, cursor, top, searchLabelW, rowH, TRUE);
    cursor += searchLabelW;
    MoveWindow(m_histSearch, cursor, top + (rowH - editH) / 2, searchW, editH,
               TRUE);
    cursor += searchW + gap;

    MoveWindow(m_histStatusLabel, cursor, top, statusLabelW, rowH, TRUE);
    cursor += statusLabelW;
    MoveWindow(m_histStatus, cursor, top, statusW, sx(200), TRUE);
    cursor += statusW + gap;

    MoveWindow(m_histPeriodLabel, cursor, top, periodLabelW, rowH, TRUE);
    cursor += periodLabelW;
    MoveWindow(m_histPeriod, cursor, top, periodW, sx(200), TRUE);
    cursor += periodW + gap;

    MoveWindow(m_histCount, cursor, top, std::max(sx(60), x + w - pad - cursor),
               rowH, TRUE);

    const int listTop = top + rowH + sx(6);
    MoveWindow(m_listHistory, x + pad, listTop, innerW,
               std::max(sx(60), y + h - listTop), TRUE);
}

void MainWindow::layoutSummary(const RECT &inner) {
    const int x = inner.left + sx(8);
    const int y = inner.top + sx(6);
    const int w = inner.right - inner.left - sx(16);
    const int h = inner.bottom - inner.top - sx(12);
    if (w <= 0 || h <= 0) return;

    const int gap = sx(10);
    const int topH = std::clamp(static_cast<int>(h * 46 / 100), sx(168),
                                sx(226));
    const int bottomY = y + topH + gap;
    const int bottomH = std::max(sx(100), y + h - bottomY);
    const int leftW = (w - gap) * 53 / 100;

    auto placeGroup = [this](HWND group, HWND list, const RECT &rect) {
        MoveWindow(group, rect.left, rect.top, rect.right - rect.left,
                   rect.bottom - rect.top, TRUE);
        const int inset = sx(8);
        const int caption = sx(18);
        MoveWindow(list, rect.left + inset, rect.top + caption,
                   std::max(sx(60), static_cast<int>(rect.right - rect.left)
                                          - inset * 2),
                   std::max(sx(40), static_cast<int>(rect.bottom - rect.top)
                                          - caption - inset),
                   TRUE);
    };

    placeGroup(m_summaryStatsGroup, m_summaryStats,
               RECT{x, y, x + w, y + topH});
    placeGroup(m_summaryDebtGroup, m_summaryDebt,
               RECT{x, bottomY, x + leftW, bottomY + bottomH});
    placeGroup(m_summaryTodayGroup, m_summaryToday,
               RECT{x + leftW + gap, bottomY, x + w, bottomY + bottomH});
}

void MainWindow::updateColumnWidths() {
    auto applyWidths = [this](HWND list, const int *base, int count) {
        if (!list || count <= 0) return;
        int total = 0;
        for (int i = 0; i < count - 1; ++i) total += sx(base[i]);
        RECT rc{};
        GetClientRect(list, &rc);
        const int listW = rc.right - rc.left;
        ListView_SetColumnWidth(list, count - 1,
                                std::max(sx(100), listW - total - sx(4)));
    };
    const int todayWidths[] = {158, 62, 120, 142, 126};
    const int historyWidths[] = {148, 86, 58, 142, 122, 50};
    const int statsWidths[] = {230, 140, 300};
    const int debtWidths[] = {130, 100, 100, 100};
    const int summaryTodayWidths[] = {110, 70, 180};
    applyWidths(m_listToday, todayWidths, 5);
    applyWidths(m_listHistory, historyWidths, 6);
    applyWidths(m_summaryStats, statsWidths, 3);
    applyWidths(m_summaryDebt, debtWidths, 4);
    applyWidths(m_summaryToday, summaryTodayWidths, 3);
}

void MainWindow::showTab(int index, bool focusTab) {
    index = std::clamp(index, 0, 2);
    if (m_tab) TabCtrl_SetCurSel(m_tab, index);
    const bool changed = index != m_tabIndex;
    m_tabIndex = index;
    updateTabVisibility();
    RedrawWindow(m_hwnd, nullptr, nullptr,
                 RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
    if (changed) refresh(true);
    if (focusTab) {
        if (m_tabIndex == 1 && m_histSearch) {
            SetFocus(m_histSearch);
        } else if (m_tabIndex == 0 && m_listToday) {
            SetFocus(m_listToday);
        } else if (m_tabIndex == 2 && m_summaryStats) {
            SetFocus(m_summaryStats);
        } else if (m_tab) {
            SetFocus(m_tab);
        }
    }
}

const JournalEntry *MainWindow::selectedEntry() const {
    int index = selectedRow();
    if (index < 0) return nullptr;
    return &m_rows[static_cast<size_t>(index)];
}

int MainWindow::selectedRow() const {
    HWND list = m_tabIndex == 1 ? m_listHistory : m_listToday;
    if (!list) return -1;
    int index = ListView_GetNextItem(list, -1, LVNI_SELECTED);
    if (index < 0 || index >= static_cast<int>(m_rows.size())) return -1;
    return index;
}

std::string MainWindow::statusFilterKey() const {
    int sel = 0;
    if (m_histStatus) {
        LRESULT value = SendMessageW(m_histStatus, CB_GETCURSEL, 0, 0);
        if (value != CB_ERR) sel = static_cast<int>(value);
    }
    if (sel >= 1 && sel <= 6) return std::string(kHistoryStatuses[sel - 1]);
    if (sel == 7) return "qada";
    return {};
}

int MainWindow::periodFilterDays() const {
    int sel = 0;
    if (m_histPeriod) {
        LRESULT value = SendMessageW(m_histPeriod, CB_GETCURSEL, 0, 0);
        if (value != CB_ERR) sel = static_cast<int>(value);
    }
    switch (sel) {
    case 1: return 1;
    case 2: return 7;
    case 3: return 30;
    case 4: return 90;
    case 5: return 365;
    default: return 0;
    }
}

void MainWindow::refreshWindowTitle() {
    if (!m_hwnd) return;
    std::wstring title = L"Salaat Journal";
    if (m_settings && !m_settings->city.empty()) {
        title += L" — " + wide(m_settings->city);
    }
    SetWindowTextW(m_hwnd, title.c_str());
}

void MainWindow::refresh(bool force) {
    if (!m_listToday || !m_listHistory || m_refreshing) return;

    const int64_t now = m_journal->nowEpoch();
    const double offset = m_settings->effectiveOffset();
    const CivilDate today = todayCivil(now, offset);
    const std::string todayKey = isoDate(today);

    std::vector<JournalEntry> rows;
    std::string search;
    int statusSel = 0;
    int periodSel = 0;
    size_t allHistoryCount = 0;
    if (m_tabIndex == 0) {
        if (m_settings->enabled) {
            std::vector<JournalEntry> yesterday =
                m_journal->yesterdayPending(today);
            rows.insert(rows.end(), yesterday.begin(), yesterday.end());
            std::vector<JournalEntry> todayEntries =
                m_journal->entriesFor(today);
            std::stable_sort(todayEntries.begin(), todayEntries.end(),
                             [](const JournalEntry &a, const JournalEntry &b) {
                                 if (a.qada != b.qada) return !a.qada;
                                 return prayerIndex(a.prayer)
                                     < prayerIndex(b.prayer);
                             });
            rows.insert(rows.end(), todayEntries.begin(), todayEntries.end());
        }
    } else if (m_tabIndex == 1) {
        search = utf8(windowText(m_histSearch));
        statusSel = m_histStatus
            ? static_cast<int>(SendMessageW(m_histStatus, CB_GETCURSEL, 0, 0))
            : 0;
        if (statusSel < 0) statusSel = 0;
        periodSel = m_histPeriod
            ? static_cast<int>(SendMessageW(m_histPeriod, CB_GETCURSEL, 0, 0))
            : 0;
        if (periodSel < 0) periodSel = 0;
        std::vector<JournalEntry> all = m_journal->history(search);
        allHistoryCount = m_journal->allEntries().size();
        const std::string statusKey = statusFilterKey();
        const int days = periodFilterDays();
        const std::string cutoff = days > 0
            ? isoDate(addDays(today, -(days - 1))) : std::string();
        for (const JournalEntry &entry : all) {
            if (!statusKey.empty()) {
                if (statusKey == "qada") {
                    if (!entry.qada) continue;
                } else {
                    if (entry.qada || entry.status != statusKey) continue;
                }
            }
            if (days > 0) {
                if (days == 1) {
                    if (entry.date != todayKey) continue;
                } else if (entry.date < cutoff) {
                    continue;
                }
            }
            rows.push_back(entry);
        }
    }

    std::string signature = std::to_string(m_tabIndex) + "|" + todayKey + "|"
        + m_settings->city + "|" + std::to_string(m_settings->enabled) + "|"
        + (m_engine->loaded() ? "1" : "0") + "|" + uiLanguageCode();
    for (int i = 0; i < 6; ++i) {
        signature += "|" + std::to_string(m_journal->qadaDebt(i));
    }
    if (m_tabIndex == 1) {
        signature += "|" + search + "|" + std::to_string(statusSel) + "|"
            + std::to_string(periodSel);
    }
    for (const JournalEntry &entry : rows) {
        signature += "|" + entry.id + ":" + entry.status + ":"
            + entry.confirmedAt + ":"
            + std::to_string(entry.start) + ":" + std::to_string(entry.notify)
            + ":" + std::to_string(entry.deadline) + ":"
            + (entry.qada ? "q" : "-");
    }

    const bool rowsChanged = force || signature != m_signature;
    if (rowsChanged) {
        m_signature = signature;

        HWND list = m_tabIndex == 1 ? m_listHistory : m_listToday;
        int previousIndex = -1;
        if (!m_selectedId.empty()) {
            for (size_t i = 0; i < rows.size(); ++i) {
                if (rows[i].id == m_selectedId) {
                    previousIndex = static_cast<int>(i);
                    break;
                }
            }
        }
        m_rows = std::move(rows);
        m_refreshing = true;

        clearList(list);
        const int dpi = m_dpi;
        auto sc = [dpi](int px) { return MulDiv(px, dpi, 96); };
        if (m_tabIndex == 1) {
            addListColumn(list, 0, tr(L"Молитва", L"Prayer").c_str(),
                          sc(148));
            addListColumn(list, 1, tr(L"Дата", L"Date").c_str(), sc(86));
            addListColumn(list, 2, tr(L"Время", L"Time").c_str(), sc(58));
            addListColumn(list, 3, tr(L"Статус", L"Status").c_str(), sc(142));
            addListColumn(list, 4, tr(L"Отмечено", L"Marked").c_str(),
                          sc(122));
            addListColumn(list, 5, tr(L"Када", L"Qada").c_str(), sc(50));
        } else {
            addListColumn(list, 0, tr(L"Молитва", L"Prayer").c_str(),
                          sc(158));
            addListColumn(list, 1, tr(L"Время", L"Time").c_str(), sc(62));
            addListColumn(list, 2, tr(L"Окно", L"Window").c_str(), sc(120));
            addListColumn(list, 3, tr(L"Статус", L"Status").c_str(), sc(142));
            addListColumn(list, 4, tr(L"Отмечено", L"Marked").c_str(),
                          sc(126));
        }

        for (size_t i = 0; i < m_rows.size(); ++i) {
            const JournalEntry &entry = m_rows[i];
            const int index = prayerIndex(entry.prayer);
            std::wstring prayer = prayerName(index);
            if (entry.qada) prayer += tr(L" (када)", L" (qada)");
            if (m_tabIndex == 0 && !entry.qada && entry.date != todayKey) {
                prayer += tr(L" (вчера)", L" (yesterday)");
            }

            std::wstring timeText = L"—";
            std::wstring windowTextStr = L"—";
            if (!entry.qada && entry.start > 0) {
                if (!scheduledHm(entry.scheduled, timeText)) {
                    const int64_t shown = m_journal->displayEpoch(entry);
                    if (shown > 0) {
                        timeText = formatTimeHM(shown, offset);
                    }
                }
                int64_t deadline = entry.deadline;
                if (index == 5 && deadline <= 0) deadline = entry.start;
                if (entry.start > 0 && deadline > 0) {
                    std::wstring startHm;
                    if (!scheduledHm(entry.scheduled, startHm)) {
                        startHm = formatTimeHM(entry.start, offset);
                    }
                    std::wstring endHm;
                    if (!scheduledHm(entry.scheduledDeadline, endHm)) {
                        endHm = formatTimeHM(deadline, offset);
                    }
                    windowTextStr = startHm + L"–" + endHm;
                }
            }
            const std::wstring status = statusForDisplay(entry);
            const std::wstring confirmed = prettyConfirmed(entry.confirmedAt);

            if (m_tabIndex == 1) {
                addListRow(list, static_cast<int>(i),
                           {prayer, prettyDate(entry.date), timeText, status,
                            confirmed, entry.qada ? tr(L"Да", L"Yes")
                                                  : tr(L"Нет", L"No")});
            } else {
                addListRow(list, static_cast<int>(i),
                           {prayer, timeText, windowTextStr, status,
                            confirmed});
            }
        }
        updateColumnWidths();

        int selectIndex = previousIndex;
        if (selectIndex < 0) {
            for (size_t i = 0; i < m_rows.size(); ++i) {
                if (m_journal->isConfirmable(m_rows[i])) {
                    selectIndex = static_cast<int>(i);
                    break;
                }
            }
        }
        if (selectIndex < 0 && !m_rows.empty()) selectIndex = 0;
        if (selectIndex >= 0 && selectIndex < static_cast<int>(m_rows.size())) {
            ListView_SetItemState(list, selectIndex,
                                  LVIS_SELECTED | LVIS_FOCUSED,
                                  LVIS_SELECTED | LVIS_FOCUSED);
            ListView_EnsureVisible(list, selectIndex, FALSE);
            m_selectedId = m_rows[static_cast<size_t>(selectIndex)].id;
        } else {
            m_selectedId.clear();
        }
        m_refreshing = false;
        layout();
    }

    if (m_tabIndex == 1 && m_histCount) {
        std::wstring count = tr(L"Показано: ", L"Showing: ")
            + std::to_wstring(m_rows.size())
            + tr(L" из ", L" of ") + std::to_wstring(allHistoryCount);
        setControlText(m_histCount, count);
    }

    updateTodayHeader();
    if (m_tabIndex == 2 || force) {
        updateSummary(force || rowsChanged);
    }
    updateButtons();
    updateStatusBar();
    updateTrayTooltip();
    refreshWindowTitle();
}

void MainWindow::updateButtons() {
    const JournalEntry *entry = selectedEntry();
    const bool anyEntry = entry != nullptr;
    const bool confirm = entry && m_journal->isConfirmable(*entry);
    const bool skip = entry && entry->pending()
        && m_journal->nowEpoch() >= entry->start;
    const bool qada = m_settings->enabled;

    auto setEnabled = [this](int id, bool enabled) {
        if (HWND button = buttonForCommand(id)) {
            EnableWindow(button, enabled ? TRUE : FALSE);
        }
    };
    setEnabled(IDC_BTN_CONFIRM, confirm);
    setEnabled(IDC_BTN_SKIP, skip);
    setEnabled(IDC_BTN_EDIT, anyEntry);
    setEnabled(IDC_BTN_DELETE, anyEntry);
    setEnabled(IDC_BTN_QADA, qada);
    setEnabled(IDC_BTN_SETTINGS, true);
    setEnabled(IDC_BTN_EXPORT, true);
}

void MainWindow::updateStatusBar() {
    if (!m_status) return;
    RECT client{};
    GetClientRect(m_hwnd, &client);
    int width = client.right - client.left;
    (void)width;

    std::wstring left;
    if (!m_settings->enabled) {
        left = tr(L"Журнал отключён в параметрах",
                  L"Journal is disabled in Settings");
    } else {
        const int64_t now = m_journal->nowEpoch();
        const CivilDate today = todayCivil(now, m_settings->effectiveOffset());
        int total = 0;
        int done = 0;
        for (const JournalEntry &entry : m_journal->entriesFor(today)) {
            if (entry.qada) continue;
            ++total;
            if (entry.done()) ++done;
        }
        int64_t debtTotal = 0;
        for (int i = 0; i < 6; ++i) {
            if (m_journal->tracked(i)) debtTotal += m_journal->qadaDebt(i);
        }
        left = tr(L"Сегодня выполнено: ", L"Completed today: ")
            + std::to_wstring(done) + tr(L" из ", L" of ")
            + std::to_wstring(total);
        left += debtTotal > 0
            ? (tr(L". Долг када: ", L". Qada debt: ")
               + std::to_wstring(debtTotal))
            : tr(L". Долга када нет", L". No qada debt");
        const size_t pendingYesterday = m_journal->yesterdayPending(today).size();
        if (pendingYesterday > 0) {
            left += tr(L". Вчера ожидает: ", L". Pending from yesterday: ")
                + std::to_wstring(pendingYesterday);
        }
    }
    int part = -1;
    SendMessageW(m_status, SB_SETPARTS, 1,
                 reinterpret_cast<LPARAM>(&part));
    SendMessageW(m_status, SB_SETTEXTW, 0,
                 reinterpret_cast<LPARAM>(left.c_str()));
}

void MainWindow::notifyBalloon(const std::wstring &title,
                               const std::wstring &text) {
    if (!m_trayAdded) return;
    NOTIFYICONDATAW nid = m_nid;
    nid.uFlags = NIF_INFO;
    std::wcsncpy(nid.szInfoTitle, title.c_str(),
                 std::size(nid.szInfoTitle) - 1);
    nid.szInfoTitle[std::size(nid.szInfoTitle) - 1] = L'\0';
    std::wcsncpy(nid.szInfo, text.c_str(), std::size(nid.szInfo) - 1);
    nid.szInfo[std::size(nid.szInfo) - 1] = L'\0';
    nid.dwInfoFlags = NIIF_INFO;
    Shell_NotifyIconW(NIM_MODIFY, &nid);
}

void MainWindow::updateTrayTooltip() {
    if (!m_trayAdded) return;
    const TodayInfo model = computeTodayInfo();
    std::wstring tip = L"Salaat Journal";
    if (model.journalDisabled) {
        tip += tr(L" — журнал отключён", L" — journal disabled");
    } else if (model.engineMissing) {
        tip += tr(L" — расчёт времени недоступен",
                  L" — prayer-time calculation unavailable");
    } else if (model.hasPrayer && !model.primary.empty()) {
        tip += L" — " + model.primary;
    }
    if (tip.size() > 120) tip.resize(120);
    if (tip == m_lastTrayTip) return;
    m_lastTrayTip = tip;
    NOTIFYICONDATAW nid = m_nid;
    nid.uFlags = NIF_TIP;
    std::wcsncpy(nid.szTip, tip.c_str(), std::size(nid.szTip) - 1);
    nid.szTip[std::size(nid.szTip) - 1] = L'\0';
    Shell_NotifyIconW(NIM_MODIFY, &nid);
}

void MainWindow::checkReminders() {
    if (!m_settings->enabled || !m_journal) return;
    const bool firstCheck = !m_startupReminderChecked;
    m_startupReminderChecked = true;
    if (m_settings->notify) {
        if (firstCheck && !m_settings->notifyOnStartup) {
            // A prayer may already be in its window when the application
            // starts.  The setting suppresses only that initial reminder;
            // later windows still notify normally.
            const int64_t now = m_journal->nowEpoch();
            const CivilDate today =
                todayCivil(now, m_settings->effectiveOffset());
            std::vector<JournalEntry> candidates =
                m_journal->yesterdayPending(today);
            std::vector<JournalEntry> todayEntries =
                m_journal->entriesFor(today);
            candidates.insert(candidates.end(), todayEntries.begin(),
                              todayEntries.end());
            const int maxBeats =
                m_settings->repeatLimit > 0 ? m_settings->repeatLimit : 1;
            for (const JournalEntry &entry : candidates) {
                if (entry.qada || !entry.pending()) continue;
                if (now < entry.start || now >= entry.deadline) continue;
                ReminderBeat &beat = m_reminderBeats[entry.id];
                // Suppress only the initial balloon; allow later repeats up
                // to the configured limit.
                beat.beats = 1;
                beat.next = now
                    + std::max(1, m_settings->repeatMinutes) * 60;
                (void)maxBeats;
            }
        }
        const JournalEntry active = m_journal->activeReminder();
        if (!active.id.empty()) {
            ReminderBeat &beat = m_reminderBeats[active.id];
            const int64_t now = m_journal->nowEpoch();
            const int maxBeats =
                m_settings->repeatLimit > 0 ? m_settings->repeatLimit : 1;
            const bool due = beat.beats == 0
                || (m_settings->repeatMinutes > 0 && now >= beat.next
                    && beat.beats < maxBeats);
            if (due) {
                const int index = prayerIndex(active.prayer);
                const std::wstring title = tr(L"Время молитвы: ",
                                              L"Prayer time: ")
                    + prayerName(index);
                const std::wstring info = tr(
                    L"Подтвердите или пропустите выполнение в журнале. "
                    L"Окно до ",
                    L"Confirm or skip it in the journal. Window ends at ")
                    + formatTimeHM(active.deadline,
                                   m_settings->effectiveOffset()) + L".";
                notifyBalloon(title, info);
                ++beat.beats;
                beat.next = now
                    + std::max(1, m_settings->repeatMinutes) * 60;
                if (!active.notified) m_journal->markNotified(active.id);
            }
        }
    }
    checkQadaReminder();
}

void MainWindow::checkQadaReminder() {
    if (!m_settings->enabled || m_settings->qadaReminder <= 0) return;
    const JournalStats stats = m_journal->statistics();
    if (stats.totalQada <= 0) return;
    const int64_t now = m_journal->nowEpoch();
    const CivilDate today =
        todayCivil(now, m_settings->effectiveOffset());
    const std::string todayKey = isoDate(today);
    if (m_settings->lastQadaReminder == todayKey) return;
    CivilDate last{};
    bool due = false;
    if (m_settings->lastQadaReminder.empty()
        || !parseIsoToCivil(m_settings->lastQadaReminder, last)) {
        due = true;
    } else {
        const int64_t diff = daysFromCivil(
            static_cast<unsigned>(today.year),
            static_cast<unsigned>(today.month),
            static_cast<unsigned>(today.day))
            - daysFromCivil(static_cast<unsigned>(last.year),
                            static_cast<unsigned>(last.month),
                            static_cast<unsigned>(last.day));
        due = diff >= m_settings->qadaReminder;
    }
    if (!due) return;
    notifyBalloon(
        tr(L"Долг када", L"Qada debt"),
        tr(L"Осталось восполнить намазов: ",
           L"Prayers still to make up: ")
            + std::to_wstring(stats.totalQada)
            + tr(L". Откройте журнал, чтобы отметить выполненное.",
                 L". Open the journal to mark completed prayers."));
    const std::string previous = m_settings->lastQadaReminder;
    m_settings->lastQadaReminder = todayKey;
    std::wstring error;
    if (!m_settings->save(m_settingsPath, &error)) {
        m_settings->lastQadaReminder = previous;
        const std::wstring message = tr(
            L"Не удалось сохранить параметры:\n",
            L"Could not save settings:\n")
            + m_settingsPath + L"\n\n" + error;
        MessageBoxW(m_hwnd, message.c_str(), L"Salaat Journal",
                    MB_OK | MB_ICONERROR);
    }
}

void MainWindow::showTrayMenu() {
    HMENU menu = CreatePopupMenu();
    if (!menu) return;
    JournalEntry pending;
    const bool confirmable = findCurrentPending(pending, false);
    const bool skippable = findCurrentPending(pending, true);
    AppendMenuW(menu, MF_STRING, IDM_SHOW,
                tr(L"Открыть Salaat Journal", L"Open Salaat Journal").c_str());
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    const std::wstring confirmText =
        tr(L"Подтвердить текущую молитву", L"Confirm the current prayer");
    const std::wstring skipText =
        tr(L"Пропустить текущую молитву", L"Skip the current prayer");
    AppendMenuW(menu, MF_STRING | (confirmable ? MF_ENABLED : MF_GRAYED),
                IDM_CONFIRM, confirmText.c_str());
    AppendMenuW(menu, MF_STRING | (skippable ? MF_ENABLED : MF_GRAYED),
                IDM_SKIP, skipText.c_str());
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    const std::wstring qadaText = tr(L"Добавить запись када…",
                                     L"Add a qada record…");
    AppendMenuW(menu,
                MF_STRING | (m_settings->enabled ? MF_ENABLED : MF_GRAYED),
                IDM_QADA, qadaText.c_str());
    const std::wstring settingsText =
        tr(L"Параметры…", L"Settings…");
    AppendMenuW(menu, MF_STRING, IDM_SETTINGS, settingsText.c_str());
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    const std::wstring exitText = tr(L"Выход", L"Exit");
    AppendMenuW(menu, MF_STRING, IDM_EXIT, exitText.c_str());
    POINT point{};
    GetCursorPos(&point);
    SetForegroundWindow(m_hwnd);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, point.x, point.y,
                   0, m_hwnd, nullptr);
    PostMessageW(m_hwnd, WM_NULL, 0, 0);
    DestroyMenu(menu);
}

void MainWindow::showWindow() {
    m_hiddenToTray = false;
    ShowWindow(m_hwnd, SW_SHOWNORMAL);
    if (IsIconic(m_hwnd)) ShowWindow(m_hwnd, SW_RESTORE);
    SetForegroundWindow(m_hwnd);
}

bool MainWindow::findCurrentPending(JournalEntry &out, bool skippable) const {
    const int64_t now = m_journal->nowEpoch();
    const CivilDate today =
        todayCivil(now, m_settings->effectiveOffset());
    std::vector<JournalEntry> candidates = m_journal->yesterdayPending(today);
    std::vector<JournalEntry> todayEntries = m_journal->entriesFor(today);
    candidates.insert(candidates.end(), todayEntries.begin(), todayEntries.end());
    bool found = false;
    JournalEntry best;
    for (const JournalEntry &entry : candidates) {
        if (entry.qada || !entry.pending()) continue;
        if (now < entry.start || now >= entry.deadline) continue;
        if (skippable && now < entry.start) continue;
        if (!found || entry.start > best.start) {
            best = entry;
            found = true;
        }
    }
    if (found) out = best;
    return found;
}

void MainWindow::confirmCurrentPending() {
    JournalEntry entry;
    if (findCurrentPending(entry, false)) {
        if (m_journal->confirm(entry.id)) refresh(true);
        else reportJournalError();
    }
}

void MainWindow::skipCurrentPending() {
    JournalEntry entry;
    if (findCurrentPending(entry, true)) {
        if (m_journal->skip(entry.id)) refresh(true);
        else reportJournalError();
    }
}

void MainWindow::executeCommand(int id) {
    auto host = [this]() {
        DialogHost h;
        h.instance = m_instance;
        h.owner = m_hwnd;
        h.settings = m_settings;
        h.journal = m_journal;
        h.engine = m_engine;
        h.settingsPath = m_settingsPath;
        return h;
    };
    switch (id) {
    case IDC_BTN_CONFIRM:
    case IDM_CONFIRM:
        confirmSelected();
        break;
    case IDC_BTN_SKIP:
    case IDM_SKIP:
        skipSelected();
        break;
    case IDC_BTN_EDIT:
    case IDM_EDIT:
        showEditDialog();
        break;
    case IDC_BTN_DELETE:
    case IDM_DELETE:
        deleteSelected();
        break;
    case IDC_BTN_QADA:
    case IDM_MAKE_UP:
        makeUpSelected();
        break;
    case IDM_QADA:
        showQadaDialog();
        break;
    case IDC_BTN_SETTINGS:
    case IDM_SETTINGS:
        showSettingsDialog();
        break;
    case IDC_BTN_EXPORT:
    case IDM_EXPORT:
        exportCsv();
        break;
    case IDM_INITIAL_QADA:
        showInitialQadaDialog();
        break;
    case IDM_PRUNE:
        pruneHistory();
        break;
    case IDM_ABOUT:
        showAboutDialog(host());
        break;
    case IDM_REFRESH:
        if (!m_journal->tick()) reportJournalError();
        refresh(true);
        break;
    case IDM_TAB_TODAY:
        showTab(0, true);
        break;
    case IDM_TAB_HISTORY:
        showTab(1, true);
        break;
    case IDM_TAB_SUMMARY:
        showTab(2, true);
        break;
    case IDM_SEARCH:
        showTab(1, false);
        if (m_histSearch) {
            SetFocus(m_histSearch);
            SendMessageW(m_histSearch, EM_SETSEL, 0, -1);
        }
        break;
    case IDM_OPEN_DATA:
        openDataFolder();
        break;
    case IDM_PICK_CITY:
        pickCity();
        break;
    case IDM_SHOW:
        showWindow();
        break;
    case IDM_EXIT:
        m_exiting = true;
        DestroyWindow(m_hwnd);
        break;
    default:
        break;
    }
}

void MainWindow::confirmSelected() {
    const JournalEntry *entry = selectedEntry();
    if (!entry) return;
    if (m_journal->confirm(entry->id)) refresh(true);
    else reportJournalError();
}

void MainWindow::skipSelected() {
    const JournalEntry *entry = selectedEntry();
    if (!entry) return;
    if (m_journal->skip(entry->id)) refresh(true);
    else reportJournalError();
}

void MainWindow::makeUpSelected() {
    const JournalEntry *entry = selectedEntry();
    if (entry && !entry->qada) {
        if (entry->status == "missed" || entry->status == "skipped") {
            if (m_journal->markMadeUp(entry->id)) refresh(true);
            else reportJournalError();
            return;
        }
        if (entry->status == "made-up") return;
    }
    // No eligible row selected: keep the standalone qada-record dialog
    // available from the button as a fallback.
    showQadaDialog();
}

void MainWindow::deleteSelected() {
    const JournalEntry *selected = selectedEntry();
    if (!selected) return;
    const int prayer = prayerIndex(selected->prayer);
    const int64_t debtBefore = m_journal->qadaDebt(prayer);
    const int64_t debtAfter =
        m_journal->qadaDebtExcluding(selected->id, prayer);
    std::wstring question = tr(L"Удалить запись «", L"Delete entry “")
        + prayerName(prayer)
        + tr(L"» за ", L"” for ") + prettyDate(selected->date) + L"?";
    if (debtBefore != debtAfter) {
        question += tr(L"\n\nДолг када по этой молитве изменится: ",
                       L"\n\nQada debt for this prayer will change: ")
            + std::to_wstring(debtBefore) + L" → "
            + std::to_wstring(debtAfter) + L".";
    }
    if (MessageBoxW(m_hwnd, question.c_str(), L"Salaat Journal",
                    MB_YESNO | MB_ICONQUESTION) != IDYES) {
        return;
    }
    const bool removed = m_journal->removeEntry(selected->id);
    if (!removed) {
        reportJournalError();
        return;
    }
    m_selectedId.clear();
    refresh(true);
}

void MainWindow::pruneHistory() {
    const int days = m_settings->historyDays;
    if (days <= 0) {
        MessageBoxW(m_hwnd,
                    tr(L"Хранение истории не ограничено (0 дней в параметрах).",
                       L"History retention is unlimited (0 days in Settings).")
                        .c_str(),
                    L"Salaat Journal", MB_OK | MB_ICONINFORMATION);
        return;
    }
    std::wstring question = tr(L"Удалить записи старше последних ",
                               L"Delete records older than the last ")
        + std::to_wstring(days)
        + tr(L" дн.? Их пропущенные намазы будут перенесены в долг када.",
             L" days? Their missed prayers will be moved to qada debt.");
    if (MessageBoxW(m_hwnd, question.c_str(), L"Salaat Journal",
                    MB_YESNO | MB_ICONQUESTION) != IDYES) {
        return;
    }
    if (!m_journal->pruneHistory()) {
        if (!m_journal->lastError().empty()) {
            reportJournalError();
        } else {
            MessageBoxW(m_hwnd,
                        tr(L"Записей старше установленного срока хранения нет.",
                           L"There are no records older than the retention period.")
                            .c_str(),
                        L"Salaat Journal", MB_OK | MB_ICONINFORMATION);
        }
    }
    refresh(true);
}

void MainWindow::exportCsv() {
    const CivilDate today = todayCivil(
        m_journal->nowEpoch(), m_settings->effectiveOffset());
    wchar_t suggested[128];
    std::swprintf(suggested, std::size(suggested),
                  L"salaat-journal-%04d-%02d-%02d.csv", today.year,
                  today.month, today.day);
    wchar_t file[MAX_PATH * 2] = L"";
    std::wcsncpy(file, suggested, std::size(file) - 1);
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = m_hwnd;
    ofn.lpstrFilter =
        uiEnglish()
            ? L"CSV files (*.csv)\0*.csv\0All files (*.*)\0*.*\0"
            : L"CSV файлы (*.csv)\0*.csv\0Все файлы (*.*)\0*.*\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = static_cast<DWORD>(std::size(file));
    ofn.lpstrDefExt = L"csv";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_EXPLORER;
    if (!GetSaveFileNameW(&ofn)) return;
    if (!m_journal->exportCsv(file)) {
        MessageBoxW(m_hwnd,
                    tr(L"Не удалось записать CSV-файл.",
                       L"Could not write the CSV file.").c_str(),
                    tr(L"Экспорт", L"Export").c_str(),
                    MB_OK | MB_ICONERROR);
        return;
    }
    notifyBalloon(tr(L"Экспорт завершён", L"Export complete"),
                  tr(L"Журнал сохранён в CSV-файл.",
                     L"The journal was saved to a CSV file."));
}

void MainWindow::pickCity() {
    const AppSettings previous = *m_settings;
    if (pickCityInteractive(m_hwnd, m_instance, *m_settings)) {
        std::wstring error;
        if (!m_settings->save(m_settingsPath, &error)) {
            *m_settings = previous;
            const std::wstring message = tr(
                L"Не удалось сохранить параметры:\n",
                L"Could not save settings:\n")
                + m_settingsPath + L"\n\n" + error;
            MessageBoxW(m_hwnd, message.c_str(), L"Salaat Journal",
                        MB_OK | MB_ICONERROR);
            return;
        }
        if (!m_journal->tick()) reportJournalError();
        refresh(true);
    }
}

void MainWindow::openDataFolder() {
    const std::wstring folder = dataDirectory();
    HINSTANCE result = ShellExecuteW(m_hwnd, L"open", folder.c_str(), nullptr,
                                     nullptr, SW_SHOWNORMAL);
    if (reinterpret_cast<INT_PTR>(result) <= 32) {
        const std::wstring message = tr(
            L"Не удалось открыть папку данных:\n",
            L"Could not open the data folder:\n") + folder;
        MessageBoxW(m_hwnd, message.c_str(), L"Salaat Journal",
                    MB_OK | MB_ICONWARNING);
    }
}

void MainWindow::showSettingsDialog() {
    DialogHost h;
    h.instance = m_instance;
    h.owner = m_hwnd;
    h.settings = m_settings;
    h.journal = m_journal;
    h.engine = m_engine;
    h.settingsPath = m_settingsPath;
    const std::string previousLanguage = m_settings->language;
    ::showSettingsDialog(h);
    if (previousLanguage != m_settings->language) {
        applyLocalization();
        configureActionBar();
        layout();
    }
    refresh(true);
}

void MainWindow::showQadaDialog() {
    DialogHost h;
    h.instance = m_instance;
    h.owner = m_hwnd;
    h.settings = m_settings;
    h.journal = m_journal;
    h.engine = m_engine;
    h.settingsPath = m_settingsPath;
    if (::showQadaDialog(h)) refresh(true);
}

void MainWindow::showEditDialog() {
    const JournalEntry *entry = selectedEntry();
    if (!entry) return;
    const std::string id = entry->id;
    DialogHost h;
    h.instance = m_instance;
    h.owner = m_hwnd;
    h.settings = m_settings;
    h.journal = m_journal;
    h.engine = m_engine;
    h.settingsPath = m_settingsPath;
    if (::showEditDialog(h, id)) refresh(true);
}

void MainWindow::showInitialQadaDialog() {
    DialogHost h;
    h.instance = m_instance;
    h.owner = m_hwnd;
    h.settings = m_settings;
    h.journal = m_journal;
    h.engine = m_engine;
    h.settingsPath = m_settingsPath;
    if (::showInitialQadaDialog(h)) refresh(true);
}

bool MainWindow::saveSettingsWithFeedback() {
    if (!m_settings) return false;
    std::wstring error;
    if (m_settings->save(m_settingsPath, &error)) return true;
    const std::wstring message = tr(
        L"Не удалось сохранить параметры:\n",
        L"Could not save settings:\n")
        + m_settingsPath + L"\n\n" + error;
    MessageBoxW(m_hwnd, message.c_str(), L"Salaat Journal",
                MB_OK | MB_ICONERROR);
    return false;
}

void MainWindow::reportJournalError() {
    if (!m_journal) return;
    const std::wstring &error = m_journal->lastError();
    if (error.empty()) {
        m_lastReportedJournalError.clear();
        return;
    }
    if (error == m_lastReportedJournalError) return;
    m_lastReportedJournalError = error;
    MessageBoxW(m_hwnd, error.c_str(), L"Salaat Journal",
                MB_OK | MB_ICONERROR);
}

void MainWindow::saveWindowState() {
    if (!m_hwnd || !m_settings) return;
    WINDOWPLACEMENT placement{};
    placement.length = sizeof(placement);
    if (GetWindowPlacement(m_hwnd, &placement)) {
        const RECT &normal = placement.rcNormalPosition;
        if (normal.right > normal.left && normal.bottom > normal.top) {
            const int width = normal.right - normal.left;
            const int height = normal.bottom - normal.top;
            const int dpi = m_dpi > 0 ? m_dpi : 96;
            if (MulDiv(width, 96, dpi) >= 720
                && MulDiv(height, 96, dpi) >= 500) {
                m_settings->windowX = MulDiv(normal.left, 96, dpi);
                m_settings->windowY = MulDiv(normal.top, 96, dpi);
                m_settings->windowW = MulDiv(width, 96, dpi);
                m_settings->windowH = MulDiv(height, 96, dpi);
                m_settings->windowSaved = true;
            }
        }
        m_settings->windowMaximized =
            placement.showCmd == SW_SHOWMAXIMIZED
            || (placement.flags & WPF_RESTORETOMAXIMIZED) != 0;
    }
    m_settings->activeTab = std::clamp(m_tabIndex, 0, 2);
    (void)saveSettingsWithFeedback();
}

// Today header ---------------------------------------------------------------
MainWindow::TodayInfo MainWindow::computeTodayInfo() const {
    TodayInfo info;
    const int64_t now = m_journal->nowEpoch();
    const double offset = m_settings->effectiveOffset();
    const CivilDate today = todayCivil(now, offset);
    info.dateLine = formatLongDate(today);
    info.hijriLine = formatHijri(today);
    info.locationLine = m_settings->city.empty()
        ? tr(L"Город не выбран", L"No city selected")
        : wide(m_settings->city);
    if (m_engine->loaded()) {
        const double qibla = m_engine->qiblaDegrees(*m_settings);
        if (qibla >= 0.0) {
            int degrees = static_cast<int>(std::lround(qibla));
            if (degrees < 0) degrees = 0;
            degrees %= 360;
            info.locationLine += tr(L" · Кибла: ", L" · Qibla: ")
                + std::to_wstring(degrees)
                + tr(L"° от севера", L"° from north");
        }
    }

    if (!m_settings->enabled) {
        info.journalDisabled = true;
        info.primary = tr(L"Журнал отключён", L"Journal is disabled");
        info.secondary = tr(
            L"Включите ведение журнала в меню «Сервис → Параметры…».",
            L"Enable journal tracking in Tools → Settings….");
        return info;
    }
    if (!m_engine->loaded()) {
        info.engineMissing = true;
        info.primary = tr(L"Расчёт времени молитв недоступен",
                          L"Prayer-time calculation is unavailable");
        info.secondary = tr(
            L"Переустановите программу или обратитесь к автору.",
            L"Reinstall the program or contact the author.");
        return info;
    }

    std::vector<JournalEntry> candidates = m_journal->yesterdayPending(today);
    std::vector<JournalEntry> todayEntries = m_journal->entriesFor(today);
    candidates.insert(candidates.end(), todayEntries.begin(), todayEntries.end());

    const JournalEntry *current = nullptr;
    const JournalEntry *next = nullptr;
    for (const JournalEntry &entry : candidates) {
        if (entry.qada || !entry.pending()) continue;
        if (now >= entry.start && now < entry.deadline) {
            if (!current || entry.start > current->start) current = &entry;
        } else if (entry.start > now) {
            if (!next || entry.start < next->start) next = &entry;
        }
    }

    if (current) {
        info.hasPrayer = true;
        info.current = true;
        info.prayerIndex = prayerIndex(current->prayer);
        info.primary = tr(L"Сейчас: ", L"Now: ")
            + prayerName(info.prayerIndex)
            + tr(L" — до ", L" — until ")
            + formatTimeHM(current->deadline, offset);
        const int64_t windowLen = current->deadline - current->start;
        info.progress = windowLen > 0
            ? std::clamp(static_cast<double>(now - current->start)
                             / static_cast<double>(windowLen), 0.0, 1.0)
            : 0.0;
        const int64_t shownStart = m_journal->displayEpoch(*current);
        info.secondary = tr(L"Осталось ", L"Remaining ")
            + formatCountdown(current->deadline - now)
            + tr(L" · окно ", L" · window ")
            + formatTimeHM(shownStart > 0 ? shownStart : current->start, offset)
            + L"–" + formatTimeHM(current->deadline, offset);
        return info;
    }
    if (next) {
        info.hasPrayer = true;
        info.current = false;
        info.prayerIndex = prayerIndex(next->prayer);
        info.primary = tr(L"Следующая молитва: ", L"Next prayer: ")
            + prayerName(info.prayerIndex)
            + tr(L" в ", L" at ")
            + formatTimeHM(
                m_journal->displayEpoch(*next) > 0
                    ? m_journal->displayEpoch(*next) : next->start, offset);
        info.secondary = tr(L"Начнётся через ", L"Starts in ")
            + formatCountdown(next->start - now);
        return info;
    }

    info.allDone = true;
    const CivilDate tomorrowDate = addDays(today, 1);
    const PrayerDay tomorrowDay = m_journal->windowsFor(tomorrowDate);
    const PrayerWindow &fajr = tomorrowDay.prayers[0];
    if (fajr.available && fajr.start > now) {
        info.hasPrayer = true;
        info.tomorrow = true;
        info.prayerIndex = 0;
        info.primary = tr(L"Следующая молитва: Фаджр завтра в ",
                          L"Next prayer: Fajr tomorrow at ")
            + formatTimeHM(fajr.start, offset);
        info.secondary = tr(
            L"Все молитвы на сегодня выполнены · до начала ",
            L"All prayers for today are complete · starts in ")
            + formatCountdown(fajr.start - now);
    } else {
        info.primary = tr(L"На сегодня всё", L"All done for today");
        info.secondary = tr(
            L"Все молитвы выполнены. Следующее окно появится завтра.",
            L"All prayers are complete. The next window opens tomorrow.");
    }
    return info;
}

void MainWindow::updateTodayHeader() {
    const TodayInfo info = computeTodayInfo();
    setControlText(m_todayPrimary, info.primary);
    setControlText(m_todaySecondary, info.secondary);
    setControlText(m_todayDate, info.dateLine);
    setControlText(m_todayHijri, info.hijriLine);
    setControlText(m_todayLocation, info.locationLine);
    if (m_todayProgress) {
        ShowWindow(m_todayProgress,
                   m_tabIndex == 0 && info.current ? SW_SHOW : SW_HIDE);
        if (info.current) {
            SendMessageW(m_todayProgress, PBM_SETPOS,
                         static_cast<WPARAM>(std::lround(info.progress * 1000.0)),
                         0);
        }
    }
}

void MainWindow::updateSummary(bool force) {
    if (!m_summaryStats || !m_summaryDebt || !m_summaryToday) return;

    const JournalStats st = m_journal->statistics();
    const int64_t now = m_journal->nowEpoch();
    const double offset = m_settings->effectiveOffset();
    const CivilDate today = todayCivil(now, offset);

    std::string signature = std::to_string(m_settings->enabled) + "|"
        + uiLanguageCode() + "|"
        + std::to_string(st.totalQada) + "|" + std::to_string(st.scheduledTotal)
        + "|" + std::to_string(st.pending) + "|" + std::to_string(st.confirmed)
        + "|" + std::to_string(st.autoCount) + "|" + std::to_string(st.skipped)
        + "|" + std::to_string(st.missed) + "|" + std::to_string(st.madeUp)
        + "|" + std::to_string(st.qadaEntries) + "|"
        + std::to_string(st.trackedDays) + "|" + std::to_string(st.perfectDays)
        + "|" + std::to_string(st.currentStreak) + "|"
        + std::to_string(st.longestStreak);
    for (int i = 0; i < 6; ++i) {
        signature += "|" + std::to_string(m_journal->tracked(i));
    }
    for (const JournalEntry &entry : m_journal->entriesFor(today)) {
        signature += "|" + entry.id + ":" + entry.status + ":"
            + std::to_string(m_journal->displayEpoch(entry));
    }
    if (!force && signature == m_summarySignature) return;
    m_summarySignature = signature;

    clearList(m_summaryStats);
    addListColumn(m_summaryStats, 0,
                  tr(L"Показатель", L"Metric").c_str(), sx(230));
    addListColumn(m_summaryStats, 1,
                  tr(L"Значение", L"Value").c_str(), sx(140));
    addListColumn(m_summaryStats, 2,
                  tr(L"Подробности", L"Details").c_str(), sx(300));

    const int doneTotal = st.confirmed + st.autoCount + st.madeUp;
    const int failedTotal = st.missed + st.skipped;
    int row = 0;
    addListRow(m_summaryStats, row++,
               {tr(L"Долг када", L"Qada debt"),
                std::to_wstring(st.totalQada),
                st.totalQada == 0
                    ? tr(L"долгов нет", L"no debt")
                    : tr(L"намазов к восполнению",
                         L"prayers to make up")});
    addListRow(m_summaryStats, row++,
               {tr(L"Выполнено", L"Completed"),
                std::to_wstring(doneTotal),
                tr(L"из ", L"of ") + std::to_wstring(st.scheduledTotal)
                    + tr(L" запланированных", L" scheduled")});
    addListRow(m_summaryStats, row++,
               {tr(L"Пропущено", L"Missed"),
                std::to_wstring(failedTotal),
                tr(L"просрочено ", L"missed overdue ")
                    + std::to_wstring(st.missed)
                    + tr(L", пропущено ", L", skipped ")
                    + std::to_wstring(st.skipped)});
    addListRow(m_summaryStats, row++,
               {tr(L"Серия", L"Streak"),
                std::to_wstring(st.currentStreak)
                    + tr(L" дн.", L" d"),
                tr(L"лучшая: ", L"best: ")
                    + std::to_wstring(st.longestStreak)
                    + tr(L" дн.", L" d")});
    addListRow(m_summaryStats, row++,
               {tr(L"Идеальных дней", L"Perfect days"),
                std::to_wstring(st.perfectDays),
                tr(L"из ", L"of ") + std::to_wstring(st.trackedDays)
                    + tr(L" отслеженных", L" tracked")});
    addListRow(m_summaryStats, row++,
               {tr(L"Ожидает подтверждения", L"Pending confirmation"),
                std::to_wstring(st.pending),
                tr(L"записей", L"entries")});
    addListRow(m_summaryStats, row++,
               {tr(L"Восполнено (када)", L"Made up (qada)"),
                std::to_wstring(st.qadaEntries),
                tr(L"записей када", L"qada entries")});
    addListRow(m_summaryStats, row++,
               {tr(L"Авто-отметок", L"Auto-completed"),
                std::to_wstring(st.autoCount),
                tr(L"закрыто автоматически", L"closed automatically")});

    clearList(m_summaryDebt);
    addListColumn(m_summaryDebt, 0, tr(L"Намаз", L"Prayer").c_str(),
                  sx(130));
    addListColumn(m_summaryDebt, 1, tr(L"Выполнено", L"Completed").c_str(),
                  sx(100));
    addListColumn(m_summaryDebt, 2, tr(L"Пропущено", L"Missed").c_str(),
                  sx(100));
    addListColumn(m_summaryDebt, 3, tr(L"Долг", L"Debt").c_str(), sx(100));
    for (int i = 0; i < 6; ++i) {
        const bool tracked = m_journal->tracked(i);
        addListRow(m_summaryDebt, i,
                   {prayerName(i),
                    tracked ? std::to_wstring(st.prayerDone[i]) : L"—",
                    tracked ? std::to_wstring(st.prayerMissed[i]) : L"—",
                    tracked ? std::to_wstring(m_journal->qadaDebt(i)) : L"—"});
    }

    clearList(m_summaryToday);
    addListColumn(m_summaryToday, 0, tr(L"Намаз", L"Prayer").c_str(),
                  sx(110));
    addListColumn(m_summaryToday, 1, tr(L"Время", L"Time").c_str(), sx(70));
    addListColumn(m_summaryToday, 2, tr(L"Статус", L"Status").c_str(),
                  sx(180));

    std::vector<JournalEntry> entries = m_journal->entriesFor(today);
    JournalEntry byPrayer[6];
    bool hasByPrayer[6] = {};
    for (const JournalEntry &entry : entries) {
        if (entry.qada) continue;
        const int index = prayerIndex(entry.prayer);
        if (index < 0 || index >= 6) continue;
        byPrayer[index] = entry;
        hasByPrayer[index] = true;
    }
    int todayRow = 0;
    if (!m_settings->enabled) {
        addListRow(m_summaryToday, todayRow++,
                   {L"—", L"—",
                    tr(L"Журнал отключён", L"Journal is disabled")});
    } else {
        for (int i = 0; i < 6; ++i) {
            if (!m_journal->tracked(i)) continue;
            if (!hasByPrayer[i]) {
                addListRow(m_summaryToday, todayRow++,
                           {prayerName(i), L"—",
                            tr(L"Нет записи", L"No entry")});
                continue;
            }
            std::wstring time = L"—";
            if (byPrayer[i].start > 0) {
                const int64_t shown = m_journal->displayEpoch(byPrayer[i]);
                if (shown > 0) time = formatTimeHM(shown, offset);
            }
            addListRow(m_summaryToday, todayRow++,
                       {prayerName(i), time, statusForDisplay(byPrayer[i])});
        }
    }
    updateColumnWidths();
}

LRESULT MainWindow::handleNotify(LPARAM lParam) {
    auto *header = reinterpret_cast<NMHDR *>(lParam);
    if (header->code == TTN_NEEDTEXTW) {
        auto *info = reinterpret_cast<NMTTDISPINFOW *>(lParam);
        const ToolDef *def = findTool(static_cast<int>(info->hdr.idFrom));
        if (def) {
            m_tooltipText = toolTip(*def);
            info->lpszText = const_cast<wchar_t *>(m_tooltipText.c_str());
            info->uFlags |= TTF_DI_SETITEM;
            return 0;
        }
    }
    if (header->hwndFrom == m_tab && header->code == TCN_SELCHANGE) {
        const int index = TabCtrl_GetCurSel(m_tab);
        if (index >= 0 && index != m_tabIndex) {
            m_tabIndex = std::clamp(index, 0, 2);
            updateTabVisibility();
            RedrawWindow(m_hwnd, nullptr, nullptr,
                         RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
            refresh(true);
        }
    } else if (header->hwndFrom == m_listToday
               || header->hwndFrom == m_listHistory) {
        HWND list = header->hwndFrom;
        if (header->code == LVN_ITEMCHANGED && !m_refreshing) {
            auto *changed = reinterpret_cast<NMLISTVIEW *>(lParam);
            if (changed->uChanged & LVIF_STATE) {
                const int selected = selectedRow();
                m_selectedId = selected >= 0
                    ? m_rows[static_cast<size_t>(selected)].id : std::string();
                updateButtons();
            }
        } else if (header->code == NM_DBLCLK) {
            const JournalEntry *entry = selectedEntry();
            if (!entry) return 0;
            if (list == m_listToday && m_journal->isConfirmable(*entry)) {
                confirmSelected();
            } else {
                showEditDialog();
            }
        }
    }
    return 0;
}

LRESULT MainWindow::handleMessage(UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_CREATE:
        return onCreate() ? 0 : -1;
    case WM_ERASEBKGND: {
        HDC dc = reinterpret_cast<HDC>(wParam);
        RECT rc{};
        GetClientRect(m_hwnd, &rc);
        FillRect(dc, &rc, GetSysColorBrush(COLOR_BTNFACE));
        return 1;
    }
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN: {
        HDC dc = reinterpret_cast<HDC>(wParam);
        HWND control = reinterpret_cast<HWND>(lParam);
        // Labels and group boxes on the tab pages sit on the white tab body;
        // everything else uses the system dialog face colour.
        const bool onPage = control == m_todayPrimary
            || control == m_todaySecondary
            || control == m_todayDate || control == m_todayHijri
            || control == m_todayLocation || control == m_histSearchLabel
            || control == m_histStatusLabel || control == m_histPeriodLabel
            || control == m_histCount || control == m_summaryStatsGroup
            || control == m_summaryDebtGroup || control == m_summaryTodayGroup;
        const int background = onPage ? COLOR_WINDOW : COLOR_BTNFACE;
        SetBkColor(dc, GetSysColor(background));
        SetTextColor(dc, GetSysColor(
            control && !IsWindowEnabled(control)
                ? COLOR_GRAYTEXT : COLOR_WINDOWTEXT));
        return reinterpret_cast<LRESULT>(GetSysColorBrush(background));
    }
    case WM_SIZE:
        onSize(LOWORD(lParam), HIWORD(lParam));
        return 0;
    case WM_GETMINMAXINFO: {
        auto *info = reinterpret_cast<MINMAXINFO *>(lParam);
        updateMinTrackSize();
        info->ptMinTrackSize.x = m_minTrackWidth;
        info->ptMinTrackSize.y = m_minTrackHeight;
        return 0;
    }
    case WM_TIMER:
        if (wParam == TIMER_ID) {
            const int64_t now = m_journal->nowEpoch();
            const int64_t minute = now / 60;
            if (m_lastMinute != minute) {
                m_lastMinute = minute;
                if (!m_journal->tick()) reportJournalError();
                checkReminders();
                refresh(false);
                updateButtons();
                m_lastReminderCheck = now;
            } else {
                if (IsWindowVisible(m_hwnd) && m_tabIndex == 0) {
                    updateTodayHeader();
                }
                if (now - m_lastReminderCheck >= 15) {
                    m_lastReminderCheck = now;
                    checkReminders();
                }
            }
        } else if (wParam == 2) {
            KillTimer(m_hwnd, 2);
            if (!m_refreshing) refresh(false);
        }
        return 0;
    case WM_COMMAND: {
        const int id = LOWORD(wParam);
        const int notification = HIWORD(wParam);
        if (id == IDC_HIST_SEARCH && notification == EN_CHANGE) {
            if (!m_refreshing) {
                SetTimer(m_hwnd, 2, 200, nullptr);
            }
            return 0;
        }
        if ((id == IDC_HIST_STATUS || id == IDC_HIST_PERIOD)
            && notification == CBN_SELCHANGE) {
            if (!m_refreshing) refresh(false);
            return 0;
        }
        bool isTool = false;
        for (const ToolDef &def : kToolDefs) {
            if (def.id == id) {
                isTool = true;
                break;
            }
        }
        if (isTool) {
            if (notification == BN_CLICKED) {
                executeCommand(id);
            }
            return 0;
        }
        if (id >= IDM_QADA && id <= IDM_SEARCH) {
            executeCommand(id);
            return 0;
        }
        break;
    }
    case WM_NOTIFY:
        return handleNotify(lParam);
    case WM_APP + 1:
        if (lParam == WM_LBUTTONUP || lParam == WM_LBUTTONDBLCLK) {
            showWindow();
        } else if (lParam == WM_RBUTTONUP || lParam == WM_CONTEXTMENU) {
            showTrayMenu();
        }
        return 0;
    case WM_CLOSE:
        if (m_settings->closeToTray && m_trayAdded && !m_exiting) {
            ShowWindow(m_hwnd, SW_HIDE);
            m_hiddenToTray = true;
            return 0;
        }
        m_exiting = true;
        DestroyWindow(m_hwnd);
        return 0;
    case WM_DESTROY:
        onDestroy();
        PostQuitMessage(0);
        return 0;
    default:
        if (message == showWindowMessage() && message != 0) {
            showWindow();
            return 0;
        }
        break;
    }
    return DefWindowProcW(m_hwnd, message, wParam, lParam);
}
