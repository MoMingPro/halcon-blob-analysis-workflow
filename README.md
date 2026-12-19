# HALCON Blob 分析工作流

基于 Qt 6 Widgets 与 HALCON 12 C++ 接口的 Windows 桌面 Blob 分析示例，包含 Visual Studio 工程实现和测试图片资源。

## 目录

| 路径 | 说明 |
| --- | --- |
| `BlobAnalysisWorkflowVS/` | Visual Studio 工程；功能与构建说明见 [BlobAnalysisWorkflowVS/README.md](BlobAnalysisWorkflowVS/README.md) |
| `img/` | 用于批量处理的示例图片 |

## 构建环境

- Qt 6.11.2 MSVC 2022 64-bit
- HALCON 12 x64 SDK（未随仓库分发，需自行安装）
- Visual Studio 2022/2026 C++ 工具链（VS 工程当前使用 `v145` 工具集）
- Qt VS Tools（VS 工程）

VS 工程通过环境变量 `HALCONROOT` 定位 HALCON 安装目录。

## 说明

- 仓库保留 Visual Studio 工程源码与图片资源，不包含 `build/`、`.vs/`、`x64/` 等编译产物。
- HALCON 为商业软件，其 SDK 与运行库不包含在本仓库中。

功能与操作流程详见 `BlobAnalysisWorkflowVS/README.md`。
