#include "rtmidioutport.h"

#include "global/translation.h"
#include "log.h"
#include "midi/midierrors.h"

namespace PianoBooster {

RtMidiOutPort::~RtMidiOutPort()
{
    deinit();
}

void RtMidiOutPort::init()
{
    ensureRtMidiInitialized();

    m_devicesListener = std::make_unique<muse::midi::MidiDevicesListener>();
    m_devicesListener->startWithCallback([this]() { return availableDevices(); });

    m_devicesListener->devicesChanged().onNotify(this, [this]() {
        auto connectedDeviceRemoved = true;
        const auto devices = availableDevices();
        for (const auto &device : devices) {
            if (m_deviceID == device.id) {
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

void RtMidiOutPort::deinit()
{
    m_devicesListener.reset();
    disconnect();

    const auto lock = std::lock_guard(m_mutex);
    m_midiOut.reset();
}

void RtMidiOutPort::ensureRtMidiInitialized() const
{
    if (!m_midiOut) {
        try {
            const_cast<RtMidiOutPort *>(this)->m_midiOut = std::make_unique<RtMidiOut>();
        } catch (const RtMidiError &err) {
            LOGE() << "Failed to initialize RtMidiOut: " << err.getMessage();
        }
    }
}

muse::midi::MidiDeviceList RtMidiOutPort::availableDevices() const
{
    const auto lock = std::lock_guard(m_mutex);
    ensureRtMidiInitialized();

    auto ret = muse::midi::MidiDeviceList();
    ret.push_back({ muse::midi::NONE_DEVICE_ID, muse::trc("midi", "No device") });

    if (!m_midiOut) {
        return ret;
    }

    try {
        const auto portCount = m_midiOut->getPortCount();
        for (auto i = 0u; i < portCount; ++i) {
            auto dev = muse::midi::MidiDevice();
            dev.name = m_midiOut->getPortName(i);
            dev.id = std::to_string(i) + ":" + dev.name;
            ret.push_back(std::move(dev));
        }
    } catch (const RtMidiError &err) {
        LOGE() << "Failed to query RtMidi output ports: " << err.getMessage();
    }

    return ret;
}

muse::async::Notification RtMidiOutPort::availableDevicesChanged() const
{
    return m_availableDevicesChanged;
}

muse::Ret RtMidiOutPort::connect(const muse::midi::MidiDeviceID &deviceID)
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
        if (!m_midiOut) {
            return muse::midi::make_ret(muse::midi::Err::MidiFailedConnect, "RtMidiOut not initialized");
        }

        try {
            const auto portCount = m_midiOut->getPortCount();
            auto targetPort = -1;
            auto matchedDeviceName = std::string();

            for (auto i = 0u; i < portCount; ++i) {
                auto name = m_midiOut->getPortName(i);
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

            if (m_midiOut->isPortOpen()) {
                m_midiOut->closePort();
            }

            m_midiOut->openPort(static_cast<unsigned int>(targetPort), "PianoBooster Output");
            m_deviceID = std::to_string(targetPort) + ":" + matchedDeviceName;
            deviceChanged = true;
            LOGI() << "Connected RtMidi output to " << m_deviceID;
        } catch (const RtMidiError &err) {
            LOGE() << "Failed to open RtMidi output port: " << err.getMessage();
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

void RtMidiOutPort::disconnect()
{
    auto deviceChanged = false;
    {
        const auto lock = std::lock_guard(m_mutex);
        if (m_midiOut && m_midiOut->isPortOpen()) {
            try {
                m_midiOut->closePort();
            } catch (const RtMidiError &err) {
                LOGW() << "Failed to close RtMidi output port: " << err.getMessage();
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

bool RtMidiOutPort::isConnected() const
{
    const auto lock = std::lock_guard(m_mutex);
    return m_midiOut && m_midiOut->isPortOpen();
}

muse::midi::MidiDeviceID RtMidiOutPort::deviceID() const
{
    const auto lock = std::lock_guard(m_mutex);
    return m_deviceID;
}

muse::async::Notification RtMidiOutPort::deviceChanged() const
{
    return m_deviceChanged;
}

bool RtMidiOutPort::supportsMIDI20Output() const
{
    return false;
}

muse::Ret RtMidiOutPort::sendEvent(const muse::midi::Event &e)
{
    if (!isConnected()) {
        return muse::midi::make_ret(muse::midi::Err::MidiNotConnected);
    }

    const auto events = e.toMIDI10();
    if (events.empty()) {
        return muse::Ret(true);
    }

    const auto lock = std::lock_guard(m_mutex);
    if (!m_midiOut || !m_midiOut->isPortOpen()) {
        return muse::midi::make_ret(muse::midi::Err::MidiNotConnected);
    }

    try {
        unsigned char bytesPackage[4];
        for (const auto &event : events) {
            const auto length = event.toMidi10Bytes(bytesPackage);
            if (length > 0) {
                m_midiOut->sendMessage(bytesPackage, length);
            }
        }
    } catch (const RtMidiError &err) {
        LOGW() << "Failed to send RtMidi message: " << err.getMessage();
        return muse::midi::make_ret(muse::midi::Err::MidiSendError, err.getMessage());
    }

    return muse::Ret(true);
}

} // namespace PianoBooster
