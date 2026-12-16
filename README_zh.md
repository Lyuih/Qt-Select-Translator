# Qt-Select-Translator

<p align="center">
  <b>轻量级 Windows 桌面端 AI 划词翻译工具（基于 Qt 6 + C++17 原生开发）</b>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/Qt-6.5%2B-41CD52?style=flat-square&logo=qt" alt="Qt 6.5 或更高版本">
  <img src="https://img.shields.io/badge/C%2B%2B-17-00599C?style=flat-square&logo=cplusplus" alt="C++17">
  <img src="https://img.shields.io/badge/Platform-Windows%2010%2F11-0078D6?style=flat-square&logo=windows" alt="Windows">
</p>

<p align="center">
  <a href="README.md">English</a> | <b>简体中文</b>
</p>

**Qt-Select-Translator** 是一款使用 C++17 和 Qt 6 开发的 Windows 桌面划词翻译工具，常驻系统托盘。用鼠标左键拖拽选中文字或双击选中单词后，点击鼠标旁的「译」气泡，即可在弹窗中查看逐步输出的结构化 AI 译文。

---

## ✨ 核心特性

- **🎯 全局划词**
  - 通过 Windows 低级鼠标钩子（`WH_MOUSE_LL`）监听鼠标事件，将取词交给后续异步处理。
  - 支持**左键拖拽划词**与**双击选中单词**，按住 `Ctrl` 或 `Alt` 时跳过取词。
- **🛡️ 防误触与剪贴板恢复**
  - 通过 `Ctrl+C` 取词，仅在剪贴板序列号（`GetClipboardSequenceNumber`）变化且读到非空文本时显示翻译入口。
  - 取词前备份剪贴板内容，并在检测到内容变化后恢复所备份的数据。支持图片、URL（包括文件链接）、HTML 和纯文本。
  - 自动屏蔽本软件自身进程、桌面/任务栏以及自定义黑名单进程（如全屏游戏、Photoshop 等）。
- **⚡ AI 结构化流式翻译（SSE）**
  - 使用支持 SSE 的 OpenAI Chat Completions 兼容接口，配置示例见下方的 DeepSeek 和本地 Ollama。
  - 译文按固定结构逐步显示：单词或短语展示语言方向、核心译文、音标、词性释义与双语例句；句子或段落直接输出纯净译文。外语译为简体中文，中文译为英文。
  - 内存中最多缓存 100 条最近使用的译文。支持取消请求和空闲超时设置。
- **🎨 翻译气泡与卡片弹窗**
  - 默认先显示「译」气泡，闲置 5 秒后隐藏。可在设置中切换为划词后直接弹窗翻译。
  - 弹窗显示时不抢占当前窗口焦点，支持拖拽移动、固定、重试和一键复制纯净译文。未固定时点击弹窗外部可隐藏，并根据鼠标所在屏幕的可用区域自动调整位置。
- **⚙️ 系统集成**
  - 系统托盘常驻，可通过托盘菜单暂停或开启划词监听，并打开设置。
  - 支持单实例防重复启动（`QLocalServer`）及 Windows 开机自启动。

---

## 📸 界面预览

![划词翻译演示](assets/demo.gif)

---

## 🛠️ 编译与打包指南

### 环境要求

- Windows 10 / 11
- Qt 6.5 或更高版本，包含 `Core`、`Widgets` 和 `Network` 模块
- CMake 3.19 或更高版本
- 与所安装的 Qt Kit 匹配的 MSVC 或 MinGW 编译器，需支持 C++17

### 本地编译

在已配置 Qt Kit 对应编译器的终端中执行以下命令。

```powershell
git clone https://github.com/Lyuih/Qt-Select-Translator.git
cd Qt-Select-Translator

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

如果 CMake 找不到 Qt，在第一条 `cmake` 命令中添加 `-DCMAKE_PREFIX_PATH="<Qt Kit 安装目录>"`。构建生成 `translate.exe`，单配置生成器通常输出到 `build/`，Visual Studio 等多配置生成器通常输出到 `build/Release/`。

### 独立打包发布

将 Release 版的 `translate.exe` 复制到空目录，在该目录中使用同一个 Qt Kit 的 `windeployqt` 收集依赖。

```powershell
windeployqt --release --no-translations translate.exe
```

如果发行包使用 Schannel 访问 HTTPS 接口，确认打包目录中包含 `tls/qschannelbackend.dll`。

---

## ⚙️ 配置说明

首次启动后，右键点击系统托盘中的应用图标，选择 **设置**。API 接口地址需填写完整的 Chat Completions 地址。

| 配置项 | 示例（DeepSeek） | 示例（本地 Ollama） |
| :--- | :--- | :--- |
| **API 接口地址** | `https://api.deepseek.com/v1/chat/completions` | `http://localhost:11434/v1/chat/completions` |
| **API Key** | `sk-xxxxxxxx` | *(留空即可)* |
| **模型名称** | `deepseek-chat` | `qwen2.5:7b` |

翻译和划词设置保存在 `translate.exe` 同级目录的 `config.ini` 中。开机自启动设置保存在 Windows 当前用户的注册表中。

---

## 📂 项目结构

```text
├── CMakeLists.txt
├── README.md                     # 英文说明文档
├── README_zh.md                  # 中文说明文档
├── assets/                       # 应用图标与演示资源
├── main.cpp                      # 程序入口与单实例检查
├── core/
│   ├── ConfigManager.{h,cpp}     # INI 配置持久化与开机自启管理
│   └── TranslationResult.h       # 结构化翻译结果数据模型
├── network/
│   └── TranslatorService.{h,cpp} # AI 流式 SSE 请求、结构化解析与缓存
├── hook/
│   └── SelectionMonitor.{h,cpp}  # 全局鼠标钩子、防误触与剪贴板保护
└── ui/
    ├── TrayController.{h,cpp}    # 系统托盘与全局事件调度中心
    ├── FloatingButton.{h,cpp}    # 迷你悬浮气泡
    ├── TranslationPopup.{h,cpp}  # 无边框结构化流式翻译卡片弹窗
    ├── SettingsDialog.{h,cpp}    # 可视化设置窗口
    └── TestWindow.{h,cpp}        # 内部翻译测试窗口
```

---

## ⚠️ 已知限制

- 划词依赖目标应用响应 `Ctrl+C` 并写入可复制的文本。无法复制文本的窗口无法取词。
- 受 Windows 用户界面特权隔离（UIPI）限制，以普通用户权限运行本软件时，无法向以管理员权限运行的窗口发送 `Ctrl+C` 取词。

## 📄 开源协议

本项目采用 [Apache License 2.0](LICENSE) 开源。
