# 显示器自定义名称（重命名）说明

范围：新增「按显示器重命名」功能，尚未推送 / 发布。日期：2026-12-28。
动机：部分显示器（小米/Redmi 等）`WmiMonitorID` 友好名统一上报为 `Mi Monitor`，内置屏名为「内置显示屏」，同型号双屏只能靠自动加的 ` (1)(2)` 后缀区分，既难辨认也不能自定义。

## 一、功能（用户视角）

1. 面板顶部显示器下拉列表中，**右键任意显示器** → 「重命名…」→ 在**该行原位置**内联出现一个单行编辑框（贴合行矩形，不遮挡右侧旋钮/亮度百分比），预填当前名称并**全选**，打开即可直接打字替换。
2. 交互：`Enter` 确认保存、`Esc` 取消；点击编辑框外部（失焦）自动提交保存。支持中文等 Unicode。
3. 确定后立即持久化并刷新面板、任务栏贴片、设置校准页，**无需重启**；重启 lumen 后仍生效。
4. 输入清空或等于原名 → 等同恢复默认；右键菜单另有「恢复默认名称」（仅当该显示器有自定义名时出现）可直接还原为原始 EDID 名或「内置显示屏」/「通用外接显示器 N」。
5. 每台显示器按稳定 `key` 独立保存，两台同名 `Mi Monitor` 分别重命名互不冲突。

## 二、实现要点

- **结构体**：`Mon` 新增 `customName`，与原有 `name`（原始/回退名）分开；统一展示入口 `DisplayName(m)` = `customName` 非空 ? `customName` : `name`。
- **持久化**：`Name_<key>`（REG_SZ，UTF-16）经 `RegPutStr/RegGetStr` 读写，删除用新增的 `RegDelStr`。不改 `key` 生成规则，不影响 `Last_<key>`/`SelMonitor` 等既有配置。
- **加载**：`ApplyNames()` 每台读 `Name_<key>` 并 `TrimName` 裁剪（读时也钳制，防手改脏值）；`m.name` 的 EDID/回退/去重逻辑原样保留、不被覆盖。
- **名称规整** `TrimName`：去首尾空白，截断到 `kNameMax = 48` 个 UTF-16 单元；截断后若末位落在高代理区（0xD800–0xDBFF），退一格避免半个代理对（emoji/生僻字）。
- **展示点统一**：面板 pill（`draw.cpp`）、下拉列表（`panel.cpp`）、设置校准页（`settings.cpp`）、任务栏贴片（`badge.cpp`）全部走 `DisplayName`；既有省略号/宽度截断继续生效。诊断导出（`CopyDiagnostics`）在有自定义名时同时输出原始 EDID，如 `自定义名 (EDID: Mi Monitor)`。
- **UI**：新增 `src/rename.cpp` 的 `ShowRenameDialog()` —— `WS_POPUP` 轻量窗 + 原生 `EDIT` 子控件（保证中文 IME），自绘圆角卡片跟随 `g_pal`/`g_dark`/`g_dpi`；EDIT 用 `WM_CTLCOLOREDIT` 配色。落盘**不在**对话框内做，由 `OnPanelRButtonUp` 用弹窗前拷贝的 `key`/原名在弹窗关闭后读写，并按键在当前列表重查更新，避免模态循环期间重扫导致引用/索引悬空。
- **右键菜单自绘**：新增 `src/ctxmenu.cpp` 的 `ShowMonitorContextMenu()` —— `WS_EX_LAYERED` 的 `WS_POPUP` + `UpdateLayeredWindow`（GDI+ 抗锯齿），圆角卡片 + 1px 柔和描边 + 轻阴影，配色复用 `g_pal`/`g_dark`/`g_dpi`；上区「✎ 重命名…」、1px 分区线、下区「↺ 恢复默认名称」（无自定义名时置灰禁用）；悬停圆角胶囊高亮，点击触发、点外部 / Esc 关闭。
- **分区语言统一**：校准页（`settings.cpp` 单屏偏移列表）行距略放宽并在行间 / 说明与列表间加 1px 柔和水平分割线，与右键菜单、下拉列表的分区风格一致。
- **内置名去重**：下拉行不再对「内置显示屏」重复追加「(内置)」后缀；名称缺失时也有回退，避免只剩后缀。
- **防误隐藏**：右键/弹窗期间置 `g_renaming`，`WM_ACTIVATE`/`WM_AUTOHIDE` 隐藏条件加 `&& !g_renaming`，避免弹出菜单抢激活的瞬间面板被藏。
- **资源**：自绘 `HFONT/HBRUSH` 在 `WM_DESTROY` 里 `DeleteObject` 回收；关闭顺序先 `EnableWindow(owner, TRUE)` 再 `DestroyWindow`。

## 三、边界

- 自定义名与原始名相同（或仅空白）→ 视为恢复默认，不写 `Name_<key>`。
- 显示器离线/被拔：`Name_<key>` 仍留在注册表，重新接入（同 key）自动生效；当前列表查不到时不报错。
- 不改亮度控制/平均/`Adjustable` 逻辑；纯新增可选项，缺失即回落到原行为，旧配置不受影响。

## 四、验证

1. `build.bat` 零警告通过。
2. 下拉右键 → 重命名 → 中文名确定：面板/贴片/设置即时一致；关闭重开与重启 lumen 均生效（`reg query HKCU\Software\lumen` 见 `Name_<key>`）。
3. 恢复默认/清空回到原名；超长含 emoji 名截断为省略号、不撑破布局、无半个字符。
4. 两台同名 `Mi Monitor` 分别改名互不影响。
