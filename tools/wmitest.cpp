// 开发辅助：对比内置屏 WMI 亮度写入的两条通路（写回当前值，无可见变化）
//   wmitest [value]
// 通路 A：COM ExecMethod WmiSetBrightness，只传 Brightness（不带 Timeout 参数——
//         带 Timeout 的版本在本机被拒，验证去掉后是否可用）
// 通路 B：spawn powershell Invoke-CimMethod（生产代码 WriteWmiCim 的等价路径）
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wbemidl.h>
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>

static double NowMs() {
    LARGE_INTEGER f, t;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t);
    return t.QuadPart * 1000.0 / f.QuadPart;
}

// 一次完整的 COM 会话 + ExecMethod（只带 Brightness），返回耗时 ms；hres/retCode 可为空
static double NativeWriteOnce(int pct, HRESULT* hresOut, DWORD* retCode) {
    double t0 = NowMs();
    HRESULT h = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    bool comInit = SUCCEEDED(h);
    double dt = -1;
    IWbemLocator* loc = nullptr;
    IWbemServices* svc = nullptr;
    do {
        if (FAILED(CoCreateInstance(CLSID_WbemLocator, 0, CLSCTX_INPROC_SERVER,
                                    IID_IWbemLocator, (LPVOID*)&loc))) break;
        if (FAILED(loc->ConnectServer(BSTR(L"ROOT\\WMI"), nullptr, nullptr, 0, 0, 0, 0, &svc))) break;
        if (FAILED(CoSetProxyBlanket(svc, RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, nullptr,
                                     RPC_C_AUTHN_LEVEL_CALL, RPC_C_IMP_LEVEL_IMPERSONATE,
                                     nullptr, EOAC_NONE))) break;
        IEnumWbemClassObject* en = nullptr;
        if (FAILED(svc->CreateInstanceEnum(BSTR(L"WmiMonitorBrightnessMethods"), 0, nullptr, &en)) || !en) break;
        IWbemClassObject* obj = nullptr;
        ULONG n = 0;
        if (en->Next(1500, 1, &obj, &n) != S_OK) { en->Release(); break; }
        en->Release();
        VARIANT path;
        VariantInit(&path);
        if (FAILED(obj->Get(L"__PATH", 0, &path, nullptr, nullptr)) || path.vt != VT_BSTR) {
            VariantClear(&path); obj->Release(); break;
        }
        IWbemClassObject* in = nullptr;
        BSTR mname = SysAllocString(L"WmiSetBrightness");
        HRESULT hg = obj->GetMethod(mname, 0, &in, nullptr);
        if (SUCCEEDED(hg) && in) {
            VARIANT a;
            VariantInit(&a);
            a.vt = VT_UI1;
            a.bVal = (BYTE)pct;
            in->Put(L"Brightness", 0, &a, 0);     // 只传 Brightness，不传 Timeout
            VariantClear(&a);
            IWbemClassObject* outp = nullptr;
            HRESULT hr = svc->ExecMethod(path.bstrVal, mname, 0, nullptr, in, &outp, nullptr);
            if (hresOut) *hresOut = hr;
            if (SUCCEEDED(hr) && outp && retCode) {
                VARIANT r;
                VariantInit(&r);
                if (SUCCEEDED(outp->Get(L"ReturnStatus", 0, &r, nullptr, nullptr))) {
                    *retCode = r.ulVal;
                    VariantClear(&r);
                }
            }
            if (outp) outp->Release();
        }
        if (in) in->Release();
        SysFreeString(mname);
        VariantClear(&path);
        obj->Release();
    } while (0);
    if (svc) svc->Release();
    if (loc) loc->Release();
    dt = NowMs() - t0;
    if (comInit) CoUninitialize();
    return dt;
}

static int ReadCurrent() {
    HRESULT h = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    int val = -1;
    IWbemLocator* loc = nullptr;
    IWbemServices* svc = nullptr;
    do {
        HRESULT hr;
        hr = CoCreateInstance(CLSID_WbemLocator, 0, CLSCTX_INPROC_SERVER,
                              IID_IWbemLocator, (LPVOID*)&loc);
        if (FAILED(hr)) { wprintf(L"loc  hres=0x%08X\n", (unsigned)hr); break; }
        hr = loc->ConnectServer(BSTR(L"ROOT\\WMI"), nullptr, nullptr, 0, 0, 0, 0, &svc);
        if (FAILED(hr)) { wprintf(L"conn hres=0x%08X\n", (unsigned)hr); break; }
        hr = CoSetProxyBlanket(svc, RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, nullptr,
                               RPC_C_AUTHN_LEVEL_CALL, RPC_C_IMP_LEVEL_IMPERSONATE,
                               nullptr, EOAC_NONE);
        if (FAILED(hr)) { wprintf(L"blanket hres=0x%08X\n", (unsigned)hr); break; }
        IEnumWbemClassObject* en = nullptr;
        hr = svc->CreateInstanceEnum(BSTR(L"WmiMonitorBrightness"), 0, nullptr, &en);
        if (FAILED(hr) || !en) { wprintf(L"enum hres=0x%08X\n", (unsigned)hr); break; }
        IWbemClassObject* obj = nullptr;
        ULONG n = 0;
        hr = en->Next(1500, 1, &obj, &n);
        if (hr == S_OK) {
            VARIANT v;
            VariantInit(&v);
            if (SUCCEEDED(obj->Get(L"CurrentBrightness", 0, &v, nullptr, nullptr)))
                val = (int)v.bVal;
            VariantClear(&v);
            obj->Release();
        } else {
            wprintf(L"next hres=0x%08X\n", (unsigned)hr);
        }
        en->Release();
    } while (0);
    if (svc) svc->Release();
    if (loc) loc->Release();
    if (SUCCEEDED(h)) CoUninitialize();
    return val;
}

static double PowerShellWriteOnce(int pct) {
    double t0 = NowMs();
    wchar_t cmd[600];
    swprintf(cmd, 600,
        L"powershell -NoProfile -NonInteractive -WindowStyle Hidden -Command "
        L"\"$m=Get-CimInstance -Namespace root/WMI -ClassName WmiMonitorBrightnessMethods -ErrorAction Stop|Select-Object -First 1;"
        L"Invoke-CimMethod -InputObject $m -MethodName WmiSetBrightness -Arguments @{Timeout=[uint32]0;Brightness=[byte]%d}|Out-Null\"",
        pct);
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, cmd, nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi))
        return -1;
    WaitForSingleObject(pi.hProcess, 10000);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return NowMs() - t0;
}

int wmain(int argc, wchar_t** argv) {
    int cur = ReadCurrent();
    if (cur < 0) { wprintf(L"read current fail\n"); return 1; }
    int pct = (argc > 1) ? wcstol(argv[1], nullptr, 10) : cur;
    wprintf(L"current=%d, write=%d\n", cur, pct);

    for (int i = 0; i < 3; ++i) {
        HRESULT hr = 0;
        DWORD ret = 0xFFFFFFFF;
        double ms = NativeWriteOnce(pct, &hr, &ret);
        wprintf(L"native  #%d: %8.1f ms  hres=0x%08X ret=%lu\n", i, ms, (unsigned)hr, ret);
    }
    for (int i = 0; i < 3; ++i) {
        double ms = PowerShellWriteOnce(pct);
        wprintf(L"shell   #%d: %8.1f ms\n", i, ms);
    }
    int back = ReadCurrent();
    wprintf(L"after read=%d (%s)\n", back, back == pct ? L"OK" : L"MISMATCH");
    return back == pct ? 0 : 2;
}
