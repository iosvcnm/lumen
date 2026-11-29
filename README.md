<div align="center">
<h1>🌙 lumen</h1>

<p><strong>原生 Windows 亮度控制 · DDC/CI + WMI 混合通路 · HDR 可用软件调光兜底</strong></p>

<a href="https://github.com/iosvcnm/lumen/releases/latest"><img src="https://img.shields.io/badge/release-v1.5.1-2B394D?style=for-the-badge&logo=github&logoColor=white" alt="release v1.5.1" /></a>
[![License](https://img.shields.io/badge/license-MIT-green.svg?style=for-the-badge&logo=opensourceinitiative&logoColor=white)](LICENSE)
[![Platform](https://img.shields.io/badge/platform-Windows%2010%20%2F%2011%20x64-0078D6?style=for-the-badge&logo=windows&logoColor=white)](https://github.com/iosvcnm/lumen)
[![Language](https://img.shields.io/badge/C%2B%2B-Win32%20%2B%20GDI%2B-00599C?style=for-the-badge&logo=cplusplus&logoColor=white)](https://github.com/iosvcnm/lumen)
[![PRs Welcome](https://img.shields.io/badge/PRs-welcome-brightgreen.svg?style=for-the-badge&logo=github&logoColor=white)](https://github.com/iosvcnm/lumen/issues)

<p>纯 Win32 + GDI+ 实现，免安装、无运行时依赖；面板与控件全部矢量绘制，旋钮 3D 底座使用内嵌位图（浅色 / 深色各一张），随主题切换。</p>

[下载最新版](https://github.com/iosvcnm/lumen/releases/latest) · [问题反馈](https://github.com/iosvcnm/lumen/issues) · [构建指南](#构建)

</div>

## 界面预览

<p align="center"><img src="assets/hero.jpg" alt="lumen 浅色 / 深色双主题" width="720" /></p>

<table>
<tr>
<td width="50%">
<p align="center"><strong>浅色 · 陶瓷白</strong></p>
<img src="assets/panel_light.png" alt="浅色主题主面板" />
</td>
<td width="50%">
<p align="center"><strong>深色 · 曜石金</strong></p>
<img src="assets/panel_dark.png" alt="深色主题主面板" />
</td>
</tr>
</table>

<details>
<summary><strong>更多截图</strong></summary>
<br>
<table>
<tr>
<td width="50%">
<p align="center"><strong>设置页（折叠分组 + 页内滚动）</strong></p>
<img src="assets/settings.png" alt="设置页" />
</td>
<td width="50%">
<p align="center"><strong>主面板（历史版本截图）</strong></p>
<img src="assets/panel.png" alt="主面板" />
</td>
</tr>
</table>
</details>

## 为什么做 lumen？

Windows 把亮度藏在显示器的 OSD 菜单里：外接屏要走 DDC/CI，内置屏要走 WMI，两套通路各管一摊，HDR 开着还容易失灵。lumen 把它们收进一个常驻托盘的小工具：**一块 3D 旋钮面板，统管所有屏幕的亮度**——拖一下旋钮，全部屏幕同步到同一观感。

## ✨ 功能

- **🎚️ 混合亮度通路** — 外接屏走 DDC/CI，内置屏走 WMI，自动识别、统一调节
- **🖥️ 全显示器同步 + 单屏偏移** — 多屏一键同步观感，单屏偏移校准各屏差异
- **🌈 HDR 兼容** — 感知 Windows SDR 白电平，gamma 软件调光兜底（LUT 读回校验、自动降级）
- **🕐 按时间自动调节** — 日 / 夜目标亮度，切换时 5 秒平滑过渡
- **🌙 静止自动降暗** — 无键鼠操作达到设定时间（默认 2 分钟，1–60 可调）后，亮度平滑降到当前值的设定百分比（默认 40%，10–90 可调，下限 5%），键鼠一动立即恢复；全屏（视频 / 游戏）不打扰，睡眠 / 熄屏 / 屏保自动复位，设置页可开关与调参（默认开）
- **⏻ 熄屏** — 默认系统休眠（`SC_MONITORPOWER`，对显示器无风险）；设置页「精确熄屏（DDC 0xD6）」开启后可只关单屏 —— **MStar 方案显示器请先看下方警告**
- **🎛️ 多种调节方式** — 面板旋钮、托盘 / 面板滚轮、全局快捷键、键盘亮度键（HID）
- **📌 任务栏数值贴片**（可选）— 无底框的日 / 夜小图标（跟随浅色 / 深色主题翻面），悬停出现半透明选中框，上方显示带半透明圆角框的设备名与当前亮度，滚轮调节，双击打开面板
- **🧩 设置页** — 5 个折叠分组（通用 / 全局快捷键 / 鼠标与键盘 / 亮度与显示 / 关于）+ 页内滚动（滚轮每档 104 px）、中英双语、字体大小 90–110%、软件调光 / 标定 / 校准集中管理
- **⌨️ 全局快捷键可取消绑定** — 键帽或「修改」按钮进入录制，按 `Esc` 解除绑定并释放系统热键；点键帽可重新录制
- **🎨 新拟物双主题** — 浅色陶瓷白 / 深色曜石金，实时跟随系统或手动切换；静态层缓存 + 动态层局部重绘 + 2× 超采样抗锯齿
- **💾 记忆** — 显示器选择、面板与 OSD 位置、每台屏亮度、分组折叠
- **🩺 一键诊断复制；静默检查更新**

## ⚠️ KTC / MStar 显示器熄屏警告

lumen 的「熄屏」按钮通过 DDC/CI `VCP 0xD6` 电源命令关闭显示器。**MStar 方案的显示器（KTC 全系，同方案机型如小米曲面 34" 等）存在已知固件缺陷：`0xD6` 电源命令可能把 OSD 永久写坏**——症状为按菜单键黑屏约 2 秒后画面恢复、但 OSD 菜单不再显示；断电重启、恢复出厂、`D6 05`、`VCP 04` 均无法清除该标志位。

不确定显示器方案时，请谨慎使用熄屏按钮；临时关屏可用系统自带的显示器休眠代替。

## ⌨️ 快捷键

| 组合 | 作用 |
| --- | --- |
| `Ctrl+PageUp` / `Ctrl+PageDown` | 亮度 ±5（默认，可在设置页录制修改） |
| `Ctrl+Alt+B` | 呼出 / 收起面板（默认，可改） |

## ⚙️ 配置

注册表 `HKCU\Software\lumen`，常用项：

| 键 | 含义 |
| --- | --- |
| `SelMonitor` | 记住的显示器选择（`ALL` 或 PnPId） |
| `Step` | 调节步长：1 / 2 / 5 / 10 |
| `AutoBrightness` / `AutoStartH` / `AutoEndH` | 按时间自动调节与起止小时 |
| `DayPct` / `NightPct` | 日 / 夜目标亮度 |
| `DdcDelay` | DDC/CI 两次指令的最小间隔（ms） |
| `ThemeMode` | 0 跟随系统 / 1 浅色 / 2 深色 |
| `Lang` | 0 跟随系统 / 1 中文 / 2 English |
| `FontPct` | 界面字体大小：90–110%（默认 100） |
| `GammaDim` | 软件调光（HDR 显示器用） |
| `DdcScreenOff` | 精确熄屏（DDC 0xD6）开关，默认 0 |
| `IdleDim` | 静止自动降暗开关：0 关闭 / 1 开启（默认） |
| `IdleDimMin` | 触发降暗的无操作分钟数：1–60，默认 2 |
| `IdleDimPct` | 降暗幅度（降到当前值的百分比）：10–90，默认 40 |
| `KeyBright` | 键盘 HID 亮度键开关 |
| `WheelTray` / `WheelPanel` | 托盘图标 / 面板打开时的滚轮调节开关 |
| `TaskbarBadge` | 任务栏数值贴片开关（0/1，默认 0） |

其余记忆项（亮度 `Last_<屏>`、面板与 OSD 位置 `PanelX/Y` `OsdX/Y`、分组折叠 `SetFold`、单屏偏移 `Off_<屏>`、HDR 标定 `WlMax`、托盘图标坐标 `TrayX/Y` 等）由程序自动维护。

## 🛠️ 构建

```bat
build.bat
```

需要 MSYS2 MinGW-w64 工具链（`g++` + `windres` 加入 `PATH`）；`build.bat` 会自动切到脚本目录，用 `windres` 把 `assets/dial_light.png` / `assets/dial_dark.png` 以 RCDATA 嵌入 exe，再编译 `src/` 下的源文件（`lumen.h` 共享声明 + `main` / `monitors` / `panel` / `settings` / `draw` / `badge` / `config` / `theme` / `strings` / `osd` / `globals` 十一个模块）。可选代码签名：设置 `SIGN_PFX` / `SIGN_PFX_PASS` 环境变量后自动签名。

无需第三方图形库或 DLL；运行只依赖系统自带的 GDI+ / dxva2 / WMI / WinHTTP。

## 📋 已知边界

- 显示器 OSD 菜单里必须开启 DDC/CI，否则该屏不可控。
- 内置屏 WMI 写入约 0.5–1 s，「全部显示器」同步会随之变慢，UI 不受影响。
- HDR 开 / 关后数秒内 DDC/CI 短暂失联（固件行为）：程序带看门狗与冷却自愈，期间建议用「软件调光」。
- 熄屏默认走系统休眠（对显示器无风险）；「精确熄屏（DDC 0xD6）」开启后见上方 KTC / MStar 警告。
- 程序以 `asInvoker` 运行；前台是管理员窗口时，全局热键受 UIPI 限制。
- 任务栏贴片跟随任务栏显隐：任务栏设为「自动隐藏」时，贴片只在任务栏升起时出现。

## 📄 License

[MIT](LICENSE)
