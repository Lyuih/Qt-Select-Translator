#include "SettingsDialog.h"
#include "../core/ConfigManager.h"
#include "../core/LanguageCatalog.h"

#include <QCompleter>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QPushButton>
#include <QDialogButtonBox>

SettingsDialog::SettingsDialog(QWidget* parent) : QDialog(parent) {
    setWindowTitle("AI 划词翻译 - 设置");
    setMinimumWidth(520);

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

    auto setupLangCombo = [this](const QList<LanguageOption>& options,
                                 const QString& currentCode,
                                 const QString& placeholder,
                                 bool isSource) -> QComboBox* {
        auto* combo = new QComboBox(this);
        combo->setEditable(true);
        combo->setInsertPolicy(QComboBox::NoInsert);
        combo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        for (const auto& lang : options) {
            combo->addItem(lang.displayName, lang.code);
        }
        if (auto* comp = combo->completer()) {
            comp->setCompletionMode(QCompleter::PopupCompletion);
            comp->setFilterMode(Qt::MatchContains);
            comp->setCaseSensitivity(Qt::CaseInsensitive);
        }
        if (auto* le = combo->lineEdit()) {
            le->setPlaceholderText(placeholder);
        }
        const int idx = combo->findData(currentCode, Qt::UserRole, Qt::MatchFixedString);
        if (idx >= 0) {
            combo->setCurrentIndex(idx);
        } else {
            combo->setEditText(LanguageCatalog::displayNameFor(currentCode, isSource));
        }
        return combo;
    };

    auto readComboCode = [](QComboBox* combo, bool isSource) -> QString {
        const QString text = combo->currentText().trimmed();
        const int idx = combo->findText(text, Qt::MatchFixedString);
        if (idx >= 0) {
            return combo->itemData(idx).toString();
        }
        return LanguageCatalog::codeForInput(text, isSource);
    };

    auto setComboCode = [](QComboBox* combo, const QString& code, bool isSource) {
        const int idx = combo->findData(code, Qt::UserRole, Qt::MatchFixedString);
        if (idx >= 0) {
            combo->setCurrentIndex(idx);
        } else {
            combo->setEditText(LanguageCatalog::displayNameFor(code, isSource));
        }
    };

    m_sourceLangCombo = setupLangCombo(
        LanguageCatalog::sourceLanguages(),
        cfg.sourceLanguage,
        QStringLiteral("源语言（自动检测或输入任意语言）"),
        true);

    auto* swapLangBtn = new QPushButton(QStringLiteral("⇄"), this);
    swapLangBtn->setFixedWidth(34);
    swapLangBtn->setToolTip(QStringLiteral("互换源语言与目标语言"));
    connect(swapLangBtn, &QPushButton::clicked, this, [this, readComboCode, setComboCode]() {
        const QString src = readComboCode(m_sourceLangCombo, true);
        const QString dst = readComboCode(m_targetLangCombo, false);
        setComboCode(m_sourceLangCombo, dst, true);
        setComboCode(m_targetLangCombo, src, false);
    });

    m_targetLangCombo = setupLangCombo(
        LanguageCatalog::targetLanguages(),
        cfg.targetLanguage,
        QStringLiteral("目标语言（选择或输入任意语言）"),
        false);

    auto* langPairLayout = new QHBoxLayout();
    langPairLayout->setSpacing(6);
    langPairLayout->addWidget(m_sourceLangCombo, 1);
    langPairLayout->addWidget(swapLangBtn);
    langPairLayout->addWidget(m_targetLangCombo, 1);

    m_styleCombo = new QComboBox(this);
    m_styleCombo->addItem(QStringLiteral("标准 (默认)"), QStringLiteral("standard"));
    m_styleCombo->addItem(QStringLiteral("口语 (日常自然)"), QStringLiteral("spoken"));
    m_styleCombo->addItem(QStringLiteral("书面语 (正式严谨)"), QStringLiteral("written"));
    m_styleCombo->addItem(QStringLiteral("社媒 (X/TikTok/YouTube 母语风)"), QStringLiteral("social"));
    const int styleIdx = m_styleCombo->findData(cfg.translationStyle);
    m_styleCombo->setCurrentIndex(styleIdx >= 0 ? styleIdx : 0);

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
    formLayout->addRow("翻译语言:", langPairLayout);
    formLayout->addRow("语体风格:", m_styleCombo);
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
    auto resolveComboCode = [](QComboBox* combo, bool isSource) -> QString {
        const QString langInput = combo->currentText().trimmed();
        const int matchedIdx = combo->findText(langInput, Qt::MatchFixedString);
        if (matchedIdx >= 0) {
            return combo->itemData(matchedIdx).toString();
        }
        return LanguageCatalog::codeForInput(langInput, isSource);
    };
    cfg.sourceLanguage   = resolveComboCode(m_sourceLangCombo, true);
    cfg.targetLanguage   = resolveComboCode(m_targetLangCombo, false);
    cfg.translationStyle = m_styleCombo->currentData().toString();
    cfg.showBubbleFirst  = m_bubbleFirstCheck->isChecked();
    cfg.processBlacklist.clear();
    for (const QString& item : m_blacklistEdit->text().split(',', Qt::SkipEmptyParts)) {
        QString clean = item.trimmed().toLower();
        if (!clean.isEmpty()) cfg.processBlacklist.append(clean);
    }

    ConfigManager::instance().setConfig(cfg);
    ConfigManager::instance().setAutoStartEnabled(m_autoStartCheck->isChecked());
    accept();
}