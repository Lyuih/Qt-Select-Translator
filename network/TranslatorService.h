#pragma once

#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QTimer>
#include <QByteArray>
#include <QCache>

class TranslatorService : public QObject{
    Q_OBJECT
public:
    explicit TranslatorService(QObject* parent = nullptr);
    ~TranslatorService() override;

    //发起翻译
    void translate(const QString& text, bool bypassCache = false);
    //取消当前正在进行的请求
    void cancel();
    bool isTranslating()const;
signals:
    void translationStarted();
    void translationDelta(const QString&deltaText); //增量
    void translationFinished(const QString&fullText); //完整译文
    void translationError(const QString&errorMessage); //错误提示
private slots:
    void onReadyRead();
    void onReplyFinished();
    void onTimout();
private:
    QString buildSystemPrompt() const;
    void processSseLine(const QByteArray&line);
    QString extractApiError(const QByteArray&rawBody) const;
    QNetworkAccessManager* m_networkManager = nullptr;
    QNetworkReply* m_currentReply = nullptr;
    QTimer* m_timeoutTimer = nullptr;

    QByteArray m_sseBuffer; //SSE 行缓冲
    QString m_accumulatedText; //积累的完整译文
    bool m_isCanceling = false;

    QCache<QString, QString> m_cache;
    QString m_currentCacheKey;
};
