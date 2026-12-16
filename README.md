# Qt-Select-Translator

<p align="center">
  <b>Lightweight AI Select-to-Translate Desktop Tool for Windows (Native Qt 6 + C++17)</b>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/Qt-6.5%2B-41CD52?style=flat-square&logo=qt" alt="Qt 6.5 or later">
  <img src="https://img.shields.io/badge/C%2B%2B-17-00599C?style=flat-square&logo=cplusplus" alt="C++17">
  <img src="https://img.shields.io/badge/Platform-Windows%2010%2F11-0078D6?style=flat-square&logo=windows" alt="Windows">
</p>

<p align="center">
  <b>English</b> | <a href="README_zh.md">简体中文</a>
</p>

**Qt-Select-Translator** is a lightweight Windows desktop select-to-translate utility built natively with C++17 and Qt 6, running quietly in the system tray. Simply drag-select text or double-click a word, click the floating bubble next to your cursor, and view structured AI translations streamed in real time.

---

## ✨ Key Features

- **🎯 Global Text Selection**
  - Uses a Windows low-level mouse hook (`WH_MOUSE_LL`) to monitor mouse events and hand off capture asynchronously.
  - Supports **left-button drag selection** and **double-click word selection**, automatically skipping capture when `Ctrl` or `Alt` is held.
- **🛡️ False-Trigger Protection & Clipboard Restoration**
  - Captures text via `Ctrl+C` and only triggers when `GetClipboardSequenceNumber` changes and non-empty text is retrieved.
  - Backs up the clipboard beforehand and restores it immediately after reading. Supports images, URLs (including file links), HTML, and plain text.
  - Automatically ignores its own windows, the Windows desktop/taskbar, and customizable blacklisted processes (e.g., fullscreen games, Photoshop).
- **⚡ Structured AI Streaming Translation (SSE)**
  - Compatible with any OpenAI Chat Completions endpoint supporting Server-Sent Events (SSE), including DeepSeek and local Ollama.
  - Streams results into a clean, fixed card layout: words/phrases display language pair, primary translation, phonetics, part-of-speech definitions, and bilingual examples; sentences/paragraphs output clean translations directly. Foreign languages are translated into Simplified Chinese, and Chinese into English.
  - In-memory cache for up to 100 recent translations, with request cancellation and configurable idle timeout.
- **🎨 Floating Bubble & Translation Card**
  - Shows a compact floating bubble by default (auto-hides after 5 seconds of inactivity), or switches to instant popup mode in Settings.
  - Non-activating frameless popup card that never steals focus from your active app. Supports dragging, pinning, retry, and one-click copy of the clean translation. Clicking outside hides the popup when unpinned, and positioning automatically adapts to the current monitor's available geometry.
- **⚙️ System Integration**
  - Lives in the system tray with quick controls to pause/resume capture and open Settings.
  - Single-instance enforcement via `QLocalServer` and optional launch-at-startup on Windows.

---

## 📸 Preview

![Select-to-Translate Demo](assets/demo.gif)

---

## 🛠️ Build & Packaging Guide

### Requirements

- Windows 10 / 11
- Qt 6.5 or later (`Core`, `Widgets`, and `Network` modules)
- CMake 3.19 or later
- A C++17-compatible MSVC or MinGW compiler matching your Qt Kit

### Local Build

Run the following commands in a terminal configured with your Qt Kit's compiler:

```powershell
git clone https://github.com/Lyuih/Qt-Select-Translator.git
cd Qt-Select-Translator

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

If CMake cannot locate Qt, pass `-DCMAKE_PREFIX_PATH="<Qt Kit install directory>"` to the first `cmake` command. The build outputs `translate.exe` (typically in `build/` for single-config generators or `build/Release/` for multi-config generators such as Visual Studio).

### Standalone Packaging

Copy the Release `translate.exe` into an empty folder and run `windeployqt` from the same Qt Kit to collect runtime dependencies:

```powershell
windeployqt --release --no-translations translate.exe
```

If your package uses Schannel for HTTPS requests, make sure `tls/qschannelbackend.dll` is included in the deployment directory.

---

## ⚙️ Configuration

After launching for the first time, right-click the tray icon and select **Settings**. Enter the full Chat Completions endpoint URL.

| Option | Example (DeepSeek) | Example (Local Ollama) |
| :--- | :--- | :--- |
| **API Base URL** | `https://api.deepseek.com/v1/chat/completions` | `http://localhost:11434/v1/chat/completions` |
| **API Key** | `sk-xxxxxxxx` | *(Leave empty)* |
| **Model** | `deepseek-chat` | `qwen2.5:7b` |

Translation and capture settings are stored in `config.ini` next to `translate.exe`. The auto-start option is stored in the current user's Windows Registry.

---

## 📂 Project Structure

```text
├── CMakeLists.txt
├── README.md                     # English documentation
├── README_zh.md                  # Chinese documentation
├── assets/                       # App icons and demo assets
├── main.cpp                      # Entry point & single-instance IPC check
├── core/
│   ├── ConfigManager.{h,cpp}     # INI config persistence & Windows auto-start
│   └── TranslationResult.h       # Structured translation result model
├── network/
│   └── TranslatorService.{h,cpp} # AI SSE streaming, structured parser & cache
├── hook/
│   └── SelectionMonitor.{h,cpp}  # Global mouse hook, filtering & clipboard guard
└── ui/
    ├── TrayController.{h,cpp}    # System tray & global event coordinator
    ├── FloatingButton.{h,cpp}    # Mini floating bubble button
    ├── TranslationPopup.{h,cpp}  # Frameless structured streaming popup card
    ├── SettingsDialog.{h,cpp}    # Settings dialog UI
    └── TestWindow.{h,cpp}        # Internal translation test window
```

---

## ⚠️ Known Limitations

- Selection capture relies on the target application responding to `Ctrl+C` and copying text to the clipboard. Windows that do not support copying text cannot be captured.
- Due to Windows User Interface Privilege Isolation (UIPI), running this app with standard user privileges cannot send `Ctrl+C` to applications running as Administrator.

## 📄 License

This project is licensed under the [Apache License 2.0](LICENSE).
