/* เดสก์ท็อปของ Tabnux: แสดงไอคอนจากโฟลเดอร์ Desktop และมีเมนูคลิกขวาที่ใช้งานได้จริง */
#define COBJMACROS
#include <windows.h>
#include <windowsx.h>
#include <initguid.h>
#include <shlobj.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <wchar.h>
#include <stdlib.h>

#define MAXI 200
#define CW 92
#define CH 82

typedef struct {
    wchar_t file[MAX_PATH];     /* ชื่อไฟล์จริง */
    wchar_t label[MAX_PATH];    /* ชื่อที่แสดง */
    HICON icon;
    int dir;
} Item;

static Item items[MAXI];
static int count, selected = -1, by_type;
static unsigned stamp;
static wchar_t desktop[MAX_PATH], clip[MAX_PATH];
static int clip_cut;
static HWND desk, menu, edit;
static int renaming = -1;
static HBITMAP wallpaper;
static HFONT font;

/* ---------- ไฟล์ ---------- */

static void full(wchar_t *out, const wchar_t *file) {
    _snwprintf(out, MAX_PATH, L"%s\\%s", desktop, file);
    out[MAX_PATH - 1] = 0;
}

static const wchar_t *ext(const wchar_t *name) {
    const wchar_t *dot = wcsrchr(name, L'.');
    return dot && dot != name ? dot : L"";
}

static int order(const void *a, const void *b) {
    const Item *x = a, *y = b;
    if (x->dir != y->dir) return y->dir - x->dir;
    if (by_type) {
        int c = lstrcmpiW(ext(x->file), ext(y->file));
        if (c) return c;
    }
    return lstrcmpiW(x->label, y->label);
}

static unsigned scan_stamp(void) {
    wchar_t pattern[MAX_PATH];
    WIN32_FIND_DATAW f;
    unsigned h = 17;
    full(pattern, L"*");
    HANDLE find = FindFirstFileW(pattern, &f);
    if (find == INVALID_HANDLE_VALUE) return 0;
    do {
        for (const wchar_t *p = f.cFileName; *p; p++) h = h * 31 + *p;
        h = h * 31 + f.ftLastWriteTime.dwLowDateTime;
    } while (FindNextFileW(find, &f));
    FindClose(find);
    return h;
}

static void link_target(int i, wchar_t *out);

