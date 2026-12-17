#include "TrayController.h"
#include "../core/ConfigManager.h"
#include "../core/LanguageCatalog.h"
#include <QApplication>
#include <utility>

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
    connect(m_popup, &TranslationPopup::openSettingsRequested, this, &TrayController::onOpenSettings);
    connect(&ConfigManager::instance(), &ConfigManager::configChanged,
            this, &TrayController::syncLanguageMenus);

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
    delete m_menu;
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
    // 若当前有右键菜单/语言下拉菜单处于展开状态，不误关弹窗
    if (QApplication::activePopupWidget() != nullptr) {
        return;
    }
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
    m_menu->addSeparator();

    // 源语言快捷子菜单
    m_sourceLangMenu = m_menu->addMenu("源语言");
    m_sourceLangGroup = new QActionGroup(m_sourceLangMenu);
    m_sourceLangGroup->setExclusive(true);
    for (const auto& lang : LanguageCatalog::sourceLanguages()) {
        if (!lang.showInQuickMenu) continue;
        QAction* act = m_sourceLangMenu->addAction(lang.displayName);
        act->setCheckable(true);
        act->setData(lang.code);
        m_sourceLangGroup->addAction(act);
        connect(act, &QAction::triggered, this, [code = lang.code]() {
            AppConfig cfg = ConfigManager::instance().config();
            if (cfg.sourceLanguage != code) {
                cfg.sourceLanguage = code;
                ConfigManager::instance().setConfig(cfg);
            }
        });
    }
    m_sourceLangMenu->addSeparator();
    QAction* moreSrcAction = m_sourceLangMenu->addAction("更多语言 / 自定义...");
    connect(moreSrcAction, &QAction::triggered, this, &TrayController::onOpenSettings);

    // 目标语言快捷子菜单
    m_targetLangMenu = m_menu->addMenu("目标语言");
    m_targetLangGroup = new QActionGroup(m_targetLangMenu);
    m_targetLangGroup->setExclusive(true);
    for (const auto& lang : LanguageCatalog::targetLanguages()) {
        if (!lang.showInQuickMenu) continue;
        QAction* act = m_targetLangMenu->addAction(lang.displayName);
        act->setCheckable(true);
        act->setData(lang.code);
        m_targetLangGroup->addAction(act);
        connect(act, &QAction::triggered, this, [code = lang.code]() {
            AppConfig cfg = ConfigManager::instance().config();
            if (cfg.targetLanguage != code) {
                cfg.targetLanguage = code;
                ConfigManager::instance().setConfig(cfg);
            }
        });
    }
    m_targetLangMenu->addSeparator();
    QAction* moreDstAction = m_targetLangMenu->addAction("更多语言 / 自定义...");
    connect(moreDstAction, &QAction::triggered, this, &TrayController::onOpenSettings);

    QAction* swapLangAction = m_menu->addAction("互换源/目标语言");
    connect(swapLangAction, &QAction::triggered, this, []() {
        AppConfig cfg = ConfigManager::instance().config();
        std::swap(cfg.sourceLanguage, cfg.targetLanguage);
        ConfigManager::instance().setConfig(cfg);
    });
    syncLanguageMenus();

    m_menu->addSeparator();
    m_menu->addAction(settingsAction);
    // QAction* testAction = m_menu->addAction("打开翻译测试窗口");
    // connect(testAction, &QAction::triggered, this, &TrayController::onOpenTestWindow);
    m_menu->addSeparator();
    m_menu->addAction(exitAction);
    m_trayIcon->setContextMenu(m_menu);
}

QIcon TrayController::generateAppIcon(bool active)
{
    Q_UNUSED(active);
    return QIcon(QStringLiteral(":/assets/aitranslator.ico"));
}

void TrayController::syncLanguageMenus()
{
    const AppConfig& cfg = ConfigManager::instance().config();
    auto syncOne = [](QMenu* menu, QActionGroup* group, const QString& prefix, const QString& currentCode, bool isSource) {
        if (!menu || !group) return;
        for (QAction* act : group->actions()) {
            const bool isCurrent = act->data().toString().compare(currentCode, Qt::CaseInsensitive) == 0;
            act->setChecked(isCurrent);
        }
        menu->setTitle(QStringLiteral("%1 (%2)").arg(prefix, LanguageCatalog::shortNameFor(currentCode, isSource)));
    };

    syncOne(m_sourceLangMenu, m_sourceLangGroup, QStringLiteral("源语言"), cfg.sourceLanguage, true);
    syncOne(m_targetLangMenu, m_targetLangGroup, QStringLiteral("目标语言"), cfg.targetLanguage, false);
}

void TrayController::wakeUp() {
    if (m_trayIcon) {
        m_trayIcon->showMessage("AI 划词翻译", "程序已经在后台运行啦，无需重复启动。",
                                QSystemTrayIcon::Information, 2000);
    }
}
