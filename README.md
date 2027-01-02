<div align="center">
<h1>lumen</h1>

<p><strong>轻量、克制的 Windows 多显示器亮度调节工具</strong></p>
<p><strong>A lightweight, non-intrusive multi-monitor brightness utility for Windows</strong></p>

<img src="./preview.jpg" alt="Lumen Preview" />

<a href="https://github.com/iosvcnm/lumen/releases/latest"><img src="https://img.shields.io/github/v/release/iosvcnm/lumen?style=flat-square&color=4c8bf5" alt="GitHub release" /></a>
<a href="https://github.com/iosvcnm/lumen/releases"><img src="https://img.shields.io/badge/platform-Windows%2010%20%2F%2011-lightgrey?style=flat-square" alt="Platform" /></a>
<a href="https://github.com/iosvcnm/lumen/blob/main/LICENSE"><img src="https://img.shields.io/github/license/iosvcnm/lumen?style=flat-square" alt="License" /></a>

<p><a href="https://github.com/iosvcnm/lumen/releases/latest">下载最新版 / Download</a> · <a href="https://github.com/iosvcnm/lumen/releases">更新日志 / Releases</a> · <a href="https://github.com/iosvcnm/lumen/issues">问题反馈 / Issues</a></p>

</div>

---

## ✨ 核心特性 / Features

- **触感旋钮与双色主题 / Tactile Dial & Adaptive Themes**
  - 专为桌面日常高频调节设计的拟物光影旋钮，提供**浅色海蓝**与**深色暖琥珀**两套高对比度主题，自动契合系统外观。
  - Tactile circular brightness dial with crisp light (ocean blue) and dark (warm amber) themes designed for effortless daily control.
- **多屏同步与 HDR 兼容 / Multi-Monitor & HDR Support**
  - 支持单屏独立调节或「全部显示器」一键同步调光，无缝兼容内置屏幕、外接 DDC/CI 显示器及 HDR 显示模式（支持基准与当前亮度 nit 实时换算）。
  - Adjust individual displays or sync all monitors at once, with seamless support for laptop panels, external DDC/CI monitors, and HDR displays.
- **智能护眼与静默自适应 / Auto-Dimming & Idle Protection**
  - 支持自动亮度调节与闲置静默变暗（自动避开全屏视频、活跃会议与手柄游戏操作），不弹窗、不抢占焦点。
  - Built-in adaptive brightness and silent idle screen dimming that stays out of the way during fullscreen playback, active meetings, or gamepad play.
- **零打扰后台更新检测 / Non-Intrusive Update Check**
  - 后台静默检查新版本（24 小时冷却周期），无更新时界面 100% 保持原样；发现新版本时在「关于」组柔和提示。设置页「关于」组内有明确的「检查更新」按钮与持久状态行（已是最新 · 上次检查时间 / 发现新版本 → 前往更新），随时可手动触发。
  - Silently checks for updates in the background (24h cooldown) with zero UI clutter when up to date. The "About" section has an explicit "Check for updates" button and a persistent status line (up to date · last checked / new version → get update) for manual checks anytime.
- **极致轻量单文件 / Standalone & Lightweight**
  - 纯原生 Win32 C++ 编写，无需安装任何运行时依赖，单个可执行文件即可随开随用，常驻托盘内存占用极低。中英文界面自动选用微软雅黑 UI / Segoe UI（未安装雅黑时自动回退）。
  - Written in pure native Win32 C++ with zero external runtime dependencies—a single portable executable with minimal footprint. Chinese / English UI uses Microsoft YaHei UI / Segoe UI automatically (with fallback when YaHei is absent).

---

## 🚀 快速开始 / Quick Start

1. 前往 [Releases 页面](https://github.com/iosvcnm/lumen/releases/latest) 下载最新的 `lumen.exe`。
2. 双击直接运行，点击系统托盘图标即可呼出调节面板（支持通过设置开启「开机自启动」）。
3. **快捷键与隐藏交互**：
   - 鼠标滚轮悬停在旋钮或托盘图标上可直接微调亮度。
   - 在面板顶部的显示器下拉列表中，**右键任意显示器**即可「重命名」为自定义名称（按显示器独立保存，重启后仍生效；支持中文与「恢复默认」）。
   - 设置页「关于」组内点击「检查更新」可跳过冷却时间立即检查更新。

---

## 🛠️ 从源码构建 / Build from Source

项目基于原生 Windows API 与 MinGW-w64 (GCC) 构建，无第三方 UI 框架依赖：

```bash
git clone https://github.com/iosvcnm/lumen.git
cd lumen
build.bat
```
