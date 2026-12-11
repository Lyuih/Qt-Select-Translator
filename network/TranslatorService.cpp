#include "TranslatorService.h"
#include "../core/ConfigManager.h"

#include <QDebug>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QUrl>

namespace {

QString stripTrailingPartialTag(const QString& text) {
    const int lastLt = text.lastIndexOf('<');
    if (lastLt == -1) {
        return text;
    }
    const QString tail = text.mid(lastLt);
    // 如果 '<' 之后没有 '>' 且看起来像正在输出的标签开头，暂不展示尾部半截标签
    if (!tail.contains('>') && tail.size() <= 20) {
        static const QRegularExpression partialTagRe(QStringLiteral("^</?[a-zA-Z_]*$"));
        if (partialTagRe.match(tail).hasMatch()) {
            return text.left(lastLt);
        }
    }
    return text;
}

QString extractTagContent(const QString& raw, const QString& tagName, bool isFinal, bool* foundOpen = nullptr) {
    const QString openTag = QStringLiteral("<%1>").arg(tagName);
    const QString closeTag = QStringLiteral("</%1>").arg(tagName);

    const int openIdx = raw.indexOf(openTag);
    if (openIdx == -1) {
        if (foundOpen) *foundOpen = false;
        return {};
    }
    if (foundOpen) *foundOpen = true;

    const int contentStart = openIdx + openTag.size();
    const int closeIdx = raw.indexOf(closeTag, contentStart);
    if (closeIdx != -1) {
        return raw.mid(contentStart, closeIdx - contentStart).trimmed();
    }

    // 仍在流式输出该标签内容，防止下一个标签的开头或半截结束标签混入
    QString partial = raw.mid(contentStart);
    if (!isFinal) {
        partial = stripTrailingPartialTag(partial);
    }
    // 防止模型忘记写闭合标签时把后续已知标签一起吞进去
    static const QRegularExpression nextKnownTagRe(
        QStringLiteral("<(mode|lang|phonetic|translation|definitions|example_src|example_dst)>"));
    const auto match = nextKnownTagRe.match(partial);
    if (match.hasMatch()) {
        partial = partial.left(match.capturedStart());
    }
    return partial.trimmed();
}

QList<DefinitionItem> parseDefinitions(const QString& rawDefs) {
    QList<DefinitionItem> items;
    if (rawDefs.isEmpty()) {
        return items;
    }

    static const QRegularExpression bulletRe(QStringLiteral("^[-*•·]\\s*"));
    static const QRegularExpression posRe(
        QStringLiteral("^([a-zA-Z]{1,6}(?:/[a-zA-Z]{1,6})?\\.|phr\\.|idiom\\.|abbr\\.)\\s*(.+)$"));

    const QStringList lines = rawDefs.split('\n', Qt::SkipEmptyParts);
    for (QString line : lines) {
        line = line.trimmed();
        if (line.isEmpty()) continue;
        line.remove(bulletRe);
        if (line.isEmpty()) continue;

        DefinitionItem item;
        const auto m = posRe.match(line);
        if (m.hasMatch()) {
            item.pos = m.captured(1).trimmed();
            item.meaning = m.captured(2).trimmed();
        } else {
            item.meaning = line;
        }
        if (!item.meaning.isEmpty()) {
            items.append(item);
        }
    }
    return items;
}

} // namespace

TranslatorService::TranslatorService(QObject* parent)
    : QObject(parent), m_cache(100) {
    m_networkManager = new QNetworkAccessManager(this);

    m_timeoutTimer = new QTimer(this);
    m_timeoutTimer->setSingleShot(true);
    connect(m_timeoutTimer, &QTimer::timeout, this, &TranslatorService::onTimeout);
}

TranslatorService::~TranslatorService() {
    cancel();
}

