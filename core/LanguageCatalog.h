#pragma once

#include <QList>
#include <QString>

struct LanguageOption {
    QString code;                 // 内部标识，如 "auto", "zh-CN", "en", "ja"
    QString displayName;          // 完整显示名，如 "日语 (日本語)"
    QString shortName;            // 紧凑显示名，如 "日语"
    QString promptName;           // 传给 AI 提示词的语言描述
    bool showInQuickMenu = false; // 是否显示在托盘/弹窗快捷菜单中
};

class LanguageCatalog {
public:
    static const QList<LanguageOption>& concreteLanguages() {
        static const QList<LanguageOption> kConcrete = {
            {QStringLiteral("zh-CN"), QStringLiteral("简体中文 (Simplified Chinese)"),  QStringLiteral("简体中文"), QStringLiteral("简体中文 (Simplified Chinese)"),  true},
            {QStringLiteral("zh-TW"), QStringLiteral("繁體中文 (Traditional Chinese)"), QStringLiteral("繁體中文"), QStringLiteral("繁體中文 (Traditional Chinese)"), true},
            {QStringLiteral("en"),    QStringLiteral("英语 (English)"),                 QStringLiteral("英语"),     QStringLiteral("英语 (English)"),                 true},
            {QStringLiteral("ja"),    QStringLiteral("日语 (日本語)"),                   QStringLiteral("日语"),     QStringLiteral("日语 (Japanese)"),                true},
            {QStringLiteral("ko"),    QStringLiteral("韩语 (한국어)"),                   QStringLiteral("韩语"),     QStringLiteral("韩语 (Korean)"),                  true},
            {QStringLiteral("fr"),    QStringLiteral("法语 (Français)"),                QStringLiteral("法语"),     QStringLiteral("法语 (French)"),                  true},
            {QStringLiteral("de"),    QStringLiteral("德语 (Deutsch)"),                 QStringLiteral("德语"),     QStringLiteral("德语 (German)"),                  true},
            {QStringLiteral("es"),    QStringLiteral("西班牙语 (Español)"),              QStringLiteral("西班牙语"), QStringLiteral("西班牙语 (Spanish)"),             true},
            {QStringLiteral("pt"),    QStringLiteral("葡萄牙语 (Português)"),            QStringLiteral("葡萄牙语"), QStringLiteral("葡萄牙语 (Portuguese)"),          true},
            {QStringLiteral("ru"),    QStringLiteral("俄语 (Русский)"),                 QStringLiteral("俄语"),     QStringLiteral("俄语 (Russian)"),                 true},
            {QStringLiteral("it"),    QStringLiteral("意大利语 (Italiano)"),             QStringLiteral("意大利语"), QStringLiteral("意大利语 (Italian)"),             true},
            {QStringLiteral("ar"),    QStringLiteral("阿拉伯语 (العربية)"),              QStringLiteral("阿拉伯语"), QStringLiteral("阿拉伯语 (Arabic)"),              true},
            {QStringLiteral("th"),    QStringLiteral("泰语 (ไทย)"),                     QStringLiteral("泰语"),     QStringLiteral("泰语 (Thai)"),                    true},
            {QStringLiteral("vi"),    QStringLiteral("越南语 (Tiếng Việt)"),             QStringLiteral("越南语"),   QStringLiteral("越南语 (Vietnamese)"),            true},
            {QStringLiteral("hi"),    QStringLiteral("印地语 (हिन्दी)"),                  QStringLiteral("印地语"),   QStringLiteral("印地语 (Hindi)"),                 false},
            {QStringLiteral("id"),    QStringLiteral("印度尼西亚语 (Bahasa Indonesia)"), QStringLiteral("印尼语"),   QStringLiteral("印度尼西亚语 (Indonesian)"),      false},
            {QStringLiteral("ms"),    QStringLiteral("马来语 (Bahasa Melayu)"),          QStringLiteral("马来语"),   QStringLiteral("马来语 (Malay)"),                 false},
            {QStringLiteral("tr"),    QStringLiteral("土耳其语 (Türkçe)"),               QStringLiteral("土耳其语"), QStringLiteral("土耳其语 (Turkish)"),             false},
            {QStringLiteral("nl"),    QStringLiteral("荷兰语 (Nederlands)"),             QStringLiteral("荷兰语"),   QStringLiteral("荷兰语 (Dutch)"),                 false},
            {QStringLiteral("pl"),    QStringLiteral("波兰语 (Polski)"),                 QStringLiteral("波兰语"),   QStringLiteral("波兰语 (Polish)"),                false},
            {QStringLiteral("uk"),    QStringLiteral("乌克兰语 (Українська)"),           QStringLiteral("乌克兰语"), QStringLiteral("乌克兰语 (Ukrainian)"),           false},
            {QStringLiteral("sv"),    QStringLiteral("瑞典语 (Svenska)"),                QStringLiteral("瑞典语"),   QStringLiteral("瑞典语 (Swedish)"),               false},
            {QStringLiteral("da"),    QStringLiteral("丹麦语 (Dansk)"),                  QStringLiteral("丹麦语"),   QStringLiteral("丹麦语 (Danish)"),                false},
            {QStringLiteral("no"),    QStringLiteral("挪威语 (Norsk)"),                  QStringLiteral("挪威语"),   QStringLiteral("挪威语 (Norwegian)"),             false},
            {QStringLiteral("fi"),    QStringLiteral("芬兰语 (Suomi)"),                  QStringLiteral("芬兰语"),   QStringLiteral("芬兰语 (Finnish)"),               false},
            {QStringLiteral("cs"),    QStringLiteral("捷克语 (Čeština)"),                QStringLiteral("捷克语"),   QStringLiteral("捷克语 (Czech)"),                 false},
            {QStringLiteral("sk"),    QStringLiteral("斯洛伐克语 (Slovenčina)"),         QStringLiteral("斯洛伐克语"), QStringLiteral("斯洛伐克语 (Slovak)"),          false},
            {QStringLiteral("el"),    QStringLiteral("希腊语 (Ελληνικά)"),               QStringLiteral("希腊语"),   QStringLiteral("希腊语 (Greek)"),                 false},
            {QStringLiteral("he"),    QStringLiteral("希伯来语 (עברית)"),                QStringLiteral("希伯来语"), QStringLiteral("希伯来语 (Hebrew)"),              false},
            {QStringLiteral("fa"),    QStringLiteral("波斯语 (فارسی)"),                  QStringLiteral("波斯语"),   QStringLiteral("波斯语 (Persian)"),               false},
            {QStringLiteral("bn"),    QStringLiteral("孟加拉语 (বাংলা)"),                QStringLiteral("孟加拉语"), QStringLiteral("孟加拉语 (Bengali)"),             false},
            {QStringLiteral("ur"),    QStringLiteral("乌尔都语 (اردو)"),                 QStringLiteral("乌尔都语"), QStringLiteral("乌尔都语 (Urdu)"),                false},
            {QStringLiteral("ta"),    QStringLiteral("泰米尔语 (தமிழ்)"),                QStringLiteral("泰米尔语"), QStringLiteral("泰米尔语 (Tamil)"),               false},
            {QStringLiteral("tl"),    QStringLiteral("菲律宾语 (Filipino)"),             QStringLiteral("菲律宾语"), QStringLiteral("菲律宾语 (Filipino)"),            false},
            {QStringLiteral("ro"),    QStringLiteral("罗马尼亚语 (Română)"),             QStringLiteral("罗马尼亚语"), QStringLiteral("罗马尼亚语 (Romanian)"),        false},
            {QStringLiteral("hu"),    QStringLiteral("匈牙利语 (Magyar)"),               QStringLiteral("匈牙利语"), QStringLiteral("匈牙利语 (Hungarian)"),           false},
            {QStringLiteral("bg"),    QStringLiteral("保加利亚语 (Български)"),          QStringLiteral("保加利亚语"), QStringLiteral("保加利亚语 (Bulgarian)"),       false},
            {QStringLiteral("hr"),    QStringLiteral("克罗地亚语 (Hrvatski)"),           QStringLiteral("克罗地亚语"), QStringLiteral("克罗地亚语 (Croatian)"),        false},
            {QStringLiteral("sr"),    QStringLiteral("塞尔维亚语 (Српски)"),             QStringLiteral("塞尔维亚语"), QStringLiteral("塞尔维亚语 (Serbian)"),         false},
            {QStringLiteral("sl"),    QStringLiteral("斯洛文尼亚语 (Slovenščina)"),      QStringLiteral("斯洛文尼亚语"), QStringLiteral("斯洛文尼亚语 (Slovenian)"),   false},
            {QStringLiteral("lt"),    QStringLiteral("立陶宛语 (Lietuvių)"),             QStringLiteral("立陶宛语"), QStringLiteral("立陶宛语 (Lithuanian)"),          false},
            {QStringLiteral("lv"),    QStringLiteral("拉脱维亚语 (Latviešu)"),           QStringLiteral("拉脱维亚语"), QStringLiteral("拉脱维亚语 (Latvian)"),         false},
            {QStringLiteral("et"),    QStringLiteral("爱沙尼亚语 (Eesti)"),              QStringLiteral("爱沙尼亚语"), QStringLiteral("爱沙尼亚语 (Estonian)"),        false},
            {QStringLiteral("ca"),    QStringLiteral("加泰罗尼亚语 (Català)"),           QStringLiteral("加泰罗尼亚语"), QStringLiteral("加泰罗尼亚语 (Catalan)"),     false},
            {QStringLiteral("is"),    QStringLiteral("冰岛语 (Íslenska)"),               QStringLiteral("冰岛语"),   QStringLiteral("冰岛语 (Icelandic)"),             false},
            {QStringLiteral("sw"),    QStringLiteral("斯瓦希里语 (Kiswahili)"),          QStringLiteral("斯瓦希里语"), QStringLiteral("斯瓦希里语 (Swahili)"),         false},
            {QStringLiteral("af"),    QStringLiteral("南非荷兰语 (Afrikaans)"),          QStringLiteral("南非荷兰语"), QStringLiteral("南非荷兰语 (Afrikaans)"),       false},
            {QStringLiteral("my"),    QStringLiteral("缅甸语 (မြန်မာ)"),                  QStringLiteral("缅甸语"),   QStringLiteral("缅甸语 (Burmese)"),               false},
            {QStringLiteral("km"),    QStringLiteral("高棉语 (ខ្មែរ)"),                   QStringLiteral("高棉语"),   QStringLiteral("高棉语 (Khmer)"),                 false},
            {QStringLiteral("lo"),    QStringLiteral("老挝语 (ລາວ)"),                    QStringLiteral("老挝语"),   QStringLiteral("老挝语 (Lao)"),                   false},
            {QStringLiteral("mn"),    QStringLiteral("蒙古语 (Монгол)"),                 QStringLiteral("蒙古语"),   QStringLiteral("蒙古语 (Mongolian)"),             false},
            {QStringLiteral("kk"),    QStringLiteral("哈萨克语 (Қазақша)"),              QStringLiteral("哈萨克语"), QStringLiteral("哈萨克语 (Kazakh)"),              false},
            {QStringLiteral("ne"),    QStringLiteral("尼泊尔语 (नेपाली)"),                QStringLiteral("尼泊尔语"), QStringLiteral("尼泊尔语 (Nepali)"),              false},
            {QStringLiteral("yue"),   QStringLiteral("粤语 (Cantonese)"),                QStringLiteral("粤语"),     QStringLiteral("粤语 (Cantonese)"),               false},
            {QStringLiteral("la"),    QStringLiteral("拉丁语 (Latina)"),                 QStringLiteral("拉丁语"),   QStringLiteral("拉丁语 (Latin)"),                 false},
            {QStringLiteral("eo"),    QStringLiteral("世界语 (Esperanto)"),              QStringLiteral("世界语"),   QStringLiteral("世界语 (Esperanto)"),             false},
        };
        return kConcrete;
    }

