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
    } else {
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

    m_midiOutPort = muse::modularity::globalIoc()->resolve<muse::midi::IMidiOutPort>("midi");
    m_midiConfiguration = muse::modularity::globalIoc()->resolve<muse::midi::IMidiConfiguration>("midi");
    if (!m_midiOutPort || !m_midiConfiguration) {
        qWarning() << "MIDI output services could not be resolved from global IoC.";
    } else {
        m_midiOutPort->availableDevicesChanged().onNotify(this, [this]() {
            refreshOutputDevices();
        });

        m_midiOutPort->deviceChanged().onNotify(this, [this]() {
            updateCurrentOutputDevice();
        });

        m_midiConfiguration->midiOutputVelocityGainChanged().onReceive(this, [this](double) {
            Q_EMIT outputVelocityGainChanged();
        });

        refreshOutputDevices();
        Q_EMIT outputVelocityGainChanged();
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

QStringList MidiManager::availableOutputDevices() const
{
    auto result = QStringList();
    for (const auto &dev : m_outputDevices) {
        result.append(QString::fromStdString(dev.name));
    }
    return result;
}

QString MidiManager::currentOutputDevice() const
{
    return m_currentOutputDeviceName;
}

void MidiManager::setCurrentOutputDevice(const QString &deviceName)
{
    for (auto i = std::size_t(0); i < m_outputDevices.size(); ++i) {
        if (QString::fromStdString(m_outputDevices[i].name) == deviceName) {
            connectOutputDeviceByIndex(static_cast<int>(i));
            return;
        }
    }
}

bool MidiManager::isOutputConnected() const
{
    return m_midiOutPort && m_midiOutPort->isConnected();
}

qreal MidiManager::outputVelocityGain() const
{
    return m_midiConfiguration ? m_midiConfiguration->midiOutputVelocityGain() : 1.0;
}

void MidiManager::setOutputVelocityGain(qreal gain)
{
    if (m_midiConfiguration) {
        m_midiConfiguration->setMidiOutputVelocityGain(gain);
    }
}

void MidiManager::refreshOutputDevices()
{
    if (!m_midiOutPort) {
        return;
    }

    m_outputDevices = m_midiOutPort->availableDevices();
    updateCurrentOutputDevice();
    Q_EMIT outputDevicesChanged();
}

void MidiManager::connectOutputDeviceByIndex(int index)
{
    if (!m_midiOutPort || !m_midiConfiguration) {
        return;
    }

    auto idx = std::size_t(index);
    if (idx >= m_outputDevices.size()) {
        return;
    }

    const auto &dev = m_outputDevices[idx];
    m_midiConfiguration->setMidiOutputDeviceId(dev.id);
    if (dev.id == muse::midi::NONE_DEVICE_ID) {
        m_midiOutPort->disconnect();
        updateCurrentOutputDevice();
        return;
    }
    if (m_midiOutPort->deviceID() == dev.id) {
        return;
    }

    const auto ret = m_midiOutPort->connect(dev.id);
    if (!ret) {
        qWarning() << "Failed to connect to MIDI output device:" << QString::fromStdString(dev.name);
    }
}

void MidiManager::updateCurrentOutputDevice()
{
    auto name = outputDeviceName(m_midiOutPort ? m_midiOutPort->deviceID() : muse::midi::MidiDeviceID());
    if (name.isEmpty()) {
        name = outputDeviceName(muse::midi::NONE_DEVICE_ID);
    }
    if (name == m_currentOutputDeviceName) {
        return;
    }

    m_currentOutputDeviceName = name;
    Q_EMIT currentOutputDeviceChanged();
    Q_EMIT outputConnectionChanged();
}

QString MidiManager::outputDeviceName(const muse::midi::MidiDeviceID &deviceId) const
{
    for (const auto &dev : m_outputDevices) {
        if (dev.id == deviceId) {
            return QString::fromStdString(dev.name);
        }
    }
    return QString();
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
