#ifndef PIANOBOOSTER_RTMIDIOUTPORT_H
#define PIANOBOOSTER_RTMIDIOUTPORT_H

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
#include "midi/imidioutport.h"
#include "midi/internal/midideviceslistener.h"

namespace PianoBooster {

/*!
 * \brief The RtMidiOutPort class implements muse::midi::IMidiOutPort using RtMidi.
 */
class RtMidiOutPort : public muse::midi::IMidiOutPort, public muse::async::Asyncable {
public:
    RtMidiOutPort() = default;
    ~RtMidiOutPort() override;

    void init();
    void deinit();

    muse::midi::MidiDeviceList availableDevices() const override;
    muse::async::Notification availableDevicesChanged() const override;

    muse::Ret connect(const muse::midi::MidiDeviceID &deviceID) override;
    void disconnect() override;
    bool isConnected() const override;
    muse::midi::MidiDeviceID deviceID() const override;
    muse::async::Notification deviceChanged() const override;

    bool supportsMIDI20Output() const override;
    muse::Ret sendEvent(const muse::midi::Event &e) override;

private:
    void ensureRtMidiInitialized() const;

    mutable std::recursive_mutex m_mutex;
    std::unique_ptr<RtMidiOut> m_midiOut;
    muse::midi::MidiDeviceID m_deviceID;
    muse::async::Notification m_deviceChanged;
    muse::async::Notification m_availableDevicesChanged;
    std::unique_ptr<muse::midi::MidiDevicesListener> m_devicesListener;
};

} // namespace PianoBooster

#endif // PIANOBOOSTER_RTMIDIOUTPORT_H
