# CS2Log v2.0 (Pure Native C++) 全套测试方案

## 验收硬指标
- 内存：加载全量 281 局真实日志并渲染主窗口后，任务管理器 Private Working Set **< 10 MB**（静止 CPU 0.0%）。
- 性能：冷启动至首帧上屏 **< 50 ms**；增量同步 **< 5 ms**；全量 74 份日志冷解析 **< 200 ms**。
- 体积与依赖：单文件 `CS2Log.exe` 零非系统 DLL（仅 Win32/UCRT/Direct2D/DirectWrite/WIC），支持 Win10 1809+ 与 Win11。
- 正确性：与 `v1.3.2` 在本机 281 局真实日志上逐字段 **0 偏差**。

## 分层测试矩阵

| 层级 | 范围 | 执行方式 | 通过标准 |
| :--- | :--- | :--- | :--- |
| **T1 核心单元测试** | SHA-1/UID、SteamID64 校验、JSON 读写与损坏 `.bak` 恢复、跨年单调时间、截断归档、硬件读取、变更快照、交叉联动 `FilterFacets` | `unit_tests.exe`（自动化） | 全部用例 0 失败 |
| **T2 黄金基线 1:1 对账** | 本机 74 份真实日志（`pwa_*.log` + `console.log`），与 `v1.3.2` 生成的 `state.json` 逐局比对 | `unit_tests.exe`（自动化） | 局数完全相等，0 漏解，0 字段偏差 |
| **T3 持久化与迁移** | 兼容读取现有 `%LOCALAPPDATA%\CS2Log\`、旧版 `PWAStats` 迁移、`ClearConsoleLog` 占用锁拦截、原子写入防断电 | `CS2Log.exe --self-test` | 全部断言 PASS，不覆盖用户数据 |
| **T4 性能、内存与泄漏压测** | 冷启动首帧、Private WS、连续切换 Tab/刷新/缩放/滚动 200 次前后 GDI 句柄 / USER 句柄 / 内存对比 | `--bench-stress`（自动化，由子代理执行） | Private WS < 10 MB，句柄增量 = 0 |
| **T5 视觉与交互审视** | 深/浅战报页、展开明细、统计页（柱状/折线 + Tooltip + 变更节点）、对局页、配置引导弹窗、节点弹窗、`2480×1400` PNG 分享图 | 主模型结合 `--capture-*` 亲自视觉审视 | 无截断/重叠/对比度缺陷，字体清晰平滑 |
| **T6 Win10/11 兼容与依赖审计** | PE 导入表审计（零外部 DLL）、PerMonitorV2 动态加载、字体回退（`Noto Sans SC` → `Microsoft YaHei UI`）、DWM 降级 | `llvm-objdump -p` + 回退实测 | 零 `libstdc++`/`vcruntime` 外部依赖 |
