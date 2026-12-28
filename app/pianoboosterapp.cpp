#include "pianoboosterapp.h"
#include "activitynotifier.h"
#include "appinfo.h"
#include "helpers.h"

#ifdef GUI_QTWIDGETS
#include <qtutilities/settingsdialog/qtsettings.h>
#endif

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QStandardPaths>

#include "actions/actionsmodule.h"
#include "audio/main/audiomodule.h"
#include "audio/main/isoundfontcontroller.h"
#include "cloud/cloudmodule.h"
#include "draw/drawmodule.h"
#include "interactive/interactivemodule.h"
#include "languages/languagesmodule.h"
#include "log.h"
#ifdef USE_RTMIDI_BACKEND
#include "rtmidimodule.h"
#else
#include "midi/midimodule.h"
#endif
#include "midiremote/midiremotemodule.h"
#include "mpe/mpemodule.h"
#include "multiwindows/multiwindowsmodule.h"
#include "network/networkmodule.h"
#include "rcommand/rcommandmodule.h"
#include "rcontrol/rcontrolmodule.h"
#include "shortcuts_v2/shortcutsmodule.h"
#include "ui/iuiconfiguration.h"
#include "ui/iuiengine.h"
#include "ui/uimodule.h"
#include "uicomponents/uicomponentsmodule.h"

#include "braille/braillemodule.h"
#include "engraving/engravingmodule.h"
#include "importexport/midi/midimodule.h"
#include "importexport/musicxml/musicxmlmodule.h"
#include "interactive/internal/iinteractiveprovider.h"
#include "notation/inotationconfiguration.h"
#include "notation/notationmodule.h"
#include "notationscene/inotationsceneconfiguration.h"
#include "notationscene/notationscenemodule.h"
#include "playback/iplaybackconfiguration.h"
#include "playback/playbackmodule.h"
#include "project/iprojectconfiguration.h"
#include "project/projectmodule.h"

