# 智能降暗恢复路径 — 手动验证脚本说明（issue #15 回归）

## 背景

issue #15：开启智能降暗后，恢复活动时亮度有时不回基准，需手动调整。根因是恢复分支
`if (g_autoRamp || g_val == g_dimTarget)` 在基准被改过（定时切换 / 手动调节）而巡检未同步时
整体跳过恢复写入。修复（3 处）：

1. `src/config.cpp IdleDimTick`：恢复分支无条件 `StartAutoRamp(g_val, g_dimBase, 10)`。
2. `src/monitors.cpp Post`：降暗期间用户手动调节同步 `g_dimBase/g_dimTarget`（否则恢复会覆盖手动值）。
3. `src/main.cpp TMR_HDR_POLL`：刚退出降暗（6s 内）遇 HDR 状态刷新 → 挂 `TMR_WAKE_REPLAY`（默认 700ms；此分支显式 2500ms）
   补一次强制重放；handler 开头加 `g_idleDimmed || g_screenOff` 防护，避免覆盖压暗值/熄屏快照。

后续修复补充：`Post` 以 `BrightnessWriteKind` 区分用户调节、ramp 与系统通路重放，只有用户写入能在降暗中
更新恢复基准；`IdleDimTick` 在 ramp 运行期间不把中间值重新压暗。系统重放不写 `Last_`，且 `GetTickCount`
回绕时仍能正确合并键鼠与手柄活跃时间戳。自动回归见 `tests/logic.cpp`。

## 验证步骤（需真实降暗，请在离开座位时执行，全程约 90 秒）

前提：`lumen_idle_test.exe` 为 `-DLUMEN_IDLE_TEST` 构建（无操作 20s 即降暗，正式构建为分钟级）。

```bat
taskkill /IM lumen.exe /F
D:\AA\Zcode\lumen\lumen_idle_test.exe --log
```

**先退掉正式版 lumen.exe**（上方 taskkill 已做）——双进程会争抢 DDC/CI 写入与注册表 `Last_`，
场景 B 的预期读数会被另一实例的巡检改写。

另开一个终端：`tools\dbglisten.exe 120000 <lumen PID>`（或在 DebugView 里过滤 `[lumen]`）。

**触发恢复必须用真实输入**：`SetCursorPos`（tools/movecur.exe）不计入 `GetLastInputInfo`，
恢复分支（`idle < 2000`）不会触发——用 `tools\key.exe`（SendInput 发 Ctrl+Alt+F8，不与默认
热键冲突）或真实键鼠。降暗触发靠空闲计时（什么都不做即可）。

**测试起点要干净**：`g_dimBase` 初始 = `g_val` = 启动时的实际亮度。若历史试验把基准拖到了
很低的值（如 5），降暗目标是它的 20%（下限 5%）——恢复"成功"但肉眼不可见。先用热键或面板
把亮度调到一个可观测量（如 40%+），确认硬件、面板读数、`Last_WMI` 三者一致后再开始。

| 场景 | 操作 | 期望 |
| --- | --- | --- |
| A 基本恢复 | 保持完全不动 25s（降暗至 20%）→ 动一下鼠标 | 2s 内亮度平滑回基准；面板/贴片读数一致 |
| B 压暗期间手动调节 | 降暗后（20~40s 窗口内）用滚轮把亮度调到 70% → 停手 5s 再动鼠标 | 恢复到 **70%**（g_dimBase 已同步），不是旧基准 |
| C 定时切换叠加 | 把日/夜开始时间设为 1 分钟后的整点，降暗跨越切换点 → 恢复 | 恢复到新时段基准，不死在暗态 |
| D HDR 补重放 | HDR 屏开启 + **退出降暗后 0~2s（恢复 ramp 进行中）且在 6s 窗口内**切一次 HDR 开/关 → 等 ~2.5s 再判定 | 全程 Last_ 保持降暗前基准（非中间暗值/压暗值）；无"被拽回暗值"闪跳、无"拉到基准又被 ramp 拽回中间值"回弹；切 HDR 瞬间首条 RampPost 失败属通路切换瞬态，最终收尾值与 2500ms 补重放值均等于基准 |
| E 降暗稳态切 HDR / 强杀重启 | 降暗稳态（ramp 已结束）切 HDR；或直接 taskkill 强杀再启动 | 亮度恢复为降暗前基准（如 80）而非压暗值（20）——自动降暗全程不写 Last_；新会话重新计算空闲时间，不应立刻再次降暗 |
| F 降暗途中切 HDR | 降暗 25 tick 未结束前切 HDR | `g_idleDimmed` 被清零后降暗 ramp 也随之终止（IdleDimReset 内含 AutoRampStop），不会继续压暗到底；亮度停在切换瞬间的值，随后任意键鼠活动经正常路径恢复基准 |
| G HDR 通路轮询重放 | 通过设置/系统显示设置切换 HDR，等 3s 轮询触发 `AutoGammaSync()`；分别覆盖降暗 ramp 中与稳态 | `Replay` 不修改 `g_dimBase`、不写 `Last_`；之后的恢复目标仍为原基准 |

