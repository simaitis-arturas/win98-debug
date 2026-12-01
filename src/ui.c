/* ui.c - DEVSCAN.EXE window: the scan as a list, worst first, and DEVSCAN.TXT
 * saved next to the program after every scan.
 *   DEVSCAN.EXE /report   scan, save DEVSCAN.TXT, exit (no window) */
#include <windows.h>
#include <commctrl.h>
#include "scan.h"

#define APP_NAME    "DevScan"
#define IDC_LIST    100
#define IDC_SUMMARY 101
#define IDC_RESCAN  102
#define IDC_OPEN    103
#define IDC_CLOSE   104
#define IDC_WORKING 105
#define IDC_ABSENT  106
#define IDC_SAVED   107

static HINSTANCE hinst;
static HWND main_wnd, list_wnd, summary_wnd, saved_wnd, chk_working, chk_absent;
static HWND btn_rescan, btn_open, btn_close;
static HFONT ui_font;
static struct scan_result res;
static int order[DEV_MAX], rows[DEV_MAX], nrows;
static char report_path[MAX_PATH];

/* ------------------------------------------------------------ the report */

static void to_file(void *ctx, const char *s)
{
    DWORD w;
    WriteFile(*(HANDLE *)ctx, s, (DWORD)lstrlenA(s), &w, 0);
}

