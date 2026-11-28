/* watermark_hook.c - FINAL: suppresses the desktop watermark.
 * Confirmed path: explorer.exe calls user32!DrawTextW twice per repaint
 * with "Windows 11 ... Insider Preview" and "Evaluation copy. Build ...".
 * This hook detects those calls and skips the real draw instead of
 * passing them through. Other entry points (ExtTextOutW, TextOutW,
 * DrawTextExW, GDI+) stay wired as a safety net in case a future build
 * shifts rendering, but DrawTextW is the one doing the work today.
 *
 * Output filename MUST be: watermark_hook.dll
 *
 * Build (unchanged):
 *   gcc -shared watermark_hook.c minhook\src\buffer.c minhook\src\hook.c ^
 *       minhook\src\trampoline.c minhook\src\hde\hde64.c -Iminhook\include ^
 *       -o watermark_hook.dll -luser32
 */
#include <windows.h>
#include <wchar.h>
#include "MinHook.h"

static BOOL looks_like_watermark(const wchar_t *s, int len)
{
    if (!s || len == 0) return FALSE;
    wchar_t buf[512];
    int n = (len < 0) ? (int)wcslen(s) : len;
    if (n > 511) n = 511;
    wmemcpy(buf, s, n); buf[n] = 0;
    const wchar_t *m[] = { L"Evaluation copy", L"Insider Preview", L"Test Mode",
                           L"This copy of Windows" };
    for (int i = 0; i < 4; i++) if (wcsstr(buf, m[i])) return TRUE;
    return FALSE;
}

static void log_once(const wchar_t *api, const wchar_t *s, int len)
{
    wchar_t buf[300];
    int n = (len < 0) ? (int)wcslen(s) : len;
    if (n > 250) n = 250;
    wmemcpy(buf, s, n); buf[n] = 0;
    wchar_t line[400];
    _snwprintf(line, 400, L"[WM] SUPPRESSED via %s: \"%s\"", api, buf);
    OutputDebugStringW(line);
}

/* ---------- GDI hooks ---------- */
typedef BOOL (WINAPI *ExtTextOutW_t)(HDC,int,int,UINT,const RECT*,LPCWSTR,UINT,const INT*);
typedef int  (WINAPI *DrawTextW_t)(HDC,LPCWSTR,int,LPRECT,UINT);
typedef int  (WINAPI *DrawTextExW_t)(HDC,LPWSTR,int,LPRECT,UINT,void*);
typedef BOOL (WINAPI *TextOutW_t)(HDC,int,int,LPCWSTR,int);
static ExtTextOutW_t  o_ExtTextOutW;
static DrawTextW_t    o_DrawTextW;
static DrawTextExW_t  o_DrawTextExW;
static TextOutW_t     o_TextOutW;

static BOOL WINAPI h_ExtTextOutW(HDC dc,int x,int y,UINT o,const RECT*r,LPCWSTR s,UINT c,const INT*dx)
{
    if (looks_like_watermark(s,(int)c)) { log_once(L"ExtTextOutW", s, (int)c); return TRUE; }
    return o_ExtTextOutW(dc,x,y,o,r,s,c,dx);
}
static int WINAPI h_DrawTextW(HDC dc,LPCWSTR s,int c,LPRECT r,UINT f)
{
    if (looks_like_watermark(s,c)) { log_once(L"DrawTextW", s, c); return 1; }
    return o_DrawTextW(dc,s,c,r,f);
}
static int WINAPI h_DrawTextExW(HDC dc,LPWSTR s,int c,LPRECT r,UINT f,void*p)
{
    if (looks_like_watermark(s,c)) { log_once(L"DrawTextExW", s, c); return 1; }
    return o_DrawTextExW(dc,s,c,r,f,p);
}
static BOOL WINAPI h_TextOutW(HDC dc,int x,int y,LPCWSTR s,int c)
{
    if (looks_like_watermark(s,c)) { log_once(L"TextOutW", s, c); return TRUE; }
    return o_TextOutW(dc,x,y,s,c);
}

/* ---------- GDI+ hooks (safety net) ---------- */
typedef INT (WINAPI *GdipDrawString_t)(void*, const WCHAR*, INT, const void*,
                                       const void*, const void*, const void*);
typedef INT (WINAPI *GdipDrawDriverString_t)(void*, const UINT16*, INT, const void*,
                                             const void*, const void*, INT, const void*);
static GdipDrawString_t       o_GdipDrawString;
static GdipDrawDriverString_t o_GdipDrawDriverString;

static INT WINAPI h_GdipDrawString(void*g, const WCHAR*s, INT len, const void*font,
                                   const void*rect, const void*fmt, const void*brush)
{
    if (looks_like_watermark(s, len)) { log_once(L"GdipDrawString", s, len); return 0; }
    return o_GdipDrawString(g, s, len, font, rect, fmt, brush);
}
static INT WINAPI h_GdipDrawDriverString(void*g, const UINT16*s, INT len, const void*font,
                                         const void*brush, const void*pos, INT flags, const void*mx)
{
    if (looks_like_watermark((const wchar_t*)s, len)) { log_once(L"GdipDrawDriverString", (const wchar_t*)s, len); return 0; }
    return o_GdipDrawDriverString(g, s, len, font, brush, pos, flags, mx);
}

static void try_hook_gdiplus(void)
{
    HMODULE m = GetModuleHandleW(L"gdiplus.dll");
    if (!m) return;
    void *f1 = GetProcAddress(m, "GdipDrawString");
    void *f2 = GetProcAddress(m, "GdipDrawDriverString");
    if (f1) MH_CreateHook(f1, h_GdipDrawString, (void**)&o_GdipDrawString);
    if (f2) MH_CreateHook(f2, h_GdipDrawDriverString, (void**)&o_GdipDrawDriverString);
    MH_EnableHook(MH_ALL_HOOKS);
}

static DWORD WINAPI gdiplus_watcher(LPVOID p)
{
    (void)p;
    for (int i = 0; i < 120; i++) {
        if (GetModuleHandleW(L"gdiplus.dll")) { try_hook_gdiplus(); return 0; }
        Sleep(500);
    }
    return 0;
}

static DWORD WINAPI setup(LPVOID p)
{
    (void)p;
    MH_Initialize();

    void *ext = GetProcAddress(GetModuleHandleW(L"gdi32.dll"), "ExtTextOutW");
    void *drw = GetProcAddress(GetModuleHandleW(L"user32.dll"), "DrawTextW");
    void *drx = GetProcAddress(GetModuleHandleW(L"user32.dll"), "DrawTextExW");
    void *txt = GetProcAddress(GetModuleHandleW(L"gdi32.dll"), "TextOutW");

    MH_CreateHook(ext, h_ExtTextOutW, (void**)&o_ExtTextOutW);
    MH_CreateHook(drw, h_DrawTextW,   (void**)&o_DrawTextW);
    MH_CreateHook(drx, h_DrawTextExW,(void**)&o_DrawTextExW);
    MH_CreateHook(txt, h_TextOutW,   (void**)&o_TextOutW);
    MH_EnableHook(MH_ALL_HOOKS);
    OutputDebugStringW(L"[WM] hooks active, watermark suppression enabled");

    if (GetModuleHandleW(L"gdiplus.dll")) try_hook_gdiplus();
    else CreateThread(NULL, 0, gdiplus_watcher, NULL, 0, NULL);

    InvalidateRect(NULL, NULL, TRUE);   /* force an immediate repaint */
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID r)
{
    (void)r;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(h);
        CreateThread(NULL, 0, setup, NULL, 0, NULL);
    }
    return TRUE;
}