#include "TranslationPopup.h"
#include "../core/ConfigManager.h"
#include "../core/LanguageCatalog.h"
#include "../network/TranslatorService.h"

#include <QActionGroup>
#include <QApplication>
#include <QClipboard>
#include <QFrame>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScreen>
#include <QScrollBar>
#include <QTextBlockFormat>
#include <QTextCursor>
#include <QTimer>
#include <QWheelEvent>
#include <QtMath>

namespace {

// 仅在自身内容超出高度需要滚动时消费滚轮事件，短内容/词典模式下透传给外层 QScrollArea
class PassiveTextEdit : public QTextEdit {
public:
    explicit PassiveTextEdit(QWidget* parent = nullptr) : QTextEdit(parent) {}

protected:
    void wheelEvent(QWheelEvent* event) override {
        if (verticalScrollBar() && verticalScrollBar()->maximum() > 0) {
            QTextEdit::wheelEvent(event);
        } else {
            event->ignore();
        }
    }
};

void applyTranslationBlockFormat(QTextEdit* edit) {
    QTextCursor cursor(edit->document());
    cursor.select(QTextCursor::Document);
    QTextBlockFormat fmt;
    fmt.setLineHeight(155, QTextBlockFormat::ProportionalHeight);
    cursor.mergeBlockFormat(fmt);
}

QFrame* createDivider(QWidget* parent) {
    auto* line = new QFrame(parent);
    line->setFrameShape(QFrame::HLine);
    line->setFixedHeight(1);
    line->setStyleSheet(QStringLiteral("background-color: #EEF0F4; border: none;"));
    return line;
}

} // namespace

TranslationPopup::TranslationPopup(QWidget* parent) : QWidget(parent) {
    setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool);
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_ShowWithoutActivating);

    m_translator = new TranslatorService(this);
    setupUi();

    connect(m_translator, &TranslatorService::translationStarted, this, [this]() {
        resetContentForLoading();
        setStatus(StatusState::Loading, QStringLiteral("正在翻译..."));
    });

    connect(m_translator, &TranslatorService::translationUpdated, this, [this](const TranslationResult& result) {
        m_currentResult = result;
        renderResult(result);
    });

    connect(m_translator, &TranslatorService::translationFinished, this, [this](const TranslationResult& result) {
        m_currentResult = result;
        renderResult(result);
        setStatus(StatusState::Done, result.fromCache ? QStringLiteral("已缓存") : QStringLiteral("已完成"));
        m_copyBtn->setEnabled(!result.primaryText().isEmpty());
    });

    connect(m_translator, &TranslatorService::translationError, this, [this](const QString& err) {
        m_loadingLabel->hide();
        m_translationEdit->hide();
        m_phoneticLabel->hide();
        m_defsContainer->hide();
        m_exampleCard->hide();

        m_errorBanner->setText(QStringLiteral("⚠ ") + err);
        m_errorBanner->show();
        setStatus(StatusState::Error, QStringLiteral("出错"));
        m_copyBtn->setEnabled(false);
        updatePopupHeight();
    });
}

