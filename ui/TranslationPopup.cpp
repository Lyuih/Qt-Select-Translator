#include "TranslationPopup.h"
#include "../network/TranslatorService.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGraphicsDropShadowEffect>
#include <QGuiApplication>
#include <QApplication>
#include <QClipboard>
#include <QScreen>
#include <QMouseEvent>
#include <QKeyEvent>
#include <QTextCursor>
#include <QTimer>

TranslationPopup::TranslationPopup(QWidget* parent) : QWidget(parent) {
    setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool);
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_ShowWithoutActivating);

    m_translator = new TranslatorService(this);
    setupUi();

    connect(m_translator, &TranslatorService::translationStarted, this, [this]() {
        m_fullResultText.clear();
        m_resultEdit->clear();
        m_statusLabel->setText("正在翻译...");
        m_copyBtn->setEnabled(false);
    });

    connect(m_translator, &TranslatorService::translationDelta, this, [this](const QString& delta) {
        m_fullResultText.append(delta);
        QTextCursor cursor = m_resultEdit->textCursor();
        cursor.movePosition(QTextCursor::End);
        cursor.insertText(delta);
        m_resultEdit->setTextCursor(cursor);
    });

    connect(m_translator, &TranslatorService::translationFinished, this, [this](const QString& fullText) {
        m_fullResultText = fullText;
        m_statusLabel->setText("完成");
        m_copyBtn->setEnabled(!fullText.trimmed().isEmpty());
    });

    connect(m_translator, &TranslatorService::translationError, this, [this](const QString& err) {
        m_statusLabel->setText("出错");
        m_resultEdit->setPlainText("⚠ " + err);
        m_copyBtn->setEnabled(false);
    });
}

void TranslationPopup::setupUi() {
    // 预留 10px 透明边距用于绘制柔和阴影
    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(10, 10, 10, 10);

    m_card = new QWidget(this);
    m_card->setObjectName("PopupCard");
    m_card->setFixedWidth(380);
    m_card->setMinimumHeight(200);
    m_card->setMaximumHeight(420);

    auto* shadow = new QGraphicsDropShadowEffect(m_card);
    shadow->setBlurRadius(18);
    shadow->setOffset(0, 4);
    shadow->setColor(QColor(0, 0, 0, 55));
    m_card->setGraphicsEffect(shadow);

    auto* cardLayout = new QVBoxLayout(m_card);
    cardLayout->setContentsMargins(14, 10, 14, 10);
    cardLayout->setSpacing(8);

    // 1. 顶部栏（可拖拽）
    auto* headerLayout = new QHBoxLayout();
    headerLayout->setSpacing(6);
    m_titleLabel = new QLabel("AI 划词翻译", m_card);
    m_titleLabel->setStyleSheet("font-weight: bold; color: #1677FF; font-size: 13px;");

    m_pinBtn = new QPushButton("固定", m_card);
    m_pinBtn->setCheckable(true);
    m_pinBtn->setFixedHeight(24);
    m_pinBtn->setCursor(Qt::PointingHandCursor);

    m_closeBtn = new QPushButton("✕", m_card);
    m_closeBtn->setFixedSize(24, 24);
    m_closeBtn->setCursor(Qt::PointingHandCursor);

    headerLayout->addWidget(m_titleLabel);
    headerLayout->addStretch();
    headerLayout->addWidget(m_pinBtn);
    headerLayout->addWidget(m_closeBtn);

    // 2. 原文预览（单行省略，避免超长文本撑爆弹窗）
    m_sourceLabel = new QLabel(m_card);
    m_sourceLabel->setStyleSheet("color: #666666; font-size: 12px; background: #F5F7FA; padding: 5px 8px; border-radius: 6px;");
    m_sourceLabel->setMaximumHeight(32);

    // 3. 译文展示区
    m_resultEdit = new QTextEdit(m_card);
    m_resultEdit->setReadOnly(true);
    m_resultEdit->setFrameShape(QFrame::NoFrame);
    m_resultEdit->setStyleSheet("QTextEdit { background: transparent; color: #1F2329; font-size: 14px; line-height: 1.5; }");

    // 4. 底部操作栏
    auto* footerLayout = new QHBoxLayout();
    m_statusLabel = new QLabel("就绪", m_card);
    m_statusLabel->setStyleSheet("color: #8C8C8C; font-size: 12px;");

    m_retryBtn = new QPushButton("重试", m_card);
    m_copyBtn = new QPushButton("复制译文", m_card);
    m_retryBtn->setCursor(Qt::PointingHandCursor);
    m_copyBtn->setCursor(Qt::PointingHandCursor);
    m_copyBtn->setEnabled(false);

    footerLayout->addWidget(m_statusLabel);
    footerLayout->addStretch();
    footerLayout->addWidget(m_retryBtn);
    footerLayout->addWidget(m_copyBtn);

    cardLayout->addLayout(headerLayout);
    cardLayout->addWidget(m_sourceLabel);
    cardLayout->addWidget(m_resultEdit, 1);
    cardLayout->addLayout(footerLayout);

    rootLayout->addWidget(m_card);

    m_card->setStyleSheet(R"(
        QWidget#PopupCard {
            background-color: #FFFFFF;
            border: 1px solid #E5E7EB;
            border-radius: 10px;
        }
        QPushButton {
            background-color: #F3F4F6;
            color: #374151;
            border: none;
            border-radius: 5px;
            padding: 3px 10px;
            font-size: 12px;
        }
        QPushButton:hover {
            background-color: #E5E7EB;
        }
        QPushButton:checked {
            background-color: #E6F4FF;
            color: #1677FF;
            font-weight: bold;
        }
        QPushButton:disabled {
            color: #B0B5BD;
        }
    )");

    connect(m_pinBtn, &QPushButton::toggled, this, &TranslationPopup::onPinToggled);
    connect(m_closeBtn, &QPushButton::clicked, this, &QWidget::hide);
    connect(m_retryBtn, &QPushButton::clicked, this, &TranslationPopup::onRetryClicked);
    connect(m_copyBtn, &QPushButton::clicked, this, &TranslationPopup::onCopyClicked);

    adjustSize();
}

