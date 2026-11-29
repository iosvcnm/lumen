// lumen monitors — 显示器：WMI/DDC/HDR/熄屏/EDID/写入线程
#include "lumen.h"

// ---------------------------------------------------------------- WMI（笔记本内置屏）

struct WmiApi {
    IWbemServices* svc = nullptr;
    std::mutex m;
    std::atomic<bool> nativeOk{true};   // 原生 ExecMethod 可用性：失败一次即降级 PowerShell 通路

    bool EnsureLocked() {
        if (svc) return true;
        IWbemLocator* loc = nullptr;
        if (FAILED(CoCreateInstance(CLSID_WbemLocator, nullptr, CLSCTX_INPROC_SERVER,
                                    IID_IWbemLocator, (void**)&loc)))
            return false;
        BSTR ns = SysAllocString(L"ROOT\\WMI");
        HRESULT hr = loc->ConnectServer(ns, nullptr, nullptr, nullptr, 0, nullptr, nullptr, &svc);
        SysFreeString(ns);
        loc->Release();
        if (FAILED(hr)) { svc = nullptr; return false; }
        CoSetProxyBlanket(svc, RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, nullptr,
                          RPC_C_AUTHN_LEVEL_CALL, RPC_C_IMP_LEVEL_IMPERSONATE, nullptr, EOAC_NONE);
        return true;
    }

    IEnumWbemClassObject* Query(const wchar_t* wql) {
        IEnumWbemClassObject* en = nullptr;
        BSTR lang = SysAllocString(L"WQL");
        BSTR q = SysAllocString(wql);
        HRESULT hr = svc->ExecQuery(lang, q,
            WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY, nullptr, &en);
        SysFreeString(lang);
        SysFreeString(q);
        return FAILED(hr) ? nullptr : en;
    }

    static std::wstring U16Prop(IWbemClassObject* o, const wchar_t* prop) {
        VARIANT v;
        VariantInit(&v);
        std::wstring out;
        if (SUCCEEDED(o->Get(prop, 0, &v, nullptr, nullptr)) && (v.vt & VT_ARRAY) && v.parray) {
            LONG lb = 0, ub = -1;
            SafeArrayGetLBound(v.parray, 1, &lb);
            SafeArrayGetUBound(v.parray, 1, &ub);
            USHORT* p = nullptr;
            if (SUCCEEDED(SafeArrayAccessData(v.parray, (void**)&p))) {
                for (LONG i = lb; i <= ub; ++i)
                    if (p[i]) out.push_back((wchar_t)p[i]);
                SafeArrayUnaccessData(v.parray);
            }
        }
        VariantClear(&v);
        return out;
    }

    std::vector<std::pair<std::wstring, std::wstring>> Names() {
        std::vector<std::pair<std::wstring, std::wstring>> out;
        std::lock_guard<std::mutex> lk(m);
        if (!EnsureLocked()) return out;

        std::vector<std::pair<std::wstring, std::wstring>> devPnp;
        DISPLAY_DEVICEW ad{};
        ad.cb = sizeof(ad);
        for (DWORD i = 0; EnumDisplayDevicesW(nullptr, i, &ad, 0); ++i) {
            if (ad.StateFlags & DISPLAY_DEVICE_ACTIVE) {
                std::wstring dev = ad.DeviceName;
                DISPLAY_DEVICEW mon{};
                mon.cb = sizeof(mon);
                for (DWORD j = 0; EnumDisplayDevicesW(dev.c_str(), j, &mon, 0); ++j) {
                    std::wstring id = mon.DeviceID;
                    size_t p1 = id.find(L'\\');
                    if (p1 != std::wstring::npos) {
                        size_t p2 = id.find(L'\\', p1 + 1);
                        std::wstring pnp = id.substr(p1 + 1,
                            p2 == std::wstring::npos ? std::wstring::npos : p2 - p1 - 1);
                        if (!pnp.empty() && devPnp.size() < 8) devPnp.push_back({ dev, pnp });
                    }
                    memset(&mon, 0, sizeof(mon));
                    mon.cb = sizeof(mon);
                }
            }
            memset(&ad, 0, sizeof(ad));
            ad.cb = sizeof(ad);
        }

        struct Id { std::wstring inst, friendly, manuf; };
        std::vector<Id> ids;
        IEnumWbemClassObject* en =
            Query(L"SELECT InstanceName, UserFriendlyName, ManufacturerName FROM WmiMonitorID");
        if (en) {
            IWbemClassObject* o = nullptr;
            ULONG n = 0;
            while (en->Next(2000, 1, &o, &n) == S_OK && n == 1) {
                Id one;
                VARIANT v;
                VariantInit(&v);
                if (SUCCEEDED(o->Get(L"InstanceName", 0, &v, nullptr, nullptr)) && v.vt == VT_BSTR)
                    one.inst = v.bstrVal;
                VariantClear(&v);
                one.friendly = U16Prop(o, L"UserFriendlyName");
                one.manuf = U16Prop(o, L"ManufacturerName");
                ids.push_back(one);
                o->Release();
            }
            en->Release();
        }

        for (auto& dp : devPnp) {
            for (auto& it : ids) {
                if (!it.inst.empty() && it.inst.find(dp.second) != std::wstring::npos) {
                    std::wstring name = it.friendly;
                    if (!name.empty() && !it.manuf.empty() &&
                        name.find(it.manuf) == std::wstring::npos)
                        name = it.manuf + L" " + name;
                    out.push_back({ dp.first, name });
                    break;
                }
            }
        }
        return out;
    }

    int Read() {
        std::lock_guard<std::mutex> lk(m);
        if (!EnsureLocked()) return -1;
        IEnumWbemClassObject* en = Query(L"SELECT CurrentBrightness FROM WmiMonitorBrightness");
        if (!en) return -1;
        int val = -1;
        IWbemClassObject* obj = nullptr;
        ULONG n = 0;
        if (en->Next(1500, 1, &obj, &n) == S_OK && n == 1) {
            VARIANT v;
            VariantInit(&v);
            if (SUCCEEDED(obj->Get(L"CurrentBrightness", 0, &v, nullptr, nullptr)))
                val = (int)v.bVal;
            VariantClear(&v);
            obj->Release();
        }
        en->Release();
        return val;
    }

