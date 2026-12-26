#include "../rating.h"

#include <QtTest/QtTest>

using namespace PianoBooster;

class RatingTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void testInitialState();
    void testAccuracyStepUp();
    void testAccuracyStepDown();
    void testRatingPercentage();
    void testBounds();
};

void RatingTests::testInitialState()
{
    auto rating = Rating(nullptr);
    QCOMPARE(rating.accuracy(), 0.5);
    QCOMPARE(rating.rating(), 100.0);
    QCOMPARE(rating.totalNotes(), 0);
    QCOMPARE(rating.playedNotes(), 0);
    QCOMPARE(rating.wrongNotes(), 0);
    QCOMPARE(rating.lateNotes(), 0);
}

void RatingTests::testAccuracyStepUp()
{
    auto rating = Rating(nullptr);
    auto initialAccuracy = rating.accuracy();

    rating.addTotalNotes(1);
    rating.calculateAccuracy(false);

    QVERIFY(rating.accuracy() > initialAccuracy);
}

void RatingTests::testAccuracyStepDown()
{
    auto rating = Rating(nullptr);
    auto initialAccuracy = rating.accuracy();

    rating.addLateNotes(1);
    rating.calculateAccuracy(false);

    QVERIFY(rating.accuracy() < initialAccuracy);
}

void RatingTests::testRatingPercentage()
{
    auto rating = Rating(nullptr);
    rating.addTotalNotes(10);
    rating.addPlayedNotes(8);
    rating.addLateNotes(1);
    rating.addWrongNotes(1);

    // 10 total - 1 late - 1 wrong = 8 / 10 -> 80%
    QCOMPARE(rating.rating(), 80.0);
}

void RatingTests::testBounds()
{
    auto rating = Rating(nullptr);
    for (auto i = int(0); i < 100; ++i) {
        rating.addLateNotes(1);
        rating.calculateAccuracy(false);
    }
    QVERIFY(rating.accuracy() >= 0.0);

    rating.reset();
    for (auto i = int(0); i < 200; ++i) {
        rating.addTotalNotes(1);
        rating.calculateAccuracy(false);
    }
    QVERIFY(rating.accuracy() <= 1.0);
}

QTEST_MAIN(RatingTests)
#include "ratingtests.moc"
