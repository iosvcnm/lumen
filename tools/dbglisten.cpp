// 开发辅助：OutputDebugString 监听（DBWIN 协议），抓任意进程（含 lumen.exe）的调试输出。
// 旧版只打印自己进程的输出（srcPid != pid 直接跳过），等于永远抓不到 lumen——已修：
// 打印所有进程的输出，前缀标明来源 PID。DBWIN 缓冲区同时只能有一个监听者，全局生效。
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>

int wmain(int argc, wchar_t** argv) {
    DWORD ms = (argc > 1) ? _wtoi(argv[1]) : 15000;
    // 只想盯 lumen 时可传 pid 过滤：dbglisten <ms> [pid]
    DWORD filterPid = (argc > 2) ? (DWORD)_wtoi(argv[2]) : 0;
    HANDLE bufReady = CreateEventW(nullptr, FALSE, TRUE, L"Local\\DBWIN_BUFFER_READY");
    HANDLE dataReady = CreateEventW(nullptr, FALSE, FALSE, L"Local\\DBWIN_DATA_READY");
    HANDLE map = CreateFileMappingW((HANDLE)-1, nullptr, PAGE_READWRITE, 0, 4096, L"Local\\DBWIN_BUFFER");
    if (!bufReady || !dataReady || !map) { wprintf(L"dbwin init fail\n"); return 1; }
    char* buf = (char*)MapViewOfFile(map, FILE_MAP_READ, 0, 0, 4096);
    SetEvent(bufReady);
    DWORD start = GetTickCount();
    while (GetTickCount() - start < (DWORD)ms) {
        DWORD w = WaitForSingleObject(dataReady, 200);
        if (w != WAIT_OBJECT_0) continue;
        DWORD srcPid = *(DWORD*)buf;
        char* text = buf + 4;
        // DBWIN 只有一个全局缓冲：必须尽快置回 bufReady 让发送方继续，故先拷贝文本再处理
        char copy[4092];
        strncpy(copy, text, sizeof(copy) - 1);
        copy[sizeof(copy) - 1] = 0;
        SetEvent(bufReady);
        if (filterPid && srcPid != filterPid) continue;
        wchar_t wbuf[512];
        // lumen 用 OutputDebugStringW 发送，DBWIN 缓冲里是 UTF-8 编码的窄串（协议如此），
        // 先按 UTF-8 转；失败再按 ACP 兜底
        int n = MultiByteToWideChar(CP_UTF8, 0, copy, -1, wbuf, 512);
        if (n <= 0) MultiByteToWideChar(CP_ACP, 0, copy, -1, wbuf, 512);
        wprintf(L"%lu: %ls\n", srcPid, wbuf);
        fflush(stdout);
    }
    return 0;
}
