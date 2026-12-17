#pragma once

#include <QDialog>
#include <QLineEdit>
#include <QSpinBox>
#include <QCheckBox>
#include <QComboBox>

class SettingsDialog : public QDialog {
    Q_OBJECT
public:
    explicit SettingsDialog(QWidget* parent = nullptr);

private slots:
    void onSaveClicked();

private:
    QLineEdit* m_apiUrlEdit = nullptr;
    QLineEdit* m_apiKeyEdit = nullptr;
    QLineEdit* m_modelEdit = nullptr;
    QSpinBox* m_timeoutSpin = nullptr;
    QComboBox* m_sourceLangCombo = nullptr;
    QComboBox* m_targetLangCombo = nullptr;
    QComboBox* m_styleCombo = nullptr;
    QCheckBox* m_bubbleFirstCheck = nullptr;
    QLineEdit* m_blacklistEdit = nullptr;
    QCheckBox* m_autoStartCheck = nullptr;

};