static void scan(void) {
    wchar_t pattern[MAX_PATH], path[MAX_PATH], keep[MAX_PATH] = L"";
    WIN32_FIND_DATAW f;
    if (selected >= 0 && selected < count) lstrcpyW(keep, items[selected].file);
    for (int i = 0; i < count; i++) if (items[i].icon) DestroyIcon(items[i].icon);
    count = 0;
    selected = -1;
    full(pattern, L"*");
    HANDLE find = FindFirstFileW(pattern, &f);
    if (find != INVALID_HANDLE_VALUE) {
        do {
            if (!wcscmp(f.cFileName, L".") || !wcscmp(f.cFileName, L"..")) continue;
            if (f.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN) continue;
            if (!lstrcmpiW(ext(f.cFileName), L".desktop")) continue;       /* ไฟล์ของฝั่ง Linux */
            Item *it = &items[count++];
            SHFILEINFOW info = {0};
            lstrcpyW(it->file, f.cFileName);
            lstrcpyW(it->label, f.cFileName);
            it->dir = (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            if (!lstrcmpiW(ext(it->label), L".lnk")) it->label[lstrlenW(it->label) - 4] = 0;
            link_target(count - 1, path);
            it->icon = NULL;
            if (!lstrcmpiW(ext(path), L".exe")) ExtractIconExW(path, 0, &it->icon, NULL, 1);
            if (!it->icon) {
                SHGetFileInfoW(path, 0, &info, sizeof info, SHGFI_ICON | SHGFI_LARGEICON);
                it->icon = info.hIcon;
            }
        } while (count < MAXI && FindNextFileW(find, &f));
        FindClose(find);
    }
    qsort(items, count, sizeof(Item), order);
    for (int i = 0; i < count; i++) if (!lstrcmpW(items[i].file, keep)) selected = i;
    stamp = scan_stamp();
    InvalidateRect(desk, NULL, FALSE);
}

static void cell(int i, RECT *r) {
    RECT c;
    GetClientRect(desk, &c);
    int rows = (c.bottom - 8) / CH;
    if (rows < 1) rows = 1;
    r->left = 6 + (i / rows) * CW;
    r->top = 6 + (i % rows) * CH;
    r->right = r->left + CW;
    r->bottom = r->top + CH;
}

static int hit(int x, int y) {
    RECT r;
    POINT p = {x, y};
    for (int i = 0; i < count; i++) {
        cell(i, &r);
        if (PtInRect(&r, p)) return i;
    }
    return -1;
}

/* หาชื่อที่ยังไม่มีใช้ */
static void unique(wchar_t *out, const wchar_t *name, int dir) {
    wchar_t stem[MAX_PATH], tail[MAX_PATH];
    lstrcpyW(stem, name);
    lstrcpyW(tail, dir ? L"" : ext(name));
    stem[lstrlenW(stem) - lstrlenW(tail)] = 0;
    full(out, name);
    for (int n = 2; GetFileAttributesW(out) != INVALID_FILE_ATTRIBUTES && n < 100; n++) {
        wchar_t next[MAX_PATH];
        _snwprintf(next, MAX_PATH, L"%s (%d)%s", stem, n, tail);
        full(out, next);
    }
}

static int fileop(UINT op, const wchar_t *from, const wchar_t *to) {
    wchar_t a[MAX_PATH + 1] = {0}, b[MAX_PATH + 1] = {0};
    SHFILEOPSTRUCTW s = {0};
    lstrcpyW(a, from);
    if (to) lstrcpyW(b, to);
    s.hwnd = desk;
    s.wFunc = op;
    s.pFrom = a;
    s.pTo = to ? b : NULL;
    s.fFlags = FOF_NOCONFIRMATION | FOF_NOCONFIRMMKDIR | FOF_NOERRORUI;
    return SHFileOperationW(&s);
}

static void fail(const wchar_t *what) {
    MessageBoxW(desk, what, L"Tabnux", MB_ICONWARNING);
}

/* ---------- คำสั่ง ---------- */

static void open_item(int i) {
    wchar_t path[MAX_PATH];
    full(path, items[i].file);
    if ((INT_PTR)ShellExecuteW(desk, NULL, path, NULL, desktop, SW_SHOWNORMAL) <= 32)
        fail(L"Cannot open this item.");
}

static void resolve(const wchar_t *path, wchar_t *out) {
    IShellLinkW *link;
    IPersistFile *file;
    lstrcpynW(out, path, MAX_PATH);
    if (lstrcmpiW(ext(path), L".lnk")) return;
    if (FAILED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER,
                                &IID_IShellLinkW, (void **)&link))) return;
    if (SUCCEEDED(IShellLinkW_QueryInterface(link, &IID_IPersistFile, (void **)&file))) {
        wchar_t target[MAX_PATH] = L"";
        if (SUCCEEDED(IPersistFile_Load(file, path, STGM_READ))
                && SUCCEEDED(IShellLinkW_GetPath(link, target, MAX_PATH, NULL, 0)) && target[0])
            lstrcpyW(out, target);
        IPersistFile_Release(file);
    }
    IShellLinkW_Release(link);
}

static void link_target(int i, wchar_t *out) {
    wchar_t path[MAX_PATH];
    full(path, items[i].file);
    resolve(path, out);
}

static void location(int i) {
    wchar_t path[MAX_PATH], *slash;
    link_target(i, path);
    slash = wcsrchr(path, L'\\');
    if (slash) slash[slash == path + 2 ? 1 : 0] = 0;
    ShellExecuteW(desk, NULL, L"winefile.exe", path, NULL, SW_SHOWNORMAL);
}

