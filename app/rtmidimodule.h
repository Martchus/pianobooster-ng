#ifndef PIANOBOOSTER_RTMIDIMODULE_H
#define PIANOBOOSTER_RTMIDIMODULE_H

#include <memory>

#include "modularity/imodulesetup.h"

namespace muse::midi {
class MidiConfiguration;
}

namespace PianoBooster {

class RtMidiInPort;
class RtMidiOutPort;

/*!
 * \brief The RtMidiModule class sets up the MIDI module using RtMidi.
 */
class RtMidiModule : public muse::modularity::IModuleSetup {
public:
    std::string moduleName() const override
    {
        return "midi";
    }

    void registerExports() override;
    void onInit(const muse::IApplication::RunMode &mode) override;
    void onDeinit() override;

private:
    std::shared_ptr<muse::midi::MidiConfiguration> m_configuration;
    std::shared_ptr<RtMidiOutPort> m_midiOutPort;
    std::shared_ptr<RtMidiInPort> m_midiInPort;
};

} // namespace PianoBooster

#endif // PIANOBOOSTER_RTMIDIMODULE_H
