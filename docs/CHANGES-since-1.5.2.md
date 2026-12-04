# lumen v1.5.3 候选优化说明（功能与实现逻辑）

范围：v1.5.2（`73ca8e4`）之后的三个本地提交 `fc1be7b`、`2ed3cb2`、`1ab05b9`，尚未推送 / 发布。
对应反馈：issue #11（HDR 下遮罩调光发灰掉对比；显示模式切换后「0 台可控」）。
实测环境：外接 KTC TRG ZQ27F21（HDR 开）+ 内置 BOE 屏；2026-12-03。

## 一、功能清单（用户视角）

1. **HDR 下真 SDR 调光**：HDR 开启即接管，直接调显示器 SDR 白电平，画面不发灰、不掉对比；0–100% 全段有效。
2. **触底遮罩补暗**：白电平压到 Windows 下限 80 尼特后，自动叠加黑遮罩继续压暗（最深 94%），夜间可以比系统允许的更暗；面板提示行显示「遮罩补暗」。
3. **Windows 滑条跟随**：直接拖系统「SDR 内容亮度」滑条 = 设定新基准，lumen 百分比自动回 100%，两边数值不再互相打架。
4. **「0 台可控」修复**：HDR 开关 / 插拔显示器后数秒内不再把屏误判为不可调，下拉恢复「全部显示器(2台)」。
5. **残留遮罩修复**：触底压暗状态下把系统滑条拉亮，旧遮罩立即清除，不再「数值 100% 画面却仍暗」。

## 二、实现逻辑

### 2.1 HDR 下真 SDR 白电平调光（fc1be7b）

- **API 通路**：`DisplayConfigGetDeviceInfo(GET_SDR_WHITE_LEVEL=11)` 读；写用未公开
  `DisplayConfigSetDeviceInfo(type=0xFFFFFFEE)`，结构 `{header; UINT SDRWhiteLevel; UCHAR finalValue=1}`，
  数值 = 尼特 × 1000 / 80。无需管理员、不写系统注册表（Twinkle Tray 同路径）。
- **取值规整** `NormNits`：钳制 80–480 尼特，按 4 尼特步进取整（系统滑条步进）。
- **锚点语义**：接管时 `CaptureSdrAnchors()` 读当前白电平作为 100% 锚点，lumen 百分比 = 相对锚点的调暗比例。
  锚点持久化在 `SdrAnchor_<key>` / `SdrLast_<key>`：当前值 == 上次我们写入的值 → 沿用原锚点（防漂移）；
  否则视为用户动了滑条，以当前值为新锚点。
- **写入顺序** `WriteOne`：软件调光生效且非 WMI 屏时先试 `SdrWhiteDim`；SET 失败才回退
  gamma LUT（写后读回校验）与全区间遮罩。内置屏走 WMI，不进入此通路。
- **解除与还原**：HDR 关闭 / 退出程序 / 三态切到「关」→ `RestoreSdrWhiteAll` 还原锚点 +
  `ResetGammaAll` + `OverlayCloseAll` + 重放回 DDC 背光通路。
  注意 HDR 关闭时 SET 返回 50（不支持），无法即时还原，Windows 会记住最后写入值——这正是锚点必须持久化的原因。

### 2.2 触底两段式调光 + 遮罩补暗（1ab05b9）

`SdrWhiteDim(dev, pct)` 内：

```
floorPct = max(1, 80 * 100 / anchor)      // 触底档位：anchor × pct = 80 尼特
pct >= floorPct : nits = anchor × pct     // 100% 直接取锚点；白电平按比例
pct <  floorPct : nits = 80               // 钳在下限
                  dim  = 100 - pct * 100 / floorPct   // 剩余调光量交给遮罩，线性
```

- 遮罩经 `WM_DIM` 投递到主线程 `OverlayApply`：alpha = `255 × min(94, dim) / 100`；
  点击穿透、置顶、分层黑窗盖住整块屏，并垫到面板之下（面板 / OSD 不受遮罩影响）。
- `dim == 0` → `OverlayClose` 销毁该屏遮罩；`g_sdrOverlay` 标志驱动提示行
  「Windows 白电平 %lu · lumen 调光 %d%% · 遮罩补暗」。
- **连续性**：pct = floorPct 处 nits = 80 且 dim = 0，两侧无跳变；pct 从触底区回升时遮罩线性变浅直至消失。
- **跨重启**：启动 `RestoreBrightness` 按 `Last_<key>` 记忆重放，遮罩随百分比一同恢复。

### 2.3 滑条跟随与残留重放（2ed3cb2 + 1ab05b9 修复）

