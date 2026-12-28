/* ใช้ตรวจสอบตอนทดสอบเท่านั้น: พิมพ์รายการหน้าต่างจากบนลงล่าง */
#include <windows.h>
#include <stdio.h>

static BOOL CALLBACK each(HWND w, LPARAM lp) {
    char cls[64] = "", title[64] = "";
    RECT r, c;
    if (!IsWindowVisible(w)) return TRUE;
    GetClassNameA(w, cls, 64);
    GetWindowTextA(w, title, 64);
    GetWindowRect(w, &r);
    GetClientRect(w, &c);
    fprintf((FILE *)lp, "%p %s \"%s\" style=%08lx ex=%08lx rect=%ld,%ld,%ld,%ld client=%ldx%ld zoomed=%d\n",
            (void *)w, cls, title, GetWindowLongA(w, GWL_STYLE), GetWindowLongA(w, GWL_EXSTYLE),
            r.left, r.top, r.right, r.bottom, c.right, c.bottom, IsZoomed(w));
    return TRUE;
}

int main(int argc, char **argv) {
    FILE *f = fopen(argc > 1 ? argv[1] : "Z:\\out\\windows.txt", "a");
    if (!f) return 1;
    RECT work;
    SystemParametersInfoA(SPI_GETWORKAREA, 0, &work, 0);
    fprintf(f, "screen %dx%d work %ld,%ld\n", GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN),
            work.right, work.bottom);
    EnumWindows(each, (LPARAM)f);
    fclose(f);
    return 0;
}
