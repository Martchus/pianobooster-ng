#include "../followyoutracker.h"

#include <QtTest/QtTest>

using namespace PianoBooster;

namespace {

FollowYouTracker::Chord makeChord(int tick, std::initializer_list<int> pitches, std::initializer_list<int> staffIndices)
{
    auto chord = FollowYouTracker::Chord();
    chord.tick = tick;
    chord.pitches.assign(pitches);
    chord.staffIndices.assign(staffIndices);
    return chord;
}

FollowYouTracker::TimingWindow makeWindow(int beforeTicks, int afterTicks)
{
    auto window = FollowYouTracker::TimingWindow();
    window.beforeTicks = beforeTicks;
    window.afterTicks = afterTicks;
    return window;
}

} // namespace

class FollowYouTrackerTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void testWindowBoundaries_data();
    void testWindowBoundaries();
    void testEarlyInputOutsideWindowIsRejected();
    void testLateInputOutsideWindowIsRejected();
    void testPauseBoundary_data();
    void testPauseBoundary();
    void testWaitingAcceptsInputOutsideWindowAndRequestsResume();
    void testClearedWaitingStateStopsAcceptingLateInput();
    void testContinuousPlaybackDoesNotRequirePausing();
    void testFutureNoteIsNotCreditedEarly();
    void testMultipleNotesInChord();
    void testChordsWithoutRequiredNotesAreSkipped_data();
    void testChordsWithoutRequiredNotesAreSkipped();
    void testSeekResetsTargetChordProgress();
    void testReplayAlreadyMatchedNoteInIncompleteChordIsNotRejected();
    void testReplayChordAsAWholeWithMissingNoteArrivingFirst();
    void testWrongNoteDuringChordRetryIsRejected();
    void testUnisonNotesMatchedInSingleStrike();
};

void FollowYouTrackerTests::testWindowBoundaries_data()
{
    QTest::addColumn<int>("playbackTick");
    QTest::addColumn<bool>("expectedMatch");

    QTest::newRow("well before window") << 899 << false;
    QTest::newRow("at start of window") << 900 << true;
    QTest::newRow("at chord tick") << 1000 << true;
    QTest::newRow("at end of window") << 1100 << true;
    QTest::newRow("well after window") << 1101 << false;
}

void FollowYouTrackerTests::testWindowBoundaries()
{
    QFETCH(int, playbackTick);
    QFETCH(bool, expectedMatch);

    auto tracker = FollowYouTracker();
    tracker.setChords({ makeChord(1000, { 60 }, { 0 }), makeChord(2000, { 62 }, { 0 }) });
    const auto window = makeWindow(100, 100);

    const auto result = tracker.onNotePlayed(60, playbackTick, window);
    QCOMPARE(result.matched, expectedMatch);
    QCOMPARE(tracker.currentChordIndex(), result.matched ? std::size_t(1) : std::size_t(0));
}

void FollowYouTrackerTests::testEarlyInputOutsideWindowIsRejected()
{
    auto tracker = FollowYouTracker();
    tracker.setChords({ makeChord(1000, { 60 }, { 0 }), makeChord(2000, { 62 }, { 0 }) });
    const auto window = makeWindow(100, 100);

    const auto result = tracker.onNotePlayed(62, 1800, window);
    QVERIFY(!result.matched);
    QCOMPARE(tracker.currentChordIndex(), std::size_t(0));
    QCOMPARE(tracker.expectedNotes(), std::vector<int>({ 60 }));
}

void FollowYouTrackerTests::testLateInputOutsideWindowIsRejected()
{
    auto tracker = FollowYouTracker();
    tracker.setChords({ makeChord(1000, { 60 }, { 0 }), makeChord(2000, { 62 }, { 0 }) });
    const auto window = makeWindow(100, 100);

    const auto result = tracker.onNotePlayed(60, 1101, window);
    QVERIFY(!result.matched);
    QCOMPARE(tracker.currentChordIndex(), std::size_t(0));
}

void FollowYouTrackerTests::testPauseBoundary_data()
{
    QTest::addColumn<int>("playbackTick");
    QTest::addColumn<bool>("expectedWaiting");

    QTest::newRow("before chord") << 900 << false;
    QTest::newRow("at chord tick") << 1000 << false;
    QTest::newRow("at end of after window") << 1100 << false;
    QTest::newRow("one tick after window") << 1101 << true;
}

void FollowYouTrackerTests::testPauseBoundary()
{
    QFETCH(int, playbackTick);
    QFETCH(bool, expectedWaiting);

    auto tracker = FollowYouTracker();
    tracker.setChords({ makeChord(1000, { 60 }, { 0 }), makeChord(2000, { 62 }, { 0 }) });
    const auto result = tracker.updatePlaybackPosition(playbackTick, makeWindow(100, 100));

    QCOMPARE(tracker.isWaitingForPlayer(), expectedWaiting);
    QCOMPARE(result.startedWaitingForPlayer, expectedWaiting);
}