static void copy_path(int i) {
    wchar_t path[MAX_PATH];
    full(path, items[i].file);
    size_t bytes = (lstrlenW(path) + 1) * sizeof(wchar_t);
    HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!mem || !OpenClipboard(desk)) return;
    memcpy(GlobalLock(mem), path, bytes);
    GlobalUnlock(mem);
    EmptyClipboard();
    SetClipboardData(CF_UNICODETEXT, mem);
    CloseClipboard();
}

static void remember(int i, int cut) {
    full(clip, items[i].file);
    clip_cut = cut;
    InvalidateRect(desk, NULL, FALSE);
}

/* วางลงในโฟลเดอร์ into (NULL = เดสก์ท็อป) */
static void paste(const wchar_t *into) {
    wchar_t to[MAX_PATH], *name;
    DWORD attr = GetFileAttributesW(clip);
    if (!clip[0] || attr == INVALID_FILE_ATTRIBUTES) return;
    name = wcsrchr(clip, L'\\');
    if (!name) return;
    if (into) {
        _snwprintf(to, MAX_PATH, L"%s\\%s\\%s", desktop, into, name + 1);
        if (GetFileAttributesW(to) != INVALID_FILE_ATTRIBUTES) {
            fail(L"An item with this name is already in that folder.");
            return;
        }
    } else unique(to, name + 1, attr & FILE_ATTRIBUTE_DIRECTORY);
    if (!into && clip_cut) {
        full(to, name + 1);
        if (!lstrcmpiW(to, clip)) {             /* วางที่เดิม ไม่ต้องทำอะไร */
            clip[0] = 0;
            InvalidateRect(desk, NULL, FALSE);
            return;
        }
        unique(to, name + 1, attr & FILE_ATTRIBUTE_DIRECTORY);
    }
    if (fileop(clip_cut ? FO_MOVE : FO_COPY, clip, to)) fail(L"Paste failed.");
    if (clip_cut) clip[0] = 0;
    scan();
}

static void delete_item(int i) {
    wchar_t path[MAX_PATH], ask[MAX_PATH + 80];
    full(path, items[i].file);
    _snwprintf(ask, MAX_PATH + 80, L"Delete \"%s\" permanently?", items[i].label);
    if (MessageBoxW(desk, ask, L"Delete", MB_YESNO | MB_ICONQUESTION) != IDYES) return;
    if (fileop(FO_DELETE, path, NULL)) fail(L"Delete failed.");
    scan();
}

static WNDPROC edit_proc;

static void end_rename(int save) {
    if (!edit) return;
    HWND box = edit;
    wchar_t text[MAX_PATH], from[MAX_PATH], to[MAX_PATH], name[MAX_PATH];
    int i = renaming;
    edit = NULL;
    renaming = -1;
    GetWindowTextW(box, text, MAX_PATH - 8);
    DestroyWindow(box);
    if (!save || i < 0 || i >= count || !text[0] || !lstrcmpW(text, items[i].label)) return;
    if (wcspbrk(text, L"\\/:*?\"<>|")) {
        fail(L"A name can't contain \\ / : * ? \" < > |");
        return;
    }
    _snwprintf(name, MAX_PATH, L"%s%s", text, !lstrcmpiW(ext(items[i].file), L".lnk") ? L".lnk" : L"");
    full(from, items[i].file);
    full(to, name);
    if (!MoveFileW(from, to)) fail(L"Rename failed. The name may already be used.");
    scan();
}

static LRESULT CALLBACK edit_keys(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    if (m == WM_KEYDOWN && (wp == VK_RETURN || wp == VK_ESCAPE)) {
        end_rename(wp == VK_RETURN);
        return 0;
    }
    if (m == WM_CHAR && (wp == L'\r' || wp == 27)) return 0;
    return CallWindowProcW(edit_proc, w, m, wp, lp);
}

