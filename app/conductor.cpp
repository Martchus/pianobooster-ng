#include "conductor.h"

#include <algorithm>
#include <cmath>

#include <QDebug>
#include <QFileInfo>

#include "project/inotationproject.h"
#include "project/iprojectcreator.h"
#include "project/iprojectsession.h"
#include "playback/iplaybackcontroller.h"

#include "notation/inotation.h"
#include "notation/inotationelements.h"
#include "notation/inotationinteraction.h"
#include "notation/inotationmidiinput.h"
#include "notation/inotationplayback.h"
#include "notation/imasternotation.h"
#include "midi/midievent.h"

#include "engraving/dom/score.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/note.h"
#include "engraving/dom/noteval.h"
#include "engraving/dom/mscore.h"
#include "engraving/dom/system.h"
#include "engraving/dom/page.h"
#include "engraving/style/style.h"

namespace PianoBooster {

namespace {

QString pitchToName(int pitch)
{
    static constexpr const char *const noteNames[] = {
        "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
    };
    if (pitch < 0 || pitch > 127) {
        return QString();
    }
    auto octave = int(pitch / 12) - 1;
    auto name = noteNames[pitch % 12];
    return QStringLiteral("%1%2").arg(name).arg(octave);
}

} // namespace

Conductor::Conductor(const muse::modularity::ContextPtr &iocCtx, QObject *parent)
    : QObject(parent)
    , muse::Contextable(iocCtx)
    , m_playMode(FollowYou)
    , m_practiceHand(BothHands)
    , m_viewMode(LineMode)
    , m_transposeOffset(0)
    , m_currentChordIndex(0)
    , m_waitingForPlayer(false)
    , m_pendingTempoMultiplier(1.0)
    , m_currentPlaybackSecs(0.0)
{
    m_tempoDebounceTimer.setSingleShot(true);
    connect(&m_tempoDebounceTimer, &QTimer::timeout, this, [this]() {
        applyTempoMultiplier();
    });
    setupPlaybackListeners();
}

Conductor::~Conductor()
{
}

Rating *Conductor::rating()
{
    return &m_rating;
}

bool Conductor::hasScore() const
{
    auto session = ioc()->resolve<mu::project::IProjectSession>("project");
    return session && session->currentNotation() != nullptr;
}

QString Conductor::scoreTitle() const
{
    return m_scoreTitle;
}

bool Conductor::isPlaying() const
{
    auto playback = ioc()->resolve<mu::playback::IPlaybackState>("playback");
    return playback && playback->isPlaying();
}

int Conductor::playMode() const
{
    return static_cast<int>(m_playMode);
}

void Conductor::setPlayMode(int mode)
{
    auto newMode = static_cast<PlayMode>(mode);
    if (m_playMode != newMode) {
        if (m_waitingForPlayer && newMode == PlayAlong) {
            m_waitingForPlayer = false;
            auto playback = ioc()->resolve<mu::playback::IPlaybackController>("playback");
            if (playback) {
                playback->play();
            }
        }
        m_playMode = newMode;
        Q_EMIT playModeChanged();
    }
}

int Conductor::practiceHand() const
{
    return static_cast<int>(m_practiceHand);
}

void Conductor::setPracticeHand(int hand)
{
    auto newHand = static_cast<PracticeHand>(hand);
    if (m_practiceHand != newHand) {
        highlightCurrentNotes(false);
        m_practiceHand = newHand;
        updateStaffStyling();
        highlightCurrentNotes(true);
        m_rating.reset();
        m_rating.addTotalNotes(countPracticeNotes());

        Q_EMIT practiceHandChanged();
        Q_EMIT expectedNoteChanged();
    }
}

int Conductor::viewMode() const
{
    return static_cast<int>(m_viewMode);
}

void Conductor::setViewMode(int mode)
{
    auto newMode = static_cast<ViewMode>(mode);
    if (m_viewMode == newMode) {
        return;
    }
    m_viewMode = newMode;

    auto session = ioc()->resolve<mu::project::IProjectSession>("project");
    if (session && session->currentNotation()) {
        auto notation = session->currentNotation();
        auto targetLayout = m_viewMode == LineMode
            ? mu::engraving::LayoutMode::LINE
            : mu::engraving::LayoutMode::PAGE;
        notation->setViewMode(targetLayout);
        parseScoreChords();
    }

    Q_EMIT viewModeChanged();
    Q_EMIT expectedNoteChanged();
}

qreal Conductor::tempoMultiplier() const
{
    if (m_tempoDebounceTimer.isActive()) {
        return m_pendingTempoMultiplier;
    }
    auto playback = ioc()->resolve<mu::playback::IPlaybackController>("playback");
    return playback ? playback->tempoMultiplier() : 1.0;
}

void Conductor::setTempoMultiplier(qreal multiplier)
{
    if (multiplier <= 0.0 || std::isnan(multiplier)) {
        return;
    }
    if (std::abs(tempoMultiplier() - multiplier) < 0.005) {
        return;
    }

    m_pendingTempoMultiplier = static_cast<double>(multiplier);

    if (isPlaying()) {
        m_tempoDebounceTimer.start(150);
        Q_EMIT tempoMultiplierChanged();
    } else {
        applyTempoMultiplier();
    }
}

void Conductor::applyTempoMultiplier()
{
    m_tempoDebounceTimer.stop();
    auto playback = ioc()->resolve<mu::playback::IPlaybackController>("playback");
    if (playback) {
        playback->setTempoMultiplier(m_pendingTempoMultiplier);
        Q_EMIT tempoMultiplierChanged();
    }
}

int Conductor::transposeOffset() const
{
    return m_transposeOffset;
}

QList<int> Conductor::expectedNotes() const
{
    auto result = QList<int>();
    if (m_practiceChords.empty()) {
        return result;
    }

    auto activeIdx = m_currentChordIndex;
    while (activeIdx < m_practiceChords.size() && !hasRequiredNotes(m_practiceChords[activeIdx])) {
        ++activeIdx;
    }

    if (activeIdx < m_practiceChords.size()) {
        const auto &chord = m_practiceChords[activeIdx];
        for (auto i = std::size_t(0); i < chord.pitches.size(); ++i) {
            auto staffIdx = chord.staffIndices[i];
            if (m_practiceHand == RightHand && staffIdx != 0) {
                continue;
            }
            if (m_practiceHand == LeftHand && staffIdx == 0) {
                continue;
            }
            if (i < chord.matchedNotes.size() && chord.matchedNotes[i]) {
                continue;
            }
            if (!result.contains(chord.pitches[i])) {
                result.append(chord.pitches[i]);
            }
        }
    }
    return result;
}

int Conductor::currentExpectedNote() const
{
    auto notes = expectedNotes();
    return notes.isEmpty() ? -1 : notes.front();
}

QString Conductor::currentChordName() const
{
    auto notes = expectedNotes();
    if (notes.isEmpty()) {
        return QString();
    }
    auto names = QStringList();
    for (auto p : notes) {
        names.append(pitchToName(p));
    }
    return names.join(QStringLiteral(" + "));
}

QRectF Conductor::currentChordLogicalRect() const
{
    if (m_practiceChords.empty() || m_currentChordIndex >= m_practiceChords.size()) {
        return QRectF();
    }

    const auto &chord = m_practiceChords[m_currentChordIndex];
    if (chord.notePtrs.empty()) {
        qWarning() << "currentChordLogicalRect: chord.notePtrs empty";
        return QRectF();
    }

    auto *note = chord.notePtrs.front();
    if (!note || !note->chord()) {
        qWarning() << "currentChordLogicalRect: note or note->chord is null";
        return QRectF();
    }

    auto *ch = note->chord();
    auto *measure = ch->measure();
    if (!measure || !measure->system()) {
        qWarning() << "currentChordLogicalRect: measure or system is null";
        return QRectF();
    }

    auto *score = currentScore();
    if (!score) {
        qWarning() << "currentChordLogicalRect: score is null";
        return QRectF();
    }

    auto *system = measure->system();
    auto spatium = score->style().spatium();
    auto noteX = ch->canvasPos().x();

    auto systemBottomY = double(0.0);
    for (auto i = std::size_t(0); i < score->nstaves(); ++i) {
        auto *ss = system->staff(i);
        if (ss && ss->show()) {
            systemBottomY = ss->bbox().bottom();
        }
    }

    auto x = noteX - spatium;
    auto y = system->staffCanvasYpage(0) - 3.0 * spatium;
    auto w = 0.4 * spatium;
    auto h = systemBottomY + 6.0 * spatium;

    qWarning() << "currentChordLogicalRect:" << x << y << w << h;
    return QRectF(x, y, std::max(w, 2.0), std::max(h, 10.0));
}

qreal Conductor::currentPlaybackLogicalX() const
{
    if (m_practiceChords.empty()) {
        return 0.0;
    }

    auto session = ioc()->resolve<mu::project::IProjectSession>("project");
    if (!session || !session->currentNotation() || !session->currentNotation()->masterNotation()) {
        return m_practiceChords[m_currentChordIndex].canvasX;
    }

    auto playback = session->currentNotation()->masterNotation()->playback();
    if (!playback) {
        return m_practiceChords[m_currentChordIndex].canvasX;
    }

    auto tick = static_cast<int>(playback->secToTick(m_currentPlaybackSecs));

    auto it = std::upper_bound(m_practiceChords.begin(), m_practiceChords.end(), tick, [](int t, const PracticeChord &c) {
        return t < c.tick;
    });

    if (it == m_practiceChords.begin()) {
        return m_practiceChords.front().canvasX;
    }
    if (it == m_practiceChords.end()) {
        return m_practiceChords.back().canvasX;
    }

    const auto &prev = *(it - 1);
    const auto &next = *it;

    if (next.tick <= prev.tick) {
        return prev.canvasX;
    }

    auto ratio = static_cast<double>(tick - prev.tick) / static_cast<double>(next.tick - prev.tick);
    return prev.canvasX + ratio * (next.canvasX - prev.canvasX);
}

bool Conductor::openFile(const QUrl &fileUrl)
{
    auto localPath = fileUrl.toLocalFile();
    if (localPath.isEmpty()) {
        localPath = fileUrl.toString();
    }
    return openFilePath(localPath);
}

bool Conductor::openFilePath(const QString &filePath)
{
    auto creator = muse::modularity::globalIoc()->resolve<mu::project::IProjectCreator>("project");
    auto session = ioc()->resolve<mu::project::IProjectSession>("project");
    if (!creator || !session) {
        qWarning() << "IProjectCreator or IProjectSession could not be resolved.";
        return false;
    }

    auto project = creator->newProject(iocContext());
    if (!project) {
        qWarning() << "Failed to instantiate new project.";
        return false;
    }

    auto stdPath = filePath.toStdString();
    auto params = mu::project::OpenParams();
    params.forceMode = true;
    auto ret = project->load(stdPath, params);
    if (!ret) {
        qWarning() << "Failed to load score file:" << filePath << "Error:" << QString::fromStdString(ret.toString());
        return false;
    }

    session->setProject(project);

    auto fileInfo = QFileInfo(filePath);
    m_scoreTitle = fileInfo.fileName();

    // Set layout according to current view mode
    if (session->currentNotation()) {
        auto notation = session->currentNotation();
        auto targetLayout = m_viewMode == LineMode
            ? mu::engraving::LayoutMode::LINE
            : mu::engraving::LayoutMode::PAGE;
        notation->setViewMode(targetLayout);
    }

    m_rating.reset();
    m_transposeOffset = 0;
    setupPlaybackListeners();
    parseScoreChords();
    updateStaffStyling();

    Q_EMIT scoreChanged();
    Q_EMIT expectedNoteChanged();
    Q_EMIT transposeOffsetChanged();
    return true;
}

void Conductor::play()
{
    auto playback = ioc()->resolve<mu::playback::IPlaybackController>("playback");
    if (playback) {
        playback->play();
        Q_EMIT playingChanged();
    }
}

void Conductor::pause()
{
    m_waitingForPlayer = false;
    auto playback = ioc()->resolve<mu::playback::IPlaybackController>("playback");
    if (playback) {
        playback->pause();
        Q_EMIT playingChanged();
    }
}

void Conductor::stop()
{
    m_waitingForPlayer = false;
    m_currentPlaybackSecs = 0.0;
    auto playback = ioc()->resolve<mu::playback::IPlaybackController>("playback");
    if (playback) {
        playback->stop();
        playback->seekBeat(0, 0);
        highlightCurrentNotes(false);
        m_currentChordIndex = 0;
        for (auto &chord : m_practiceChords) {
            std::fill(chord.matchedNotes.begin(), chord.matchedNotes.end(), false);
            chord.completed = false;
        }
        highlightCurrentNotes(true);
        Q_EMIT playingChanged();
        Q_EMIT expectedNoteChanged();
    }
}

void Conductor::togglePlayPause()
{
    if (isPlaying()) {
        pause();
    } else {
        play();
    }
}

void Conductor::transposeUp()
{
    auto session = ioc()->resolve<mu::project::IProjectSession>("project");
    if (!session || !session->currentNotation()) {
        return;
    }

    auto notation = session->currentNotation();
    if (notation->interaction()) {
        notation->interaction()->transposeSemitone(1);
        m_transposeOffset += 1;
        parseScoreChords();
        Q_EMIT transposeOffsetChanged();
        Q_EMIT expectedNoteChanged();
    }
}

void Conductor::transposeDown()
{
    auto session = ioc()->resolve<mu::project::IProjectSession>("project");
    if (!session || !session->currentNotation()) {
        return;
    }

    auto notation = session->currentNotation();
    if (notation->interaction()) {
        notation->interaction()->transposeSemitone(-1);
        m_transposeOffset -= 1;
        parseScoreChords();
        Q_EMIT transposeOffsetChanged();
        Q_EMIT expectedNoteChanged();
    }
}

void Conductor::resetTranspose()
{
    if (m_transposeOffset == 0) {
        return;
    }

    auto session = ioc()->resolve<mu::project::IProjectSession>("project");
    if (!session || !session->currentNotation()) {
        return;
    }

    auto notation = session->currentNotation();
    if (notation->interaction()) {
        notation->interaction()->transposeSemitone(-m_transposeOffset);
        m_transposeOffset = 0;
        parseScoreChords();
        Q_EMIT transposeOffsetChanged();
        Q_EMIT expectedNoteChanged();
    }
}

void Conductor::onNotePlayed(int pitch, int velocity)
{
    // Sound note via notation's MIDI input preview pipeline
    auto session = ioc()->resolve<mu::project::IProjectSession>("project");
    if (session && session->currentNotation()) {
        auto notation = session->currentNotation();
        if (notation->midiInput()) {
            auto ev = muse::midi::Event();
            ev.setMessageType(muse::midi::Event::MessageType::ChannelVoice10);
            ev.setOpcode(muse::midi::Event::Opcode::NoteOn);
            ev.setNote(static_cast<uint8_t>(pitch));
            ev.setVelocity7(static_cast<uint8_t>(velocity));
            notation->midiInput()->onMidiEventReceived(ev);
        }
    }

    if (m_practiceChords.empty()) {
        return;
    }

    auto activeIdx = std::size_t(m_practiceChords.size());

    if (m_waitingForPlayer) {
        activeIdx = m_currentChordIndex;
    } else if (isPlaying()) {
        if (session && session->currentNotation() && session->currentNotation()->masterNotation()) {
            auto playback = session->currentNotation()->masterNotation()->playback();
            if (playback) {
                for (auto idx = m_currentChordIndex; idx < m_practiceChords.size(); ++idx) {
                    const auto &chord = m_practiceChords[idx];
                    if (!hasRequiredNotes(chord) || chord.completed) {
                        continue;
                    }
                    auto chordSecs = playback->playedTickToSec(static_cast<muse::midi::tick_t>(std::max(0, chord.tick)));
                    if (chordSecs - TIMING_WINDOW_SECS > m_currentPlaybackSecs) {
                        break;
                    }
                    if (std::abs(m_currentPlaybackSecs - chordSecs) <= TIMING_WINDOW_SECS) {
                        for (auto i = std::size_t(0); i < chord.pitches.size(); ++i) {
                            if (chord.pitches[i] == pitch && (!chord.matchedNotes.empty() && !chord.matchedNotes[i])) {
                                auto staffIdx = chord.staffIndices[i];
                                if ((m_practiceHand == BothHands) ||
                                    (m_practiceHand == RightHand && staffIdx == 0) ||
                                    (m_practiceHand == LeftHand && staffIdx != 0)) {
                                    activeIdx = idx;
                                    break;
                                }
                            }
                        }
                        if (activeIdx < m_practiceChords.size()) {
                            break;
                        }
                    }
                }
            }
        }
    } else {
        activeIdx = m_currentChordIndex;
        while (activeIdx < m_practiceChords.size() && !hasRequiredNotes(m_practiceChords[activeIdx])) {
            ++activeIdx;
        }
    }

    if (activeIdx >= m_practiceChords.size()) {
        m_rating.addWrongNotes(1);
        m_rating.calculateAccuracy(m_playMode == PlayAlong);
        Q_EMIT noteMatched(pitch, false);
        return;
    }

    auto &currentChord = m_practiceChords[activeIdx];
    auto matched = bool(false);

    auto isNoteRequired = [this, &currentChord](std::size_t idx) {
        auto staffIdx = currentChord.staffIndices[idx];
        if (m_practiceHand == RightHand && staffIdx != 0) {
            return false;
        }
        if (m_practiceHand == LeftHand && staffIdx == 0) {
            return false;
        }
        return true;
    };

    for (auto i = std::size_t(0); i < currentChord.pitches.size(); ++i) {
        if (!isNoteRequired(i)) {
            continue;
        }

        if (i < currentChord.matchedNotes.size() && !currentChord.matchedNotes[i] && currentChord.pitches[i] == pitch) {
            matched = true;
            currentChord.matchedNotes[i] = true;
            if (currentChord.notePtrs[i]) {
                currentChord.notePtrs[i]->setColor(muse::draw::Color(40, 180, 40)); // Hit color (green)
            }
            break;
        }
    }

    if (matched) {
        m_rating.addPlayedNotes(1);
        m_rating.calculateAccuracy(m_playMode == PlayAlong);
        Q_EMIT noteMatched(pitch, true);

        auto allMatched = bool(true);
        for (auto i = std::size_t(0); i < currentChord.pitches.size(); ++i) {
            if (isNoteRequired(i) && (i >= currentChord.matchedNotes.size() || !currentChord.matchedNotes[i])) {
                allMatched = false;
                break;
            }
        }

        if (allMatched) {
            currentChord.completed = true;
            if (m_playMode == FollowYou) {
                if (m_waitingForPlayer) {
                    m_waitingForPlayer = false;
                    auto playback = ioc()->resolve<mu::playback::IPlaybackController>("playback");
                    if (playback) {
                        playback->play();
                    }
                } else if (!isPlaying()) {
                    if (activeIdx > m_currentChordIndex) {
                        m_currentChordIndex = activeIdx;
                    }
                    advancePracticeChord();
                }
            }
        } else {
            Q_EMIT expectedNoteChanged();
        }
    } else {
        m_rating.addWrongNotes(1);
        m_rating.calculateAccuracy(m_playMode == PlayAlong);
        Q_EMIT noteMatched(pitch, false);
    }
}

void Conductor::onNoteReleased(int pitch)
{
    auto session = ioc()->resolve<mu::project::IProjectSession>("project");
    if (session && session->currentNotation()) {
        auto notation = session->currentNotation();
        if (notation->midiInput()) {
            auto ev = muse::midi::Event();
            ev.setMessageType(muse::midi::Event::MessageType::ChannelVoice10);
            ev.setOpcode(muse::midi::Event::Opcode::NoteOff);
            ev.setNote(static_cast<uint8_t>(pitch));
            notation->midiInput()->onMidiEventReceived(ev);
        }
    }
}

void Conductor::seekToLogicalX(qreal x)
{
    if (m_practiceChords.empty()) {
        return;
    }

    auto it = std::lower_bound(m_practiceChords.begin(), m_practiceChords.end(), x, [](const PracticeChord &c, double val) {
        return c.canvasX < val;
    });

    auto targetIndex = std::size_t(0);
    if (it == m_practiceChords.end()) {
        targetIndex = m_practiceChords.size() - 1;
    } else if (it == m_practiceChords.begin()) {
        targetIndex = 0;
    } else {
        auto prev = it - 1;
        if (std::abs(prev->canvasX - x) <= std::abs(it->canvasX - x)) {
            targetIndex = static_cast<std::size_t>(std::distance(m_practiceChords.begin(), prev));
        } else {
            targetIndex = static_cast<std::size_t>(std::distance(m_practiceChords.begin(), it));
        }
    }

    if (targetIndex != m_currentChordIndex) {
        m_waitingForPlayer = false;
        highlightCurrentNotes(false);
        m_currentChordIndex = targetIndex;
        auto &chord = m_practiceChords[m_currentChordIndex];
        std::fill(chord.matchedNotes.begin(), chord.matchedNotes.end(), false);
        chord.completed = false;
        highlightCurrentNotes(true);

        auto playback = ioc()->resolve<mu::playback::IPlaybackController>("playback");
        if (playback && !m_practiceChords[m_currentChordIndex].notePtrs.empty()) {
            auto *note = m_practiceChords[m_currentChordIndex].notePtrs.front();
            playback->seekElement(note, false);
        }

        Q_EMIT expectedNoteChanged();
    }
}

void Conductor::setupPlaybackListeners()
{
    auto playback = ioc()->resolve<mu::playback::IPlaybackState>("playback");
    if (!playback) {
        return;
    }

    playback->isPlayingChanged().onReceive(this, [this](bool) {
        Q_EMIT playingChanged();
    }, muse::async::Asyncable::Mode::SetReplace);

    playback->playbackPositionChanged().onReceive(this, [this](muse::secs_t secs) {
        onPlaybackPositionChanged(secs);
    }, muse::async::Asyncable::Mode::SetReplace);
}

void Conductor::onPlaybackPositionChanged(muse::secs_t secs)
{
    m_currentPlaybackSecs = secs;
    if (m_practiceChords.empty()) {
        return;
    }

    auto session = ioc()->resolve<mu::project::IProjectSession>("project");
    if (!session || !session->currentNotation() || !session->currentNotation()->masterNotation()) {
        return;
    }

    auto playback = session->currentNotation()->masterNotation()->playback();
    if (!playback) {
        return;
    }

    auto tick = playback->secToTick(secs);

    if (m_playMode == FollowYou) {
        while (m_currentChordIndex < m_practiceChords.size()) {
            const auto &currentChord = m_practiceChords[m_currentChordIndex];
            if (static_cast<int>(tick) < currentChord.tick) {
                break;
            }

            // Playback has reached or passed this chord's tick.
            // If this chord has no notes for the selected practice hand, advance past it:
            if (!hasRequiredNotes(currentChord)) {
                highlightCurrentNotes(false);
                ++m_currentChordIndex;
                highlightCurrentNotes(true);
                Q_EMIT expectedNoteChanged();
                continue;
            }

            // This chord has notes for the selected hand.
            if (!currentChord.completed) {
                auto chordSecs = playback->playedTickToSec(static_cast<muse::midi::tick_t>(std::max(0, currentChord.tick)));
                if (secs >= chordSecs + TIMING_WINDOW_SECS) {
                    auto playbackController = ioc()->resolve<mu::playback::IPlaybackController>("playback");
                    if (playbackController && playbackController->isPlaying()) {
                        m_waitingForPlayer = true;
                        playbackController->pause();
                    }
                    return;
                }
                // Within grace window: allow playback to continue uninterrupted
                break;
            }

            // Chord was completed by player, advance past it
            highlightCurrentNotes(false);
            ++m_currentChordIndex;
            highlightCurrentNotes(true);
            Q_EMIT expectedNoteChanged();
        }
        Q_EMIT playbackPositionChanged();
        return;
    }

    auto it = std::lower_bound(m_practiceChords.begin(), m_practiceChords.end(), static_cast<int>(tick), [](const PracticeChord &c, int t) {
        return c.tick < t;
    });

    auto targetIndex = std::size_t(0);
    if (it == m_practiceChords.end()) {
        targetIndex = m_practiceChords.size() - 1;
    } else if (it == m_practiceChords.begin()) {
        targetIndex = 0;
    } else {
        auto prev = it - 1;
        if (std::abs(prev->tick - static_cast<int>(tick)) <= std::abs(it->tick - static_cast<int>(tick))) {
            targetIndex = static_cast<std::size_t>(std::distance(m_practiceChords.begin(), prev));
        } else {
            targetIndex = static_cast<std::size_t>(std::distance(m_practiceChords.begin(), it));
        }
    }

    if (targetIndex != m_currentChordIndex) {
        highlightCurrentNotes(false);
        m_currentChordIndex = targetIndex;
        highlightCurrentNotes(true);
        Q_EMIT expectedNoteChanged();
    }

    Q_EMIT playbackPositionChanged();
}

void Conductor::parseScoreChords()
{
    m_practiceChords.clear();
    m_currentChordIndex = 0;

    auto *score = currentScore();
    if (!score) {
        return;
    }

    for (auto *m = score->firstMeasure(); m; m = m->nextMeasure()) {
        for (auto *s = m->first(mu::engraving::SegmentType::ChordRest); s; s = s->next(mu::engraving::SegmentType::ChordRest)) {
            auto chordItem = PracticeChord();
            chordItem.tick = s->tick().ticks();
            chordItem.canvasX = s->canvasPos().x();

            for (auto staffIdx = mu::engraving::staff_idx_t(0); staffIdx < score->nstaves(); ++staffIdx) {
                for (auto voice = std::size_t(0); voice < mu::engraving::VOICES; ++voice) {
                    auto track = staffIdx * mu::engraving::VOICES + voice;
                    auto *el = s->element(track);
                    if (el && el->isChord()) {
                        auto *chord = mu::engraving::toChord(el);
                        for (auto *note : chord->notes()) {
                            chordItem.pitches.push_back(note->pitch());
                            chordItem.staffIndices.push_back(static_cast<int>(staffIdx));
                            chordItem.notePtrs.push_back(note);
                        }
                    }
                }
            }

            if (!chordItem.pitches.empty()) {
                chordItem.matchedNotes.resize(chordItem.pitches.size(), false);
                m_practiceChords.push_back(std::move(chordItem));
            }
        }
    }

    m_rating.reset();
    m_rating.addTotalNotes(countPracticeNotes());
    m_currentChordIndex = 0;
    highlightCurrentNotes(true);
}

void Conductor::updateStaffStyling()
{
    auto *score = currentScore();
    if (!score) {
        return;
    }

    auto inactiveStaff = int(-1);
    if (m_practiceHand == RightHand) {
        inactiveStaff = 1; // Staff 1 (left hand) inactive
    } else if (m_practiceHand == LeftHand) {
        inactiveStaff = 0; // Staff 0 (right hand) inactive
    }

    for (const auto &chord : m_practiceChords) {
        for (auto i = std::size_t(0); i < chord.notePtrs.size(); ++i) {
            auto *note = chord.notePtrs[i];
            if (!note) {
                continue;
            }

            if (inactiveStaff != -1 && chord.staffIndices[i] == inactiveStaff) {
                note->setColor(muse::draw::Color(170, 170, 170, 140)); // Gray out
            } else {
                note->setColor(muse::draw::Color(0, 0, 0, 255));
            }
        }
    }
}

void Conductor::advancePracticeChord()
{
    if (m_currentChordIndex + 1 < m_practiceChords.size()) {
        highlightCurrentNotes(false);
        ++m_currentChordIndex;

        if (!isPlaying() && m_playMode == FollowYou) {
            while (m_currentChordIndex + 1 < m_practiceChords.size() && !hasRequiredNotes(m_practiceChords[m_currentChordIndex])) {
                ++m_currentChordIndex;
            }
        }

        highlightCurrentNotes(true);

        auto playback = ioc()->resolve<mu::playback::IPlaybackController>("playback");
        if (playback && !m_practiceChords[m_currentChordIndex].notePtrs.empty()) {
            auto *note = m_practiceChords[m_currentChordIndex].notePtrs.front();
            playback->seekElement(note, false);
        }

        Q_EMIT expectedNoteChanged();
    }
}

void Conductor::highlightCurrentNotes(bool active)
{
    if (m_currentChordIndex >= m_practiceChords.size()) {
        return;
    }

    const auto &chord = m_practiceChords[m_currentChordIndex];
    auto color = active
        ? muse::draw::Color(30, 120, 240) // Blue active indicator
        : muse::draw::Color(0, 0, 0);

    for (auto i = std::size_t(0); i < chord.notePtrs.size(); ++i) {
        if (chord.notePtrs[i]) {
            if (m_practiceHand == RightHand && chord.staffIndices[i] != 0) {
                continue;
            }
            if (m_practiceHand == LeftHand && chord.staffIndices[i] == 0) {
                continue;
            }
            chord.notePtrs[i]->setColor(color);
        }
    }
}

bool Conductor::hasRequiredNotes(const PracticeChord &chord) const
{
    for (auto staffIdx : chord.staffIndices) {
        if (m_practiceHand == BothHands) {
            return true;
        }
        if (m_practiceHand == RightHand && staffIdx == 0) {
            return true;
        }
        if (m_practiceHand == LeftHand && staffIdx != 0) {
            return true;
        }
    }
    return false;
}

int Conductor::countPracticeNotes() const
{
    auto total = int(0);
    for (const auto &chord : m_practiceChords) {
        for (auto staffIdx : chord.staffIndices) {
            if (m_practiceHand == RightHand && staffIdx != 0) {
                continue;
            }
            if (m_practiceHand == LeftHand && staffIdx == 0) {
                continue;
            }
            ++total;
        }
    }
    return total;
}

mu::engraving::Score *Conductor::currentScore() const
{
    auto session = ioc()->resolve<mu::project::IProjectSession>("project");
    if (!session || !session->currentNotation()) {
        return nullptr;
    }

    auto notation = session->currentNotation();
    return notation->elements() ? notation->elements()->msScore() : nullptr;
}

} // namespace PianoBooster