    static QList<LanguageOption> sourceLanguages() {
        QList<LanguageOption> list;
        list.reserve(concreteLanguages().size() + 1);
        list.append({QStringLiteral("auto"), QStringLiteral("自动检测 (Auto Detect)"), QStringLiteral("自动检测"), QStringLiteral("auto"), true});
        list.append(concreteLanguages());
        return list;
    }

    static QList<LanguageOption> targetLanguages() {
        QList<LanguageOption> list;
        list.reserve(concreteLanguages().size() + 1);
        list.append({QStringLiteral("auto"), QStringLiteral("智能 (中↔英)"), QStringLiteral("智能"), QStringLiteral("auto"), true});
        list.append(concreteLanguages());
        return list;
    }

    static bool isAuto(const QString& code) {
        const QString trimmed = code.trimmed();
        return trimmed.isEmpty() || trimmed.compare(QStringLiteral("auto"), Qt::CaseInsensitive) == 0;
    }

    static QString displayNameFor(const QString& code, bool isSource = false) {
        if (isAuto(code)) {
            return isSource ? QStringLiteral("自动检测 (Auto Detect)")
                            : QStringLiteral("智能 (中↔英)");
        }
        for (const auto& opt : concreteLanguages()) {
            if (opt.code.compare(code, Qt::CaseInsensitive) == 0 ||
                opt.displayName.compare(code, Qt::CaseInsensitive) == 0 ||
                opt.shortName.compare(code, Qt::CaseInsensitive) == 0) {
                return opt.displayName;
            }
        }
        return code.trimmed();
    }

