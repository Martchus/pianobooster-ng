#ifndef PIANOBOOSTER_MSCORECOMPAT_H
#define PIANOBOOSTER_MSCORECOMPAT_H

#include <QString>
#include "global/logger.h"

namespace kors::logger {
inline Stream &operator<<(Stream &s, const QString &str)
{
    return s << str.toStdString();
}
} // namespace kors::logger

#endif // PIANOBOOSTER_MSCORECOMPAT_H
