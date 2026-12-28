#ifndef PIANOBOOSTER_RTMIDIINPORT_H
#define PIANOBOOSTER_RTMIDIINPORT_H

#include <memory>
#include <mutex>
#include <string>
#include <vector>

#if __has_include(<rtmidi/RtMidi.h>)
#include <rtmidi/RtMidi.h>
#else
#include <RtMidi.h>
#endif

#include "async/asyncable.h"
#include "midi/imidiinport.h"
#include "midi/internal/midideviceslistener.h"

namespace PianoBooster {

/*!
 * \brief The RtMidiInPort class implements muse::midi::IMidiInPort using RtMidi.
 */
class RtMidiInPort : public muse::midi::IMidiInPort, public muse::async::Asyncable {
public:
    RtMidiInPort() = default;
    ~RtMidiInPort() override;

    void init();
    void deinit();

    muse::midi::MidiDeviceList availableDevices() const override;
    muse::async::Notification availableDevicesChanged() const override;

    muse::Ret connect(const muse::midi::MidiDeviceID &deviceID) override;
    void disconnect() override;
    bool isConnected() const override;
    muse::midi::MidiDeviceID deviceID() const override;
    muse::async::Notification deviceChanged() const override;

    muse::async::Channel<muse::midi::tick_t, muse::midi::Event> eventReceived() const override;

private:
    void ensureRtMidiInitialized() const;
    static void midiCallback(double timeStamp, std::vector<unsigned char> *message, void *userData);
    void processMessage(double timeStamp, const std::vector<unsigned char> &message);

    mutable std::recursive_mutex m_mutex;
    std::unique_ptr<RtMidiIn> m_midiIn;
    muse::midi::MidiDeviceID m_deviceID;
    muse::async::Notification m_deviceChanged;
    muse::async::Notification m_availableDevicesChanged;
    std::unique_ptr<muse::midi::MidiDevicesListener> m_devicesListener;
    muse::async::Channel<muse::midi::tick_t, muse::midi::Event> m_eventReceived;
};

} // namespace PianoBooster

#endif // PIANOBOOSTER_RTMIDIINPORT_H
