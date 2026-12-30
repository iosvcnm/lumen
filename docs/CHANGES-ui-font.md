# 字体集中管理与回退行为（UiFont）

范围：v1.6.0 之后、尚未推送 / 发布的改动（与「关于」组检查更新重做同期）。日期：2026-12-30。

## 一、用户可见变化

1. **英文界面字体从微软雅黑 UI 换为 Segoe UI**：`Lang = English`（或跟随系统解析为英文）时，全部界面
   文字（面板/OSD/设置/菜单/贴片）改用 Segoe UI——与 Windows 系统英文字体一致，字距与基线不再有
   「中文字体排拉丁字母」的松散感。
2. **未安装微软雅黑的环境不再字距漂移**：精简版 Windows / Server 可能没有雅黑。此前 GDI+ 查不到族名会
   静默落到默认字体；现在中文界面下先用 GDI `EnumFontFamiliesExW` 探测雅黑是否存在，不存在即回退
   Segoe UI（其 CJK 字形由 GDI+ 字体链接自动补齐）。
3. 中文界面 + 已装雅黑：视觉与之前完全一致，无变化。

## 二、实现要点

- 唯一入口 `UiFont()`（`src/strings.cpp`）：按 `g_lang` 返回 `kFontCJK`（Microsoft YaHei UI）或
  `kFontLatin`（Segoe UI），结果按语言缓存；探测不依赖 GDI+ 初始化（`LoadConfig` 阶段 GDI+ 尚未 startup）。
- 替换全部 **21 处**硬编码字面量：settings（`SET_FONT_L` 宏）、panel、draw、badge、osd、ctxmenu、rename。
- draw.cpp 的字标回退表（Segoe UI Semibold → Segoe UI Bold → 主字体）第三候选同步改为 `UiFont()`。
- 函数名特意避开 GDI+ 同名类 `FontFamily`（badge.cpp 等在 `using namespace Gdiplus` 下会歧义）。

## 三、验证

- `build.bat` 零警告。
- 深色/浅色主题下面板与设置页渲染正常（中文环境命中雅黑，与改动前像素级一致）。
- 无雅黑环境与英文环境的行为无法在本机直接构造，依赖 `EnumFontFamiliesExW` 的标准语义（查无族名
  即枚举回调不命中）。