static void rename_item(int i) {
    RECT r;
    end_rename(1);
    cell(i, &r);
    renaming = i;
    edit = CreateWindowExW(0, L"EDIT", items[i].label, WS_CHILD | WS_VISIBLE | WS_BORDER | ES_CENTER | ES_AUTOHSCROLL,
                           r.left, r.top + 48, CW, 22, desk, NULL, NULL, NULL);
    SendMessageW(edit, WM_SETFONT, (WPARAM)font, TRUE);
    edit_proc = (WNDPROC)SetWindowLongPtrW(edit, GWLP_WNDPROC, (LONG_PTR)edit_keys);
    SetFocus(edit);
    SendMessageW(edit, EM_SETSEL, 0, -1);
}

static void create(int dir) {
    wchar_t path[MAX_PATH];
    const wchar_t *name = dir ? L"New folder" : L"New Text Document.txt";
    unique(path, name, dir);
    if (dir) {
        if (!CreateDirectoryW(path, NULL)) return;
    } else {
        HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_NEW, 0, NULL);
        if (f == INVALID_HANDLE_VALUE) return;
        CloseHandle(f);
    }
    scan();
    const wchar_t *file = wcsrchr(path, L'\\') + 1;
    for (int i = 0; i < count; i++)
        if (!lstrcmpiW(items[i].file, file)) {
            selected = i;
            rename_item(i);
        }
}

static void properties(int i) {
    wchar_t path[MAX_PATH], target[MAX_PATH], text[1200];
    WIN32_FILE_ATTRIBUTE_DATA a = {0};
    SYSTEMTIME utc, t = {0};
    full(path, items[i].file);
    link_target(i, target);
    GetFileAttributesExW(path, GetFileExInfoStandard, &a);
    if (FileTimeToSystemTime(&a.ftLastWriteTime, &utc)) SystemTimeToTzSpecificLocalTime(NULL, &utc, &t);
    _snwprintf(text, 1200, L"Name: %s\nType: %s\nLocation: %s\nTarget: %s\nSize: %lu bytes\nModified: %02d/%02d/%04d %02d:%02d",
               items[i].label,
               items[i].dir ? L"Folder" : !lstrcmpiW(ext(items[i].file), L".lnk") ? L"Shortcut" : L"File",
               desktop, target, a.nFileSizeLow, t.wDay, t.wMonth, t.wYear, t.wHour, t.wMinute);
    MessageBoxW(desk, text, L"Properties", MB_OK);
}

/* ---------- เมนูคลิกขวา ---------- */

enum { NONE, CUT, COPY, RENAME, DEL, OPEN, NOTEPAD, LOCATION, COPYPATH, PROPS,
       REFRESH, SORTNAME, SORTTYPE, NEWDIR, NEWTXT, PASTE, PASTEINTO, TERMINAL, SEP };

typedef struct { int id; const wchar_t *text, *keys; int off; } Row;

static Row rows[16];
static int nrows, has_top, hover = -1, target_item = -1;

#define MW 250
#define RH 30
#define SH 9
#define TOPH 52

static void add(int id, const wchar_t *text, const wchar_t *keys, int off) {
    rows[nrows].id = id;
    rows[nrows].text = text;
    rows[nrows].keys = keys;
    rows[nrows].off = off;
    nrows++;
}

static int row_top(int n) {
    int y = has_top ? TOPH + 6 : 6;
    for (int i = 0; i < n; i++) y += rows[i].id == SEP ? SH : RH;
    return y;
}

/* คืนหมายเลขแถว หรือ 100+ช่อง สำหรับแถวไอคอนด้านบน */
static int menu_hit(int x, int y) {
    if (x < 0 || x >= MW) return -1;
    if (has_top && y >= 0 && y < TOPH) return 100 + x * 4 / MW;
    for (int i = 0; i < nrows; i++)
        if (rows[i].id != SEP && y >= row_top(i) && y < row_top(i) + RH) return rows[i].off ? -1 : i;
    return -1;
}

