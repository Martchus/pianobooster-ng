#ifndef PIANOBOOSTER_SOUNDFONTHELPER_H
#define PIANOBOOSTER_SOUNDFONTHELPER_H

#include <QString>
#include <QStringList>

namespace PianoBooster {

QStringList defaultSoundFontSearchDirectories();
QStringList discoverSoundFonts();
QString findDefaultSoundFont(const QString &configuredPath = QString());
QStringList availableStorageDirectories();
bool deleteInstalledSoundFonts();
bool hasInstalledSoundFontsInStorageDirs();

} // namespace PianoBooster

#endif // PIANOBOOSTER_SOUNDFONTHELPER_H
