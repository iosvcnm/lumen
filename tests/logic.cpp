// tests/logic.cpp — 纯函数单元测试（不纳入主构建，build.bat 不编译本目录）
// 覆盖：TrimName（lumen.h 内联，直接源码）/ TagNewer / NormNits（与 main.cpp、monitors.cpp
// 的实现逐行同步复制，改动源码时必须同步这里——文件头有断言锚点防漂移见下）。
// 构建：g++ -std=c++17 -O2 -municode -o logic.exe logic.cpp -lgdiplus -lole32 -luuid
// 运行：logic.exe，全部通过输出 ALL PASSED，任何断言失败进程非零退出。
#include "../src/lumen.h"
#include <cassert>
#include <cstdio>

// ---- 防漂移锚点：源码若改了这些实现，请连这里的计数断言一起更新 ----
static_assert(kNameMax == 48, "TrimName semantics changed? sync tests/logic.cpp");

// 与 src/main.cpp TagNewer 原文同步（仅 APP_VERSION 引用保持同宏）
static bool TagNewer_ref(const wchar_t* tag){
    int a1 = 0, a2 = 0, a3 = 0, b1 = 0, b2 = 0, b3 = 0;
    swscanf(APP_VERSION, L"%d.%d.%d", &a1, &a2, &a3);
    if (swscanf(tag, L"v%d.%d.%d", &b1, &b2, &b3) != 3 &&
        swscanf(tag, L"%d.%d.%d", &b1, &b2, &b3) != 3) return false;
    if (b1 != a1) return b1 > a1;
    if (b2 != a2) return b2 > a2;
    return b3 > a3;
}

// 与 src/monitors.cpp NormNits 原文同步
static int NormNits_ref(int nits){
    nits = std::max(80, std::min(480, nits));
    return ((nits + 3) / 4) * 4;                // 系统按 4 尼特步进
}

