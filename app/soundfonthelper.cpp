#include "soundfonthelper.h"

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
 * \brief Discovers all available SoundFont files (*.sf3 and *.sf2) in search directories.
 *
 * Files are ranked with well-known default General MIDI soundfonts preferred within each directory.
 */
QStringList discoverSoundFonts()
{
    static const auto preferredNames = QStringList{
        QStringLiteral("MS Basic.sf3"),
        QStringLiteral("FluidR3Mono_GM.sf3"),
        QStringLiteral("FluidR3_GM.sf3"),
        QStringLiteral("FluidR3_GM.sf2"),
        QStringLiteral("default.sf2"),
        QStringLiteral("default.sf3"),
        QStringLiteral("GeneralUser GS.sf2"),
        QStringLiteral("TimGM6mb.sf2"),
        QStringLiteral("FluidR3_GS.sf2"),
    };

    auto rankFile = [](const QFileInfo &info) -> qsizetype {
        const auto fileName = info.fileName();
        const auto idx = preferredNames.indexOf(fileName);
        if (idx >= 0) {
            return idx;
        }
        const auto suffix = info.suffix().toLower();
        if (suffix == QStringLiteral("sf3")) {
            return 100;
        }
        return 200;
    };

    auto discovered = QStringList();
    auto seenFiles = QSet<QString>();

    const auto searchDirs = defaultSoundFontSearchDirectories();
    for (const auto &dirPath : searchDirs) {
        const auto dir = QDir(dirPath);
        auto entries = dir.entryInfoList(
            QStringList{ QStringLiteral("*.sf3"), QStringLiteral("*.sf2") }, QDir::Files | QDir::Readable, QDir::Name | QDir::IgnoreCase);

        std::stable_sort(entries.begin(), entries.end(), [&](const QFileInfo &a, const QFileInfo &b) {
            const auto rankA = rankFile(a);
            const auto rankB = rankFile(b);
            if (rankA != rankB) {
                return rankA < rankB;
            }
            return a.fileName().localeAwareCompare(b.fileName()) < 0;
        });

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

} // namespace PianoBooster
