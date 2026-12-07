#include "widget.h"

#include <QApplication>
#include <QMessageBox>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    a.setQuitOnLastWindowClosed(false);
    a.setApplicationName("AiTranslator");
    if(!QSystemTrayIcon::isSystemTrayAvailable()){
        QMessageBox::critical(nullptr,"错误","当前环境不支持系统托盘图标");
        return -1;
    }
    // Widget w;
    // w.show();
    TrayController tray;
    tray.show();
    return QApplication::exec();
}