    static QString shortNameFor(const QString& code, bool isSource = false) {
        if (isAuto(code)) {
            return isSource ? QStringLiteral("自动检测") : QStringLiteral("智能");
        }
        for (const auto& opt : concreteLanguages()) {
            if (opt.code.compare(code, Qt::CaseInsensitive) == 0 ||
                opt.displayName.compare(code, Qt::CaseInsensitive) == 0 ||
                opt.shortName.compare(code, Qt::CaseInsensitive) == 0) {
                return opt.shortName;
            }
        }
        QString label = code.trimmed();
        const int parenIdx = label.indexOf('(');
        if (parenIdx > 0) {
            label = label.left(parenIdx).trimmed();
        }
        return label;
    }

    static QString promptNameFor(const QString& code) {
        if (isAuto(code)) {
            return QStringLiteral("auto");
        }
        for (const auto& opt : concreteLanguages()) {
            if (opt.code.compare(code, Qt::CaseInsensitive) == 0 ||
                opt.displayName.compare(code, Qt::CaseInsensitive) == 0 ||
                opt.shortName.compare(code, Qt::CaseInsensitive) == 0) {
                return opt.promptName;
            }
        }
        // 支持用户手动输入任意小语种/方言名称（如 "文言文"、"Tibetan"、"Gaelic"）
        return code.trimmed();
    }