static void run(int id) {
    int i = target_item;
    switch (id) {
        case CUT: remember(i, 1); break;
        case COPY: remember(i, 0); break;
        case RENAME: rename_item(i); break;
        case DEL: delete_item(i); break;
        case OPEN: open_item(i); break;
        case NOTEPAD: {
            wchar_t path[MAX_PATH], quoted[MAX_PATH + 2];
            full(path, items[i].file);
            _snwprintf(quoted, MAX_PATH + 2, L"\"%s\"", path);
            ShellExecuteW(desk, NULL, L"notepad.exe", quoted, NULL, SW_SHOWNORMAL);
            break;
        }
        case LOCATION: location(i); break;
        case COPYPATH: copy_path(i); break;
        case PROPS: properties(i); break;
        case REFRESH: scan(); break;
        case SORTNAME: by_type = 0; scan(); break;
        case SORTTYPE: by_type = 1; scan(); break;
        case NEWDIR: create(1); break;
        case NEWTXT: create(0); break;
        case PASTE: paste(NULL); break;
        case PASTEINTO: paste(items[i].file); break;
        case TERMINAL: ShellExecuteW(desk, NULL, L"cmd.exe", NULL, desktop, SW_SHOWNORMAL); break;
    }
}

/* ไอคอนเส้นเล็ก ๆ วาดเอง */
static void glyph(HDC dc, int id, int x, int y) {
    HPEN pen = CreatePen(PS_SOLID, 2, RGB(96, 205, 255)), old = SelectObject(dc, pen);
    HBRUSH hollow = SelectObject(dc, GetStockObject(NULL_BRUSH));
#define L(a, b, c, d) (MoveToEx(dc, x + (a), y + (b), NULL), LineTo(dc, x + (c), y + (d)))
    switch (id) {
        case CUT: L(3, 0, 12, 12); L(13, 0, 4, 12); Ellipse(dc, x, y + 11, x + 6, y + 17); Ellipse(dc, x + 10, y + 11, x + 16, y + 17); break;
        case COPY: Rectangle(dc, x + 5, y, x + 16, y + 12); Rectangle(dc, x, y + 5, x + 11, y + 17); break;
        case RENAME: Rectangle(dc, x, y + 3, x + 17, y + 15); L(9, 0, 9, 18); L(3, 12, 6, 6); L(6, 6, 8, 12); break;
        case DEL: L(1, 3, 15, 3); L(6, 0, 10, 0); Rectangle(dc, x + 3, y + 4, x + 13, y + 17); L(6, 7, 6, 13); L(10, 7, 10, 13); break;
        case OPEN: Rectangle(dc, x, y + 2, x + 15, y + 14); L(0, 5, 15, 5); break;
        case NOTEPAD: Rectangle(dc, x + 2, y, x + 14, y + 16); L(5, 4, 11, 4); L(5, 8, 11, 8); L(5, 12, 9, 12); break;
        case LOCATION: case NEWDIR: L(0, 3, 6, 3); Rectangle(dc, x, y + 4, x + 16, y + 14); break;
        case COPYPATH: Rectangle(dc, x, y + 2, x + 16, y + 14); L(3, 8, 6, 8); L(9, 8, 13, 8); break;
        case PROPS: Ellipse(dc, x + 1, y + 1, x + 15, y + 15); L(8, 7, 8, 12); L(8, 4, 8, 5); break;
        case REFRESH: L(3, 4, 13, 4); L(13, 4, 13, 7); L(10, 1, 13, 4); L(13, 12, 3, 12); L(3, 12, 3, 9); L(6, 15, 3, 12); break;
        case SORTNAME: case SORTTYPE: L(4, 2, 4, 14); L(1, 5, 4, 2); L(4, 2, 7, 5); L(11, 2, 11, 14); L(8, 11, 11, 14); L(11, 14, 14, 11); break;
        case NEWTXT: Ellipse(dc, x + 1, y + 1, x + 15, y + 15); L(8, 4, 8, 12); L(4, 8, 12, 8); break;
        case PASTEINTO: case PASTE: Rectangle(dc, x + 2, y + 2, x + 14, y + 17); Rectangle(dc, x + 5, y, x + 11, y + 4); break;
        case TERMINAL: Rectangle(dc, x, y + 2, x + 17, y + 14); L(3, 5, 6, 8); L(6, 8, 3, 11); L(8, 11, 13, 11); break;
    }
#undef L
    SelectObject(dc, hollow);
    SelectObject(dc, old);
    DeleteObject(pen);
}

