// astrlxz checker - native Win32 GUI, single-file, no external deps beyond
// user32/gdi32/dwmapi (all ship with Windows).
//
// Picks a length + character set (6 options), asks how many to generate,
// produces that many unique random strings. Uniqueness is tracked across
// the whole run (a global seen-set), so repeated generates never repeat
// a value you've already gotten, same as the web version this replaces.
//
// NOT BUILT OR TESTED: this sandbox has no Windows toolchain and no network
// access to fetch one (no cl.exe, no mingw-w64, no wine). Build it on your
// own machine with MSVC (see README.md / build.bat in this folder) and send
// me the compiler output if anything doesn't compile clean.

#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <dwmapi.h>
#include <string>
#include <vector>
#include <unordered_set>
#include <random>
#include <cwchar>
#include <cstdlib>

#pragma comment(lib, "dwmapi.lib")

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif

// ---------- palette ----------
// Black and simple. Purple is used in exactly one place: the title word
// "astrlxz". Everything else is black, dark gray, white or light gray.
#define COL_BG         RGB(8, 8, 8)
#define COL_PANEL      RGB(20, 20, 20)
#define COL_PURPLE     RGB(167, 139, 250)   // title word only
#define COL_TEXT       RGB(230, 230, 230)
#define COL_MUTED      RGB(150, 150, 150)
#define COL_SELECTED   RGB(42, 42, 42)
#define COL_ACCENT     RGB(32, 32, 32)
#define COL_LINE       RGB(210, 210, 210)
#define COL_ERROR      RGB(248, 113, 113)

// ---------- control IDs ----------
#define ID_TITLE          1
#define ID_SUBTITLE       2
#define ID_LABEL_LENGTH   3
#define ID_OPTIONS_LIST   4
#define ID_LABEL_COUNT    5
#define ID_COUNT_EDIT     6
#define ID_ERROR_STATIC   7
#define ID_GENERATE_BTN   8
#define ID_LABEL_RESULTS  9
#define ID_STATS_STATIC   10
#define ID_RESULTS_LIST   11

// ---------- option table ----------
struct OptionDef { int length; bool isChars; };

static const OptionDef g_options[6] = {
    {3, false},
    {4, false},
    {5, false},
    {3, true},
    {4, true},
    {5, true},
};

static const wchar_t* g_optionLines[6] = {
    L"1   3-letter          abc, xyz",
    L"2   4-letter          abcd, xyzx",
    L"3   5-letter          abcde, xyzxy",
    L"4   3-character       a1b, x9z",
    L"5   4-character       a1b2, x9zq",
    L"6   5-character       a1b2c, x9zq7",
};

static const wchar_t* LETTERS = L"abcdefghijklmnopqrstuvwxyz";
static const wchar_t* CHARS   = L"abcdefghijklmnopqrstuvwxyz0123456789";

// ---------- globals ----------
static HWND g_hTitle, g_hSubtitle, g_hLabelLength, g_hOptionsList;
static HWND g_hLabelCount, g_hCountEdit, g_hErrorStatic, g_hGenerateBtn;
static HWND g_hLabelResults, g_hStatsStatic, g_hResultsList;

static HFONT g_fontTitle, g_fontSub, g_fontBody, g_fontBold;
static HBRUSH g_brushBg, g_brushPanel, g_brushSelected, g_brushAccent, g_brushLine;

static std::unordered_set<std::wstring> g_seenAll; // every string ever generated this run
static size_t g_totalGenerated = 0;

// reveal-in-order state: results are computed all at once, then added to
// the results listbox one line at a time on a timer, instead of dumping
// the whole batch in at once.
#define TIMER_REVEAL 1
#define REVEAL_DELAY_MS 90
static std::vector<std::wstring> g_pendingResults;
static size_t g_revealIndex = 0;

// ---------- generation logic ----------
static unsigned long long PoolSize(int length, bool isChars) {
    unsigned long long base = isChars ? 36ULL : 26ULL;
    unsigned long long result = 1;
    for (int i = 0; i < length; i++) result *= base;
    return result;
}

struct GenResult {
    std::vector<std::wstring> items;
    unsigned long long target; // how many we tried for, after capping to pool size
};