- `TMR_HDR_POLL`（3s）：`RefreshHdrFlags` → `AutoGammaSync`（HDR 开接管 / 关回退）→ `SyncSdrAnchors`。
- `SyncSdrAnchors`：某屏当前白电平 ≠ `SdrLast_<key>` → 采纳为新锚点、该屏 `pct = 100`、写 `Last_ = 100`、重算 `g_val`。
- **修复点**：采纳后调用 `RestoreBrightness(true)` 合并重放一次。白电平本身已是用户拖到的值（再写等值），
  但触底遮罩 / gamma 还停在旧百分比上；不重放就会出现「滑条拉亮了、画面仍被遮罩压暗」。
  重放按各屏记忆值一次投递（Writer 的 Post 是覆盖式，逐台发会丢任务）。

### 2.4 「0 台可控」回归修复（fc1be7b）

- `Scan()` 在显示模式切换后 3 秒窗口（`changeWindow`）内不做阻塞式 DDC 回读，直接按可调处理（`ok = true`）；
  旧逻辑按 `Last_` 记忆判定，新装用户 / 显示器键变化时会被误判为不可控。
- `TMR_RESCAN` 3.5 秒后静默重扫，用真实 DDC 状态修正可控性判定，界面不卡死。

### 2.5 复用的写入线程自愈机制

覆盖式 jobs 队列；单批写入 4s 看门狗（DDC 卡死即放弃该批）；失败冷却 8s（`sickUntil`），
冷却期内挂起补写；HDR 下 DDC 失败且三态为「HDR 下自动」时自动接管并重放。本轮 SDR 通路同样经此线程，节流与单屏偏移行为不变。

## 三、数据流

```
热键 / 滚轮 / 面板 / 定时 ─→ Post(pct) ─→ Writer 线程 ─→ WriteOne(dev, pct)
                                                ├─ HDR 且 SDR 可用 ─→ SdrWhiteDim ─→ SetSdrWhiteNits + WM_DIM(遮罩)
                                                ├─ SDR 不可用 ─────→ gamma LUT(读回校验) + WM_DIM
                                                └─ 非 HDR ────────→ DDC / WMI 背光
TMR_HDR_POLL(3s) ─→ RefreshHdrFlags ─→ AutoGammaSync(接管/回退)
                                  └─→ SyncSdrAnchors(滑条跟随 + 重放清残留)
```

## 四、注册表键（HKCU\Software\lumen）

| 键 | 含义 |
| --- | --- |
| `SdrAnchor_<key>` | 该屏 100% 锚点（尼特），持久化防漂移 |
| `SdrLast_<key>` | 我们上次写入的白电平原始值，用于判断用户是否动了滑条 |
| `Last_<key>` | 该屏亮度百分比记忆，启动 / 唤醒 / 滑条跟随后重放依据 |
| `GammaDim` | 软件调光三态：0 关 / 1 始终开启 / 2 HDR 下自动（默认） |

`<key>` 为显示器硬件 ID 段（如 `MONITOR\TRG0000\{4d36e96e-…}\0001`）。

## 五、实测记录（2026-12-03）

外接屏锚点 144 尼特 → 触底档 55%。遮罩 alpha 理论值 = 255 × dim / 100：

| lumen pct | 白电平原始值 / 尼特 | 遮罩 alpha 实测 | 理论 dim |
| --- | --- | --- | --- |
| 100 | 1800 / 144 | 无遮罩 | 0 |
| 50 | 1000 / 80 | 25 | 10 |
| 39 | 1000 / 80 | 76 | 30 |
| 34 | 1000 / 80 | 99 | 39 |

- 回升到 100%：遮罩销毁、白电平回锚点 1800。
- 重启后按记忆 pct=50 重放：遮罩 alpha 25，与公式一致。
- 模拟拖滑条到 1800（触底压暗状态下）：修复前遮罩残留 alpha 76；修复后 5s 内清空、pct=100、锚点 144。
- 面板截图确认提示行「Windows 白电平 1000 · lumen 调光 39% · 遮罩补暗」。
- 编译 0 错误 0 警告（933376 字节），已部署 `D:\Tb\lumen.exe` 并运行验证。

## 六、已知限制

- 白电平下限 80 尼特、遮罩最深 94%（透光 6%），无法到真 0；触底区靠遮罩补暗，对比度观感仍受黑罩物理限制。
- HDR 关闭时 SET 不支持，还原依赖锚点持久化；用户在 HDR 关闭期间改滑条，下次接管时采纳为新锚点。
- 内置屏走 WMI 背光通路，不参与 SDR 白电平与遮罩补暗。
- 「精确熄屏（DDC 0xD6）」默认关闭不变：KTC / MStar 方案固件写 0xD6 会永久损坏 OSD（issue #6）。

## 七、提交与发布状态

| 提交 | 内容 |
| --- | --- |
| `fc1be7b` | HDR 下真 SDR 白电平调光 + 「0 台可控」回归修复 |
| `2ed3cb2` | Windows SDR 滑条采纳为新锚点 |
| `1ab05b9` | 触底遮罩补暗 + 采纳锚点后重放清残留遮罩 |

`APP_VERSION` 仍为 1.5.2；发布时升 1.5.3。本机 github.com 被阻断，推送走 GitHub Git Data API（blobs→tree→commit→refs）。