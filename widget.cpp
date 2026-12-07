#include "widget.h"
#include "ui_widget.h"

Widget::Widget(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::Widget)
{
    ui->setupUi(this);
    ConfigManager::instance();
    tray = new TrayController;
    tray->show();
}

Widget::~Widget()
{
    delete ui;
}
