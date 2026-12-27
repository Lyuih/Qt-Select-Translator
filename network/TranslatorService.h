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
    static TranslationResult parseStructuredText(const QString& rawText, bool isFinal, bool allowWordDetails = true);
    // 本地判断输入是否为单个词（仅单个词启用词典模式，词组/标题/句子一律走简洁译文模式）
    static bool isSingleWordQuery(const QString& text);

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
    void onStreamEmitTimeout();

private:
    QString buildSystemPrompt(const QString& sourceLanguage,
                              const QString& targetLanguage,
                              const QString& translationStyle,
                              bool isWordMode) const;
    bool processSseLine(const QByteArray& line);
    QString extractApiError(const QByteArray& rawBody) const;

    QNetworkAccessManager* m_networkManager = nullptr;
    QNetworkReply* m_currentReply = nullptr;
    QTimer* m_timeoutTimer = nullptr;
    QTimer* m_streamEmitTimer = nullptr;

    QByteArray m_sseBuffer;        // SSE 行缓冲
    QString m_accumulatedText;     // 积累的完整原始输出
    bool m_isCanceling = false;
    bool m_currentIsWordMode = false;
    bool m_hasEmittedFirstUpdate = false;
    quint64 m_requestSeq = 0;

    QCache<QString, TranslationResult> m_cache; // 按 KB 计费，上限 2048 KB (2 MB)
    QString m_currentCacheKey;
};
