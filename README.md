# PWA Stats

轻量化纯原生 Windows 桌面版 CS2 完美世界竞技平台日志战报工具。

- **彻底无浏览器内核**：零 Edge、零 WebView2、零 Chromium、零本地 HTTP 端口、零后台常驻进程。
- **单文件绿色运行**：[PWAStats.exe](PWAStats.exe) 仅 **270 KB**，直接调用 Windows 10/11 内置 `.NET 4.x` + WPF DirectX 硬件加速渲染，无需安装 Python 或任何运行库，双击即开、关闭即退出。
- **白天 / 夜晚双皮肤**：支持顶栏一键切换浅色/深色皮肤（含 Windows 原生标题栏与 PNG 战报图同步）。
- **数据落盘干净**：缓存与设置存于 `%LOCALAPPDATA%\PWAStats\state.json`，把 exe 放桌面也不会生成额外文件夹。

## 核心功能

- **自动定位日志**：Steam 注册表 + `libraryfolders.vdf` + `appmanifest_730.acf` → 完美平台配置 → 常见盘符路径 → 手动浏览兜底。
- **战报**：`平均帧`、`1% Low`、`每秒低帧`、`延迟 / 丢包` + 简洁硬件/网络摘要；默认折叠「专业明细」（全中文帧耗时拆解、双向网络表、极端尖峰与系统参数）；支持导出高清 PNG 战报图与一键「复制给 AI 分析」。
- **趋势**：自绘 DirectX 矢量折线图（悬停十字线看详情、点击跳转单局），支持精确到秒/分的变更节点（当前时间锁定、历史日历/时分选择、快速对齐某局前后）与同日精确 A/B 对比，附服务器 IP 统计表。
- **对局**：全部历史对局检索表，默认过滤 `<60 秒` 碎片局，支持筛选异常局。

## 重新编译

修改 `native\Core.cs` 或 `native\NativeUi.cs` 后执行：

```powershell
.\build_exe.ps1
```

使用 Windows 内置 `csc.exe` 约 0.14 秒编出单文件 `PWAStats.exe`。