    // 原生亮度写入（Writer 线程调用）：ExecMethod 只传 Brightness。
    // 不带 Timeout 参数——带 Timeout 的 ExecMethod 在部分机器（本机实测）被拒；
    // 去掉后可用，实测 ~9ms，比 PowerShell 子进程通路（~400ms）快约 45 倍。
    // 失败时由调用方降级到 WriteWmiCim（nativeOk 置 false，本次进程内不再重试）。
    bool Write(int pct) {
        std::lock_guard<std::mutex> lk(m);
        if (!EnsureLocked()) return false;
        IEnumWbemClassObject* en = Query(L"SELECT * FROM WmiMonitorBrightnessMethods");
        if (!en) return false;

        bool ok = false;
        IWbemClassObject* obj = nullptr;
        ULONG n = 0;
        if (en->Next(1500, 1, &obj, &n) == S_OK && n == 1) {
            VARIANT path;
            VariantInit(&path);
            if (SUCCEEDED(obj->Get(L"__PATH", 0, &path, nullptr, nullptr)) && path.vt == VT_BSTR) {
                IWbemClassObject* in = nullptr;
                BSTR mname = SysAllocString(L"WmiSetBrightness");
                if (SUCCEEDED(obj->GetMethod(mname, 0, &in, nullptr)) && in) {
                    VARIANT a;
                    VariantInit(&a);
                    a.vt = VT_UI1;
                    a.bVal = (BYTE)pct;
                    in->Put(L"Brightness", 0, &a, 0);
                    VariantClear(&a);
                    IWbemClassObject* outp = nullptr;
                    ok = SUCCEEDED(svc->ExecMethod(path.bstrVal, mname, 0, nullptr, in, &outp, nullptr));
                    if (outp) outp->Release();
                    in->Release();
                }
                SysFreeString(mname);
            }
            VariantClear(&path);
            obj->Release();
        }
        en->Release();
        return ok;
    }
};

static WmiApi g_wmi;


struct MonArr {
    std::vector<PHYSICAL_MONITOR> v;
    DWORD n = 0;
    ~MonArr() { if (n) DestroyPhysicalMonitors(n, v.data()); }
};

BOOL CALLBACK MonEnum(HMONITOR h, HDC, LPRECT, LPARAM lp){
    ((std::vector<HMONITOR>*)lp)->push_back(h);
    return TRUE;
}

std::wstring MonitorKey(const wchar_t* dev){
    DISPLAY_DEVICEW mon{};
    mon.cb = sizeof(mon);
    if (EnumDisplayDevicesW(dev, 0, &mon, 0) && mon.DeviceID[0])
        return mon.DeviceID;
    return dev;
}

std::vector<Mon> Scan(){
    std::vector<HMONITOR> hs;
    EnumDisplayMonitors(nullptr, nullptr, MonEnum, (LPARAM)&hs);
    std::vector<Mon> out;
    for (HMONITOR h : hs) {
        MONITORINFOEXW mi{};
        mi.cbSize = sizeof(mi);
        if (!GetMonitorInfoW(h, (MONITORINFO*)&mi)) continue;

        DWORD cnt = 0;
        if (!GetNumberOfPhysicalMonitorsFromHMONITOR(h, &cnt) || cnt == 0) continue;

        MonArr arr;
        arr.v.resize(cnt);
        arr.n = cnt;
        if (!GetPhysicalMonitorsFromHMONITOR(h, cnt, arr.v.data())) { arr.n = 0; continue; }

        for (DWORD i = 0; i < cnt; ++i) {
            DWORD mn = 0, cur = 0, mx = 0;
            bool ok = GetMonitorBrightness(arr.v[i].hPhysicalMonitor, &mn, &cur, &mx) && mx > mn;
            Mon m;
            m.dev = mi.szDevice;
            m.gdiDev = mi.szDevice;
            m.key = MonitorKey(mi.szDevice);
            m.off = std::max(-25, std::min(25, RegGet((L"Off_" + m.key).c_str(), 0)));
            m.name = arr.v[i].szPhysicalMonitorDescription;
            if (m.name.empty()) m.name = mi.szDevice;
            m.controllable = ok;
            m.primary = (mi.dwFlags & MONITORINFOF_PRIMARY) != 0;
            m.mn = mn; m.mx = mx;
            if (!ok) continue;
            m.pct = (int)((cur - mn) * 100u / (mx - mn));
            if (g_gammaDim) {
                // 软件调光模式：DDC 寄存器被 HDR 固件锁在自身 SDR 值，回读无意义——
                // 初始百分比改用 lumen 自己的记忆（Last_<key>），与 ApplyGammaDim 的写入同源
                m.pct = RegGet((L"Last_" + m.key).c_str(), m.pct);
                if (m.pct < 0 || m.pct > 100) m.pct = 50;
            }
            out.push_back(m);
        }
    }

    int wv = g_wmi.Read();
    if (wv >= 0) {
        Mon m;
        m.dev = L"WMI";        // 写入走 WmiSetBrightness，不是 GDI 设备名
        m.gdiDev.clear();      // 由 RefreshHdrFlags 反查内置面板的真实 GDI 名
        m.key = L"WMI";
        m.off = std::max(-25, std::min(25, RegGet(L"Off_WMI", 0)));
        m.name = tr(S_BUILTINSCR);
        m.controllable = true;
        m.wmi = true;
        m.pct = std::min(100, wv);
        out.push_back(m);
    }
    RefreshHdrFlags(out);
    return out;
}

bool WriteWmiCim(int pct){
    wchar_t cmd[600];
    swprintf(cmd, 600,
        L"powershell -NoProfile -NonInteractive -WindowStyle Hidden -Command "
        L"\"$m=Get-CimInstance -Namespace root/WMI -ClassName WmiMonitorBrightnessMethods -ErrorAction Stop|Select-Object -First 1;"
        L"Invoke-CimMethod -InputObject $m -MethodName WmiSetBrightness -Arguments @{Timeout=[uint32]0;Brightness=[byte]%d}|Out-Null\"",
        std::max(0, std::min(100, pct)));
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, cmd, nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi))
        return false;
    DWORD code = 1;
    if (WaitForSingleObject(pi.hProcess, 5000) == WAIT_OBJECT_0)
        GetExitCodeProcess(pi.hProcess, &code);
    else
        TerminateProcess(pi.hProcess, 1);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return code == 0;
}

