#include "soundfonthelper.h"
#include "androidhelper.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QSet>
#include <QStandardPaths>

#include <algorithm>

namespace PianoBooster {

/*!
 * \brief Returns the list of directories to search for soundfonts in descending priority order.
 *
 * Directories located next to the application binary are prioritized over user data directories and
 * system-wide soundfont directories, allowing local overrides.
 */
QStringList defaultSoundFontSearchDirectories()
{
    auto result = QStringList();
    auto seenDirs = QSet<QString>();

    auto addDir = [&](const QString &dirPath) {
        const auto canonical = QFileInfo(dirPath).canonicalFilePath();
        if (!canonical.isEmpty() && QDir(canonical).exists() && !seenDirs.contains(canonical)) {
            seenDirs.insert(canonical);
            result.append(canonical);
        }
    };

    // prioritize directories next to executable binary to allow overriding system fonts
    const auto appDir = QCoreApplication::applicationDirPath();
    if (!appDir.isEmpty()) {
        addDir(appDir + QStringLiteral("/soundfonts"));
        addDir(appDir + QStringLiteral("/sound"));
        addDir(appDir);
        addDir(appDir + QStringLiteral("/../soundfonts"));
        addDir(appDir + QStringLiteral("/../sound"));
        addDir(appDir + QStringLiteral("/../share/soundfonts"));
        addDir(appDir + QStringLiteral("/../share/sound"));
        addDir(appDir + QStringLiteral("/share/soundfonts"));
        addDir(appDir + QStringLiteral("/share/sound"));
    }

    // search user data directories
    for (const auto &loc : QStandardPaths::standardLocations(QStandardPaths::AppDataLocation)) {
        addDir(loc + QStringLiteral("/soundfonts"));
        addDir(loc + QStringLiteral("/sound"));
        addDir(loc);
    }
    for (const auto &loc : QStandardPaths::standardLocations(QStandardPaths::GenericDataLocation)) {
        addDir(loc + QStringLiteral("/soundfonts"));
        addDir(loc + QStringLiteral("/sounds/sf2"));
        addDir(loc + QStringLiteral("/sounds/sf3"));
        addDir(loc + QStringLiteral("/sound"));
    }

#ifdef PIANOBOOSTER_SOURCE_DIR
    // search source tree during development
    addDir(QStringLiteral(PIANOBOOSTER_SOURCE_DIR "/MuseScore/share/sound"));
#endif

    // search platform-specific system soundfont paths
#if (defined(Q_OS_LINUX) || defined(Q_OS_UNIX)) && !defined(Q_OS_MAC) && !defined(Q_OS_ANDROID)
    static const auto systemDirs = QStringList{
        QStringLiteral("/usr/share/soundfonts"),
        QStringLiteral("/usr/local/share/soundfonts"),
        QStringLiteral("/usr/share/sounds/sf2"),
        QStringLiteral("/usr/share/sounds/sf3"),
        QStringLiteral("/usr/share/sounds/soundfonts"),
    };
    for (const auto &dir : systemDirs) {
        addDir(dir);
    }

    // search for installed MuseScore directories (e.g. /usr/share/mscore-4.7/sound)
    const auto usrShare = QDir(QStringLiteral("/usr/share"));
    const auto mscoreDirs = usrShare.entryList(QStringList{ QStringLiteral("mscore-*") }, QDir::Dirs | QDir::NoDotAndDotDot);
    for (const auto &mscoreDir : mscoreDirs) {
        addDir(usrShare.filePath(mscoreDir) + QStringLiteral("/sound"));
    }
#elif defined(Q_OS_MAC)
    addDir(QStringLiteral("/Library/Audio/Sounds/Banks"));
    addDir(QDir::homePath() + QStringLiteral("/Library/Audio/Sounds/Banks"));
#endif

    return result;
}

/*!
 * \brief Discovers compatible SoundFont files (MS Basic.sf3) in search directories.
 *
 * MuseScore's playback profiles and instrument presets require MS Basic.sf3 for proper mapping;
 * generic SoundFonts often lack compatible presets and trigger incorrect instruments.
 */
QStringList discoverSoundFonts()
{
    static const auto targetFileNames = QStringList{
        QStringLiteral("MS Basic.sf3"),
        QStringLiteral("MS_Basic.sf3"),
    };

    auto discovered = QStringList();
    auto seenFiles = QSet<QString>();

    const auto searchDirs = defaultSoundFontSearchDirectories();
    for (const auto &dirPath : searchDirs) {
        const auto dir = QDir(dirPath);
        const auto entries = dir.entryInfoList(targetFileNames, QDir::Files | QDir::Readable, QDir::Name | QDir::IgnoreCase);

        for (const auto &info : entries) {
            const auto canonical = info.canonicalFilePath();
            if (!canonical.isEmpty() && !seenFiles.contains(canonical)) {
                seenFiles.insert(canonical);
                discovered.append(canonical);
            }
        }
    }

    return discovered;
}

/*!
 * \brief Finds the preferred SoundFont file to load.
 *
 * If \a configuredPath is provided and points to an existing file, it is returned. Otherwise,
 * searches known locations for the highest ranked available SoundFont file.
 */
QString findDefaultSoundFont(const QString &configuredPath)
{
    if (!configuredPath.isEmpty() && QFileInfo::exists(configuredPath)) {
        return QFileInfo(configuredPath).canonicalFilePath();
    }
    const auto soundFonts = discoverSoundFonts();
    return soundFonts.isEmpty() ? QString() : soundFonts.first();
}

/*!
 * \brief Returns writable directories suitable for downloading and storing SoundFonts.
 */
QStringList availableStorageDirectories()
{
    auto result = QStringList();
    auto seen = QSet<QString>();

    auto addDir = [&](const QString &dirPath) {
        if (!dirPath.isEmpty() && !seen.contains(dirPath)) {
            seen.insert(dirPath);
            result.append(dirPath);
        }
    };

    if (AndroidHelper::isAvailable()) {
        for (const auto &dir : AndroidHelper::getStorageDirectories()) {
            addDir(dir);
        }
    }

    const auto appData = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (!appData.isEmpty()) {
        addDir(appData + QStringLiteral("/soundfonts"));
        addDir(appData);
    }

    const auto genericData = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    if (!genericData.isEmpty()) {
        addDir(genericData + QStringLiteral("/soundfonts"));
    }

    return result;
}

/*!
 * \brief Deletes any installed SoundFonts in the app's writable storage directories.
 * \return True if at least one file was deleted.
 */
bool deleteInstalledSoundFonts()
{
    static const auto targetNames = QStringList{
        QStringLiteral("MS Basic.sf3"),
        QStringLiteral("MS_Basic.sf3"),
    };

    auto deletedAny = false;
    for (const auto &dirPath : availableStorageDirectories()) {
        const auto dir = QDir(dirPath);
        for (const auto &target : targetNames) {
            const auto filePath = dir.filePath(target);
            if (QFile::exists(filePath)) {
                if (QFile::remove(filePath)) {
                    deletedAny = true;
                }
            }
        }
    }
    return deletedAny;
}

/*!
 * \brief Checks if any SoundFont file is present in the app's writable storage directories.
 */
bool hasInstalledSoundFontsInStorageDirs()
{
    static const auto targetNames = QStringList{
        QStringLiteral("MS Basic.sf3"),
        QStringLiteral("MS_Basic.sf3"),
    };

    for (const auto &dirPath : availableStorageDirectories()) {
        const auto dir = QDir(dirPath);
        for (const auto &target : targetNames) {
            if (QFile::exists(dir.filePath(target))) {
                return true;
            }
        }
    }
    return false;
}

} // namespace PianoBooster
