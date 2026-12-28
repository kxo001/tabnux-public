/* แถบงานและเมนูเริ่มของ Tabnux (รวมอยู่ใน tabdesk.exe) */

#define PH 40                   /* ความสูงแถบงาน */
#define SW_ 560                 /* ขนาดเมนูเริ่ม */
#define SH_ 450
#define SIDE 170
#define TILE_W 96
#define TILE_H 84
#define MAXAPP 120
#define MAXWIN 24

enum { FAV, ALL, PROGRAMS, ACCESSORIES, SYSTEM, PLACES, NCAT };
static const wchar_t *cats[NCAT] = {L"Favorites", L"All Applications", L"Programs",
                                    L"Accessories", L"System", L"Places"};

typedef struct {
    wchar_t name[80], path[MAX_PATH], args[MAX_PATH];
    HICON icon;
    int cat, fav;
} App;

static App apps[MAXAPP];
static int napps, category, scroll, hot = -1;
static wchar_t query[40];
static HWND panel, start;
static DWORD start_closed;
static HFONT bold;

static HWND wins[MAXWIN];
static int nwins;
static int pin_app[3], npins;

static HICON icon_of(const wchar_t *path) {
    wchar_t target[MAX_PATH];
    HICON icon = NULL;
    SHFILEINFOW info = {0};
    resolve(path, target);
    if (!lstrcmpiW(ext(target), L".exe")) ExtractIconExW(target, 0, &icon, NULL, 1);
    if (!icon) {
        SHGetFileInfoW(target, 0, &info, sizeof info, SHGFI_ICON | SHGFI_LARGEICON);
        icon = info.hIcon;
    }
    return icon;
}

static void add_app(const wchar_t *name, const wchar_t *path, const wchar_t *args, int cat, int fav) {
    if (napps >= MAXAPP || GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES) return;
    for (int i = 0; i < napps; i++)
        if (!lstrcmpiW(apps[i].name, name)) return;
    App *a = &apps[napps++];
    lstrcpynW(a->name, name, 80);
    lstrcpynW(a->path, path, MAX_PATH);
    lstrcpynW(a->args, args, MAX_PATH);
    a->icon = icon_of(path);
    a->cat = cat;
    a->fav = fav;
}

/* โปรแกรมที่ผู้ใช้ติดตั้งเอง จะมีทางลัดอยู่ใน Start Menu */
static void installed(const wchar_t *dir, int depth) {
    wchar_t pattern[MAX_PATH], path[MAX_PATH], name[MAX_PATH];
    WIN32_FIND_DATAW f;
    _snwprintf(pattern, MAX_PATH, L"%s\\*", dir);
    HANDLE find = FindFirstFileW(pattern, &f);
    if (find == INVALID_HANDLE_VALUE) return;
    do {
        if (f.cFileName[0] == L'.') continue;
        _snwprintf(path, MAX_PATH, L"%s\\%s", dir, f.cFileName);
        if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (depth < 3) installed(path, depth + 1);
        } else if (!lstrcmpiW(ext(f.cFileName), L".lnk")) {
            lstrcpyW(name, f.cFileName);
            name[lstrlenW(name) - 4] = 0;
            if (!StrStrIW(name, L"uninstall") && !StrStrIW(name, L"readme") && !StrStrIW(name, L"help"))
                add_app(name, path, L"", PROGRAMS, 1);
        }
    } while (FindNextFileW(find, &f));
    FindClose(find);
}

