#ifndef PIANOBOOSTER_ANDROIDHELPER_H
#define PIANOBOOSTER_ANDROIDHELPER_H

#include <QString>
#include <QStringList>
#include <functional>

namespace PianoBooster {

class AndroidHelper {
public:
    using DownloadCallback = std::function<void(const QString &path, bool success, const QString &error)>;

    static bool isAvailable();
    static QStringList getStorageDirectories();
    static bool downloadSoundFont(const QString &url, const QString &destinationDir, const QString &fileName);
    static void setDownloadCallback(DownloadCallback callback);
    static void onDownloadCompleted(const QString &path, bool success, const QString &error);
};

} // namespace PianoBooster

#endif // PIANOBOOSTER_ANDROIDHELPER_H