void FollowYouTrackerTests::testWaitingAcceptsInputOutsideWindowAndRequestsResume()
{
    auto tracker = FollowYouTracker();
    tracker.setChords({ makeChord(1000, { 60 }, { 0 }), makeChord(2000, { 62 }, { 0 }) });
    const auto window = makeWindow(100, 100);

    const auto update = tracker.updatePlaybackPosition(1101, window);
    QVERIFY(update.startedWaitingForPlayer);
    QVERIFY(tracker.isWaitingForPlayer());

    const auto result = tracker.onNotePlayed(60, 1500, window);
    QVERIFY(result.matched);
    QVERIFY(result.chordCompleted);
    QVERIFY(result.resumePlayback);
    QVERIFY(!tracker.isWaitingForPlayer());
    QCOMPARE(tracker.currentChordIndex(), std::size_t(1));
}

void FollowYouTrackerTests::testClearedWaitingStateStopsAcceptingLateInput()
{
    auto tracker = FollowYouTracker();
    tracker.setChords({ makeChord(1000, { 60 }, { 0 }), makeChord(2000, { 62 }, { 0 }) });
    const auto window = makeWindow(100, 100);

    tracker.updatePlaybackPosition(1101, window);
    QVERIFY(tracker.isWaitingForPlayer());
    tracker.clearWaitingForPlayer();
    QVERIFY(!tracker.isWaitingForPlayer());

    const auto result = tracker.onNotePlayed(60, 1500, window);
    QVERIFY(!result.matched);
    QCOMPARE(tracker.currentChordIndex(), std::size_t(0));
}

void FollowYouTrackerTests::testContinuousPlaybackDoesNotRequirePausing()
{
    auto tracker = FollowYouTracker();
    tracker.setChords({
        makeChord(0, { 60 }, { 0 }),
        makeChord(1000, { 62 }, { 0 }),
        makeChord(2000, { 64 }, { 0 }),
    });
    const auto window = makeWindow(100, 100);

    const auto updateTicks = std::vector<int>({ 0, 500, 900, 1000, 1100, 1500, 1900, 2000, 2100, 2500 });
    const auto noteTicks = std::vector<int>({ 0, 900, 1900 });
    const auto pitches = std::vector<int>({ 60, 62, 64 });

    auto noteIndex = std::size_t(0);
    for (const auto tick : updateTicks) {
        const auto update = tracker.updatePlaybackPosition(tick, window);
        QVERIFY(!update.startedWaitingForPlayer);
        QVERIFY(!tracker.isWaitingForPlayer());

        if (noteIndex < noteTicks.size() && noteTicks[noteIndex] == tick) {
            const auto result = tracker.onNotePlayed(pitches[noteIndex], tick, window);
            QVERIFY(result.matched);
            QVERIFY(result.chordCompleted);
            QVERIFY(!result.resumePlayback);
            QVERIFY(!tracker.isWaitingForPlayer());
            ++noteIndex;
        }
    }

    QCOMPARE(noteIndex, pitches.size());
    QVERIFY(tracker.expectedNotes().empty());
}

void FollowYouTrackerTests::testFutureNoteIsNotCreditedEarly()
{
    auto tracker = FollowYouTracker();
    tracker.setChords({ makeChord(1000, { 60 }, { 0 }), makeChord(2000, { 62 }, { 0 }) });
    const auto window = makeWindow(100, 100);

    const auto futureResult = tracker.onNotePlayed(62, 1900, window);
    QVERIFY(!futureResult.matched);
    QCOMPARE(tracker.currentChordIndex(), std::size_t(0));

    const auto currentResult = tracker.onNotePlayed(60, 1000, window);
    QVERIFY(currentResult.matched);
    QVERIFY(currentResult.chordCompleted);
    QCOMPARE(tracker.currentChordIndex(), std::size_t(1));
    QCOMPARE(tracker.expectedNotes(), std::vector<int>({ 62 }));
}

void FollowYouTrackerTests::testMultipleNotesInChord()
{
    auto tracker = FollowYouTracker();
    tracker.setChords({ makeChord(1000, { 60, 64 }, { 0, 0 }), makeChord(2000, { 67 }, { 0 }) });
    const auto window = makeWindow(100, 100);

    const auto first = tracker.onNotePlayed(60, 1000, window);
    QVERIFY(first.matched);
    QVERIFY(!first.chordCompleted);
    QCOMPARE(tracker.expectedNotes(), std::vector<int>({ 64 }));

    tracker.updatePlaybackPosition(1101, window);
    QVERIFY(tracker.isWaitingForPlayer());

    const auto second = tracker.onNotePlayed(64, 1500, window);
    QVERIFY(second.matched);
    QVERIFY(second.chordCompleted);
    QVERIFY(second.resumePlayback);
    QCOMPARE(tracker.currentChordIndex(), std::size_t(1));
}

