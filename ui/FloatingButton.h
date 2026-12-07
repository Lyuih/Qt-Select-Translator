#pragma once

#include <QPushButton>
#include <QTimer>
#include <QPoint>

class FloatingButton : public QPushButton {
    Q_OBJECT
public:
    explicit FloatingButton(QWidget* parent = nullptr);

    void showNear(const QPoint& cursorPos);

protected:
    void enterEvent(QEnterEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    QTimer* m_autoHideTimer = nullptr;
};