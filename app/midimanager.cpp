#include "midimanager.h"
#include "helpers.h"

#include <algorithm>
#include <cmath>

#include "global/modularity/ioc.h"
#include "midi/midievent.h"
#include "project/iprojectsession.h"
#include "notation/inotation.h"
#include "notation/inotationmidiinput.h"

#include <QDebug>

namespace PianoBooster {

namespace {
constexpr auto wrongNoteChannel = uint8_t(15);
constexpr auto harpsichordProgram = uint8_t(6);
}

MidiManager::MidiManager(const muse::modularity::ContextPtr &iocCtx, QObject *parent)
    : QObject(parent)
    , muse::Contextable(iocCtx)
{
}

MidiManager::~MidiManager()
{
    if (m_midiInPort && m_midiInPort->isConnected()) {
        m_midiInPort->disconnect();
    }
}

/*!
 * \brief Returns the singleton instance for QML.
 */
MidiManager *MidiManager::create(QQmlEngine *qmlEngine, QJSEngine *engine)
{
    return dataObjectFromProperty<MidiManager>(qmlEngine, engine);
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
        if (m_midiOutPort->isConnected()) {
            initWrongNoteChannel();
        }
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

    auto currentAvailable = false;
    for (const auto &dev : m_devices) {
        if (QString::fromStdString(dev.name) == m_currentDeviceName && dev.id != muse::midi::NONE_DEVICE_ID) {
            currentAvailable = true;
            break;
        }
    }

    const auto noneName = outputDeviceName(muse::midi::NONE_DEVICE_ID);
    const auto isNoDevice = m_currentDeviceName.isEmpty() || m_currentDeviceName == noneName;
    if (!m_currentDeviceName.isEmpty() && !currentAvailable && !isNoDevice) {
        connectNoDevice();
    } else if (isNoDevice && !m_preferredDeviceName.isEmpty() && m_preferredDeviceName != noneName) {
        for (auto i = std::size_t(0); i < m_devices.size(); ++i) {
            if (QString::fromStdString(m_devices[i].name) == m_preferredDeviceName && m_devices[i].id != muse::midi::NONE_DEVICE_ID) {
                connectDeviceByIndex(static_cast<int>(i));
                break;
            }
        }
    }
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
        m_preferredDeviceName = m_currentDeviceName;
        Q_EMIT currentDeviceChanged();
        Q_EMIT connectionChanged();
    } else {
        qWarning() << "Failed to connect to MIDI device:" << QString::fromStdString(dev.name);
    }
}

void MidiManager::connectNoDevice()
{
    for (auto i = std::size_t(0); i < m_devices.size(); ++i) {
        if (m_devices[i].id == muse::midi::NONE_DEVICE_ID) {
            connectDeviceByIndex(static_cast<int>(i));
            return;
        }
    }
    disconnectDevice();
}

void MidiManager::restoreInputDevice(const QString &deviceName)
{
    m_preferredDeviceName = deviceName;
    if (!deviceName.isEmpty()) {
        for (auto i = std::size_t(0); i < m_devices.size(); ++i) {
            if (QString::fromStdString(m_devices[i].name) == deviceName && m_devices[i].id != muse::midi::NONE_DEVICE_ID) {
                connectDeviceByIndex(static_cast<int>(i));
                return;
            }
        }
    }
    connectNoDevice();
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

bool MidiManager::isHarpsichordFeedbackEnabled() const
{
    return m_harpsichordFeedbackEnabled;
}

void MidiManager::setHarpsichordFeedbackEnabled(bool enabled)
{
    if (m_harpsichordFeedbackEnabled == enabled) {
        return;
    }
    m_harpsichordFeedbackEnabled = enabled;
    if (!m_harpsichordFeedbackEnabled) {
        stopAllWrongNotes();
    }
    Q_EMIT harpsichordFeedbackEnabledChanged();
}

void MidiManager::refreshOutputDevices()
{
    if (!m_midiOutPort) {
        return;
    }

    m_outputDevices = m_midiOutPort->availableDevices();
    updateCurrentOutputDevice();
    Q_EMIT outputDevicesChanged();

    auto currentAvailable = false;
    for (const auto &dev : m_outputDevices) {
        if (QString::fromStdString(dev.name) == m_currentOutputDeviceName && dev.id != muse::midi::NONE_DEVICE_ID) {
            currentAvailable = true;
            break;
        }
    }

    const auto noneName = outputDeviceName(muse::midi::NONE_DEVICE_ID);
    const auto isNoDevice = m_currentOutputDeviceName.isEmpty() || m_currentOutputDeviceName == noneName;
    if (!m_currentOutputDeviceName.isEmpty() && !currentAvailable && !isNoDevice) {
        connectNoOutputDevice();
    } else if (isNoDevice && !m_preferredOutputDeviceName.isEmpty() && m_preferredOutputDeviceName != noneName) {
        for (auto i = std::size_t(0); i < m_outputDevices.size(); ++i) {
            if (QString::fromStdString(m_outputDevices[i].name) == m_preferredOutputDeviceName && m_outputDevices[i].id != muse::midi::NONE_DEVICE_ID) {
                connectOutputDeviceByIndex(static_cast<int>(i));
                break;
            }
        }
    }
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
    m_preferredOutputDeviceName = QString::fromStdString(dev.name);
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
    } else {
        initWrongNoteChannel();
    }
}

