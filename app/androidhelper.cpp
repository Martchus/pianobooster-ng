#include "androidhelper.h"

#include <QCoreApplication>

#ifdef Q_OS_ANDROID
#include <QJniEnvironment>
#include <QJniObject>
#endif

namespace PianoBooster {

namespace {
AndroidHelper::DownloadCallback s_downloadCallback;
}

/*!
 * \brief Returns whether Android-specific platform helpers are available.
 */
bool AndroidHelper::isAvailable()
{
#ifdef Q_OS_ANDROID
    return true;
#else
    return false;
#endif
}

/*!
 * \brief Queries available app-accessible storage directories via Android Context.
 */
QStringList AndroidHelper::getStorageDirectories()
{
    auto dirs = QStringList();
#ifdef Q_OS_ANDROID
    auto env = QJniEnvironment();
    const auto activity = QJniObject(QNativeInterface::QAndroidApplication::context());
    if (!activity.isValid()) {
        return dirs;
    }
    const auto dirArray = activity.callMethod<jobjectArray>("getStorageDirectories", "()[Ljava/lang/String;");
    if (!dirArray.isValid()) {
        return dirs;
    }
    const auto arrayObj = dirArray.object<jobjectArray>();
    const auto length = env->GetArrayLength(arrayObj);
    dirs.reserve(length);
    for (int i = 0; i != length; ++i) {
        dirs.append(QJniObject::fromLocalRef(env->GetObjectArrayElement(arrayObj, i)).toString());
    }
#endif
    return dirs;
}

/*!
 * \brief Initiates a download of the SoundFont file at \a url to \a destinationDir with \a fileName via Android DownloadManager.
 */
bool AndroidHelper::downloadSoundFont(const QString &url, const QString &destinationDir, const QString &fileName)
{
#ifdef Q_OS_ANDROID
    const auto activity = QJniObject(QNativeInterface::QAndroidApplication::context());
    if (!activity.isValid()) {
        return false;
    }
    return activity.callMethod<jboolean>("downloadSoundFont", "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)Z",
        QJniObject::fromString(url).object<jstring>(), QJniObject::fromString(destinationDir).object<jstring>(),
        QJniObject::fromString(fileName).object<jstring>());
#else
    Q_UNUSED(url)
    Q_UNUSED(destinationDir)
    Q_UNUSED(fileName)
    return false;
#endif
}

/*!
 * \brief Registers a callback to be notified when a SoundFont download completes.
 */
void AndroidHelper::setDownloadCallback(DownloadCallback callback)
{
    s_downloadCallback = std::move(callback);
}

/*!
 * \brief Dispatches completion of SoundFont download to the registered callback.
 */
void AndroidHelper::onDownloadCompleted(const QString &path, bool success, const QString &error)
{
    if (s_downloadCallback) {
        s_downloadCallback(path, success, error);
    }
}

} // namespace PianoBooster

#ifdef Q_OS_ANDROID
extern "C" JNIEXPORT void JNICALL Java_io_github_martchus_pianobooster_Activity_nativeOnSoundFontDownloadCompleted(
    JNIEnv *, jclass, jstring jPath, jboolean success, jstring jError)
{
    const auto path = QJniObject(jPath).toString();
    const auto error = QJniObject(jError).toString();
    const auto isSuccess = static_cast<bool>(success);

    if (auto *const app = QCoreApplication::instance()) {
        QMetaObject::invokeMethod(app, [path, isSuccess, error]() { PianoBooster::AndroidHelper::onDownloadCompleted(path, isSuccess, error); });
    }
}
#endif
