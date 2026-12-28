## v2.0.0 更新内容

v2.0 使用纯原生 C++20（Win32 + DirectWrite + CPU SDF 软绘）完整重写前端与数据引擎，彻底脱离 .NET / WPF 与 WebView，解决 1080p 字体锯齿并将常驻内存压至 10 MB 以下。旧版 `%LOCALAPPDATA%\CS2Log\` 下的历史对局与变更节点数据自动无损继承。

- **字体平滑与低内存渲染架构**：
  - 采用 DirectWrite `IDWriteBitmapRenderTarget`（`Natural Symmetric` 二维抗锯齿）配合纯 CPU 解析 SDF 绘制圆角、细边框、柱状图与折线图，不加载 `d2d1.dll` / `d3d11.dll` / `d3d10warp.dll`，零显存与 GPU 驱动占用。
  - 已安装 `Noto Sans SC` 时优先使用 450 字重，未安装或干净 Windows 10/11 系统自动回退 `Microsoft YaHei UI` 并保持同等 `Natural Symmetric` 平滑效果；支持 Per-Monitor V2 DPI 动态缩放与 Win10 1809+ / Win11 深浅色标题栏自适应。
- **实测性能指标（281 局真实对局日志，Win11 1080p）**：
  - 冷启动首帧约 **18 ms**；全量解析 74 份日志（281 局）约 **85–90 ms**；硬件信息读取（纯注册表 / SMBIOS / DXGI 只读）约 **0.45 ms**。
  - 200 次连续跨页切换与图表重绘压力测试后，任务管理器专用工作集稳定在 **8.47 MB**（线程数 **4**，GDI/USER 句柄增量为 **0**）。
  - 仅依赖 Windows 系统自带 DLL（`DWrite.dll` / `dwmapi.dll` / `USER32.dll` / `GDI32.dll` 等），无需安装任何运行库。
- **功能与界面细节完善**：
  - 完整保留并对齐 v1.3.2 全部核心能力：战报页（4 列 KPI + 画面/网络摘要 + 当前主机配置 + 专业明细帧耗时拆解 + 文字战报与 AI 分析提示词复制 + 2480×1400 深浅色战报分享图）、统计页（柱状/折线双模式切换 + 交叉层级联动筛选 + 变更节点 A/B 对比 + 服务器线路统计）、对局页（10 列可排序虚拟化全量表）、目录与全平台配置引导弹窗。
  - 修正导出战报图丢失画面设置的问题；加宽「变更前后对比」节点下拉框避免名称截断；弹窗文本输入框采用原生 Win32 `EDIT` 控件以完整兼容中文输入法。

## 下载与使用

- 下载下方 **`CS2Log.exe`**（单文件绿色免安装，Windows 10 1809+ / Windows 11 64 位双击即可运行；可对照 `SHA256SUMS.txt` 校验文件哈希）。
- **完美世界竞技平台**：默认自动生成 `pwa_*.log`，双击 `CS2Log.exe` 即可读取，无需配置。
- **Steam 官匹 / 国际服 / FACEIT / 5E / 社区服**：在 Steam 右键 `Counter-Strike 2 → 属性 → 通用 → 启动选项`，在原有参数末尾加空格追加 `-condebug -consolelog_append` 后重启 CS2 即可（软件内「目录」弹窗提供自动检测与一键复制）。
- **首次运行提示**：个人开源项目未购买商业签名证书，Windows SmartScreen 弹出拦截提示时点击「更多信息 → 仍要运行」即可。
