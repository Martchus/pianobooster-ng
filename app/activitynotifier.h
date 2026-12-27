#ifndef PIANOBOOSTER_ACTIVITYNOTIFIER_H
#define PIANOBOOSTER_ACTIVITYNOTIFIER_H

#include <QObject>
#include <chrono>

#if defined(ACTIVITY_NOTIFIER_ANDROID)
#include <QTimer>
#endif

namespace PianoBooster {

/*!
 * \brief The ActivityNotifier class resets the OS idle timer when user activity occurs.
 */
class ActivityNotifier : public QObject {
    Q_OBJECT

public:
    explicit ActivityNotifier(QObject *parent = nullptr);
    ~ActivityNotifier() override;

public Q_SLOTS:
    void notifyActivity();

private:
    void resetIdleTimer();

    std::chrono::steady_clock::time_point m_lastResetTime{};
    static constexpr auto throttleInterval = std::chrono::seconds(10);

#if defined(ACTIVITY_NOTIFIER_ANDROID)
    QTimer m_screenOnTimer;
    bool m_screenOnActive = false;
    void setScreenOn(bool on);
#endif
};

} // namespace PianoBooster

#endif // PIANOBOOSTER_ACTIVITYNOTIFIER_H
