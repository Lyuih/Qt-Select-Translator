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
    void syncLanguageMenus();
    QIcon generateAppIcon(bool active);

    QSystemTrayIcon* m_trayIcon = nullptr;
    QMenu* m_menu = nullptr;
    QMenu* m_sourceLangMenu = nullptr;
    QMenu* m_targetLangMenu = nullptr;
    QActionGroup* m_sourceLangGroup = nullptr;
    QActionGroup* m_targetLangGroup = nullptr;
    QAction* m_toggleAction = nullptr;

    TestWindow* m_testWindow = nullptr;
    SelectionMonitor* m_selectionMonitor = nullptr;
    FloatingButton* m_floatingButton = nullptr;
    TranslationPopup* m_popup = nullptr;

    QString m_pendingText;
    QPoint m_pendingPos;
};