void TranslationPopup::setupUi() {
    // 预留 12px 透明边距用于绘制柔和阴影
    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(12, 12, 12, 12);

    m_card = new QWidget(this);
    m_card->setObjectName(QStringLiteral("PopupCard"));
    m_card->setFixedWidth(440);

    auto* cardLayout = new QVBoxLayout(m_card);
    cardLayout->setContentsMargins(0, 0, 0, 0);
    cardLayout->setSpacing(0);

    // 1. 顶部栏（源语言 ⇄ 目标语言 + 固定/关闭，空白处可拖拽）
    auto* headerWidget = new QWidget(m_card);
    headerWidget->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    auto* headerLayout = new QHBoxLayout(headerWidget);
    headerLayout->setContentsMargins(14, 10, 12, 10);
    headerLayout->setSpacing(6);

    m_sourceLangBtn = new QPushButton(headerWidget);
    m_sourceLangBtn->setObjectName(QStringLiteral("LangPillBtn"));
    m_sourceLangBtn->setCursor(Qt::PointingHandCursor);
    m_sourceLangBtn->setToolTip(QStringLiteral("点击选择源语言"));

    m_swapLangBtn = new QPushButton(QStringLiteral("⇄"), headerWidget);
    m_swapLangBtn->setObjectName(QStringLiteral("SwapLangBtn"));
    m_swapLangBtn->setFixedSize(24, 24);
    m_swapLangBtn->setCursor(Qt::PointingHandCursor);
    m_swapLangBtn->setToolTip(QStringLiteral("互换源语言与目标语言并重新翻译"));

    m_targetLangBtn = new QPushButton(headerWidget);
    m_targetLangBtn->setObjectName(QStringLiteral("LangPillBtn"));
    m_targetLangBtn->setCursor(Qt::PointingHandCursor);
    m_targetLangBtn->setToolTip(QStringLiteral("点击选择目标语言"));
    updateLangButtons();

    m_pinBtn = new QPushButton(QStringLiteral("固定"), headerWidget);
    m_pinBtn->setObjectName(QStringLiteral("HeaderBtn"));
    m_pinBtn->setCheckable(true);
    m_pinBtn->setFixedHeight(24);
    m_pinBtn->setCursor(Qt::PointingHandCursor);

    m_closeBtn = new QPushButton(QStringLiteral("✕"), headerWidget);
    m_closeBtn->setObjectName(QStringLiteral("CloseBtn"));
    m_closeBtn->setFixedSize(24, 24);
    m_closeBtn->setCursor(Qt::PointingHandCursor);

    headerLayout->addWidget(m_sourceLangBtn);
    headerLayout->addWidget(m_swapLangBtn);
    headerLayout->addWidget(m_targetLangBtn);
    headerLayout->addStretch();
    headerLayout->addWidget(m_pinBtn);
    headerLayout->addWidget(m_closeBtn);

    cardLayout->addWidget(headerWidget);
    cardLayout->addWidget(createDivider(m_card));

    // 2. 原文预览卡片
    auto* sourceWrap = new QWidget(m_card);
    sourceWrap->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    auto* sourceWrapLayout = new QVBoxLayout(sourceWrap);
    sourceWrapLayout->setContentsMargins(14, 10, 14, 6);
    sourceWrapLayout->setSpacing(0);

    m_sourceLabel = new QLabel(sourceWrap);
    m_sourceLabel->setObjectName(QStringLiteral("SourceLabel"));
    m_sourceLabel->setWordWrap(true);
    m_sourceLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    sourceWrapLayout->addWidget(m_sourceLabel);
    cardLayout->addWidget(sourceWrap);

    // 3. 结构化内容滚动区
    m_scrollArea = new QScrollArea(m_card);
    m_scrollArea->setObjectName(QStringLiteral("ContentScroll"));
    m_scrollArea->setWidgetResizable(true);
    m_scrollArea->setFrameShape(QFrame::NoFrame);
    m_scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scrollArea->viewport()->setAutoFillBackground(false);

    m_bodyWidget = new QWidget(m_scrollArea);
    m_bodyWidget->setObjectName(QStringLiteral("BodyWidget"));
    auto* bodyLayout = new QVBoxLayout(m_bodyWidget);
    bodyLayout->setContentsMargins(16, 6, 16, 12);
    bodyLayout->setSpacing(10);

    // 3.1 加载提示
    m_loadingLabel = new QLabel(QStringLiteral("正在思考并翻译..."), m_bodyWidget);
    m_loadingLabel->setObjectName(QStringLiteral("LoadingLabel"));
    bodyLayout->addWidget(m_loadingLabel);

    // 3.2 错误横幅
    m_errorBanner = new QLabel(m_bodyWidget);
    m_errorBanner->setObjectName(QStringLiteral("ErrorBanner"));
    m_errorBanner->setWordWrap(true);
    m_errorBanner->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_errorBanner->hide();
    bodyLayout->addWidget(m_errorBanner);

    // 3.3 主译文区（增量追加的 QTextEdit，避免长文本流式更新时 RichText QLabel 反复全量重排卡死）
    m_translationEdit = new PassiveTextEdit(m_bodyWidget);
    m_translationEdit->setObjectName(QStringLiteral("TranslationEdit"));
    m_translationEdit->setReadOnly(true);
    m_translationEdit->setFrameShape(QFrame::NoFrame);
    m_translationEdit->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_translationEdit->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_translationEdit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_translationEdit->viewport()->setAutoFillBackground(false);
    m_translationEdit->document()->setDocumentMargin(0);
    applyTranslationBlockFormat(m_translationEdit);
    m_translationEdit->hide();
    bodyLayout->addWidget(m_translationEdit);

    // 3.4 音标胶囊（仅单词模式有音标时显示）
    auto* phoneticRow = new QHBoxLayout();
    phoneticRow->setContentsMargins(0, 0, 0, 0);
    m_phoneticLabel = new QLabel(m_bodyWidget);
    m_phoneticLabel->setObjectName(QStringLiteral("PhoneticBadge"));
    m_phoneticLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_phoneticLabel->hide();
    phoneticRow->addWidget(m_phoneticLabel);
    phoneticRow->addStretch();
    bodyLayout->addLayout(phoneticRow);

    // 3.5 词性释义区（仅单词模式有释义列表时显示）
    m_defsContainer = new QWidget(m_bodyWidget);
    auto* defsOuterLayout = new QVBoxLayout(m_defsContainer);
    defsOuterLayout->setContentsMargins(0, 2, 0, 0);
    defsOuterLayout->setSpacing(6);

    auto* defsCaption = new QLabel(QStringLiteral("词性释义"), m_defsContainer);
    defsCaption->setObjectName(QStringLiteral("SectionCaption"));
    defsOuterLayout->addWidget(defsCaption);

    m_defsListLayout = new QVBoxLayout();
    m_defsListLayout->setContentsMargins(0, 0, 0, 0);
    m_defsListLayout->setSpacing(6);
    defsOuterLayout->addLayout(m_defsListLayout);

    m_defsContainer->hide();
    bodyLayout->addWidget(m_defsContainer);

    // 3.6 双语例句卡片（仅单词模式有例句时显示）
    m_exampleCard = new QWidget(m_bodyWidget);
    m_exampleCard->setObjectName(QStringLiteral("ExampleCard"));
    auto* exLayout = new QVBoxLayout(m_exampleCard);
    exLayout->setContentsMargins(12, 9, 12, 9);
    exLayout->setSpacing(4);

    auto* exCaption = new QLabel(QStringLiteral("双语例句"), m_exampleCard);
    exCaption->setObjectName(QStringLiteral("SectionCaption"));
    exLayout->addWidget(exCaption);

    m_exampleSrcLabel = new QLabel(m_exampleCard);
    m_exampleSrcLabel->setObjectName(QStringLiteral("ExampleSrc"));
    m_exampleSrcLabel->setWordWrap(true);
    m_exampleSrcLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    exLayout->addWidget(m_exampleSrcLabel);

    m_exampleDstLabel = new QLabel(m_exampleCard);
    m_exampleDstLabel->setObjectName(QStringLiteral("ExampleDst"));
    m_exampleDstLabel->setWordWrap(true);
    m_exampleDstLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    exLayout->addWidget(m_exampleDstLabel);

    m_exampleCard->hide();
    bodyLayout->addWidget(m_exampleCard);

    bodyLayout->addStretch();
    m_scrollArea->setWidget(m_bodyWidget);
    cardLayout->addWidget(m_scrollArea, 1);

    cardLayout->addWidget(createDivider(m_card));

    // 4. 底部操作栏
    auto* footerWidget = new QWidget(m_card);
    footerWidget->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    auto* footerLayout = new QHBoxLayout(footerWidget);
    footerLayout->setContentsMargins(16, 9, 14, 10);
    footerLayout->setSpacing(8);

    m_statusDot = new QLabel(footerWidget);
    m_statusDot->setFixedSize(7, 7);

    m_statusLabel = new QLabel(QStringLiteral("就绪"), footerWidget);
    m_statusLabel->setObjectName(QStringLiteral("StatusLabel"));

    // 标准 / 口语 / 书面 / 社媒 一键切换胶囊
    auto* styleSegment = new QWidget(footerWidget);
    styleSegment->setObjectName(QStringLiteral("StyleSegment"));
    auto* styleSegLayout = new QHBoxLayout(styleSegment);
    styleSegLayout->setContentsMargins(2, 2, 2, 2);
    styleSegLayout->setSpacing(2);

    m_standardBtn = new QPushButton(QStringLiteral("标准"), styleSegment);
    m_standardBtn->setObjectName(QStringLiteral("StyleSegBtn"));
    m_standardBtn->setCheckable(true);
    m_standardBtn->setCursor(Qt::PointingHandCursor);
    m_standardBtn->setToolTip(QStringLiteral("标准模式：忠实原文、自然准确"));

    m_spokenBtn = new QPushButton(QStringLiteral("口语"), styleSegment);
    m_spokenBtn->setObjectName(QStringLiteral("StyleSegBtn"));
    m_spokenBtn->setCheckable(true);
    m_spokenBtn->setCursor(Qt::PointingHandCursor);
    m_spokenBtn->setToolTip(QStringLiteral("口语模式：日常自然地道表达"));

    m_writtenBtn = new QPushButton(QStringLiteral("书面"), styleSegment);
    m_writtenBtn->setObjectName(QStringLiteral("StyleSegBtn"));
    m_writtenBtn->setCheckable(true);
    m_writtenBtn->setCursor(Qt::PointingHandCursor);
    m_writtenBtn->setToolTip(QStringLiteral("书面语模式：正式严谨规范表达"));

    m_socialBtn = new QPushButton(QStringLiteral("社媒"), styleSegment);
    m_socialBtn->setObjectName(QStringLiteral("StyleSegBtn"));
    m_socialBtn->setCheckable(true);
    m_socialBtn->setCursor(Qt::PointingHandCursor);
    m_socialBtn->setToolTip(QStringLiteral("社媒母语模式：适配 X / TikTok / YouTube，去翻译腔"));

    styleSegLayout->addWidget(m_standardBtn);
    styleSegLayout->addWidget(m_spokenBtn);
    styleSegLayout->addWidget(m_writtenBtn);
    styleSegLayout->addWidget(m_socialBtn);
    syncStyleButtons();

    m_retryBtn = new QPushButton(QStringLiteral("重试"), footerWidget);
    m_retryBtn->setObjectName(QStringLiteral("SecondaryBtn"));
    m_retryBtn->setCursor(Qt::PointingHandCursor);

    m_copyBtn = new QPushButton(QStringLiteral("复制译文"), footerWidget);
    m_copyBtn->setObjectName(QStringLiteral("PrimaryBtn"));
    m_copyBtn->setCursor(Qt::PointingHandCursor);
    m_copyBtn->setEnabled(false);

    footerLayout->addWidget(m_statusDot);
    footerLayout->addWidget(m_statusLabel);
    footerLayout->addSpacing(4);
    footerLayout->addWidget(styleSegment);
    footerLayout->addStretch();
    footerLayout->addWidget(m_retryBtn);
    footerLayout->addWidget(m_copyBtn);

    cardLayout->addWidget(footerWidget);
    rootLayout->addWidget(m_card);

    m_card->setStyleSheet(QStringLiteral(R"(
        QWidget#PopupCard {
            background-color: #FFFFFF;
            border: 1px solid #E2E8F0;
            border-radius: 12px;
            font-family: "Microsoft YaHei UI", "Segoe UI", sans-serif;
        }
        QPushButton#LangPillBtn {
            background-color: #EFF6FF;
            color: #1D4ED8;
            border: 1px solid #DBEAFE;
            border-radius: 8px;
            padding: 3px 9px;
            font-size: 11.5px;
            font-weight: 600;
        }
        QPushButton#LangPillBtn:hover {
            background-color: #DBEAFE;
            border-color: #93C5FD;
        }
        QPushButton#SwapLangBtn {
            background-color: transparent;
            color: #64748B;
            border: none;
            border-radius: 6px;
            font-size: 13px;
            font-weight: 600;
        }
        QPushButton#SwapLangBtn:hover {
            background-color: #F1F5F9;
            color: #2563EB;
        }
        QLabel#SourceLabel {
            background-color: #F6F8FA;
            color: #475569;
            border: 1px solid #EEF2F6;
            border-radius: 8px;
            padding: 7px 10px;
            font-size: 12px;
        }
        QScrollArea#ContentScroll, QWidget#BodyWidget {
            background: transparent;
        }
        QScrollBar:vertical {
            background: transparent;
            width: 6px;
            margin: 4px 2px 4px 0;
        }
        QScrollBar::handle:vertical {
            background: #CBD5E1;
            border-radius: 3px;
            min-height: 24px;
        }
        QScrollBar::handle:vertical:hover {
            background: #94A3B8;
        }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
            height: 0px;
        }
        QLabel#LoadingLabel {
            color: #94A3B8;
            font-size: 13px;
            padding: 4px 0;
        }
        QLabel#ErrorBanner {
            background-color: #FEF2F2;
            color: #DC2626;
            border: 1px solid #FECACA;
            border-radius: 8px;
            padding: 9px 11px;
            font-size: 12.5px;
        }
        QTextEdit#TranslationEdit {
            background: transparent;
            border: none;
            color: #111827;
            font-size: 15px;
            selection-background-color: #BFDBFE;
            selection-color: #0F172A;
        }
        QLabel#PhoneticBadge {
            background-color: #F1F5F9;
            color: #334155;
            border-radius: 6px;
            padding: 2px 8px;
            font-family: "Segoe UI", "Consolas", sans-serif;
            font-size: 12px;
        }
        QLabel#SectionCaption {
            color: #94A3B8;
            font-size: 11px;
            font-weight: 600;
        }
        QLabel#PosBadge {
            background-color: #EFF6FF;
            color: #1D4ED8;
            border-radius: 4px;
            padding: 1px 6px;
            font-size: 11.5px;
            font-weight: 600;
        }
        QLabel#DefMeaning {
            color: #1E293B;
            font-size: 13px;
        }
        QWidget#ExampleCard {
            background-color: #F8FAFC;
            border: 1px solid #EEF2F6;
            border-left: 3px solid #2563EB;
            border-radius: 7px;
        }
        QLabel#ExampleSrc {
            color: #1E293B;
            font-size: 12.5px;
        }
        QLabel#ExampleDst {
            color: #64748B;
            font-size: 12px;
        }
        QLabel#StatusLabel {
            color: #64748B;
            font-size: 12px;
        }
        QWidget#StyleSegment {
            background-color: #F1F5F9;
            border-radius: 7px;
        }
        QPushButton#StyleSegBtn {
            background-color: transparent;
            color: #64748B;
            border: none;
            border-radius: 5px;
            padding: 2px 6px;
            font-size: 11px;
        }
        QPushButton#StyleSegBtn:hover {
            color: #0F172A;
        }
        QPushButton#StyleSegBtn:checked {
            background-color: #FFFFFF;
            color: #2563EB;
            font-weight: 600;
        }
        QPushButton#HeaderBtn {
            background-color: transparent;
            color: #64748B;
            border: 1px solid transparent;
            border-radius: 6px;
            padding: 2px 8px;
            font-size: 12px;
        }
        QPushButton#HeaderBtn:hover {
            background-color: #F1F5F9;
            color: #0F172A;
        }
        QPushButton#HeaderBtn:checked {
            background-color: #EFF6FF;
            color: #2563EB;
            border-color: #BFDBFE;
            font-weight: 600;
        }
        QPushButton#CloseBtn {
            background-color: transparent;
            color: #64748B;
            border: none;
            border-radius: 6px;
            font-size: 13px;
        }
        QPushButton#CloseBtn:hover {
            background-color: #FEE2E2;
            color: #DC2626;
        }
        QPushButton#SecondaryBtn {
            background-color: #F1F5F9;
            color: #334155;
            border: none;
            border-radius: 6px;
            padding: 4px 11px;
            font-size: 12px;
        }
        QPushButton#SecondaryBtn:hover {
            background-color: #E2E8F0;
        }
        QPushButton#PrimaryBtn {
            background-color: #2563EB;
            color: #FFFFFF;
            border: none;
            border-radius: 6px;
            padding: 4px 12px;
            font-size: 12px;
            font-weight: 500;
        }
        QPushButton#PrimaryBtn:hover {
            background-color: #1D4ED8;
        }
        QPushButton#PrimaryBtn:disabled {
            background-color: #CBD5E1;
            color: #FFFFFF;
        }
    )"));

    setStatus(StatusState::Idle, QStringLiteral("就绪"));

    connect(m_sourceLangBtn, &QPushButton::clicked, this, &TranslationPopup::onSourceLangClicked);
    connect(m_swapLangBtn, &QPushButton::clicked, this, &TranslationPopup::onSwapLangClicked);
    connect(m_targetLangBtn, &QPushButton::clicked, this, &TranslationPopup::onTargetLangClicked);
    connect(m_standardBtn, &QPushButton::clicked, this, [this]() { onStyleSelected(QStringLiteral("standard")); });
    connect(m_spokenBtn, &QPushButton::clicked, this, [this]() { onStyleSelected(QStringLiteral("spoken")); });
    connect(m_writtenBtn, &QPushButton::clicked, this, [this]() { onStyleSelected(QStringLiteral("written")); });
    connect(m_socialBtn, &QPushButton::clicked, this, [this]() { onStyleSelected(QStringLiteral("social")); });
    connect(m_pinBtn, &QPushButton::toggled, this, &TranslationPopup::onPinToggled);
    connect(m_closeBtn, &QPushButton::clicked, this, &QWidget::hide);
    connect(m_retryBtn, &QPushButton::clicked, this, &TranslationPopup::onRetryClicked);
    connect(m_copyBtn, &QPushButton::clicked, this, &TranslationPopup::onCopyClicked);
    connect(&ConfigManager::instance(), &ConfigManager::configChanged, this, [this]() {
        updateLangButtons();
        syncStyleButtons();
    });

    updatePopupHeight();
}

