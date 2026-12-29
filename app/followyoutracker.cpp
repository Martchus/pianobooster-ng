#include "followyoutracker.h"

#include <algorithm>

namespace PianoBooster {

namespace {
constexpr auto defaultChordGracePeriod = std::chrono::milliseconds(100);
}

void FollowYouTracker::setChords(std::vector<Chord> chords)
{
    m_chords = std::move(chords);
    reset();
}

void FollowYouTracker::setHand(Hand hand)
{
    m_hand = hand;
    advancePastCompletedChords();
}

void FollowYouTracker::reset()
{
    m_currentChordIndex = 0;
    m_waitingForPlayer = false;
    m_lastCompletedChordPitches.clear();
    for (auto &chord : m_chords) {
        chord.matchedNotes.assign(chord.pitches.size(), false);
        chord.completed = false;
    }
    advancePastCompletedChords();
}

void FollowYouTracker::seekToChord(std::size_t chordIndex)
{
    if (chordIndex >= m_chords.size()) {
        return;
    }
    m_waitingForPlayer = false;
    m_lastCompletedChordPitches.clear();
    m_currentChordIndex = chordIndex;
    for (auto i = chordIndex; i < m_chords.size(); ++i) {
        auto &chord = m_chords[i];
        chord.matchedNotes.assign(chord.pitches.size(), false);
        chord.completed = false;
    }
    advancePastCompletedChords();
}

std::size_t FollowYouTracker::currentChordIndex() const
{
    return m_currentChordIndex;
}

const FollowYouTracker::Chord *FollowYouTracker::currentChord() const
{
    return m_currentChordIndex < m_chords.size() ? &m_chords[m_currentChordIndex] : nullptr;
}

std::vector<int> FollowYouTracker::expectedNotes() const
{
    auto result = std::vector<int>();
    const auto *chord = currentChord();
    if (!chord) {
        return result;
    }

    for (auto i = std::size_t(0); i < chord->pitches.size(); ++i) {
        if (!isNoteRequired(*chord, i)) {
            continue;
        }
        if (i < chord->matchedNotes.size() && chord->matchedNotes[i]) {
            continue;
        }
        if (std::find(result.begin(), result.end(), chord->pitches[i]) == result.end()) {
            result.push_back(chord->pitches[i]);
        }
    }
    return result;
}

bool FollowYouTracker::isWaitingForPlayer() const
{
    return m_waitingForPlayer;
}

void FollowYouTracker::clearWaitingForPlayer()
{
    m_waitingForPlayer = false;
}

FollowYouTracker::PlaybackUpdate FollowYouTracker::updatePlaybackPosition(int tick, const TimingWindow &window)
{
    auto result = PlaybackUpdate();
    const auto previousIndex = m_currentChordIndex;
    advancePastCompletedChords();
    result.currentChordChanged = previousIndex != m_currentChordIndex;

    if (m_currentChordIndex >= m_chords.size()) {
        m_waitingForPlayer = false;
        return result;
    }

    const auto &chord = m_chords[m_currentChordIndex];
    if (!m_waitingForPlayer && tick > chord.tick + window.afterTicks) {
        m_waitingForPlayer = true;
        result.startedWaitingForPlayer = true;
    }
    return result;
}

FollowYouTracker::NoteResult FollowYouTracker::onNotePlayed(int pitch, int tick, const TimingWindow &window)
{
    auto result = NoteResult();
    if (tryMatchTrailingChordNote(pitch, result)) {
        return result;
    }

    const auto previousIndex = m_currentChordIndex;
    advancePastCompletedChords();
    result.currentChordChanged = previousIndex != m_currentChordIndex;

    if (m_currentChordIndex >= m_chords.size()) {
        return result;
    }

    auto &chord = m_chords[m_currentChordIndex];
    const auto isInWindow = tick >= chord.tick - window.beforeTicks && tick <= chord.tick + window.afterTicks;
    if (!m_waitingForPlayer && !isInWindow) {
        return result;
    }

    for (auto i = std::size_t(0); i < chord.pitches.size(); ++i) {
        if (!isNoteRequired(chord, i) || (i < chord.matchedNotes.size() && chord.matchedNotes[i])) {
            continue;
        }
        if (chord.pitches[i] != pitch) {
            continue;
        }
        chord.matchedNotes[i] = true;
        result.matched = true;
        result.chordIndex = m_currentChordIndex;
        result.noteIndices.push_back(i);
        result.noteIndex = i;
    }
    if (!result.matched) {
        for (auto i = std::size_t(0); i < chord.pitches.size(); ++i) {
            if (isNoteRequired(chord, i) && chord.pitches[i] == pitch && i < chord.matchedNotes.size() && chord.matchedNotes[i]) {
                result.alreadyMatched = true;
                result.chordIndex = m_currentChordIndex;
                result.noteIndex = i;
                return result;
            }
        }
        return result;
    }

    if (chordIsComplete(chord)) {
        chord.completed = true;
        result.chordCompleted = true;
        result.resumePlayback = m_waitingForPlayer;
        m_waitingForPlayer = false;

        m_lastCompletedChordPitches.clear();
        for (auto i = std::size_t(0); i < chord.pitches.size(); ++i) {
            if (isNoteRequired(chord, i)) {
                m_lastCompletedChordPitches.push_back(chord.pitches[i]);
            }
        }
        m_lastCompletedChordPitches.erase(
            std::remove(m_lastCompletedChordPitches.begin(), m_lastCompletedChordPitches.end(), pitch),
            m_lastCompletedChordPitches.end());
        m_lastCompletedChordTime = std::chrono::steady_clock::now();

        const auto completedIndex = m_currentChordIndex;
        advancePastCompletedChords();
        result.currentChordChanged = result.currentChordChanged || completedIndex != m_currentChordIndex;
    }
    return result;
}

bool FollowYouTracker::tryMatchTrailingChordNote(int pitch, NoteResult &result)
{
    if (m_lastCompletedChordPitches.empty()) {
        return false;
    }

    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - m_lastCompletedChordTime);
    if (elapsed > defaultChordGracePeriod) {
        m_lastCompletedChordPitches.clear();
        return false;
    }

