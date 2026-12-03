#ifndef PIANOBOOSTER_CONDUCTOR_H
#define PIANOBOOSTER_CONDUCTOR_H

#include "./mscorecompat.h"
#include "./rating.h"

#include "types/secs.h"

#include <QColor>
#include <QObject>
#include <QRectF>
#include <QString>
#include <QTimer>
#include <QUrl>
#include <vector>

#include "async/asyncable.h"
#include "global/modularity/ioc.h"
#include "project/inotationproject_fwd.h"

namespace mu::engraving {
class Score;
class Note;
class Chord;
} // namespace mu::engraving

namespace mu::notation {
class INotation;
} // namespace mu::notation

namespace PianoBooster {

/*!
 * \brief The Conductor class coordinates score practice, playback modes, hand selection, and note evaluation.
 */
class Conductor : public QObject, public muse::async::Asyncable, public muse::Contextable {
    Q_OBJECT
    Q_PROPERTY(PianoBooster::Rating *rating READ rating CONSTANT)
    Q_PROPERTY(bool hasScore READ hasScore NOTIFY scoreChanged)
    Q_PROPERTY(QString scoreTitle READ scoreTitle NOTIFY scoreChanged)
    Q_PROPERTY(bool isPlaying READ isPlaying NOTIFY playingChanged)
    Q_PROPERTY(int playMode READ playMode WRITE setPlayMode NOTIFY playModeChanged)
    Q_PROPERTY(int practiceHand READ practiceHand WRITE setPracticeHand NOTIFY practiceHandChanged)
    Q_PROPERTY(int viewMode READ viewMode WRITE setViewMode NOTIFY viewModeChanged)
    Q_PROPERTY(qreal tempoMultiplier READ tempoMultiplier WRITE setTempoMultiplier NOTIFY tempoMultiplierChanged)
    Q_PROPERTY(int transposeOffset READ transposeOffset NOTIFY transposeOffsetChanged)
    Q_PROPERTY(int currentExpectedNote READ currentExpectedNote NOTIFY expectedNoteChanged)
    Q_PROPERTY(QList<int> expectedNotes READ expectedNotes NOTIFY expectedNoteChanged)
    Q_PROPERTY(QString currentChordName READ currentChordName NOTIFY expectedNoteChanged)
    Q_PROPERTY(QRectF currentChordLogicalRect READ currentChordLogicalRect NOTIFY expectedNoteChanged)
    Q_PROPERTY(qreal currentPlaybackLogicalX READ currentPlaybackLogicalX NOTIFY playbackPositionChanged)

public:
    enum PlayMode {
        PlayAlong = 0,
        FollowYou = 1
    };
    Q_ENUM(PlayMode)

    enum PracticeHand {
        BothHands = 0,
        RightHand = 1,
        LeftHand = 2
    };
    Q_ENUM(PracticeHand)

    enum ViewMode {
        PageMode = 0,
        LineMode = 1
    };
    Q_ENUM(ViewMode)

    explicit Conductor(const muse::modularity::ContextPtr &iocCtx, QObject *parent = nullptr);
    ~Conductor() override;

    Rating *rating();
    bool hasScore() const;
    QString scoreTitle() const;
    bool isPlaying() const;
    int playMode() const;
    void setPlayMode(int mode);
    int practiceHand() const;
    void setPracticeHand(int hand);
    int viewMode() const;
    void setViewMode(int mode);
    qreal tempoMultiplier() const;
    void setTempoMultiplier(qreal multiplier);
    int transposeOffset() const;
    int currentExpectedNote() const;
    QList<int> expectedNotes() const;
    QString currentChordName() const;
    QRectF currentChordLogicalRect() const;
    qreal currentPlaybackLogicalX() const;
    Q_INVOKABLE void seekToLogicalX(qreal x);

public Q_SLOTS:
    bool openFile(const QUrl &fileUrl);
    bool openFilePath(const QString &filePath);
    void play();
    void pause();
    void stop();
    void togglePlayPause();
    void transposeUp();
    void transposeDown();
    void resetTranspose();
    void onNotePlayed(int pitch, int velocity);
    void onNoteReleased(int pitch);

Q_SIGNALS:
    void scoreChanged();
    void playingChanged();
    void playModeChanged();
    void practiceHandChanged();
    void viewModeChanged();
    void tempoMultiplierChanged();
    void transposeOffsetChanged();
    void expectedNoteChanged();
    void noteMatched(int pitch, bool correct);
    void playbackPositionChanged();

private:
    struct PracticeChord {
        int tick = 0;
        double canvasX = 0.0;
        std::vector<int> pitches;
        std::vector<int> staffIndices;
        std::vector<mu::engraving::Note *> notePtrs;
        std::vector<bool> matchedNotes;
        bool completed = false;
    };

    void parseScoreChords();
    void updateStaffStyling();
    void advancePracticeChord();
    void highlightCurrentNotes(bool active);
    void setupPlaybackListeners();
    void onPlaybackPositionChanged(muse::secs_t secs);
    void applyTempoMultiplier();
    bool hasRequiredNotes(const PracticeChord &chord) const;
    int countPracticeNotes() const;
    mu::engraving::Score *currentScore() const;
    muse::modularity::ModulesContextIoC *ioc() const
    {
        return muse::modularity::ioc(iocContext());
    }

    Rating m_rating;
    PlayMode m_playMode;
    PracticeHand m_practiceHand;
    ViewMode m_viewMode;
    int m_transposeOffset;
    QString m_scoreTitle;
    std::vector<PracticeChord> m_practiceChords;
    std::size_t m_currentChordIndex;
    bool m_waitingForPlayer;
    QTimer m_tempoDebounceTimer;
    double m_pendingTempoMultiplier;
    muse::secs_t m_currentPlaybackSecs;
    static constexpr double TIMING_WINDOW_SECS = 0.25;
};

} // namespace PianoBooster

#endif // PIANOBOOSTER_CONDUCTOR_H
