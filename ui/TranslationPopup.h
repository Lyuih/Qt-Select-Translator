#pragma once

#include <QLabel>
#include <QPoint>
#include <QPushButton>
#include <QScrollArea>
#include <QTextEdit>
#include <QVBoxLayout>
#include <QWidget>

#include "../core/TranslationResult.h"

class TranslatorService;

class TranslationPopup : public QWidget {
    Q_OBJECT
public:
    explicit TranslationPopup(QWidget* parent = nullptr);
    ~TranslationPopup() override = default;

    void translateAndShow(const QString& text, const QPoint& anchorPos);
    bool isPinned() const { return m_isPinned; }

signals:
    void openSettingsRequested();

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private slots:
    void onCopyClicked();
    void onRetryClicked();
    void onPinToggled(bool checked);
    void onSourceLangClicked();
    void onTargetLangClicked();
    void onSwapLangClicked();
    void onStyleSelected(const QString& style);

private:
    enum class StatusState {
        Idle,
        Loading,
        Done,
        Error
    };

    void setupUi();
    void renderResult(const TranslationResult& result);
    bool updateTranslationText(const QString& text);
    bool rebuildDefinitions(const QList<DefinitionItem>& definitions);
    void setStatus(StatusState state, const QString& text);
    void updatePopupHeight();
    void updateLangButtons(const QString& detectedPair = QString());
    void syncStyleButtons();
    void showLanguageMenu(bool isSource, QPushButton* anchorBtn);
    void positionNear(const QPoint& anchorPos);
    void resetContentForLoading();

    QWidget* m_card = nullptr;
    QPushButton* m_sourceLangBtn = nullptr;
    QPushButton* m_swapLangBtn = nullptr;
    QPushButton* m_targetLangBtn = nullptr;
    QLabel* m_sourceLabel = nullptr;

    QScrollArea* m_scrollArea = nullptr;
    QWidget* m_bodyWidget = nullptr;
    QLabel* m_loadingLabel = nullptr;
    QLabel* m_errorBanner = nullptr;
    QTextEdit* m_translationEdit = nullptr;
    QLabel* m_phoneticLabel = nullptr;

    QWidget* m_defsContainer = nullptr;
    QVBoxLayout* m_defsListLayout = nullptr;
    QString m_lastDefsSignature;

    QWidget* m_exampleCard = nullptr;
    QLabel* m_exampleSrcLabel = nullptr;
    QLabel* m_exampleDstLabel = nullptr;

    QLabel* m_statusDot = nullptr;
    QLabel* m_statusLabel = nullptr;

    QPushButton* m_pinBtn = nullptr;
    QPushButton* m_standardBtn = nullptr;
    QPushButton* m_spokenBtn = nullptr;
    QPushButton* m_writtenBtn = nullptr;
    QPushButton* m_socialBtn = nullptr;
    QPushButton* m_retryBtn = nullptr;
    QPushButton* m_copyBtn = nullptr;
    QPushButton* m_closeBtn = nullptr;

    TranslatorService* m_translator = nullptr;
    QString m_currentSourceText;
    QString m_renderedTranslation;
    QString m_detectedSrcTag;
    QString m_detectedDstTag;
    TranslationResult m_currentResult;

    bool m_isPinned = false;
    bool m_isDragging = false;
    QPoint m_dragOffset;
    int m_lastTranslationHeight = -1;
    int m_lastScrollHeight = -1;
    int m_lastCardHeight = -1;
};
