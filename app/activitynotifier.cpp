#include "activitynotifier.h"

#if defined(ACTIVITY_NOTIFIER_WINDOWS)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(ACTIVITY_NOTIFIER_ANDROID)
#include <QCoreApplication>
#include <QJniObject>
#include <QtCore/qcoreapplication_platform.h>
#else
#if defined(ACTIVITY_NOTIFIER_DBUS)
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#endif
#if defined(ACTIVITY_NOTIFIER_X11)
#include <QGuiApplication>
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#include <QtGui/qguiapplication_platform.h>
#endif
#include <X11/Xlib.h>
#endif
#endif

namespace PianoBooster {

/*!
 * \class ActivityNotifier
 * \brief Resets the OS idle and energy management timers when user activity occurs.
 */

/*!
 * \brief Constructs an ActivityNotifier instance.
 */
ActivityNotifier::ActivityNotifier(QObject *parent)
    : QObject(parent)
{
#if defined(ACTIVITY_NOTIFIER_ANDROID)
    m_screenOnTimer.setSingleShot(true);
    m_screenOnTimer.setInterval(std::chrono::seconds(60));
    connect(&m_screenOnTimer, &QTimer::timeout, this, [this] { setScreenOn(false); });
#endif
}

/*!
 * \brief Destroys the ActivityNotifier instance.
 */
ActivityNotifier::~ActivityNotifier()
{
#if defined(ACTIVITY_NOTIFIER_ANDROID)
    if (m_screenOnActive) {
        setScreenOn(false);
    }
#endif
}

/*!
 * \brief Notifies the system about activity, throttled to prevent excess wake calls.
 */
void ActivityNotifier::notifyActivity()
{
    const auto now = std::chrono::steady_clock::now();
    if (m_lastResetTime != std::chrono::steady_clock::time_point{} && (now - m_lastResetTime) < throttleInterval) {
        return;
    }
    m_lastResetTime = now;
    resetIdleTimer();
}

/*!
 * \brief Resets the OS idle or screensaver timer using platform-specific APIs.
 */
void ActivityNotifier::resetIdleTimer()
{
#if defined(ACTIVITY_NOTIFIER_WINDOWS)
    // reset system and display idle timers without continuously inhibiting power saving
    SetThreadExecutionState(ES_SYSTEM_REQUIRED | ES_DISPLAY_REQUIRED);
#elif defined(ACTIVITY_NOTIFIER_ANDROID)
    setScreenOn(true);
    m_screenOnTimer.start();
#else
#if defined(ACTIVITY_NOTIFIER_DBUS)
    // simulate user activity via freedesktop ScreenSaver D-Bus service (KDE, GNOME, etc.)
    auto message = QDBusMessage::createMethodCall(QStringLiteral("org.freedesktop.ScreenSaver"), QStringLiteral("/org/freedesktop/ScreenSaver"),
        QStringLiteral("org.freedesktop.ScreenSaver"), QStringLiteral("SimulateUserActivity"));
    QDBusConnection::sessionBus().asyncCall(message);
#endif
#if defined(ACTIVITY_NOTIFIER_X11)
    // reset X11 screensaver timer if running in an X11 session
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    if (auto *const x11App = qGuiApp->nativeInterface<QNativeInterface::QX11Application>()) {
        if (auto *const display = x11App->display()) {
            XResetScreenSaver(display);
        }
    }
#endif
#endif
#endif
}

#if defined(ACTIVITY_NOTIFIER_ANDROID)
/*!
 * \brief Enables or disables keeping the screen on via Android window flags.
 */
void ActivityNotifier::setScreenOn(bool on)
{
    if (m_screenOnActive == on) {
        return;
    }
    m_screenOnActive = on;

    QNativeInterface::QAndroidApplication::runOnAndroidMainThread([on] {
        auto activity = QJniObject(QNativeInterface::QAndroidApplication::context());
        if (!activity.isValid()) {
            return;
        }
        auto window = activity.callObjectMethod("getWindow", "()Landroid/view/Window;");
        if (!window.isValid()) {
            return;
        }
        constexpr auto flagKeepScreenOn = jint(128); // WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON
        if (on) {
            window.callMethod<void>("addFlags", "(I)V", flagKeepScreenOn);
        } else {
            window.callMethod<void>("clearFlags", "(I)V", flagKeepScreenOn);
        }
    });
}
#endif

} // namespace PianoBooster
