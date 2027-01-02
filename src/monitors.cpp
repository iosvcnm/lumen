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

    // 内置屏的 WMI 实例名（形如 DISPLAY\BOE0C8E\{...}\0002），用于与 DDC 条目去重
    std::wstring InstanceName() {
        std::lock_guard<std::mutex> lk(m);
        if (!EnsureLocked()) return L"";
        IEnumWbemClassObject* en = Query(L"SELECT InstanceName FROM WmiMonitorBrightness");
        if (!en) return L"";
        std::wstring out;
        IWbemClassObject* obj = nullptr;
        ULONG n = 0;
        if (en->Next(1500, 1, &obj, &n) == S_OK && n == 1) {
            VARIANT v;
            VariantInit(&v);
            if (SUCCEEDED(obj->Get(L"InstanceName", 0, &v, nullptr, nullptr)) && v.vt == VT_BSTR && v.bstrVal)
                out = v.bstrVal;
            VariantClear(&v);
            obj->Release();
        }
        en->Release();
        return out;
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
                    HRESULT hr = svc->ExecMethod(path.bstrVal, mname, 0, nullptr, in, &outp, nullptr);
                    if (SUCCEEDED(hr) && outp) {
                        // 部分驱动没有返回对象/ReturnValue；保持原来的成功语义，避免误触发慢速回退。
                        // 有返回值时只有 0 才表示方法成功，不能把 HRESULT 成功当作亮度已写入。
                        VARIANT ret;
                        VariantInit(&ret);
                        HRESULT getHr = outp->Get(L"ReturnValue", 0, &ret, nullptr, nullptr);
                        if (SUCCEEDED(getHr)) {
                            HRESULT changeHr = VariantChangeType(&ret, &ret, 0, VT_UI4);
                            ok = SUCCEEDED(changeHr) && ret.ulVal == 0;
                        } else {
                            ok = true;
                        }
                        VariantClear(&ret);
                    }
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

// ---- HDR 下「真 SDR 调光」（未公开 API，Twinkle Tray 同路径）----
// GET_SDR_WHITE_LEVEL=11 读；SET 用 type 0xFFFFFFEE（-18）+ {SDRWhiteLevel, finalValue=1}。
// 数值 = 尼特 × 1000 / 80；Windows 滑条范围约 80–480 尼特，按 4 尼特步进。

int GetSdrWhiteNits(const std::wstring& dev){
    auto it = g_sdrTargets.find(dev);
    if (it == g_sdrTargets.end()) return 0;
    struct WLQ { DISPLAYCONFIG_DEVICE_INFO_HEADER header; ULONG SDRWhiteLevel; } q{};
    q.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SDR_WHITE_LEVEL;
    q.header.size = sizeof(q);
    q.header.adapterId = it->second.adapter;
    q.header.id = it->second.id;
    if (DisplayConfigGetDeviceInfo(&q.header) != ERROR_SUCCESS || !q.SDRWhiteLevel) return 0;
    return (int)(q.SDRWhiteLevel * 80 / 1000);
}

static int NormNits(int nits){
    nits = std::max(80, std::min(480, nits));
    return ((nits + 3) / 4) * 4;                // 系统按 4 尼特步进
}

static std::wstring MonKeyOf(const std::wstring& dev){
    for (auto& m : g_mons) if (m.dev == dev) return m.key;
    return L"";
}

bool SetSdrWhiteNits(const std::wstring& dev, int nits){
    auto it = g_sdrTargets.find(dev);
    if (it == g_sdrTargets.end()) return false;
    nits = NormNits(nits);
    struct WLS { DISPLAYCONFIG_DEVICE_INFO_HEADER header; unsigned int SDRWhiteLevel; unsigned char finalValue; } s{};
    s.header.type = (DISPLAYCONFIG_DEVICE_INFO_TYPE)0xFFFFFFEE;
    s.header.size = sizeof(s);
    s.header.adapterId = it->second.adapter;
    s.header.id = it->second.id;
    s.SDRWhiteLevel = (unsigned int)nits * 1000 / 80;
    s.finalValue = 1;
    return DisplayConfigSetDeviceInfo(&s.header) == ERROR_SUCCESS;
}

bool SetDisplaySdrWhiteLevel(const std::wstring& dev, int nits, bool final){
    auto it = g_sdrTargets.find(dev);
    if (it == g_sdrTargets.end()) return false;
    nits = NormNits(nits);
    struct WLS { DISPLAYCONFIG_DEVICE_INFO_HEADER header; unsigned int SDRWhiteLevel; unsigned char finalValue; } s{};
    s.header.type = (DISPLAYCONFIG_DEVICE_INFO_TYPE)0xFFFFFFEE;
    s.header.size = sizeof(s);
    s.header.adapterId = it->second.adapter;
    s.header.id = it->second.id;
    s.SDRWhiteLevel = (unsigned int)nits * 1000 / 80;
    s.finalValue = final ? 1 : 0;          // 拖动中不持久化，松手才落盘
    if (DisplayConfigSetDeviceInfo(&s.header) != ERROR_SUCCESS) return false;

    // 本次设定即该屏的新基准：同步锚点、上次写入值（防止 SyncSdrAnchors 误判为外部改动）
    // 与内存读数（面板「HDR 基准 XXX nit」与状态行立即刷新，无需等 3s 轮询）
    it->second.anchorNits = nits;
    std::wstring key = MonKeyOf(dev);
    if (!key.empty()) {
        RegPut((L"SdrAnchor_" + key).c_str(), nits);
        RegPut((L"SdrLast_" + key).c_str(), nits);
    }
    for (auto& m : g_mons)
        if (m.dev == dev) m.sdrwl = (ULONG)nits * 1000 / 80;
    return true;
}

// 系统级 HDR 开关（未公开 API：DISPLAYCONFIG_DEVICE_INFO_SET_ADVANCED_COLOR_STATE = 12）。
// Twinkle Tray 同路径，无需管理员、不写注册表；结构体 { header; value(bit0=enableAdvancedColor) }。
bool SetAdvancedColorState(const std::wstring& dev, bool enable){
    auto it = g_sdrTargets.find(dev);
    if (it == g_sdrTargets.end()) return false;
    struct SETACS {
        DISPLAYCONFIG_DEVICE_INFO_HEADER header;
        UINT32 value;                 // bit0 = enableAdvancedColor
    } s{};
    s.header.type = (DISPLAYCONFIG_DEVICE_INFO_TYPE)DISPLAYCONFIG_DEVICE_INFO_SET_ADVANCED_COLOR_STATE;
    s.header.size = sizeof(s);
    s.header.adapterId = it->second.adapter;
    s.header.id = it->second.id;
    s.value = enable ? 1u : 0u;
    return DisplayConfigSetDeviceInfo(&s.header) == ERROR_SUCCESS;
}

bool SdrWhiteDim(const std::wstring& dev, int pct){
    auto it = g_sdrTargets.find(dev);
    if (it == g_sdrTargets.end()) return false;
    if (it->second.anchorNits <= 0) {
        int cur = GetSdrWhiteNits(dev);
        it->second.anchorNits = cur > 0 ? cur : 200;
    }
    int anchor = it->second.anchorNits;
    int floorPct = std::max(1, 80 * 100 / anchor);   // 触底档位：anchor × pct = 80 尼特（Windows 下限）
    int nits, dim = 0;
    if (pct >= floorPct) {
        nits = (pct >= 100) ? anchor : (anchor * pct + 50) / 100;
    } else {
        // 触底后用遮罩继续压暗（夜间低亮度）：从触底点到 0% 线性加深，最深 94%（透光 6%）
        nits = 80;
        dim = 100 - pct * 100 / floorPct;
    }
    int applied = NormNits(nits);
    if (!SetSdrWhiteNits(dev, nits)) return false;
    g_sdrUsed.store(true);
    g_sdrOverlay.store(dim > 0);
    std::wstring key = MonKeyOf(dev);
    if (!key.empty()) RegPut((L"SdrLast_" + key).c_str(), applied);   // 记录我们写入的值，供下次接管判断
    if (g_msg) PostMessageW(g_msg, WM_DIM, (WPARAM)_wcsdup(dev.c_str()), (LPARAM)dim);
    return true;
}

void CaptureSdrAnchors(){
    // Windows 会记住最后写入的白电平（HDR 关闭时无法还原：SDR 下 SET 不支持）。
    // 因此锚点必须持久化：若当前值 == 上次我们写入的值，说明用户没动滑条，沿用原锚点，
    // 否则视为用户自己调了滑条，以当前值为新锚点。
    for (auto& kv : g_sdrTargets) {
        int cur = GetSdrWhiteNits(kv.first);
        if (cur <= 0) continue;
        std::wstring key = MonKeyOf(kv.first);
        int anchorReg = key.empty() ? 0 : RegGet((L"SdrAnchor_" + key).c_str(), 0);
        int last     = key.empty() ? 0 : RegGet((L"SdrLast_" + key).c_str(), 0);
        kv.second.anchorNits = (anchorReg > 0 && last > 0 && cur == last) ? anchorReg : cur;
        if (!key.empty()) RegPut((L"SdrAnchor_" + key).c_str(), kv.second.anchorNits);
    }
}

// 用户直接拖 Windows「SDR 内容亮度」滑条：当前值 ≠ 我们上次写入的值 → 视为新的基准亮度。
// 采纳为新锚点，lumen 百分比回到 100%：滑条 = 基准，lumen = 相对基准的调暗比例。
bool SyncSdrAnchors(){
    if (!g_gammaEngaged) return false;
    bool changed = false;
    for (auto& kv : g_sdrTargets) {
        std::wstring key = MonKeyOf(kv.first);
        if (key.empty()) continue;
        int cur = GetSdrWhiteNits(kv.first);
        int last = RegGet((L"SdrLast_" + key).c_str(), 0);
        if (cur <= 0 || last <= 0 || cur == last) continue;
        kv.second.anchorNits = cur;
        RegPut((L"SdrAnchor_" + key).c_str(), cur);
        RegPut((L"SdrLast_" + key).c_str(), cur);
        for (auto& m : g_mons)
            if (m.dev == kv.first) { m.pct = 100; RegPut((L"Last_" + m.key).c_str(), 100); }
        changed = true;
    }
    if (changed) {
        // 采纳新锚点后必须重放：白电平已是用户拖到的值（再写等值），但触底遮罩/gamma
        // 还停在旧百分比上——不重放就会「滑条拉亮了，画面仍被遮罩压暗」。
        // Last_ 上面已更新，按记忆合并重放一次即可（顺带重算 g_val）。
        RestoreBrightness(true);
    }
    return changed;
}

void RestoreSdrWhiteAll(){
    for (auto& kv : g_sdrTargets)
        if (kv.second.anchorNits > 0) SetSdrWhiteNits(kv.first, kv.second.anchorNits);
}

// 内置面板对应的 GDI 设备名：按显示配置里输出接口的类型认（DISPLAYPORT_EMBEDDED 11 / UDI_EMBEDDED 13 /
// LVDS 6 / INTERNAL 0x80000000），与 RefreshHdrFlags 认内置屏是同一条规则。比拿 EDID 硬件 ID 去比对可靠：
// 外接屏的 EDID 可能和内置面板撞 ID。驱动没标接口类型时返回空，调用方退回硬件 ID 比对。
static std::wstring InternalPanelGdi(){
    UINT32 nPath = 0, nMode = 0;
    if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &nPath, &nMode) != ERROR_SUCCESS) return L"";
    std::vector<DISPLAYCONFIG_PATH_INFO> paths(nPath);
    std::vector<DISPLAYCONFIG_MODE_INFO> modes(nMode);
    if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &nPath, paths.data(), &nMode,
                           modes.data(), nullptr) != ERROR_SUCCESS) return L"";
    for (UINT32 i = 0; i < nPath; ++i) {
        UINT32 tech = (UINT32)paths[i].targetInfo.outputTechnology;
        if (tech != 11 && tech != 13 && tech != 6 && tech != 0x80000000u) continue;
        DISPLAYCONFIG_SOURCE_DEVICE_NAME src{};
        src.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME;
        src.header.size = sizeof(src);
        src.header.adapterId = paths[i].sourceInfo.adapterId;
        src.header.id = paths[i].sourceInfo.id;
        if (DisplayConfigGetDeviceInfo(&src.header) == ERROR_SUCCESS) return src.viewGdiDeviceName;
    }
    return L"";
}

