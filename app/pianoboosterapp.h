#ifndef PIANOBOOSTER_APPLICATION_H
#define PIANOBOOSTER_APPLICATION_H

#include "./conductor.h"
#include "./midimanager.h"
#include "./settings.h"

#include <memory>
#include <QString>

#include "ui/internal/guiapplication.h"
#include "global/internal/cmdoptions.h"
#include "async/asyncable.h"

namespace PianoBooster {

class AppInfo;

/*!
 * \brief The PianoBoosterApp class initializes MuseScore subsystems and hosts the main application context.
 */
class PianoBoosterApp : public muse::ui::GuiApplication, public muse::async::Asyncable {
public:
    explicit PianoBoosterApp(const std::shared_ptr<muse::CmdOptions> &options);
    ~PianoBoosterApp() override;

    void initModules();
    void setInitialFile(const QString &filePath);

protected:
    QString mainWindowQmlPath(const QString &platform) const override;
    bool loadMainWindow(const muse::modularity::ContextPtr &ctxId) override;
    void doStartupScenario(const muse::modularity::ContextPtr &ctxId) override;

private:
    void registerSoundFonts();

    std::unique_ptr<Conductor> m_conductor;
    std::unique_ptr<MidiManager> m_midiManager;
    std::unique_ptr<AppInfo> m_appInfo;
    std::unique_ptr<Settings> m_settings;
    QString m_initialFilePath;
};

} // namespace PianoBooster

#endif // PIANOBOOSTER_APPLICATION_H
