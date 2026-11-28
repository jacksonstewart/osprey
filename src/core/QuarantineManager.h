#pragma once

#include "TrustStore.h"
#include "Types.h"
#include <QString>

namespace osprey {

/**
 * Handles isolating suspicious files to a restricted quarantine directory (0600),
 * restoring them on user request, or permanently deleting them.
 */
class QuarantineManager {
public:
    explicit QuarantineManager(TrustStore &store, const QString &quarantineDir = QString());

    QString quarantineDir() const { return quarantineDir_; }

    bool quarantineFile(const Finding &finding, QuarantineEntry *outEntry = nullptr, QString *errorOut = nullptr);
    bool restoreFile(const QuarantineEntry &entry, QString *errorOut = nullptr);
    bool deleteQuarantined(const QuarantineEntry &entry, QString *errorOut = nullptr);

    static QString defaultQuarantineDir();

private:
    TrustStore &store_;
    QString quarantineDir_;
};

} // namespace osprey