static void load_apps(void) {
    wchar_t dir[MAX_PATH];
    for (int i = 0; i < napps; i++) if (apps[i].icon) DestroyIcon(apps[i].icon);
    napps = 0;
    add_app(L"Files", L"C:\\windows\\system32\\winefile.exe", L"C:\\", SYSTEM, 1);
    add_app(L"Google Chrome", L"C:\\Chrome\\chrome.exe",
            L"--no-sandbox --disable-gpu --no-first-run --hide-crash-restore-bubble --in-process-gpu "
            L"--renderer-process-limit=1 --disable-extensions --disable-background-networking "
            L"--process-per-site --disable-site-isolation-trials --disable-breakpad --disable-features=IsolateOrigins,site-per-process,AudioServiceOutOfProcess,StorageServiceOutOfProcess --enable-features=NetworkServiceInProcess2", PROGRAMS, 1);
    add_app(L"Notepad", L"C:\\windows\\system32\\notepad.exe", L"", ACCESSORIES, 1);
    add_app(L"Terminal", L"C:\\windows\\system32\\cmd.exe", L"", ACCESSORIES, 1);
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_PROGRAMS, NULL, 0, dir))) installed(dir, 0);
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_COMMON_PROGRAMS, NULL, 0, dir))) installed(dir, 0);
    add_app(L"Task Manager", L"C:\\windows\\system32\\taskmgr.exe", L"", SYSTEM, 0);
    add_app(L"Control Panel", L"C:\\windows\\system32\\control.exe", L"", SYSTEM, 0);
    add_app(L"Registry Editor", L"C:\\windows\\regedit.exe", L"", SYSTEM, 0);
    add_app(L"Wine Settings", L"C:\\windows\\system32\\winecfg.exe", L"", SYSTEM, 0);
    add_app(L"Downloads", L"D:\\", L"", PLACES, 0);
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_PERSONAL, NULL, 0, dir))) add_app(L"Documents", dir, L"", PLACES, 0);
    add_app(L"Local Disk (C:)", L"C:\\", L"", PLACES, 0);
}

static void launch(const App *a) {
    DWORD attr = GetFileAttributesW(a->path);
    if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY))
        ShellExecuteW(desk, NULL, L"winefile.exe", a->path, NULL, SW_SHOWNORMAL);
    else if ((INT_PTR)ShellExecuteW(desk, NULL, a->path, a->args, NULL, SW_SHOWNORMAL) <= 32)
        fail(L"Cannot open this program.");
}

/* ---------- เมนูเริ่ม ---------- */

static int shown(int *out) {
    int n = 0;
    for (int i = 0; i < napps; i++) {
        App *a = &apps[i];
        if (query[0] ? !StrStrIW(a->name, query)
                     : category == FAV ? !a->fav : category != ALL && a->cat != category) continue;
        out[n++] = i;
    }
    return n;
}

static void tile(int n, RECT *r) {
    int cols = (SW_ - SIDE - 8) / TILE_W;
    r->left = SIDE + 4 + (n % cols) * TILE_W;
    r->top = 56 + (n / cols - scroll) * TILE_H;
    r->right = r->left + TILE_W;
    r->bottom = r->top + TILE_H;
}

/* 0.. = แอป, 200.. = หมวด, 300 = Files, 301 = Shut Down */
static int start_hit(int x, int y) {
    if (y >= SH_ - 44) {
        if (x >= SW_ - 130) return 301;
        if (x < 110) return 300;
        return -1;
    }
    if (y < 56) return -1;
    if (x < SIDE) {
        int c = (y - 60) / 34;
        return y >= 60 && c < NCAT ? 200 + c : -1;
    }
    int list[MAXAPP], n = shown(list);
    for (int i = 0; i < n; i++) {
        RECT r;
        POINT p = {x, y};
        tile(i, &r);
        if (r.bottom <= SH_ - 44 && r.top >= 56 && PtInRect(&r, p)) return i;
    }
    return -1;
}

static void text(HDC dc, const wchar_t *s, int l, int t, int r, int b, UINT how, COLORREF color) {
    RECT q = {l, t, r, b};
    SetTextColor(dc, color);
    DrawTextW(dc, s, -1, &q, how | DT_NOPREFIX);
}

