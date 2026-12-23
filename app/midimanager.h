#ifndef PIANOBOOSTER_MIDIMANAGER_H
#define PIANOBOOSTER_MIDIMANAGER_H

#include <QObject>
#include <QStringList>

#include "async/asyncable.h"
#include "global/modularity/ioc.h"
#include "midi/imidiinport.h"
#include "midi/imidioutport.h"
#include "midi/imidiconfiguration.h"

namespace PianoBooster {

/*!
 * \brief The MidiManager class discovers MIDI input/output hardware and dispatches note events.
 */
class MidiManager : public QObject, public muse::async::Asyncable, public muse::Contextable {
    Q_OBJECT
    Q_PROPERTY(QStringList availableDevices READ availableDevices NOTIFY devicesChanged)
    Q_PROPERTY(QString currentDevice READ currentDevice WRITE setCurrentDevice NOTIFY currentDeviceChanged)
    Q_PROPERTY(bool isConnected READ isConnected NOTIFY connectionChanged)
    Q_PROPERTY(QStringList availableOutputDevices READ availableOutputDevices NOTIFY outputDevicesChanged)
    Q_PROPERTY(QString currentOutputDevice READ currentOutputDevice WRITE setCurrentOutputDevice NOTIFY currentOutputDeviceChanged)
    Q_PROPERTY(bool isOutputConnected READ isOutputConnected NOTIFY outputConnectionChanged)
    Q_PROPERTY(qreal outputVelocityGain READ outputVelocityGain WRITE setOutputVelocityGain NOTIFY outputVelocityGainChanged)

public:
    explicit MidiManager(const muse::modularity::ContextPtr &iocCtx = nullptr, QObject *parent = nullptr);
    ~MidiManager() override;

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

public Q_SLOTS:
    void refreshDevices();
    void connectDeviceByIndex(int index);
    void disconnectDevice();
    void refreshOutputDevices();
    void connectOutputDeviceByIndex(int index);
    void playKeyboardNote(int pitch, int velocity, bool isPress);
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
    void notePlayed(int pitch, int velocity);
    void noteReleased(int pitch);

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
};

} // namespace PianoBooster

#endif // PIANOBOOSTER_MIDIMANAGER_H