static GenResult GenerateUnique(int count, int length, bool isChars) {
    const wchar_t* alphabet = isChars ? CHARS : LETTERS;
    size_t alphaLen = wcslen(alphabet);

    unsigned long long size = PoolSize(length, isChars);
    unsigned long long target = ((unsigned long long)count < size) ? (unsigned long long)count : size;

    static std::mt19937_64 rng(std::random_device{}());
    std::uniform_int_distribution<size_t> dist(0, alphaLen - 1);

    std::unordered_set<std::wstring> localSeen;
    std::vector<std::wstring> results;
    unsigned long long maxAttempts = target * 200ULL + 2000ULL;
    unsigned long long attempts = 0;

    while ((unsigned long long)results.size() < target && attempts < maxAttempts) {
        attempts++;
        std::wstring candidate;
        candidate.resize(length);
        for (int i = 0; i < length; i++) candidate[i] = alphabet[dist(rng)];
        if (localSeen.count(candidate) || g_seenAll.count(candidate)) continue;
        localSeen.insert(candidate);
        g_seenAll.insert(candidate);
        results.push_back(candidate);
    }

    GenResult gr;
    gr.items = std::move(results);
    gr.target = target;
    return gr;
}

// ---------- UI logic ----------
static void OnGenerate(HWND hwnd) {
    int selIndex = (int)SendMessageW(g_hOptionsList, LB_GETCURSEL, 0, 0);
    if (selIndex == LB_ERR) selIndex = 0;
    const OptionDef& opt = g_options[selIndex];

    wchar_t countBuf[16] = {0};
    GetWindowTextW(g_hCountEdit, countBuf, 16);

    if (wcslen(countBuf) == 0) {
        SetWindowTextW(g_hErrorStatic, L"Enter how many you want (at least 1).");
        return;
    }

    long count = wcstol(countBuf, nullptr, 10);
    if (count < 1) {
        SetWindowTextW(g_hErrorStatic, L"Enter how many you want (at least 1).");
        return;
    }
    if (count > 500) count = 500;

    unsigned long long size = PoolSize(opt.length, opt.isChars);
    GenResult gr = GenerateUnique((int)count, opt.length, opt.isChars);

    std::wstring errText;
    if ((unsigned long long)count > size) {
        wchar_t msg[200];
        swprintf(msg, 200,
            L"Only %llu possible combinations exist for this option; generating that many instead.",
            size);
        errText = msg;
    } else if ((unsigned long long)gr.items.size() < gr.target) {
        wchar_t msg[220];
        swprintf(msg, 220,
            L"Already generated enough unique values this run that only %zu of %ld new ones were available. Try a longer length for more room.",
            gr.items.size(), count);
        errText = msg;
    }
    SetWindowTextW(g_hErrorStatic, errText.c_str());

    // Stop any reveal still in progress from a previous click, clear the
    // list, then queue the new batch to appear one line at a time.
    KillTimer(hwnd, TIMER_REVEAL);
    SendMessageW(g_hResultsList, LB_RESETCONTENT, 0, 0);
    g_totalGenerated += gr.items.size();
    g_pendingResults = std::move(gr.items);
    g_revealIndex = 0;
    if (!g_pendingResults.empty()) {
        SetTimer(hwnd, TIMER_REVEAL, REVEAL_DELAY_MS, nullptr);
    }

    wchar_t stats[96];
    swprintf(stats, 96, L"generated: %zu    unique: %zu", g_totalGenerated, g_seenAll.size());
    SetWindowTextW(g_hStatsStatic, stats);
}

