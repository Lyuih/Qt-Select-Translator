#include "TestWindow.h"
#include "../network/TranslatorService.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QTextCursor>

TestWindow::TestWindow(QWidget* parent) : QWidget(parent) {
    setWindowTitle("AI 翻译测试窗口 (Phase 2)");
    resize(520, 420);

    m_translator = new TranslatorService(this);

    auto* mainLayout = new QVBoxLayout(this);

    m_inputEdit = new QPlainTextEdit(this);
    m_inputEdit->setPlaceholderText("在此输入要翻译的单词或句子...\n例如：Serendipity 或 Qt is a cross-platform framework.");
    m_inputEdit->setMaximumHeight(120);

    auto* btnLayout = new QHBoxLayout();
    m_translateBtn = new QPushButton("翻译", this);
    m_cancelBtn = new QPushButton("取消", this);
    m_cancelBtn->setEnabled(false);
    m_statusLabel = new QLabel("就绪", this);

    btnLayout->addWidget(m_translateBtn);
    btnLayout->addWidget(m_cancelBtn);
    btnLayout->addStretch();
    btnLayout->addWidget(m_statusLabel);

    m_outputEdit = new QTextEdit(this);
    m_outputEdit->setReadOnly(true);
    m_outputEdit->setPlaceholderText("流式译文将实时显示在这里...");

    mainLayout->addWidget(new QLabel("原文：", this));
    mainLayout->addWidget(m_inputEdit);
    mainLayout->addLayout(btnLayout);
    mainLayout->addWidget(new QLabel("译文：", this));
    mainLayout->addWidget(m_outputEdit);

    connect(m_translateBtn, &QPushButton::clicked, this, &TestWindow::onTranslateClicked);
    connect(m_cancelBtn, &QPushButton::clicked, this, &TestWindow::onCancelClicked);

    // 绑定翻译服务信号
    connect(m_translator, &TranslatorService::translationStarted, this, [this]() {
        m_outputEdit->clear();
        m_cancelBtn->setEnabled(true);
        m_statusLabel->setText("正在流式接收...");
        m_timer.restart();
    });

    connect(m_translator, &TranslatorService::translationDelta, this, [this](const QString& delta) {
        // 将光标移到末尾追加流式文本
        QTextCursor cursor = m_outputEdit->textCursor();
        cursor.movePosition(QTextCursor::End);
        cursor.insertText(delta);
        m_outputEdit->setTextCursor(cursor);
    });

    connect(m_translator, &TranslatorService::translationFinished, this, [this](const TranslationResult&) {
        m_cancelBtn->setEnabled(false);
        double secs = m_timer.elapsed() / 1000.0;
        m_statusLabel->setText(QString("完成 (耗时 %1s)").arg(secs, 0, 'f', 2));
    });

    connect(m_translator, &TranslatorService::translationError, this, [this](const QString& err) {
        m_cancelBtn->setEnabled(false);
        m_statusLabel->setText("出错");
        m_outputEdit->setPlainText("[错误] " + err);
    });
}

void TestWindow::onTranslateClicked() {
    m_translator->translate(m_inputEdit->toPlainText());
}

void TestWindow::onCancelClicked() {
    m_translator->cancel();
    m_cancelBtn->setEnabled(false);
    m_statusLabel->setText("已手动取消");
}

void TestWindow::translateExternalText(const QString& text) {
    m_inputEdit->setPlainText(text);
    onTranslateClicked();
}