void TranslationPopup::translateAndShow(const QString& text, const QPoint& anchorPos) {
    m_currentSourceText = text;

    // 原文超出长度时截断展示，完整文本传给 AI
    QString singleLine = text;
    singleLine.replace('\n', ' ').replace('\r', ' ');
    if (singleLine.length() > 45) {
        singleLine = singleLine.left(45) + "...";
    }
    m_sourceLabel->setText("原文: " + singleLine);

    if (!m_isPinned || !isVisible()) {
        positionNear(anchorPos);
    }
    show();
    raise();

    m_translator->translate(text);
}

void TranslationPopup::positionNear(const QPoint& anchorPos) {
    QScreen* screen = QGuiApplication::screenAt(anchorPos);
    if (!screen) screen = QGuiApplication::primaryScreen();
    const QRect avail = screen->availableGeometry();

    const int w = width();
    const int h = height();

    int x = qBound(avail.left() + 4, anchorPos.x() - 20, avail.right() - w - 4);
    int y = anchorPos.y() + 14;

    // 若下方放不下，自动翻折到鼠标上方
    if (y + h > avail.bottom() - 4) {
        y = qMax(avail.top() + 4, anchorPos.y() - h - 14);
    }
    move(x, y);
}

void TranslationPopup::onCopyClicked() {
    if (m_fullResultText.isEmpty()) return;
    QApplication::clipboard()->setText(m_fullResultText);
    m_copyBtn->setText("已复制 ✓");
    QTimer::singleShot(1500, this, [this]() {
        if (m_copyBtn) m_copyBtn->setText("复制译文");
    });
}

void TranslationPopup::onRetryClicked() {
    if (!m_currentSourceText.isEmpty()) {
        m_translator->translate(m_currentSourceText, true);
    }
}

void TranslationPopup::onPinToggled(bool checked) {
    m_isPinned = checked;
    m_pinBtn->setText(checked ? "已固定" : "固定");
}

void TranslationPopup::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        m_isDragging = true;
        m_dragOffset = event->globalPosition().toPoint() - frameGeometry().topLeft();
        event->accept();
    }
}

void TranslationPopup::mouseMoveEvent(QMouseEvent* event) {
    if (m_isDragging && (event->buttons() & Qt::LeftButton)) {
        move(event->globalPosition().toPoint() - m_dragOffset);
        event->accept();
    }
}

void TranslationPopup::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        m_isDragging = false;
    }
}

void TranslationPopup::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Escape) {
        hide();
        return;
    }
    QWidget::keyPressEvent(event);
}

void TranslationPopup::hideEvent(QHideEvent* event) {
    // 弹窗关闭时顺便取消未完成的网络请求，节省 Token
    m_translator->cancel();
    QWidget::hideEvent(event);
}