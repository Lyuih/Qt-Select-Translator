#include "FloatingButton.h"

#include <QGuiApplication>
#include <QScreen>
#include <QEnterEvent>
FloatingButton::FloatingButton(QWidget* parent) : QPushButton("译", parent) {
    setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool);
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_ShowWithoutActivating); // 显示时不抢占原软件焦点

    setFixedSize(32, 32);
    setCursor(Qt::PointingHandCursor);
    setToolTip("点击翻译选中内容");

    setStyleSheet(R"(
        QPushButton {
            background-color: #2563EB;
            color: #FFFFFF;
            border: 2px solid #FFFFFF;
            border-radius: 9px;
            font-family: "Microsoft YaHei UI", "Segoe UI", sans-serif;
            font-size: 14px;
            font-weight: 600;
        }
        QPushButton:hover {
            background-color: #3B82F6;
        }
        QPushButton:pressed {
            background-color: #1D4ED8;
        }
    )");

    m_autoHideTimer = new QTimer(this);
    m_autoHideTimer->setSingleShot(true);
    m_autoHideTimer->setInterval(5000); // 5秒未操作自动消失
    connect(m_autoHideTimer, &QTimer::timeout, this, &QWidget::hide);
}

void FloatingButton::showNear(const QPoint& cursorPos) {
    QScreen* screen = QGuiApplication::screenAt(cursorPos);
    if (!screen) screen = QGuiApplication::primaryScreen();
    const QRect avail = screen->availableGeometry();

    int x = cursorPos.x() + 12;
    int y = cursorPos.y() + 16;

    // 防止超出屏幕边界
    if (x + width() > avail.right() - 4) {
        x = cursorPos.x() - width() - 12;
    }
    if (y + height() > avail.bottom() - 4) {
        y = cursorPos.y() - height() - 12;
    }

    move(x, y);
    show();
    raise();
    m_autoHideTimer->start();
}

void FloatingButton::enterEvent(QEnterEvent* event) {
    m_autoHideTimer->stop(); // 鼠标移上来准备点击时暂停倒计时
    QPushButton::enterEvent(event);
}

void FloatingButton::leaveEvent(QEvent* event) {
    m_autoHideTimer->start();
    QPushButton::leaveEvent(event);
}