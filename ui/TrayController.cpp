#include "TrayController.h"
#include "../core/ConfigManager.h"
#include <QApplication>

#include <QPainter>
#include <QMessageBox>
#include "../hook/SelectionMonitor.h"

#include "TestWindow.h"
#include "FloatingButton.h"
#include "TranslationPopup.h"
#include "SettingsDialog.h"



TrayController::TrayController(QObject* parent) : QObject(parent) {
    createTrayIcon();

    m_floatingButton = new FloatingButton();
    m_popup = new TranslationPopup();

    connect(m_floatingButton, &QPushButton::clicked, this, &TrayController::onBubbleClicked);

    m_selectionMonitor = new SelectionMonitor(this);
    m_selectionMonitor->setEnabled(ConfigManager::instance().config().enableCapture);
    connect(m_selectionMonitor, &SelectionMonitor::textSelected,
            this, &TrayController::onTextSelected);
    connect(m_selectionMonitor, &SelectionMonitor::globalMousePressed,
            this, &TrayController::onGlobalMousePressed);
    m_selectionMonitor->start();
}

TrayController::~TrayController() {
    delete m_floatingButton;
    delete m_popup;
    delete m_testWindow;
}

void TrayController::show()
{
    qDebug()<<"you can see me"<<'\n';
    if(m_trayIcon){
        m_trayIcon->show();
        m_trayIcon->showMessage("AI划词翻译",
                                "程序已经在后台运行，右键托盘图标可进行设置",
                                QSystemTrayIcon::Information,2000);
    }
}

void TrayController::onToggleCapture(bool checked)
{
    if (m_selectionMonitor) {
        m_selectionMonitor->setEnabled(checked);
    }
    AppConfig cfg = ConfigManager::instance().config();
    cfg.enableCapture = checked;
    ConfigManager::instance().setConfig(cfg);

    m_trayIcon->setIcon(generateAppIcon(checked));
    m_trayIcon->setToolTip(checked ? "AI 划词翻译 (监听中)" : "AI 划词翻译 (已暂停)");
}

void TrayController::onOpenSettings() {
    SettingsDialog dlg;
    dlg.exec();
}

void TrayController::onTextSelected(const QString& text, const QPoint& cursorPos) {
    m_pendingText = text;
    m_pendingPos = cursorPos;

    if (ConfigManager::instance().config().showBubbleFirst) {
        m_floatingButton->showNear(cursorPos);
    } else {
        m_floatingButton->hide();
        m_popup->translateAndShow(text, cursorPos);
    }
}

void TrayController::onBubbleClicked() {
    m_floatingButton->hide();
    if (!m_pendingText.isEmpty()) {
        m_popup->translateAndShow(m_pendingText, m_pendingPos);
    }
}

void TrayController::onGlobalMousePressed(const QPoint& globalPos) {
    // 如果点击不在小气泡内，隐藏小气泡
    if (m_floatingButton->isVisible() && !m_floatingButton->geometry().contains(globalPos)) {
        m_floatingButton->hide();
    }
    // 如果弹窗可见且未被固定，且点击不在弹窗内，隐藏弹窗
    if (m_popup->isVisible() && !m_popup->isPinned() && !m_popup->geometry().contains(globalPos)) {
        m_popup->hide();
    }
}

void TrayController::onExit()
{
    m_trayIcon->hide();
    m_floatingButton->hide();
    m_popup->hide();
    QApplication::quit();
}

void TrayController::onOpenTestWindow()
{
    if (!m_testWindow) {
        m_testWindow = new TestWindow();
    }
    m_testWindow->show();
    m_testWindow->raise();
    m_testWindow->activateWindow();
}



void TrayController::createTrayIcon()
{

    bool isActive = ConfigManager::instance().config().enableCapture;
    m_trayIcon = new QSystemTrayIcon(this);
    m_trayIcon->setIcon(generateAppIcon(isActive));
    m_trayIcon->setToolTip(isActive?"AI划词翻译（监听中）":"AI划词翻译（已暂停）");
    m_menu = new QMenu();
    m_toggleAction = new QAction("开启划词监听",m_menu);
    m_toggleAction->setCheckable(true);
    m_toggleAction->setChecked(isActive);

    connect(m_toggleAction,&QAction::triggered,this,&TrayController::onToggleCapture);
    QAction* settingsAction = new QAction("设置",m_menu);
    connect(settingsAction,&QAction::triggered,this,&TrayController::onOpenSettings);

    QAction* exitAction = new QAction("退出",m_menu);
    connect(exitAction,&QAction::triggered,this,&TrayController::onExit);
    m_menu->addAction(m_toggleAction);
    m_menu->addAction(settingsAction);
    QAction* testAction = m_menu->addAction("打开翻译测试窗口");
    connect(testAction, &QAction::triggered, this, &TrayController::onOpenTestWindow);
    m_menu->addSeparator();
    m_menu->addAction(exitAction);
    m_trayIcon->setContextMenu(m_menu);
}

QIcon TrayController::generateAppIcon(bool active)
{
    QPixmap pixmap(64,64);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);

    painter.setPen(Qt::white);
    QFont font = painter.font();
    font.setPixelSize(34);
    font.setBold(true);
    painter.setFont(font);
    painter.drawText(pixmap.rect(), Qt::AlignCenter, "译");

    return QIcon(pixmap);
}

void TrayController::wakeUp() {
    if (m_trayIcon) {
        m_trayIcon->showMessage("AI 划词翻译", "程序已经在后台运行啦，无需重复启动。",
                                QSystemTrayIcon::Information, 2000);
    }
}