namespace PianoBooster {

#ifdef GUI_QTWIDGETS
PianoBoosterApp::PianoBoosterApp(const std::shared_ptr<muse::CmdOptions> &options, std::unique_ptr<QtUtilities::QtSettings> qtSettings)
    : muse::ui::GuiApplication(options)
    , m_qtSettings(std::move(qtSettings))
{
}
#else
PianoBoosterApp::PianoBoosterApp(const std::shared_ptr<muse::CmdOptions> &options)
    : muse::ui::GuiApplication(options)
{
}
#endif

PianoBoosterApp::~PianoBoosterApp()
{
}

void PianoBoosterApp::initModules()
{
    addModule(new muse::actions::ActionsModule());
    addModule(new muse::rcommand::RCommandModule());
    addModule(new muse::rcontrol::RControlModule());
    addModule(new muse::audio::AudioModule());
    addModule(new muse::draw::DrawModule());
#ifdef USE_RTMIDI_BACKEND
    addModule(new PianoBooster::RtMidiModule());
#else
    addModule(new muse::midi::MidiModule());
#endif
    addModule(new muse::midiremote::MidiRemoteModule());
    addModule(new muse::mpe::MpeModule());
    addModule(new muse::shortcuts::ShortcutsModule());
    addModule(new muse::ui::UiModule());
    addModule(new muse::uicomponents::UiComponentsModule());
    addModule(new muse::interactive::InteractiveModule());
    addModule(new muse::languages::LanguagesModule());
    addModule(new muse::mi::MultiWindowsModule());
    addModule(new muse::network::NetworkModule());
    addModule(new muse::cloud::CloudModule());

    addModule(new mu::braille::BrailleModule());
    addModule(new mu::engraving::EngravingModule());
    addModule(new mu::notation::NotationModule());
    addModule(new mu::notation::NotationSceneModule());
    addModule(new mu::playback::PlaybackModule());
    addModule(new mu::project::ProjectModule());
    addModule(new mu::iex::midi::MidiModule());
    addModule(new mu::iex::musicxml::MusicXmlModule());
}

void PianoBoosterApp::setInitialFile(const QString &filePath)
{
    m_initialFilePath = filePath;
}

/*!
 * \brief Returns the active Qt Quick GUI mode.
 */
QuickGuiMode PianoBoosterApp::quickGuiMode() const
{
    return m_quickGuiMode;
}

/*!
 * \brief Sets the active Qt Quick GUI mode.
 */
void PianoBoosterApp::setQuickGuiMode(QuickGuiMode mode)
{
    m_quickGuiMode = mode;
}

QString PianoBoosterApp::mainWindowQmlPath(const QString &platform) const
{
    Q_UNUSED(platform)
#if defined(PIANO_BOOSTER_NG_GUI_QTQUICK_MODE_APP)
    if (m_quickGuiMode == QuickGuiMode::App) {
        return QStringLiteral("qrc:/qt/qml/PianoBooster/quick/qml/AppWindow.qml");
    }
#endif
    return QStringLiteral("qrc:/qt/qml/PianoBooster/quick/qml/MainWindow.qml");
}

bool PianoBoosterApp::loadMainWindow(const muse::modularity::ContextPtr &ctxId)
{
    m_conductor = std::make_unique<Conductor>(ctxId);
    m_midiManager = std::make_unique<MidiManager>(ctxId);
    m_activityNotifier = std::make_unique<ActivityNotifier>();
#ifdef GUI_QTWIDGETS
    m_settings = std::make_unique<Settings>(m_conductor.get(), m_midiManager.get(), std::move(m_qtSettings));
#else
    m_settings = std::make_unique<Settings>(m_conductor.get(), m_midiManager.get());
#endif

    if (auto uiConfig = muse::modularity::globalIoc()->resolve<muse::ui::IUiConfiguration>("ui")) {
        uiConfig->setCustomPhysicalDotsPerInch(96.0);
    }

    initQmlEngine(ctxId);
    return muse::ui::GuiApplication::loadMainWindow(ctxId);
}

void PianoBoosterApp::doStartupScenario(const muse::modularity::ContextPtr &ctxId)
{
    // Fix Linux EDID reporting erroneous physical DPI (e.g. 17 DPI on large TV displays)
    auto uiConfig = muse::modularity::globalIoc()->resolve<muse::ui::IUiConfiguration>("ui");
    if (uiConfig) {
        uiConfig->setCustomPhysicalDotsPerInch(96.0);
    }

    // Enable smooth panning and allow overscroll for center-locked single line view
    auto notationSceneConfig = muse::modularity::globalIoc()->resolve<mu::notation::INotationSceneConfiguration>("notationscene");
    if (notationSceneConfig) {
        notationSceneConfig->setIsSmoothPanning(true);
        notationSceneConfig->setIsLimitCanvasScrollArea(false);
    }

    // MIDI input is handled by MidiManager; disable MuseScore's own MIDI input port processing so player notes from
    // the hardware port are not echoed back through the synth/MIDI out nor turned into note input.
    auto notationConfig = muse::modularity::globalIoc()->resolve<mu::notation::INotationConfiguration>("notation");
    if (notationConfig) {
        notationConfig->setIsMidiInputEnabled(false);
    }
    // Allow preview note playback so on-screen keyboard notes can be sounded through MuseScore's synth pipeline.
    auto playbackConfig = muse::modularity::globalIoc()->resolve<mu::playback::IPlaybackConfiguration>("playback");
    if (playbackConfig) {
        playbackConfig->setPlayNotesOnMidiInput(true);
    }

    // Configure project migration so older scores open directly without modal prompts
    auto projectConfig = muse::modularity::globalIoc()->resolve<mu::project::IProjectConfiguration>("project");
    if (projectConfig) {
        auto opt = mu::project::MigrationOptions();
        opt.isAskAgain = false;
        opt.isApplyMigration = false;
        projectConfig->setMigrationOptions(mu::project::MigrationType::Pre_3_6, opt, false);
        projectConfig->setMigrationOptions(mu::project::MigrationType::Ver_3_6, opt, false);
    }

    // Fallback response for unhandled interactive requests
    auto provider = muse::modularity::ioc(ctxId)->resolve<muse::interactive::IInteractiveProvider>("interactive");
    if (provider) {
        provider->openRequested().onReceive(this, [this](muse::interactive::QmlLaunchData *data) {
            if (data) {
                auto ret = QVariantMap();
                ret[QStringLiteral("errcode")] = 0;
                data->setValue(QStringLiteral("ret"), ret);
            }
        });
    }

    registerSoundFonts();

    if (m_midiManager) {
        m_midiManager->init();
        QObject::connect(m_midiManager.get(), &MidiManager::notePlayed, m_conductor.get(), &Conductor::onNotePlayed);
        QObject::connect(m_midiManager.get(), &MidiManager::noteReleased, m_conductor.get(), &Conductor::onNoteReleased);
        QObject::connect(m_conductor.get(), &Conductor::wrongNotePlayed, m_midiManager.get(), &MidiManager::onWrongNotePlayed);
        QObject::connect(m_conductor.get(), &Conductor::wrongNoteReleased, m_midiManager.get(), &MidiManager::onWrongNoteReleased);
        QObject::connect(m_conductor.get(), &Conductor::allWrongNotesStopped, m_midiManager.get(), &MidiManager::stopAllWrongNotes);
        if (m_activityNotifier) {
            QObject::connect(m_midiManager.get(), &MidiManager::activityOccurred, m_activityNotifier.get(), &ActivityNotifier::notifyActivity);
        }
    }

    if (m_settings) {
        m_settings->restore();
        QObject::connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, m_settings.get(), &Settings::save);
    }

