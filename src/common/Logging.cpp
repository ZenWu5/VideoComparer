#include "videocomparer/common/Logging.h"

#include <QDebug>

namespace videocomparer
{
void logInfo(const QString& message)
{
    qInfo().noquote() << "[VideoComparer]" << message;
}

void logWarning(const QString& message)
{
    qWarning().noquote() << "[VideoComparer]" << message;
}

void logError(const QString& message)
{
    qCritical().noquote() << "[VideoComparer]" << message;
}
}
