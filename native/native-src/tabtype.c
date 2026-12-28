/* พิมพ์อักขระ Unicode เข้าโปรแกรม Windows ที่กำลังใช้อยู่
 * คอยอ่านรหัสอักขระ (ฐานสิบ บรรทัดละตัว) จากไฟล์ที่แอปเขียนต่อท้าย แล้วส่งด้วย SendInput */
#define COBJMACROS
#include <windows.h>
#include <initguid.h>
#include <shlobj.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void key(WORD vk) {
    INPUT in[2] = {0};
    in[0].type = in[1].type = INPUT_KEYBOARD;
    in[0].ki.wVk = in[1].ki.wVk = vk;
    in[1].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(2, in, sizeof(INPUT));
}

/* สร้างไอคอนบนเดสก์ท็อป */
static void shortcut(const wchar_t *name, const wchar_t *target, const wchar_t *args) {
    wchar_t path[MAX_PATH];
    IShellLinkW *link;
    IPersistFile *file;
    if (FAILED(SHGetFolderPathW(NULL, CSIDL_DESKTOPDIRECTORY, NULL, 0, path))) return;
    lstrcatW(path, L"\\");
    lstrcatW(path, name);
    lstrcatW(path, L".lnk");
    if (FAILED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER,
                                &IID_IShellLinkW, (void **)&link))) return;
    link->lpVtbl->SetPath(link, target);
    link->lpVtbl->SetArguments(link, args);
    if (SUCCEEDED(link->lpVtbl->QueryInterface(link, &IID_IPersistFile, (void **)&file))) {
        file->lpVtbl->Save(file, path, TRUE);
        file->lpVtbl->Release(file);
    }
    link->lpVtbl->Release(link);
}

/* เตรียมหน้าเดสก์ท็อป: ภาพพื้นหลังและไอคอน */
static void setup(void) {
    wchar_t chrome[MAX_PATH];
    CoInitialize(NULL);
    shortcut(L"My Computer", L"C:\\windows\\system32\\winefile.exe", L"C:\\");
    shortcut(L"Downloads", L"C:\\windows\\system32\\winefile.exe", L"D:\\");
    shortcut(L"Notepad", L"C:\\windows\\system32\\notepad.exe", L"");
    lstrcpyW(chrome, L"C:\\Chrome\\chrome.exe");
    if (GetFileAttributesW(chrome) != INVALID_FILE_ATTRIBUTES)
        shortcut(L"Google Chrome", chrome, L"--no-sandbox --disable-gpu --no-first-run --hide-crash-restore-bubble --in-process-gpu --renderer-process-limit=1 --disable-extensions --disable-background-networking " L"--process-per-site --disable-site-isolation-trials --disable-breakpad --disable-features=IsolateOrigins,site-per-process,AudioServiceOutOfProcess,StorageServiceOutOfProcess --enable-features=NetworkServiceInProcess2");
    CoUninitialize();
    SystemParametersInfoW(SPI_SETDESKWALLPAPER, 0, (void *)L"C:\\tabnux.bmp",
                          SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);
}

static void unit(WORD u) {
    INPUT in[2] = {0};
    in[0].type = in[1].type = INPUT_KEYBOARD;
    in[0].ki.wScan = in[1].ki.wScan = u;
    in[0].ki.dwFlags = KEYEVENTF_UNICODE;
    in[1].ki.dwFlags = KEYEVENTF_UNICODE | KEYEVENTF_KEYUP;
    SendInput(2, in, sizeof(INPUT));
}

static void hold(WORD vk, DWORD up) {
    INPUT in = {0};
    in.type = INPUT_KEYBOARD;
    in.ki.wVk = vk;
    in.ki.wScan = (WORD)MapVirtualKeyW(vk, MAPVK_VK_TO_VSC);
    in.ki.dwFlags = up;
    SendInput(1, &in, sizeof(INPUT));
}

/* อักขระอังกฤษส่งเป็นปุ่มจริง เพราะหน้าต่าง Terminal ไม่รับแบบ Unicode */
static int plain(unsigned long c) {
    if (c < 32 || c > 126) return 0;
    SHORT s = VkKeyScanW((WCHAR)c);
    if (s == -1 || (s >> 8) > 1) return 0;
    if (s >> 8) hold(VK_SHIFT, 0);
    hold((WORD)(s & 0xFF), 0);
    hold((WORD)(s & 0xFF), KEYEVENTF_KEYUP);
    if (s >> 8) hold(VK_SHIFT, KEYEVENTF_KEYUP);
    return 1;
}

static const char *marker;

static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    if (m == WM_QUERYENDSESSION) return TRUE;
    if (m == WM_ENDSESSION && wp) {
        FILE *f = marker ? fopen(marker, "wb") : NULL;
        if (f) fclose(f);
        ExitProcess(0);
    }
    return DefWindowProcW(w, m, wp, lp);
}

int main(int argc, char **argv) {
    if (argc < 2) return 1;
    if (!strcmp(argv[1], "--setup")) {
        setup();
        return 0;
    }
    long done = 0;
    MSG msg;
    WNDCLASSW wc = {0};
    if (argc > 2) marker = argv[2];
    /* หน้าต่างซ่อน ใช้รับสัญญาณตอนผู้ใช้สั่ง Exit Desktop */
    wc.lpfnWndProc = proc;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.lpszClassName = L"TabnuxTyper";
    RegisterClassW(&wc);
    CreateWindowExW(0, L"TabnuxTyper", L"", WS_OVERLAPPED, 0, 0, 0, 0, NULL, NULL, wc.hInstance, NULL);
    for (;;) {
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&msg);
        FILE *f = fopen(argv[1], "rb");
        if (f) {
            char line[32];
            fseek(f, done, SEEK_SET);
            /* ทำเฉพาะบรรทัดที่เขียนครบแล้ว */
            while (fgets(line, sizeof line, f) && strchr(line, '\n')) {
                done = ftell(f);
                if (line[0] == 'a' || line[0] == 'c') {   /* Alt หรือ Ctrl + ปุ่ม: a<รหัส> / c<รหัส> */
                    WORD vk = (WORD)strtoul(line + 1, NULL, 10);
                    INPUT alt = {0};
                    alt.type = INPUT_KEYBOARD;
                    alt.ki.wVk = line[0] == 'a' ? VK_MENU : VK_CONTROL;
                    SendInput(1, &alt, sizeof(INPUT));
                    key(vk);
                    alt.ki.dwFlags = KEYEVENTF_KEYUP;
                    SendInput(1, &alt, sizeof(INPUT));
                    continue;
                }
                if (line[0] == 'd' || line[0] == 'u') {   /* กด/ปล่อยปุ่มค้าง: d<รหัส> / u<รหัส> */
                    hold((WORD)strtoul(line + 1, NULL, 10), line[0] == 'u' ? KEYEVENTF_KEYUP : 0);
                    continue;
                }
                if (line[0] == 'k') {          /* ปุ่มพิเศษ: k<รหัสปุ่ม Windows> */
                    key((WORD)strtoul(line + 1, NULL, 10));
                    continue;
                }
                unsigned long c = strtoul(line, NULL, 10);
                if (!c || c > 0x10FFFF || plain(c)) continue;
                if (c > 0xFFFF) {
                    c -= 0x10000;
                    unit((WORD)(0xD800 + (c >> 10)));
                    unit((WORD)(0xDC00 + (c & 0x3FF)));
                } else {
                    unit((WORD)c);
                }
            }
            fclose(f);
        }
        Sleep(30);
    }
}
