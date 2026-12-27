# PWA Stats

轻量化纯原生 Windows 桌面版 CS2 本地日志战报工具，支持**完美世界竞技平台**以及 **Steam 官匹 / 国际服 / FACEIT / 5E / 社区服**。

- **纯原生零浏览器内核**：零 Edge、零 WebView2、零 Chromium、零本地 HTTP 端口、零后台常驻进程。
- **288 KB 单文件绿色运行**：从 [Releases](https://github.com/JiJiC31/pwa-stats/releases/latest) 下载 `PWAStats.exe` 双击即开、关闭即退出；直接调用 Windows 10/11 内置 `.NET 4.x` + WPF DirectX 渲染，无需安装 Python 或任何运行库。
- **零性能开销、零反作弊风险**：只读 CS2 引擎原生控制台日志（`pwa_*.log` / `console.log`），不注入游戏、不挂悬浮窗、不轮询传感器。
- **白天 / 夜晚双皮肤**：顶栏一键切换浅色/深色皮肤，Windows 原生标题栏与导出的 PNG 战报图同步跟随。
- **历史归档防丢失**：缓存与设置保存在 `%LOCALAPPDATA%\PWAStats\state.json`，不会在当前目录生成杂乱文件；已同步的对局会持久保留在本地缓存中，即使 `console.log` 后续被覆盖或清空也不会丢失历史记录。

## 全平台启用方式

- **完美世界竞技平台**：默认自动生成 `pwa_*.log`，双击 `PWAStats.exe` 即可直接读取，无需配置。
- **Steam 官匹 / 国际服 / FACEIT / 5E / 社区服**：在 Steam 右键 `Counter-Strike 2 → 属性 → 通用 → 启动选项` 粘贴以下官方参数：
  ```text
  -condebug -consolelog_append
  ```
  软件内「目录 → 全平台配置引导」也提供一键复制与只读启动项检测。

## 主要功能

- **战报**：展示平均帧、`1% Low`、`每秒低帧`、延迟与丢包及简洁硬件/网络摘要；默认折叠「专业明细」，展开可看全中文帧耗时拆解、双向网络统计与极端尖峰（95%秒）。
- **一键导出与排障**：支持导出高清 PNG 战报图；支持按本局异常生成排障提示词，复制后直接发给任意 AI 工具分析。
- **趋势与前后对比**：自绘 DirectX 矢量折线图（悬停看详情、点击跳转单局）；支持按当前时间锁定或指定历史分钟添加变更节点（也可一键对齐到某局之前/之后），做同日或跨天前后对比，附对局服务器节点统计（兼容直连与 Valve SDR 中继）。
- **对局检索**：全量历史对局列表，默认过滤 `<60 秒` 碎片局，支持筛选异常局与多账号切换。

## 自行编译

修改 `native\Core.cs` 或 `native\NativeUi.cs` 后，在项目目录执行：

```powershell
.\build_exe.ps1
```

使用 Windows 内置 `.NET 4.x csc.exe`，约 0.14 秒即可编出单文件 `PWAStats.exe`。