HDC DcForDev(const std::wstring& dev){
    std::vector<HMONITOR> hs;
    EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR h, HDC, LPRECT, LPARAM lp) {
        ((std::vector<HMONITOR>*)lp)->push_back(h); return TRUE;
    }, (LPARAM)&hs);
    for (HMONITOR h : hs) {
        MONITORINFOEXW mi{};
        mi.cbSize = sizeof(mi);
        if (!GetMonitorInfoW(h, (MONITORINFO*)&mi)) continue;
        if (dev == mi.szDevice) return CreateDCW(mi.szDevice, mi.szDevice, nullptr, nullptr);
    }
    return nullptr;
}

RampBak* FindRampBak(const std::wstring& dev){
    for (auto& b : g_rampBak) if (b.dev == dev) return &b;
    return nullptr;
}

void BackupRamp(const std::wstring& dev, HDC dc){
    if (FindRampBak(dev)) return;
    RampBak b;
    b.dev = dev;
    if (!GetDeviceGammaRamp(dc, b.r)) return;
    // 上次被强杀可能留下调暗的 LUT（中点明显低于恒等）：先归一，再作为备份
    if (b.r[0][128] < 27900) {
        WORD id[3][256];
        for (int i = 0; i < 256; ++i)
            id[0][i] = id[1][i] = id[2][i] = (WORD)std::min(65535L, (long)i * 257);
        SetDeviceGammaRamp(dc, id);
        for (int c = 0; c < 3; ++c)
            for (int i = 0; i < 256; ++i) b.r[c][i] = id[c][i];
    }
    g_rampBak.push_back(b);
}

HDC DcCached(const std::wstring& dev){
    auto it = g_dcCache.find(dev);
    if (it != g_dcCache.end()) return it->second;
    HDC dc = DcForDev(dev);
    if (dc) g_dcCache[dev] = dc;
    return dc;
}

void DropDcCache(){
    g_dcCache.clear();
}

bool WriteRamp(HDC dc, const std::wstring& dev, float scale){
    WORD out[3][256];
    const RampBak* b = FindRampBak(dev);
    for (int c = 0; c < 3; ++c)
        for (int i = 0; i < 256; ++i) {
            long v = b ? (long)b->r[c][i] : std::min(65535L, (long)i * 257);
            out[c][i] = (WORD)std::min(65535L, (long)(v * scale));
        }
    BOOL w = SetDeviceGammaRamp(dc, out);
    WORD chk[3][256];
    if (!w || !GetDeviceGammaRamp(dc, chk)) return false;
    return std::abs((int)chk[0][128] - (int)out[0][128]) <= 64;   // 读回校验：HDR 下部分驱动直接忽略 LUT
}

void RestoreRampsAll(){
    std::vector<HMONITOR> hs;
    EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR h, HDC, LPRECT, LPARAM lp) {
        ((std::vector<HMONITOR>*)lp)->push_back(h); return TRUE;
    }, (LPARAM)&hs);
    for (HMONITOR h : hs) {
        MONITORINFOEXW mi{};
        mi.cbSize = sizeof(mi);
        if (!GetMonitorInfoW(h, (MONITORINFO*)&mi)) continue;
        HDC dc = CreateDCW(mi.szDevice, mi.szDevice, nullptr, nullptr);
        if (!dc) continue;
        RampBak* b = FindRampBak(mi.szDevice);
        if (b) {
            SetDeviceGammaRamp(dc, b->r);
        } else {
            WORD id[3][256];
            for (int i = 0; i < 256; ++i)
                id[0][i] = id[1][i] = id[2][i] = (WORD)std::min(65535L, (long)i * 257);
            SetDeviceGammaRamp(dc, id);
        }
        DeleteDC(dc);
    }
}

void ComputeDim(int pct, float* scaleOut, int* dimOut){
    float target = std::max(0, std::min(100, pct)) / 100.f;

    if (g_gammaDead.load()) {             // 全区间遮罩：gamma 不动，遮罩直接按总亮度压
        *scaleOut = 1.f;
        float t = target;
        if (t < 0.06f) t = 0.06f;
        *dimOut = (int)lround((1.f - t) * 100.f);
        return;
    }

    const float kKnee = 0.10f;            // 10% 临界点
    float scale = powf(target, 1.f / 2.2f);   // 100% → 1.0，不再按标定基准钳制

    int dim = 0;
    if (target < kKnee) {
        scale = powf(kKnee, 1.f / 2.2f);  // 10% 处锁定的 gamma 系数
        float t = target / kKnee;         // 遮罩透射率：10% → 1，0% → 0
        if (t < 0.06f) t = 0.06f;         // 最深 ≈ 总亮度 6%
        dim = (int)lround((1.f - t) * 100.f);
    }
    *scaleOut = scale;
    *dimOut = dim;
}

bool ApplyGammaScale(const std::wstring& dev, float scale){
    // 在 Writer 线程里同步写：HDR 下 GDI 调用可能很慢甚至卡住，
    // 放到子线程会造成写入错序（后一次调节被前一次覆盖），不如直接写、顺序确定。
    HDC dc = DcCached(dev);
    if (!dc) return false;
    BackupRamp(dev, dc);
    bool ok = WriteRamp(dc, dev, scale);
    if (!ok) {
        static int s_bad = 0;
        if (++s_bad >= 2) {
            g_gammaDead.store(true);      // 连续两次读回不符：此环境 LUT 不生效，转全区间遮罩
            const RampBak* b = FindRampBak(dev);
            if (b) SetDeviceGammaRamp(dc, (LPVOID)b->r);
        }
    } else {
        static int s_ok = 0;
        (void)s_ok;
    }
    return ok;
}

void ResetGammaAll(){
    std::vector<HMONITOR> hs;
    EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR h, HDC, LPRECT, LPARAM lp) {
        ((std::vector<HMONITOR>*)lp)->push_back(h); return TRUE;
    }, (LPARAM)&hs);
    for (HMONITOR h : hs) {
        MONITORINFOEXW mi{};
        mi.cbSize = sizeof(mi);
        if (!GetMonitorInfoW(h, (MONITORINFO*)&mi)) continue;
        HDC dc = CreateDCW(mi.szDevice, mi.szDevice, nullptr, nullptr);
        if (!dc) continue;
        WriteRamp(dc, mi.szDevice, 1.f);   // 1.0 = 写回备份的原始 LUT
        DeleteDC(dc);
    }
}

