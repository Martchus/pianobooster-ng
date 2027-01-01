#include "settings.h"
#include "androidhelper.h"
#include "conductor.h"
#include "helpers.h"
#include "midimanager.h"
#include "soundfonthelper.h"

#include "audio/main/isoundfontcontroller.h"

#include "resources/config.h"
#include "resources/qtconfig.h"

#include <qtutilities/misc/desktoputils.h>
#include <qtutilities/resources/resources.h>

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QUrl>
#ifdef GUI_QTWIDGETS
#include <QMessageBox>
#include <qtutilities/settingsdialog/qtsettings.h>
#include <qtutilities/settingsdialog/settingsdialog.h>
#endif
#include <QQmlEngine>
#include <QSettings>

namespace PianoBooster {

/*!
 * \class Settings
 * \brief Coordinates loading, saving, and persistence of menu, toolbar, practice, and MIDI settings.
 */

#ifdef GUI_QTWIDGETS
/*!
 * \brief Constructs a new Settings instance managing the provided \a conductor, \a midiManager, and \a qtSettings.
 */
Settings::Settings(Conductor *conductor, MidiManager *midiManager, std::unique_ptr<QtUtilities::QtSettings> qtSettings, QObject *parent)
    : QObject(parent)
    , m_conductor(conductor)
    , m_midiManager(midiManager)
    , m_availableSoundFonts(discoverSoundFonts())
    , m_storageDirectories(availableStorageDirectories())
    , m_qtSettings(std::move(qtSettings))
{
    if (auto *const app = QCoreApplication::instance()) {
        if (auto *guiApp = qobject_cast<QGuiApplication *>(app)) {
            m_darkPalette = QT_UTILITIES_IS_PALETTE_DARK(guiApp->palette());
        }
        app->installEventFilter(this);
    }
#else
/*!
 * \brief Constructs a new Settings instance managing the provided \a conductor and \a midiManager.
 */
Settings::Settings(Conductor *conductor, MidiManager *midiManager, QObject *parent)
    : QObject(parent)
    , m_conductor(conductor)
    , m_midiManager(midiManager)
    , m_availableSoundFonts(discoverSoundFonts())
    , m_storageDirectories(availableStorageDirectories())
{
#endif
    m_saveTimer.setSingleShot(true);
    connect(&m_saveTimer, &QTimer::timeout, this, &Settings::save);

    if (m_conductor) {
        connect(m_conductor, &Conductor::playModeChanged, this, &Settings::scheduleSave);
        connect(m_conductor, &Conductor::practiceHandChanged, this, &Settings::scheduleSave);
        connect(m_conductor, &Conductor::viewModeChanged, this, &Settings::scheduleSave);
        connect(m_conductor, &Conductor::tempoMultiplierChanged, this, &Settings::scheduleSave);
        connect(m_conductor, &Conductor::followYouToleranceChanged, this, &Settings::scheduleSave);
        connect(m_conductor, &Conductor::fileOpened, this, &Settings::addRecentFile);
    }

    if (m_midiManager) {
        connect(m_midiManager, &MidiManager::currentDeviceChanged, this, &Settings::scheduleSave);
        connect(m_midiManager, &MidiManager::currentOutputDeviceChanged, this, &Settings::scheduleSave);
        connect(m_midiManager, &MidiManager::outputVelocityGainChanged, this, &Settings::scheduleSave);
        connect(m_midiManager, &MidiManager::harpsichordFeedbackEnabledChanged, this, &Settings::scheduleSave);
    }

    auto sfc = muse::modularity::globalIoc()->resolve<muse::audio::ISoundFontController>("audio");
    if (sfc) {
        sfc->soundFontsLoaded().onNotify(this, [this]() {
            if (m_conductor && m_conductor->hasScore()) {
                const auto wasPlaying = m_conductor->isPlaying();
                if (wasPlaying) {
                    m_conductor->stop();
                }
                m_conductor->reloadFile();
                if (wasPlaying) {
                    m_conductor->play();
                }
            }
        });
    }

    AndroidHelper::setDownloadCallback(
        [this](const QString &path, bool success, const QString &error) { handleSoundFontDownloadCompleted(path, success, error); });
}

/*!
 * \brief Destroys the Settings instance, ensuring any pending changes are saved.
 */
Settings::~Settings()
{
    AndroidHelper::setDownloadCallback(nullptr);
#ifdef GUI_QTWIDGETS
    m_settingsDlg.reset();
#endif
    if (m_saveTimer.isActive()) {
        save();
    }
}

/*!
 * \brief Returns the singleton instance for QML.
 */
Settings *Settings::create(QQmlEngine *qmlEngine, QJSEngine *engine)
{
    return dataObjectFromProperty<Settings>(qmlEngine, engine);
}

/*!
 * \brief Sets the QML engine for dynamic retranslation.
 */
void Settings::setEngine(QQmlEngine *engine)
{
    m_engine = engine;
}

/*!
 * \brief Returns whether the on-screen piano keyboard is visible.
 */
bool Settings::isKeyboardVisible() const
{
    return m_keyboardVisible;
}

/*!
 * \brief Sets whether the on-screen piano keyboard is visible.
 */
void Settings::setKeyboardVisible(bool visible)
{
    if (m_keyboardVisible == visible) {
        return;
    }
    m_keyboardVisible = visible;
    Q_EMIT keyboardVisibleChanged();
    scheduleSave();
}

/*!
 * \brief Returns whether the accuracy / rating box is visible.
 */
bool Settings::isAccuracyBoxVisible() const
{
    return m_accuracyBoxVisible;
}

/*!
 * \brief Sets whether the accuracy / rating box is visible.
 */
void Settings::setAccuracyBoxVisible(bool visible)
{
    if (m_accuracyBoxVisible == visible) {
        return;
    }
    m_accuracyBoxVisible = visible;
    Q_EMIT accuracyBoxVisibleChanged();
    scheduleSave();
}

/*!
 * \brief Returns the last error message from loading or saving settings, if any.
 */
const QString &Settings::errorMessage() const
{
    return m_errorMessage;
}

/*!
 * \brief Returns whether a settings error occurred.
 */
bool Settings::hasError() const
{
    return !m_errorMessage.isEmpty();
}

/*!
 * \brief Returns the current SoundFont error message, if any.
 */
const QString &Settings::soundFontError() const
{
    return m_soundFontError;
}

/*!
 * \brief Returns whether a SoundFont error occurred.
 */
bool Settings::hasSoundFontError() const
{
    return !m_soundFontError.isEmpty();
}

/*!
 * \brief Sets or clears the current SoundFont error message.
 */
void Settings::setSoundFontError(const QString &error)
{
    if (m_soundFontError == error) {
        return;
    }
    m_soundFontError = error;
    Q_EMIT soundFontErrorChanged();
    if (!m_soundFontError.isEmpty()) {
        Q_EMIT soundFontError(m_soundFontError);
    }
}

/*!
 * \brief Returns the user-configured SoundFont path, or empty for automatic default.
 */
const QString &Settings::soundFontPath() const
{
    return m_soundFontPath;
}

/*!
 * \brief Sets the user-configured SoundFont path and applies it.
 */
void Settings::setSoundFontPath(const QString &path)
{
    if (m_soundFontPath == path) {
        return;
    }
    m_soundFontPath = path;
    Q_EMIT soundFontPathChanged();
    scheduleSave();
    applySoundFont();
}

/*!
 * \brief Sets the user-configured SoundFont path from a local file \a fileUrl.
 */
void Settings::setSoundFontFromFile(const QUrl &fileUrl)
{
    const auto localPath = fileUrl.isLocalFile() ? fileUrl.toLocalFile() : fileUrl.toString();
    setSoundFontPath(localPath);
}

/*!
 * \brief Returns the currently active SoundFont file path.
 */
const QString &Settings::effectiveSoundFontPath() const
{
    return m_effectiveSoundFontPath;
}

/*!
 * \brief Returns the list of discovered SoundFont files.
 */
const QStringList &Settings::availableSoundFonts() const
{
    return m_availableSoundFonts;
}

/*!
 * \brief Re-scans search paths for available SoundFont files.
 */
void Settings::refreshSoundFonts()
{
    const auto soundFonts = discoverSoundFonts();
    if (m_availableSoundFonts != soundFonts) {
        m_availableSoundFonts = soundFonts;
        Q_EMIT availableSoundFontsChanged();
    }
    const auto dirs = availableStorageDirectories();
    if (m_storageDirectories != dirs) {
        m_storageDirectories = dirs;
        Q_EMIT storageDirectoriesChanged();
    }
    Q_EMIT canDeleteInstalledSoundFontsChanged();
    applySoundFont();
}

/*!
 * \brief Returns available writable storage directories for downloading/storing SoundFonts.
 */
QStringList Settings::storageDirectories() const
{
    return m_storageDirectories;
}

/*!
 * \brief Returns whether installed SoundFont files can be deleted from writable storage directories.
 */
bool Settings::canDeleteInstalledSoundFonts() const
{
    return hasInstalledSoundFontsInStorageDirs();
}

/*!
 * \brief Returns whether on-demand SoundFont downloading is supported on this platform.
 */
bool Settings::isDownloadSupported() const
{
    return AndroidHelper::isAvailable();
}

/*!
 * \brief Returns whether a SoundFont download is currently in progress.
 */
bool Settings::isDownloading() const
{
    return m_isDownloading;
}

/*!
 * \brief Initiates an on-demand download of MS Basic.sf3 into \a destinationDir.
 */
void Settings::downloadSoundFont(const QString &destinationDir)
{
    if (m_isDownloading) {
        return;
    }

    const auto targetDir = destinationDir.isEmpty() ? (m_storageDirectories.isEmpty() ? QString() : m_storageDirectories.first()) : destinationDir;

    if (targetDir.isEmpty()) {
        setSoundFontError(tr("No storage directory available for SoundFont download."));
        return;
    }

    static const auto downloadUrl = QStringLiteral("https://github.com/Martchus/MuseScore/raw/refs/heads/pianobooster/share/sound/MS%20Basic.sf3");

    if (AndroidHelper::downloadSoundFont(downloadUrl, targetDir, QStringLiteral("MS Basic.sf3"))) {
        m_isDownloading = true;
        Q_EMIT isDownloadingChanged();
    } else {
        setSoundFontError(tr("Unable to start SoundFont download."));
    }
}

/*!
 * \brief Deletes any SoundFonts installed in writable storage directories.
 */
void Settings::deleteInstalledSoundFonts()
{
    if (PianoBooster::deleteInstalledSoundFonts()) {
        refreshSoundFonts();
        Q_EMIT canDeleteInstalledSoundFontsChanged();
    }
}

/*!
 * \brief Handles completion of a SoundFont download.
 */
void Settings::handleSoundFontDownloadCompleted(const QString &path, bool success, const QString &error)
{
    m_isDownloading = false;
    Q_EMIT isDownloadingChanged();
    Q_EMIT canDeleteInstalledSoundFontsChanged();

    if (success) {
        refreshSoundFonts();
        setSoundFontPath(path);
        setSoundFontError(QString());
    } else {
        setSoundFontError(tr("Failed to download SoundFont: %1").arg(error.isEmpty() ? tr("Unknown error") : error));
    }
}

/*!
 * \brief Applies the configured or automatically discovered SoundFont to the audio synthesizer.
 */
void Settings::applySoundFont()
{
    auto sfc = muse::modularity::globalIoc()->resolve<muse::audio::ISoundFontController>("audio");
    if (!sfc) {
        return;
    }

    if (!m_soundFontPath.isEmpty() && !QFileInfo::exists(m_soundFontPath)) {
        const auto msg = tr("Configured SoundFont file does not exist: %1").arg(m_soundFontPath);
        setSoundFontError(msg);
        return;
    }

    const auto soundFont = findDefaultSoundFont(m_soundFontPath);
    if (!soundFont.isEmpty()) {
        auto uri = muse::audio::synth::SoundFontUri::fromLocalFile(soundFont.toStdString());
        sfc->loadSoundFont(uri);
        setSoundFontError(QString());
        if (m_effectiveSoundFontPath != soundFont) {
            m_effectiveSoundFontPath = soundFont;
            Q_EMIT effectiveSoundFontPathChanged();
        }
    } else {
        const auto msg = tr("No SoundFont file (*.sf2 or *.sf3) found. "
                            "Audio output through the internal synthesizer will be disabled. "
                            "You can still use external MIDI output or configure a SoundFont.");
        setSoundFontError(msg);
        if (!m_effectiveSoundFontPath.isEmpty()) {
            m_effectiveSoundFontPath.clear();
            Q_EMIT effectiveSoundFontPathChanged();
        }
    }
}

/*!
 * \brief Returns whether UI settings are supported.
 */
bool Settings::isUiSettingsSupported() const
{
#ifdef GUI_QTWIDGETS
    return true;
#else
    return false;
#endif
}

/*!
 * \brief Returns the list of up to 20 recently opened files.
 */
const QStringList &Settings::recentFiles() const
{
    return m_recentFiles;
}

/*!
 * \brief Adds the given \a filePath to the recent files list and moves it to the front.
 */
void Settings::addRecentFile(const QString &filePath)
{
    if (filePath.isEmpty()) {
        return;
    }
    const auto fileInfo = QFileInfo(filePath);
    const auto canonicalPath = fileInfo.canonicalFilePath();
    const auto normalizedPath = QDir::toNativeSeparators(canonicalPath.isEmpty() ? fileInfo.absoluteFilePath() : canonicalPath);

    m_recentFiles.removeAll(normalizedPath);
    m_recentFiles.prepend(normalizedPath);
    while (m_recentFiles.size() > 20) {
        m_recentFiles.removeLast();
    }
    Q_EMIT recentFilesChanged();
    save();
}

/*!
 * \brief Clears all entries from the recently opened files list.
 */
void Settings::clearRecentFiles()
{
    if (m_recentFiles.isEmpty()) {
        return;
    }
    m_recentFiles.clear();
    Q_EMIT recentFilesChanged();
    save();
}

/*!
 * \brief Shows the UI settings dialog.
 */
void Settings::showUiSettingsDialog()
{
#ifdef GUI_QTWIDGETS
    if (!m_settingsDlg) {
        m_settingsDlg = std::make_unique<QtUtilities::SettingsDialog>();
        m_settingsDlg->setAttribute(Qt::WA_QuitOnClose, false);
        if (m_qtSettings) {
            m_settingsDlg->setWindowTitle(tr("UI settings"));
            m_settingsDlg->setSingleCategory(m_qtSettings->category());
            connect(m_settingsDlg.get(), &QtUtilities::SettingsDialog::applied, this, [this] {
                m_qtSettings->apply();
                const auto settings = QtUtilities::getSettings(QStringLiteral(PROJECT_NAME));
                if (settings) {
                    m_qtSettings->save(*settings);
                }
                if (m_qtSettings->hasLocaleChanged()) {
                    QtUtilities::TranslationFiles::clearTranslationFiles();
                    LOAD_QT_TRANSLATIONS;
                    if (m_engine) {
                        m_engine->retranslate();
                    }
                }
            });
        }
    }
    if (m_settingsDlg->isHidden()) {
        m_settingsDlg->showNormal();
    } else {
        m_settingsDlg->activateWindow();
    }
#endif
}

void Settings::applyDarkmodeChange(const QPalette &palette)
{
    applyDarkmodeChange(m_darkColorScheme, QT_UTILITIES_IS_PALETTE_DARK(palette));
}

void Settings::applyDarkmodeChange(bool isDarkColorSchemeEnabled, bool isDarkPaletteEnabled)
{
    m_darkColorScheme = isDarkColorSchemeEnabled;
    m_darkPalette = isDarkPaletteEnabled;
    const auto isDarkmodeEnabled = m_darkColorScheme || m_darkPalette;
#ifdef GUI_QTWIDGETS
    m_qtSettings->reapplyDefaultIconTheme(isDarkmodeEnabled);
#endif
    if (isDarkmodeEnabled == m_darkModeEnabled) {
        return;
    }
    qDebug() << "Darkmode has changed: " << isDarkmodeEnabled;
    m_darkModeEnabled = isDarkmodeEnabled;
    emit darkModeEnabledChanged(isDarkmodeEnabled);
}

/*!
 * \brief Schedules a debounced save operation to avoid excessive disk writes.
 */
void Settings::scheduleSave()
{
    if (m_restoring || !m_intermediateSaves) {
        return;
    }
    m_saveTimer.start(5000);
}

/*!
 * \brief Restores all settings from persistent storage and applies them to the application.
 */
void Settings::restore()
{
    const auto s = QtUtilities::getSettings(QStringLiteral(PROJECT_NAME));
    if (!s) {
        return;
    }

    auto &settings = *s;
    m_restoring = true;

    // View settings
    settings.beginGroup(QStringLiteral("view"));
    setKeyboardVisible(settings.value(QStringLiteral("keyboardVisible"), true).toBool());
    setAccuracyBoxVisible(settings.value(QStringLiteral("accuracyBoxVisible"), true).toBool());
    if (m_conductor && settings.contains(QStringLiteral("viewMode"))) {
        m_conductor->setViewMode(settings.value(QStringLiteral("viewMode"), m_conductor->viewMode()).toInt());
    }
    settings.endGroup();

    // Practice settings
    if (m_conductor) {
        settings.beginGroup(QStringLiteral("practice"));
        m_conductor->setPlayMode(settings.value(QStringLiteral("playMode"), m_conductor->playMode()).toInt());
        m_conductor->setPracticeHand(settings.value(QStringLiteral("practiceHand"), m_conductor->practiceHand()).toInt());
        m_conductor->setTempoMultiplier(settings.value(QStringLiteral("tempoMultiplier"), m_conductor->tempoMultiplier()).toReal());
        if (settings.contains(QStringLiteral("followYouTolerance"))) {
            m_conductor->setFollowYouTolerance(settings.value(QStringLiteral("followYouTolerance"), m_conductor->followYouTolerance()).toInt());
        }
        settings.endGroup();
    }

    // MIDI settings
    if (m_midiManager) {
        settings.beginGroup(QStringLiteral("midi"));
        const auto inputDevice = settings.value(QStringLiteral("inputDevice")).toString();
        const auto outputDevice = settings.value(QStringLiteral("outputDevice")).toString();
        m_midiManager->restoreInputDevice(inputDevice);
        m_midiManager->restoreOutputDevice(outputDevice);
        if (settings.contains(QStringLiteral("outputVelocityGain"))) {
            m_midiManager->setOutputVelocityGain(settings.value(QStringLiteral("outputVelocityGain"), m_midiManager->outputVelocityGain()).toReal());
        }
        if (settings.contains(QStringLiteral("harpsichordFeedback"))) {
            m_midiManager->setHarpsichordFeedbackEnabled(
                settings.value(QStringLiteral("harpsichordFeedback"), m_midiManager->isHarpsichordFeedbackEnabled()).toBool());
        }
        settings.endGroup();
    }

    // Recent files
    settings.beginGroup(QStringLiteral("files"));
    m_recentFiles = settings.value(QStringLiteral("recentFiles")).toStringList();
    while (m_recentFiles.size() > 20) {
        m_recentFiles.removeLast();
    }
    settings.endGroup();
    Q_EMIT recentFilesChanged();

    // Audio / SoundFont settings
    settings.beginGroup(QStringLiteral("audio"));
    if (settings.contains(QStringLiteral("soundFontPath"))) {
        m_soundFontPath = settings.value(QStringLiteral("soundFontPath")).toString();
        Q_EMIT soundFontPathChanged();
    }
    applySoundFont();
    settings.endGroup();

    m_restoring = false;
    handleSettingsError(settings);
}

/*!
 * \brief Saves all current settings to persistent storage.
 */
void Settings::save()
{
    m_saveTimer.stop();

    const auto s = QtUtilities::getSettings(QStringLiteral(PROJECT_NAME));
    if (!s) {
        return;
    }

    auto &settings = *s;

    // View settings
    settings.beginGroup(QStringLiteral("view"));
    settings.setValue(QStringLiteral("keyboardVisible"), m_keyboardVisible);
    settings.setValue(QStringLiteral("accuracyBoxVisible"), m_accuracyBoxVisible);
    if (m_conductor) {
        settings.setValue(QStringLiteral("viewMode"), m_conductor->viewMode());
    }
    settings.endGroup();

    // Practice settings
    if (m_conductor) {
        settings.beginGroup(QStringLiteral("practice"));
        settings.setValue(QStringLiteral("playMode"), m_conductor->playMode());
        settings.setValue(QStringLiteral("practiceHand"), m_conductor->practiceHand());
        settings.setValue(QStringLiteral("tempoMultiplier"), m_conductor->tempoMultiplier());
        settings.setValue(QStringLiteral("followYouTolerance"), m_conductor->followYouTolerance());
        settings.endGroup();
    }

    // MIDI settings
    if (m_midiManager) {
        settings.beginGroup(QStringLiteral("midi"));
        settings.setValue(QStringLiteral("inputDevice"), m_midiManager->currentDevice());
        settings.setValue(QStringLiteral("outputDevice"), m_midiManager->currentOutputDevice());
        settings.setValue(QStringLiteral("outputVelocityGain"), m_midiManager->outputVelocityGain());
        settings.setValue(QStringLiteral("harpsichordFeedback"), m_midiManager->isHarpsichordFeedbackEnabled());
        settings.endGroup();
    }

    // Recent files
    settings.beginGroup(QStringLiteral("files"));
    settings.setValue(QStringLiteral("recentFiles"), m_recentFiles);
    settings.endGroup();

    // Audio / SoundFont settings
    settings.beginGroup(QStringLiteral("audio"));
    settings.setValue(QStringLiteral("soundFontPath"), m_soundFontPath);
    settings.endGroup();

#ifdef GUI_QTWIDGETS
    if (m_qtSettings) {
        m_qtSettings->save(settings);
    }
#endif

    QtUtilities::saveSettingsWithLogging(settings);
    handleSettingsError(settings);
}

/*!
 * \brief Checks the given \a settings for errors and notifies the user interface.
 */
void Settings::handleSettingsError(const QSettings &settings)
{
    const auto error = QtUtilities::errorMessageForSettings(settings);
    if (error == m_errorMessage) {
        return;
    }
    m_errorMessage = error;
    Q_EMIT errorMessageChanged();
    if (!m_errorMessage.isEmpty()) {
        Q_EMIT settingsError(m_errorMessage);
#ifdef GUI_QTWIDGETS
        if (QGuiApplication::allWindows().isEmpty() || QCoreApplication::closingDown()) {
            QMessageBox::critical(nullptr, QCoreApplication::applicationName(), m_errorMessage);
        }
#endif
    }
}

/*!
 * \brief Filters application events to detect palette and language changes.
 */
bool Settings::eventFilter(QObject *watched, QEvent *event)
{
    Q_UNUSED(watched)
    switch (event->type()) {
    case QEvent::ApplicationPaletteChange:
#ifndef QT_UTILITIES_DARK_MODE_FROM_COLOR_SCHEME
        if (auto *guiApp = qobject_cast<QGuiApplication *>(QCoreApplication::instance())) {
            applyDarkmodeChange(guiApp->palette());
        }
#endif
        break;
    case QEvent::LanguageChange:
        emit retranslate();
        break;
    default:;
    }
    return false;
}

} // namespace PianoBooster
