#include "conductor.h"
#include "helpers.h"

#include <algorithm>
#include <cmath>

#include <QDebug>
#include <QFileInfo>

#include "playback/iplaybackcontroller.h"
#include "project/inotationproject.h"
#include "project/iprojectcreator.h"
#include "project/iprojectsession.h"

#include "notation/imasternotation.h"
#include "notation/inotation.h"
#include "notation/inotationelements.h"
#include "notation/inotationinteraction.h"
#include "notation/inotationplayback.h"

#include "engraving/dom/chord.h"
#include "engraving/dom/instrument.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/mscore.h"
#include "engraving/dom/note.h"
#include "engraving/dom/noteval.h"
#include "engraving/dom/page.h"
#include "engraving/dom/part.h"
#include "engraving/dom/score.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/system.h"
#include "engraving/dom/utils.h"
#include "engraving/editing/editenharmonicspelling.h"
#include "engraving/editing/editkeysig.h"
#include "engraving/editing/transaction/transaction.h"
#include "engraving/style/style.h"

namespace PianoBooster {

namespace {

FollowYouTracker::Hand followYouHand(Conductor::PracticeHand hand)
{
    switch (hand) {
    case Conductor::RightHand:
        return FollowYouTracker::Hand::Right;
    case Conductor::LeftHand:
        return FollowYouTracker::Hand::Left;
    case Conductor::BothHands:
        break;
    }
    return FollowYouTracker::Hand::Both;
}

struct PlaybackTiming {
    int tick = 0;
    FollowYouTracker::TimingWindow window;
};

PlaybackTiming playbackTimingFor(const mu::notation::INotationPlayback &playback, muse::secs_t secs, muse::secs_t toleranceSeconds)
{
    auto result = PlaybackTiming();
    result.tick = static_cast<int>(playback.secToTick(secs));
    const auto beforeTick = playback.secToTick(std::max<muse::secs_t>(0.0, secs - toleranceSeconds));
    const auto afterTick = playback.secToTick(secs + toleranceSeconds);
    result.window.beforeTicks = std::max(0, result.tick - static_cast<int>(beforeTick));
    result.window.afterTicks = std::max(0, static_cast<int>(afterTick) - result.tick);
    return result;
}

QString pitchToName(int pitch)
{
    static constexpr const char *const noteNames[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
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
    , m_rating(this)
    , m_playMode(FollowYou)
    , m_practiceHand(BothHands)
    , m_currentInstrumentIndex(0)
    , m_viewMode(LineMode)
    , m_transposeOffset(0)
    , m_currentChordIndex(0)
    , m_pendingTempoMultiplier(1.0)
    , m_followYouTolerance(200)
{
    m_tempoDebounceTimer.setSingleShot(true);
    connect(&m_tempoDebounceTimer, &QTimer::timeout, this, [this]() { applyTempoMultiplier(); });
    setupPlaybackListeners();
}

Conductor::~Conductor()
{
}

/*!
 * \brief Returns the singleton instance for QML.
 */
Conductor *Conductor::create(QQmlEngine *qmlEngine, QJSEngine *engine)
{
    return dataObjectFromProperty<Conductor>(qmlEngine, engine);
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
        if (m_followYou.isWaitingForPlayer() && newMode != FollowYou) {
            m_followYou.clearWaitingForPlayer();
            auto playback = ioc()->resolve<mu::playback::IPlaybackController>("playback");
            if (playback) {
                playback->play();
            }
        }
        m_playMode = newMode;
        if (m_playMode == FollowYou) {
            syncFollowYouToPlayback();
        } else {
            m_currentChordIndex = m_followYou.currentChordIndex();
        }
        applyPlaybackNoteFiltering();
        updateStaffStyling();
        Q_EMIT playModeChanged();
        Q_EMIT expectedNoteChanged();
    }
}

int Conductor::practiceHand() const
{
    return static_cast<int>(m_practiceHand);
}

void Conductor::setPracticeHand(int hand)
{
    if (hasScore() && selectedInstrumentStaffCount() <= 1 && hand != BothHands) {
        return;
    }
    auto newHand = static_cast<PracticeHand>(hand);
    if (m_practiceHand != newHand) {
        highlightCurrentNotes(false);
        m_practiceHand = newHand;
        applyPlaybackNoteFiltering();
        updateStaffStyling();
        m_followYou.setHand(followYouHand(m_practiceHand));

        highlightCurrentNotes(true);
        m_rating.reset();
        m_rating.addTotalNotes(countPracticeNotes());

        Q_EMIT practiceHandChanged();
        Q_EMIT expectedNoteChanged();
    }
}

/*!
 * \brief Returns the list of display names for instruments/parts available in the loaded score.
 */
QStringList Conductor::availableInstruments() const
{
    return m_availableInstruments;
}

/*!
 * \brief Returns the index of the currently active instrument/part.
 */
int Conductor::currentInstrumentIndex() const
{
    return m_currentInstrumentIndex;
}

/*!
 * \brief Sets the active instrument/part to practice.
 */
void Conductor::setCurrentInstrumentIndex(int index)
{
    auto *score = currentScore();
    if (!score || score->parts().empty()) {
        return;
    }
    if (index < 0 || static_cast<std::size_t>(index) >= score->parts().size()) {
        return;
    }
    if (m_currentInstrumentIndex != index) {
        highlightCurrentNotes(false);
        m_currentInstrumentIndex = index;
        clearWrongNotes();

        auto *part = currentPart();
        if (part && part->nstaves() <= 1 && m_practiceHand != BothHands) {
            m_practiceHand = BothHands;
            m_followYou.setHand(FollowYouTracker::Hand::Both);
            Q_EMIT practiceHandChanged();
        }

        parseScoreChords();
        applyPlaybackNoteFiltering();
        updateStaffStyling();

        if (m_playMode == FollowYou && isPlaying()) {
            syncFollowYouToPlayback();
        }

        Q_EMIT currentInstrumentIndexChanged();
        Q_EMIT expectedNoteChanged();
    }
}

/*!
 * \brief Returns the number of staves in the currently selected instrument.
 */
int Conductor::selectedInstrumentStaffCount() const
{
    auto *part = currentPart();
    return part ? static_cast<int>(part->nstaves()) : 0;
}

/*!
 * \brief Returns the Part object corresponding to the currently selected instrument.
 */
mu::engraving::Part *Conductor::currentPart() const
{
    auto *score = currentScore();
    if (!score || score->parts().empty()) {
        return nullptr;
    }
    if (m_currentInstrumentIndex < 0 || static_cast<std::size_t>(m_currentInstrumentIndex) >= score->parts().size()) {
        return score->parts().front();
    }
    return score->parts()[static_cast<std::size_t>(m_currentInstrumentIndex)];
}

/*!
 * \brief Populates the list of available instruments from the score parts, disambiguating duplicates.
 */
void Conductor::updateAvailableInstruments()
{
    m_availableInstruments.clear();
    auto *score = currentScore();
    if (!score || score->parts().empty()) {
        m_currentInstrumentIndex = 0;
        Q_EMIT availableInstrumentsChanged();
        Q_EMIT currentInstrumentIndexChanged();
        return;
    }

    auto rawNames = QStringList();
    rawNames.reserve(static_cast<qsizetype>(score->parts().size()));
    auto nameCounts = QHash<QString, int>();

    for (auto i = std::size_t(0); i < score->parts().size(); ++i) {
        auto *part = score->parts()[i];
        auto name = QString();
        if (part) {
            name = part->partName().toQString().trimmed();
            if (name.isEmpty()) {
                name = part->instrumentName().toQString().trimmed();
            }
            if (name.isEmpty() && part->instrument()) {
                name = part->instrument()->trackName().toQString().trimmed();
            }
        }
        if (name.isEmpty()) {
            name = tr("Instrument %1").arg(i + 1);
        }
        rawNames.append(name);
        nameCounts[name]++;
    }

    // Number duplicate instrument names sequentially so each instrument can be selected separately
    auto nameOccurrences = QHash<QString, int>();
    for (const auto &rawName : rawNames) {
        if (nameCounts.value(rawName) > 1) {
            auto occurrence = ++nameOccurrences[rawName];
            m_availableInstruments.append(tr("%1 %2").arg(rawName).arg(occurrence));
        } else {
            m_availableInstruments.append(rawName);
        }
    }

    // Default to the first keyboard/piano instrument, or the first instrument if none found
    auto defaultIndex = int(0);
    for (auto i = std::size_t(0); i < score->parts().size(); ++i) {
        auto *part = score->parts()[i];
        if (!part) {
            continue;
        }
        const auto prog = part->midiProgram();
        const auto isPianoPatch = (prog >= 0 && prog <= 7);
        const auto family = part->familyId().toQString().toLower();
        const auto isPianoFamily = (family == QStringLiteral("keyboards") || family == QStringLiteral("piano"));
        const auto isPianoName = rawNames.at(static_cast<qsizetype>(i)).contains(QStringLiteral("piano"), Qt::CaseInsensitive);
        const auto isGrandStaff = (part->nstaves() >= 2);
        if (isPianoPatch || isPianoFamily || isPianoName || isGrandStaff) {
            defaultIndex = static_cast<int>(i);
            break;
        }
    }

    m_currentInstrumentIndex = defaultIndex;
    Q_EMIT availableInstrumentsChanged();
    Q_EMIT currentInstrumentIndexChanged();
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
        auto targetLayout = m_viewMode == LineMode ? mu::engraving::LayoutMode::LINE : mu::engraving::LayoutMode::PAGE;
        notation->setViewMode(targetLayout);
        parseScoreChords();
    }

    Q_EMIT viewModeChanged();
    Q_EMIT expectedNoteChanged();
}

qreal Conductor::tempoMultiplier() const
{
    if (!hasScore() || m_tempoDebounceTimer.isActive()) {
        return m_pendingTempoMultiplier;
    }
    auto playback = ioc()->resolve<mu::playback::IPlaybackController>("playback");
    return playback ? playback->tempoMultiplier() : m_pendingTempoMultiplier;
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
    if (playback && hasScore()) {
        playback->setTempoMultiplier(m_pendingTempoMultiplier);
    }
    Q_EMIT tempoMultiplierChanged();
}

/*!
 * \brief Returns the timing tolerance in milliseconds for Follow You mode.
 */
int Conductor::followYouTolerance() const
{
    return m_followYouTolerance;
}

/*!
 * \brief Sets the timing tolerance in milliseconds for Follow You mode.
 */
void Conductor::setFollowYouTolerance(int tolerance)
{
    tolerance = std::clamp(tolerance, 50, 1000);
    if (m_followYouTolerance == tolerance) {
        return;
    }
    m_followYouTolerance = tolerance;
    Q_EMIT followYouToleranceChanged();
}

/*!
 * \brief Returns a localized description of the current timing tolerance.
 */
QString Conductor::followYouToleranceDescription() const
{
    return toleranceDescription(m_followYouTolerance);
}

/*!
 * \brief Returns a localized description for the specified timing tolerance \a tolerance in milliseconds.
 */
QString Conductor::toleranceDescription(int tolerance)
{
    if (tolerance <= 100) {
        return tr("very strict");
    }
    if (tolerance <= 175) {
        return tr("strict");
    }
    if (tolerance <= 250) {
        return tr("normal");
    }
    if (tolerance <= 400) {
        return tr("relaxed");
    }
    return tr("very relaxed");
}

int Conductor::transposeOffset() const
{
    return m_transposeOffset;
}

int Conductor::keySignatureOverride() const
{
    return m_keySignatureOverride;
}

QList<int> Conductor::expectedNotes() const
{
    auto result = QList<int>();
    if (m_practiceChords.empty()) {
        return result;
    }

    if (m_playMode == FollowYou) {
        for (const auto pitch : m_followYou.expectedNotes()) {
            result.append(pitch);
        }
        return result;
    }

    auto activeIdx = m_currentChordIndex;
    while (activeIdx < m_practiceChords.size() && !hasRequiredNotes(m_practiceChords[activeIdx])) {
        ++activeIdx;
    }

    const auto isSingleStaff = (selectedInstrumentStaffCount() <= 1);
    if (activeIdx < m_practiceChords.size()) {
        const auto &chord = m_practiceChords[activeIdx];
        for (auto i = std::size_t(0); i < chord.pitches.size(); ++i) {
            auto staffIdx = chord.staffIndices[i];
            if (m_playMode != Listen && !isSingleStaff) {
                if (m_practiceHand == RightHand && staffIdx != 0) {
                    continue;
                }
                if (m_practiceHand == LeftHand && staffIdx == 0) {
                    continue;
                }
                if (i < chord.matchedNotes.size() && chord.matchedNotes[i]) {
                    continue;
                }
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
    if (m_practiceChords.empty()) {
        return QRectF();
    }

    auto activeIdx = activeChordIndex();
    while (activeIdx < m_practiceChords.size() && !hasRequiredNotes(m_practiceChords[activeIdx])) {
        ++activeIdx;
    }
    if (activeIdx >= m_practiceChords.size()) {
        return QRectF();
    }

    const auto &chord = m_practiceChords[activeIdx];
    if (chord.notePtrs.empty()) {
        return QRectF();
    }

    auto *note = chord.notePtrs.front();
    if (!note || !note->chord()) {
        return QRectF();
    }

    auto *ch = note->chord();
    auto *measure = ch->measure();
    if (!measure || !measure->system()) {
        return QRectF();
    }

    auto *score = currentScore();
    if (!score) {
        return QRectF();
    }

    auto *system = measure->system();
    auto spatium = score->style().spatium();
    auto noteX = ch->canvasPos().x();

    auto *activePart = currentPart();
    auto topStaffIdx = activePart && !activePart->staves().empty() ? activePart->staves().front()->idx() : mu::engraving::staff_idx_t(0);
    auto bottomStaffIdx = activePart && !activePart->staves().empty() ? activePart->staves().back()->idx() : mu::engraving::staff_idx_t(0);

    auto topY = system->staffCanvasYpage(topStaffIdx) - 2.0 * spatium;
    auto bottomY = system->staffCanvasYpage(bottomStaffIdx) + 6.0 * spatium;
    for (auto i = topStaffIdx; i <= bottomStaffIdx && i < score->nstaves(); ++i) {
        auto *ss = system->staff(i);
        if (ss && ss->show()) {
            bottomY = std::max(bottomY, system->staffCanvasYpage(i) + ss->bbox().bottom());
        }
    }

    auto x = noteX - spatium;
    auto y = topY;
    auto w = 0.4 * spatium;
    auto h = std::max(bottomY - topY, 10.0);
    return QRectF(x, y, std::max(w, 2.0), h);
}

qreal Conductor::firstChordLogicalCenterX() const
{
    return m_practiceChords.empty() ? 0.0 : chordLogicalCenterX(m_practiceChords.front());
}

qreal Conductor::lastChordLogicalCenterX() const
{
    return m_practiceChords.empty() ? 0.0 : chordLogicalCenterX(m_practiceChords.back());
}

/*!
 * \brief Returns the currently active wrong note indicators to be drawn on the score.
 */
const std::vector<WrongNoteIndicator> &Conductor::wrongNoteIndicators() const
{
    return m_wrongNoteIndicators;
}

qreal Conductor::chordLogicalCenterX(const PracticeChord &chord) const
{
    if (chord.notePtrs.empty()) {
        return chord.canvasX;
    }

    auto *note = chord.notePtrs.front();
    auto *score = currentScore();
    if (!note || !note->chord() || !score) {
        return chord.canvasX;
    }

    const auto spatium = score->style().spatium();
    const auto width = std::max(0.4 * spatium, 2.0);
    return note->chord()->canvasPos().x() - spatium + width / 2.0;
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
        Q_EMIT openFileError(filePath, QStringLiteral("IProjectCreator or IProjectSession could not be resolved."));
        return false;
    }

    auto project = creator->newProject(iocContext());
    if (!project) {
        Q_EMIT openFileError(filePath, QStringLiteral("Failed to instantiate new project."));
        return false;
    }

    auto stdPath = filePath.toStdString();
    auto params = mu::project::OpenParams();
    params.forceMode = true;
    auto ret = project->load(stdPath, params);
    if (!ret) {
        Q_EMIT openFileError(filePath, QString::fromStdString(ret.text()));
        return false;
    }

    session->setProject(project);

    auto fileInfo = QFileInfo(filePath);
    m_filePath = filePath;
    m_scoreTitle = fileInfo.fileName();

    // Set layout according to current view mode
    if (session->currentNotation()) {
        auto notation = session->currentNotation();
        auto targetLayout = m_viewMode == LineMode ? mu::engraving::LayoutMode::LINE : mu::engraving::LayoutMode::PAGE;
        notation->setViewMode(targetLayout);
    }

    m_rating.reset();
    m_transposeOffset = 0;
    m_appliedTransposeOffset = 0;
    m_keySignatureOverride = AutoKeySignature;
    m_appliedKeyOverride = AutoKeySignature;
    clearWrongNotes();
    updateAvailableInstruments();
    auto *part = currentPart();
    if (part && part->nstaves() <= 1 && m_practiceHand != BothHands) {
        m_practiceHand = BothHands;
        m_followYou.setHand(FollowYouTracker::Hand::Both);
        Q_EMIT practiceHandChanged();
    }
    setupPlaybackListeners();
    if (std::abs(m_pendingTempoMultiplier - 1.0) >= 0.005) {
        applyTempoMultiplier();
    }
    parseScoreChords();
    applyPlaybackNoteFiltering();
    updateStaffStyling();

    Q_EMIT scoreChanged();
    Q_EMIT expectedNoteChanged();
    Q_EMIT transposeOffsetChanged();
    Q_EMIT keySignatureOverrideChanged();
    const auto canonicalPath = fileInfo.canonicalFilePath();
    Q_EMIT fileOpened(canonicalPath.isEmpty() ? fileInfo.absoluteFilePath() : canonicalPath);
    return true;
}

bool Conductor::reloadFile()
{
    if (m_filePath.isEmpty()) {
        return false;
    }
    const auto prevTranspose = m_transposeOffset;
    const auto prevKey = m_keySignatureOverride;
    const auto ret = openFilePath(m_filePath);
    if (ret) {
        if (prevTranspose != 0) {
            setTransposeOffset(prevTranspose);
        }
        if (prevKey != AutoKeySignature) {
            setKeySignatureOverride(prevKey);
        }
    }
    return ret;
}

/*!
 * \brief Reloads active playback channels and instruments (e.g. after changing soundfonts).
 */
void Conductor::reloadPlayback()
{
    auto session = ioc()->resolve<mu::project::IProjectSession>("project");
    if (!session || !session->currentNotation() || !session->currentNotation()->masterNotation()) {
        return;
    }
    auto playback = session->currentNotation()->masterNotation()->playback();
    if (playback) {
        playback->reload();
    }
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
    m_followYou.clearWaitingForPlayer();
    auto playback = ioc()->resolve<mu::playback::IPlaybackController>("playback");
    if (playback) {
        playback->pause();
        Q_EMIT playingChanged();
    }
}

void Conductor::stop()
{
    auto playback = ioc()->resolve<mu::playback::IPlaybackController>("playback");
    if (playback) {
        playback->stop();
        playback->seekBeat(0, 0);
        highlightCurrentNotes(false);
        m_currentChordIndex = 0;
        resetChords(0);
        m_followYou.reset();
        m_lastCompletedPlayAlongChordPitches.clear();
        clearWrongNotes();
        highlightCurrentNotes(true);
        Q_EMIT playingChanged();
        Q_EMIT expectedNoteChanged();
        Q_EMIT stopped();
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

namespace {

static constexpr int semitoneIntervals[13] = {
    0, // 0 semitones: Perfect Unison
    3, // 1 semitone:  Minor Second
    4, // 2 semitones: Major Second
    7, // 3 semitones: Minor Third
    8, // 4 semitones: Major Third
    11, // 5 semitones: Perfect Fourth
    12, // 6 semitones: Augmented Fourth
    14, // 7 semitones: Perfect Fifth
    17, // 8 semitones: Minor Sixth
    18, // 9 semitones: Major Sixth
    21, // 10 semitones: Minor Seventh
    22, // 11 semitones: Major Seventh
    25, // 12 semitones: Perfect Octave
};

/*!
 * \brief Maps a semitone step count (0 to 12) to the corresponding diatonic interval index in MuseScore.
 * \details Choosing diatonic intervals (e.g. minor second instead of augmented unison for 1 semitone)
 * ensures standard, readable key signatures and staff positions rather than unreadable keys with excessive accidentals.
 */
constexpr auto intervalForSemitones(int semitones)
{
    return semitones >= 0 && semitones <= 12 ? semitoneIntervals[semitones] : 0;
}
} // namespace

/*!
 * \brief Applies key signature override and pitch transposition non-destructively to the score.
 * \details Both transformations are managed relative to the unmodified base score by selectively undoing
 * previous transactions before applying new settings. This ensures complete reversibility and prevents
 * accumulated enharmonic spelling errors.
 * \param targetKeyOverride Key signature override (-7 to +7, or AutoKeySignature to use score default).
 * \param targetTransposeOffset Pitch transposition in semitones (-12 to +12).
 * \return True if the transformations succeeded or already matched the targets.
 */
bool Conductor::applyTransformations(int targetKeyOverride, int targetTransposeOffset)
{
    if (targetTransposeOffset < -12 || targetTransposeOffset > 12) {
        return false;
    }
    if (targetKeyOverride != AutoKeySignature && (targetKeyOverride < -7 || targetKeyOverride > 7)) {
        return false;
    }
    if (targetKeyOverride == m_keySignatureOverride && targetTransposeOffset == m_transposeOffset) {
        return true;
    }

    auto session = ioc()->resolve<mu::project::IProjectSession>("project");
    if (!session || !session->currentNotation()) {
        return false;
    }

    auto notation = session->currentNotation();
    auto interaction = notation->interaction();
    auto *score = currentScore();
    if (!interaction || !score) {
        return false;
    }

    clearWrongNotes();

    // Revert active transformations in reverse order
    if (m_appliedTransposeOffset != 0) {
        interaction->undo();
        interaction->clearSelection();
        m_appliedTransposeOffset = 0;
    }

    if (m_appliedKeyOverride != AutoKeySignature && m_appliedKeyOverride != targetKeyOverride) {
        interaction->undo();
        interaction->clearSelection();
        m_appliedKeyOverride = AutoKeySignature;
    }

    // Apply key signature override if requested and not already applied
    if (targetKeyOverride != AutoKeySignature && m_appliedKeyOverride == AutoKeySignature) {
        score->startCmd(muse::TranslatableString("undoableAction", "Key signature override"));
        auto *tx = score->transactionManager()->currentTransaction();
        if (tx) {
            // Remove any mid-score key signatures
            auto toRemove = std::vector<mu::engraving::KeySig *>();
            for (auto *seg = score->firstSegment(mu::engraving::SegmentType::KeySig); seg; seg = seg->next1(mu::engraving::SegmentType::KeySig)) {
                if (seg->tick().isNotZero()) {
                    for (auto s = mu::engraving::staff_idx_t(0); s < score->nstaves(); ++s) {
                        auto *ks = mu::engraving::toKeySig(seg->element(s * mu::engraving::VOICES));
                        if (ks) {
                            toRemove.push_back(ks);
                        }
                    }
                }
            }
            for (auto *ks : toRemove) {
                score->undoRemoveElement(ks);
            }

            // Set key signature at tick 0 for all staves
            auto ke = mu::engraving::KeySigEvent();
            ke.setKey(mu::engraving::Key(targetKeyOverride));
            for (auto *s : score->staves()) {
                mu::engraving::EditKeySig::undoChangeKeySig(*tx, score, s, mu::engraving::Fraction(0, 1), ke);
            }

            // Respell notes according to the new key signature
            mu::engraving::EditEnharmonicSpelling::spell(score);
        }
        score->endCmd();
        m_appliedKeyOverride = targetKeyOverride;
    }

    // Apply transposition from the base (or key-overridden) score
    if (targetTransposeOffset != 0) {
        auto options = mu::notation::TransposeOptions();
        options.mode = mu::notation::TransposeMode::BY_INTERVAL;
        options.direction = targetTransposeOffset > 0 ? mu::notation::TransposeDirection::UP : mu::notation::TransposeDirection::DOWN;
        options.interval = intervalForSemitones(std::abs(targetTransposeOffset));
        options.needTransposeKeys = true;
        options.needTransposeChordNames = true;
        options.needTransposeDoubleSharpsFlats = false;

        interaction->select(mu::notation::SelectionTarget::All);
        const auto transposed = interaction->transpose(options);
        interaction->clearSelection();

        if (!transposed) {
            m_transposeOffset = 0;
            m_appliedTransposeOffset = 0;
            parseScoreChords(false);
            applyPlaybackNoteFiltering();
            updateStaffStyling();
            if (notation->masterNotation()) {
                auto playback = notation->masterNotation()->playback();
                if (playback) {
                    playback->reload();
                }
            }
            Q_EMIT transposeOffsetChanged();
            Q_EMIT expectedNoteChanged();
            return false;
        }
        m_appliedTransposeOffset = targetTransposeOffset;
    }

    const auto keyChanged = (m_keySignatureOverride != targetKeyOverride);
    const auto transposeChanged = (m_transposeOffset != targetTransposeOffset);
    m_keySignatureOverride = targetKeyOverride;
    m_transposeOffset = targetTransposeOffset;

    parseScoreChords(false);
    applyPlaybackNoteFiltering();
    updateStaffStyling();

    if (notation->masterNotation()) {
        auto playback = notation->masterNotation()->playback();
        if (playback) {
            playback->reload();
        }
    }

    if (transposeChanged) {
        Q_EMIT transposeOffsetChanged();
    }
    if (keyChanged) {
        Q_EMIT keySignatureOverrideChanged();
    }
    Q_EMIT expectedNoteChanged();
    return true;
}

bool Conductor::setTransposeOffset(int targetOffset)
{
    return applyTransformations(m_keySignatureOverride, targetOffset);
}

bool Conductor::setKeySignatureOverride(int targetKey)
{
    return applyTransformations(targetKey, m_transposeOffset);
}

void Conductor::resetKeySignatureOverride()
{
    setKeySignatureOverride(AutoKeySignature);
}

void Conductor::transposeUp()
{
    if (m_transposeOffset >= 12) {
        return;
    }
    setTransposeOffset(m_transposeOffset + 1);
}

void Conductor::transposeDown()
{
    if (m_transposeOffset <= -12) {
        return;
    }
    setTransposeOffset(m_transposeOffset - 1);
}

void Conductor::resetTranspose()
{
    setTransposeOffset(0);
}

void Conductor::onNotePlayed(int pitch, int velocity)
{
    if (m_playMode == Listen || m_practiceChords.empty()) {
        return;
    }

    if (m_playMode == FollowYou) {
        handleFollowYouNotePlayed(pitch, velocity);
        return;
    }

    if (!m_lastCompletedPlayAlongChordPitches.empty()) {
        const auto elapsed
            = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - m_lastCompletedPlayAlongChordTime);
        if (elapsed <= std::chrono::milliseconds(100)) {
            auto it = std::find(m_lastCompletedPlayAlongChordPitches.begin(), m_lastCompletedPlayAlongChordPitches.end(), pitch);
            if (it != m_lastCompletedPlayAlongChordPitches.end()) {
                m_lastCompletedPlayAlongChordPitches.erase(
                    std::remove(m_lastCompletedPlayAlongChordPitches.begin(), m_lastCompletedPlayAlongChordPitches.end(), pitch),
                    m_lastCompletedPlayAlongChordPitches.end());
                onNoteReleased(pitch);
                return;
            }
        } else {
            m_lastCompletedPlayAlongChordPitches.clear();
        }
    }

    auto activeIdx = m_currentChordIndex;
    while (activeIdx < m_practiceChords.size() && !hasRequiredNotes(m_practiceChords[activeIdx])) {
        ++activeIdx;
    }
    if (activeIdx >= m_practiceChords.size()) {
        return;
    }

    auto &currentChord = m_practiceChords[activeIdx];
    auto matched = bool(false);

    const auto isSingleStaff = (selectedInstrumentStaffCount() <= 1);
    auto isNoteRequired = [this, isSingleStaff, &currentChord](std::size_t idx) {
        if (isSingleStaff) {
            return true;
        }
        auto staffIdx = currentChord.staffIndices[idx];
        if (m_practiceHand == RightHand && staffIdx != 0) {
            return false;
        }
        if (m_practiceHand == LeftHand && staffIdx == 0) {
            return false;
        }
        return true;
    };

    auto matchedCount = int(0);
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
            ++matchedCount;
        }
    }

    if (matched) {
        onNoteReleased(pitch);
        m_rating.addPlayedNotes(matchedCount);
        m_rating.calculateAccuracy(true);
        Q_EMIT noteMatched(pitch, true);

        auto allMatched = bool(true);
        for (auto i = std::size_t(0); i < currentChord.pitches.size(); ++i) {
            if (isNoteRequired(i) && (i >= currentChord.matchedNotes.size() || !currentChord.matchedNotes[i])) {
                allMatched = false;
                break;
            }
        }

        currentChord.completed = allMatched;
        if (currentChord.completed) {
            m_lastCompletedPlayAlongChordPitches.clear();
            for (auto i = std::size_t(0); i < currentChord.pitches.size(); ++i) {
                if (isNoteRequired(i)) {
                    m_lastCompletedPlayAlongChordPitches.push_back(currentChord.pitches[i]);
                }
            }
            m_lastCompletedPlayAlongChordPitches.erase(
                std::remove(m_lastCompletedPlayAlongChordPitches.begin(), m_lastCompletedPlayAlongChordPitches.end(), pitch),
                m_lastCompletedPlayAlongChordPitches.end());
            m_lastCompletedPlayAlongChordTime = std::chrono::steady_clock::now();
        }
        Q_EMIT expectedNoteChanged();
    } else {
        auto alreadyMatched = bool(false);
        for (auto i = std::size_t(0); i < currentChord.pitches.size(); ++i) {
            if (isNoteRequired(i) && currentChord.pitches[i] == pitch && i < currentChord.matchedNotes.size() && currentChord.matchedNotes[i]) {
                alreadyMatched = true;
                break;
            }
        }
        if (alreadyMatched) {
            onNoteReleased(pitch);
            return;
        }

        m_rating.addWrongNotes(1);
        m_rating.calculateAccuracy(true);
        recordWrongNote(pitch, activeIdx);
        Q_EMIT noteMatched(pitch, false);
        Q_EMIT wrongNotePlayed(pitch, velocity);
    }
}

void Conductor::handleFollowYouNotePlayed(int pitch, int velocity)
{
    auto tick = int(0);
    auto window = FollowYouTracker::TimingWindow();
    currentPlaybackContext(tick, window);

    auto result = m_followYou.onNotePlayed(pitch, tick, window);
    if (result.alreadyMatched) {
        onNoteReleased(pitch);
        return;
    }

    if (!result.matched) {
        m_rating.addWrongNotes(1);
        m_rating.calculateAccuracy(false);
        recordWrongNote(pitch, m_followYou.currentChordIndex());
        Q_EMIT noteMatched(pitch, false);
        Q_EMIT wrongNotePlayed(pitch, velocity);
        return;
    }

    onNoteReleased(pitch);
    const auto matchedCount = static_cast<int>(result.noteIndices.size());
    m_rating.addPlayedNotes(matchedCount > 0 ? matchedCount : 1);
    m_rating.calculateAccuracy(false);
    if (result.chordIndex < m_practiceChords.size()) {
        auto &chord = m_practiceChords[result.chordIndex];
        for (auto noteIdx : result.noteIndices) {
            if (noteIdx < chord.notePtrs.size() && chord.notePtrs[noteIdx]) {
                chord.notePtrs[noteIdx]->setColor(muse::draw::Color(40, 180, 40)); // Hit color (green)
            }
            if (noteIdx < chord.matchedNotes.size()) {
                chord.matchedNotes[noteIdx] = true;
            }
        }
    }
    Q_EMIT noteMatched(pitch, true);

    if (result.resumePlayback) {
        auto playback = ioc()->resolve<mu::playback::IPlaybackController>("playback");
        if (playback) {
            playback->play();
        }
    }
    if (result.currentChordChanged) {
        highlightCurrentNotes(true);
    }
    Q_EMIT expectedNoteChanged();
}

/*!
 * \brief Handles note release events by removing the visual indication for the released key.
 */
void Conductor::onNoteReleased(int pitch)
{
    auto it = std::remove_if(
        m_wrongNoteIndicators.begin(), m_wrongNoteIndicators.end(), [pitch](const WrongNoteIndicator &ind) { return ind.pitch == pitch; });
    if (it != m_wrongNoteIndicators.end()) {
        m_wrongNoteIndicators.erase(it, m_wrongNoteIndicators.end());
        Q_EMIT wrongNotesChanged();
        Q_EMIT wrongNoteReleased(pitch);
    }
}

/*!
 * \brief Clears all active wrong note indicators.
 */
void Conductor::clearWrongNotes()
{
    if (!m_wrongNoteIndicators.empty()) {
        m_wrongNoteIndicators.clear();
        Q_EMIT wrongNotesChanged();
        Q_EMIT allWrongNotesStopped();
    }
}

/*!
 * \brief Records a wrongly played note and calculates its score position for visual feedback.
 */
void Conductor::recordWrongNote(int pitch, std::size_t chordIdx)
{
    if (m_practiceChords.empty() || chordIdx >= m_practiceChords.size()) {
        return;
    }

    auto activeIdx = chordIdx;
    while (activeIdx < m_practiceChords.size() && !hasRequiredNotes(m_practiceChords[activeIdx])) {
        ++activeIdx;
    }
    if (activeIdx >= m_practiceChords.size()) {
        return;
    }

    const auto &chord = m_practiceChords[activeIdx];
    if (chord.notePtrs.empty()) {
        return;
    }

    const auto isSingleStaff = (selectedInstrumentStaffCount() <= 1);
    auto isNoteRequired = [this, isSingleStaff, &chord](std::size_t idx) {
        if (isSingleStaff) {
            return true;
        }
        auto staffIdx = chord.staffIndices[idx];
        if (m_practiceHand == RightHand && staffIdx != 0) {
            return false;
        }
        if (m_practiceHand == LeftHand && staffIdx == 0) {
            return false;
        }
        return true;
    };

    auto minDist = std::numeric_limits<int>::max();
    auto closestStaffIdx = int(0);

    for (auto i = std::size_t(0); i < chord.pitches.size(); ++i) {
        if (!isNoteRequired(i)) {
            continue;
        }
        auto dist = std::abs(pitch - chord.pitches[i]);
        if (dist < minDist) {
            minDist = dist;
            closestStaffIdx = chord.staffIndices[i];
        }
    }

    auto *score = currentScore();
    if (!score) {
        return;
    }

    auto *activePart = currentPart();
    auto globalStaffIdx = mu::engraving::staff_idx_t(0);
    auto targetRStaff = closestStaffIdx;

    if (activePart && !activePart->staves().empty()) {
        if (isSingleStaff || m_practiceHand == RightHand) {
            globalStaffIdx = activePart->staves().front()->idx();
            targetRStaff = 0;
        } else if (m_practiceHand == LeftHand) {
            globalStaffIdx = activePart->staves().back()->idx();
            targetRStaff = static_cast<int>(activePart->staves().size() - 1);
        } else if (minDist > 12 && activePart->staves().size() >= 2) {
            if (pitch >= 60) {
                globalStaffIdx = activePart->staves().front()->idx();
                targetRStaff = 0;
            } else {
                globalStaffIdx = activePart->staves()[1]->idx();
                targetRStaff = 1;
            }
        } else {
            auto clampedRStaff = std::clamp<int>(closestStaffIdx, 0, static_cast<int>(activePart->staves().size() - 1));
            globalStaffIdx = activePart->staves()[static_cast<std::size_t>(clampedRStaff)]->idx();
            targetRStaff = clampedRStaff;
        }
    }

    if (globalStaffIdx >= score->nstaves()) {
        globalStaffIdx = 0;
    }

    auto *note = chord.notePtrs.front();
    if (!note || !note->chord()) {
        return;
    }

    auto *ch = note->chord();
    auto *measure = ch->measure();
    if (!measure || !measure->system()) {
        return;
    }

    auto *system = measure->system();
    auto *staff = score->staff(globalStaffIdx);
    if (!staff) {
        return;
    }

    auto spatium = score->style().spatium();
    auto clef = staff->clef(mu::engraving::Fraction::fromTicks(chord.tick));

    auto *refNote = static_cast<mu::engraving::Note *>(nullptr);
    for (auto i = std::size_t(0); i < chord.notePtrs.size(); ++i) {
        if (chord.staffIndices[i] == targetRStaff && chord.notePtrs[i]) {
            refNote = chord.notePtrs[i];
            break;
        }
    }

    // Adjust for ottava or clef octave shifts so visual feedback aligns with written staff positions
    const auto pitchOffset = refNote ? (refNote->ppitch() - refNote->epitch())
                                     : staff->pitchOffset(mu::engraving::Fraction::fromTicks(chord.tick));
    const auto writtenPitch = std::clamp(pitch - pitchOffset, 0, 127);
    const auto step = mu::engraving::absStep(writtenPitch);
    const auto line = mu::engraving::relStep(step, clef);

    auto canvasY = double(0.0);
    if (refNote) {
        canvasY = refNote->canvasPos().y() + (line - refNote->line()) * spatium * 0.5;
    } else {
        canvasY = system->staffCanvasYpage(globalStaffIdx) + line * spatium * 0.5;
    }

    auto canvasX = ch->canvasPos().x();

    auto indicator = WrongNoteIndicator();
    indicator.pitch = pitch;
    indicator.isSemitoneAway = (minDist == 1);
    indicator.canvasX1 = canvasX - 2.0 * spatium;
    indicator.canvasX2 = canvasX + 2.0 * spatium;
    indicator.canvasY = canvasY;

    auto it = std::find_if(
        m_wrongNoteIndicators.begin(), m_wrongNoteIndicators.end(), [pitch](const WrongNoteIndicator &ind) { return ind.pitch == pitch; });
    if (it != m_wrongNoteIndicators.end()) {
        *it = indicator;
    } else {
        m_wrongNoteIndicators.push_back(indicator);
    }

    Q_EMIT wrongNotesChanged();
}

void Conductor::seekToLogicalX(qreal x)
{
    if (m_practiceChords.empty()) {
        return;
    }

    auto it
        = std::lower_bound(m_practiceChords.begin(), m_practiceChords.end(), x, [](const PracticeChord &c, double val) { return c.canvasX < val; });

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

    if (targetIndex != activeChordIndex()) {
        clearWrongNotes();
        highlightCurrentNotes(false);
        m_currentChordIndex = targetIndex;
        resetChords(targetIndex);
        m_lastCompletedPlayAlongChordPitches.clear();
        if (m_playMode == FollowYou) {
            m_followYou.seekToChord(targetIndex);
        }
        highlightCurrentNotes(true);

        auto playback = ioc()->resolve<mu::playback::IPlaybackController>("playback");
        if (playback && !m_practiceChords[targetIndex].notePtrs.empty()) {
            auto *note = m_practiceChords[targetIndex].notePtrs.front();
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

    playback->isPlayingChanged().onReceive(this, [this](bool) { Q_EMIT playingChanged(); }, muse::async::Asyncable::Mode::SetReplace);

    playback->playbackPositionChanged().onReceive(
        this, [this](muse::secs_t secs) { onPlaybackPositionChanged(secs); }, muse::async::Asyncable::Mode::SetReplace);
}

void Conductor::onPlaybackPositionChanged(muse::secs_t secs)
{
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
        const auto toleranceSecs = static_cast<muse::secs_t>(m_followYouTolerance) / 1000.0;
        const auto timing = playbackTimingFor(*playback, secs, toleranceSecs);
        if (m_followYou.currentChordIndex() < m_practiceChords.size()
            && timing.tick < m_practiceChords[m_followYou.currentChordIndex()].tick - timing.window.beforeTicks) {
            syncFollowYouToPlayback();
            return;
        }
        const auto update = m_followYou.updatePlaybackPosition(timing.tick, timing.window);
        if (update.currentChordChanged) {
            highlightCurrentNotes(true);
            Q_EMIT expectedNoteChanged();
        }
        if (update.startedWaitingForPlayer) {
            auto playbackController = ioc()->resolve<mu::playback::IPlaybackController>("playback");
            if (playbackController && playbackController->isPlaying()) {
                playbackController->pause();
            }
        }
        return;
    }

    auto it = std::lower_bound(
        m_practiceChords.begin(), m_practiceChords.end(), static_cast<int>(tick), [](const PracticeChord &c, int t) { return c.tick < t; });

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
        if (targetIndex < m_currentChordIndex) {
            resetChords(targetIndex);
            m_lastCompletedPlayAlongChordPitches.clear();
            clearWrongNotes();
        }
        m_currentChordIndex = targetIndex;
        highlightCurrentNotes(true);
        Q_EMIT expectedNoteChanged();
    }
}

void Conductor::parseScoreChords(bool resetRating)
{
    m_practiceChords.clear();
    m_lastCompletedPlayAlongChordPitches.clear();

    auto *score = currentScore();
    if (!score) {
        m_currentChordIndex = 0;
        Q_EMIT practiceRangeChanged();
        return;
    }

    auto *activePart = currentPart();
    if (!activePart) {
        m_currentChordIndex = 0;
        Q_EMIT practiceRangeChanged();
        return;
    }

    for (auto *m = score->firstMeasure(); m; m = m->nextMeasure()) {
        for (auto *s = m->first(mu::engraving::SegmentType::ChordRest); s; s = s->next(mu::engraving::SegmentType::ChordRest)) {
            auto chordItem = PracticeChord();
            chordItem.tick = s->tick().ticks();
            chordItem.canvasX = s->canvasPos().x();

            for (auto *staff : activePart->staves()) {
                if (!staff) {
                    continue;
                }
                const auto staffIdx = staff->idx();
                const auto rstaff = staff->rstaff();
                for (auto voice = std::size_t(0); voice < mu::engraving::VOICES; ++voice) {
                    auto track = staffIdx * mu::engraving::VOICES + voice;
                    auto *el = s->element(track);
                    if (el && el->isChord()) {
                        auto *chord = mu::engraving::toChord(el);
                        for (auto *note : chord->notes()) {
                            // A tie is not a second attack: the second notehead only extends the duration of the
                            // first note and the key remains pressed. Exclude tied continuations from the practice
                            // chords so neither practice mode waits for a note that must not be played again and the
                            // rating does not count it as an additional note. This has to be decided per note because
                            // only some notes of a chord may be tied; a chord whose notes are all continuations is
                            // dropped below.
                            if (note->tieBack()) {
                                continue;
                            }
                            chordItem.pitches.push_back(note->ppitch());
                            chordItem.staffIndices.push_back(static_cast<int>(rstaff));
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

    auto followYouChords = std::vector<FollowYouTracker::Chord>();
    followYouChords.reserve(m_practiceChords.size());
    for (const auto &practiceChord : m_practiceChords) {
        auto chord = FollowYouTracker::Chord();
        chord.tick = practiceChord.tick;
        chord.pitches = practiceChord.pitches;
        chord.staffIndices = practiceChord.staffIndices;
        followYouChords.push_back(std::move(chord));
    }
    m_followYou.setHand(followYouHand(m_practiceHand));
    m_followYou.setChords(std::move(followYouChords));

    auto tick = int(0);
    auto window = FollowYouTracker::TimingWindow();
    if (currentPlaybackContext(tick, window) && tick > 0 && !m_practiceChords.empty()) {
        auto targetIndex = m_practiceChords.size() - 1;
        for (auto i = m_practiceChords.size(); i > 0; --i) {
            if (m_practiceChords[i - 1].tick + window.afterTicks < tick) {
                break;
            }
            targetIndex = i - 1;
        }
        m_currentChordIndex = targetIndex;
        if (m_playMode == FollowYou) {
            m_followYou.seekToChord(targetIndex);
        }
    } else {
        m_currentChordIndex = 0;
    }

    if (resetRating) {
        m_rating.reset();
        m_rating.addTotalNotes(countPracticeNotes());
    }
    highlightCurrentNotes(true);
    Q_EMIT practiceRangeChanged();
}

bool Conductor::shouldPlayNoteOnStaff(int staffIndex) const
{
    if (m_playMode == Listen) {
        return true;
    }

    auto *score = currentScore();
    if (!score || staffIndex < 0 || static_cast<std::size_t>(staffIndex) >= score->nstaves()) {
        return true;
    }

    auto *staff = score->staff(static_cast<mu::engraving::staff_idx_t>(staffIndex));
    if (!staff) {
        return true;
    }

    auto *activePart = currentPart();
    if (!activePart || staff->part() != activePart) {
        // Other instruments have complementary playback via MuseScore/MIDI-out
        return true;
    }

    // Single-staff instrument being practiced is muted in playback
    if (activePart->nstaves() <= 1) {
        return false;
    }

    const auto rstaff = staff->rstaff();
    switch (m_practiceHand) {
    case BothHands:
        return false;
    case RightHand:
        return rstaff != 0;
    case LeftHand:
        return rstaff == 0;
    }
    return false;
}

void Conductor::applyPlaybackNoteFiltering()
{
    auto *score = currentScore();
    if (!score) {
        return;
    }

    auto changed = false;
    score->scanElements([&](mu::engraving::EngravingItem *item) {
        if (!item->isNote()) {
            return;
        }
        auto *note = mu::engraving::toNote(item);
        const auto shouldPlay = shouldPlayNoteOnStaff(static_cast<int>(note->staffIdx()));
        if (note->play() != shouldPlay) {
            note->setPlay(shouldPlay);
            changed = true;
        }
    });
    if (!changed) {
        return;
    }

    auto session = ioc()->resolve<mu::project::IProjectSession>("project");
    if (!session || !session->currentNotation() || !session->currentNotation()->masterNotation()) {
        return;
    }
    auto playback = session->currentNotation()->masterNotation()->playback();
    if (playback) {
        playback->reload();
    }
}

void Conductor::updateStaffStyling()
{
    auto *score = currentScore();
    if (!score) {
        return;
    }

    auto *activePart = currentPart();
    const auto inactiveColor = muse::draw::Color(170, 170, 170, 140);
    const auto activeColor = muse::draw::Color(0, 0, 0, 255);

    auto isStaffActive = [this, score, activePart](mu::engraving::staff_idx_t staffIdx) {
        if (m_playMode == Listen) {
            return true;
        }
        auto *staff = score->staff(staffIdx);
        if (!staff || !activePart || staff->part() != activePart) {
            return false;
        }
        if (activePart->nstaves() <= 1) {
            return true;
        }
        const auto rstaff = staff->rstaff();
        if (m_practiceHand == RightHand) {
            return rstaff == 0;
        }
        if (m_practiceHand == LeftHand) {
            return rstaff != 0;
        }
        return true;
    };

    for (auto staffIdx = mu::engraving::staff_idx_t(0); staffIdx < score->nstaves(); ++staffIdx) {
        auto *staff = score->staff(staffIdx);
        if (!staff) {
            continue;
        }
        const auto active = isStaffActive(staffIdx);
        staff->setColor(mu::engraving::Fraction(0, 1), active ? activeColor : inactiveColor);
    }

    score->scanElements([&](mu::engraving::EngravingItem *item) {
        const auto staffIdx = item->staffIdx();
        if (staffIdx >= score->nstaves()) {
            return;
        }
        const auto active = isStaffActive(staffIdx);
        item->setColor(active ? activeColor : inactiveColor);
    });
}

/*!
 * \brief Resets completion, matching state, and notehead colors for practice chords starting from the given index.
 */
void Conductor::resetChords(std::size_t fromIndex)
{
    if (fromIndex >= m_practiceChords.size()) {
        return;
    }

    const auto inactiveColor = muse::draw::Color(170, 170, 170, 140);
    const auto activeColor = muse::draw::Color(0, 0, 0, 255);
    const auto isSingleStaff = (selectedInstrumentStaffCount() <= 1);

    for (auto i = fromIndex; i < m_practiceChords.size(); ++i) {
        auto &chord = m_practiceChords[i];
        std::fill(chord.matchedNotes.begin(), chord.matchedNotes.end(), false);
        chord.completed = false;
        for (auto n = std::size_t(0); n < chord.notePtrs.size(); ++n) {
            if (!chord.notePtrs[n]) {
                continue;
            }
            auto active = bool(true);
            if (m_playMode != Listen && !isSingleStaff) {
                if (m_practiceHand == RightHand && chord.staffIndices[n] != 0) {
                    active = false;
                } else if (m_practiceHand == LeftHand && chord.staffIndices[n] == 0) {
                    active = false;
                }
            }
            chord.notePtrs[n]->setColor(active ? activeColor : inactiveColor);
        }
    }
}

void Conductor::highlightCurrentNotes(bool active)
{
    auto activeIdx = activeChordIndex();
    if (m_playMode != FollowYou) {
        while (activeIdx < m_practiceChords.size() && !hasRequiredNotes(m_practiceChords[activeIdx])) {
            ++activeIdx;
        }
    }
    if (activeIdx >= m_practiceChords.size()) {
        return;
    }

    const auto &chord = m_practiceChords[activeIdx];
    const auto activeColor = muse::draw::Color(30, 120, 240); // Blue active indicator
    const auto hitColor = muse::draw::Color(40, 180, 40); // Hit color (green)
    const auto normalColor = muse::draw::Color(0, 0, 0);

    const auto isSingleStaff = (selectedInstrumentStaffCount() <= 1);
    for (auto i = std::size_t(0); i < chord.notePtrs.size(); ++i) {
        if (chord.notePtrs[i]) {
            if (m_playMode != Listen && !isSingleStaff) {
                if (m_practiceHand == RightHand && chord.staffIndices[i] != 0) {
                    continue;
                }
                if (m_practiceHand == LeftHand && chord.staffIndices[i] == 0) {
                    continue;
                }
            }
            if (active) {
                chord.notePtrs[i]->setColor(activeColor);
            } else if (i < chord.matchedNotes.size() && chord.matchedNotes[i]) {
                chord.notePtrs[i]->setColor(hitColor);
            } else {
                chord.notePtrs[i]->setColor(normalColor);
            }
        }
    }
}

std::size_t Conductor::activeChordIndex() const
{
    return m_playMode == FollowYou ? m_followYou.currentChordIndex() : m_currentChordIndex;
}

void Conductor::syncFollowYouToPlayback()
{
    if (m_practiceChords.empty()) {
        return;
    }

    auto tick = int(0);
    auto window = FollowYouTracker::TimingWindow();
    currentPlaybackContext(tick, window);

    auto targetIndex = m_practiceChords.size() - 1;
    for (auto i = m_practiceChords.size(); i > 0; --i) {
        if (m_practiceChords[i - 1].tick + window.afterTicks < tick) {
            break;
        }
        targetIndex = i - 1;
    }
    highlightCurrentNotes(false);
    resetChords(targetIndex);
    m_followYou.seekToChord(targetIndex);
    highlightCurrentNotes(true);
    Q_EMIT expectedNoteChanged();
}

bool Conductor::currentPlaybackContext(int &tick, FollowYouTracker::TimingWindow &window) const
{
    auto playbackState = ioc()->resolve<mu::playback::IPlaybackState>("playback");
    auto session = ioc()->resolve<mu::project::IProjectSession>("project");
    if (!playbackState || !session || !session->currentNotation() || !session->currentNotation()->masterNotation()) {
        return false;
    }

    auto notationPlayback = session->currentNotation()->masterNotation()->playback();
    if (!notationPlayback) {
        return false;
    }

    const auto secs = playbackState->playbackPosition();
    const auto toleranceSecs = static_cast<muse::secs_t>(m_followYouTolerance) / 1000.0;
    const auto timing = playbackTimingFor(*notationPlayback, secs, toleranceSecs);
    tick = timing.tick;
    window = timing.window;
    return true;
}

bool Conductor::hasRequiredNotes(const PracticeChord &chord) const
{
    if (m_playMode == Listen || selectedInstrumentStaffCount() <= 1) {
        return true;
    }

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
    const auto isSingleStaff = (selectedInstrumentStaffCount() <= 1);
    for (const auto &chord : m_practiceChords) {
        for (auto staffIdx : chord.staffIndices) {
            if (!isSingleStaff) {
                if (m_practiceHand == RightHand && staffIdx != 0) {
                    continue;
                }
                if (m_practiceHand == LeftHand && staffIdx == 0) {
                    continue;
                }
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
