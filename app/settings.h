#ifndef PIANOBOOSTER_SETTINGS_H
#define PIANOBOOSTER_SETTINGS_H

#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <memory>
#include <qqmlintegration.h>

QT_FORWARD_DECLARE_CLASS(QSettings)
QT_FORWARD_DECLARE_CLASS(QQmlEngine)
QT_FORWARD_DECLARE_CLASS(QJSEngine)

#ifdef GUI_QTWIDGETS
namespace QtUtilities {
class QtSettings;
class SettingsDialog;
} // namespace QtUtilities
#endif

namespace PianoBooster {

class Conductor;
class MidiManager;

class Settings : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool keyboardVisible READ isKeyboardVisible WRITE setKeyboardVisible NOTIFY keyboardVisibleChanged)
    Q_PROPERTY(bool midiToolbarVisible READ isMidiToolbarVisible WRITE setMidiToolbarVisible NOTIFY midiToolbarVisibleChanged)
    Q_PROPERTY(QStringList recentFiles READ recentFiles NOTIFY recentFilesChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    Q_PROPERTY(bool hasError READ hasError NOTIFY errorMessageChanged)
    Q_PROPERTY(bool uiSettingsSupported READ isUiSettingsSupported CONSTANT)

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
    bool isMidiToolbarVisible() const;
    void setMidiToolbarVisible(bool visible);
    const QStringList &recentFiles() const;
    const QString &errorMessage() const;
    bool hasError() const;
    bool isUiSettingsSupported() const;

public Q_SLOTS:
    void restore();
    void save();
    void scheduleSave();
    void addRecentFile(const QString &filePath);
    void clearRecentFiles();
    void showUiSettingsDialog();

Q_SIGNALS:
    void keyboardVisibleChanged();
    void midiToolbarVisibleChanged();
    void recentFilesChanged();
    void errorMessageChanged();
    void settingsError(const QString &errorMessage);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void handleSettingsError(const QSettings &settings);

    Conductor *m_conductor;
    MidiManager *m_midiManager;
    QQmlEngine *m_engine = nullptr;
    QTimer m_saveTimer;
    QString m_errorMessage;
    QStringList m_recentFiles;
    bool m_keyboardVisible = true;
    bool m_midiToolbarVisible = true;
    bool m_restoring = false;
    bool m_intermediateSaves = false;
#ifdef GUI_QTWIDGETS
    std::unique_ptr<QtUtilities::QtSettings> m_qtSettings;
    std::unique_ptr<QtUtilities::SettingsDialog> m_settingsDlg;
#endif
};

} // namespace PianoBooster

#endif // PIANOBOOSTER_SETTINGS_H
