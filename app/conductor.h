#ifndef PIANOBOOSTER_CONDUCTOR_H
#define PIANOBOOSTER_CONDUCTOR_H

#include "./followyoutracker.h"
#include "./mscorecompat.h"
#include "./rating.h"

#include "async/asyncable.h"
#include "global/modularity/ioc.h"
#include "types/secs.h"

#include <qtutilities/misc/desktoputils.h>

#include <QColor>
#include <QObject>
#include <QRectF>
#include <QString>
#include <QTimer>
#include <QUrl>

#include <qqmlintegration.h>

#include <chrono>
#include <vector>

QT_FORWARD_DECLARE_CLASS(QQmlEngine)
QT_FORWARD_DECLARE_CLASS(QJSEngine)

namespace mu::engraving {
class Score;
class Note;
class Chord;
class Part;
} // namespace mu::engraving

namespace mu::notation {
class INotation;
} // namespace mu::notation

namespace PianoBooster {

/*!
 * \brief Represents a visual indication for a wrongly played note on the score.
 */
struct WrongNoteIndicator {
    int pitch = 0;
    bool isSemitoneAway = false;
    double canvasX1 = 0.0;
    double canvasX2 = 0.0;
    double canvasY = 0.0;
};

/*!
 * \brief The Conductor class coordinates score practice, playback modes, hand selection, and note evaluation.
 */
class Conductor : public QObject, public muse::async::Asyncable, public muse::Contextable {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(PianoBooster::Rating *rating READ rating CONSTANT)
    Q_PROPERTY(bool hasScore READ hasScore NOTIFY scoreChanged)
    Q_PROPERTY(QString scoreTitle READ scoreTitle NOTIFY scoreChanged)
    Q_PROPERTY(bool isPlaying READ isPlaying NOTIFY playingChanged)
    Q_PROPERTY(int playMode READ playMode WRITE setPlayMode NOTIFY playModeChanged)
    Q_PROPERTY(int practiceHand READ practiceHand WRITE setPracticeHand NOTIFY practiceHandChanged)
    Q_PROPERTY(QStringList availableInstruments READ availableInstruments NOTIFY availableInstrumentsChanged)
    Q_PROPERTY(int currentInstrumentIndex READ currentInstrumentIndex WRITE setCurrentInstrumentIndex NOTIFY currentInstrumentIndexChanged)
    Q_PROPERTY(int selectedInstrumentStaffCount READ selectedInstrumentStaffCount NOTIFY currentInstrumentIndexChanged)
    Q_PROPERTY(int viewMode READ viewMode WRITE setViewMode NOTIFY viewModeChanged)
    Q_PROPERTY(qreal tempoMultiplier READ tempoMultiplier WRITE setTempoMultiplier NOTIFY tempoMultiplierChanged)
    Q_PROPERTY(int followYouTolerance READ followYouTolerance WRITE setFollowYouTolerance NOTIFY followYouToleranceChanged)
    Q_PROPERTY(QString followYouToleranceDescription READ followYouToleranceDescription NOTIFY followYouToleranceChanged)
    Q_PROPERTY(int transposeOffset READ transposeOffset WRITE setTransposeOffset NOTIFY transposeOffsetChanged)
    Q_PROPERTY(int keySignatureOverride READ keySignatureOverride WRITE setKeySignatureOverride NOTIFY keySignatureOverrideChanged)
    Q_PROPERTY(int currentExpectedNote READ currentExpectedNote NOTIFY expectedNoteChanged)
    Q_PROPERTY(QList<int> expectedNotes READ expectedNotes NOTIFY expectedNoteChanged)
    Q_PROPERTY(QString currentChordName READ currentChordName NOTIFY expectedNoteChanged)
    Q_PROPERTY(QRectF currentChordLogicalRect READ currentChordLogicalRect NOTIFY expectedNoteChanged)
    Q_PROPERTY(qreal firstChordLogicalCenterX READ firstChordLogicalCenterX NOTIFY practiceRangeChanged)
    Q_PROPERTY(qreal lastChordLogicalCenterX READ lastChordLogicalCenterX NOTIFY practiceRangeChanged)

public:
    enum PlayMode { Listen = 0, PlayAlong = 1, FollowYou = 2 };
    Q_ENUM(PlayMode)

    enum PracticeHand { BothHands = 0, RightHand = 1, LeftHand = 2 };
    Q_ENUM(PracticeHand)

    enum ViewMode { PageMode = 0, LineMode = 1 };
    Q_ENUM(ViewMode)

    enum KeySignatureOverride {
        AutoKeySignature = -100,
        C_Major_A_Minor = 0,
        G_Major_E_Minor = 1,
        D_Major_B_Minor = 2,
        A_Major_F_Sharp_Minor = 3,
        E_Major_C_Sharp_Minor = 4,
        B_Major_G_Sharp_Minor = 5,
        F_Sharp_Major_D_Sharp_Minor = 6,
        C_Sharp_Major_A_Sharp_Minor = 7,
        F_Major_D_Minor = -1,
        B_Flat_Major_G_Minor = -2,
        E_Flat_Major_C_Minor = -3,
        A_Flat_Major_F_Minor = -4,
        D_Flat_Major_B_Flat_Minor = -5,
        G_Flat_Major_E_Flat_Minor = -6,
        C_Flat_Major_A_Flat_Minor = -7
    };
    Q_ENUM(KeySignatureOverride)

