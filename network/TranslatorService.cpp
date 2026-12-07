#include "TranslatorService.h"
#include "../core/ConfigManager.h"

#include <QNetworkRequest>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QUrl>
#include <QDebug>


TranslatorService::TranslatorService(QObject *parent)
{
    m_networkManager = new QNetworkAccessManager(this);

    m_timeoutTimer = new QTimer(this);
    m_timeoutTimer->setSingleShot(true);
    connect(m_timeoutTimer,&QTimer::timeout,this,&TranslatorService::onTimout);
}

TranslatorService::~TranslatorService()
{
    cancel();
}

void TranslatorService::translate(const QString &text,bool bypassCache)
{
    const QString trimmed = text.trimmed();
    if(trimmed.isEmpty()){
        emit translationError("选中的文本为空");
        return;
    }
    const AppConfig& cfg = ConfigManager::instance().config();
    const bool isLocalUrl = cfg.apiBaseUrl.contains("localhost") || cfg.apiBaseUrl.contains("127.0.0.1");
    if(cfg.apiKey.trimmed().isEmpty() && !isLocalUrl){
        emit translationError("请先在config.ini中配置有效的apikey");
        return;
    }
    const QString cacheKey = cfg.model + "|" + trimmed;
    if (!bypassCache && m_cache.contains(cacheKey)) {
        const QString cachedResult = *m_cache.object(cacheKey);
        cancel();
        // 异步触发信号，保持与真实网络请求一致的时序
        QTimer::singleShot(0, this, [this, cachedResult]() {
            emit translationStarted();
            emit translationDelta(cachedResult);
            emit translationFinished(cachedResult);
        });
        return;
    }
    //取消上一次的请求，如果没结束的话
    cancel();
    m_isCanceling = false;
    m_currentCacheKey = cacheKey;
    //构造OpenAI格式请求体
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
    payload["temperature"] = 0.3;

    QNetworkRequest request{QUrl(cfg.apiBaseUrl)};
    request.setHeader(QNetworkRequest::ContentTypeHeader,
                      "application/json");
    if(!cfg.apiBaseUrl.isEmpty()){
        request.setRawHeader("Authorization",
                             ("Bearer "+cfg.apiKey).toUtf8());
    }
    //禁用http缓冲
    request.setRawHeader("Accept","text/event-stream");
    m_currentReply = m_networkManager->post(request,QJsonDocument(payload).toJson(QJsonDocument::Compact));
    connect(m_currentReply,&QNetworkReply::readyRead,this,&TranslatorService::onReadyRead);
    connect(m_currentReply,&QNetworkReply::finished,this,&TranslatorService::onReplyFinished);

    m_timeoutTimer->start(cfg.timeoutMs);
    emit translationStarted();


}

void TranslatorService::cancel()
{
    m_timeoutTimer->stop();
    if(m_currentReply){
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

void TranslatorService::onReadyRead()
{
    if(!m_currentReply || m_isCanceling){
        return;
    }
    //只要服务器有数据返回，就重置空闲超时定时器
    m_timeoutTimer->start(ConfigManager::instance().config().timeoutMs);
    m_sseBuffer.append(m_currentReply->readAll());
    //如果HTTP错误状态，先留着buffer，等待在finish时候统一解析错误
    const int statusCode = m_currentReply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if(statusCode>=400){
        return;
    }
    //按行切分SSE数据流

    for(;;){
        int newlineIdx = m_sseBuffer.indexOf('\n');
        if(newlineIdx == -1){
            break;
        }
        QByteArray line = m_sseBuffer.left(newlineIdx).trimmed();
        m_sseBuffer.remove(0,newlineIdx+1);

        if(!line.isEmpty()){
            processSseLine(line);
        }
    }
}

void TranslatorService::onReplyFinished()
{
    m_timeoutTimer->stop();
    QNetworkReply* reply = m_currentReply;
    m_currentReply = nullptr;
    if(!reply) return;
    if(m_isCanceling || reply->error() == QNetworkReply::OperationCanceledError){
        reply->deleteLater();
        return;
    }
    m_sseBuffer.append(reply->readAll());

    const int statusCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if(reply->error() != QNetworkReply::NoError || statusCode>=400){
        QString errDetail = extractApiError(m_sseBuffer);
        QString msg = QString("请求失败 (HTTP %1): %2")
                          .arg(statusCode)
                          .arg(errDetail.isEmpty() ? reply->errorString() : errDetail);
        reply->deleteLater();
        emit translationError(msg);
        return;
    }
    // 处理 buffer 里可能没有末尾换行符的最后一行
    if (!m_sseBuffer.trimmed().isEmpty()) {
        processSseLine(m_sseBuffer.trimmed());
    }

    reply->deleteLater();
    if (!m_accumulatedText.trimmed().isEmpty() && !m_currentCacheKey.isEmpty()) {
        m_cache.insert(m_currentCacheKey, new QString(m_accumulatedText));
    }
    emit translationFinished(m_accumulatedText);

}

void TranslatorService::onTimout()
{
    if(!m_currentReply) return;
    qWarning()<<"[Translator] Request timeout";
    cancel();
    emit translationError("请求超时，请检测网络连接或者API地址是否可以使用");
}

QString TranslatorService::buildSystemPrompt() const
{
    return R"(你是一个精准、高效的桌面划词翻译助手。请遵循以下规则处理用户发来的文本：
1. 自动识别语言：若是外语（如英文、日文等），请翻译为地道流畅的简体中文；若是中文，请翻译为自然地道的英文。
2. 单词/短语模式：若输入仅是一个单词或简短词组，请输出：【音标(如有)】、常用词性及简明释义、1个简短双语例句。
3. 句子/段落模式：若输入是完整句子、段落或代码注释，请直接输出高质量译文，不要添加“翻译如下”、“这句话的意思是”等任何多余的寒暄或解释。)";
}

void TranslatorService::processSseLine(const QByteArray &line)
{
    //忽略SSE注释或非data行
    if(!line.startsWith("data:")){
        return;
    }
    QByteArray jsonBytes = line.mid(5).trimmed();
    if(jsonBytes == "[DONE]"){
        return;
    }
    QJsonParseError parseError;
    QJsonDocument doc = QJsonDocument::fromJson(jsonBytes,&parseError);
    if(parseError.error!=QJsonParseError::NoError || !doc.isObject()){
        qWarning() << "[Translator] SSE JSON parse error:" << parseError.errorString() << jsonBytes;
        return;
    }
    QJsonObject root = doc.object();
    QJsonArray choices = root["choices"].toArray();
    if(choices.isEmpty()) return;
    QJsonObject delta = choices[0].toObject()["delta"].toObject();
    if(delta.contains("content")&&delta["content"].isString()){
        QString chunk = delta["content"].toString();
        if(!chunk.isEmpty()){
            m_accumulatedText.append(chunk);
            emit translationDelta(chunk);
        }
    }
}

QString TranslatorService::extractApiError(const QByteArray &rawBody) const
{
    QJsonDocument doc = QJsonDocument::fromJson(rawBody);
    if (doc.isObject()) {
        QJsonObject obj = doc.object();
        if (obj.contains("error") && obj["error"].isObject()) {
            return obj["error"].toObject()["message"].toString();
        }
        if (obj.contains("message")) {
            return obj["message"].toString();
        }
    }
    return QString::fromUtf8(rawBody).left(200);
}
