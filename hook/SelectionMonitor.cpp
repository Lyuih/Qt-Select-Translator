#include "SelectionMonitor.h"
#include <QApplication>
#include <QClipboard>
#include <QMimeData>
#include <QCursor>
#include <QMetaObject>
#include <QDebug>
#include <QtMath>
#include <QFileInfo>
#include "../core/ConfigManager.h"

#ifdef Q_OS_WIN
#include <windows.h>

namespace {
SelectionMonitor* g_monitorInstance = nullptr;
HHOOK g_mouseHook = nullptr;

bool g_isLeftDown = false;
POINT g_downPos{0, 0};
DWORD g_lastClickTick = 0;
POINT g_lastClickPos{0, 0};

// 全局低级鼠标钩子回调（必须极快返回，严禁在此做耗时操作！）
LRESULT CALLBACK LowLevelMouseProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode == HC_ACTION && g_monitorInstance && g_monitorInstance->isEnabled()) {
        const auto* mouseInfo = reinterpret_cast<MSLLHOOKSTRUCT*>(lParam);

        // 忽略由其他程序模拟注入的鼠标事件
        if ((mouseInfo->flags & LLMHF_INJECTED) == 0) {
            if (wParam == WM_LBUTTONDOWN || wParam == WM_RBUTTONDOWN) {
                QMetaObject::invokeMethod(g_monitorInstance,
                                          "onGlobalMouseDown",
                                          Qt::QueuedConnection);
            }
            if (wParam == WM_LBUTTONDOWN) {
                g_isLeftDown = true;
                g_downPos = mouseInfo->pt;
            } else if (wParam == WM_LBUTTONUP && g_isLeftDown) {
                g_isLeftDown = false;

                const LONG dx = qAbs(mouseInfo->pt.x - g_downPos.x);
                const LONG dy = qAbs(mouseInfo->pt.y - g_downPos.y);
                const int dragThreshold = qMax(8, GetSystemMetrics(SM_CXDRAG) * 2);

                const DWORD now = GetTickCount();
                bool triggered = false;

                if (dx > dragThreshold || dy > dragThreshold) {
                    // 1. 判定为拖拽划词
                    triggered = true;
                    g_lastClickTick = 0;
                } else {
                    // 2. 判定是否为双击/三击选词
                    const DWORD dblTime = GetDoubleClickTime();
                    const int dblDx = GetSystemMetrics(SM_CXDOUBLECLK);
                    const int dblDy = GetSystemMetrics(SM_CYDOUBLECLK);

                    if (g_lastClickTick != 0 &&
                        (now - g_lastClickTick) <= dblTime &&
                        qAbs(mouseInfo->pt.x - g_lastClickPos.x) <= dblDx &&
                        qAbs(mouseInfo->pt.y - g_lastClickPos.y) <= dblDy) {
                        triggered = true;
                    }
                    g_lastClickTick = now;
                    g_lastClickPos = mouseInfo->pt;
                }

                if (triggered) {
                    // 异步投递给 Qt 主线程，立即放行系统鼠标消息
                    QMetaObject::invokeMethod(g_monitorInstance,
                                              "onPotentialSelection",
                                              Qt::QueuedConnection);
                }
            }
        }
    }
    return CallNextHookEx(g_mouseHook, nCode, wParam, lParam);
}
}
#endif

SelectionMonitor::SelectionMonitor(QObject* parent) : QObject(parent) {
    m_delayCopyTimer = new QTimer(this);
    m_delayCopyTimer->setSingleShot(true);
    connect(m_delayCopyTimer, &QTimer::timeout, this, &SelectionMonitor::onDelayCopyTimeout);

    m_readClipboardTimer = new QTimer(this);
    m_readClipboardTimer->setSingleShot(true);
    connect(m_readClipboardTimer, &QTimer::timeout, this, &SelectionMonitor::onReadClipboardTimeout);
}

SelectionMonitor::~SelectionMonitor() {
    stop();
}