static void fill(HDC dc, int l, int t, int r, int b, COLORREF color) {
    RECT q = {l, t, r, b};
    HBRUSH brush = CreateSolidBrush(color);
    FillRect(dc, &q, brush);
    DeleteObject(brush);
}

static LRESULT CALLBACK menu_proc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(w, &ps);
            RECT c;
            GetClientRect(w, &c);
            fill(dc, 0, 0, c.right, c.bottom, RGB(44, 43, 52));
            SelectObject(dc, font);
            SetBkMode(dc, TRANSPARENT);
            if (has_top) {
                static const int ids[4] = {CUT, COPY, RENAME, DEL};
                static const wchar_t *names[4] = {L"Cut", L"Copy", L"Rename", L"Delete"};
                SetTextColor(dc, RGB(245, 245, 245));
                for (int i = 0; i < 4; i++) {
                    RECT r = {i * MW / 4, 30, (i + 1) * MW / 4, TOPH};
                    if (hover == 100 + i) fill(dc, r.left + 2, 2, r.right - 2, TOPH - 1, RGB(68, 67, 78));
                    glyph(dc, ids[i], r.left + MW / 8 - 8, 9);
                    DrawTextW(dc, names[i], -1, &r, DT_CENTER | DT_SINGLELINE);
                }
                fill(dc, 0, TOPH + 2, MW, TOPH + 3, RGB(72, 71, 82));
            }
            for (int i = 0; i < nrows; i++) {
                int y = row_top(i);
                if (rows[i].id == SEP) {
                    fill(dc, 0, y + SH / 2, MW, y + SH / 2 + 1, RGB(72, 71, 82));
                    continue;
                }
                if (hover == i) fill(dc, 4, y, MW - 4, y + RH, RGB(68, 67, 78));
                glyph(dc, rows[i].id, 14, y + 6);
                RECT r = {42, y, MW - 12, y + RH};
                SetTextColor(dc, rows[i].off ? RGB(120, 119, 128) : RGB(245, 245, 245));
                DrawTextW(dc, rows[i].text, -1, &r, DT_SINGLELINE | DT_VCENTER);
                SetTextColor(dc, RGB(170, 169, 178));
                DrawTextW(dc, rows[i].keys, -1, &r, DT_SINGLELINE | DT_VCENTER | DT_RIGHT);
            }
            EndPaint(w, &ps);
            return 0;
        }
        case WM_MOUSEMOVE:
        case WM_LBUTTONDOWN: {
            int h = menu_hit(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
            if (h != hover) {
                hover = h;
                InvalidateRect(w, NULL, FALSE);
            }
            return 0;
        }
        case WM_LBUTTONUP: {
            int h = menu_hit(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
            if (h < 0) return 0;
            static const int ids[4] = {CUT, COPY, RENAME, DEL};
            int id = h >= 100 ? ids[h - 100] : rows[h].id;
            DestroyWindow(w);
            run(id);
            return 0;
        }
        case WM_ACTIVATE:
            if (LOWORD(wp) == WA_INACTIVE) PostMessageW(w, WM_CLOSE, 0, 0);
            return 0;
        case WM_KEYDOWN:
            if (wp == VK_ESCAPE) DestroyWindow(w);
            return 0;
        case WM_DESTROY:
            if (menu == w) menu = NULL;
            return 0;
    }
    return DefWindowProcW(w, m, wp, lp);
}

