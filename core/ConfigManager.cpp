#include "ConfigManager.h"
#include <QSettings>
#include <QDebug>
#include <QCoreApplication>
#include <QDir>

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
    m_config.apiKey = settings.value("apiKey", m_config.apiKey).toString();
    m_config.model = settings.value("model",m_config.model).toString();
    m_config.timeoutMs = settings.value("timeoutMs",m_config.timeoutMs).toInt();

    settings.endGroup();

    settings.beginGroup("General");
    m_config.enableCapture = settings.value("enableCapture",m_config.enableCapture).toBool();
    m_config.showBubbleFirst = settings.value("showBubbleFirst", m_config.showBubbleFirst).toBool();
    m_config.sourceLanguage = settings.value("sourceLanguage", m_config.sourceLanguage).toString().trimmed();
    if (m_config.sourceLanguage.isEmpty()) {
        m_config.sourceLanguage = "auto";
    }
    m_config.targetLanguage = settings.value("targetLanguage", m_config.targetLanguage).toString().trimmed();
    if (m_config.targetLanguage.isEmpty()) {
        m_config.targetLanguage = "auto";
    }
    m_config.translationStyle = settings.value("translationStyle", m_config.translationStyle).toString().trimmed().toLower();
    if (m_config.translationStyle != "standard" &&
        m_config.translationStyle != "spoken" &&
        m_config.translationStyle != "written" &&
        m_config.translationStyle != "social") {
        m_config.translationStyle = "standard";
    }

    if (settings.contains("processBlacklist")) {
        QString raw = settings.value("processBlacklist").toString();
        m_config.processBlacklist.clear();
        for (const QString& item : raw.split(',', Qt::SkipEmptyParts)) {
            QString trimmedItem = item.trimmed().toLower();
            if (!trimmedItem.isEmpty()) m_config.processBlacklist.append(trimmedItem);
        }
    }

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
    settings.setValue("sourceLanguage", m_config.sourceLanguage);
    settings.setValue("targetLanguage", m_config.targetLanguage);
    settings.setValue("translationStyle", m_config.translationStyle);
    settings.setValue("processBlacklist", m_config.processBlacklist.join(", "));
    settings.endGroup();

    settings.sync();
}

void ConfigManager::setConfig(const AppConfig &cfg)
{
    m_config = cfg;
    save();
    emit configChanged(m_config);
}

ConfigManager::ConfigManager(QObject *parent) : QObject(parent)
{
    load();
}

QString ConfigManager::configFilePath() const
{
    return QCoreApplication::applicationDirPath()+"/config.ini";
}

bool ConfigManager::isAutoStartEnabled() const {
#ifdef Q_OS_WIN
    QSettings reg("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run",
                  QSettings::NativeFormat);
    return reg.contains("AiTranslator");
#else
    return false;
#endif
}

void ConfigManager::setAutoStartEnabled(bool enabled) {
#ifdef Q_OS_WIN
    QSettings reg("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run",
                  QSettings::NativeFormat);
    if (enabled) {
        QString exePath = QDir::toNativeSeparators(QCoreApplication::applicationFilePath());
        reg.setValue("AiTranslator", "\"" + exePath + "\"");
    } else {
        reg.remove("AiTranslator");
    }
#else
    Q_UNUSED(enabled);
#endif
}