void TranslationPopup::resetContentForLoading() {
    m_currentResult = TranslationResult{};
    m_renderedTranslation.clear();
    m_detectedSrcTag.clear();
    m_detectedDstTag.clear();
    m_lastDefsSignature.clear();
    m_lastTranslationHeight = -1;
    m_lastScrollHeight = -1;
    m_lastCardHeight = -1;

    updateLangButtons();
    m_errorBanner->hide();
    m_translationEdit->clear();
    applyTranslationBlockFormat(m_translationEdit);
    m_translationEdit->hide();
    m_phoneticLabel->hide();
    m_defsContainer->hide();
    m_exampleCard->hide();

    m_loadingLabel->show();
    m_copyBtn->setEnabled(false);
    updatePopupHeight();
}

bool TranslationPopup::updateTranslationText(const QString& text) {
    const bool wasHidden = m_translationEdit->isHidden();
    if (wasHidden) {
        m_translationEdit->show();
    }

    if (text != m_renderedTranslation) {
        constexpr qreal kDefaultTextWidth = 402.0;
        if (m_translationEdit->document()->textWidth() <= 0) {
            m_translationEdit->document()->setTextWidth(kDefaultTextWidth);
        }

        if (!m_renderedTranslation.isEmpty() && text.startsWith(m_renderedTranslation)) {
            // 增量追加尾部新片段：O(Δ)，长文本流式渲染不再全量重构文档
            const QString delta = text.mid(m_renderedTranslation.size());
            QTextCursor cursor(m_translationEdit->document());
            cursor.movePosition(QTextCursor::End);
            cursor.insertText(delta);
        } else {
            m_translationEdit->setPlainText(text);
            applyTranslationBlockFormat(m_translationEdit);
        }
        m_renderedTranslation = text;
    }

    // 高度已达到封顶（260px）后，由 QTextEdit 自身滚动条承接后续长文本，不再触发布局/窗口重算
    constexpr int kMaxEditHeight = 260;
    if (!wasHidden && m_lastTranslationHeight >= kMaxEditHeight) {
        return false;
    }

    const int docH = qCeil(m_translationEdit->document()->size().height()) + 4;
    const int clampedH = qBound(26, docH, kMaxEditHeight);
    if (clampedH != m_lastTranslationHeight || wasHidden) {
        m_lastTranslationHeight = clampedH;
        m_translationEdit->setFixedHeight(clampedH);
        return true;
    }
    return false;
}

