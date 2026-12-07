#pragma once
#include <QObject>
#include <QSystemTrayIcon>
#include <QMenu>
#include <QAction>
#include "TestWindow.h"

class TestWindow;

class TrayController :public QObject{
    Q_OBJECT
public:
    explicit TrayController(QObject* parent = nullptr);
    ~TrayController() override;
    void show();
private slots:
    void onToggleCapture(bool checked);
    void onOpenSettings();
    void onExit();
    void onOpenTestWindow();
private:
    void createTrayIcon();
    QIcon generateAppIcon(bool active);

    QSystemTrayIcon* m_trayIcon = nullptr;
    QMenu* m_menu = nullptr;
    QAction* m_toggleAction = nullptr;
    TestWindow* m_testWindow = nullptr;
};
