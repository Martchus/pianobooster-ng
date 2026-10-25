#include <c++utilities/application/argumentparser.h>
#include <c++utilities/application/commandlineutils.h>
#include <c++utilities/io/ansiescapecodes.h>
#include <c++utilities/misc/parseerror.h>

#include <qtutilities/resources/qtconfigarguments.h>
#include <qtutilities/resources/resources.h>

#include <QGuiApplication>
#include <QQmlApplicationEngine>

#include <cstdlib>
#include <iostream>

#include "resources/config.h"
#include "resources/qtconfig.h"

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
    parser.setMainArguments({&quickGuiArg});
    parser.parseArgs(argc, argv);
    if (!quickGuiArg.isPresent()) {
        return EXIT_SUCCESS;
    }

    SET_QT_APPLICATION_INFO;
    auto app = QGuiApplication(argc, const_cast<char **>(argv));
    auto engine = QQmlApplicationEngine();
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreated, &app,
        [](QObject *obj, const QUrl &objUrl) {
            if (!obj) {
                std::cerr << "Unable to load " << objUrl.toString().toStdString() << '\n';
                QCoreApplication::exit(EXIT_FAILURE);
            }
        },
        Qt::QueuedConnection);
    QObject::connect(&engine, &QQmlApplicationEngine::quit, &app, &QGuiApplication::quit);
    engine.loadFromModule("PianoBooster", "MainWindow");

    return app.exec();
}
