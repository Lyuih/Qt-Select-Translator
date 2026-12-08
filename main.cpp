// #include "widget.h"
#include <QSystemTrayIcon>
#include <QApplication>
#include <QMessageBox>
#include <QSslSocket>
#include <QLocalServer>
#include <QLocalSocket>
#include <QDebug>
#include <QIcon>

#include "core/ConfigManager.h"
#include "ui/TrayController.h"

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    a.setQuitOnLastWindowClosed(false);
    a.setApplicationName("AiTranslator");
    a.setWindowIcon(QIcon(QStringLiteral(":/assets/aitranslator.ico")));

    // 1. 单实例检查
    const QString serverName = "AiTranslator_SingleInstance_IPC";
    {
        QLocalSocket socket;
        socket.connectToServer(serverName);
        if (socket.waitForConnected(200)) {
            socket.write("WAKE");
            socket.waitForBytesWritten(200);
            return 0; // 已有实例在运行，通知对方后退出
        }
    }

    if(!QSystemTrayIcon::isSystemTrayAvailable()){
        QMessageBox::critical(nullptr,"错误","当前环境不支持系统托盘图标");
        return -1;
    }

    ConfigManager::instance();
    // Widget w;
    // w.show();
    TrayController tray;
    tray.show();

    // 2. 启动本地 IPC 服务监听后续重复启动
    QLocalServer singleServer;
    QLocalServer::removeServer(serverName);
    if (singleServer.listen(serverName)) {
        QObject::connect(&singleServer, &QLocalServer::newConnection, [&]() {
            if (QLocalSocket* client = singleServer.nextPendingConnection()) {
                client->deleteLater();
                tray.wakeUp();
            }
        });
    }

    return QApplication::exec();
}
