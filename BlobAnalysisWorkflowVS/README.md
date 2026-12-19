# Blob 分析工作流

基于 Qt 6 Widgets 与 HALCON 12 C++ 接口的 Windows 桌面 Blob 分析工具，支持单图交互调试和文件夹图像集批量处理。当前工程的应用代码与界面资源均为重新实现，功能与原有工作流保持一致，并修复了原实现中的若干流程和边界问题。

## 功能

- 单图加载、图像文件夹加载、上一张/下一张浏览。
- 灰度、R、G、B、H、S、V 七种通道转换与切换。
- 双阈值全局分割、连通域分离。
- 圆/矩形结构元的开运算、闭运算，按点击顺序累积。
- 面积区间筛选、孔洞填充。
- 目标面积统计、按面积排序、中心十字叠加和结果汇总。
- 单图完整 Blob 流程执行。
- 图像集批量处理、任务取消与结果统计。
- HALCON 窗口嵌入 Qt 控件，高 DPI 适配。

## 结构

| 文件 | 职责 |
| --- | --- |
| `MainWindow.*` | 界面、参数状态、单图流程、批处理调度和结果展示 |
| `HalconView.*` | HALCON 窗口嵌入、图像显示、区域/中心/文字叠加 |
| `ImageRepository.*` | 单图与文件夹路径列表、图像索引和导航边界 |
| `ImageChannels.*` | 灰度、RGB、HSV 通道的生成与缓存 |
| `BlobAnalyzer.*` | 阈值、形态学、连通域、面积筛选、孔洞填充与特征统计 |
| `BatchScheduler.*` | 批处理节拍线程，只负责按间隔发出帧信号 |

批量处理的图像读取、算法执行和界面更新都在 Qt 主线程完成，`BatchScheduler` 仅作为节拍器，避免跨线程操作 HALCON 对象和界面控件。

## 构建环境

- Visual Studio 2022/2026 兼容的 C++ 工具链，工程当前使用 `v145` 工具集，可按本机环境调整。
- Qt 6.11.2 MSVC 2022 64-bit，Qt VS Tools 安装名为 `6.11.2_msvc2022_64`。
- HALCON 12 x64 SDK。

设置环境变量 `HALCONROOT` 指向 HALCON 安装目录，例如：

```text
HALCONROOT=E:\tool\Halcon12
```

工程通过 `$(HALCONROOT)\include`、`$(HALCONROOT)\include\halconcpp` 和 `$(HALCONROOT)\lib\x64-win64` 查找 HALCON。也可以向 MSBuild 传入 `/p:HalconRoot=<path>`。

打开 `BlobAnalysisWorkflowVS.slnx`，选择 `Debug|x64` 或 `Release|x64` 后生成。运行程序时需要确保 Qt 的 bin 目录和 `%HALCONROOT%\bin\x64-win64` 在 `PATH` 中，或使用 `windeployqt` 与 HALCON 运行库完成部署。

## 操作流程

1. 选择“单图”或“多图”，加载图像或图像集。
2. 点击“转换通道”，再选择需要分析的通道。
3. 调整阈值、形态学步骤、面积范围和填充孔洞选项，图像会实时刷新预览。
4. 单图模式下点击“单图处理”查看最终标注；多图模式下点击“多图处理”从第一张开始逐张执行，可随时点击“任务结束”。
5. “重置筛选”会清空形态学步骤、面积筛选和孔洞填充，但保留阈值设置。

预览结果逐条显示面积；数量较多时图像上的面积列表只显示前 12 个，完整列表可通过图像区域的工具提示查看。