void OverlayRegisterClass(){
    static bool done = false;
    if (done) return;
    WNDCLASSW c{};
    c.lpfnWndProc = DefWindowProcW;
    c.hInstance = g_inst;
    c.hbrBackground = CreateSolidBrush(RGB(0, 0, 0));
    c.lpszClassName = L"LumenDimWnd";
    RegisterClassW(&c);
    done = true;
}

HWND OverlayFind(const std::wstring& dev){
    for (auto& d : g_dims) if (d.dev == dev) return d.wnd;
    return nullptr;
}

void OverlayClose(const std::wstring& dev){
    for (size_t i = 0; i < g_dims.size(); ++i)
        if (g_dims[i].dev == dev) {
            if (g_dims[i].wnd) PostMessageW(g_dims[i].wnd, WM_CLOSE, 0, 0);
            g_dims.erase(g_dims.begin() + i);
            return;
        }
}

void OverlayCloseAll(){
    for (auto& d : g_dims)
        if (d.wnd) PostMessageW(d.wnd, WM_CLOSE, 0, 0);
    g_dims.clear();
}

RECT OverlayMonitorRect(const std::wstring& dev){
    RECT r{};
    std::vector<HMONITOR> hs;
    EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR h, HDC, LPRECT, LPARAM lp) {
        ((std::vector<HMONITOR>*)lp)->push_back(h); return TRUE;
    }, (LPARAM)&hs);
    for (HMONITOR h : hs) {
        MONITORINFOEXW mi{};
        mi.cbSize = sizeof(mi);
        if (!GetMonitorInfoW(h, (MONITORINFO*)&mi)) continue;
        if (dev == mi.szDevice) r = mi.rcMonitor;
    }
    return r;
}

