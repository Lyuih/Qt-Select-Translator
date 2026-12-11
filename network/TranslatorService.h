#pragma once

#include <QByteArray>
#include <QCache>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QObject>
#include <QTimer>

#include "../core/TranslationResult.h"

class TranslatorService : public QObject {
    Q_OBJECT
public:
    explicit TranslatorService(QObject* parent = nullptr);
    ~TranslatorService() override;

    // 发起翻译
    void translate(const QString& text, bool bypassCache = false);
    // 取消当前正在进行的请求
    void cancel();
    bool isTranslating() const;

    // 解析结构化标签文本（支持流式半成品与纯文本降级）
    static TranslationResult parseStructuredText(const QString& rawText, bool isFinal);

signals:
    void translationStarted();
    void translationDelta(const QString& deltaText);
    void translationUpdated(const TranslationResult& result);
    void translationFinished(const TranslationResult& result);
    void translationError(const QString& errorMessage);

private slots:
    void onReadyRead();
    void onReplyFinished();
    void onTimeout();

private:
    QString buildSystemPrompt() const;
    void processSseLine(const QByteArray& line);
    QString extractApiError(const QByteArray& rawBody) const;

    QNetworkAccessManager* m_networkManager = nullptr;
    QNetworkReply* m_currentReply = nullptr;
    QTimer* m_timeoutTimer = nullptr;

    QByteArray m_sseBuffer;        // SSE 行缓冲
    QString m_accumulatedText;     // 积累的完整原始输出
    bool m_isCanceling = false;

    QCache<QString, TranslationResult> m_cache;
    QString m_currentCacheKey;
};