    explicit Conductor(const muse::modularity::ContextPtr &iocCtx, QObject *parent = nullptr);
    ~Conductor() override;
    static Conductor *create(QQmlEngine *qmlEngine, QJSEngine *engine);

    Rating *rating();
    bool hasScore() const;
    QString scoreTitle() const;
    bool isPlaying() const;
    int playMode() const;
    void setPlayMode(int mode);
    int practiceHand() const;
    void setPracticeHand(int hand);
    QStringList availableInstruments() const;
    int currentInstrumentIndex() const;
    void setCurrentInstrumentIndex(int index);
    int selectedInstrumentStaffCount() const;
    int viewMode() const;
    void setViewMode(int mode);
    qreal tempoMultiplier() const;
    void setTempoMultiplier(qreal multiplier);
    int followYouTolerance() const;
    void setFollowYouTolerance(int tolerance);
    QString followYouToleranceDescription() const;
    static QString toleranceDescription(int tolerance);
    int transposeOffset() const;
    int currentExpectedNote() const;
    QList<int> expectedNotes() const;
    QString currentChordName() const;
    QRectF currentChordLogicalRect() const;
    qreal firstChordLogicalCenterX() const;
    qreal lastChordLogicalCenterX() const;
    const std::vector<WrongNoteIndicator> &wrongNoteIndicators() const;
    Q_INVOKABLE void seekToLogicalX(qreal x);

public Q_SLOTS:
    bool openFile(const QUrl &fileUrl);
    bool openFilePath(const QString &filePath);
    bool reloadFile();
    void reloadPlayback();
    void play();
    void pause();
    void stop();
    void togglePlayPause();
    void transposeUp();
    void transposeDown();
    void resetTranspose();
    bool setTransposeOffset(int targetOffset);
    int keySignatureOverride() const;
    bool setKeySignatureOverride(int key);
    void resetKeySignatureOverride();
    void onNotePlayed(int pitch, int velocity);
    void onNoteReleased(int pitch);
    void clearWrongNotes();
    bool performHapticFeedback();

Q_SIGNALS:
    void fileOpened(const QString &filePath);
    void scoreChanged();
    void playingChanged();
    void playModeChanged();
    void practiceHandChanged();
    void availableInstrumentsChanged();
    void currentInstrumentIndexChanged();
    void viewModeChanged();
    void tempoMultiplierChanged();
    void followYouToleranceChanged();
    void transposeOffsetChanged();
    void keySignatureOverrideChanged();
    void expectedNoteChanged();
    void practiceRangeChanged();
    void noteMatched(int pitch, bool correct);
    void stopped();
    void wrongNotesChanged();
    void wrongNotePlayed(int pitch, int velocity);
    void wrongNoteReleased(int pitch);
    void allWrongNotesStopped();
    void openFileError(const QString &filePath, const QString &errorMessage);
    void conductorError(const QString &errorMessage);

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

    bool applyTransformations(int targetKeyOverride, int targetTransposeOffset);
    void parseScoreChords(bool resetRating = true);
    void applyPlaybackNoteFiltering();
    bool shouldPlayNoteOnStaff(int staffIndex) const;
    void updateStaffStyling();
    void resetChords(std::size_t fromIndex = 0);
    void highlightCurrentNotes(bool active);
    void setupPlaybackListeners();
    void onPlaybackPositionChanged(muse::secs_t secs);
    void applyTempoMultiplier();
    bool hasRequiredNotes(const PracticeChord &chord) const;
    int countPracticeNotes() const;
    qreal chordLogicalCenterX(const PracticeChord &chord) const;
    std::size_t activeChordIndex() const;
    bool currentPlaybackContext(int &tick, FollowYouTracker::TimingWindow &window) const;
    void syncFollowYouToPlayback();
    void handleFollowYouNotePlayed(int pitch, int velocity);
    void recordWrongNote(int pitch, std::size_t chordIdx);
    void updateAvailableInstruments();
    mu::engraving::Part *currentPart() const;
    mu::engraving::Score *currentScore() const;
    muse::modularity::ModulesContextIoC *ioc() const
    {
        return muse::modularity::ioc(iocContext());
    }

    Rating m_rating;
    PlayMode m_playMode;
    PracticeHand m_practiceHand;
    QStringList m_availableInstruments;
    int m_currentInstrumentIndex;
    ViewMode m_viewMode;
    int m_transposeOffset;
    int m_keySignatureOverride = AutoKeySignature;
    int m_appliedKeyOverride = AutoKeySignature;
    int m_appliedTransposeOffset = 0;
    QString m_filePath;
    QString m_scoreTitle;
    std::vector<PracticeChord> m_practiceChords;
    FollowYouTracker m_followYou;
    std::size_t m_currentChordIndex;
    std::vector<WrongNoteIndicator> m_wrongNoteIndicators;
    std::vector<int> m_lastCompletedPlayAlongChordPitches;
    std::chrono::steady_clock::time_point m_lastCompletedPlayAlongChordTime;
    QTimer m_tempoDebounceTimer;
    double m_pendingTempoMultiplier;
    int m_followYouTolerance;
};

inline bool Conductor::performHapticFeedback()
{
    return QtUtilities::performHapticFeedback();
}

} // namespace PianoBooster

#endif // PIANOBOOSTER_CONDUCTOR_H