判定 A/B/C：肉眼 + 面板读数即可；要精确读数用 `tools\probe.exe`（只读模式，不带 set 参数）。

场景 D 时序注记：补重放延迟 2500ms（刻意 > 2s 恢复 ramp 总长），切换 HDR 后至少等 ~2.5s 才会看到
补重放发生——别在 1s 内就判定"没触发"。另外切 HDR 本身会广播 WM_DISPLAYCHANGE，
`OnMsgDisplayChange` 会**同步**执行一次 `RestoreBrightness(true)`——修复后它读到的 Last_ 始终是
稳定基准值（自动降暗全程不落盘），因此预期表现是"亮度全程保持正确"，而不是"先暗一段再回亮"。
可以在 ramp 前 2s 内切 HDR 专门验证这一点（旧版本此处会有可见的亮度闪跳）。

场景 D 额外验证点：切 HDR 的 `WM_DISPLAYCHANGE` 会调用 `IdleDimReset()`，清降暗态并终止在途 ramp，
随后 `RestoreBrightness(true)` 恢复基准。仅状态轮询发现通路变化时，`AutoGammaSync()` 使用 `Replay`
重放，既不应取消 ramp，也不得改写恢复基准。

## 已知限制（本次不展开）

- ~~降暗/恢复 ramp 的中间值每步都会写进 `Last_<key>`~~ **已随 issue #15 修复消掉，且语义收紧为**：
  **自动降暗全程（中间步、收尾步、稳态重写）一律不写 `Last_`；`Last_<key>` 只存非降暗的目标基准亮度**。
  覆盖点：ramp 中间步（`BrightnessWriteKind::Ramp`）、降暗收尾与稳态重写、HDR/软件调光通路重放
  （`BrightnessWriteKind::Replay`）、恢复/定时调亮收尾（正常落盘基准）。副效果：切换窗口内
  `WM_DISPLAYCHANGE → RestoreBrightness(true)` 读到的始终是基准值，不再把屏幕拉回压暗值或中间暗值
  闪跳；降暗中崩溃/断电后重启恢复的是降暗前基准而非压暗值。
- 同步 WinHTTP 在部分内核等待段无法被句柄关闭即时打断（见 architecture-notes §10.1），退出等待
  超时由 `ExitProcess` 兜底。

## 已做替代验证（不影响屏幕）

- 构建零警告（正式 + `-DLUMEN_IDLE_TEST` 两个变体）。
- `tests\logic.exe` 当前源码重新编译后 ALL PASSED，覆盖写入分类、系统重放与活跃时间戳回绕；CI 同步执行。
- 逻辑推演覆盖：恢复无条件启动、基准同步三处一致（IdleDimTick / Post 用户分支 / 压暗态巡检）、
  重放竞态防护（g_idleDimmed / g_screenOff）。
- 2027-01-02 本机 WMI 实测：场景 A 两轮 `55 → 11 → 55` 通过，恢复后优雅退出保持 55；
  E 初测发现启动恢复 55 后因继承旧空闲时间立即重新降暗，修复后启动恢复 55，连续 14 秒采样稳定，
  退出后保持 55。日志：`lumen-real-idle-fixed.log`（临时目录）。D/F/G 与真手柄未覆盖。
- 后续补强后再次实测 A：WMI `55 → 11 → 55`，退出后保持 55；屏保退出与熄屏唤醒现同样重置空闲计时。
