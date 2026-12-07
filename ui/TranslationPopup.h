#pragma once

#include <QWidget>
#include <QLabel>
#include <QTextEdit>
#include <QPushButton>
#include <QPoint>

class TranslatorService;

class TranslationPopup : public QWidget {
    Q_OBJECT
public:
    explicit TranslationPopup(QWidget* parent = nullptr);
    ~TranslationPopup() override = default;

    void translateAndShow(const QString& text, const QPoint& anchorPos);
    bool isPinned() const { return m_isPinned; }

protected:
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private slots:
    void onCopyClicked();
    void onRetryClicked();
    void onPinToggled(bool checked);

private:
    void setupUi();
    void positionNear(const QPoint& anchorPos);

    QWidget* m_card = nullptr;
    QLabel* m_titleLabel = nullptr;
    QLabel* m_sourceLabel = nullptr;
    QTextEdit* m_resultEdit = nullptr;
    QLabel* m_statusLabel = nullptr;

    QPushButton* m_pinBtn = nullptr;
    QPushButton* m_retryBtn = nullptr;
    QPushButton* m_copyBtn = nullptr;
    QPushButton* m_closeBtn = nullptr;

    TranslatorService* m_translator = nullptr;
    QString m_currentSourceText;
    QString m_fullResultText;

    bool m_isPinned = false;
    bool m_isDragging = false;
    QPoint m_dragOffset;
};