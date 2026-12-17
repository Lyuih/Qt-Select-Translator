#pragma once

#include <QObject>
#include <QSystemTrayIcon>
#include <QMenu>
#include <QAction>
#include <QActionGroup>
#include <QPoint>

class TestWindow;
class SelectionMonitor;
class FloatingButton;
class TranslationPopup;

class TrayController : public QObject {
    Q_OBJECT
public:
    explicit TrayController(QObject* parent = nullptr);
    ~TrayController() override;

    void show();

public slots:
    void wakeUp();

private slots:
    void onToggleCapture(bool checked);
    void onOpenSettings();
    void onOpenTestWindow();
    void onTextSelected(const QString& text, const QPoint& cursorPos);
    void onBubbleClicked();
    void onGlobalMousePressed(const QPoint& globalPos);
    void onExit();



private:
    void createTrayIcon();
    void syncStyleMenu();
    QIcon generateAppIcon(bool active);

    QSystemTrayIcon* m_trayIcon = nullptr;
    QMenu* m_menu = nullptr;
    QMenu* m_styleMenu = nullptr;
    QActionGroup* m_styleGroup = nullptr;
    QAction* m_toggleAction = nullptr;

    TestWindow* m_testWindow = nullptr;
    SelectionMonitor* m_selectionMonitor = nullptr;
    FloatingButton* m_floatingButton = nullptr;
    TranslationPopup* m_popup = nullptr;

    QString m_pendingText;
    QPoint m_pendingPos;
};