// ---------- window procedure ----------
static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: {
        HINSTANCE hInst = GetModuleHandleW(nullptr);

        g_fontTitle = CreateFontW(-34, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");
        g_fontSub = CreateFontW(-16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");
        g_fontBody = CreateFontW(-16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");
        g_fontBold = CreateFontW(-16, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");

        const int x = 16, w = 432;

        g_hTitle = CreateWindowExW(0, L"STATIC", L"astrlxz",
            WS_CHILD | WS_VISIBLE | SS_LEFT, x, 16, w, 40,
            hwnd, (HMENU)ID_TITLE, hInst, nullptr);
        SendMessageW(g_hTitle, WM_SETFONT, (WPARAM)g_fontTitle, TRUE);

        g_hSubtitle = CreateWindowExW(0, L"STATIC", L"checker  \u00B7  generator",
            WS_CHILD | WS_VISIBLE | SS_LEFT, x, 58, w, 20,
            hwnd, (HMENU)ID_SUBTITLE, hInst, nullptr);
        SendMessageW(g_hSubtitle, WM_SETFONT, (WPARAM)g_fontSub, TRUE);

        g_hLabelLength = CreateWindowExW(0, L"STATIC", L"LENGTH & TYPE",
            WS_CHILD | WS_VISIBLE | SS_LEFT, x, 96, w, 18,
            hwnd, (HMENU)ID_LABEL_LENGTH, hInst, nullptr);
        SendMessageW(g_hLabelLength, WM_SETFONT, (WPARAM)g_fontSub, TRUE);

        g_hOptionsList = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", nullptr,
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS |
            LBS_NOTIFY | LBS_NOINTEGRALHEIGHT,
            x, 118, w, 168, hwnd, (HMENU)ID_OPTIONS_LIST, hInst, nullptr);
        SendMessageW(g_hOptionsList, WM_SETFONT, (WPARAM)g_fontBody, TRUE);
        for (int i = 0; i < 6; i++)
            SendMessageW(g_hOptionsList, LB_ADDSTRING, 0, (LPARAM)g_optionLines[i]);
        SendMessageW(g_hOptionsList, LB_SETCURSEL, 0, 0);

        g_hLabelCount = CreateWindowExW(0, L"STATIC", L"how many do you want? (1-500)",
            WS_CHILD | WS_VISIBLE | SS_LEFT, x, 300, w, 18,
            hwnd, (HMENU)ID_LABEL_COUNT, hInst, nullptr);
        SendMessageW(g_hLabelCount, WM_SETFONT, (WPARAM)g_fontSub, TRUE);

        g_hCountEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_LEFT | ES_AUTOHSCROLL | ES_NUMBER,
            x, 322, w, 28, hwnd, (HMENU)ID_COUNT_EDIT, hInst, nullptr);
        SendMessageW(g_hCountEdit, WM_SETFONT, (WPARAM)g_fontBody, TRUE);
        SendMessageW(g_hCountEdit, EM_SETLIMITTEXT, 3, 0);

        g_hErrorStatic = CreateWindowExW(0, L"STATIC", L"",
            WS_CHILD | WS_VISIBLE | SS_LEFT, x, 354, w, 18,
            hwnd, (HMENU)ID_ERROR_STATIC, hInst, nullptr);
        SendMessageW(g_hErrorStatic, WM_SETFONT, (WPARAM)g_fontSub, TRUE);

        g_hGenerateBtn = CreateWindowExW(0, L"BUTTON", L"GENERATE",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
            x, 378, w, 42, hwnd, (HMENU)ID_GENERATE_BTN, hInst, nullptr);

        g_hLabelResults = CreateWindowExW(0, L"STATIC", L"RESULTS",
            WS_CHILD | WS_VISIBLE | SS_LEFT, x, 434, w, 18,
            hwnd, (HMENU)ID_LABEL_RESULTS, hInst, nullptr);
        SendMessageW(g_hLabelResults, WM_SETFONT, (WPARAM)g_fontSub, TRUE);

        g_hStatsStatic = CreateWindowExW(0, L"STATIC", L"generated: 0    unique: 0",
            WS_CHILD | WS_VISIBLE | SS_LEFT, x, 456, w, 18,
            hwnd, (HMENU)ID_STATS_STATIC, hInst, nullptr);
        SendMessageW(g_hStatsStatic, WM_SETFONT, (WPARAM)g_fontBody, TRUE);

        g_hResultsList = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", nullptr,
            WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_HASSTRINGS | LBS_NOSEL | LBS_NOINTEGRALHEIGHT,
            x, 478, w, 200, hwnd, (HMENU)ID_RESULTS_LIST, hInst, nullptr);
        SendMessageW(g_hResultsList, WM_SETFONT, (WPARAM)g_fontBody, TRUE);

        return 0;
    }

    case WM_COMMAND: {
        if (HIWORD(wParam) == BN_CLICKED && LOWORD(wParam) == ID_GENERATE_BTN) {
            OnGenerate(hwnd);
            return 0;
        }
        if (HIWORD(wParam) == LBN_SELCHANGE && LOWORD(wParam) == ID_OPTIONS_LIST) {
            SetWindowTextW(g_hErrorStatic, L"");
            return 0;
        }
        break;
    }

    case WM_TIMER: {
        if (wParam == TIMER_REVEAL) {
            if (g_revealIndex < g_pendingResults.size()) {
                wchar_t line[64];
                swprintf(line, 64, L"%3zu.  %s", g_revealIndex + 1, g_pendingResults[g_revealIndex].c_str());
                SendMessageW(g_hResultsList, LB_ADDSTRING, 0, (LPARAM)line);
                g_revealIndex++;
            }
            if (g_revealIndex >= g_pendingResults.size()) {
                KillTimer(hwnd, TIMER_REVEAL);
            }
        }
        return 0;
    }

    case WM_MEASUREITEM: {
        MEASUREITEMSTRUCT* mis = (MEASUREITEMSTRUCT*)lParam;
        if (mis->CtlID == ID_OPTIONS_LIST) {
            mis->itemHeight = 28;
            return TRUE;
        }
        break;
    }

    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* dis = (DRAWITEMSTRUCT*)lParam;

        if (dis->CtlID == ID_OPTIONS_LIST) {
            wchar_t buf[128] = {0};
            if ((int)dis->itemID >= 0)
                SendMessageW(dis->hwndItem, LB_GETTEXT, dis->itemID, (LPARAM)buf);

            bool selected = (dis->itemState & ODS_SELECTED) != 0;
            FillRect(dis->hDC, &dis->rcItem, selected ? g_brushSelected : g_brushPanel);

            if (selected) {
                RECT accentRect = dis->rcItem;
                accentRect.right = accentRect.left + 3;
                FillRect(dis->hDC, &accentRect, g_brushLine);
            }

            SetBkMode(dis->hDC, TRANSPARENT);
            SetTextColor(dis->hDC, COL_TEXT);
            SelectObject(dis->hDC, g_fontBody);

            RECT textRect = dis->rcItem;
            textRect.left += 10;
            DrawTextW(dis->hDC, buf, -1, &textRect, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
            return TRUE;
        }

        if (dis->CtlID == ID_GENERATE_BTN) {
            FillRect(dis->hDC, &dis->rcItem, g_brushAccent);
            FrameRect(dis->hDC, &dis->rcItem, g_brushLine);
            SetBkMode(dis->hDC, TRANSPARENT);
            SetTextColor(dis->hDC, RGB(255, 255, 255));
            SelectObject(dis->hDC, g_fontBold);
            RECT r = dis->rcItem;
            DrawTextW(dis->hDC, L"GENERATE", -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            return TRUE;
        }
        break;
    }

    case WM_CTLCOLORSTATIC: {
        HDC hdc = (HDC)wParam;
        HWND hCtl = (HWND)lParam;
        int id = GetDlgCtrlID(hCtl);
        SetBkMode(hdc, TRANSPARENT);
        switch (id) {
            case ID_TITLE:        SetTextColor(hdc, COL_PURPLE); break;
            case ID_ERROR_STATIC: SetTextColor(hdc, COL_ERROR);     break;
            case ID_STATS_STATIC: SetTextColor(hdc, COL_TEXT);      break;
            default:               SetTextColor(hdc, COL_MUTED);     break;
        }
        return (INT_PTR)g_brushBg;
    }

    case WM_CTLCOLOREDIT: {
        HDC hdc = (HDC)wParam;
        SetBkMode(hdc, OPAQUE);
        SetBkColor(hdc, COL_PANEL);
        SetTextColor(hdc, COL_TEXT);
        return (INT_PTR)g_brushPanel;
    }

    case WM_CTLCOLORLISTBOX: {
        HDC hdc = (HDC)wParam;
        SetBkMode(hdc, OPAQUE);
        SetBkColor(hdc, COL_PANEL);
        SetTextColor(hdc, COL_TEXT);
        return (INT_PTR)g_brushPanel;
    }

    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;

    case WM_DESTROY:
        KillTimer(hwnd, TIMER_REVEAL);
        if (g_fontTitle) DeleteObject(g_fontTitle);
        if (g_fontSub)   DeleteObject(g_fontSub);
        if (g_fontBody)  DeleteObject(g_fontBody);
        if (g_fontBold)  DeleteObject(g_fontBold);
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int nCmdShow) {
    g_brushBg          = CreateSolidBrush(COL_BG);
    g_brushPanel        = CreateSolidBrush(COL_PANEL);
    g_brushSelected      = CreateSolidBrush(COL_SELECTED);
    g_brushAccent        = CreateSolidBrush(COL_ACCENT);
    g_brushLine          = CreateSolidBrush(COL_LINE);

    const wchar_t CLASS_NAME[] = L"AstrlxzCheckerWndClass";

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wc.hbrBackground = g_brushBg;
    wc.lpszClassName = CLASS_NAME;

    if (!RegisterClassExW(&wc)) return 0;

    RECT rect = {0, 0, 464, 702};
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    AdjustWindowRect(&rect, style, FALSE);

    HWND hwnd = CreateWindowExW(0, CLASS_NAME, L"astrlxz checker", style,
        CW_USEDEFAULT, CW_USEDEFAULT,
        rect.right - rect.left, rect.bottom - rect.top,
        nullptr, nullptr, hInstance, nullptr);

    if (!hwnd) return 0;

    BOOL darkMode = TRUE;
    DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &darkMode, sizeof(darkMode));

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    DeleteObject(g_brushBg);
    DeleteObject(g_brushPanel);
    DeleteObject(g_brushSelected);
    DeleteObject(g_brushAccent);
    DeleteObject(g_brushLine);

    return (int)msg.wParam;
}
