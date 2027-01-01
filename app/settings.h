#ifndef PIANOBOOSTER_SETTINGS_H
#define PIANOBOOSTER_SETTINGS_H

#include <QObject>
#include <QPalette>
#include <QString>
#include <QStringList>
#include <QTimer>

#include <qqmlintegration.h>

#include <memory>

QT_FORWARD_DECLARE_CLASS(QSettings)
QT_FORWARD_DECLARE_CLASS(QQmlEngine)
QT_FORWARD_DECLARE_CLASS(QJSEngine)

#ifdef GUI_QTWIDGETS
namespace QtUtilities {
class QtSettings;
class SettingsDialog;
} // namespace QtUtilities
#endif

#include "global/async/asyncable.h"

namespace PianoBooster {

class Conductor;
class MidiManager;

class Settings : public QObject, public muse::async::Asyncable {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool keyboardVisible READ isKeyboardVisible WRITE setKeyboardVisible NOTIFY keyboardVisibleChanged)
    Q_PROPERTY(bool accuracyBoxVisible READ isAccuracyBoxVisible WRITE setAccuracyBoxVisible NOTIFY accuracyBoxVisibleChanged)
    Q_PROPERTY(QStringList recentFiles READ recentFiles NOTIFY recentFilesChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    Q_PROPERTY(bool hasError READ hasError NOTIFY errorMessageChanged)
    Q_PROPERTY(bool uiSettingsSupported READ isUiSettingsSupported CONSTANT)
    Q_PROPERTY(bool darkModeEnabled READ isDarkModeEnabled WRITE setDarkModeEnabled NOTIFY darkModeEnabledChanged)
    Q_PROPERTY(QString soundFontError READ soundFontError NOTIFY soundFontErrorChanged)
    Q_PROPERTY(bool hasSoundFontError READ hasSoundFontError NOTIFY soundFontErrorChanged)
    Q_PROPERTY(QString soundFontPath READ soundFontPath WRITE setSoundFontPath NOTIFY soundFontPathChanged)
    Q_PROPERTY(QString effectiveSoundFontPath READ effectiveSoundFontPath NOTIFY effectiveSoundFontPathChanged)
    Q_PROPERTY(QStringList availableSoundFonts READ availableSoundFonts NOTIFY availableSoundFontsChanged)
    Q_PROPERTY(QStringList storageDirectories READ storageDirectories NOTIFY storageDirectoriesChanged)
    Q_PROPERTY(bool canDeleteInstalledSoundFonts READ canDeleteInstalledSoundFonts NOTIFY canDeleteInstalledSoundFontsChanged)
    Q_PROPERTY(bool isDownloadSupported READ isDownloadSupported CONSTANT)
    Q_PROPERTY(bool isDownloading READ isDownloading NOTIFY isDownloadingChanged)

public:
#ifdef GUI_QTWIDGETS
    explicit Settings(
        Conductor *conductor, MidiManager *midiManager, std::unique_ptr<QtUtilities::QtSettings> qtSettings = {}, QObject *parent = nullptr);
#else
    explicit Settings(Conductor *conductor, MidiManager *midiManager, QObject *parent = nullptr);
#endif
    ~Settings() override;
    static Settings *create(QQmlEngine *qmlEngine, QJSEngine *engine);

    void setEngine(QQmlEngine *engine);
    bool isKeyboardVisible() const;
    void setKeyboardVisible(bool visible);
    bool isAccuracyBoxVisible() const;
    void setAccuracyBoxVisible(bool visible);
    const QStringList &recentFiles() const;
    const QString &errorMessage() const;
    bool hasError() const;
    bool isUiSettingsSupported() const;
    bool isDarkModeEnabled() const;
    void setDarkModeEnabled(bool darkModeEnabled);
    const QString &soundFontError() const;
    bool hasSoundFontError() const;
    void setSoundFontError(const QString &error);
    const QString &soundFontPath() const;
    void setSoundFontPath(const QString &path);
    const QString &effectiveSoundFontPath() const;
    const QStringList &availableSoundFonts() const;
    QStringList storageDirectories() const;
    bool canDeleteInstalledSoundFonts() const;
    bool isDownloadSupported() const;
    bool isDownloading() const;
    void applySoundFont();
    void handleSoundFontDownloadCompleted(const QString &path, bool success, const QString &error);

public Q_SLOTS:
    void restore();
    void save();
    void scheduleSave();
    void addRecentFile(const QString &filePath);
    void clearRecentFiles();
    void showUiSettingsDialog();
    void applyDarkmodeChange(const QPalette &palette);
    void applyDarkmodeChange(bool isDarkColorSchemeEnabled, bool isDarkPaletteEnabled);
    void setSoundFontFromFile(const QUrl &fileUrl);
    void refreshSoundFonts();
    void downloadSoundFont(const QString &destinationDir = QString());
    void deleteInstalledSoundFonts();

Q_SIGNALS:
    void keyboardVisibleChanged();
    void accuracyBoxVisibleChanged();
    void recentFilesChanged();
    void errorMessageChanged();
    void settingsError(const QString &errorMessage);
    void darkModeEnabledChanged(bool darkModeEnabled);
    void soundFontErrorChanged();
    void soundFontError(const QString &errorMessage);
    void soundFontPathChanged();
    void effectiveSoundFontPathChanged();
    void availableSoundFontsChanged();
    void storageDirectoriesChanged();
    void canDeleteInstalledSoundFontsChanged();
    void isDownloadingChanged();
    void retranslate();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void handleSettingsError(const QSettings &settings);

    Conductor *m_conductor;
    MidiManager *m_midiManager;
    QQmlEngine *m_engine = nullptr;
    QTimer m_saveTimer;
    QString m_errorMessage;
    QString m_soundFontError;
    QString m_soundFontPath;
    QString m_effectiveSoundFontPath;
    QStringList m_availableSoundFonts;
    QStringList m_storageDirectories;
    QStringList m_recentFiles;
    bool m_isDownloading = false;
    bool m_keyboardVisible = true;
    bool m_accuracyBoxVisible = true;
    bool m_restoring = false;
    bool m_intermediateSaves = false;
    bool m_darkModeEnabled = false;
    bool m_darkColorScheme = false;
    bool m_darkPalette = false;
#ifdef GUI_QTWIDGETS
    std::unique_ptr<QtUtilities::QtSettings> m_qtSettings;
    std::unique_ptr<QtUtilities::SettingsDialog> m_settingsDlg;
#endif
};

inline bool Settings::isDarkModeEnabled() const
{
    return m_darkModeEnabled;
}

inline void Settings::setDarkModeEnabled(bool darkModeEnabled)
{
    if (darkModeEnabled != m_darkModeEnabled) {
        emit darkModeEnabledChanged(m_darkModeEnabled = darkModeEnabled);
    }
}

} // namespace PianoBooster

#endif // PIANOBOOSTER_SETTINGS_H