void FollowYouTrackerTests::testChordsWithoutRequiredNotesAreSkipped_data()
{
    QTest::addColumn<int>("hand");
    QTest::addColumn<int>("firstPitch");
    QTest::addColumn<int>("firstStaff");
    QTest::addColumn<int>("secondPitch");
    QTest::addColumn<int>("secondStaff");
    QTest::addColumn<int>("expectedPitch");
    QTest::addColumn<int>("expectedIndex");

    QTest::newRow("right hand skips left-hand-only chord")
        << static_cast<int>(FollowYouTracker::Hand::Right) << 48 << 1 << 60 << 0 << 60 << 1;
    QTest::newRow("left hand skips right-hand-only chord")
        << static_cast<int>(FollowYouTracker::Hand::Left) << 60 << 0 << 48 << 1 << 48 << 1;
    QTest::newRow("both hands uses first chord")
        << static_cast<int>(FollowYouTracker::Hand::Both) << 60 << 0 << 48 << 1 << 60 << 0;
}

void FollowYouTrackerTests::testChordsWithoutRequiredNotesAreSkipped()
{
    QFETCH(int, hand);
    QFETCH(int, firstPitch);
    QFETCH(int, firstStaff);
    QFETCH(int, secondPitch);
    QFETCH(int, secondStaff);
    QFETCH(int, expectedPitch);
    QFETCH(int, expectedIndex);

    auto tracker = FollowYouTracker();
    tracker.setChords({
        makeChord(1000, { firstPitch }, { firstStaff }),
        makeChord(2000, { secondPitch }, { secondStaff }),
    });
    tracker.setHand(static_cast<FollowYouTracker::Hand>(hand));

    QCOMPARE(tracker.currentChordIndex(), std::size_t(expectedIndex));
    QCOMPARE(tracker.expectedNotes(), std::vector<int>({ expectedPitch }));
}

void FollowYouTrackerTests::testSeekResetsTargetChordProgress()
{
    auto tracker = FollowYouTracker();
    tracker.setChords({ makeChord(1000, { 60 }, { 0 }), makeChord(2000, { 62 }, { 0 }) });
    const auto window = makeWindow(100, 100);

    tracker.onNotePlayed(60, 1000, window);
    QCOMPARE(tracker.currentChordIndex(), std::size_t(1));

    tracker.onNotePlayed(62, 2000, window);
    QCOMPARE(tracker.currentChordIndex(), std::size_t(2));

    tracker.seekToChord(0);
    QCOMPARE(tracker.currentChordIndex(), std::size_t(0));
    QCOMPARE(tracker.expectedNotes(), std::vector<int>({ 60 }));

    tracker.onNotePlayed(60, 1000, window);
    QCOMPARE(tracker.currentChordIndex(), std::size_t(1));
    QCOMPARE(tracker.expectedNotes(), std::vector<int>({ 62 }));
}

void FollowYouTrackerTests::testReplayAlreadyMatchedNoteInIncompleteChordIsNotRejected()
{
    auto tracker = FollowYouTracker();
    tracker.setChords({ makeChord(1000, { 60, 64, 67 }, { 0, 0, 0 }), makeChord(2000, { 72 }, { 0 }) });
    const auto window = makeWindow(100, 100);

    const auto first = tracker.onNotePlayed(60, 1000, window);
    QVERIFY(first.matched);
    QVERIFY(!first.alreadyMatched);
    QVERIFY(!first.chordCompleted);

    const auto second = tracker.onNotePlayed(64, 1000, window);
    QVERIFY(second.matched);
    QVERIFY(!second.alreadyMatched);
    QVERIFY(!second.chordCompleted);
    QCOMPARE(tracker.expectedNotes(), std::vector<int>({ 67 }));

    const auto replay60 = tracker.onNotePlayed(60, 1000, window);
    QVERIFY(!replay60.matched);
    QVERIFY(replay60.alreadyMatched);
    QVERIFY(!replay60.chordCompleted);

    const auto replay64 = tracker.onNotePlayed(64, 1000, window);
    QVERIFY(!replay64.matched);
    QVERIFY(replay64.alreadyMatched);
    QVERIFY(!replay64.chordCompleted);

    const auto third = tracker.onNotePlayed(67, 1000, window);
    QVERIFY(third.matched);
    QVERIFY(!third.alreadyMatched);
    QVERIFY(third.chordCompleted);
    QCOMPARE(tracker.currentChordIndex(), std::size_t(1));
}