static void show_menu(int i, int x, int y) {
    if (menu) DestroyWindow(menu);
    nrows = 0;
    hover = -1;
    target_item = i;
    has_top = i >= 0;
    int can_paste = clip[0] && GetFileAttributesW(clip) != INVALID_FILE_ATTRIBUTES;
    if (i >= 0) {
        int plain = !items[i].dir && lstrcmpiW(ext(items[i].file), L".lnk");
        add(OPEN, L"Open", L"Enter", 0);
        if (plain) add(NOTEPAD, L"Edit in Notepad", L"", 0);
        wchar_t folder[MAX_PATH];
        full(folder, items[i].file);
        if (items[i].dir && can_paste && lstrcmpiW(folder, clip))
            add(PASTEINTO, L"Paste into folder", L"", 0);
        add(LOCATION, L"Open file location", L"", 0);
        add(COPYPATH, L"Copy as path", L"", 0);
        add(SEP, L"", L"", 0);
        add(PROPS, L"Properties", L"Alt+Enter", 0);
    } else {
        add(SORTNAME, L"Sort by name", by_type ? L"" : L"\x2022", 0);
        add(SORTTYPE, L"Sort by type", by_type ? L"\x2022" : L"", 0);
        add(REFRESH, L"Refresh", L"F5", 0);
        add(SEP, L"", L"", 0);
        add(PASTE, L"Paste", L"Ctrl+V", !can_paste);
        add(NEWDIR, L"New folder", L"", 0);
        add(NEWTXT, L"New text document", L"", 0);
        add(SEP, L"", L"", 0);
        add(TERMINAL, L"Open in Terminal", L"", 0);
    }
    RECT c;
    GetClientRect(desk, &c);
    int h = row_top(nrows) + 6;
    if (x + MW > c.right) x = c.right - MW;
    if (y + h > c.bottom) y = y - h > 0 ? y - h : c.bottom - h;
    if (y < 0) y = 0;
    POINT p = {x, y};
    ClientToScreen(desk, &p);
    menu = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, L"TabnuxMenu", L"", WS_POPUP,
                           p.x, p.y, MW, h, desk, NULL, NULL, NULL);
    SetWindowRgn(menu, CreateRoundRectRgn(0, 0, MW + 1, h + 1, 14, 14), FALSE);
    ShowWindow(menu, SW_SHOW);
    SetForegroundWindow(menu);
    SetFocus(menu);
}

#include "panel.h"

/* ---------- หน้าเดสก์ท็อป ---------- */

static void paint(HDC out) {
    RECT c;
    GetClientRect(desk, &c);
    HDC dc = CreateCompatibleDC(out), image = CreateCompatibleDC(out);
    HBITMAP page = CreateCompatibleBitmap(out, c.right, c.bottom);
    HGDIOBJ old = SelectObject(dc, page);
    fill(dc, 0, 0, c.right, c.bottom, RGB(30, 90, 170));
    if (wallpaper) {
        BITMAP b;
        GetObjectW(wallpaper, sizeof b, &b);
        HGDIOBJ prev = SelectObject(image, wallpaper);
        SetStretchBltMode(dc, COLORONCOLOR);
        StretchBlt(dc, 0, 0, c.right, c.bottom, image, 0, 0, b.bmWidth, b.bmHeight, SRCCOPY);
        SelectObject(image, prev);
    }
    SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    for (int i = 0; i < count; i++) {
        RECT r;
        cell(i, &r);
        if (i == selected) fill(dc, r.left + 4, r.top, r.right - 4, r.bottom - 2, RGB(70, 140, 215));
        if (items[i].icon) DrawIconEx(dc, r.left + (CW - 40) / 2, r.top + 6, items[i].icon, 40, 40, 0, NULL, DI_NORMAL);
        RECT t = {r.left + 2, r.top + 50, r.right - 2, r.bottom};
        UINT how = DT_CENTER | DT_WORDBREAK | DT_EDITCONTROL | DT_END_ELLIPSIS | DT_NOPREFIX;
        RECT s = t;
        OffsetRect(&s, 1, 1);
        SetTextColor(dc, RGB(0, 0, 0));
        DrawTextW(dc, items[i].label, -1, &s, how);
        SetTextColor(dc, RGB(255, 255, 255));
        DrawTextW(dc, items[i].label, -1, &t, how);
    }
    BitBlt(out, 0, 0, c.right, c.bottom, dc, 0, 0, SRCCOPY);
    SelectObject(dc, old);
    DeleteObject(page);
    DeleteDC(dc);
    DeleteDC(image);
}

