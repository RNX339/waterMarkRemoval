/* inject.c - finds explorer.exe and loads watermark_hook.dll into it.
 * By default looks for watermark_hook.dll sitting next to this exe.
 *
 * Build:  gcc inject.c -o inject.exe -municode
 */
#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
 
static DWORD find_explorer(void)
{
    DWORD pid = 0, self = GetCurrentProcessId();
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32W pe; pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) do {
        if (!_wcsicmp(pe.szExeFile, L"explorer.exe") && pe.th32ProcessID != self) {
            pid = pe.th32ProcessID; break;
        }
    } while (Process32NextW(snap, &pe));
    CloseHandle(snap);
    return pid;
}
 
int wmain(int argc, wchar_t **argv)
{
    wchar_t dll[MAX_PATH];
    if (argc > 1) {
        wcscpy(dll, argv[1]);
    } else {
        GetModuleFileNameW(NULL, dll, MAX_PATH);
        wchar_t *slash = wcsrchr(dll, L'\\');
        wcscpy(slash ? slash + 1 : dll, L"watermark_hook.dll");
    }
 
    wprintf(L"Target DLL: %s\n", dll);
    if (GetFileAttributesW(dll) == INVALID_FILE_ATTRIBUTES) {
        wprintf(L"ERROR: that file does not exist. Build it first.\n");
        return 1;
    }
 
    DWORD pid = find_explorer();
    if (!pid) { wprintf(L"explorer.exe not found\n"); return 1; }
    wprintf(L"explorer.exe PID: %lu\n", pid);
 
    HANDLE proc = OpenProcess(PROCESS_CREATE_THREAD | PROCESS_VM_OPERATION |
                              PROCESS_VM_WRITE | PROCESS_VM_READ |
                              PROCESS_QUERY_INFORMATION, FALSE, pid);
    if (!proc) { wprintf(L"OpenProcess failed: %lu\n", GetLastError()); return 1; }
 
    SIZE_T bytes = (wcslen(dll) + 1) * sizeof(wchar_t);
    void *remote = VirtualAllocEx(proc, NULL, bytes, MEM_COMMIT, PAGE_READWRITE);
    WriteProcessMemory(proc, remote, dll, bytes, NULL);
 
    FARPROC load = GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "LoadLibraryW");
    HANDLE th = CreateRemoteThread(proc, NULL, 0,
                 (LPTHREAD_START_ROUTINE)load, remote, 0, NULL);
    if (!th) { wprintf(L"CreateRemoteThread failed: %lu\n", GetLastError()); return 1; }
 
    WaitForSingleObject(th, INFINITE);
    wprintf(L"Injected %s into explorer.exe.\n", dll);
    CloseHandle(th); CloseHandle(proc);
    return 0;
}
 