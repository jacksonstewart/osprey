#pragma once

#include "Types.h"
#include <QByteArray>
#include <QList>
#include <QRegularExpression>
#include <QString>
#include <optional>

namespace osprey {

struct HeuristicRule {
    QString name;
    RiskLevel risk;
    QString explanation;
    QByteArray literalBytes;
    QRegularExpression regex;
    bool scriptsOnly = false;
};

/**
 * Lightweight C++ pattern & heuristic scanner (YARA-style rules + Linux behavioral checks).
 */
class HeuristicScanner {
public:
    HeuristicScanner();

    void addRule(const HeuristicRule &rule);
    int ruleCount() const { return rules_.size(); }

    std::optional<Finding> scanFile(const QString &filePath, const QString &sha256 = QString()) const;

private:
    static bool isLikelyScriptOrText(const QString &filePath, const QByteArray &sample);

    QList<HeuristicRule> rules_;
};

} // namespace osprey