void TranslationPopup::renderResult(const TranslationResult& result) {
    bool layoutChanged = false;
    if (!m_errorBanner->isHidden()) {
        m_errorBanner->hide();
        layoutChanged = true;
    }

    if (!result.langPair.isEmpty()) {
        updateLangButtons(result.langPair);
    }

    const QString primary = result.primaryText();
    if (!primary.isEmpty()) {
        if (!m_loadingLabel->isHidden()) {
            m_loadingLabel->hide();
            layoutChanged = true;
        }
        if (updateTranslationText(primary)) {
            layoutChanged = true;
        }
    }

    if (!result.phonetic.isEmpty()) {
        if (m_phoneticLabel->isHidden() || m_phoneticLabel->text() != result.phonetic) {
            m_phoneticLabel->setText(result.phonetic);
            m_phoneticLabel->show();
            layoutChanged = true;
        }
    } else if (!m_phoneticLabel->isHidden()) {
        m_phoneticLabel->hide();
        layoutChanged = true;
    }

    if (!result.definitions.isEmpty()) {
        const bool defsChanged = rebuildDefinitions(result.definitions);
        if (m_defsContainer->isHidden() || defsChanged) {
            m_defsContainer->show();
            layoutChanged = true;
        }
    } else if (!m_defsContainer->isHidden()) {
        m_defsContainer->hide();
        layoutChanged = true;
    }

    if (!result.exampleSrc.isEmpty() || !result.exampleDst.isEmpty()) {
        const bool srcVis = !result.exampleSrc.isEmpty();
        const bool dstVis = !result.exampleDst.isEmpty();
        if (m_exampleCard->isHidden() ||
            m_exampleSrcLabel->text() != result.exampleSrc ||
            m_exampleDstLabel->text() != result.exampleDst) {
            m_exampleSrcLabel->setVisible(srcVis);
            m_exampleSrcLabel->setText(result.exampleSrc);
            m_exampleDstLabel->setVisible(dstVis);
            m_exampleDstLabel->setText(result.exampleDst);
            m_exampleCard->show();
            layoutChanged = true;
        }
    } else if (!m_exampleCard->isHidden()) {
        m_exampleCard->hide();
        layoutChanged = true;
    }

    if (layoutChanged) {
        updatePopupHeight();
    }
}