    if (!m_initialFilePath.isEmpty() && m_conductor) {
        m_conductor->openFilePath(m_initialFilePath);
    }
}

void PianoBoosterApp::initQmlEngine(const muse::modularity::ContextPtr &ctxId)
{
    auto uiengine = muse::modularity::ioc(ctxId)->resolve<muse::ui::IUiEngine>("app");
    if (!uiengine) {
        LOGE() << "Unable to resolve muse::ui::IUiEngine.";
        return;
    }
    auto qmlEngine = uiengine->qmlAppEngine();
    if (!qmlEngine) {
        LOGE() << "No QML engine present.";
        return;
    }
    m_appInfo = std::make_unique<AppInfo>(nullptr);
    dataObjectToProperty(qmlEngine, m_conductor.get());
    dataObjectToProperty(qmlEngine, m_midiManager.get());
    dataObjectToProperty(qmlEngine, m_conductor->rating());
    dataObjectToProperty(qmlEngine, m_appInfo.get());
    dataObjectToProperty(qmlEngine, m_settings.get());
    QObject::connect(m_settings.get(), &Settings::retranslate, qmlEngine, &QQmlEngine::retranslate);
}

void PianoBoosterApp::registerSoundFonts()
{
    auto sfc = muse::modularity::globalIoc()->resolve<muse::audio::ISoundFontController>("audio");
    if (!sfc) {
        return;
    }

    // Try finding soundfonts from various known paths
    const auto searchPaths = QStringList{
#ifdef PIANOBOOSTER_SOURCE_DIR
        QStringLiteral(PIANOBOOSTER_SOURCE_DIR "/MuseScore/share/sound/MS Basic.sf3"),
        QStringLiteral(PIANOBOOSTER_SOURCE_DIR "/MuseScore/share/sound/FluidR3Mono_GM.sf3"),
#endif
        QCoreApplication::applicationDirPath() + QStringLiteral("/../MuseScore/share/sound/MS Basic.sf3"),
        QCoreApplication::applicationDirPath() + QStringLiteral("/share/sound/MS Basic.sf3"),
    };

    auto foundSoundFont = false;
    for (const auto &path : searchPaths) {
        if (QFile::exists(path)) {
            auto uri = muse::audio::synth::SoundFontUri::fromLocalFile(path.toStdString());
            sfc->addSoundFont(uri);
            foundSoundFont = true;
            break;
        }
    }
    if (!foundSoundFont) {
        LOGE() << "Unable to find a sound font.";
    }
}

} // namespace PianoBooster