static void shut_down(void) {
    if (MessageBoxW(desk, L"Shut down Tabnux Windows?", L"Shut Down", MB_YESNO | MB_ICONQUESTION) != IDYES) return;
    HANDLE f = CreateFileW(L"Z:\\tmp\\closed", GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
}

static void start_paint(HDC out) {
    HDC dc = CreateCompatibleDC(out);
    HBITMAP page = CreateCompatibleBitmap(out, SW_, SH_);
    HGDIOBJ old = SelectObject(dc, page);
    fill(dc, 0, 0, SW_, SH_, RGB(49, 54, 59));
    fill(dc, SIDE, 56, SW_, SH_ - 44, RGB(42, 46, 50));
    fill(dc, 0, SH_ - 45, SW_, SH_ - 44, RGB(80, 86, 92));
    SetBkMode(dc, TRANSPARENT);
    SelectObject(dc, bold);
    fill(dc, 14, 14, 42, 42, RGB(61, 174, 233));
    text(dc, L"T", 14, 14, 42, 42, DT_CENTER | DT_VCENTER | DT_SINGLELINE, RGB(255, 255, 255));
    text(dc, L"Tabnux", 52, 14, SIDE + 20, 42, DT_VCENTER | DT_SINGLELINE, RGB(240, 240, 240));
    SelectObject(dc, font);
    fill(dc, SIDE + 6, 12, SW_ - 12, 44, RGB(61, 174, 233));
    fill(dc, SIDE + 8, 14, SW_ - 14, 42, RGB(27, 30, 32));
    text(dc, query[0] ? query : L"Search...", SIDE + 18, 14, SW_ - 20, 42, DT_VCENTER | DT_SINGLELINE,
         query[0] ? RGB(240, 240, 240) : RGB(130, 136, 142));
    for (int c = 0; c < NCAT; c++) {
        int y = 60 + c * 34;
        if (c == category && !query[0]) {
            fill(dc, 8, y, SIDE - 8, y + 32, RGB(61, 174, 233));
            fill(dc, 10, y + 2, SIDE - 10, y + 30, RGB(55, 90, 112));
        }
        text(dc, cats[c], 22, y, SIDE - 14, y + 32, DT_VCENTER | DT_SINGLELINE, RGB(235, 235, 235));
        text(dc, L"\x203A", SIDE - 26, y, SIDE - 14, y + 32, DT_VCENTER | DT_SINGLELINE, RGB(150, 155, 160));
    }
    int list[MAXAPP], n = shown(list);
    for (int i = 0; i < n; i++) {
        RECT r;
        tile(i, &r);
        if (r.top < 56 || r.bottom > SH_ - 44) continue;
        App *a = &apps[list[i]];
        if (i == hot) fill(dc, r.left + 3, r.top + 3, r.right - 3, r.bottom - 3, RGB(55, 90, 112));
        if (a->icon) DrawIconEx(dc, r.left + (TILE_W - 36) / 2, r.top + 8, a->icon, 36, 36, 0, NULL, DI_NORMAL);
        text(dc, a->name, r.left + 4, r.top + 48, r.right - 4, r.bottom,
             DT_CENTER | DT_WORDBREAK | DT_END_ELLIPSIS | DT_EDITCONTROL, RGB(235, 235, 235));
    }
    if (!n) text(dc, L"Nothing found", SIDE, 70, SW_, 100, DT_CENTER, RGB(150, 155, 160));
    text(dc, L"Files", 36, SH_ - 42, 110, SH_, DT_VCENTER | DT_SINGLELINE, RGB(235, 235, 235));
    text(dc, L"Shut Down", SW_ - 100, SH_ - 42, SW_, SH_, DT_VCENTER | DT_SINGLELINE, RGB(235, 235, 235));
    fill(dc, 16, SH_ - 27, 24, SH_ - 26, RGB(61, 174, 233));       /* โฟลเดอร์ */
    fill(dc, 16, SH_ - 26, 30, SH_ - 16, RGB(61, 174, 233));
    HPEN pen = CreatePen(PS_SOLID, 2, RGB(237, 85, 100)), was = SelectObject(dc, pen);
    HGDIOBJ brush = SelectObject(dc, GetStockObject(NULL_BRUSH));
    Ellipse(dc, SW_ - 120, SH_ - 29, SW_ - 106, SH_ - 15);          /* ปุ่มปิดเครื่อง */
    MoveToEx(dc, SW_ - 113, SH_ - 32, NULL);
    LineTo(dc, SW_ - 113, SH_ - 23);
    SelectObject(dc, brush);
    SelectObject(dc, was);
    DeleteObject(pen);
    BitBlt(out, 0, 0, SW_, SH_, dc, 0, 0, SRCCOPY);
    SelectObject(dc, old);
    DeleteObject(page);
    DeleteDC(dc);
}

static LRESULT CALLBACK start_proc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
        case WM_PAINT: {
            PAINTSTRUCT ps;
            start_paint(BeginPaint(w, &ps));
            EndPaint(w, &ps);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_MOUSEMOVE: {
            int h = start_hit(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
            h = h < 200 ? h : -1;
            if (h != hot) {
                hot = h;
                InvalidateRect(w, NULL, FALSE);
            }
            return 0;
        }
        case WM_LBUTTONUP: {
            int h = start_hit(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
            if (h < 0) return 0;
            if (h >= 200 && h < 200 + NCAT) {
                category = h - 200;
                query[0] = 0;
                scroll = 0;
                InvalidateRect(w, NULL, FALSE);
                return 0;
            }
            if (h < 200) {
                int list[MAXAPP], n = shown(list);
                App app;
                if (h >= n) return 0;
                app = apps[list[h]];
                DestroyWindow(w);
                launch(&app);
                return 0;
            }
            DestroyWindow(w);
            if (h == 300) ShellExecuteW(desk, NULL, L"winefile.exe", L"C:\\", NULL, SW_SHOWNORMAL);
            else shut_down();
            return 0;
        }
        case WM_MOUSEWHEEL: {
            int list[MAXAPP], cols = (SW_ - SIDE - 8) / TILE_W;
            int most = (shown(list) + cols - 1) / cols - (SH_ - 100) / TILE_H;
            scroll += GET_WHEEL_DELTA_WPARAM(wp) > 0 ? -1 : 1;
            if (scroll > most) scroll = most;
            if (scroll < 0) scroll = 0;
            InvalidateRect(w, NULL, FALSE);
            return 0;
        }
        case WM_CHAR: {
            int len = lstrlenW(query);
            if (wp == 8) {
                if (len) query[len - 1] = 0;
            } else if (wp == 13) {
                int list[MAXAPP];
                if (query[0] && shown(list)) {
                    App app = apps[list[0]];
                    DestroyWindow(w);
                    launch(&app);
                    return 0;
                }
            } else if (wp >= 32 && len < 38) {
                query[len] = (wchar_t)wp;
                query[len + 1] = 0;
            }
            scroll = 0;
            InvalidateRect(w, NULL, FALSE);
            return 0;
        }
        case WM_KEYDOWN:
            if (wp == VK_ESCAPE) DestroyWindow(w);
            return 0;
        case WM_ACTIVATE:
            if (LOWORD(wp) == WA_INACTIVE) PostMessageW(w, WM_CLOSE, 0, 0);
            return 0;
        case WM_DESTROY:
            if (start == w) {
                start = NULL;
                start_closed = GetTickCount();
            }
            return 0;
    }
    return DefWindowProcW(w, m, wp, lp);
}

static void toggle_start(void) {
    if (start) {
        DestroyWindow(start);
        return;
    }
    if (GetTickCount() - start_closed < 250) return;    /* เพิ่งปิดเพราะกดปุ่มเดิม */
    load_apps();
    query[0] = 0;
    category = FAV;
    scroll = 0;
    hot = -1;
    RECT r;
    GetWindowRect(panel, &r);
    start = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, L"TabnuxStart", L"", WS_POPUP,
                            r.left, r.top - SH_, SW_, SH_, NULL, NULL, NULL, NULL);
    ShowWindow(start, SW_SHOW);
    SetForegroundWindow(start);
    SetFocus(start);
}

/* ---------- แถบงาน ---------- */

static BOOL CALLBACK collect(HWND w, LPARAM lp) {
    wchar_t cls[64], title[8];
    LONG ex = GetWindowLongW(w, GWL_EXSTYLE);
    if (!IsWindowVisible(w) || (ex & WS_EX_TOOLWINDOW) || nwins >= MAXWIN) return TRUE;
    if (GetWindow(w, GW_OWNER) && !(ex & WS_EX_APPWINDOW)) return TRUE;
    GetClassNameW(w, cls, 64);
    if (!wcsncmp(cls, L"Tabnux", 6) || !lstrcmpW(cls, L"Progman") || !GetWindowTextW(w, title, 8)) return TRUE;
    wins[nwins++] = w;
    return TRUE;
}

/* เรียงตามลำดับที่เปิด ไม่สลับตามหน้าต่างที่อยู่บน */
static void refresh_windows(void) {
    static HWND order_[MAXWIN];
    static int norder;
    HWND now[MAXWIN];
    int n = 0;
    nwins = 0;
    EnumWindows(collect, 0);
    for (int i = 0; i < norder; i++)
        for (int j = 0; j < nwins; j++)
            if (order_[i] == wins[j]) now[n++] = wins[j];
    for (int j = 0; j < nwins; j++) {
        int seen = 0;
        for (int i = 0; i < n; i++) seen |= now[i] == wins[j];
        if (!seen) now[n++] = wins[j];
    }
    memcpy(order_, now, n * sizeof(HWND));
    memcpy(wins, now, n * sizeof(HWND));
    norder = nwins = n;
    InvalidateRect(panel, NULL, FALSE);
}

static void pinned(void) {
    static const wchar_t *names[3] = {L"Files", L"Google Chrome", L"Notepad"};
    npins = 0;
    for (int k = 0; k < 3; k++)
        for (int i = 0; i < napps; i++)
            if (!lstrcmpW(apps[i].name, names[k])) pin_app[npins++] = i;
}

static int task_left(void) { return 48 + npins * 40 + 6; }

static int task_width(int width) {
    int room = width - task_left() - 100;
    int each = nwins ? room / nwins : 0;
    return each > 170 ? 170 : each;
}

static HICON window_icon(HWND w) {
    DWORD_PTR r = 0;
    SendMessageTimeoutW(w, WM_GETICON, ICON_SMALL, 0, SMTO_ABORTIFHUNG, 100, &r);
    if (!r) r = GetClassLongPtrW(w, GCLP_HICONSM);
    if (!r) SendMessageTimeoutW(w, WM_GETICON, ICON_BIG, 0, SMTO_ABORTIFHUNG, 100, &r);
    if (!r) r = GetClassLongPtrW(w, GCLP_HICON);
    if (!r) {                       /* หน้าต่างไม่บอกไอคอน ใช้ไอคอนของไฟล์โปรแกรม */
        static wchar_t last[MAX_PATH];
        static HICON cached;
        wchar_t exe[MAX_PATH];
        DWORD pid = 0, size = MAX_PATH;
        GetWindowThreadProcessId(w, &pid);
        HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (p) {
            if (QueryFullProcessImageNameW(p, 0, exe, &size)) {
                if (lstrcmpiW(exe, last)) {
                    if (cached) DestroyIcon(cached);
                    cached = icon_of(exe);
                    lstrcpyW(last, exe);
                }
                r = (DWORD_PTR)cached;
            }
            CloseHandle(p);
        }
    }
    return (HICON)r;
}

static void panel_paint(HDC out) {
    RECT c;
    GetClientRect(panel, &c);
    HDC dc = CreateCompatibleDC(out);
    HBITMAP page = CreateCompatibleBitmap(out, c.right, PH);
    HGDIOBJ old = SelectObject(dc, page);
    fill(dc, 0, 0, c.right, PH, RGB(49, 54, 59));
    fill(dc, 0, 0, c.right, 1, RGB(90, 96, 102));
    SetBkMode(dc, TRANSPARENT);
    SelectObject(dc, font);
    if (start) fill(dc, 2, 2, 46, PH, RGB(55, 90, 112));
    for (int i = 0; i < 4; i++) {
        int x = 14 + (i % 2) * 11, y = 10 + (i / 2) * 11;
        fill(dc, x, y, x + 9, y + 9, RGB(61, 174, 233));
    }
    for (int k = 0; k < npins; k++) {
        App *a = &apps[pin_app[k]];
        if (a->icon) DrawIconEx(dc, 56 + k * 40, 8, a->icon, 24, 24, 0, NULL, DI_NORMAL);
    }
    int each = task_width(c.right);
    HWND front = GetForegroundWindow();
    for (int i = 0; i < nwins; i++) {
        int x = task_left() + i * each;
        wchar_t title[128] = L"";
        fill(dc, x + 2, 3, x + each - 2, PH - 3, wins[i] == front ? RGB(72, 82, 92) : RGB(58, 63, 69));
        fill(dc, x + 2, 2, x + each - 2, 4, wins[i] == front ? RGB(61, 174, 233) : RGB(110, 116, 122));
        HICON icon = window_icon(wins[i]);
        if (icon) DrawIconEx(dc, x + 8, 11, icon, 18, 18, 0, NULL, DI_NORMAL);
        InternalGetWindowText(wins[i], title, 128);
        text(dc, title, x + 32, 4, x + each - 6, PH - 3, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS,
             RGB(235, 235, 235));
    }
    SYSTEMTIME t;
    wchar_t line[16];
    GetLocalTime(&t);
    _snwprintf(line, 16, L"%02d:%02d", t.wHour, t.wMinute);
    text(dc, line, c.right - 92, 3, c.right - 14, 21, DT_CENTER | DT_SINGLELINE, RGB(245, 245, 245));
    _snwprintf(line, 16, L"%02d/%02d/%02d", t.wDay, t.wMonth, t.wYear % 100);
    text(dc, line, c.right - 92, 21, c.right - 14, 38, DT_CENTER | DT_SINGLELINE, RGB(190, 195, 200));
    fill(dc, c.right - 10, 6, c.right - 9, PH - 6, RGB(130, 136, 142));
    BitBlt(out, 0, 0, c.right, PH, dc, 0, 0, SRCCOPY);
    SelectObject(dc, old);
    DeleteObject(page);
    DeleteDC(dc);
}

static void show_desktop(void) {
    for (int i = 0; i < nwins; i++)
        if (!IsIconic(wins[i])) ShowWindow(wins[i], SW_MINIMIZE);
}

/* Wine ไม่เว้นที่ให้แถบงาน และ Chrome ไม่ยอมให้ย่อหน้าต่างที่ขยายเต็มจออยู่
   จึงคืนเป็นหน้าต่างปกติแล้วปรับขนาดให้เต็มพื้นที่เหนือแถบงานเอง กดขยายอีกครั้งจะกลับขนาดเดิม */
static void fit(HWND w, const RECT *r) {
    SetWindowPos(w, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top,
                 SWP_NOZORDER | SWP_NOACTIVATE | SWP_ASYNCWINDOWPOS);
}

static void keep_taskbar(void) {
    static struct { HWND w; RECT small; } seen[64];
    static int next;
    static HWND last;
    int width = GetSystemMetrics(SM_CXSCREEN), height = GetSystemMetrics(SM_CYSCREEN);
    RECT full = {0, 0, width, height - PH}, r;
    HWND front = GetForegroundWindow();
    for (int i = 0; i < nwins; i++) {
        HWND w = wins[i];
        LONG style = GetWindowLongW(w, GWL_STYLE);
        int k = 0;
        if (IsIconic(w) || (style & WS_CAPTION) != WS_CAPTION) continue;  /* ย่ออยู่ หรือเต็มจอจริง (F11) */
        while (k < 64 && seen[k].w != w) k++;
        if (k == 64) {                  /* หน้าต่างใหม่ที่ยาวเลยแถบงาน ย่อให้พอดีครั้งเดียว */
            k = next++ % 64;
            seen[k].w = w;
            SetRectEmpty(&seen[k].small);
            if (!IsZoomed(w) && (style & WS_THICKFRAME) && GetWindowRect(w, &r) && r.bottom > full.bottom) {
                if (r.top < 0) r.top = 0;
                r.bottom = full.bottom;
                fit(w, &r);
            }
        }
        if (!IsZoomed(w)) continue;
        ShowWindow(w, SW_RESTORE);
        if (!GetWindowRect(w, &r)) continue;
        if (EqualRect(&r, &full) && !IsRectEmpty(&seen[k].small)) fit(w, &seen[k].small);
        else {
            seen[k].small = r;
            fit(w, &full);
        }
        last = NULL;
    }
    if (front && !(GetWindowLongW(front, GWL_STYLE) & WS_CAPTION) && GetWindowRect(front, &r)
        && r.left <= 0 && r.top <= 0 && r.right >= width && r.bottom >= height) {
        wchar_t cls[64] = L"";
        GetClassNameW(front, cls, 64);
        if (wcsncmp(cls, L"Tabnux", 6) && lstrcmpW(cls, L"Progman") && lstrcmpW(cls, L"#32769")) return;
    }
    if (front != last) {                /* สลับชั้นออกแล้วใส่กลับ เพื่อให้ X ยกแถบงานขึ้นจริง */
        last = front;
        SetWindowPos(panel, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        SetWindowPos(panel, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
}

static LRESULT CALLBACK panel_proc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
        case WM_PAINT: {
            PAINTSTRUCT ps;
            panel_paint(BeginPaint(w, &ps));
            EndPaint(w, &ps);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_MOUSEACTIVATE:          /* กดแถบงานแล้วหน้าต่างเดิมยังเป็นหน้าต่างหลัก */
            return MA_NOACTIVATE;
        case WM_CLOSE:
            return 0;
        case WM_LBUTTONUP: {
            int x = GET_X_LPARAM(lp);
            RECT c;
            GetClientRect(w, &c);
            if (x < 48) toggle_start();
            else if (x < task_left()) {
                int k = (x - 48) / 40;
                if (k < npins) launch(&apps[pin_app[k]]);
            } else if (x >= c.right - 14) show_desktop();
            else {
                int each = task_width(c.right), i = each ? (x - task_left()) / each : -1;
                if (i >= 0 && i < nwins) {
                    if (IsIconic(wins[i])) {
                        ShowWindow(wins[i], SW_RESTORE);
                        SetForegroundWindow(wins[i]);
                    } else if (GetForegroundWindow() == wins[i]) ShowWindow(wins[i], SW_MINIMIZE);
                    else SetForegroundWindow(wins[i]);
                }
            }
            refresh_windows();
            return 0;
        }
        case WM_TIMER:
            refresh_windows();
            keep_taskbar();
            return 0;
    }
    return DefWindowProcW(w, m, wp, lp);
}

static void create_panel(HINSTANCE inst) {
    WNDCLASSW c = {0};
    int width = GetSystemMetrics(SM_CXSCREEN), height = GetSystemMetrics(SM_CYSCREEN);
    c.lpfnWndProc = panel_proc;
    c.hInstance = inst;
    c.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    c.lpszClassName = L"TabnuxPanel";
    RegisterClassW(&c);
    c.lpfnWndProc = start_proc;
    c.lpszClassName = L"TabnuxStart";
    RegisterClassW(&c);
    bold = CreateFontW(-18, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Tahoma");
    RECT work = {0, 0, width, height - PH};            /* หน้าต่างขยายเต็มจอจะไม่ทับแถบงาน */
    SystemParametersInfoW(SPI_SETWORKAREA, 0, &work, SPIF_SENDCHANGE);
    panel = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE, L"TabnuxPanel", L"", WS_POPUP,
                            0, height - PH, width, PH, NULL, NULL, inst, NULL);
    load_apps();
    pinned();
    ShowWindow(panel, SW_SHOWNOACTIVATE);
    refresh_windows();
    SetTimer(panel, 2, 700, NULL);
}
