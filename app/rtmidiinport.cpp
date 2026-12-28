#include "rtmidiinport.h"

#include "global/translation.h"
#include "log.h"
#include "midi/midierrors.h"

namespace PianoBooster {

RtMidiInPort::~RtMidiInPort()
{
    deinit();
}

void RtMidiInPort::init()
{
    ensureRtMidiInitialized();

    m_devicesListener = std::make_unique<muse::midi::MidiDevicesListener>();
    m_devicesListener->startWithCallback([this]() { return availableDevices(); });

    m_devicesListener->devicesChanged().onNotify(this, [this]() {
        auto connectedDeviceRemoved = true;
        const auto devices = availableDevices();
        const auto currentId = deviceID();
        for (const auto &device : devices) {
            if (currentId == device.id) {
                connectedDeviceRemoved = false;
                break;
            }
        }

        if (connectedDeviceRemoved && isConnected()) {
            disconnect();
        }

        m_availableDevicesChanged.notify();
    });
}

void RtMidiInPort::deinit()
{
    m_devicesListener.reset();
    disconnect();

    const auto lock = std::lock_guard(m_mutex);
    m_midiIn.reset();
}

void RtMidiInPort::ensureRtMidiInitialized() const
{
    if (!m_midiIn) {
        try {
            const_cast<RtMidiInPort *>(this)->m_midiIn = std::make_unique<RtMidiIn>();
            const_cast<RtMidiInPort *>(this)->m_midiIn->ignoreTypes(false, false, false);
        } catch (const RtMidiError &err) {
            LOGE() << "Failed to initialize RtMidiIn: " << err.getMessage();
        }
    }
}

muse::midi::MidiDeviceList RtMidiInPort::availableDevices() const
{
    const auto lock = std::lock_guard(m_mutex);
    ensureRtMidiInitialized();

    auto ret = muse::midi::MidiDeviceList();
    ret.push_back({ muse::midi::NONE_DEVICE_ID, muse::trc("midi", "No device") });

    if (!m_midiIn) {
        return ret;
    }

    try {
        const auto portCount = m_midiIn->getPortCount();
        for (auto i = 0u; i < portCount; ++i) {
            auto dev = muse::midi::MidiDevice();
            dev.name = m_midiIn->getPortName(i);
            dev.id = std::to_string(i) + ":" + dev.name;
            ret.push_back(std::move(dev));
        }
    } catch (const RtMidiError &err) {
        LOGE() << "Failed to query RtMidi input ports: " << err.getMessage();
    }

    return ret;
}

muse::async::Notification RtMidiInPort::availableDevicesChanged() const
{
    return m_availableDevicesChanged;
}

muse::Ret RtMidiInPort::connect(const muse::midi::MidiDeviceID &deviceID)
{
    if (deviceID.empty() || deviceID == muse::midi::NONE_DEVICE_ID) {
        disconnect();
        return muse::Ret(true);
    }

    auto deviceChanged = false;
    auto errRet = muse::Ret(true);

    {
        const auto lock = std::lock_guard(m_mutex);
        ensureRtMidiInitialized();
        if (!m_midiIn) {
            return muse::midi::make_ret(muse::midi::Err::MidiFailedConnect, "RtMidiIn not initialized");
        }

        try {
            const auto portCount = m_midiIn->getPortCount();
            auto targetPort = -1;
            auto matchedDeviceName = std::string();

            for (auto i = 0u; i < portCount; ++i) {
                auto name = m_midiIn->getPortName(i);
                const auto candidateId = std::to_string(i) + ":" + name;
                if (candidateId == deviceID || name == deviceID) {
                    targetPort = static_cast<int>(i);
                    matchedDeviceName = std::move(name);
                    break;
                }
            }

            if (targetPort < 0) {
                return muse::midi::make_ret(muse::midi::Err::MidiInvalidDeviceID, "Device not found: " + deviceID);
            }

            if (m_midiIn->isPortOpen()) {
                m_midiIn->cancelCallback();
                m_midiIn->closePort();
            }

            m_midiIn->openPort(static_cast<unsigned int>(targetPort), "PianoBooster Input");
            m_midiIn->setCallback(&RtMidiInPort::midiCallback, this);
            m_deviceID = std::to_string(targetPort) + ":" + matchedDeviceName;
            deviceChanged = true;
            LOGI() << "Connected RtMidi input to " << m_deviceID;
        } catch (const RtMidiError &err) {
            LOGE() << "Failed to open RtMidi input port: " << err.getMessage();
            if (!m_deviceID.empty()) {
                m_deviceID.clear();
                deviceChanged = true;
            }
            errRet = muse::midi::make_ret(muse::midi::Err::MidiFailedConnect, err.getMessage());
        }
    }

    if (deviceChanged) {
        m_deviceChanged.notify();
    }
    return errRet;
}

void RtMidiInPort::disconnect()
{
    auto deviceChanged = false;
    {
        const auto lock = std::lock_guard(m_mutex);
        if (m_midiIn && m_midiIn->isPortOpen()) {
            try {
                m_midiIn->cancelCallback();
                m_midiIn->closePort();
            } catch (const RtMidiError &err) {
                LOGW() << "Failed to close RtMidi input port: " << err.getMessage();
            }
        }

        if (!m_deviceID.empty()) {
            m_deviceID.clear();
            deviceChanged = true;
        }
    }

    if (deviceChanged) {
        m_deviceChanged.notify();
    }
}

bool RtMidiInPort::isConnected() const
{
    const auto lock = std::lock_guard(m_mutex);
    return m_midiIn && m_midiIn->isPortOpen();
}

muse::midi::MidiDeviceID RtMidiInPort::deviceID() const
{
    const auto lock = std::lock_guard(m_mutex);
    return m_deviceID;
}

muse::async::Notification RtMidiInPort::deviceChanged() const
{
    return m_deviceChanged;
}

muse::async::Channel<muse::midi::tick_t, muse::midi::Event> RtMidiInPort::eventReceived() const
{
    return m_eventReceived;
}

void RtMidiInPort::midiCallback(double timeStamp, std::vector<unsigned char> *message, void *userData)
{
    if (!message || message->empty()) {
        return;
    }

    auto self = static_cast<RtMidiInPort *>(userData);
    self->processMessage(timeStamp, *message);
}

void RtMidiInPort::processMessage(double timeStamp, const std::vector<unsigned char> &message)
{
    if (message.empty()) {
        return;
    }

    const auto tick = static_cast<muse::midi::tick_t>(timeStamp * 1000.0);

    if (message[0] == 0xF0) {
        const auto events = muse::midi::Event::fromMidi10SysExBytes(message.data(), message.size());
        for (const auto &event : events) {
            m_eventReceived.send(tick, event);
        }
        return;
    }

    if (message.size() <= 3) {
        auto event = muse::midi::Event::fromMidi10Bytes(message.data(), message.size());
        auto midi20Event = event.toMIDI20();
        if (midi20Event) {
            m_eventReceived.send(tick, midi20Event);
        } else if (event) {
            m_eventReceived.send(tick, event);
        }
    }
}

} // namespace PianoBooster
