// SPDX-License-Identifier: GPL-3.0-or-later
/**
 *  The Setup assistant's level check (DESIGN.md §6.3, D18, D48): every row
 *  of the table, first match per row, at and just past each threshold.
 *
 *  The verdicts compare dBFS values with fixed thresholds, so every check
 *  is exact: no tolerance. The levels just past a threshold are 0.01 dB
 *  away, far more than a double's rounding of these differences.
 */
#include <cmath>
#include <limits>

#include <QtTest>

#include "setupthresholds.h"

using namespace SetupThresholds;

namespace {

const double SILENT = -std::numeric_limits<double>::infinity();
const QString OUT = QStringLiteral("Out 1");
const QString REFERENCE = QStringLiteral("In 2");
const QString MIC = QStringLiteral("In 1");

} // namespace

class TestSetupThresholds : public QObject
{
    Q_OBJECT

private slots:
    void reference_data();
    void reference();
    void mic_data();
    void mic();
    void roomNoiseFloor();
};

void TestSetupThresholds::reference_data()
{
    QTest::addColumn<double>("peak");
    QTest::addColumn<bool>("clipped");
    QTest::addColumn<int>("status");
    QTest::addColumn<QString>("text");

    const QString clipping = "Clipping. Turn down the input gain on your interface.";
    const QString none = "No signal on the reference input. Check the loopback cable from Out 1 to In 2.";
    const QString hot = "The reference is very hot. Turn down its input gain a little.";
    const int error = static_cast<int>(Status::Error), warning = static_cast<int>(Status::Warning),
              good = static_cast<int>(Status::Good);

    QTest::newRow("latched clip, quiet now") << -40.0 << true << error << clipping;
    QTest::newRow("peak at the clip level") << -0.1 << false << error << clipping;
    QTest::newRow("just under the clip level: hot") << -0.11 << false << warning << hot;
    QTest::newRow("silent") << SILENT << false << error << none;
    QTest::newRow("just under -60") << -60.01 << false << error << none;
    QTest::newRow("at -60: good") << -60.0 << false << good << QString("Good");
    QTest::newRow("at -3: good") << -3.0 << false << good << QString("Good");
    QTest::newRow("just over -3: hot") << -2.99 << false << warning << hot;
}

void TestSetupThresholds::reference()
{
    QFETCH(double, peak);
    QFETCH(bool, clipped);
    QFETCH(int, status);
    QFETCH(QString, text);
    const auto verdict = SetupThresholds::reference(peak, clipped, OUT, REFERENCE);
    QCOMPARE(static_cast<int>(verdict.status), status);
    QCOMPARE(verdict.text, text);
}

void TestSetupThresholds::mic_data()
{
    QTest::addColumn<double>("peak");
    QTest::addColumn<double>("slow");
    QTest::addColumn<double>("room");
    QTest::addColumn<bool>("clipped");
    QTest::addColumn<int>("status");
    QTest::addColumn<QString>("text");

    const QString clipping = "Clipping. Turn down the input gain on your interface.";
    const QString unheard = "The mic doesn't hear the test signal. Is the amp on? Is the mic plugged into In 1, "
                            "with phantom power if it needs it?";
    const QString quiet = "Too quiet. Turn up the test signal or the amp, or move the mic closer.";
    const QString usable = "Usable, but louder gives cleaner results.";
    const QString hot = "The mic is very hot. Turn down its input gain a little.";
    const int error = static_cast<int>(Status::Error), warning = static_cast<int>(Status::Warning),
              good = static_cast<int>(Status::Good);

    // room noise -60 dBFS RMS
    QTest::newRow("latched clip") << -20.0 << -30.0 << -60.0 << true << error << clipping;
    QTest::newRow("peak at the clip level") << -0.1 << -10.0 << -60.0 << false << error << clipping;
    QTest::newRow("silent mic") << SILENT << SILENT << -60.0 << false << error << unheard;
    QTest::newRow("2.99 dB above") << -45.0 << -57.01 << -60.0 << false << error << unheard;
    QTest::newRow("3 dB above") << -45.0 << -57.0 << -60.0 << false << warning << quiet;
    QTest::newRow("9.99 dB above") << -40.0 << -50.01 << -60.0 << false << warning << quiet;
    QTest::newRow("10 dB above") << -40.0 << -50.0 << -60.0 << false << warning << usable;
    QTest::newRow("19.99 dB above") << -30.0 << -40.01 << -60.0 << false << warning << usable;
    QTest::newRow("20 dB above") << -30.0 << -40.0 << -60.0 << false << good
                                 << QString("Good — 20 dB above the room noise.");
    QTest::newRow("24 dB above") << -24.0 << -36.0 << -60.0 << false << good
                                 << QString("Good — 24 dB above the room noise.");
    QTest::newRow("good level, peak just under -3") << -3.01 << -20.0 << -60.0 << false << good
                                                    << QString("Good — 40 dB above the room noise.");
    QTest::newRow("good level, peak at -3: hot") << -3.0 << -20.0 << -60.0 << false << warning << hot;
}

void TestSetupThresholds::mic()
{
    QFETCH(double, peak);
    QFETCH(double, slow);
    QFETCH(double, room);
    QFETCH(bool, clipped);
    QFETCH(int, status);
    QFETCH(QString, text);
    const auto verdict = SetupThresholds::mic(peak, slow, room, clipped, MIC);
    QCOMPARE(static_cast<int>(verdict.status), status);
    QCOMPARE(verdict.text, text);
}

// A silent room counts as the meter's floor, so "above the room noise" is
// a number; a silent mic is below anything.
void TestSetupThresholds::roomNoiseFloor()
{
    QCOMPARE(aboveRoomNoise(-100, SILENT), 60.0);
    QCOMPARE(aboveRoomNoise(-100, -200), 60.0);
    QCOMPARE(aboveRoomNoise(-100, -80), -20.0);
    QVERIFY(std::isinf(aboveRoomNoise(SILENT, -60)) && aboveRoomNoise(SILENT, -60) < 0);
    QVERIFY(std::isinf(aboveRoomNoise(std::nan(""), -60)));
}

QTEST_GUILESS_MAIN(TestSetupThresholds)
#include "tst_setupthresholds.moc"
