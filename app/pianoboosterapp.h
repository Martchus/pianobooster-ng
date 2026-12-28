#ifndef PIANOBOOSTER_APPLICATION_H
#define PIANOBOOSTER_APPLICATION_H

#include "./conductor.h"
#include "./midimanager.h"
#include "./settings.h"

#include <QString>

#include <memory>

#include "async/asyncable.h"
#include "global/internal/cmdoptions.h"
#include "ui/internal/guiapplication.h"

#ifdef GUI_QTWIDGETS
namespace QtUtilities {
class QtSettings;
}
#endif

namespace PianoBooster {

class ActivityNotifier;
class AppInfo;

enum class QuickGuiMode {
    Desktop,
    App,
};

/*!
 * \brief The PianoBoosterApp class initializes MuseScore subsystems and hosts the main application context.
 */
class PianoBoosterApp : public muse::ui::GuiApplication, public muse::async::Asyncable {
public:
#ifdef GUI_QTWIDGETS
    explicit PianoBoosterApp(const std::shared_ptr<muse::CmdOptions> &options, std::unique_ptr<QtUtilities::QtSettings> qtSettings = {});
#else
    explicit PianoBoosterApp(const std::shared_ptr<muse::CmdOptions> &options);
#endif
    ~PianoBoosterApp() override;

    void initModules();
    void setInitialFile(const QString &filePath);
    QuickGuiMode quickGuiMode() const;
    void setQuickGuiMode(QuickGuiMode mode);

protected:
    QString mainWindowQmlPath(const QString &platform) const override;
    bool loadMainWindow(const muse::modularity::ContextPtr &ctxId) override;
    void doStartupScenario(const muse::modularity::ContextPtr &ctxId) override;

private:
    void initQmlEngine(const muse::modularity::ContextPtr &ctxId);
    void registerSoundFonts();

    std::unique_ptr<Conductor> m_conductor;
    std::unique_ptr<MidiManager> m_midiManager;
    std::unique_ptr<ActivityNotifier> m_activityNotifier;
    std::unique_ptr<AppInfo> m_appInfo;
    std::unique_ptr<Settings> m_settings;
    QString m_initialFilePath;
#if defined(PIANO_BOOSTER_NG_GUI_QTQUICK_MODE_APP) && !defined(PIANO_BOOSTER_NG_GUI_QTQUICK_MODE_DESKTOP)
    QuickGuiMode m_quickGuiMode = QuickGuiMode::App;
#else
    QuickGuiMode m_quickGuiMode = QuickGuiMode::Desktop;
#endif
#ifdef GUI_QTWIDGETS
    std::unique_ptr<QtUtilities::QtSettings> m_qtSettings;
#endif
};

} // namespace PianoBooster

#endif // PIANOBOOSTER_APPLICATION_H
