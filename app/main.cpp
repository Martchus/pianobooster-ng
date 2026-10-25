#include "./pianoboosterapp.h"

#include "resources/config.h"
#include "resources/qtconfig.h"

#include <c++utilities/application/argumentparser.h>
#include <c++utilities/application/commandlineutils.h>
#include <c++utilities/io/ansiescapecodes.h>
#include <c++utilities/misc/parseerror.h>

#include <qtutilities/resources/qtconfigarguments.h>
#include <qtutilities/resources/resources.h>

#include <QApplication>
#include <QQuickWindow>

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

    auto fileArg = CppUtilities::Argument("file", 'f', "Score or MIDI file to open");
    fileArg.setRequiredValueCount(1);
    fileArg.setFlags(CppUtilities::Argument::Flags::Combinable);

    parser.setMainArguments({&quickGuiArg});
    parser.addMainArgument(&parser.helpArg());
    parser.addMainArgument(&fileArg);
    parser.parseArgs(argc, argv);
    if (parser.helpArg().isPresent()) {
        return EXIT_SUCCESS;
    }

    qputenv("QT_STYLE_OVERRIDE", "Fusion");
    qputenv("QML_DISABLE_DISK_CACHE", "true");

    SET_QT_APPLICATION_INFO;
    auto qapp = QApplication(argc, const_cast<char **>(argv));
    QQuickWindow::setDefaultAlphaBuffer(true);

    auto cmdOptions = std::make_shared<muse::CmdOptions>();
    cmdOptions->runMode = muse::IApplication::RunMode::GuiApp;

    auto app = std::make_shared<PianoBooster::PianoBoosterApp>(cmdOptions);
    app->initModules();

    if (fileArg.isPresent() && fileArg.firstValue()) {
        app->setInitialFile(QString::fromUtf8(fileArg.firstValue()));
    }

    app->setup();
    app->setupNewContext({});

    return qapp.exec();
}
