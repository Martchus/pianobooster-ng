#ifndef PIANOBOOSTER_MIDIMANAGER_H
#define PIANOBOOSTER_MIDIMANAGER_H

#include <QObject>
#include <QStringList>
#include <qqmlintegration.h>

#include "async/asyncable.h"
#include "global/modularity/ioc.h"
#include "midi/imidiconfiguration.h"
#include "midi/imidiinport.h"
#include "midi/imidioutport.h"

QT_FORWARD_DECLARE_CLASS(QQmlEngine)
QT_FORWARD_DECLARE_CLASS(QJSEngine)

namespace PianoBooster {

/*!
 * \brief The MidiManager class discovers MIDI input/output hardware and dispatches note events.
 */
class MidiManager : public QObject, public muse::async::Asyncable, public muse::Contextable {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QStringList availableDevices READ availableDevices NOTIFY devicesChanged)
    Q_PROPERTY(QString currentDevice READ currentDevice WRITE setCurrentDevice NOTIFY currentDeviceChanged)
    Q_PROPERTY(bool isConnected READ isConnected NOTIFY connectionChanged)
    Q_PROPERTY(QStringList availableOutputDevices READ availableOutputDevices NOTIFY outputDevicesChanged)
    Q_PROPERTY(QString currentOutputDevice READ currentOutputDevice WRITE setCurrentOutputDevice NOTIFY currentOutputDeviceChanged)
    Q_PROPERTY(bool isOutputConnected READ isOutputConnected NOTIFY outputConnectionChanged)
    Q_PROPERTY(qreal outputVelocityGain READ outputVelocityGain WRITE setOutputVelocityGain NOTIFY outputVelocityGainChanged)
    Q_PROPERTY(bool harpsichordFeedbackEnabled READ isHarpsichordFeedbackEnabled WRITE setHarpsichordFeedbackEnabled NOTIFY
            harpsichordFeedbackEnabledChanged)

public:
    explicit MidiManager(const muse::modularity::ContextPtr &iocCtx, QObject *parent = nullptr);
    ~MidiManager() override;
    static MidiManager *create(QQmlEngine *qmlEngine, QJSEngine *engine);

    void init();

    QStringList availableDevices() const;
    QString currentDevice() const;
    void setCurrentDevice(const QString &deviceName);
    bool isConnected() const;
    QStringList availableOutputDevices() const;
    QString currentOutputDevice() const;
    void setCurrentOutputDevice(const QString &deviceName);
    bool isOutputConnected() const;
    qreal outputVelocityGain() const;
    void setOutputVelocityGain(qreal gain);
    bool isHarpsichordFeedbackEnabled() const;
    void setHarpsichordFeedbackEnabled(bool enabled);

    void restoreInputDevice(const QString &deviceName);
    void restoreOutputDevice(const QString &deviceName);

    Q_INVOKABLE static int keyToPitch(int key);

public Q_SLOTS:
    void refreshDevices();
    void connectDeviceByIndex(int index);
    void connectNoDevice();
    void disconnectDevice();
    void refreshOutputDevices();
    void connectOutputDeviceByIndex(int index);
    void connectNoOutputDevice();
    void playKeyboardNote(int pitch, int velocity, bool isPress);
    bool playKeyboardNoteByKey(int key, bool isPress = true);
    void playWrongNote(int pitch, int velocity, bool isPress);
    void onWrongNotePlayed(int pitch, int velocity);
    void onWrongNoteReleased(int pitch);
    void stopAllWrongNotes();

Q_SIGNALS:
    void devicesChanged();
    void currentDeviceChanged();
    void connectionChanged();
    void outputDevicesChanged();
    void currentOutputDeviceChanged();
    void outputConnectionChanged();
    void outputVelocityGainChanged();
    void harpsichordFeedbackEnabledChanged();
    void notePlayed(int pitch, int velocity);
    void noteReleased(int pitch);
    void activityOccurred();

private:
    void handleMidiEvent(muse::midi::tick_t tick, const muse::midi::Event &event);
    void updateCurrentOutputDevice();
    void initWrongNoteChannel();
    QString outputDeviceName(const muse::midi::MidiDeviceID &deviceId) const;

    muse::modularity::ModulesContextIoC *ioc() const
    {
        return muse::modularity::ioc(iocContext());
    }

    std::shared_ptr<muse::midi::IMidiInPort> m_midiInPort;
    std::shared_ptr<muse::midi::IMidiOutPort> m_midiOutPort;
    std::shared_ptr<muse::midi::IMidiConfiguration> m_midiConfiguration;
    muse::midi::MidiDeviceList m_devices;
    muse::midi::MidiDeviceList m_outputDevices;
    QString m_currentDeviceName;
    QString m_currentOutputDeviceName;
    QString m_preferredDeviceName;
    QString m_preferredOutputDeviceName;
    bool m_harpsichordFeedbackEnabled = true;
};

} // namespace PianoBooster

#endif // PIANOBOOSTER_MIDIMANAGER_H
