# C6748 Subband Audio Processing

基于 TI TMS320C6748 DSP 的实时子带音频处理系统，实现 Haar 8 点完美重构滤波器组，支持 ADC/DAC 帧流式音频 I/O。

## 功能特性

- **子带分解与合成**：Haar 8 点完美重构（Perfect Reconstruction）滤波器组
- **三种工作模式**：直通（Bypass）、半增益（Half Gain）、Haar 8-PR 变换
- **实时音频流**：ADC 采集 → 子带处理 → DAC 输出，帧级流式处理
- **完整外设驱动库**：LED、按键、定时器、UART、RS485、Flash、EEPROM、LCD、触摸屏、EDMA、SPI、I2C 等

## 硬件平台

| 组件 | 型号 |
|------|------|
| DSP | TI TMS320C6748 |
| 开发环境 | Code Composer Studio (CCS) |
| 仿真器 | XDS100v2 / XDS200 |

## 工程结构

```
├── Code/
│   ├── User/          # 用户应用层（子带算法、示例程序）
│   ├── Driver/        # 外设驱动层（LED、ADC、UART 等）
│   └── main.c         # 主入口
├── Include/           # DSP/数学/图像/向量库头文件
├── Library/           # 预编译库（DSPLib、MathLib、VLib 等）
├── TargetConfig/      # 链接脚本 (.cmd) 和目标配置 (.ccxml)
└── tools/             # 辅助工具脚本
```

## 快速开始

1. 使用 CCS 导入工程：`File → Import → CCS Projects → 选择项目根目录`
2. 连接 C6748 开发板与仿真器
3. 编译：`Project → Build All`
4. 下载运行：`Run → Debug`

## 第三方代码声明

`Include/` 和 `Library/` 目录下的库文件（StarterWare、DSPLib、IMGLib、MathLib、VLib 等）归 **Texas Instruments** 所有，受 TI 软件许可协议约束。本仓库仅包含编译所需的头文件和链接库，不改变其原始许可。

本项目自定义代码（`Code/`、`TargetConfig/`）采用 MIT 许可证，详见 [LICENSE](LICENSE)。

## 许可

自定义代码 © 2025 — MIT License

TI 库文件 © Texas Instruments — 保留所有权利