bool TranslationPopup::rebuildDefinitions(const QList<DefinitionItem>& definitions) {
    QString sig;
    for (const auto& item : definitions) {
        sig += item.pos + '|' + item.meaning + '\n';
    }
    if (sig == m_lastDefsSignature) {
        return false;
    }
    m_lastDefsSignature = sig;

    while (QLayoutItem* child = m_defsListLayout->takeAt(0)) {
        if (QWidget* w = child->widget()) {
            w->deleteLater();
        }
        delete child;
    }

    for (const auto& item : definitions) {
        auto* rowWidget = new QWidget(m_defsContainer);
        auto* rowLayout = new QHBoxLayout(rowWidget);
        rowLayout->setContentsMargins(0, 0, 0, 0);
        rowLayout->setSpacing(8);

        if (!item.pos.isEmpty()) {
            auto* posLabel = new QLabel(item.pos, rowWidget);
            posLabel->setObjectName(QStringLiteral("PosBadge"));
            posLabel->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
            rowLayout->addWidget(posLabel, 0, Qt::AlignTop);
        }

        auto* meaningLabel = new QLabel(item.meaning, rowWidget);
        meaningLabel->setObjectName(QStringLiteral("DefMeaning"));
        meaningLabel->setWordWrap(true);
        meaningLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
        rowLayout->addWidget(meaningLabel, 1);

        m_defsListLayout->addWidget(rowWidget);
    }
    return true;
}