TranslationResult TranslatorService::parseStructuredText(const QString& rawText, bool isFinal) {
    TranslationResult res;
    if (rawText.isEmpty()) {
        return res;
    }

    // 去除可能包裹的 ```xml ... ``` 代码围栏
    QString cleaned = rawText;
    if (cleaned.startsWith(QStringLiteral("```"))) {
        const int firstNewline = cleaned.indexOf('\n');
        if (firstNewline != -1) {
            cleaned = cleaned.mid(firstNewline + 1);
        }
        if (cleaned.endsWith(QStringLiteral("```"))) {
            cleaned.chop(3);
        }
    }

    bool anyTag = false;
    bool openFlag = false;

    res.mode = extractTagContent(cleaned, QStringLiteral("mode"), isFinal, &openFlag);
    anyTag |= openFlag;

    res.langPair = extractTagContent(cleaned, QStringLiteral("lang"), isFinal, &openFlag);
    anyTag |= openFlag;

    res.phonetic = extractTagContent(cleaned, QStringLiteral("phonetic"), isFinal, &openFlag);
    anyTag |= openFlag;
    // 清理模型可能输出的 "无" / "N/A" / "None" 占位
    if (res.phonetic.compare(QStringLiteral("无"), Qt::CaseInsensitive) == 0 ||
        res.phonetic.compare(QStringLiteral("none"), Qt::CaseInsensitive) == 0 ||
        res.phonetic.compare(QStringLiteral("n/a"), Qt::CaseInsensitive) == 0) {
        res.phonetic.clear();
    }

    res.translation = extractTagContent(cleaned, QStringLiteral("translation"), isFinal, &openFlag);
    anyTag |= openFlag;

    const QString defsRaw = extractTagContent(cleaned, QStringLiteral("definitions"), isFinal, &openFlag);
    anyTag |= openFlag;
    res.definitions = parseDefinitions(defsRaw);

    res.exampleSrc = extractTagContent(cleaned, QStringLiteral("example_src"), isFinal, &openFlag);
    anyTag |= openFlag;

    res.exampleDst = extractTagContent(cleaned, QStringLiteral("example_dst"), isFinal, &openFlag);
    anyTag |= openFlag;

    if (!anyTag) {
        const QString trimmed = cleaned.trimmed();
        // 流式刚开始时若正在输出首个标签（如 "<mo"），先等待避免闪烁
        if (!isFinal && trimmed.startsWith('<') && !trimmed.contains('>') && trimmed.size() < 20) {
            return res;
        }
        res.rawFallback = trimmed;
    }

    return res;
}

void TranslatorService::translate(const QString& text, bool bypassCache) {
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty()) {
        emit translationError("选中的文本为空");
        return;
    }

    const AppConfig& cfg = ConfigManager::instance().config();
    const bool isLocalUrl = cfg.apiBaseUrl.contains("localhost") || cfg.apiBaseUrl.contains("127.0.0.1");
    if (cfg.apiKey.trimmed().isEmpty() && !isLocalUrl) {
        emit translationError("请先在设置中配置有效的 API Key");
        return;
    }

    const QString cacheKey = cfg.model + "|" + trimmed;
    if (!bypassCache && m_cache.contains(cacheKey)) {
        TranslationResult cachedResult = *m_cache.object(cacheKey);
        cachedResult.fromCache = true;
        cancel();
        // 异步触发信号，保持与真实网络请求一致的时序
        QTimer::singleShot(0, this, [this, cachedResult]() {
            emit translationStarted();
            emit translationUpdated(cachedResult);
            emit translationFinished(cachedResult);
        });
        return;
    }

    // 取消上一次尚未结束的请求
    cancel();
    m_isCanceling = false;
    m_currentCacheKey = cacheKey;

    // 构造 OpenAI Chat Completions 请求体
    QJsonObject sysMsg;
    sysMsg["role"] = "system";
    sysMsg["content"] = buildSystemPrompt();

    QJsonObject userMsg;
    userMsg["role"] = "user";
    userMsg["content"] = trimmed;

    QJsonArray messages;
    messages.append(sysMsg);
    messages.append(userMsg);

    QJsonObject payload;
    payload["model"] = cfg.model;
    payload["messages"] = messages;
    payload["stream"] = true;
    payload["temperature"] = 0.2;

    QNetworkRequest request{QUrl(cfg.apiBaseUrl)};
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    if (!cfg.apiKey.trimmed().isEmpty()) {
        request.setRawHeader("Authorization", ("Bearer " + cfg.apiKey.trimmed()).toUtf8());
    }
    request.setRawHeader("Accept", "text/event-stream");

    m_currentReply = m_networkManager->post(request, QJsonDocument(payload).toJson(QJsonDocument::Compact));
    connect(m_currentReply, &QNetworkReply::readyRead, this, &TranslatorService::onReadyRead);
    connect(m_currentReply, &QNetworkReply::finished, this, &TranslatorService::onReplyFinished);

    m_timeoutTimer->start(cfg.timeoutMs);
    emit translationStarted();
}

void TranslatorService::cancel() {
    m_timeoutTimer->stop();
    if (m_currentReply) {
        m_isCanceling = true;
        m_currentReply->abort();
        m_currentReply->deleteLater();
        m_currentReply = nullptr;
    }
    m_sseBuffer.clear();
    m_accumulatedText.clear();
}

bool TranslatorService::isTranslating() const {
    return m_currentReply != nullptr;
}

