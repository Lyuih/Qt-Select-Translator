#include "ConfigManager.h"
#include <QSettings>
#include <QDebug>
#include <QCoreApplication>

ConfigManager &ConfigManager::instance()
{
    static ConfigManager inst;
    return inst;
}

void ConfigManager::load()
{
    //读取目标目录中的ini文件
    QSettings settings(configFilePath(),QSettings::IniFormat);
    settings.beginGroup("AI");
    m_config.apiBaseUrl = settings.value("apiBaseUrl",m_config.apiBaseUrl).toString();
    m_config.apiKey = settings.value("apikey",m_config.apiKey).toString();
    m_config.model = settings.value("model",m_config.model).toString();
    m_config.timeoutMs = settings.value("timeoutMs",m_config.timeoutMs).toInt();

    settings.endGroup();

    settings.beginGroup("General");
    m_config.enableCapture = settings.value("enableCapture",m_config.enableCapture).toBool();
    m_config.showBubbleFirst = settings.value("showBubbleFirst", m_config.showBubbleFirst).toBool();
    settings.endGroup();

    //首次运行没有配置文件，自动生成一份默认
    if(!settings.contains("AI/apiBaseUrl")){
        save();
    }

    qDebug()<<"[Config] Loaded from"<<configFilePath();

}

void ConfigManager::save()
{
    QSettings settings(configFilePath(),QSettings::IniFormat);
    settings.beginGroup("AI");
    settings.setValue("apiBaseUrl", m_config.apiBaseUrl);
    settings.setValue("apiKey", m_config.apiKey);
    settings.setValue("model", m_config.model);
    settings.setValue("timeoutMs", m_config.timeoutMs);

    settings.endGroup();

    settings.beginGroup("General");
    settings.setValue("enableCapture", m_config.enableCapture);
    settings.setValue("showBubbleFirst", m_config.showBubbleFirst);
    settings.endGroup();

    settings.sync();
}

void ConfigManager::setConfig(const AppConfig &cfg)
{
    m_config = cfg;
    save();
}

ConfigManager::ConfigManager(QObject *parent)
{
    load();
}

QString ConfigManager::configFilePath() const
{
    return QCoreApplication::applicationDirPath()+"/config.ini";
}