bool SelectionMonitor::start() {
#ifdef Q_OS_WIN
    if (m_running) return true;

    g_monitorInstance = this;
    g_mouseHook = SetWindowsHookExW(WH_MOUSE_LL, LowLevelMouseProc, GetModuleHandleW(nullptr), 0);
    if (!g_mouseHook) {
        qWarning() << "[Hook] Failed to install WH_MOUSE_LL, error:" << GetLastError();
        g_monitorInstance = nullptr;
        return false;
    }
    m_running = true;
    qDebug() << "[Hook] Global mouse hook started.";
    return true;
#else
    qWarning() << "[Hook] SelectionMonitor currently only supports Windows.";
    return false;
#endif
}

void SelectionMonitor::stop() {
    m_delayCopyTimer->stop();
    m_readClipboardTimer->stop();

#ifdef Q_OS_WIN
    if (g_mouseHook) {
        UnhookWindowsHookEx(g_mouseHook);
        g_mouseHook = nullptr;
    }
    if (g_monitorInstance == this) {
        g_monitorInstance = nullptr;
    }
#endif
    m_running = false;
}

void SelectionMonitor::setEnabled(bool enabled) {
    m_enabled = enabled;
    if (!enabled) {
        m_delayCopyTimer->stop();
        m_readClipboardTimer->stop();
    }
}

void SelectionMonitor::onPotentialSelection() {
    if (!m_enabled) return;

#ifdef Q_OS_WIN
    // 如果用户正按着 Ctrl 或 Alt（如 Ctrl+左键打开网页链接），不是划词动作，直接跳过
    if ((GetAsyncKeyState(VK_CONTROL) & 0x8000) || (GetAsyncKeyState(VK_MENU) & 0x8000)) {
        return;
    }
#endif

    if (!isForegroundWindowAllowed()) {
        return;
    }

    // 取消上一次尚未完成的取词流程（例如三击选整段时，防抖合并为最后一次）
    m_readClipboardTimer->stop();
    // 延迟 45ms 等待目标窗口彻底完成鼠标抬起后的选区提交
    m_delayCopyTimer->start(45);
}

bool SelectionMonitor::isForegroundWindowAllowed() const {
#ifdef Q_OS_WIN
    HWND fgWnd = GetForegroundWindow();
    if (!fgWnd) return false;

    // 1. 排除本软件自身进程窗口（防止在翻译窗口内划词引发循环触发）
    DWORD fgPid = 0;
    GetWindowThreadProcessId(fgWnd, &fgPid);
    if (fgPid == GetCurrentProcessId()) {
        return false;
    }

    // 2. 排除 Windows 桌面与任务栏（防止在桌面拖拽框选文件时触发复制）
    WCHAR className[256] = {};
    if (GetClassNameW(fgWnd, className, 256) > 0) {
        QString cls = QString::fromWCharArray(className);
        if (cls == "Progman" || cls == "WorkerW" ||
            cls == "Shell_TrayWnd" || cls == "Shell_SecondaryTrayWnd") {
            return false;
        }
    }

    // 3. 排除黑名单进程（如游戏、绘图软件）
    HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, fgPid);
    if (hProc) {
        WCHAR exePath[MAX_PATH] = {};
        DWORD size = MAX_PATH;
        if (QueryFullProcessImageNameW(hProc, 0, exePath, &size)) {
            const QString procName = QFileInfo(QString::fromWCharArray(exePath)).fileName().toLower();
            const QStringList& blacklist = ConfigManager::instance().config().processBlacklist;
            if (blacklist.contains(procName)) {
                CloseHandle(hProc);
                return false;
            }
        }
        CloseHandle(hProc);
    }
#endif
    return true;
}

void SelectionMonitor::onDelayCopyTimeout() {
    if (!m_enabled) return;

    // 备份原剪贴板
    backupClipboard();

#ifdef Q_OS_WIN
    m_seqBeforeCopy = GetClipboardSequenceNumber();
#endif

    // 模拟按下 Ctrl+C
    sendCtrlC();

    // 等待目标软件写入剪贴板（80ms 对绝大多数软件和浏览器足够）
    m_readClipboardTimer->start(80);
}

