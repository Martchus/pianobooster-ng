#ifndef PIANOBOOSTER_RATING_H
#define PIANOBOOSTER_RATING_H

#include <QColor>
#include <QObject>
#include <qqmlintegration.h>

QT_FORWARD_DECLARE_CLASS(QQmlEngine)
QT_FORWARD_DECLARE_CLASS(QJSEngine)

namespace PianoBooster {

/*!
 * \brief The Rating class computes performance accuracy and rating score for the pianist.
 */
class Rating : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(qreal accuracy READ accuracy NOTIFY accuracyChanged)
    Q_PROPERTY(qreal rating READ rating NOTIFY ratingChanged)
    Q_PROPERTY(QColor accuracyColor READ accuracyColor NOTIFY accuracyColorChanged)
    Q_PROPERTY(int totalNotes READ totalNotes NOTIFY statsChanged)
    Q_PROPERTY(int playedNotes READ playedNotes NOTIFY statsChanged)
    Q_PROPERTY(int wrongNotes READ wrongNotes NOTIFY statsChanged)
    Q_PROPERTY(int lateNotes READ lateNotes NOTIFY statsChanged)
    Q_PROPERTY(bool isAccuracyGood READ isAccuracyGood NOTIFY accuracyChanged)

public:
    explicit Rating(QObject *parent);
    static Rating *create(QQmlEngine *qmlEngine, QJSEngine *engine);

    qreal accuracy() const;
    qreal rating() const;
    QColor accuracyColor() const;
    int totalNotes() const;
    int playedNotes() const;
    int wrongNotes() const;
    int lateNotes() const;
    bool isAccuracyGood() const;

public Q_SLOTS:
    void reset();
    void addTotalNotes(int count = 1);
    void addPlayedNotes(int count = 1);
    void addWrongNotes(int count = 1);
    void addLateNotes(int count = 1);
    void calculateAccuracy(bool isPlayAlong = false);

Q_SIGNALS:
    void accuracyChanged();
    void ratingChanged();
    void accuracyColorChanged();
    void statsChanged();

private:
    int m_totalNotesCount;
    int m_previousNoteCount;
    int m_playedNotesCount;
    int m_wrongNoteCount;
    int m_lateNoteCount;
    int m_previousLateNoteCount;
    qreal m_currentAccuracy;
    qreal m_factor;
    QColor m_currentColor;
    bool m_goodAccuracyFlag;
};

} // namespace PianoBooster

#endif // PIANOBOOSTER_RATING_H