void TranslationPopup::setStatus(StatusState state, const QString& text) {
    QString dotColor = QStringLiteral("#94A3B8");
    switch (state) {
    case StatusState::Loading:
        dotColor = QStringLiteral("#2563EB");
        break;
    case StatusState::Done:
        dotColor = QStringLiteral("#16A34A");
        break;
    case StatusState::Error:
        dotColor = QStringLiteral("#DC2626");
        break;
    case StatusState::Idle:
    default:
        break;
    }
    m_statusDot->setStyleSheet(
        QStringLiteral("background-color: %1; border-radius: 3px;").arg(dotColor));
    m_statusLabel->setText(text);
}

void TranslationPopup::updatePopupHeight() {
    const int viewportWidth = m_card->width() - 12;
    if (m_bodyWidget->layout()) {
        m_bodyWidget->layout()->activate();
    }
    const int contentHeight =
        (m_bodyWidget->layout() && m_bodyWidget->layout()->hasHeightForWidth())
            ? m_bodyWidget->layout()->totalHeightForWidth(viewportWidth)
            : m_bodyWidget->sizeHint().height();
    const int clampedScrollHeight = qBound(56, contentHeight + 8, 280);

    if (clampedScrollHeight != m_lastScrollHeight) {
        m_lastScrollHeight = clampedScrollHeight;
        m_scrollArea->setFixedHeight(clampedScrollHeight);
    }

    if (m_card->layout()) {
        m_card->layout()->activate();
    }
    if (layout()) {
        layout()->activate();
    }

    const int cardHeight = m_card->layout()
                               ? m_card->layout()->totalHeightForWidth(m_card->width())
                               : m_card->sizeHint().height();
    if (cardHeight != m_lastCardHeight) {
        m_lastCardHeight = cardHeight;
        m_card->setFixedHeight(cardHeight);
        const QSize targetSize(m_card->width() + 24, cardHeight + 24);
        if (size() != targetSize) {
            setFixedSize(targetSize);
        }
        m_card->update();
        update();
    }
}