void SelectionMonitor::onReadClipboardTimeout() {
    if (!m_enabled) return;

#ifdef Q_OS_WIN
    const DWORD seqAfter = GetClipboardSequenceNumber();
    if (seqAfter == m_seqBeforeCopy) {
        // 剪贴板序列号未变化：说明鼠标拖拽并没有选中任何可复制内容（如拖动滚动条/窗口）
        m_backup.valid = false;
        return;
    }
#endif

    QClipboard* clipboard = QApplication::clipboard();
    const QString copiedText = clipboard->text();

    // 无论取到的文本是否为空，只要剪贴板被改写了，就立即恢复用户原来的剪贴板
    restoreClipboard();

    const QString trimmed = copiedText.trimmed();
    if (!trimmed.isEmpty()) {
        qDebug() << "[Hook] Captured text:" << trimmed.left(60);
        // 使用 QCursor::pos() 获取 Qt 逻辑坐标，天然适配多屏 DPI 缩放
        emit textSelected(trimmed, QCursor::pos());
    }
}

void SelectionMonitor::sendCtrlC() {
#ifdef Q_OS_WIN
    // 若用户此时还按着 Shift（例如 Shift+点击扩展选区），先临时松开 Shift 避免变成 Ctrl+Shift+C
    const bool shiftHeld = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;

    INPUT inputs[6] = {};
    int idx = 0;

    if (shiftHeld) {
        inputs[idx].type = INPUT_KEYBOARD;
        inputs[idx].ki.wVk = VK_SHIFT;
        inputs[idx].ki.dwFlags = KEYEVENTF_KEYUP;
        idx++;
    }

    inputs[idx].type = INPUT_KEYBOARD;
    inputs[idx].ki.wVk = VK_CONTROL;
    idx++;

    inputs[idx].type = INPUT_KEYBOARD;
    inputs[idx].ki.wVk = 'C';
    idx++;

    inputs[idx].type = INPUT_KEYBOARD;
    inputs[idx].ki.wVk = 'C';
    inputs[idx].ki.dwFlags = KEYEVENTF_KEYUP;
    idx++;

    inputs[idx].type = INPUT_KEYBOARD;
    inputs[idx].ki.wVk = VK_CONTROL;
    inputs[idx].ki.dwFlags = KEYEVENTF_KEYUP;
    idx++;

    SendInput(idx, inputs, sizeof(INPUT));
#endif
}

void SelectionMonitor::backupClipboard() {
    m_backup = ClipboardBackup{};
    QClipboard* clipboard = QApplication::clipboard();
    const QMimeData* mime = clipboard->mimeData();
    if (!mime) return;

    m_backup.valid = true;
    if (mime->hasImage()) {
        m_backup.hasImage = true;
        m_backup.image = clipboard->image();
    } else if (mime->hasUrls()) {
        m_backup.hasUrls = true;
        m_backup.urls = mime->urls();
    } else {
        if (mime->hasHtml()) {
            m_backup.hasHtml = true;
            m_backup.html = mime->html();
        }
        if (mime->hasText()) {
            m_backup.hasText = true;
            m_backup.text = mime->text();
        }
    }
}

void SelectionMonitor::restoreClipboard() {
    if (!m_backup.valid) return;

    QClipboard* clipboard = QApplication::clipboard();
    auto* restored = new QMimeData();

    if (m_backup.hasImage && !m_backup.image.isNull()) {
        restored->setImageData(m_backup.image);
    } else if (m_backup.hasUrls) {
        restored->setUrls(m_backup.urls);
    } else {
        if (m_backup.hasHtml) {
            restored->setHtml(m_backup.html);
        }
        if (m_backup.hasText) {
            restored->setText(m_backup.text);
        }
    }

    // setMimeData 会接管 restored 的内存所有权
    clipboard->setMimeData(restored);
    m_backup = ClipboardBackup{};
}

void SelectionMonitor::onGlobalMouseDown() {
    emit globalMousePressed(QCursor::pos());
}