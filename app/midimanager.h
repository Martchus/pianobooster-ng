#ifndef PIANOBOOSTER_MIDIMANAGER_H
#define PIANOBOOSTER_MIDIMANAGER_H

#include <QObject>
#include <QStringList>

#include "async/asyncable.h"
#include "midi/imidiinport.h"

namespace PianoBooster {

/*!
 * \brief The MidiManager class discovers MIDI input hardware and dispatches note events.
 */
class MidiManager : public QObject, public muse::async::Asyncable {
    Q_OBJECT
    Q_PROPERTY(QStringList availableDevices READ availableDevices NOTIFY devicesChanged)
    Q_PROPERTY(QString currentDevice READ currentDevice WRITE setCurrentDevice NOTIFY currentDeviceChanged)
    Q_PROPERTY(bool isConnected READ isConnected NOTIFY connectionChanged)

public:
    explicit MidiManager(QObject *parent = nullptr);
    ~MidiManager() override;

    void init();

    QStringList availableDevices() const;
    QString currentDevice() const;
    void setCurrentDevice(const QString &deviceName);
    bool isConnected() const;

public Q_SLOTS:
    void refreshDevices();
    void connectDeviceByIndex(int index);
    void disconnectDevice();
    void playKeyboardNote(int pitch, int velocity, bool isPress);

Q_SIGNALS:
    void devicesChanged();
    void currentDeviceChanged();
    void connectionChanged();
    void notePlayed(int pitch, int velocity);
    void noteReleased(int pitch);

private:
    void handleMidiEvent(muse::midi::tick_t tick, const muse::midi::Event &event);

    std::shared_ptr<muse::midi::IMidiInPort> m_midiInPort;
    muse::midi::MidiDeviceList m_devices;
    QString m_currentDeviceName;
};

} // namespace PianoBooster

#endif // PIANOBOOSTER_MIDIMANAGER_H