// DDC 读一次亮度；mx<=mn 视为读失败。Scan 在失败时会再调一次 ReadBri 重试（见 issue #14）。
static bool ReadBri(HANDLE h, DWORD* mn, DWORD* cur, DWORD* mx){
    return GetMonitorBrightness(h, mn, cur, mx) && *mx > *mn;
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

        // HDR 切换等显示模式变化后数秒内 DDC 可能整体失联：此窗口跳过阻塞式回读，
        // 避免界面卡死；可调判定与百分比沿用 Last_ 记忆，不会把屏误判为不可调
        bool changeWindow = g_dispChangeTick && GetTickCount() - g_dispChangeTick < 3000;
        for (DWORD i = 0; i < cnt; ++i) {
            DWORD mn = 0, cur = 0, mx = 0;
            bool ok;
            if (changeWindow) {
                ok = true;   // 切换窗口内不做阻塞回读：先按可调处理，TMR_RESCAN 再用真实 DDC 状态修正
                             // （旧逻辑按 Last_ 记忆判定，新装/键变化时会把屏误判为「0 台可控」）
            } else {
                ok = ReadBri(arr.v[i].hPhysicalMonitor, &mn, &cur, &mx);
                if (!ok) {
                    // 偶发读失败：立刻重试一次再下结论（仅失败路径多一次 DDC 往返）。见 issue #14
                    DWORD mn2 = 0, cur2 = 0, mx2 = 0;
                    ok = ReadBri(arr.v[i].hPhysicalMonitor, &mn2, &cur2, &mx2);
                    if (ok) { mn = mn2; cur = cur2; mx = mx2; }
                }
            }
            Mon m;
            m.dev = mi.szDevice;
            m.gdiDev = mi.szDevice;
            m.key = MonitorKey(mi.szDevice);
            m.off = std::max(-25, std::min(25, RegGet((L"Off_" + m.key).c_str(), 0)));
            m.name = arr.v[i].szPhysicalMonitorDescription;
            if (m.name.empty()) m.name = mi.szDevice;
            m.controllable = ok;
            m.primary = (mi.dwFlags & MONITORINFOF_PRIMARY) != 0;
            m.mn = mn; m.mx = mx ? mx : 100;
            int last = RegGet((L"Last_" + m.key).c_str(), -1);   // -1 = 无记忆
            bool hasMem = (last >= 0 && last <= 100);
            m.hasMemory = hasMem;
            if (changeWindow || GammaActive()) {
                // 软件调光 / 切换窗口：DDC 回读不可靠，百分比用 lumen 自己的记忆（Last_<key>）
                m.pct = hasMem ? last : 50;
            } else if (ok) {
                m.pct = (int)((cur - mn) * 100u / (mx - mn));
            } else {
                // 读失败：不再丢弃整块屏。有记忆就用记忆值做基准（hasMemory=true → 仍算可调），
                // 没有记忆则保留屏但标为不可调（pct 仅占位，从不参与写入/取平均）。
                m.pct = hasMem ? last : 50;
            }
            out.push_back(m);
        }
    }

    int wv = g_wmi.Read();
    if (wv >= 0) {
        // 内置屏若同时暴露 DDC 通道，会与 WMI 条目重复（同一块面板出现两次）：
        // 用 WMI InstanceName（DISPLAY\BOE0C8E\{...}\0002）与 DDC 条目键（MONITOR\...）比对，
        // 命中则只保留一条：DDC 可调 → 用 DDC；DDC 不可调 → 用 WMI 条目替换它
        // WMI InstanceName 形如 DISPLAY\BOE0C8E\5&...&UID4355_0，与 DDC 键 MONITOR\BOE0C8E\{...}\0002
        // 后缀格式不同，只能取硬件 ID 段（EDID 厂商+型号，如 BOE0C8E）比对
        auto hwid = [](const std::wstring& s) -> std::wstring {
            size_t p1 = s.find(L'\\');
            if (p1 == std::wstring::npos) return L"";
            size_t p2 = s.find(L'\\', p1 + 1);
            return s.substr(p1 + 1, p2 == std::wstring::npos ? std::wstring::npos : p2 - p1 - 1);
        };
        // 内置面板优先按接口类型认（InternalPanelGdi），驱动没标时才退回按 EDID 硬件 ID 比对
        std::wstring internalGdi = InternalPanelGdi();
        int dup = -1;
        if (!internalGdi.empty())
            for (int i = 0; i < (int)out.size(); ++i)
                if (out[i].dev == internalGdi) { dup = i; break; }
        if (dup < 0) {
            std::wstring hid = hwid(g_wmi.InstanceName());
            if (!hid.empty())
                for (int i = 0; i < (int)out.size(); ++i)
                    if (lstrcmpiW(hwid(out[i].key).c_str(), hid.c_str()) == 0) { dup = i; break; }
        }
        if (dup >= 0) {
            // 同一块内置面板，这次走 DDC 通路。身份必须固定成 "WMI"：以前它保留 DDC 条目自己的身份
            // （key=MONITOR\…、名字「通用外接显示器 N」），DDC 读不到时才换成 WMI 伪条目，而显示变化后的
            // 切换窗口里又会被强制当成 DDC 可用——同一块屏在两种身份之间跳，保存的选择匹配不上（贴片读数
            // 变成「全部显示器 (N 台)」），记忆亮度/偏移也串到另一份注册表值上。
            Mon& m = out[dup];
            m.key = L"WMI";
            m.off = std::max(-25, std::min(25, RegGet(L"Off_WMI", 0)));
            if (!m.controllable) {
                // DDC 读失败但 WMI 在线：内置面板本身可调，改走 WMI 通路，别当成不可调（否则整块屏被误判）。
                m.controllable = true;
                m.wmi = true;
                m.dev = L"WMI";              // 写入走 WmiSetBrightness
                m.gdiDev = internalGdi;      // 保留真实 GDI 名供 RefreshHdrFlags / 贴片使用
                m.pct = std::min(100, wv);   // 用 WMI 读到的真实亮度，而不是占位值
            }
            if ((g_dispChangeTick && GetTickCount() - g_dispChangeTick < 3000) || GammaActive()) {
                m.pct = RegGet(L"Last_WMI", 50);
                if (m.pct < 0 || m.pct > 100) m.pct = 50;
            }
        } else {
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
    static int s_bad = 0;
    if (ok) {
        s_bad = 0;                        // 成功即清零：只有连续失败才判定 LUT 不生效
    } else if (++s_bad >= 2) {
        g_gammaDead.store(true);          // 连续两次读回不符：此环境 LUT 不生效，转全区间遮罩
        const RampBak* b = FindRampBak(dev);
        if (b) SetDeviceGammaRamp(dc, (LPVOID)b->r);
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
    if (GammaActive() && dev != L"WMI") {      // 软件调光：gamma + 遮罩替代 DDC（HDR 固件锁亮度时用）
        // HDR 下优先「真 SDR 调光」：直接写显示器 SDR 白电平（不发灰、不掉对比），
        // 成功则不再走 gamma/遮罩；失败（旧系统/驱动不支持）回退原 gamma 通路
        if (g_hdrAny.load() && SdrWhiteDim(dev, pct)) {
            if (delayMs) Sleep(delayMs);
            return true;
        }
        g_sdrUsed.store(false);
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
        LOGDBG(L"wmi", L"write pct=%d ok=%d", pct, (int)ok);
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
        IdleDimReset();                // 清降暗态 + 终止在途 ramp（语义与熄屏/屏保一致）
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
            if (!Adjustable(m)) continue;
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
    std::map<std::wstring, bool> capOf;      // advancedColorSupported（是否支持 HDR 开关）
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
        bool cap = false;
        {
            // 显示器是否支持高级色（bit0 = advancedColorSupported）：HDR 开关按钮据此置灰
            DISPLAYCONFIG_GET_ADVANCED_COLOR_INFO ci{};
            ci.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_ADVANCED_COLOR_INFO;
            ci.header.size = sizeof(ci);
            ci.header.adapterId = paths[i].targetInfo.adapterId;
            ci.header.id = paths[i].targetInfo.id;
            if (DisplayConfigGetDeviceInfo(&ci.header) == ERROR_SUCCESS)
                cap = (ci.value & 1) != 0;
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
        capOf[src.viewGdiDeviceName] = cap;
        {
            // 记录 SDR 白电平写入目标（adapter/target）；锚点只在首次拿到真实值时填，
            // 之后由 CaptureSdrAnchors 在接管时刷新
            SdrTarget t{};
            t.adapter = paths[i].targetInfo.adapterId;
            t.id = paths[i].targetInfo.id;
            auto it = g_sdrTargets.find(src.viewGdiDeviceName);
            if (it == g_sdrTargets.end()) {
                t.anchorNits = wl ? (int)(wl * 80 / 1000) : 0;
                g_sdrTargets[src.viewGdiDeviceName] = t;
            } else {
                it->second.adapter = t.adapter;
                it->second.id = t.id;
                if (it->second.anchorNits <= 0 && wl) it->second.anchorNits = (int)(wl * 80 / 1000);
            }
        }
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

    bool changed = false, hdrFlip = false;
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
        {
            // HDR 能力（advancedColorSupported）：内置屏反查 GDI 名；拓扑异常兜底为 anyHdr
            bool cap = false;
            auto ic = capOf.find(key);
            if (ic != capOf.end()) cap = ic->second;
            else if (m.wmi && internalGdi.empty()) cap = anyHdr;
            if (cap != m.hdrCapable) { m.hdrCapable = cap; changed = true; }
        }
        if (now != m.hdr) { m.hdr = now; changed = true; hdrFlip = true; }
        if (wl != m.sdrwl) { m.sdrwl = wl; changed = true; }
    }

    if (g_hdrAny.load() != anyHdr) { g_hdrAny.store(anyHdr); changed = true; }
    if (g_hdrAnyWl.load() != anyWl) { g_hdrAnyWl.store(anyWl); changed = true; }
    if (hdrFlip) g_gammaDead.store(false);   // HDR 开关会重建显示链路：给 gamma LUT 一次重新判定的机会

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
        // 自定义名（Name_<key>）：只读加载、读时裁剪；绝不覆盖 m.name（原始 EDID/回退名照常计算）
        m.customName = TrimName(RegGetStr((L"Name_" + m.key).c_str(), L""));
        if (m.wmi || m.key == L"WMI") { m.name = tr(S_BUILTINSCR); continue; }   // 内置面板身份固定，两种通路同名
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

// 异步取显示器友好名。线程自己初始化 COM：它可能抢在写入线程之前第一个用到 WMI，
// 不初始化的话 CoCreateInstance 直接失败、名字取不回来。取完投递 WM_NAMES，wParam=1 表示没取到。
void RefreshNamesAsync(){
    if (g_nm.busy.exchange(true)) return;
    if (g_nameTh.joinable()) g_nameTh.join();
    g_nameTh = std::thread([] {
        CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        auto v = g_wmi.Names();
        {
            std::lock_guard<std::mutex> lk(g_nm.m);
            g_nm.names.clear();
            for (auto& p : v) if (!p.second.empty()) g_nm.names[p.first] = p.second;
        }
        g_nm.busy = false;
        PostMessageW(g_msg, WM_NAMES, v.empty() ? 1 : 0, 0);
        CoUninitialize();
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

            if (GetTickCount64() < (ULONGLONG)sickUntil.load()) {
                // 冷却期：不丢本批，挂起后 200ms 复查一次；期间有新调节会覆盖为最新值，
                // 冷却结束后自动补写（旧逻辑直接丢弃，表现为「调了屏幕没反应」）
                { std::lock_guard<std::mutex> lk(m); if (!has) { jobs = std::move(dp); has = true; } }
                Sleep(200);
                continue;
            }

            // 写入放独立线程 + 4s 看门狗：DDC 卡死时放弃该批（子线程自行了结），
            // 主循环继续服务后续调节，冷却 8s 后自动重试，避免一条死写拖垮全部亮度功能
            auto done = std::make_shared<std::atomic<bool>>(false);
            auto okv = std::make_shared<std::atomic<bool>>(true);
            auto ddcv = std::make_shared<std::atomic<bool>>(false);
            bool anyDdc = false;
            for (auto& j : dp) if (j.first != L"WMI") { anyDdc = true; break; }
            std::thread([dp, done, okv, ddcv]() {
                bool o = true, dd = false;
                for (auto& j : dp) {
                    bool r = WriteOne(j.first, j.second, 0);
                    if (!r) { o = false; if (j.first != L"WMI") dd = true; }
                }
                okv->store(o);
                ddcv->store(dd);
                done->store(true);
            }).detach();
            for (int i = 0; i < 80 && !done->load(); ++i) Sleep(50);

            bool ok;
            if (done->load()) {
                ok = okv->load();
                g_failDdc = ddcv->load();
            } else {
                ok = false;
                g_failDdc = anyDdc;   // 超时多为 DDC 卡死
                sickUntil.store((long long)GetTickCount64() + 8000);
            }
            g_fail = !ok;

            // HDR 下 DDC 亮度被固件锁定（0x10 写入被拒/被忽略）：自动启用软件调光（=2 自动态），
            // 并把本批按 gamma 通路重放。HDR 关闭后由 TMR_HDR_POLL 自动回退；
            // 用户把模式设为「关」或「始终开启」时不进入自动切换。
            if (!ok && g_failDdc && g_hdrAny.load() && g_gammaDim == 2 && !g_gammaEngaged) {
                g_gammaEngaged = true;     // 仅运行时状态：HDR 关闭后自动解除，不写注册表
                g_gammaDead.store(false);  // 进入软件调光：重新判定 LUT，避免继承旧锁存直接落全遮罩
                sickUntil.store(0);        // 已切走 DDC，冷却不再需要，否则重放会被吞掉
                if (g_msg) PostMessageW(g_msg, WM_AUTOGAMMA, 0, 0);
                std::lock_guard<std::mutex> lk(m);
                if (!has) { jobs = dp; has = true; cv.notify_one(); }   // 已有更新的调节值则不覆盖
            }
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
    IdleDimRestartTimer();                // 熄屏唤醒不继承熄屏期间/之前的空闲时长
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

void Post(int pct, BrightnessWriteKind kind){
    if (g_screenOff) return;   // 熄屏期间禁止写亮度：避免污染 Last_<key> 记忆（恢复走 g_writer.Post 绕过此入口）
    if (g_autoRamp && kind == BrightnessWriteKind::User) AutoRampStop();   // 过渡期间用户手动调节：立即取消过渡，尊重手动值
    // 选中单屏但本次读失败又没有记忆值：不写入、也不改 g_val，避免用假基准把屏写飞（issue #14）
    if (g_sel >= 0 && g_sel < (int)g_mons.size() && !Adjustable(g_mons[g_sel])) return;
    pct = std::max(0, std::min(100, pct));
    std::vector<std::pair<std::wstring, int>> dp;   // 单屏偏移只在「全部显示器」同步时叠加
    if (g_sel >= 0 && g_sel < (int)g_mons.size()) {
        dp.push_back({ g_mons[g_sel].dev, pct });
    } else {
        for (auto& m : g_mons) if (Adjustable(m))
            dp.push_back({ m.dev, std::max(0, std::min(100, pct + m.off)) });
    }
    if (dp.empty()) return;   // 没有任何可写目标（屏都读不到且无记忆）：不改 g_val，不落盘
    g_val = pct;
    // 降暗期间用户手动调节：同步降暗基准（与 IdleDimTick 的"基准被改"分支同语义），
    // 否则恢复分支的 g_dimBase 是旧值——恢复时会覆盖用户手动调的新亮度。
    // 仅用户调节会更新恢复基准；ramp 与 HDR/软件调光的系统通路重放不得改写用户意图。
    if (SyncIdleDimBase(g_idleDimmed, kind)) { g_dimBase = pct; g_dimTarget = dimPctOf(g_dimBase); }
    // 过渡中（ramp 的中间步）：只写硬件、不落 Last_ —— 中间值不是用户意图，落盘会让
    // 切换窗口内的 RestoreBrightness(true)（WM_DISPLAYCHANGE 等）与重启恢复读到暗值闪跳（issue #15）。
    // 收尾由 AutoRampTick 的 Post(g_autoTo, User)（恢复已退出降暗态）负责落盘。
    bool persist = PersistBrightnessWrite(g_idleDimmed, kind);
    for (auto& j : dp)
        for (auto& m : g_mons)
            if (m.dev == j.first) {
                m.pct = j.second;                                          // 记录实际落到的值（含偏移）
                if (persist) RegPut((L"Last_" + m.key).c_str(), j.second); // 唤醒/重启后按实际值恢复
            }
    g_writer.Post(std::move(dp));   // 注意：dp 已被 move，记账必须放在这之前
    if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
    BadgeInvalidate();              // 贴片读数与面板同源，任何亮度变化立即跟上
}

void Adjust(int delta){
    if (g_mons.empty()) g_mons = Scan();
    if (g_sel >= 0 && g_sel < (int)g_mons.size()) {
        if (!Adjustable(g_mons[g_sel])) return;   // 选中屏无值：跳过，不退回别的屏平均值（避免串屏跳变）
        Post(g_mons[g_sel].pct + delta);
        return;
    }
    int sum = 0, n = 0;
    for (auto& m : g_mons) if (Adjustable(m)) { sum += m.pct; ++n; }
    if (!n) return;               // 没有可调屏：不写入
    Post(sum / n + delta);
}

void RestoreBrightness(bool force ){
    std::vector<std::pair<std::wstring, int>> jobs;   // 合并成一次投递：Post 是覆盖式，逐台发会丢任务
    for (auto& m : g_mons) {
        if (!Adjustable(m)) continue;
        int last = RegGet((L"Last_" + m.key).c_str(), -1);
        if (last < 0 || last > 100) continue;
        if (GammaActive() && m.dev != L"WMI") {
            // gamma 状态不跨进程存活：无论 DDC 回读值是否一致，启动都必须重放
            m.pct = last;
            jobs.push_back({ m.dev, last });
            continue;
        }
        if (!force && last == m.pct) continue;
        m.pct = last;
        jobs.push_back({ m.dev, last });
    }
    if (!jobs.empty()) g_writer.Post(std::move(jobs));
    SyncValToSelection();         // g_val 跟着选择走；以前这里一律取所有屏的平均值，选中单屏时是错的
}

void CopyDiagnostics(){
    if (g_mons.empty()) g_mons = Scan();
    std::wstring t = std::wstring(L"lumen ") + APP_VERSION;
    wchar_t b[320];
    swprintf(b, 320, L"\r\nlang=%d theme=%d step=%d ddc=%d auto=%d(%d-%d) autostart=%d gamma=%d engaged=%d wheel=%d/%d key=%d badge=%d hookFail=%d",
             g_lang, g_cfgTheme, g_step, g_cfgDelay, g_cfgAuto, g_cfgStartH, g_cfgEndH,
             g_cfgStart, g_gammaDim, g_gammaEngaged ? 1 : 0, g_wheelTray, g_wheelPanel, g_keyBright, g_cfgBadge, g_hookDead ? 1 : 0);
    t += b;
    swprintf(b, 320, L"\r\nhotkeys: up=%ls down=%ls show=%ls",
             HotkeyText(g_hkUpMod, g_hkUpVk).c_str(),
             HotkeyText(g_hkDownMod, g_hkDownVk).c_str(),
             HotkeyText(g_hkShowMod, g_hkShowVk).c_str());
    t += b;
    swprintf(b, 320, L"\r\nhdrAny=%d hdrAnyWl=%lu gammaDead=%d sdrTargets=%d sdrUsed=%d",
             g_hdrAny.load() ? 1 : 0, g_hdrAnyWl.load(), g_gammaDead.load() ? 1 : 0,
             (int)g_sdrTargets.size(), g_sdrUsed.load() ? 1 : 0);
    t += b;
    for (auto& m : g_mons) {
        // 有自定义名时同时保留原始 EDID 名，方便用户提 issue 时核对显示器原本上报的型号
        std::wstring nm = m.customName.empty() ? m.name
                                               : m.customName + L" (EDID: " + m.name + L")";
        swprintf(b, 320, L"\r\nmonitor: %ls | key=%ls | dev=%ls | gdi=%ls | ctrl=%d pct=%d hdr=%d wl=%lu",
                 nm.c_str(), m.key.c_str(), m.dev.c_str(), m.gdiDev.c_str(),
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

// 退出前收掉异步 EDID 名称线程。std::thread 在 joinable 状态下析构会直接 std::terminate
// （WER 里表现为 ucrtbase.dll / 0xc0000409 子码 7，发生在 wWinMain 返回后的静态析构段）。
// 退出看门狗仍在计时：WMI 若卡死超过 3s 会强制结束进程，不会留残留。
void JoinNameThreadForExit(){
    if (g_nameTh.joinable()) g_nameTh.join();
}