static LRESULT CALLBACK desk_proc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
        case WM_CLOSE:          /* ปุ่มปิด/Alt+F4 ต้องไม่ปิดเดสก์ท็อป */
            return 0;
        case WM_WINDOWPOSCHANGING: {            /* อยู่ล่างสุดเสมอ */
            WINDOWPOS *p = (WINDOWPOS *)lp;
            if (!(p->flags & SWP_NOZORDER)) p->hwndInsertAfter = HWND_BOTTOM;
            break;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(w, &ps);
            paint(dc);
            EndPaint(w, &ps);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_LBUTTONDOWN:
        case WM_LBUTTONDBLCLK:
        case WM_RBUTTONDOWN: {
            end_rename(1);
            SetFocus(w);
            selected = hit(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
            InvalidateRect(w, NULL, FALSE);
            if (m == WM_LBUTTONDBLCLK && selected >= 0) open_item(selected);
            return 0;
        }
        case WM_RBUTTONUP:
            show_menu(hit(GET_X_LPARAM(lp), GET_Y_LPARAM(lp)), GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
            return 0;
        case WM_KEYDOWN: {
            int ctrl = GetKeyState(VK_CONTROL) < 0;
            if (wp == VK_F5) scan();
            else if (ctrl && wp == 'V') paste(NULL);
            else if (selected < 0) return 0;
            else if (ctrl && wp == 'C') remember(selected, 0);
            else if (ctrl && wp == 'X') remember(selected, 1);
            else if (wp == VK_DELETE) delete_item(selected);
            else if (wp == VK_F2) rename_item(selected);
            else if (wp == VK_RETURN) open_item(selected);
            return 0;
        }
        case WM_TIMER:
            if (!edit && !menu && scan_stamp() != stamp) scan();
            return 0;
    }
    return DefWindowProcW(w, m, wp, lp);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, PWSTR cmd, int show) {
    MSG msg;
    RECT area;
    WNDCLASSW d = {0}, p = {0};
    CreateMutexW(NULL, TRUE, L"TabnuxDesk");
    if (GetLastError() == ERROR_ALREADY_EXISTS) return 0;
    CoInitialize(NULL);
    if (FAILED(SHGetFolderPathW(NULL, CSIDL_DESKTOPDIRECTORY, NULL, 0, desktop))) return 1;
    font = CreateFontW(-12, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Tahoma");
    wallpaper = LoadImageW(NULL, L"C:\\tabnux.bmp", IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE);
    d.style = CS_DBLCLKS;
    d.lpfnWndProc = desk_proc;
    d.hInstance = inst;
    d.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    d.lpszClassName = L"TabnuxDesk";
    RegisterClassW(&d);
    p.lpfnWndProc = menu_proc;
    p.hInstance = inst;
    p.hCursor = d.hCursor;
    p.lpszClassName = L"TabnuxMenu";
    RegisterClassW(&p);
    area.left = area.top = 0;
    area.right = GetSystemMetrics(SM_CXSCREEN);
    area.bottom = GetSystemMetrics(SM_CYSCREEN) - PH;
    desk = CreateWindowExW(WS_EX_TOOLWINDOW, L"TabnuxDesk", L"", WS_POPUP | WS_CLIPCHILDREN,
                           area.left, area.top, area.right - area.left, area.bottom - area.top,
                           NULL, NULL, inst, NULL);
    ShowWindow(desk, SW_SHOWNOACTIVATE);
    scan();
    SetTimer(desk, 1, 1500, NULL);
    create_panel(inst);
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}
