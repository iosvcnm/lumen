# 「关于」检查更新交互重做（方案一：显式按钮 + 持久状态行）

范围：v1.6.0 之后、尚未推送 / 发布的改动。日期：2026-12-29。
动机：旧实现把更新检测藏在「支持 lumen」加星卡片的**右下角无字圆环**里（发现性差、与营销动作混在一起），
且检查结果（绿勾/感叹号）只停留 1.4–1.5 s 就自动消失，用户错过那一瞬就失去「已是最新 / 上次何时检查」的信息。
版本号又在底部状态栏且不可点击——三处分散。参照 Chrome / PowerToys「关于」页的通用做法重做。

## 一、功能（用户视角）

「关于」组展开后，自上而下为：

1. **版本行**：左侧 `lumen v1.6.1`，右侧带文字的 pill 按钮，按状态切换：
   - 空闲 / 已是最新 → 「检查更新」
   - 检查中 → 内联 spinner + 「检查中」（按钮不接受点击，防抖）
   - 有新版本 → 反色高亮「前往更新」，点击直接打开该版本 Release 页
   - 失败 / 超时 → 「重试」
2. **持久状态行**（11px 辅助色），结果**一直保留到下次检查覆盖**，不再自动回落：
   - 从未检查 → 「点击「检查更新」获取最新版本」
   - 检查中 → 「正在检查更新…」
   - 已是最新 → 「✓ 已是最新版本 · 上次检查 HH:MM」（绿色对勾）
   - 有新版本 → 「发现新版本 vX.Y.Z · 建议前往更新」（强调色）
   - 失败 → 「! 检查更新失败，请重试」（橙红感叹号）
3. **「支持 lumen」卡片**：回归纯加星用途，不再随远端版本切换文案；按钮固定打开项目主页。

其它：
- 底部状态栏的版本号移除（已上移到版本行，避免重复）。
- 「关于」折叠时组标题的红点 + 「有新版本 vX」小字提示保留不变。
- 启动静默检测（8 s 延迟、24 h 冷却、托盘气泡同一版本只提醒一次）逻辑不变；静默检测**不**改变可见状态，只有手动点击才进入 Checking 并显示结果。

## 二、实现要点

- **状态机精简**（`src/lumen.h` / `src/main.cpp`）：删除旋转缓出（`UPDATE_SPIN_DEG_PER_MS` / `UPDATE_MIN_SPIN_MS` /
  `UPDATE_SETTLE_MS`）、自动回落（`UPDATE_OK_HOLD_MS` / `UPDATE_FAIL_HOLD_MS` / `g_updateTransientUntil`）、
  缓停中间态（`g_updatePendingState` / `g_updatePendingVer` / `g_updateSpin*`）与 `TMR_UPDATE_STATE` / `TMR_UPDATESPIN`。
  结果落地只剩一个 `FinishUpdateCheck(result)`：清 Checking、记录 `g_updateLastCheckAt`、`UpToDate` 时清 `g_remoteVer`、置状态、置脏重绘。
- **spinner 驱动**：Checking 期间 `TMR_UPDATE_ANIM` 16 ms 定时器 `TouchPageCache()` + `InvalidateRect`，
  内容缓存按帧重建（spinner 角度由 `GetTickCount64` 推导，无需记录起点）；状态离开 Checking 定时器自停。
  不再需要「实时层」单独绘制。
- **布局**（`src/settings.cpp` / `src/lumen.h`）：新增 `ABOUT_VER_H(30)` / `ABOUT_STAT_H(16)` / `ABOUT_CARD_GAP(10)`，
  `GrpBodyH(3) = ABOUT_HEAD_H + GH_CARD_H`，GitHub 卡片 `ghY` 下移 `ABOUT_HEAD_H`。
  按钮矩形 `AboutCheckBtnRect()` 绘制与命中共用。
- **卡片解耦**：`DrawGithubCard` 删除 `upd` 分支；`OnSettingsPageClick` 的 GitHub 按钮固定打开主页，
  「前往更新」入口收口到版本行按钮（`TriggerUpdateCheck(true)` 在 `UpdateAvailable` 态直接 `OpenUpdatePage`）。
- **字符串**：新增 `S_CHKUPDATE` / `S_CHKCHECKING` / `S_CHKRETRY` / `S_UPTODATE` / `S_CHECKINGNOW` / `S_CHECKFAIL` /
  `S_LASTCHECK` / `S_IDLEHINT` / `S_UPDATEAVAIL`；删除不再使用的 `S_UPDATETITLE` / `S_UPDATEDESC` / `S_UPDATEFMT`。
- **「上次检查」时间**：`g_updateLastCheckAt`（unix 秒）仅在本次进程内有效，不持久化——重启后回到「点击检查」提示，避免显示一个可能过期的旧时间。

## 三、边界

- 检查中再次点击按钮：`TriggerUpdateCheck(true)` 检测到 `g_updateChecking && g_updateCheckManual` 直接返回，不会重复起线程。
- 启动静默检测在途时用户点击：升级为可见检测（显示 spinner，结果按手动反馈），与旧行为一致。
- 之前已知有新版、本次检查得到 `UpToDate`：清空 `g_remoteVer`，卡片与组标题红点同步消失（远端撤回发布）。
- 手动检测 12 s 超时兜底（`TMR_UPDATE_WATCH`）仍生效，超时直接落 `Failed` 持久显示「重试」。

## 四、验证（2026-12-29，125% DPI，浅色 + 深色）

1. `build.bat` 零警告。
2. 残留扫描：旧符号（圆环绘制函数 / 缓出常量 / `TMR_UPDATE_STATE` / `TMR_UPDATESPIN` / `g_updatePending*` / `g_updateSpin*` /
   `VersionHitRect` / `UpdateCheckHitRect`）在 `src/` 下零引用；删除的字符串 ID 零引用。
3. 真机截图：空闲态（版本 + 「检查更新」+ 提示行 + 加星卡）→ 点击后「⟳ 检查中」+「正在检查更新…」→
   3 s 后「✓ 已是最新版本 · 上次检查 23:05」→ 再等 6 s 以上仍保持（持久化生效，不再闪退）。
4. 深色主题下关于组渲染正常，对比度可读。
5. 状态栏不再显示版本号；「关于」折叠态布局与之前一致。