    static QString codeForInput(const QString& input, bool isSource = false) {
        const QString trimmed = input.trimmed();
        if (trimmed.isEmpty() ||
            trimmed.compare(QStringLiteral("auto"), Qt::CaseInsensitive) == 0 ||
            trimmed == QStringLiteral("自动检测") ||
            trimmed == QStringLiteral("自动检测 (Auto Detect)") ||
            trimmed == QStringLiteral("智能") ||
            trimmed == QStringLiteral("智能 (中↔英)") ||
            trimmed == QStringLiteral("自动 (中英互译)")) {
            return QStringLiteral("auto");
        }
        const auto list = isSource ? sourceLanguages() : targetLanguages();
        for (const auto& opt : list) {
            if (opt.code.compare(trimmed, Qt::CaseInsensitive) == 0 ||
                opt.displayName.compare(trimmed, Qt::CaseInsensitive) == 0 ||
                opt.shortName.compare(trimmed, Qt::CaseInsensitive) == 0) {
                return opt.code;
            }
        }
        return trimmed;
    }

    // 将 AI 返回的简写语言代码（如 "ZH" / "EN" / "JA"）规范化为目录中的代码
    static QString normalizeDetectedCode(const QString& tag) {
        const QString t = tag.trimmed().toLower();
        if (t.isEmpty()) return {};
        if (t == QStringLiteral("zh") || t == QStringLiteral("zh-cn") || t == QStringLiteral("chs") || t == QStringLiteral("cn")) {
            return QStringLiteral("zh-CN");
        }
        if (t == QStringLiteral("zh-tw") || t == QStringLiteral("zh-hk") || t == QStringLiteral("cht")) {
            return QStringLiteral("zh-TW");
        }
        if (t == QStringLiteral("jp")) {
            return QStringLiteral("ja");
        }
        if (t == QStringLiteral("kr")) {
            return QStringLiteral("ko");
        }
        for (const auto& opt : concreteLanguages()) {
            if (opt.code.compare(t, Qt::CaseInsensitive) == 0) {
                return opt.code;
            }
        }
        return tag.trimmed();
    }

    static QString styleDisplayName(const QString& style) {
        if (style == QStringLiteral("spoken")) {
            return QStringLiteral("口语 (日常自然)");
        }
        if (style == QStringLiteral("written")) {
            return QStringLiteral("书面语 (正式严谨)");
        }
        if (style == QStringLiteral("social")) {
            return QStringLiteral("社媒 (X/TikTok/YouTube 母语风)");
        }
        return QStringLiteral("标准 (默认)");
    }

    static QString styleShortName(const QString& style) {
        if (style == QStringLiteral("spoken")) {
            return QStringLiteral("口语");
        }
        if (style == QStringLiteral("written")) {
            return QStringLiteral("书面语");
        }
        if (style == QStringLiteral("social")) {
            return QStringLiteral("社媒");
        }
        return QStringLiteral("标准");
    }
};
