#pragma once

#include <QList>
#include <QMetaType>
#include <QString>

struct DefinitionItem {
    QString pos;      // 词性，如 n. / v. / adj.
    QString meaning;  // 释义内容
};

struct TranslationResult {
    QString mode;          // "word" | "sentence"
    QString langPair;      // 如 "EN → ZH"
    QString phonetic;      // 音标，如 "/ˌserənˈdɪpəti/"
    QString translation;   // 核心译文（复制按钮默认复制此内容）
    QList<DefinitionItem> definitions;
    QString exampleSrc;    // 原文例句
    QString exampleDst;    // 译文例句
    QString rawFallback;   // 未按标签输出时的降级纯文本
    bool fromCache = false;

    bool hasStructuredContent() const {
        return !mode.isEmpty() || !langPair.isEmpty() || !phonetic.isEmpty() ||
               !translation.isEmpty() || !definitions.isEmpty() ||
               !exampleSrc.isEmpty() || !exampleDst.isEmpty();
    }

    QString primaryText() const {
        if (!translation.trimmed().isEmpty()) {
            return translation.trimmed();
        }
        return rawFallback.trimmed();
    }

    bool isWordMode() const {
        return mode.compare(QStringLiteral("word"), Qt::CaseInsensitive) == 0 ||
               !phonetic.isEmpty() || !definitions.isEmpty() ||
               !exampleSrc.isEmpty() || !exampleDst.isEmpty();
    }
};

Q_DECLARE_METATYPE(TranslationResult)
