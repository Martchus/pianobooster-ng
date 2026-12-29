#ifndef PIANOBOOSTER_FOLLOWYOUTRACKER_H
#define PIANOBOOSTER_FOLLOWYOUTRACKER_H

#include <chrono>
#include <cstddef>
#include <vector>

namespace PianoBooster {

/*!
 * \brief The FollowYouTracker class implements the timing and note matching logic for "Follow You" mode.
 *
 * The class is independent of MuseScore and playback classes so its behavior can be unit-tested easily.
 * It expects ticks from the playback timeline and provides the timing window in the same unit. The caller
 * is responsible for pausing/resuming playback according to the returned information.
 */
class FollowYouTracker {
public:
    enum class Hand {
        Both,
        Right,
        Left,
    };

    struct Chord {
        int tick = 0;
        std::vector<int> pitches;
        std::vector<int> staffIndices;
        std::vector<bool> matchedNotes;
        bool completed = false;
    };

    struct TimingWindow {
        int beforeTicks = 0;
        int afterTicks = 0;
    };

    struct PlaybackUpdate {
        bool currentChordChanged = false;
        bool startedWaitingForPlayer = false;
    };

    struct NoteResult {
        bool matched = false;
        bool alreadyMatched = false;
        bool chordCompleted = false;
        bool resumePlayback = false;
        bool currentChordChanged = false;
        std::size_t chordIndex = 0;
        std::vector<std::size_t> noteIndices;
        std::size_t noteIndex = 0;
    };

    /*!
     * \brief Replaces the chord list and resets all practice progress.
     */
    void setChords(std::vector<Chord> chords);

    /*!
     * \brief Selects which hand's notes are considered relevant.
     */
    void setHand(Hand hand);

    /*!
     * \brief Resets all matching and playback progress to the beginning.
     */
    void reset();

    /*!
     * \brief Moves the focus to the given chord and resets progress for that and all subsequent chords.
     */
    void seekToChord(std::size_t chordIndex);

    std::size_t currentChordIndex() const;
    const Chord *currentChord() const;

    /*!
     * \brief Returns the required pitches of the current chord that have not been played yet.
     */
    std::vector<int> expectedNotes() const;

    /*!
     * \brief Indicates whether playback was interrupted because notes were missed.
     */
    bool isWaitingForPlayer() const;

    /*!
     * \brief Leaves the waiting state without resuming playback automatically.
     */
    void clearWaitingForPlayer();

    /*!
     * \brief Advances the current chord based on the playback position.
     *
     * \returns Information about index changes and whether playback should be paused because the timing window passed.
     */
    PlaybackUpdate updatePlaybackPosition(int tick, const TimingWindow &window);

    /*!
     * \brief Consumes a played note if it belongs to the current chord and is within the timing window.
     *
     * When the tracker is waiting for the player, the timing window is ignored so a late note can resume playback.
     *
     * \returns The matching result including whether playback should be resumed.
     */
    NoteResult onNotePlayed(int pitch, int tick, const TimingWindow &window);

private:
    bool hasRequiredNotes(const Chord &chord) const;
    bool isNoteRequired(const Chord &chord, std::size_t noteIndex) const;
    bool chordIsComplete(const Chord &chord) const;
    void advancePastCompletedChords();
    bool tryMatchTrailingChordNote(int pitch, NoteResult &result);

    std::vector<Chord> m_chords;
    std::size_t m_currentChordIndex = 0;
    Hand m_hand = Hand::Both;
    bool m_waitingForPlayer = false;
    std::vector<int> m_lastCompletedChordPitches;
    std::chrono::steady_clock::time_point m_lastCompletedChordTime;
};

} // namespace PianoBooster

#endif // PIANOBOOSTER_FOLLOWYOUTRACKER_H
