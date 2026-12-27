#include "rating.h"
#include "helpers.h"

#include <array>

namespace PianoBooster {

namespace {

struct AccuracyItem {
    float value;
    float stepUp;
    float stepDown;
    QColor color;
};

// clang-format off

constexpr auto accuracyTable = std::array<AccuracyItem, 5>{{
    {1.00f, 0.01f, -0.08f, QColor(128, 128, 255)},
    {0.75f, 0.01f, -0.07f, QColor(178, 76, 255)},
    {0.50f, 0.01f, -0.05f, QColor(255, 153, 102)},
    {0.25f, 0.01f, -0.03f, QColor(255, 76, 255)},
    {0.00f, 0.015f, -0.02f, QColor(255, 102, 51)}
}};

// clang-format on

} // namespace

Rating::Rating(QObject *parent)
    : QObject(parent)
    , m_totalNotesCount(0)
    , m_previousNoteCount(-1)
    , m_playedNotesCount(0)
    , m_wrongNoteCount(0)
    , m_lateNoteCount(0)
    , m_previousLateNoteCount(0)
    , m_currentAccuracy(0.5)
    , m_factor(2.0)
    , m_currentColor(QColor(255, 153, 102))
    , m_goodAccuracyFlag(false)
{
}

/*!
 * \brief Returns the singleton instance for QML.
 */
Rating *Rating::create(QQmlEngine *qmlEngine, QJSEngine *engine)
{
    return dataObjectFromProperty<Rating>(qmlEngine, engine);
}

qreal Rating::accuracy() const
{
    return m_currentAccuracy;
}

qreal Rating::rating() const
{
    if (m_totalNotesCount <= 0) {
        return 100.0;
    }
    auto score = (qreal(m_totalNotesCount - m_lateNoteCount - m_wrongNoteCount) * 100.0) / qreal(m_totalNotesCount);
    if (score < 0.0) {
        score = 0.0;
    }
    return score;
}

QColor Rating::accuracyColor() const
{
    return m_currentColor;
}

int Rating::totalNotes() const
{
    return m_totalNotesCount;
}

int Rating::playedNotes() const
{
    return m_playedNotesCount;
}

int Rating::wrongNotes() const
{
    return m_wrongNoteCount;
}

int Rating::lateNotes() const
{
    return m_lateNoteCount;
}

bool Rating::isAccuracyGood() const
{
    return m_goodAccuracyFlag;
}

void Rating::reset()
{
    m_totalNotesCount = 0;
    m_previousNoteCount = -1;
    m_playedNotesCount = 0;
    m_wrongNoteCount = 0;
    m_lateNoteCount = 0;
    m_previousLateNoteCount = 0;
    m_currentAccuracy = 0.5;
    m_factor = 2.0;
    m_currentColor = QColor(255, 153, 102);
    m_goodAccuracyFlag = false;

    Q_EMIT accuracyChanged();
    Q_EMIT ratingChanged();
    Q_EMIT accuracyColorChanged();
    Q_EMIT statsChanged();
}

void Rating::addTotalNotes(int count)
{
    m_totalNotesCount += count;
    Q_EMIT statsChanged();
    Q_EMIT ratingChanged();
}

void Rating::addPlayedNotes(int count)
{
    m_playedNotesCount += count;
    Q_EMIT statsChanged();
    Q_EMIT ratingChanged();
}

void Rating::addWrongNotes(int count)
{
    m_wrongNoteCount += count;
    Q_EMIT statsChanged();
    Q_EMIT ratingChanged();
}

void Rating::addLateNotes(int count)
{
    m_lateNoteCount += count;
    Q_EMIT statsChanged();
    Q_EMIT ratingChanged();
}

void Rating::calculateAccuracy(bool isPlayAlong)
{
    auto direction = int(0);

    if (m_previousNoteCount != m_totalNotesCount) {
        m_previousNoteCount = m_totalNotesCount;
        direction = 1;
    }

    if (m_previousLateNoteCount != m_lateNoteCount) {
        m_previousLateNoteCount = m_lateNoteCount;
        direction = -1;
    }

    if (direction != 0) {
        for (auto i = std::size_t(0); i < accuracyTable.size(); ++i) {
            if (m_currentAccuracy >= qreal(accuracyTable[i].value) || (i + 1 == accuracyTable.size())) {
                auto stepAmount = float(direction > 0 ? accuracyTable[i].stepUp : accuracyTable[i].stepDown);
                if (stepAmount < 0.0f && isPlayAlong) {
                    stepAmount = accuracyTable[i].stepUp + accuracyTable[i].stepDown;
                }
                m_currentAccuracy += qreal(stepAmount) * m_factor;
                break;
            }
        }

        if (m_currentAccuracy < 0.0) {
            m_currentAccuracy = 0.0;
        }
        if (m_currentAccuracy > 1.0) {
            m_currentAccuracy = 1.0;
        }

        m_goodAccuracyFlag = false;

        for (auto i = std::size_t(0); i < accuracyTable.size(); ++i) {
            if (m_currentAccuracy >= qreal(accuracyTable[i].value) || (i + 1 == accuracyTable.size())) {
                m_currentColor = accuracyTable[i].color;
                if (m_currentAccuracy >= qreal(accuracyTable[1].value)) {
                    m_goodAccuracyFlag = true;
                }
                break;
            }
        }

        Q_EMIT accuracyChanged();
        Q_EMIT accuracyColorChanged();
        Q_EMIT ratingChanged();
    }
}

} // namespace PianoBooster
