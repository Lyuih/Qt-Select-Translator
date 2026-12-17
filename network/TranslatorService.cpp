#include "TranslatorService.h"
#include "../core/ConfigManager.h"
#include "../core/LanguageCatalog.h"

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

bool TranslatorService::isSingleWordQuery(const QString& text) {
    const QString s = text.trimmed();
    if (s.isEmpty() || s.size() > 30) {
        return false;
    }

    // 只要包含空白字符（空格、换行、制表符），说明至少是多个词/短语/句子，一律走简洁译文模式
    for (const QChar ch : s) {
        if (ch.isSpace()) {
            return false;
        }
    }

    // 包含数字、常见标点或代码符号（如括号、下划线、冒号、点、斜杠等），一律走简洁译文模式
    static const QRegularExpression nonWordCharRe(
        QStringLiteral("[0-9_.,!?;:/\\\\()\\[\\]{}<>\"`~@#$%^&*+=|。，！？；：、（）【】《》“”‘’]"));
    if (nonWordCharRe.match(s).hasMatch()) {
        return false;
    }

    // 判断是否包含 CJK（中文、日文假名、韩文）字符
    bool hasCjk = false;
    for (const QChar ch : s) {
        const ushort u = ch.unicode();
        if ((u >= 0x4E00 && u <= 0x9FFF) || // 中日韩统一表意文字
            (u >= 0x3400 && u <= 0x4DBF) || // CJK 扩展 A
            (u >= 0x3040 && u <= 0x30FF) || // 日文平假名/片假名
            (u >= 0xAC00 && u <= 0xD7AF)) { // 韩文音节
            hasCjk = true;
            break;
        }
    }

    if (hasCjk) {
        // 中文/日文/韩文：仅 1~4 字纯词汇走词典模式，5 字及以上按短语/句子处理
        return s.size() <= 4;
    }

    // 英文及其他空格分词语言：无空格的单个单词（允许连字符/撇号如 cross-platform、don't）
    // 排除驼峰命名代码标识符（如 QNetworkAccessManager、setWidgetResizable）
    int upperTransitions = 0;
    for (int i = 1; i < s.size(); ++i) {
        if (s[i].isUpper() && s[i - 1].isLower()) {
            ++upperTransitions;
        }
    }
    if (upperTransitions >= 1) {
        return false;
    }

    return true;
}