void OverlayApply(const std::wstring& dev, int blackPct){
    if (!g_gammaDim || blackPct <= 0) { OverlayClose(dev); return; }
    OverlayRegisterClass();
    HWND w = OverlayFind(dev);
    RECT r = OverlayMonitorRect(dev);
    if (!w) {
        w = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST |
                            WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
                            L"LumenDimWnd", L"", WS_POPUP,
                            r.left, r.top, r.right - r.left, r.bottom - r.top,
                            nullptr, nullptr, g_inst, nullptr);
        if (!w) return;
        SetLayeredWindowAttributes(w, 0, 0, LWA_ALPHA);
        ShowWindow(w, SW_SHOWNOACTIVATE);
        g_dims.push_back({dev, w});
    } else {
        SetWindowPos(w, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top,
                     SWP_NOACTIVATE | SWP_NOZORDER);
    }
    SetLayeredWindowAttributes(w, 0, (BYTE)(255 * std::min(94, blackPct) / 100), LWA_ALPHA);
    if (g_hwnd) SetWindowPos(w, g_hwnd, 0, 0, 0, 0,   // 遮罩垫到面板之下
                             SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

void OverlayPrune(){
    for (size_t i = g_dims.size(); i-- > 0;) {
        bool found = false;
        for (auto& m : g_mons) if (m.dev == g_dims[i].dev) { found = true; break; }
        if (!found) OverlayClose(g_dims[i].dev);
    }
    for (auto& d : g_dims) {
        RECT r = OverlayMonitorRect(d.dev);
        SetWindowPos(d.wnd, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top,
                     SWP_NOACTIVATE | SWP_NOZORDER);
    }
}

bool WriteOne(const std::wstring& dev, int pct, unsigned delayMs){
    if (g_gammaDim && dev != L"WMI") {          // 软件调光：gamma + 遮罩替代 DDC（HDR 固件锁亮度时用）
        float scale = 1.f;
        int dim = 0;
        ComputeDim(pct, &scale, &dim);          // 白电平补偿：pct = 总亮度（Windows 基准无关）
            bool ok = true;
            if (g_gammaDead.load()) {
                // gamma LUT 在此环境不生效：不再写 ramp，全部交给遮罩
            } else if (g_dispChangeTick && GetTickCount() - g_dispChangeTick < 2500) {
                g_dispChangeTick = 1;               // 切换静默期：延后，下次调节自动应用
            } else {
                ok = ApplyGammaScale(dev, scale);
            }
        if (g_msg) PostMessageW(g_msg, WM_DIM, (WPARAM)_wcsdup(dev.c_str()), (LPARAM)dim);
        if (delayMs) Sleep(delayMs);
        return ok;
    }
    if (dev == L"WMI") {
        // 内置屏亮度：优先原生 ExecMethod（实测 ~9ms）；失败一次即降级到
        // PowerShell 子进程通路（~400ms/次：进程冷启动 + CIM 会话），直到进程重启
        bool ok = false;
        if (g_wmi.nativeOk.load(std::memory_order_relaxed)) {
            ok = g_wmi.Write(pct);
            if (!ok) g_wmi.nativeOk.store(false, std::memory_order_relaxed);
        }
        if (!ok) ok = WriteWmiCim(pct);
        if (delayMs) Sleep(delayMs);
        return ok;
    }
    std::vector<HMONITOR> hs;
    EnumDisplayMonitors(nullptr, nullptr, MonEnum, (LPARAM)&hs);
    for (HMONITOR h : hs) {
        MONITORINFOEXW mi{};
        mi.cbSize = sizeof(mi);
        if (!GetMonitorInfoW(h, (MONITORINFO*)&mi)) continue;
        if (dev != mi.szDevice) continue;

        DWORD cnt = 0;
        if (!GetNumberOfPhysicalMonitorsFromHMONITOR(h, &cnt) || cnt == 0) continue;

        std::vector<PHYSICAL_MONITOR> v(cnt);
        if (!GetPhysicalMonitorsFromHMONITOR(h, cnt, v.data())) continue;

        bool any = false;
        for (DWORD i = 0; i < cnt; ++i) {
            DWORD mn = 0, cur = 0, mx = 0;
            if (!GetMonitorBrightness(v[i].hPhysicalMonitor, &mn, &cur, &mx) || mx <= mn) continue;
            DWORD raw = mn + (DWORD)((pct * (mx - mn) + 50) / 100);
            // 读回校验：部分显示器（Redmi 238NFS 等）切到非标准显示模式后，固件静默丢弃
            // DDC/CI 写入但 API 仍返回成功（假成功）——旧逻辑此时返回 true，面板永远不提示。
            // 写入后读回比对（±1 容忍舍入），不符且设备未进冷却则重试一次；仍不符视为失败，
            // 让面板红字（S_FAIL）出现，用户可自查显示模式 / DDC/CI 开关。
            bool done = SetMonitorBrightness(v[i].hPhysicalMonitor, raw) != FALSE;
            if (done) {
                DWORD back = 0;
                if (GetMonitorBrightness(v[i].hPhysicalMonitor, &mn, &back, &mx)) {
                    long d = (long)back - (long)raw;
                    if (d < -1 || d > 1) {
                        bool retry = g_verifyDeadUntil.load() <= (long long)GetTickCount64();
                        if (retry) {
                            Sleep(50);
                            done = SetMonitorBrightness(v[i].hPhysicalMonitor, raw) != FALSE;
                            DWORD rb = 0;
                            if (done && GetMonitorBrightness(v[i].hPhysicalMonitor, &mn, &rb, &mx)) {
                                d = (long)rb - (long)raw;
                                if (d < -1 || d > 1) done = false;
                            }
                            if (!done) g_verifyDeadUntil.store((long long)GetTickCount64() + 5000);
                        } else {
                            done = false;   // 冷却期内：不再花重试开销，直接判失败
                        }
                    }
                }
            }
            if (done) any = true;
        }
        DestroyPhysicalMonitors(cnt, v.data());
        if (delayMs) Sleep(delayMs);
        return any;
    }
    return false;
}


struct DciAci2 {
    DISPLAYCONFIG_DEVICE_INFO_HEADER header;
    UINT32 value;                 // advancedColorActive = bit1
    UINT32 colorEncoding;
    UINT32 bitsPerColorChannel;
    UINT32 activeColorMode;       // 0 SDR / 1 WCG / 2 HDR
};

bool SetMonitorPowerDDC(const std::wstring& dev, DWORD mode){
    std::vector<HMONITOR> hs;
    EnumDisplayMonitors(nullptr, nullptr, MonEnum, (LPARAM)&hs);
    for (HMONITOR h : hs) {
        MONITORINFOEXW mi{};
        mi.cbSize = sizeof(mi);
        if (!GetMonitorInfoW(h, (MONITORINFO*)&mi)) continue;
        if (dev != mi.szDevice) continue;
        DWORD cnt = 0;
        if (!GetNumberOfPhysicalMonitorsFromHMONITOR(h, &cnt) || cnt == 0) continue;
        std::vector<PHYSICAL_MONITOR> v(cnt);
        if (!GetPhysicalMonitorsFromHMONITOR(h, cnt, v.data())) continue;
        bool any = false;
        for (DWORD i = 0; i < cnt; ++i)
            if (SetVCPFeature(v[i].hPhysicalMonitor, 0xD6, mode)) any = true;
        DestroyPhysicalMonitors(cnt, v.data());
        return any;
    }
    return false;
}

int GetMonitorPowerDDC(const std::wstring& dev){
    std::vector<HMONITOR> hs;
    EnumDisplayMonitors(nullptr, nullptr, MonEnum, (LPARAM)&hs);
    for (HMONITOR h : hs) {
        MONITORINFOEXW mi{};
        mi.cbSize = sizeof(mi);
        if (!GetMonitorInfoW(h, (MONITORINFO*)&mi)) continue;
        if (dev != mi.szDevice) continue;
        DWORD cnt = 0;
        if (!GetNumberOfPhysicalMonitorsFromHMONITOR(h, &cnt) || cnt == 0) continue;
        std::vector<PHYSICAL_MONITOR> v(cnt);
        if (!GetPhysicalMonitorsFromHMONITOR(h, cnt, v.data())) continue;
        int val = -1;
        for (DWORD i = 0; i < cnt; ++i) {
            MC_VCP_CODE_TYPE type{};
            DWORD cur = 0, mx = 0;
            if (GetVCPFeatureAndVCPFeatureReply(v[i].hPhysicalMonitor, 0xD6, &type, &cur, &mx)) {
                val = (int)cur;
                break;
            }
        }
        DestroyPhysicalMonitors(cnt, v.data());
        return val;
    }
    return -1;
}

bool PowerOffDDC(const std::wstring& dev){
    for (DWORD mode : { 4u, 5u }) {
        if (!SetMonitorPowerDDC(dev, mode)) continue;
        Sleep(200);
        int cur = GetMonitorPowerDDC(dev);
        if (cur < 0 || cur != 1) return true;
    }
    return false;
}

bool MonUnsafeOsd(const Mon& m){
    if (m.key.rfind(L"MONITOR\\", 0) != 0) return false;
    size_t vs = wcslen(L"MONITOR\\");
    for (auto& v : kOsdUnsafeVendors)
        if (_wcsnicmp(m.key.c_str() + vs, v, 3) == 0) return true;
    return false;
}

void TurnOffSelectedScreen(){
    if (g_screenOff || g_restoring) return;
    if (g_idleDimmed) {                // 静止降暗中熄屏：先恢复基准再快照，唤醒后亮度才正确
        g_idleDimmed = false;
        if (g_autoRamp) AutoRampStop();
        Post(g_dimBase);
    }
    g_offDevs.clear();
    g_offSaved.clear();
    g_offAll = false;
    if (g_mons.empty()) g_mons = Scan();

    auto snapFor = [&] (const Mon& m) -> int {
        // gammaDim 模式下 DDC 回读无意义，快照取注册表 Last_<key>（UI 值）
        int snap = m.pct;
        if (g_gammaDim) snap = RegGet((L"Last_" + m.key).c_str(), m.pct);
        return (snap < 0 || snap > 100) ? 50 : snap;
    };

    if (g_sel >= 0 && g_sel < (int)g_mons.size()) {
        const Mon& m = g_mons[g_sel];
        if (m.dev != L"WMI" && g_ddcOff) {
            g_offDevs.push_back(m.dev);
            g_offSaved.push_back(snapFor(m));
        } else {
            g_offAll = true;   // 内置屏无 DDC 通道 / 未开精确熄屏 → 系统广播
        }
        RegPut((L"Last_" + m.key).c_str(), m.pct);
    } else {
        for (auto& m : g_mons) {
            if (!m.controllable) continue;
            if (m.dev != L"WMI" && g_ddcOff) {
                g_offDevs.push_back(m.dev);
                g_offSaved.push_back(snapFor(m));
            } else {
                g_offAll = true;
            }
            RegPut((L"Last_" + m.key).c_str(), m.pct);
        }
        g_offAll = true;   // 「全部显示器」一律广播覆盖未被 DDC 覆盖的屏
    }

    // DDC 熄屏 + 黑名单厂商（KTC 等 MStar 方案）：系统确认框，默认「否」；取消即整体改走系统广播
    if (!g_offDevs.empty()) {
        bool unsafe = false;
        for (auto& m : g_mons)
            if (m.dev != L"WMI" && MonUnsafeOsd(m)) { unsafe = true; break; }
        if (unsafe) {
            int mb = MessageBoxW(HWND_TOPMOST, tr(S_KILLWARN), L"lumen",
                                 MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2 | MB_SETFOREGROUND);
            if (mb != IDYES) {
                g_offDevs.clear();
                g_offSaved.clear();
                g_offAll = true;
            }
        }
    }

    if (g_offDevs.empty() && !g_offAll) return;

    bool ddcFail = false;
    for (auto& dev : g_offDevs) if (!PowerOffDDC(dev)) ddcFail = true;
    if (g_offAll || ddcFail)   // DDC 电源寄存器不被支持时，退回系统级关屏
        PostMessageW(HWND_BROADCAST, WM_SYSCOMMAND, SC_MONITORPOWER, (LPARAM)2);

    g_screenOff = true;
    IdleDimReset();                    // 熄屏：清降暗态，唤醒后重新计时
    g_offAt = GetTickCount();
    {   // 记录熄屏时的输入时间戳：点击按钮本身也会更新它，不能拿它当「用户又动了」
        LASTINPUTINFO li{};
        li.cbSize = sizeof(li);
        g_offInputBase = GetLastInputInfo(&li) ? li.dwTime : g_offAt;
    }
    SetTimer(g_msg, TMR_SCREENOFF, 150, nullptr);   // 轮询任意输入，熄屏后点亮并回放亮度
    ShowOsdMode(tr(S_RESTOFF));
    HidePanel();
}

bool RefreshHdrFlags(std::vector<Mon>& mons){
    UINT32 nPath = 0, nMode = 0;
    if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &nPath, &nMode) != ERROR_SUCCESS)
        return false;
    std::vector<DISPLAYCONFIG_PATH_INFO> paths(nPath);
    std::vector<DISPLAYCONFIG_MODE_INFO> modes(nMode);
    if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &nPath, paths.data(), &nMode,
                           modes.data(), nullptr) != ERROR_SUCCESS)
        return false;
    std::map<std::wstring, bool> hdrOf;
    std::map<std::wstring, ULONG> wlOf;
    std::wstring internalGdi;              // 内置面板对应的 GDI 设备名
    bool anyHdr = false;
    ULONG anyWl = 0;                       // 任一 HDR 路径的白电平（屏被 Scan 丢弃时兜底）
    for (UINT32 i = 0; i < nPath; ++i) {
        DISPLAYCONFIG_SOURCE_DEVICE_NAME src{};
        src.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME;
        src.header.size = sizeof(src);
        src.header.adapterId = paths[i].sourceInfo.adapterId;
        src.header.id = paths[i].sourceInfo.id;
        if (DisplayConfigGetDeviceInfo(&src.header) != ERROR_SUCCESS) continue;

        DciAci2 a{};
        a.header.type = (DISPLAYCONFIG_DEVICE_INFO_TYPE)DISPLAYCONFIG_DEVICE_INFO_GET_ADVANCED_COLOR_INFO_2;
        a.header.size = sizeof(a);
        a.header.adapterId = paths[i].targetInfo.adapterId;
        a.header.id = paths[i].targetInfo.id;
        bool hdr = false;
        if (DisplayConfigGetDeviceInfo(&a.header) == ERROR_SUCCESS) {
            hdr = a.activeColorMode == 2;   // 仅真 HDR；value 的 bit1 是高级色总开关，WCG 也会置位
        } else {
            DISPLAYCONFIG_GET_ADVANCED_COLOR_INFO b{};
            b.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_ADVANCED_COLOR_INFO;
            b.header.size = sizeof(b);
            b.header.adapterId = paths[i].targetInfo.adapterId;
            b.header.id = paths[i].targetInfo.id;
            if (DisplayConfigGetDeviceInfo(&b.header) == ERROR_SUCCESS)
                hdr = (b.value & 2) != 0;   // advancedColorEnabled
        }
        ULONG wl = 0;
        {
            struct WLQ { DISPLAYCONFIG_DEVICE_INFO_HEADER header; ULONG SDRWhiteLevel; } w{};
            w.header.type = (DISPLAYCONFIG_DEVICE_INFO_TYPE)DISPLAYCONFIG_DEVICE_INFO_GET_SDR_WHITE_LEVEL;
            w.header.size = sizeof(w);
            w.header.adapterId = paths[i].targetInfo.adapterId;
            w.header.id = paths[i].targetInfo.id;
            if (DisplayConfigGetDeviceInfo(&w.header) == ERROR_SUCCESS) wl = w.SDRWhiteLevel;
        }
        hdrOf[src.viewGdiDeviceName] = hdr;
        wlOf[src.viewGdiDeviceName] = wl;
        if (hdr) {
            anyHdr = true;
            if (!anyWl && wl) anyWl = wl;
        }
        // 内置面板：DISPLAYPORT_EMBEDDED(11) / UDI_EMBEDDED(13) / LVDS(6) / INTERNAL(0x80000000)
        UINT32 tech = (UINT32)paths[i].targetInfo.outputTechnology;
        bool embedded = (tech == 11 || tech == 13 || tech == 6 || tech == 0x80000000u);
        if (internalGdi.empty() && embedded)
            internalGdi = src.viewGdiDeviceName;
    }

    // 驱动没标内置面板时：取没有被任何 DDC 条目占用的 GDI 名作为内置屏
    if (internalGdi.empty()) {
        for (auto& kv : hdrOf) {
            bool used = false;
            for (auto& m : mons) if (!m.wmi && m.dev == kv.first) { used = true; break; }
            if (!used) { internalGdi = kv.first; break; }
        }
    }

    bool changed = false;
    for (auto& m : mons) {
        std::wstring key = m.dev;
        bool now = false;
        ULONG wl = 0;
        if (m.wmi && !internalGdi.empty()) {
            m.gdiDev = internalGdi;
            key = internalGdi;              // 用真实 GDI 名取 HDR 状态与白电平
        } else if (!m.wmi) {
            m.gdiDev = m.dev;
        }
        if (m.wmi && internalGdi.empty()) {
            now = anyHdr; wl = anyWl;      // 拓扑异常兜底：至少按真实 HDR 状态走，不退回 SDR
        } else {
            auto it = hdrOf.find(key);
            now = (it != hdrOf.end()) && it->second;
            auto iw = wlOf.find(key);
            wl = (iw != wlOf.end()) ? iw->second : 0;
        }
        if (now != m.hdr) { m.hdr = now; changed = true; }
        if (wl != m.sdrwl) { m.sdrwl = wl; changed = true; }
    }

    if (g_hdrAny.load() != anyHdr) { g_hdrAny.store(anyHdr); changed = true; }
    if (g_hdrAnyWl.load() != anyWl) { g_hdrAnyWl.store(anyWl); changed = true; }

    // 诊断用基准系数（不再参与 ComputeDim 换算）：优先取当前选中屏白电平 ÷ 标定最大值
    float baseL = 1.f;
    bool gotBase = false;
    if (g_wlMax >= 1500) {
        if (g_sel >= 0 && g_sel < (int)mons.size() && mons[g_sel].hdr && mons[g_sel].sdrwl >= 500) {
            baseL = (float)mons[g_sel].sdrwl / (float)g_wlMax;
            gotBase = true;
        } else {
            for (auto& m : mons)
                if (m.hdr && m.sdrwl >= 500) {
                    baseL = (float)m.sdrwl / (float)g_wlMax;
                    gotBase = true;
                    break;
                }
        }
        if (!gotBase && anyHdr && anyWl >= 500)
            baseL = (float)anyWl / (float)g_wlMax;   // 屏被 DDC 读失败丢掉时用真实白电平
    }
    if (baseL > 1.f) baseL = 1.f;
    if (baseL < 0.1f) baseL = 1.f;        // 异常值 → 退回 1
    g_baseL.store(baseL);
    return changed;
}