void TranslationPopup::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    // 直接绘制柔和多层圆角阴影，避免 QGraphicsDropShadowEffect 在透明窗口动态缩放时产生重影
    const QRectF cardRect = m_card->geometry();
    constexpr int layers = 8;
    for (int i = 0; i < layers; ++i) {
        const qreal spread = i + 1;
        const int alpha = qMax(2, 20 - i * 2);
        QRectF shadowRect = cardRect.adjusted(-spread * 0.8, -spread * 0.4 + 2.0,
                                              spread * 0.8, spread * 1.1 + 2.0);
        QPainterPath path;
        path.addRoundedRect(shadowRect, 12.0 + spread * 0.4, 12.0 + spread * 0.4);
        painter.fillPath(path, QColor(15, 23, 42, alpha));
    }
}

void TranslationPopup::translateAndShow(const QString& text, const QPoint& anchorPos) {
    m_currentSourceText = text;

    // 仅截取前 300 字符做单行预览，避免超长文本全量 replace/simplified 耗时
    QString preview = text.left(300);
    preview.replace('\r', ' ').replace('\n', ' ');
    preview = preview.simplified();
    if (preview.length() > 90 || text.length() > 300) {
        preview = preview.left(90) + QStringLiteral("...");
    }
    m_sourceLabel->setText(preview);

    // 限制悬浮 Tooltip 长度，防止超长文本悬停时卡顿
    if (text.length() > 600) {
        m_sourceLabel->setToolTip(text.left(600) + QStringLiteral("..."));
    } else {
        m_sourceLabel->setToolTip(text);
    }

    resetContentForLoading();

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

    const int x = qBound(avail.left() + 4, anchorPos.x() - 24, avail.right() - w - 4);
    int y = anchorPos.y() + 14;

    if (y + h > avail.bottom() - 4) {
        y = qMax(avail.top() + 4, anchorPos.y() - h - 14);
    }
    move(x, y);
}

void TranslationPopup::onCopyClicked() {
    const QString textToCopy = m_currentResult.primaryText();
    if (textToCopy.isEmpty()) return;
    QApplication::clipboard()->setText(textToCopy);
    m_copyBtn->setText(QStringLiteral("已复制 ✓"));
    QTimer::singleShot(1500, this, [this]() {
        if (m_copyBtn) m_copyBtn->setText(QStringLiteral("复制译文"));
    });
}

void TranslationPopup::onRetryClicked() {
    if (!m_currentSourceText.isEmpty()) {
        m_translator->translate(m_currentSourceText, true);
    }
}

void TranslationPopup::onPinToggled(bool checked) {
    m_isPinned = checked;
    m_pinBtn->setText(checked ? QStringLiteral("已固定") : QStringLiteral("固定"));
}

void TranslationPopup::updateLangButtons(const QString& detectedPair) {
    if (!m_sourceLangBtn || !m_targetLangBtn) return;

    if (!detectedPair.isEmpty()) {
        // 解析 AI 返回的 "EN → JA" / "FR -> DE"
        QString normalized = detectedPair;
        normalized.replace(QStringLiteral("->"), QStringLiteral("→"));
        const QStringList parts = normalized.split(QStringLiteral("→"), Qt::SkipEmptyParts);
        if (parts.size() >= 2) {
            m_detectedSrcTag = parts[0].trimmed();
            m_detectedDstTag = parts[1].trimmed();
        }
    }

    const AppConfig& cfg = ConfigManager::instance().config();

    QString srcText;
    if (LanguageCatalog::isAuto(cfg.sourceLanguage)) {
        srcText = m_detectedSrcTag.isEmpty()
                      ? QStringLiteral("自动检测")
                      : QStringLiteral("自动 (%1)").arg(m_detectedSrcTag);
    } else {
        srcText = LanguageCatalog::shortNameFor(cfg.sourceLanguage, true);
    }

    QString dstText;
    if (LanguageCatalog::isAuto(cfg.targetLanguage)) {
        dstText = m_detectedDstTag.isEmpty()
                      ? QStringLiteral("智能")
                      : QStringLiteral("智能 (%1)").arg(m_detectedDstTag);
    } else {
        dstText = LanguageCatalog::shortNameFor(cfg.targetLanguage, false);
    }

    m_sourceLangBtn->setText(srcText + QStringLiteral(" ▾"));
    m_targetLangBtn->setText(dstText + QStringLiteral(" ▾"));
}

void TranslationPopup::onSourceLangClicked() {
    showLanguageMenu(true, m_sourceLangBtn);
}

void TranslationPopup::onTargetLangClicked() {
    showLanguageMenu(false, m_targetLangBtn);
}