TranslationResult TranslatorService::parseStructuredText(const QString& rawText, bool isFinal, bool allowWordDetails) {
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

    if (allowWordDetails) {
        res.phonetic = extractTagContent(cleaned, QStringLiteral("phonetic"), isFinal, &openFlag);
        anyTag |= openFlag;
        // 清理模型可能输出的 "无" / "N/A" / "None" 占位
        if (res.phonetic.compare(QStringLiteral("无"), Qt::CaseInsensitive) == 0 ||
            res.phonetic.compare(QStringLiteral("none"), Qt::CaseInsensitive) == 0 ||
            res.phonetic.compare(QStringLiteral("n/a"), Qt::CaseInsensitive) == 0) {
            res.phonetic.clear();
        }
    }

    res.translation = extractTagContent(cleaned, QStringLiteral("translation"), isFinal, &openFlag);
    anyTag |= openFlag;

    if (allowWordDetails) {
        const QString defsRaw = extractTagContent(cleaned, QStringLiteral("definitions"), isFinal, &openFlag);
        anyTag |= openFlag;
        res.definitions = parseDefinitions(defsRaw);

        res.exampleSrc = extractTagContent(cleaned, QStringLiteral("example_src"), isFinal, &openFlag);
        anyTag |= openFlag;

        res.exampleDst = extractTagContent(cleaned, QStringLiteral("example_dst"), isFinal, &openFlag);
        anyTag |= openFlag;
    } else {
        res.mode = QStringLiteral("sentence");
    }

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

    const QString sourceLang = cfg.sourceLanguage.trimmed().isEmpty()
                                   ? QStringLiteral("auto")
                                   : cfg.sourceLanguage.trimmed();
    const QString targetLang = cfg.targetLanguage.trimmed().isEmpty()
                                   ? QStringLiteral("auto")
                                   : cfg.targetLanguage.trimmed();
    const QString style = (cfg.translationStyle == QStringLiteral("spoken") ||
                           cfg.translationStyle == QStringLiteral("written"))
                              ? cfg.translationStyle
                              : QStringLiteral("standard");
    const QString cacheKey = cfg.model + "|" + sourceLang + "->" + targetLang + "|" + style + "|" + trimmed;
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
    m_currentIsWordMode = isSingleWordQuery(trimmed);

    // 构造 OpenAI Chat Completions 请求体
    QJsonObject sysMsg;
    sysMsg["role"] = "system";
    sysMsg["content"] = buildSystemPrompt(sourceLang, targetLang, style, m_currentIsWordMode);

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

    TranslationResult finalResult = parseStructuredText(m_accumulatedText, true, m_currentIsWordMode);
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

QString TranslatorService::buildSystemPrompt(const QString& sourceLanguage,
                                             const QString& targetLanguage,
                                             const QString& translationStyle,
                                             bool isWordMode) const {
    const bool srcAuto = LanguageCatalog::isAuto(sourceLanguage);
    const bool dstAuto = LanguageCatalog::isAuto(targetLanguage);
    const QString srcName = LanguageCatalog::promptNameFor(sourceLanguage);
    const QString dstName = LanguageCatalog::promptNameFor(targetLanguage);

    QString langRule;
    if (srcAuto && dstAuto) {
        langRule = QStringLiteral(
            "- 自动识别输入文本的源语言：若输入为中文，翻译为自然地道的英语；若输入为其他任意语言，翻译为地道流畅的简体中文。\n"
            "- 所有译文、词性释义及译文例句均使用最终目标语言书写。");
    } else if (srcAuto && !dstAuto) {
        langRule = QStringLiteral(
            "- 自动识别输入文本的源语言（支持世界上任意语言），并将其准确、地道地翻译为【%1】。\n"
            "- 所有 <translation>、<definitions> 释义以及 <example_dst> 必须使用【%1】书写，<example_src> 使用识别出的源语言书写。\n"
            "- 严格以【%1】作为目标语言输出，不要擅自改译成其他语言。")
            .arg(dstName);
    } else if (!srcAuto && !dstAuto) {
        langRule = QStringLiteral(
            "- 将输入的【%1】文本准确、地道地翻译为【%2】。\n"
            "- 所有 <translation>、<definitions> 释义以及 <example_dst> 必须使用【%2】书写，<example_src> 使用【%1】书写。\n"
            "- 严格遵守【%1】→【%2】的翻译方向，不要擅自改译成其他语言。")
            .arg(srcName, dstName);
    } else {
        // 源语言已指定，目标语言为智能模式
        const bool srcIsChinese =
            sourceLanguage.compare(QStringLiteral("zh-CN"), Qt::CaseInsensitive) == 0 ||
            sourceLanguage.compare(QStringLiteral("zh-TW"), Qt::CaseInsensitive) == 0 ||
            srcName.contains(QStringLiteral("中文")) ||
            srcName.contains(QStringLiteral("Chinese"), Qt::CaseInsensitive);
        const QString resolvedTarget = srcIsChinese
                                           ? QStringLiteral("英语 (English)")
                                           : QStringLiteral("简体中文 (Simplified Chinese)");
        langRule = QStringLiteral(
            "- 将输入的【%1】文本准确、地道地翻译为【%2】。\n"
            "- 所有 <translation>、<definitions> 释义以及 <example_dst> 必须使用【%2】书写，<example_src> 使用【%1】书写。")
            .arg(srcName, resolvedTarget);
    }

    QString styleRule;
    if (translationStyle == QStringLiteral("spoken")) {
        styleRule = QStringLiteral(
            "- 当前模式：【口语模式】——译文须自然地道、贴近母语者日常对话习惯，优先使用生动自然的口语表达与常见习语，避免生硬直译或刻板书面腔；词典模式下的释义与例句也优先体现日常口语用法。");
    } else if (translationStyle == QStringLiteral("written")) {
        styleRule = QStringLiteral(
            "- 当前模式：【书面语模式】——译文须正式、严谨、精炼、得体，符合文章、商务、学术或正式文档表达规范，避免俚语、口语缩写或随意措辞；词典模式下的释义与例句也优先体现正式书面用法。");
    } else {
        styleRule = QStringLiteral(
            "- 当前模式：【标准模式】——忠实原文语境与语气，译文自然准确、流畅易读。");
    }

    if (isWordMode) {
        return QStringLiteral(R"(你是一个精准、高效的桌面划词词典助手。用户发来的是一个单词/词汇，请严格按照以下 XML 标签格式输出，禁止输出任何标签之外的解释、寒暄或 Markdown 代码块标记：

语言规则：
%1

语体风格：
%2

输出格式（无音标或读音标注时省略 <phonetic> 标签）：
<mode>word</mode>
<lang>源语言代码 → 目标语言代码（如 EN → JA、FR → DE、ES → KO、ZH → AR 等）</lang>
<phonetic>源语言单词的音标或读音（如国际音标 /ˌserənˈdɪpəti/、日语假名/罗马音、拼音等）</phonetic>
<translation>最核心、简洁的目标语言译文</translation>
<definitions>
词性. 目标语言简明释义1（每行一条，词性用缩写如 n. v. adj. adv. phr.）
词性. 目标语言简明释义2（最多3条）
</definitions>
<example_src>1条简短自然的源语言例句</example_src>
<example_dst>该例句对应的目标语言译文</example_dst>)")
            .arg(langRule, styleRule);
    }

    return QStringLiteral(R"(你是一个精准、高效的桌面划词翻译助手。请将用户输入文本直接翻译为地道流畅的目标语言，严格仅输出以下 3 个 XML 标签，严禁输出音标、词性释义、例句或任何标签之外的解释、寒暄与 Markdown 代码块标记：

语言规则：
%1

语体风格：
%2

输出格式：
<mode>sentence</mode>
<lang>源语言代码 → 目标语言代码（如 EN → JA、FR → DE、ES → KO、ZH → AR 等）</lang>
<translation>地道流畅的目标语言完整译文</translation>)")
        .arg(langRule, styleRule);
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
            emit translationUpdated(parseStructuredText(m_accumulatedText, false, m_currentIsWordMode));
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