static int save_report(void)
{
    HANDLE f;
    int i;
    GetModuleFileNameA(0, report_path, MAX_PATH);
    for (i = lstrlenA(report_path); i > 0 && report_path[i - 1] != '\\'; i--)
        ;
    lstrcpyA(report_path + i, "DEVSCAN.TXT");
    f = CreateFileA(report_path, GENERIC_WRITE, FILE_SHARE_READ, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
    if (f == INVALID_HANDLE_VALUE)
        return 0;
    report_write(&res, to_file, &f);
    CloseHandle(f);
    return 1;
}

struct textbuf { char *p; int len, cap; };

static void to_buf(void *ctx, const char *s)
{
    struct textbuf *b = ctx;
    int n = lstrlenA(s);
    if (b->len + n >= b->cap)
        n = b->cap - b->len - 1;
    if (n > 0) {
        CopyMemory(b->p + b->len, s, n);
        b->len += n;
        b->p[b->len] = 0;
    }
}

/* ------------------------------------------------------------ the list */

/* small round status dots: red = needs attention, yellow = check it,
 * green = fine, grey = not present */
static HIMAGELIST make_images(void)
{
    static const COLORREF colors[V_COUNT] = {
        RGB(220, 0, 0), RGB(220, 0, 0), RGB(220, 0, 0), RGB(128, 128, 128),
        RGB(230, 180, 0), RGB(230, 180, 0), RGB(0, 170, 0), RGB(170, 170, 170) };
    HIMAGELIST il = ImageList_Create(16, 16, ILC_COLOR | ILC_MASK, V_COUNT, 0);
    HDC screen = GetDC(0), dc = CreateCompatibleDC(screen);
    int v;
    for (v = 0; v < V_COUNT; v++) {
        HBITMAP color_bm = CreateCompatibleBitmap(screen, 16, 16), mask_bm = CreateBitmap(16, 16, 1, 1, 0);
        HBRUSH b = CreateSolidBrush(colors[v]);
        ICONINFO ii;
        HICON icon;
        SelectObject(dc, mask_bm);
        PatBlt(dc, 0, 0, 16, 16, WHITENESS);
        SelectObject(dc, GetStockObject(BLACK_BRUSH));
        SelectObject(dc, GetStockObject(BLACK_PEN));
        Ellipse(dc, 3, 3, 14, 14);
        SelectObject(dc, color_bm);
        PatBlt(dc, 0, 0, 16, 16, BLACKNESS);
        SelectObject(dc, b);
        Ellipse(dc, 3, 3, 14, 14);
        SelectObject(dc, GetStockObject(BLACK_BRUSH));
        ii.fIcon = TRUE;
        ii.xHotspot = ii.yHotspot = 0;
        ii.hbmMask = mask_bm;
        ii.hbmColor = color_bm;
        icon = CreateIconIndirect(&ii);
        ImageList_AddIcon(il, icon);
        DestroyIcon(icon);
        DeleteObject(b);
        DeleteObject(color_bm);
        DeleteObject(mask_bm);
    }
    DeleteDC(dc);
    ReleaseDC(0, screen);
    return il;
}

static const char *class_of(const struct dev *d)
{
    if (d->verdict == V_NO_DRIVER)
        return "Other devices";
    return d->cls_name[0] ? d->cls_name : d->cls[0] ? d->cls : "";
}

static void fill_list(void)
{
    int i, show_working = IsDlgButtonChecked(main_wnd, IDC_WORKING) == BST_CHECKED;
    int show_absent = IsDlgButtonChecked(main_wnd, IDC_ABSENT) == BST_CHECKED;
    LVITEMA it;
    SendMessageA(list_wnd, WM_SETREDRAW, FALSE, 0);
    SendMessageA(list_wnd, LVM_DELETEALLITEMS, 0, 0);
    nrows = 0;
    for (i = 0; i < res.count; i++) {
        struct dev *d = &res.devs[order[i]];
        char name[160];
        if (d->system || (d->present && d->cls_hidden && d->verdict == V_OK))
            continue;
        if ((d->verdict == V_OK && !show_working) || (d->verdict == V_ABSENT && !show_absent))
            continue;
        lstrcpynA(name, d->desc[0] ? d->desc : d->drv_desc[0] ? d->drv_desc : d->key, sizeof(name));
        ZeroMemory(&it, sizeof(it));
        it.mask = LVIF_TEXT | LVIF_IMAGE;
        it.iItem = nrows;
        it.iImage = d->verdict;
        it.pszText = (char *)dev_verdict_name(d->verdict);
        SendMessageA(list_wnd, LVM_INSERTITEMA, 0, (LPARAM)&it);
        it.mask = LVIF_TEXT;
        it.iSubItem = 1;
        it.pszText = name;
        SendMessageA(list_wnd, LVM_SETITEMTEXTA, nrows, (LPARAM)&it);
        it.iSubItem = 2;
        it.pszText = (char *)class_of(d);
        SendMessageA(list_wnd, LVM_SETITEMTEXTA, nrows, (LPARAM)&it);
        it.iSubItem = 3;
        it.pszText = d->verdict == V_OK ? (char *)(d->known ? d->known : "") : d->reason;
        SendMessageA(list_wnd, LVM_SETITEMTEXTA, nrows, (LPARAM)&it);
        rows[nrows++] = order[i];
    }
    SendMessageA(list_wnd, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(list_wnd, 0, TRUE);
}

static void show_summary(void)
{
    int counts[V_COUNT], shown, hidden, attention;
    char t[400];
    report_counts(&res, counts, &shown, &hidden);
    attention = counts[V_NO_DRIVER] + counts[V_PROBLEM] + counts[V_MISSING_FILE];
    wsprintfA(t, "%d devices: %d working, %d need a driver or have a problem "
                 "(%d no driver, %d with a problem, %d missing a file).\r\n"
                 "Also: %d with a basic driver, %d probably not needed, %d disabled, "
                 "%d not present, %d unused driver entries.",
              shown, counts[V_OK] + counts[V_GENERIC] + counts[V_UNNEEDED], attention,
              counts[V_NO_DRIVER], counts[V_PROBLEM], counts[V_MISSING_FILE],
              counts[V_GENERIC], counts[V_UNNEEDED], counts[V_DISABLED], counts[V_ABSENT],
              res.orphan_count);
    SetWindowTextA(summary_wnd, t);
}

static void rescan(void)
{
    char t[MAX_PATH + 40];
    HCURSOR old = SetCursor(LoadCursorA(0, (LPCSTR)IDC_WAIT));
    scan_devices(&res);
    report_order(&res, order);
    show_summary();
    fill_list();
    if (save_report())
        wsprintfA(t, "Report saved: %s", report_path);
    else
        lstrcpyA(t, "Could not save DEVSCAN.TXT next to the program (read-only disk?).");
    SetWindowTextA(saved_wnd, t);
    SetCursor(old);
}

static void details(void)
{
    static char text[4096];
    struct textbuf b;
    int i = (int)SendMessageA(list_wnd, LVM_GETNEXTITEM, (WPARAM)-1, LVNI_SELECTED);
    if (i < 0 || i >= nrows)
        return;
    b.p = text;
    b.len = 0;
    b.cap = sizeof(text);
    text[0] = 0;
    report_device(&res.devs[rows[i]], to_buf, &b);
    MessageBoxA(main_wnd, text, "Device details", MB_ICONINFORMATION);
}

/* ------------------------------------------------------------ window */

static HWND child(const char *cls, const char *text, DWORD style, int id)
{
    HWND c = CreateWindowExA(0, cls, text, WS_CHILD | WS_VISIBLE | style, 0, 0, 10, 10,
                             main_wnd, (HMENU)(INT_PTR)id, hinst, 0);
    SendMessageA(c, WM_SETFONT, (WPARAM)ui_font, 0);
    return c;
}

static void layout(int w, int h)
{
    MoveWindow(summary_wnd, 10, 8, w - 20, 32, TRUE);
    MoveWindow(list_wnd, 10, 44, w - 20, h - 44 - 70, TRUE);
    MoveWindow(chk_working, 10, h - 62, 170, 18, TRUE);
    MoveWindow(chk_absent, 190, h - 62, 220, 18, TRUE);
    MoveWindow(saved_wnd, 10, h - 38, w - 290, 30, TRUE);
    MoveWindow(btn_rescan, w - 270, h - 36, 80, 24, TRUE);
    MoveWindow(btn_open, w - 180, h - 36, 90, 24, TRUE);
    MoveWindow(btn_close, w - 85, h - 36, 75, 24, TRUE);
}

static void create_controls(void)
{
    LVCOLUMNA col;
    summary_wnd = child("STATIC", "Scanning...", SS_LEFT, IDC_SUMMARY);
    list_wnd = CreateWindowExA(WS_EX_CLIENTEDGE, WC_LISTVIEWA, "",
                               WS_CHILD | WS_VISIBLE | WS_TABSTOP | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
                               0, 0, 10, 10, main_wnd, (HMENU)IDC_LIST, hinst, 0);
    SendMessageA(list_wnd, WM_SETFONT, (WPARAM)ui_font, 0);
    SendMessageA(list_wnd, LVM_SETEXTENDEDLISTVIEWSTYLE, 0, LVS_EX_FULLROWSELECT);
    SendMessageA(list_wnd, LVM_SETIMAGELIST, LVSIL_SMALL, (LPARAM)make_images());
    ZeroMemory(&col, sizeof(col));
    col.mask = LVCF_TEXT | LVCF_WIDTH;
    col.pszText = "Status"; col.cx = 100;
    SendMessageA(list_wnd, LVM_INSERTCOLUMNA, 0, (LPARAM)&col);
    col.pszText = "Device"; col.cx = 220;
    SendMessageA(list_wnd, LVM_INSERTCOLUMNA, 1, (LPARAM)&col);
    col.pszText = "Class"; col.cx = 130;
    SendMessageA(list_wnd, LVM_INSERTCOLUMNA, 2, (LPARAM)&col);
    col.pszText = "Why / what it is"; col.cx = 300;
    SendMessageA(list_wnd, LVM_INSERTCOLUMNA, 3, (LPARAM)&col);
    chk_working = child("BUTTON", "Show working devices", BS_AUTOCHECKBOX | WS_TABSTOP, IDC_WORKING);
    chk_absent = child("BUTTON", "Show devices that are not present", BS_AUTOCHECKBOX | WS_TABSTOP, IDC_ABSENT);
    CheckDlgButton(main_wnd, IDC_WORKING, BST_CHECKED);
    saved_wnd = child("STATIC", "", SS_LEFT | SS_PATHELLIPSIS, IDC_SAVED);
    btn_rescan = child("BUTTON", "Refresh", WS_TABSTOP, IDC_RESCAN);
    btn_open = child("BUTTON", "Open report", WS_TABSTOP, IDC_OPEN);
    btn_close = child("BUTTON", "Close", WS_TABSTOP, IDC_CLOSE);
}

static LRESULT CALLBACK main_proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    switch (m) {
    case WM_SIZE:
        layout(LOWORD(l), HIWORD(l));
        return 0;
    case WM_GETMINMAXINFO:
        ((MINMAXINFO *)l)->ptMinTrackSize.x = 560;
        ((MINMAXINFO *)l)->ptMinTrackSize.y = 300;
        return 0;
    case WM_COMMAND:
        switch (LOWORD(w)) {
        case IDC_RESCAN: {
            HCURSOR old = SetCursor(LoadCursorA(0, (LPCSTR)IDC_WAIT));
            SetWindowTextA(saved_wnd, "Looking for hardware (like Device Manager's Refresh)...");
            if (scan_refresh_hardware())
                Sleep(3000);                /* let Windows add what it found */
            SetCursor(old);
            rescan();
            break;
        }
        case IDC_WORKING:
        case IDC_ABSENT: fill_list(); break;
        case IDC_OPEN: {
            char cmd[MAX_PATH + 16];
            wsprintfA(cmd, "notepad.exe %s", report_path);
            WinExec(cmd, SW_SHOWNORMAL);
            break;
        }
        case IDC_CLOSE: DestroyWindow(h); break;
        }
        return 0;
    case WM_NOTIFY:
        if (((NMHDR *)l)->idFrom == IDC_LIST && ((NMHDR *)l)->code == NM_DBLCLK)
            details();
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(h, m, w, l);
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmdline, int show)
{
    WNDCLASSEXA wc;
    MSG msg;
    RECT wa;
    const char *c = GetCommandLineA();
    (void)prev; (void)cmdline;
    hinst = inst;
    for (; *c; c++)
        if (c[0] == '/' && (c[1] | 32) == 'r' && (c[2] | 32) == 'e' && (c[3] | 32) == 'p') {
            scan_devices(&res);
            return save_report() ? 0 : 1;
        }

    InitCommonControls();
    ui_font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = main_proc;
    wc.hInstance = inst;
    wc.hIcon = LoadIconA(inst, MAKEINTRESOURCEA(1));
    wc.hCursor = LoadCursorA(0, (LPCSTR)IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = "DevScanMain";
    RegisterClassExA(&wc);
    SystemParametersInfoA(SPI_GETWORKAREA, 0, &wa, 0);
    {
        int w = 780, h = 500;
        if (w > wa.right - wa.left) w = wa.right - wa.left;
        if (h > wa.bottom - wa.top) h = wa.bottom - wa.top;
        main_wnd = CreateWindowExA(0, "DevScanMain", "DevScan - Device Manager scan", WS_OVERLAPPEDWINDOW,
                                   wa.left + (wa.right - wa.left - w) / 2, wa.top + (wa.bottom - wa.top - h) / 2,
                                   w, h, 0, 0, inst, 0);
    }
    create_controls();
    {
        RECT r;
        GetClientRect(main_wnd, &r);
        layout(r.right, r.bottom);
    }
    ShowWindow(main_wnd, show);
    UpdateWindow(main_wnd);
    rescan();
    while (GetMessageA(&msg, 0, 0, 0)) {
        if (!IsDialogMessageA(main_wnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
    }
    return 0;
}