void TranslatorService::onReadyRead() {
    if (!m_currentReply || m_isCanceling) {
        return;
    }
    // 只要服务器有数据返回，就重置空闲超时定时器
    m_timeoutTimer->start(ConfigManager::instance().config().timeoutMs);
    m_sseBuffer.append(m_currentReply->readAll());

    const int statusCode = m_currentReply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (statusCode >= 400) {
        return;
    }

    // 按行切分 SSE 数据流
    for (;;) {
        const int newlineIdx = m_sseBuffer.indexOf('\n');
        if (newlineIdx == -1) {
            break;
        }
        const QByteArray line = m_sseBuffer.left(newlineIdx).trimmed();
        m_sseBuffer.remove(0, newlineIdx + 1);

        if (!line.isEmpty()) {
            processSseLine(line);
        }
    }
}

void TranslatorService::onReplyFinished() {
    m_timeoutTimer->stop();
    QNetworkReply* reply = m_currentReply;
    m_currentReply = nullptr;
    if (!reply) return;

    if (m_isCanceling || reply->error() == QNetworkReply::OperationCanceledError) {
        reply->deleteLater();
        return;
    }

    m_sseBuffer.append(reply->readAll());

    const int statusCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (reply->error() != QNetworkReply::NoError || statusCode >= 400) {
        const QString errDetail = extractApiError(m_sseBuffer);
        const QString msg = QString("请求失败 (HTTP %1): %2")
                                .arg(statusCode)
                                .arg(errDetail.isEmpty() ? reply->errorString() : errDetail);
        reply->deleteLater();
        emit translationError(msg);
        return;
    }

    if (!m_sseBuffer.trimmed().isEmpty()) {
        processSseLine(m_sseBuffer.trimmed());
    }

    reply->deleteLater();

    TranslationResult finalResult = parseStructuredText(m_accumulatedText, true);
    if (!finalResult.primaryText().isEmpty() && !m_currentCacheKey.isEmpty()) {
        m_cache.insert(m_currentCacheKey, new TranslationResult(finalResult));
    }
    emit translationFinished(finalResult);
}

void TranslatorService::onTimeout() {
    if (!m_currentReply) return;
    qWarning() << "[Translator] Request timeout";
    cancel();
    emit translationError("请求超时，请检查网络连接或 API 地址是否可用");
}

QString TranslatorService::buildSystemPrompt() const {
    return QStringLiteral(R"(你是一个精准、高效的桌面划词翻译助手。请自动识别用户输入文本的语言和类型，并严格按照以下 XML 标签格式输出，禁止输出任何标签之外的解释、寒暄或 Markdown 代码块标记：

语言规则：
- 若输入为外语（如英文、日文、韩文等），翻译为地道流畅的简体中文。
- 若输入为中文，翻译为自然地道的英文。

输出格式：
1. 若输入是【单词或简短词组】，输出以下标签（无音标时省略 <phonetic> 标签）：
<mode>word</mode>
<lang>源语言代码 → 目标语言代码（如 EN → ZH 或 ZH → EN）</lang>
<phonetic>音标（如 /ˌserənˈdɪpəti/）</phonetic>
<translation>最核心、简洁的译文</translation>
<definitions>
词性. 简明释义1（每行一条，词性用缩写如 n. v. adj. adv. phr.）
词性. 简明释义2（最多3条）
</definitions>
<example_src>1条简短自然的原语言例句</example_src>
<example_dst>该例句对应的译文</example_dst>

2. 若输入是【完整句子、段落或代码注释】，仅输出以下3个标签：
<mode>sentence</mode>
<lang>源语言代码 → 目标语言代码（如 EN → ZH 或 ZH → EN）</lang>
<translation>地道流畅的完整译文</translation>)");
}

void TranslatorService::processSseLine(const QByteArray& line) {
    if (!line.startsWith("data:")) {
        return;
    }
    const QByteArray jsonBytes = line.mid(5).trimmed();
    if (jsonBytes == "[DONE]") {
        return;
    }

    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(jsonBytes, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        qWarning() << "[Translator] SSE JSON parse error:" << parseError.errorString() << jsonBytes;
        return;
    }

    const QJsonObject root = doc.object();
    const QJsonArray choices = root["choices"].toArray();
    if (choices.isEmpty()) return;

    const QJsonObject delta = choices[0].toObject()["delta"].toObject();
    if (delta.contains("content") && delta["content"].isString()) {
        const QString chunk = delta["content"].toString();
        if (!chunk.isEmpty()) {
            m_accumulatedText.append(chunk);
            emit translationDelta(chunk);
            emit translationUpdated(parseStructuredText(m_accumulatedText, false));
        }
    }
}

QString TranslatorService::extractApiError(const QByteArray& rawBody) const {
    const QJsonDocument doc = QJsonDocument::fromJson(rawBody);
    if (doc.isObject()) {
        const QJsonObject obj = doc.object();
        if (obj.contains("error") && obj["error"].isObject()) {
            return obj["error"].toObject()["message"].toString();
        }
        if (obj.contains("message")) {
            return obj["message"].toString();
        }
    }
    return QString::fromUtf8(rawBody).left(200);
}
