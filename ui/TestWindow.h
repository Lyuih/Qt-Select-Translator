#pragma once

#include <QWidget>
#include <QPlainTextEdit>
#include <QTextEdit>
#include <QLabel>
#include <QElapsedTimer>
#include <QPushButton>


class TranslatorService;

class TestWindow: public QWidget{
    Q_OBJECT
public:
    explicit TestWindow(QWidget* parent = nullptr);
    ~TestWindow() override = default;

    void translateExternalText(const QString& text);

private slots:
    void onTranslateClicked();
    void onCancelClicked();

private:
    QPlainTextEdit* m_inputEdit = nullptr;
    QTextEdit* m_outputEdit = nullptr;
    QPushButton* m_translateBtn = nullptr;
    QPushButton* m_cancelBtn = nullptr;
    QLabel* m_statusLabel = nullptr;

    TranslatorService* m_translator = nullptr;
    QElapsedTimer m_timer;
};