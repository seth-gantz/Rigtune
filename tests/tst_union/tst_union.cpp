// SPDX-License-Identifier: GPL-3.0-or-later
/**
 *  engine/source/union: the operation Compare's difference trace is built on
 *  (DESIGN.md §8, PLAN.md §4.1 task 1). Compare draws A − B, with A the
 *  "after" trace: the difference must equal magnitude A (dB) − magnitude
 *  B (dB) at every bin, and its phase the phase of A relative to B.
 *
 *  Union offers Subtract and Diff, each in the Vector, Polar, dB and Power
 *  types. These tests check the dB type, the one that subtracts levels:
 *  - Subtract gives A − B in dB at every bin;
 *  - Diff gives |A − B|, so it loses which trace is louder;
 *  - the phase is that of A relative to B, in the Polar, dB and Power
 *    types (Diff: its size), at every bin. It used to read mirrored, −x
 *    for x, in about half the bins (tests/README.md U19, fixed by fix 21).
 *
 *  Input: two fake sources with the bins of FFT 16384 at 48 kHz, and per-bin
 *  values drawn from fixed seeds.
 */
#include <cmath>
#include <complex>
#include <memory>
#include <random>
#include <vector>

#include <QtTest>

#include "testutil.h"
#include "abstract/source.h"
#include "source/union.h"

namespace {

constexpr unsigned int FFT = 16384;
constexpr unsigned int RATE = 48000;

class FakeSource : public Abstract::Source
{
public:
    FakeSource(unsigned int seed)
        : Abstract::Source(nullptr)
    {
        std::mt19937 random(seed);
        // -26 dB to +12 dB, and any phase
        std::uniform_real_distribution<float> gain(0.05f, 4.f), angle(-3.14159f, 3.14159f), unit(0.f, 1.f);
        std::vector<FTData> data(FFT / 2);
        for (unsigned int i = 0; i < data.size(); ++i) {
            data[i].frequency = static_cast<float>(double(i) * RATE / FFT);
            data[i].module = gain(random);
            data[i].magnitude = gain(random);
            data[i].phase.polar(angle(random));
            data[i].coherence = unit(random);
        }
        setFrequencyDomainData(std::move(data));
        setActive(true);
    }
    Shared::Source clone() const override
    {
        return {};
    }
};

// A union of `a` minus `b`, calculated once
std::shared_ptr<Union> difference(const Shared::Source &a, const Shared::Source &b, Union::Operation operation,
                                  Union::Type type = Union::dB)
{
    auto result = std::make_shared<Union>();
    result->setType(type);
    result->setOperation(operation);
    result->setSource(0, a);
    result->setSource(1, b);
    result->setActive(true);
    result->calc();
    return result;
}

// the phase of `a` relative to `b`, in (-pi, pi]
double relativePhase(const Complex &a, const Complex &b)
{
    return std::arg(std::complex<double>(a.real, a.imag) * std::conj(std::complex<double>(b.real, b.imag)));
}

double wrapped(double angle)
{
    return std::remainder(angle, 2 * M_PI);
}

} // namespace

class TestUnion : public QObject
{
    Q_OBJECT

private slots:
    void subtractGivesTheDifferenceInDecibels();
    void diffLosesWhichIsLouder();
    void subtractPhase_data();
    void subtractPhase();
};

// Subtract, dB type: magnitude(i) = magnitude A(i) − magnitude B(i).
//
// Tolerance 1e-5 dB. Union subtracts the two dB values in float (a rounding
// of at most half an ulp of the larger, under 1.9e-6 dB for these -26 to
// +12 dB values), stores the result as a linear ratio with
// std::pow(10, x / 20) (relative error about 1e-7, so 1e-6 dB), and
// magnitude(i) reads it back with 20 log10 (another 1e-6 dB). The sum stays
// under 5e-6; 1e-5 leaves a factor of two.
void TestUnion::subtractGivesTheDifferenceInDecibels()
{
    const Shared::Source a(std::make_shared<FakeSource>(1));
    const Shared::Source b(std::make_shared<FakeSource>(2));
    const auto result = difference(a, b, Union::Subtract);
    const Shared::Source source(result);

    QCOMPARE(result->frequencyDomainSize(), FFT / 2);
    double worst = 0;
    unsigned int worstAt = 0;
    result->lock();
    for (unsigned int i = 0; i < result->frequencyDomainSize(); ++i) {
        const double expected = double(a->magnitude(i)) - double(b->magnitude(i));
        const double error = std::abs(double(result->magnitude(i)) - expected);
        if (!(error <= worst)) {
            worst = error;
            worstAt = i;
        }
    }
    result->unlock();
    qInfo("worst %.2g dB at bin %u", worst, worstAt);
    QVERIFY2(worst <= 1e-5, qPrintable(QString("%1 dB at bin %2").arg(worst).arg(worstAt)));
}

