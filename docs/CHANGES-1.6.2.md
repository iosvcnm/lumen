# lumen v1.6.2 变更（自 v1.6.1）

范围：`fcf60ba`（v1.6.1）之后的全部未发版改动。日期：2026-12-31。
实测环境：Windows 11 26300，125% DPI，浅色 + 深色主题，中/英双语界面。

## 一、界面与交互

1. **「关于」组检查更新重做**（方案一：显式按钮 + 持久状态行）
   - 「关于」展开后：`lumen vX.Y.Z` + 「检查更新」按钮 + 持久状态行；下方「支持 lumen」加星卡片回归纯营销用途。
   - 结果**持久保留**不再闪退：`✓ 已是最新版本 · 上次检查 HH:MM` / `发现新版本 vX → 前往更新` / `检查失败 → 重试`。按钮按状态切换「检查更新 / 检查中 / 前往更新 / 重试」，宽度随文案自适应（修复英文界面文案裁剪）。
   - 移除加星卡片角落的无字旋转圆环与状态栏重复版本号。
   - 启动静默检测（8s 延迟 / 24h 冷却 / 同版本气泡只提醒一次）行为不变。

2. **字体集中管理与回退**（详细见 `docs/CHANGES-ui-font.md`）
   - 英文界面改用 Segoe UI（此前为雅黑排拉丁文字）；未安装微软雅黑的环境自动回退 Segoe UI，不再字距漂移。中文界面视觉不变。
   - 全部 21 处硬编码字体名收口到 `UiFont()` 单一入口。

## 二、稳定性

3. **修复退出时更新线程竞态**（潜在崩溃，0xC0000409 同族防护）
   - 保留更新线程句柄；在途 WinHTTP 句柄由 SRWLOCK 保护，退出时先主动关闭打断阻塞请求，再在**所有屏幕状态还原之后**限时等待（2500ms）；超时 `ExitProcess` 兜底，不会把屏幕留在暗态。
   - 实测：检测在途时退出，线程即刻被打断（`wait ret=0x0 elapsed=0 ms`），进程干净退出。
   - 机制记录：`docs/architecture-notes.md` §10.1。

4. **热键 Vk 配置钳制**：注册表脏值（>0xFE）回退默认键位，避免 `RegisterHotKey` 收到垃圾参数。

## 三、构建与工具链（不随发行版分发的部分）

- `build.bat` 构建前校验 `APP_VERSION` 与 `lumen.rc` FileVersion 一致（`tools/version-check.ps1`）。
- `tools/ui|sclick|shot.exe` 补 Per-Monitor DPI v2 感知（修复 125% 下坐标错位）；`tools/dbglisten.exe` 修复跨进程调试输出捕获。
- 新增 `tests/logic.exe`（不纳入主构建）：`TrimName` / `TagNewer` / `NormNits` / `ModName` 纯函数断言，全部通过。
- 新增 `--log` 启动参数：调试输出到 OutputDebugStringW（配合 dbglisten 排查），默认零开销。
- 更新请求补 `Accept: application/vnd.github+json`。

## 四、已知限制

- 同步 WinHTTP 在部分内核等待段无法被句柄关闭即时打断——极端时序下退出等待可能超时，由 `ExitProcess` 兜底（屏幕状态已还原，安全）。彻底解法（异步 WinHTTP）留待后续。