void ApplyNames(std::vector<Mon>& mons){
    TouchPageCache();                        // 校准页显示器名称异步到达
    std::map<std::wstring, std::wstring> cache;
    {
        std::lock_guard<std::mutex> lk(g_nm.m);
        cache = g_nm.names;
    }
    int generic = 0;
    for (auto& m : mons) {
        if (m.wmi) { m.name = tr(S_BUILTINSCR); continue; }
        auto it = cache.find(m.dev);
        if (it != cache.end() && !it->second.empty()) {
            m.name = it->second;
        } else {
            ++generic;
            wchar_t b[64];
            swprintf(b, 64, tr(S_GENERICFMT), generic);
            m.name = b;
        }
    }
    std::map<std::wstring, int> cnt, seen;
    for (auto& m : mons) ++cnt[m.name];
    for (auto& m : mons) {
        if (cnt[m.name] > 1) {
            int k = ++seen[m.name];
            m.name += L" (" + std::to_wstring(k) + L")";
        }
    }
}

void RefreshNamesAsync(){
    if (g_nm.busy.exchange(true)) return;
    if (g_nameTh.joinable()) g_nameTh.join();
    g_nameTh = std::thread([] {
        auto v = g_wmi.Names();
        {
            std::lock_guard<std::mutex> lk(g_nm.m);
            g_nm.names.clear();
            for (auto& p : v) if (!p.second.empty()) g_nm.names[p.first] = p.second;
        }
        g_nm.busy = false;
        PostMessageW(g_msg, WM_NAMES, 0, 0);
    });
}