// Diff, dB type: |A − B|. Where B is louder, it reads as if A were, so it
// cannot show "A is louder here" (DESIGN.md §8). Same tolerance as above.
void TestUnion::diffLosesWhichIsLouder()
{
    const Shared::Source a(std::make_shared<FakeSource>(1));
    const Shared::Source b(std::make_shared<FakeSource>(2));
    const auto result = difference(a, b, Union::Diff);

    unsigned int quieter = 0;
    result->lock();
    for (unsigned int i = 0; i < result->frequencyDomainSize(); ++i) {
        const double expected = double(a->magnitude(i)) - double(b->magnitude(i));
        QVERIFY(std::abs(double(result->magnitude(i)) - std::abs(expected)) <= 1e-5);
        if (expected < -0.01) {
            ++quieter;
            QVERIFY(result->magnitude(i) > 0);
        }
    }
    result->unlock();
    QVERIFY(quieter > FFT / 8);   // random levels: about half the bins
}

// Subtract and Diff: the phase is that of A relative to B, arg(A · conj B),
// in the Polar, dB and Power types, which share the code (Vector subtracts
// the complex values instead); Diff writes its size, |arg(A · conj B)|.
// Union took the cosine from the dot product of the two unit vectors, but
// the sign from sin A − sin B. Since
// sin A − sin B = 2 cos((A + B) / 2) sin((A − B) / 2) and
// cos A + cos B = 2 cos((A + B) / 2) cos((A − B) / 2), that is the sign of
// sin(A − B) only when cos A + cos B > 0: elsewhere, about half the bins,
// the phase read mirrored, −x for x (U19). Fix 21 takes A · conj B,
// normalised. The phase read here in double, from the stored unit vector.
//
// Tolerance, Subtract: 4e-7 rad. The phase goes through about six float
// roundings: the product's two multiplications and a sum, normalising (a
// square root and a division), and calc()'s final normalise. Each moves a
// unit vector's direction by at most u = 6e-8 rad: 3.6e-7 in all.
// Diff adds arg() (atan2f, within 2 ulp of a result up to pi, 4.8e-7) and
// polar() (cosf and sinf, 1.2e-7), so 1e-6 rad.
void TestUnion::subtractPhase_data()
{
    QTest::addColumn<int>("operation");
    QTest::addColumn<int>("type");
    QTest::addColumn<double>("tolerance");
    QTest::newRow("Subtract, dB") << int(Union::Subtract) << int(Union::dB) << 4e-7;
    QTest::newRow("Subtract, Polar") << int(Union::Subtract) << int(Union::Polar) << 4e-7;
    QTest::newRow("Subtract, Power") << int(Union::Subtract) << int(Union::Power) << 4e-7;
    QTest::newRow("Diff, dB") << int(Union::Diff) << int(Union::dB) << 1e-6;
}

void TestUnion::subtractPhase()
{
    QFETCH(int, operation);
    QFETCH(int, type);
    QFETCH(double, tolerance);
    const Shared::Source a(std::make_shared<FakeSource>(1));
    const Shared::Source b(std::make_shared<FakeSource>(2));
    const auto result = difference(a, b, static_cast<Union::Operation>(operation), static_cast<Union::Type>(type));
    const bool size = operation == Union::Diff;

    double worst = 0;
    unsigned int worstAt = 0, wouldMirror = 0;
    result->lock();
    for (unsigned int i = 0; i < result->frequencyDomainSize(); ++i) {
        const double relative = relativePhase(a->phase(i), b->phase(i));
        const double expected = size ? std::abs(relative) : relative;
        const Complex phase = result->phase(i);
        const double read = std::atan2(double(phase.imag), double(phase.real));
        const double error = std::abs(wrapped(read - expected));
        if (!(error <= worst)) {
            worst = error;
            worstAt = i;
        }
        // the bins that used to read mirrored
        const double cosSum = std::cos(double(a->phase(i).arg())) + std::cos(double(b->phase(i).arg()));
        wouldMirror += cosSum < 0 && std::abs(std::sin(relative)) > 1e-3 ? 1 : 0;
    }
    result->unlock();
    qInfo("worst %.2g rad at bin %u; %u bins read mirrored before fix 21", worst, worstAt, wouldMirror);

    QVERIFY2(wouldMirror > FFT / 8, "the data reaches the bins U19 got wrong");
    QVERIFY2(worst <= tolerance, qPrintable(QString("%1 rad at bin %2").arg(worst).arg(worstAt)));
}

QTEST_GUILESS_MAIN(TestUnion)
#include "tst_union.moc"
