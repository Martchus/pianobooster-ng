#include "rtmidimodule.h"

#include "global/modularity/ioc.h"
#include "midi/internal/midiconfiguration.h"
#include "rtmidiinport.h"
#include "rtmidioutport.h"

namespace PianoBooster {

void RtMidiModule::registerExports()
{
    m_configuration = std::make_shared<muse::midi::MidiConfiguration>();
    m_midiOutPort = std::make_shared<RtMidiOutPort>();
    m_midiInPort = std::make_shared<RtMidiInPort>();

    muse::modularity::globalIoc()->registerExport<muse::midi::IMidiConfiguration>(moduleName(), m_configuration);
    muse::modularity::globalIoc()->registerExport<muse::midi::IMidiOutPort>(moduleName(), m_midiOutPort);
    muse::modularity::globalIoc()->registerExport<muse::midi::IMidiInPort>(moduleName(), m_midiInPort);
}

void RtMidiModule::onInit(const muse::IApplication::RunMode &mode)
{
    m_configuration->init();

    if (mode == muse::IApplication::RunMode::GuiApp) {
        m_midiOutPort->init();
        m_midiInPort->init();
    }
}

void RtMidiModule::onDeinit()
{
    m_midiOutPort->deinit();
    m_midiInPort->deinit();
}

} // namespace PianoBooster