// ---------------------------------------------------------------- 写入线程

struct Writer {
    std::mutex m;
    std::condition_variable cv;
    std::vector<std::pair<std::wstring, int>> jobs;   // (设备, 目标百分比)，各屏可不同（单屏偏移）
    bool has = false, quit = false;
    std::thread th;
    std::atomic<long long> sickUntil{0};   // DDC 无响应冷却期（GetTickCount64 ms）：HDR 切换等场景
                                           // DDC 会短暂死亡，阻塞式写入 API 无超时，线程可能永久卡死

    void Start() { th = std::thread([this] { Run(); }); }

    void Post(std::vector<std::pair<std::wstring, int>> dp) {
        { std::lock_guard<std::mutex> lk(m); jobs = std::move(dp); has = true; }
        cv.notify_one();
    }

    void Stop() {
        { std::lock_guard<std::mutex> lk(m); quit = true; }
        cv.notify_one();
        if (th.joinable()) th.join();
    }

    void Run() {
        CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        auto last = std::chrono::steady_clock::now() - std::chrono::milliseconds(500);
        for (;;) {
            std::vector<std::pair<std::wstring, int>> dp;
            {
                std::unique_lock<std::mutex> lk(m);
                cv.wait(lk, [this] { return has || quit; });
                if (quit) break;
                dp = std::move(jobs);
                has = false;
            }
            int gapMs = std::max(16, g_cfgDelay);
            auto gap = std::chrono::milliseconds(gapMs) - (std::chrono::steady_clock::now() - last);
            if (gap.count() > 0) std::this_thread::sleep_for(gap);

            if (GetTickCount64() < (ULONGLONG)sickUntil.load()) continue;   // 冷却期：丢弃硬件写入（状态层已记账；sickUntil 只为 0 或 now+8000，非负）

            // 写入放独立线程 + 4s 看门狗：DDC 卡死时放弃该批（子线程自行了结），
            // 主循环继续服务后续调节，冷却 8s 后自动重试，避免一条死写拖垮全部亮度功能
            auto done = std::make_shared<std::atomic<bool>>(false);
            auto okv = std::make_shared<std::atomic<bool>>(true);
            std::thread([dp, done, okv]() {
                bool o = true;
                for (auto& j : dp) if (!WriteOne(j.first, j.second, 0)) o = false;
                okv->store(o);
                done->store(true);
            }).detach();
            for (int i = 0; i < 80 && !done->load(); ++i) Sleep(50);

            bool ok;
            if (done->load()) {
                ok = okv->load();
            } else {
                ok = false;
                sickUntil.store((long long)GetTickCount64() + 8000);
            }
            g_fail = !ok;
            last = std::chrono::steady_clock::now();
        }
        CoUninitialize();
    }
};

