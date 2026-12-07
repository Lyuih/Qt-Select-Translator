#pragma once

#include <QObject>
#include <QPoint>
#include <QTimer>
#include <QImage>
#include <QUrl>
#include <QList>

// 用于安全备份用户原有剪贴板内容
struct ClipboardBackup {
    bool valid = false;
    bool hasImage = false;
    bool hasUrls = false;
    bool hasHtml = false;
    bool hasText = false;

    QImage image;
    QList<QUrl> urls;
    QString html;
    QString text;
};

class SelectionMonitor : public QObject {
    Q_OBJECT
public:
    explicit SelectionMonitor(QObject* parent = nullptr);
    ~SelectionMonitor() override;

    bool start();
    void stop();

    void setEnabled(bool enabled);
    bool isEnabled() const { return m_enabled; }

signals:
    // 成功捕获到选中文本时发出（携带文本内容和当前鼠标逻辑坐标）
    void textSelected(const QString& text, const QPoint& cursorPos);
    void globalMousePressed(const QPoint& globalPos);
private slots:
    // 由底层 Hook 异步调用的槽函数
    Q_INVOKABLE void onPotentialSelection();
    void onDelayCopyTimeout();
    void onReadClipboardTimeout();
    Q_INVOKABLE void onGlobalMouseDown();

private:
    bool isForegroundWindowAllowed() const;
    void backupClipboard();
    void restoreClipboard();
    void sendCtrlC();

    bool m_enabled = true;
    bool m_running = false;

    QTimer* m_delayCopyTimer = nullptr;
    QTimer* m_readClipboardTimer = nullptr;

    unsigned long m_seqBeforeCopy = 0;
    ClipboardBackup m_backup;
};