void MidiManager::connectNoOutputDevice()
{
    for (auto i = std::size_t(0); i < m_outputDevices.size(); ++i) {
        if (m_outputDevices[i].id == muse::midi::NONE_DEVICE_ID) {
            connectOutputDeviceByIndex(static_cast<int>(i));
            return;
        }
    }
}

void MidiManager::restoreOutputDevice(const QString &deviceName)
{
    m_preferredOutputDeviceName = deviceName;
    if (!deviceName.isEmpty()) {
        for (auto i = std::size_t(0); i < m_outputDevices.size(); ++i) {
            if (QString::fromStdString(m_outputDevices[i].name) == deviceName && m_outputDevices[i].id != muse::midi::NONE_DEVICE_ID) {
                connectOutputDeviceByIndex(static_cast<int>(i));
                return;
            }
        }
    }
    connectNoOutputDevice();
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

/*!
 * \brief Plays a note triggered by the on-screen or PC keyboard, sounding the note and notifying conductor.
 */
void MidiManager::playKeyboardNote(int pitch, int velocity, bool isPress)
{
    const auto hasVelocity = isPress && velocity > 0;

    // Send MIDI event to connected MIDI output device if active
    if (m_midiOutPort && m_midiOutPort->isConnected()) {
        auto outVelocity = velocity;
        const auto gain = outputVelocityGain();
        if (gain != 1.0) {
            outVelocity = std::clamp(static_cast<int>(std::lround(velocity * gain)), 1, 127);
        }

        auto ev = muse::midi::Event(hasVelocity ? muse::midi::Event::Opcode::NoteOn : muse::midi::Event::Opcode::NoteOff,
                                    muse::midi::Event::MessageType::ChannelVoice10);
        ev.setChannel(0);
        ev.setNote(static_cast<uint8_t>(pitch));
        ev.setVelocity7(hasVelocity ? static_cast<uint8_t>(outVelocity) : 0);
        m_midiOutPort->sendEvent(ev);
    } else {
        // Sound note via notation's MIDI preview pipeline if local synth is active
        auto session = ioc()->resolve<mu::project::IProjectSession>("project");
        if (session && session->currentNotation()) {
            auto notation = session->currentNotation();
            if (notation->midiInput()) {
                auto ev = muse::midi::Event();
                ev.setMessageType(muse::midi::Event::MessageType::ChannelVoice10);
                ev.setOpcode(hasVelocity ? muse::midi::Event::Opcode::NoteOn : muse::midi::Event::Opcode::NoteOff);
                ev.setNote(static_cast<uint8_t>(pitch));
                ev.setVelocity7(hasVelocity ? static_cast<uint8_t>(velocity) : 0);
                notation->midiInput()->onMidiEventReceived(ev);
            }
        }
    }

    if (hasVelocity) {
        Q_EMIT notePlayed(pitch, velocity);
    } else {
        Q_EMIT noteReleased(pitch);
    }
}

/*!
 * \brief Maps a PC keyboard key code to a MIDI pitch (e.g. Qt::Key_A -> 60 for Middle C). Returns -1 if unmapped.
 */
int MidiManager::keyToPitch(int key)
{
    switch (key) {
    case Qt::Key_A:
        return 60; // C4
    case Qt::Key_W:
        return 61; // C#4
    case Qt::Key_S:
        return 62; // D4
    case Qt::Key_E:
        return 63; // D#4
    case Qt::Key_D:
        return 64; // E4
    case Qt::Key_F:
        return 65; // F4
    case Qt::Key_T:
        return 66; // F#4
    case Qt::Key_G:
        return 67; // G4
    case Qt::Key_Y:
        return 68; // G#4
    case Qt::Key_H:
        return 69; // A4
    case Qt::Key_U:
        return 70; // A#4
    case Qt::Key_J:
        return 71; // B4
    case Qt::Key_K:
        return 72; // C5
    case Qt::Key_O:
        return 73; // C#5
    case Qt::Key_L:
        return 74; // D5
    case Qt::Key_P:
        return 75; // D#5
    case Qt::Key_Semicolon:
        return 76; // E5
    default:
        return -1;
    }
}

/*!
 * \brief Plays or releases a note mapped from a PC keyboard key event. Returns true if the key was mapped.
 */
bool MidiManager::playKeyboardNoteByKey(int key, bool isPress)
{
    const auto pitch = keyToPitch(key);
    if (pitch == -1) {
        return false;
    }
    playKeyboardNote(pitch, isPress ? 100 : 0, isPress);
    return true;
}

/*!
 * \brief Configures the dedicated MIDI channel for wrong note feedback with the Harpsichord program.
 */
void MidiManager::initWrongNoteChannel()
{
    if (!m_midiOutPort || !m_midiOutPort->isConnected()) {
        return;
    }

    auto programChange = muse::midi::Event(muse::midi::Event::Opcode::ProgramChange, muse::midi::Event::MessageType::ChannelVoice10);
    programChange.setChannel(wrongNoteChannel);
    programChange.setProgram(harpsichordProgram);
    m_midiOutPort->sendEvent(programChange);

    auto volumeEvent = muse::midi::Event(muse::midi::Event::Opcode::ControlChange, muse::midi::Event::MessageType::ChannelVoice10);
    volumeEvent.setChannel(wrongNoteChannel);
    volumeEvent.setIndex(7); // Main Volume (CC#7)
    volumeEvent.setData(100);
    m_midiOutPort->sendEvent(volumeEvent);
}

/*!
 * \brief Plays or stops a Harpsichord note on the dedicated MIDI channel for a wrongly played note.
 */
void MidiManager::playWrongNote(int pitch, int velocity, bool isPress)
{
    if (!m_midiOutPort || !m_midiOutPort->isConnected()) {
        return;
    }

    if (isPress && !m_harpsichordFeedbackEnabled) {
        return;
    }

    if (isPress && velocity > 0) {
        initWrongNoteChannel();

        auto outVelocity = velocity;
        const auto gain = outputVelocityGain();
        if (gain != 1.0) {
            outVelocity = std::clamp(static_cast<int>(std::lround(velocity * gain)), 1, 127);
        }

        auto noteOn = muse::midi::Event(muse::midi::Event::Opcode::NoteOn, muse::midi::Event::MessageType::ChannelVoice10);
        noteOn.setChannel(wrongNoteChannel);
        noteOn.setNote(static_cast<uint8_t>(pitch));
        noteOn.setVelocity7(static_cast<uint8_t>(outVelocity));
        m_midiOutPort->sendEvent(noteOn);
    } else {
        auto noteOff = muse::midi::Event(muse::midi::Event::Opcode::NoteOff, muse::midi::Event::MessageType::ChannelVoice10);
        noteOff.setChannel(wrongNoteChannel);
        noteOff.setNote(static_cast<uint8_t>(pitch));
        noteOff.setVelocity7(0);
        m_midiOutPort->sendEvent(noteOff);
    }
}

/*!
 * \brief Handles wrong note played slot by outputting a Harpsichord note-on event.
 */
void MidiManager::onWrongNotePlayed(int pitch, int velocity)
{
    if (!m_harpsichordFeedbackEnabled) {
        return;
    }
    playWrongNote(pitch, velocity, true);
}

/*!
 * \brief Handles wrong note released slot by outputting a note-off event.
 */
void MidiManager::onWrongNoteReleased(int pitch)
{
    playWrongNote(pitch, 0, false);
}

/*!
 * \brief Stops all sounding notes on the wrong note channel and keyboard channel.
 */
void MidiManager::stopAllWrongNotes()
{
    if (!m_midiOutPort || !m_midiOutPort->isConnected()) {
        return;
    }

    auto allNotesOff = muse::midi::Event(muse::midi::Event::Opcode::ControlChange, muse::midi::Event::MessageType::ChannelVoice10);
    allNotesOff.setChannel(wrongNoteChannel);
    allNotesOff.setIndex(123); // CC#123 All Notes Off
    allNotesOff.setData(0);
    m_midiOutPort->sendEvent(allNotesOff);

    allNotesOff.setChannel(0);
    m_midiOutPort->sendEvent(allNotesOff);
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