static Writer g_writer;

void RestoreFromScreenOff(){
    if (!g_screenOff) return;
    g_screenOff = false;
    g_restoring = true;
    ShowOsdMode(tr(S_RESTON));

    std::vector<std::wstring> devs = g_offDevs;
    std::vector<int> saved = g_offSaved;
    g_offDevs.clear();
    g_offSaved.clear();

    std::thread([devs, saved]() {
        CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        for (size_t i = 0; i < devs.size(); ++i) {
            SetMonitorPowerDDC(devs[i], 1);   // 1 = On
            Sleep(350);
            SetMonitorPowerDDC(devs[i], 1);   // 部分固件需二次点亮
            g_writer.Post({ { devs[i], saved[i] } });
        }
        CoUninitialize();
        g_restoring = false;
    }).detach();
}

void Post(int pct){
    if (g_screenOff) return;   // 熄屏期间禁止写亮度：避免污染 Last_<key> 记忆（恢复走 g_writer.Post 绕过此入口）
    if (g_autoRamp && !g_rampPost) AutoRampStop();   // 过渡期间用户手动调节：立即取消过渡，尊重手动值
    pct = std::max(0, std::min(100, pct));
    g_val = pct;
    std::vector<std::pair<std::wstring, int>> dp;   // 单屏偏移只在「全部显示器」同步时叠加
    if (g_sel >= 0 && g_sel < (int)g_mons.size()) {
        dp.push_back({ g_mons[g_sel].dev, pct });
    } else {
        for (auto& m : g_mons) if (m.controllable)
            dp.push_back({ m.dev, std::max(0, std::min(100, pct + m.off)) });
    }
    for (auto& j : dp)
        for (auto& m : g_mons)
            if (m.dev == j.first) {
                m.pct = j.second;                                          // 记录实际落到的值（含偏移）
                RegPut((L"Last_" + m.key).c_str(), j.second);              // 唤醒/重启后按实际值恢复
            }
    g_writer.Post(std::move(dp));   // 注意：dp 已被 move，记账必须放在这之前
    if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
    BadgeInvalidate();              // 贴片读数与面板同源，任何亮度变化立即跟上
}

void Adjust(int delta){
    if (g_mons.empty()) g_mons = Scan();
    if (g_sel >= 0 && g_sel < (int)g_mons.size()) {
        Post(g_mons[g_sel].pct + delta);
        return;
    }
    int sum = 0, n = 0;
    for (auto& m : g_mons) if (m.controllable) { sum += m.pct; ++n; }
    Post((n ? sum / n : g_val) + delta);
}

void RestoreBrightness(bool force ){
    for (auto& m : g_mons) {
        if (!m.controllable) continue;
        int last = RegGet((L"Last_" + m.key).c_str(), -1);
        if (last < 0 || last > 100) continue;
        if (g_gammaDim && m.dev != L"WMI") {
            // gamma 状态不跨进程存活：无论 DDC 回读值是否一致，启动都必须重放
            m.pct = last;
            g_writer.Post({ { m.dev, last } });
            continue;
        }
        if (!force && last == m.pct) continue;
        m.pct = last;
        g_writer.Post({ { m.dev, last } });
    }
    int sum = 0, n = 0;
    for (auto& m : g_mons) if (m.controllable) { sum += m.pct; ++n; }
    if (n) g_val = sum / n;
}

void CopyDiagnostics(){
    if (g_mons.empty()) g_mons = Scan();
    std::wstring t = std::wstring(L"lumen ") + APP_VERSION;
    wchar_t b[320];
    swprintf(b, 320, L"\r\nlang=%d theme=%d step=%d ddc=%d auto=%d(%d-%d) autostart=%d gamma=%d wheel=%d/%d key=%d badge=%d hookFail=%d",
             g_lang, g_cfgTheme, g_step, g_cfgDelay, g_cfgAuto, g_cfgStartH, g_cfgEndH,
             g_cfgStart, g_gammaDim, g_wheelTray, g_wheelPanel, g_keyBright, g_cfgBadge, g_hookDead ? 1 : 0);
    t += b;
    swprintf(b, 320, L"\r\nhotkeys: up=%ls down=%ls show=%ls",
             HotkeyText(g_hkUpMod, g_hkUpVk).c_str(),
             HotkeyText(g_hkDownMod, g_hkDownVk).c_str(),
             HotkeyText(g_hkShowMod, g_hkShowVk).c_str());
    t += b;
    swprintf(b, 320, L"\r\nhdrAny=%d hdrAnyWl=%lu baseL=%.3f gammaDead=%d wlMax=%d",
             g_hdrAny.load() ? 1 : 0, g_hdrAnyWl.load(), g_baseL.load(),
             g_gammaDead.load() ? 1 : 0, g_wlMax);
    t += b;
    for (auto& m : g_mons) {
        swprintf(b, 320, L"\r\nmonitor: %ls | key=%ls | dev=%ls | gdi=%ls | ctrl=%d pct=%d hdr=%d wl=%lu",
                 m.name.c_str(), m.key.c_str(), m.dev.c_str(), m.gdiDev.c_str(),
                 m.controllable ? 1 : 0, m.pct, m.hdr ? 1 : 0, m.sdrwl);
        t += b;
    }
    if (!OpenClipboard(g_msg)) return;
    EmptyClipboard();
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, (t.size() + 1) * sizeof(wchar_t));
    if (h) {
        memcpy(GlobalLock(h), t.c_str(), (t.size() + 1) * sizeof(wchar_t));
        GlobalUnlock(h);
        SetClipboardData(CF_UNICODETEXT, h);
    }
    CloseClipboard();
}



// ---- Writer 生命周期包装（Writer 结构私有于本模块，main.cpp 经此三个函数使用）----
void WriterStart() { g_writer.Start(); }
void WriterStop() { g_writer.Stop(); }
void WriterClearSick() { g_writer.sickUntil.store(0); }
