#include "./pianoboosterapp.h"

#include "resources/config.h"
#include "resources/qtconfig.h"

#include <c++utilities/application/argumentparser.h>
#include <c++utilities/application/commandlineutils.h>
#include <c++utilities/io/ansiescapecodes.h>
#include <c++utilities/misc/parseerror.h>

#include <qtquickutilities/utils.h>
#include <qtutilities/resources/qtconfigarguments.h>
#include <qtutilities/resources/resources.h>

#include <QIcon>
#include <QQuickWindow>

#ifdef GUI_QTWIDGETS
#include <QApplication>
#include <QMessageBox>
#include <QSettings>
#include <qtutilities/settingsdialog/qtsettings.h>
using QtApplication = QApplication;
#else
#include <QGuiApplication>
using QtApplication = QGuiApplication;
#endif

#include <cstdlib>
#include <iostream>
#include <memory>

// import static plugins
#include <QtPlugin>
ENABLE_QT_RESOURCES_OF_STATIC_DEPENDENCIES

CPP_UTILITIES_MAIN_EXPORT int main(int argc, char *argv[])
{
    SET_APPLICATION_INFO;
    CMD_UTILS_CONVERT_ARGS_TO_UTF8;
    CMD_UTILS_HANDLE_VIRTUAL_TERMINAL_PROCESSING;
    CMD_UTILS_START_CONSOLE;

    // setup argument parser
    auto parser = CppUtilities::ArgumentParser();
    auto qtConfigArgs = QT_CONFIG_ARGUMENTS();
    auto &quickGuiArg = qtConfigArgs.qtQuickGuiArg();
    quickGuiArg.setFlags(CppUtilities::Argument::Flags::Implicit | CppUtilities::Argument::Flags::Combinable, true);
#ifdef GUI_QTQUICK
    auto modeArg = CppUtilities::ConfigValueArgument("mode", '\0', "whether to start the mobile-optimized app or the regular desktop UI", { "mode" });
#ifdef GUI_QTQUICK_MODES
    modeArg.setPreDefinedCompletionValues(GUI_QTQUICK_MODES);
#endif
    quickGuiArg.addSubArgument(&modeArg);
#endif

    auto fileArg = CppUtilities::ConfigValueArgument("file", 'f', "Score or MIDI file to open", { "path" });
    fileArg.setRequiredValueCount(1);
    fileArg.setFlags(CppUtilities::Argument::Flags::Implicit | CppUtilities::Argument::Flags::Combinable);
    quickGuiArg.addSubArgument(&fileArg);

    parser.setMainArguments({ &quickGuiArg, &parser.helpArg() });
    parser.parseArgs(argc, argv);
    if (parser.helpArg().isPresent()) {
        return EXIT_SUCCESS;
    }

#if defined(GUI_QTQUICK) && defined(GUI_QTQUICK_PRIMARY_MODE)
    const auto mode = std::string_view(modeArg.firstValueOr(GUI_QTQUICK_PRIMARY_MODE));
    auto quickGuiMode = PianoBooster::QuickGuiMode::Desktop;
#if defined(PIANO_BOOSTER_NG_GUI_QTQUICK_MODE_APP)
    if (mode == "app") {
        quickGuiMode = PianoBooster::QuickGuiMode::App;
    } else
#endif
#if defined(PIANO_BOOSTER_NG_GUI_QTQUICK_MODE_DESKTOP)
        if (mode == "desktop") {
        quickGuiMode = PianoBooster::QuickGuiMode::Desktop;
    } else
#endif
    {
        std::cerr << CppUtilities::EscapeCodes::Phrases::Error << "Unknown or unsupported Qt Quick GUI mode: " << mode
                  << CppUtilities::EscapeCodes::Phrases::EndFlush;
        return EXIT_FAILURE;
    }
#endif

    SET_QT_APPLICATION_INFO;
    auto qapp = QtApplication(argc, const_cast<char **>(argv));
    qapp.setWindowIcon(QIcon(QStringLiteral(":/pianobooster/resources/pianobooster-ng.svg")));
    QtUtilities::deletePipelineCacheIfNeeded();
    QtUtilities::initQuick();
    QQuickWindow::setDefaultAlphaBuffer(true);

#ifdef GUI_QTWIDGETS
    // restore Qt settings
    auto qtSettings = std::make_unique<QtUtilities::QtSettings>();
    const auto settings = QtUtilities::getSettings(QStringLiteral(PROJECT_NAME));
    if (settings) {
        const auto settingsError = QtUtilities::errorMessageForSettings(*settings);
        qtSettings->disableNotices();
        qtSettings->restore(*settings);
        qtSettings->apply();
        qtConfigArgs.applySettings(qtSettings->hasCustomFont());
        LOAD_QT_TRANSLATIONS;
        if (!settingsError.isEmpty()) {
            QMessageBox::critical(nullptr, QCoreApplication::applicationName(), settingsError);
        }
    }
#else
    qtConfigArgs.applySettings();
    LOAD_QT_TRANSLATIONS;
#endif

    auto cmdOptions = std::make_shared<muse::CmdOptions>();
    cmdOptions->runMode = muse::IApplication::RunMode::GuiApp;

#ifdef GUI_QTWIDGETS
    auto app = std::make_shared<PianoBooster::PianoBoosterApp>(cmdOptions, std::move(qtSettings));
#else
    auto app = std::make_shared<PianoBooster::PianoBoosterApp>(cmdOptions);
#endif
#if defined(GUI_QTQUICK) && defined(GUI_QTQUICK_PRIMARY_MODE)
    app->setQuickGuiMode(quickGuiMode);
#endif
    app->initModules();

    if (fileArg.isPresent() && fileArg.firstValue()) {
        app->setInitialFile(QString::fromUtf8(fileArg.firstValue()));
    }

    app->setup();
    app->setupNewContext({});

    return qapp.exec();
}
