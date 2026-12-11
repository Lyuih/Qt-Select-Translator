#include "SettingsDialog.h"
#include "../core/ConfigManager.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QPushButton>
#include <QDialogButtonBox>

SettingsDialog::SettingsDialog(QWidget* parent) : QDialog(parent) {
    setWindowTitle("AI 划词翻译 - 设置");
    setMinimumWidth(440);

    const AppConfig& cfg = ConfigManager::instance().config();

    auto* mainLayout = new QVBoxLayout(this);
    auto* formLayout = new QFormLayout();
    formLayout->setSpacing(10);

    m_apiUrlEdit = new QLineEdit(cfg.apiBaseUrl, this);
    m_apiUrlEdit->setPlaceholderText("例如: https://api.deepseek.com/v1/chat/completions");

    // 密钥输入框 + 显示/隐藏切换按钮
    auto* keyLayout = new QHBoxLayout();
    m_apiKeyEdit = new QLineEdit(cfg.apiKey, this);
    m_apiKeyEdit->setEchoMode(QLineEdit::Password);
    auto* toggleKeyBtn = new QPushButton("显示", this);
    toggleKeyBtn->setCheckable(true);
    toggleKeyBtn->setFixedWidth(54);
    connect(toggleKeyBtn, &QPushButton::toggled, this, [this, toggleKeyBtn](bool checked) {
        m_apiKeyEdit->setEchoMode(checked ? QLineEdit::Normal : QLineEdit::Password);
        toggleKeyBtn->setText(checked ? "隐藏" : "显示");
    });
    keyLayout->addWidget(m_apiKeyEdit);
    keyLayout->addWidget(toggleKeyBtn);

    m_modelEdit = new QLineEdit(cfg.model, this);
    m_modelEdit->setPlaceholderText("例如: deepseek-chat / gpt-4o-mini");

    m_timeoutSpin = new QSpinBox(this);
    m_timeoutSpin->setRange(3, 120);
    m_timeoutSpin->setSuffix(" 秒");
    m_timeoutSpin->setValue(cfg.timeoutMs / 1000);

    m_bubbleFirstCheck = new QCheckBox("划词后先显示“译”字小气泡（取消勾选则直接弹窗翻译）", this);
    m_bubbleFirstCheck->setChecked(cfg.showBubbleFirst);

    m_blacklistEdit = new QLineEdit(cfg.processBlacklist.join(", "), this);
    m_blacklistEdit->setPlaceholderText("进程名用英文逗号分隔，如: photoshop.exe, cs2.exe");

    m_autoStartCheck = new QCheckBox("开机自动启动", this);
    m_autoStartCheck->setChecked(ConfigManager::instance().isAutoStartEnabled());

    formLayout->addRow("API 接口地址:", m_apiUrlEdit);
    formLayout->addRow("API Key:", keyLayout);
    formLayout->addRow("模型名称:", m_modelEdit);
    formLayout->addRow("请求超时:", m_timeoutSpin);
    formLayout->addRow("触发方式:", m_bubbleFirstCheck);
    formLayout->addRow("忽略进程:", m_blacklistEdit);
    formLayout->addRow("系统集成:", m_autoStartCheck);

    auto* btnBox = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, this);
    btnBox->button(QDialogButtonBox::Save)->setText("保存");
    btnBox->button(QDialogButtonBox::Cancel)->setText("取消");
    connect(btnBox, &QDialogButtonBox::accepted, this, &SettingsDialog::onSaveClicked);
    connect(btnBox, &QDialogButtonBox::rejected, this, &QDialog::reject);

    mainLayout->addLayout(formLayout);
    mainLayout->addSpacing(8);
    mainLayout->addWidget(btnBox);
}

void SettingsDialog::onSaveClicked() {
    AppConfig cfg = ConfigManager::instance().config();
    cfg.apiBaseUrl      = m_apiUrlEdit->text().trimmed();
    cfg.apiKey          = m_apiKeyEdit->text().trimmed();
    cfg.model           = m_modelEdit->text().trimmed();
    cfg.timeoutMs       = m_timeoutSpin->value() * 1000;
    cfg.showBubbleFirst = m_bubbleFirstCheck->isChecked();
    cfg.processBlacklist.clear();
    for (const QString& item : m_blacklistEdit->text().split(',', Qt::SkipEmptyParts)) {
        QString clean = item.trimmed().toLower();
        if (!clean.isEmpty()) cfg.processBlacklist.append(clean);
    }

    ConfigManager::instance().setConfig(cfg);
    ConfigManager::instance().setAutoStartEnabled(m_autoStartCheck->isChecked());
    accept();
}