    auto it = std::find(m_lastCompletedChordPitches.begin(), m_lastCompletedChordPitches.end(), pitch);
    if (it == m_lastCompletedChordPitches.end()) {
        return false;
    }

    m_lastCompletedChordPitches.erase(
        std::remove(m_lastCompletedChordPitches.begin(), m_lastCompletedChordPitches.end(), pitch),
        m_lastCompletedChordPitches.end());
    result.alreadyMatched = true;
    return true;
}

bool FollowYouTracker::hasRequiredNotes(const Chord &chord) const
{
    for (auto i = std::size_t(0); i < chord.staffIndices.size(); ++i) {
        if (isNoteRequired(chord, i)) {
            return true;
        }
    }
    return false;
}

bool FollowYouTracker::isNoteRequired(const Chord &chord, std::size_t noteIndex) const
{
    if (noteIndex >= chord.staffIndices.size()) {
        return false;
    }
    switch (m_hand) {
    case Hand::Both:
        return true;
    case Hand::Right:
        return chord.staffIndices[noteIndex] == 0;
    case Hand::Left:
        return chord.staffIndices[noteIndex] != 0;
    }
    return false;
}

bool FollowYouTracker::chordIsComplete(const Chord &chord) const
{
    for (auto i = std::size_t(0); i < chord.pitches.size(); ++i) {
        if (!isNoteRequired(chord, i)) {
            continue;
        }
        if (i >= chord.matchedNotes.size() || !chord.matchedNotes[i]) {
            return false;
        }
    }
    return true;
}

void FollowYouTracker::advancePastCompletedChords()
{
    while (m_currentChordIndex < m_chords.size()) {
        const auto &chord = m_chords[m_currentChordIndex];
        if (hasRequiredNotes(chord) && !chord.completed) {
            break;
        }
        ++m_currentChordIndex;
    }
}

} // namespace PianoBooster
