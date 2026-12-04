![lumen v1.5.3](https://github.com/iosvcnm/lumen/releases/download/v1.5.3/lumen-v1.5.3-cover.jpg)

## lumen v1.5.3 — 版本更新检测与提醒 / Update Detection & Notifications

### ✨ 新特性与交互优化 / What's New & Improvements

- **无打扰静默更新检测 / Non-Intrusive Silent Update Check**
  - 启动 8 秒后在后台静默检测 GitHub 最新版本（24 小时冷却周期），离线或网络异常时完全静默，不弹窗、不打断操作；仅提供检测与跳转，不自动下载或替换文件。
  - Silently checks for the latest GitHub release 8 seconds after launch (with a 24-hour cooldown). Remains completely silent when offline or on network errors—no pop-ups or interruptions. Detection and redirection only; no automatic downloads or file replacements.

- **零位移极简视觉提示 / Zero-Layout-Shift Minimalist UI**
  - 没有新版本时，设置页与主面板 100% 保持原样，不新增设置项、不改动任何现有文案。
  - 检测到新版本后，「支持 lumen」卡片动态切换为高亮边框提示态（「发现新版本 vX.Y.Z / 前往更新」），设置页「关于」标题栏（即使处于折叠状态）同步显示红点与小字提醒，点击直达对应版本 Release 页面。
  - Keeps the settings and main panel 100% unchanged when up to date—no extra rows or altered copy. When a new release is detected, the "Support lumen" card switches to a highlighted prompt ("New version vX.Y.Z / Update") and a subtle red dot badge appears on the "About" header (even when collapsed), linking directly to the release page.

- **一次性托盘通知与手动触发入口 / One-Time Tray Alert & Manual Trigger**
  - 发现新版本时发送一次系统托盘通知，同一版本自动去重（仅提醒一次）；点击设置页右下角版本号可跳过 24 小时冷却立即手动检查。
  - Sends a single system tray notification per new version with automatic deduplication. Clicking the version number in the bottom-right corner of the settings page bypasses the 24-hour cooldown to trigger an immediate manual check.

### 🐛 问题修复 / Bug Fixes

- **修复网络环境检测失效 / Fixed Network Host Detection**
  - 补全 `HostIsPublic()` 调用 `GetAddrInfoW` 前缺失的 `WSAStartup()` / `WSACleanup()` 初始化，修复了此前因 Winsock 未初始化导致公网检测永远静默失效的问题。
  - Added missing `WSAStartup()` / `WSACleanup()` calls prior to `GetAddrInfoW` in `HostIsPublic()`, resolving an issue where uninitialized Winsock caused public host resolution to silently fail.

### 📌 升级提示与构建信息 / Upgrade Notes & Build Info

- **升级提示 / Upgrade Note**：由于旧版本存在上述网络检测初始化问题，旧版用户不会自动收到本次更新提示，需手动下载安装一次 `v1.5.3`；之后即可正常接收后续版本的自动更新提醒。
  - Due to the Winsock initialization bug in earlier builds, existing users will not receive an automatic notification for this release. Please download and install `v1.5.3` manually once to enable automatic update notifications for future releases.
- **构建校验 / Build Verification**：GCC 16.2.0 (`-Wall -Wextra`)，0 错误 0 警告，单文件 `lumen.exe`（1,324,032 字节）。
  - Compiled with GCC 16.2.0 (`-Wall -Wextra`), 0 errors, 0 warnings, standalone `lumen.exe` (1,324,032 bytes).
