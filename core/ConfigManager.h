#pragma once
#include <QObject>
#include <QString>

struct AppConfig{
    //AI 接口配置,兼容OpenAI
    QString apiBaseUrl = "https://api.deepseek.com/v1/chat/completions";
    QString apiKey = "";
    QString model = "deepseek-chat";
    int timeoutMs = 15000;

    //是否开启划词监听
    bool enableCapture = true;
    // true: 先显示小气泡; false: 划词直接弹窗翻译
    bool showBubbleFirst = true;
    // 源语言: "auto" 表示自动检测，也可为具体语言代码（如 "en", "ja"）或自定义语言名称
    QString sourceLanguage = "auto";
    // 目标语言: "auto" 表示智能中英互译，也可为具体语言代码（如 "ja", "fr"）或自定义语言名称
    QString targetLanguage = "auto";
    // 语体风格: "standard" (标准，默认) | "spoken" (口语) | "written" (书面语) | "social" (社媒母语风)
    QString translationStyle = "standard";
    //进程黑名单
    QStringList processBlacklist = {"photoshop.exe", "cs2.exe", "valorant.exe", "league of legends.exe"};
};


class ConfigManager : public QObject{
    Q_OBJECT
public:
    static ConfigManager& instance();
    void load();
    void save();
    const AppConfig& config() const {return m_config;}
    void setConfig(const AppConfig& cfg);
    bool isAutoStartEnabled() const;
    void setAutoStartEnabled(bool enabled);

signals:
    void configChanged(const AppConfig& cfg);

private:
    explicit ConfigManager(QObject* parent = nullptr);
    ~ConfigManager() override  = default;
    ConfigManager(const ConfigManager&) = delete;
    ConfigManager& operator=(const ConfigManager&) = delete;

    QString configFilePath() const;
    AppConfig m_config;
};
