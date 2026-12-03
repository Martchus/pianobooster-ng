#include "midimanager.h"

#include "global/modularity/ioc.h"

#include <QDebug>

namespace PianoBooster {

MidiManager::MidiManager(QObject *parent)
    : QObject(parent)
{
}

MidiManager::~MidiManager()
{
    if (m_midiInPort && m_midiInPort->isConnected()) {
        m_midiInPort->disconnect();
    }
}

void MidiManager::init()
{
    m_midiInPort = muse::modularity::globalIoc()->resolve<muse::midi::IMidiInPort>("midi");
    if (!m_midiInPort) {
        qWarning() << "IMidiInPort service could not be resolved from global IoC.";
        return;
    }

    m_midiInPort->availableDevicesChanged().onNotify(this, [this]() {
        refreshDevices();
    });

    m_midiInPort->eventReceived().onReceive(this, [this](muse::midi::tick_t tick, const muse::midi::Event &event) {
        handleMidiEvent(tick, event);
    });

    refreshDevices();

    // Auto-connect first available device if present
    if (!m_devices.empty()) {
        connectDeviceByIndex(0);
    }
}

QStringList MidiManager::availableDevices() const
{
    auto result = QStringList();
    for (const auto &dev : m_devices) {
        result.append(QString::fromStdString(dev.name));
    }
    return result;
}

QString MidiManager::currentDevice() const
{
    return m_currentDeviceName;
}

void MidiManager::setCurrentDevice(const QString &deviceName)
{
    if (m_currentDeviceName == deviceName) {
        return;
    }

    for (auto i = std::size_t(0); i < m_devices.size(); ++i) {
        if (QString::fromStdString(m_devices[i].name) == deviceName) {
            connectDeviceByIndex(static_cast<int>(i));
            return;
        }
    }
}

bool MidiManager::isConnected() const
{
    return m_midiInPort && m_midiInPort->isConnected();
}

void MidiManager::refreshDevices()
{
    if (!m_midiInPort) {
        return;
    }

    m_devices = m_midiInPort->availableDevices();
    Q_EMIT devicesChanged();
}

void MidiManager::connectDeviceByIndex(int index)
{
    if (!m_midiInPort) {
        return;
    }

    auto idx = std::size_t(index);
    if (idx >= m_devices.size()) {
        return;
    }

    const auto &dev = m_devices[idx];
    auto ret = m_midiInPort->connect(dev.id);
    if (ret) {
        m_currentDeviceName = QString::fromStdString(dev.name);
        Q_EMIT currentDeviceChanged();
        Q_EMIT connectionChanged();
    } else {
        qWarning() << "Failed to connect to MIDI device:" << QString::fromStdString(dev.name);
    }
}

void MidiManager::disconnectDevice()
{
    if (!m_midiInPort) {
        return;
    }

    m_midiInPort->disconnect();
    m_currentDeviceName.clear();
    Q_EMIT currentDeviceChanged();
    Q_EMIT connectionChanged();
}

void MidiManager::playKeyboardNote(int pitch, int velocity, bool isPress)
{
    if (isPress && velocity > 0) {
        Q_EMIT notePlayed(pitch, velocity);
    } else {
        Q_EMIT noteReleased(pitch);
    }
}

void MidiManager::handleMidiEvent(muse::midi::tick_t tick, const muse::midi::Event &event)
{
    Q_UNUSED(tick)

    auto opcode = event.opcode();
    if (opcode == muse::midi::Event::Opcode::NoteOn) {
        auto note = int(event.note());
        auto velocity = int(event.velocity7());
        if (velocity > 0) {
            Q_EMIT notePlayed(note, velocity);
        } else {
            Q_EMIT noteReleased(note);
        }
    } else if (opcode == muse::midi::Event::Opcode::NoteOff) {
        auto note = int(event.note());
        Q_EMIT noteReleased(note);
    }
}

} // namespace PianoBooster