void FollowYouTrackerTests::testReplayChordAsAWholeWithMissingNoteArrivingFirst()
{
    auto tracker = FollowYouTracker();
    tracker.setChords({ makeChord(1000, { 60, 64, 67 }, { 0, 0, 0 }), makeChord(2000, { 72 }, { 0 }) });
    const auto window = makeWindow(100, 100);

    tracker.onNotePlayed(60, 1000, window);
    tracker.onNotePlayed(64, 1000, window);

    tracker.updatePlaybackPosition(1101, window);
    QVERIFY(tracker.isWaitingForPlayer());

    const auto result67 = tracker.onNotePlayed(67, 1500, window);
    QVERIFY(result67.matched);
    QVERIFY(!result67.alreadyMatched);
    QVERIFY(result67.chordCompleted);
    QVERIFY(result67.resumePlayback);
    QCOMPARE(tracker.currentChordIndex(), std::size_t(1));

    const auto result60 = tracker.onNotePlayed(60, 1500, window);
    QVERIFY(!result60.matched);
    QVERIFY(result60.alreadyMatched);

    const auto result64 = tracker.onNotePlayed(64, 1500, window);
    QVERIFY(!result64.matched);
    QVERIFY(result64.alreadyMatched);

    QCOMPARE(tracker.currentChordIndex(), std::size_t(1));
    QCOMPARE(tracker.expectedNotes(), std::vector<int>({ 72 }));
}

void FollowYouTrackerTests::testWrongNoteDuringChordRetryIsRejected()
{
    auto tracker = FollowYouTracker();
    tracker.setChords({ makeChord(1000, { 60, 64, 67 }, { 0, 0, 0 }), makeChord(2000, { 72 }, { 0 }) });
    const auto window = makeWindow(100, 100);

    tracker.onNotePlayed(60, 1000, window);
    tracker.onNotePlayed(64, 1000, window);

    const auto wrong = tracker.onNotePlayed(62, 1000, window);
    QVERIFY(!wrong.matched);
    QVERIFY(!wrong.alreadyMatched);
}

void FollowYouTrackerTests::testUnisonNotesMatchedInSingleStrike()
{
    // A unison chord where two voices share the same pitch should be fully satisfied by a single key strike
    auto tracker = FollowYouTracker();
    tracker.setChords({
        makeChord(1000, { 64, 64 }, { 0, 0 }),
        makeChord(2000, { 64, 64, 71 }, { 0, 1, 0 }),
        makeChord(3000, { 72 }, { 0 }),
    });
    const auto window = makeWindow(100, 100);

    // Expected notes must deduplicate unison pitches so the keyboard highlights only one key
    QCOMPARE(tracker.expectedNotes(), std::vector<int>({ 64 }));

    // Striking the pitch once must match both notes and complete the chord
    const auto firstResult = tracker.onNotePlayed(64, 1000, window);
    QVERIFY(firstResult.matched);
    QVERIFY(!firstResult.alreadyMatched);
    QVERIFY(firstResult.chordCompleted);
    QCOMPARE(firstResult.noteIndices, std::vector<std::size_t>({ 0, 1 }));
    QCOMPARE(tracker.currentChordIndex(), std::size_t(1));

    // For a chord with unison notes plus another pitch, striking the unison pitch must match both without completing the chord
    QCOMPARE(tracker.expectedNotes(), (std::vector<int>{ 64, 71 }));
    const auto secondResult = tracker.onNotePlayed(64, 2000, window);
    QVERIFY(secondResult.matched);
    QVERIFY(!secondResult.chordCompleted);
    QCOMPARE(secondResult.noteIndices, (std::vector<std::size_t>{ 0, 1 }));
    QCOMPARE(tracker.expectedNotes(), std::vector<int>({ 71 }));

    // Replaying the unison pitch while the chord is incomplete should not be rejected as a wrong note
    const auto replayResult = tracker.onNotePlayed(64, 2000, window);
    QVERIFY(!replayResult.matched);
    QVERIFY(replayResult.alreadyMatched);

    // Playing the remaining pitch completes the chord
    const auto thirdResult = tracker.onNotePlayed(71, 2000, window);
    QVERIFY(thirdResult.matched);
    QVERIFY(thirdResult.chordCompleted);
    QCOMPARE(tracker.currentChordIndex(), std::size_t(2));

    // Trailing unison input within the grace period should be accepted as already matched
    const auto trailingResult = tracker.onNotePlayed(64, 2000, window);
    QVERIFY(!trailingResult.matched);
    QVERIFY(trailingResult.alreadyMatched);
}

QTEST_MAIN(FollowYouTrackerTests)
#include "followyoutrackertests.moc"