void TranslationPopup::onSwapLangClicked() {
    AppConfig cfg = ConfigManager::instance().config();
    QString newSrc = cfg.targetLanguage;
    QString newDst = cfg.sourceLanguage;

    // 若当前任一侧为 auto 且 AI 已识别出实际语种，互换时优先使用识别出的具体语种
    if (LanguageCatalog::isAuto(newSrc) && !m_detectedDstTag.isEmpty()) {
        newSrc = LanguageCatalog::normalizeDetectedCode(m_detectedDstTag);
    }
    if (LanguageCatalog::isAuto(newDst) && !m_detectedSrcTag.isEmpty()) {
        newDst = LanguageCatalog::normalizeDetectedCode(m_detectedSrcTag);
    }

    if (cfg.sourceLanguage != newSrc || cfg.targetLanguage != newDst) {
        cfg.sourceLanguage = newSrc;
        cfg.targetLanguage = newDst;
        ConfigManager::instance().setConfig(cfg);
    }

    if (!m_currentSourceText.isEmpty()) {
        m_translator->translate(m_currentSourceText);
    }
}

void TranslationPopup::showLanguageMenu(bool isSource, QPushButton* anchorBtn) {
    QMenu menu(this);
    menu.setStyleSheet(QStringLiteral(R"(
        QMenu {
            background-color: #FFFFFF;
            border: 1px solid #E2E8F0;
            border-radius: 8px;
            padding: 4px;
            font-family: "Microsoft YaHei UI", "Segoe UI", sans-serif;
            font-size: 12px;
        }
        QMenu::item {
            padding: 5px 18px 5px 12px;
            border-radius: 5px;
            color: #1E293B;
        }
        QMenu::item:selected {
            background-color: #EFF6FF;
            color: #2563EB;
        }
        QMenu::separator {
            height: 1px;
            background: #EEF0F4;
            margin: 4px 6px;
        }
    )"));

    const AppConfig& cfg = ConfigManager::instance().config();
    const QString current = isSource ? cfg.sourceLanguage : cfg.targetLanguage;
    const auto options = isSource ? LanguageCatalog::sourceLanguages() : LanguageCatalog::targetLanguages();

    auto* group = new QActionGroup(&menu);
    group->setExclusive(true);

    for (const auto& lang : options) {
        if (!lang.showInQuickMenu) continue;
        QAction* act = menu.addAction(lang.displayName);
        act->setCheckable(true);
        act->setChecked(lang.code.compare(current, Qt::CaseInsensitive) == 0);
        act->setData(lang.code);
        group->addAction(act);
    }

    menu.addSeparator();
    QAction* moreAct = menu.addAction(QStringLiteral("更多语言 / 自定义..."));

    QAction* chosen = menu.exec(anchorBtn->mapToGlobal(QPoint(0, anchorBtn->height() + 4)));
    if (!chosen) return;

    if (chosen == moreAct) {
        const QString oldSrc = cfg.sourceLanguage;
        const QString oldDst = cfg.targetLanguage;
        const QString oldStyle = cfg.translationStyle;
        emit openSettingsRequested();
        const AppConfig& updated = ConfigManager::instance().config();
        if ((updated.sourceLanguage != oldSrc ||
             updated.targetLanguage != oldDst ||
             updated.translationStyle != oldStyle) &&
            !m_currentSourceText.isEmpty()) {
            m_translator->translate(m_currentSourceText);
        }
        return;
    }

    const QString newCode = chosen->data().toString();
    AppConfig updatedCfg = ConfigManager::instance().config();
    bool changed = false;
    if (isSource) {
        if (updatedCfg.sourceLanguage != newCode) {
            updatedCfg.sourceLanguage = newCode;
            changed = true;
        }
    } else {
        if (updatedCfg.targetLanguage != newCode) {
            updatedCfg.targetLanguage = newCode;
            changed = true;
        }
    }
    if (changed) {
        ConfigManager::instance().setConfig(updatedCfg);
    }
    if (!m_currentSourceText.isEmpty()) {
        m_translator->translate(m_currentSourceText);
    }
}

void TranslationPopup::syncStyleButtons() {
    if (!m_standardBtn || !m_spokenBtn || !m_writtenBtn || !m_socialBtn) return;
    const QString style = ConfigManager::instance().config().translationStyle;
    const bool isSpoken = (style == QStringLiteral("spoken"));
    const bool isWritten = (style == QStringLiteral("written"));
    const bool isSocial = (style == QStringLiteral("social"));
    m_standardBtn->setChecked(!isSpoken && !isWritten && !isSocial);
    m_spokenBtn->setChecked(isSpoken);
    m_writtenBtn->setChecked(isWritten);
    m_socialBtn->setChecked(isSocial);
}

void TranslationPopup::onStyleSelected(const QString& style) {
    AppConfig cfg = ConfigManager::instance().config();
    const bool changed = (cfg.translationStyle != style);
    if (changed) {
        cfg.translationStyle = style;
        ConfigManager::instance().setConfig(cfg);
    } else {
        // 保持当前选中态不被重复点击取消勾选
        syncStyleButtons();
    }
    if (changed && !m_currentSourceText.isEmpty()) {
        m_translator->translate(m_currentSourceText);
    }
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
    // 弹窗关闭时取消未完成的网络请求，节省 Token
    m_translator->cancel();
    QWidget::hideEvent(event);
}