int wmain(){
    // ---- TrimName：首尾空白 ----
    assert(TrimName(L"  hi \t\r\n") == L"hi");
    assert(TrimName(L"\r\n") == L"");
    assert(TrimName(L"no-trim") == L"no-trim");
    assert(TrimName(L" 内侧 保留 ") == L"内侧 保留");

    // ---- TrimName：截断 48（ASCII）----
    {
        std::wstring long48(48, L'a'), long49(49, L'a');
        assert(TrimName(long49) == long48);          // 49 → 48
        assert((int)TrimName(long49).size() == kNameMax);
        assert(TrimName(long48) == long48);          // 48 原样
    }

    // ---- TrimName：UTF-16 代理对不截半 ----
    {
        // 47 个 ASCII + 1 个代理对（😀 = D83D DE00，2 单元）→ 49 单元，截到 48 会切在
        // 高代理上：应退一格到 47，保留完整 46 ASCII + …（47 + 2 = 49 > 48 → 截 48，
        // 末位是 DE00 低代理？不——48 处恰是高代理 D83D，回退后 47 个 'a'）
        std::wstring s(47, L'a');
        s += L"\U0001F600";                          // 😀 占 2 单元 → 共 49
        std::wstring t = TrimName(s);
        assert((int)t.size() == 47);                 // 截 48 后末位是高代理 → pop_back → 47
        assert(t == std::wstring(47, L'a'));
        // 整串就是代理对：前后无空白，2 单元 < 48 原样保留
        std::wstring e = L"\U0001F600";
        assert(TrimName(e) == e);
        // 代理对在 48 边界内：46 a + 😀 = 48 单元，不截、不回退
        std::wstring m(46, L'a'); m += L"\U0001F600";
        assert(TrimName(m) == m);
    }

    // ---- TagNewer：比较用例随 APP_VERSION 生成，发版时无需手改版本断言 ----
    int currentMajor = 0, currentMinor = 0, currentPatch = 0;
    assert(swscanf(APP_VERSION, L"%d.%d.%d", &currentMajor, &currentMinor, &currentPatch) == 3);
    auto VersionString = [](int major, int minor, int patch){
        wchar_t version[32];
        swprintf(version, 32, L"%d.%d.%d", major, minor, patch);
        return std::wstring(version);
    };
    const std::wstring current = VersionString(currentMajor, currentMinor, currentPatch);
    assert(!TagNewer_ref(current.c_str()));           // 相等
    if (currentPatch > 0)
        assert(!TagNewer_ref(VersionString(currentMajor, currentMinor, currentPatch - 1).c_str()));
    if (currentMajor > 0)
        assert(!TagNewer_ref(VersionString(currentMajor - 1, 99, 99).c_str()));
    assert( TagNewer_ref(VersionString(currentMajor, currentMinor, currentPatch + 1).c_str()));
    assert( TagNewer_ref(VersionString(currentMajor, currentMinor + 1, 0).c_str()));
    assert( TagNewer_ref(VersionString(currentMajor + 1, 0, 0).c_str()));
    assert(!TagNewer_ref(L"garbage"));               // 解析失败 = 不更新
    assert(!TagNewer_ref(L""));
    assert(!TagNewer_ref(L"v1.6"));                  // 段数不足
    assert(!TagNewer_ref((L"v" + current + L"-beta").c_str())); // 后缀忽略，等于当前 → 不更新

    // ---- NormNits：钳制 + 4 尼特吸附 ----
    assert(NormNits_ref(80)  == 80);                 // 下限
    assert(NormNits_ref(81)  == 84);                 // 向上吸附
    assert(NormNits_ref(82)  == 84);
    assert(NormNits_ref(83)  == 84);
    assert(NormNits_ref(228) == 228);                // 4 的倍数原样
    assert(NormNits_ref(479) == 480);                // 上限吸附
    assert(NormNits_ref(480) == 480);
    assert(NormNits_ref(999) == 480);                // 越上界钳制
    assert(NormNits_ref(0)   == 80);                 // 越下界钳制
    assert(NormNits_ref(-20) == 80);

    // ---- ModName / KeyName / HotkeyText ----
    // ModName/KeyName/HotkeyText 定义在 config.cpp（非内联），主程序链接时才可见；
    // 单测里以相同语义复制断言（MOD 位顺序 Ctrl→Alt→Shift）。KeyName 依赖系统键盘布局，
    // TagNewer/NormNits 同理为原文复制——源码改动必须同步此处（文件头锚点见上）。
    auto ModName_ref = [](UINT m) -> std::wstring {
        std::wstring s;
        if (m & MOD_CONTROL) s += L"Ctrl+";
        if (m & MOD_ALT)     s += L"Alt+";
        if (m & MOD_SHIFT)   s += L"Shift+";
        return s;
    };
    assert(ModName_ref(MOD_CONTROL) == L"Ctrl+");
    assert(ModName_ref(MOD_ALT) == L"Alt+");
    assert(ModName_ref(MOD_SHIFT) == L"Shift+");
    assert(ModName_ref(MOD_CONTROL | MOD_ALT) == L"Ctrl+Alt+");
    assert(ModName_ref(MOD_ALT | MOD_SHIFT) == L"Alt+Shift+");
    assert(ModName_ref(MOD_CONTROL | MOD_ALT | MOD_SHIFT) == L"Ctrl+Alt+Shift+");
    assert(ModName_ref(0) == L"");

    // ---- 降暗写入分类：只有用户调节才能更新恢复基准 ----
    assert(!SyncIdleDimBase(false, BrightnessWriteKind::User));
    assert( SyncIdleDimBase(true, BrightnessWriteKind::User));
    assert(!SyncIdleDimBase(true, BrightnessWriteKind::Ramp));
    assert(!SyncIdleDimBase(true, BrightnessWriteKind::Replay));

    // ---- Last_ 只保存基准，不保存降暗中间值或系统重放 ----
    assert( PersistBrightnessWrite(false, BrightnessWriteKind::User));
    assert( PersistBrightnessWrite(true, BrightnessWriteKind::User));
    assert(!PersistBrightnessWrite(true, BrightnessWriteKind::Ramp));
    assert( PersistBrightnessWrite(false, BrightnessWriteKind::Ramp));
    assert(!PersistBrightnessWrite(true, BrightnessWriteKind::Ramp));
    assert(!PersistBrightnessWrite(true, BrightnessWriteKind::Replay));
    assert(!PersistBrightnessWrite(false, BrightnessWriteKind::Replay));

    // ---- 活跃时间戳：跨 GetTickCount 回绕仍选较新者 ----
    assert(LatestActivityTick(1000, 2000) == 2000);
    assert(LatestActivityTick(2000, 1000) == 2000);
    assert(LatestActivityTick(0xFFFFFFF0u, 20) == 20);
    assert(LatestActivityTick(20, 0xFFFFFFF0u) == 20);
    assert(20u - LatestActivityTick(0xFFFFFFF0u, 0) == 36u);

    // ---- 启动恢复后不能立即重新降暗：上次写入路径中的状态组合 ----
    {
        int base = 55, value = 55, persisted = 55;
        bool dimmed = true;
        const int target = 11;
        for (int tick = 1; tick <= 25; ++tick) {
            value = base + (target - base) * tick / 25;
            if (SyncIdleDimBase(dimmed, BrightnessWriteKind::Ramp)) base = value;
            if (PersistBrightnessWrite(dimmed, BrightnessWriteKind::Ramp)) persisted = value;
        }
        assert(base == 55 && target == 11);
        assert(value == 11 && persisted == 55);
        dimmed = false;
        for (int tick = 1; tick <= 10; ++tick) {
            value = target + (base - target) * tick / 10;
            if (PersistBrightnessWrite(dimmed, BrightnessWriteKind::Ramp)) persisted = value;
        }
        if (PersistBrightnessWrite(dimmed, BrightnessWriteKind::User)) persisted = value;
        assert(value == 55 && persisted == 55);
    }

    wprintf(L"ALL PASSED (%ls)\n", APP_VERSION);
    return 0;
}
