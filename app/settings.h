#ifndef PIANOBOOSTER_SETTINGS_H
#define PIANOBOOSTER_SETTINGS_H

#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <qqmlintegration.h>

QT_FORWARD_DECLARE_CLASS(QSettings)
QT_FORWARD_DECLARE_CLASS(QQmlEngine)
QT_FORWARD_DECLARE_CLASS(QJSEngine)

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

public:
    explicit Settings(Conductor *conductor, MidiManager *midiManager, QObject *parent = nullptr);
    ~Settings() override;
    static Settings *create(QQmlEngine *qmlEngine, QJSEngine *engine);

    bool isKeyboardVisible() const;
    void setKeyboardVisible(bool visible);
    bool isMidiToolbarVisible() const;
    void setMidiToolbarVisible(bool visible);
    const QStringList &recentFiles() const;
    const QString &errorMessage() const;
    bool hasError() const;

public Q_SLOTS:
    void restore();
    void save();
    void scheduleSave();
    void addRecentFile(const QString &filePath);
    void clearRecentFiles();

Q_SIGNALS:
    void keyboardVisibleChanged();
    void midiToolbarVisibleChanged();
    void recentFilesChanged();
    void errorMessageChanged();
    void settingsError(const QString &errorMessage);

private:
    void handleSettingsError(const QSettings &settings);

    Conductor *m_conductor;
    MidiManager *m_midiManager;
    QTimer m_saveTimer;
    QString m_errorMessage;
    QStringList m_recentFiles;
    bool m_keyboardVisible = true;
    bool m_midiToolbarVisible = true;
    bool m_restoring = false;
    bool m_intermediateSaves = false;
};

} // namespace PianoBooster

#endif // PIANOBOOSTER_SETTINGS_H
