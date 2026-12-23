// SPDX-License-Identifier: GPL-3.0-or-later
//
// Smoke test of the chart items in a real window (PLAN.md §2.3): the scene
// graph draws a trace where its value is, with its colour and coherence
// fade, and the spectrogram's texture rows arrive on screen. The geometry
// itself is checked in tst_chartgeometry; this checks that it reaches the
// GPU through the backend of the platform (OpenGL, Metal or Direct3D).
//
// Qt Quick's software backend draws no geometry nodes, so the test skips
// there (QT_QPA_PLATFORM=offscreen always uses it). CI sets APP_REQUIRE_RHI
// so that a skip is a failure; on Linux, CTest runs the test under xvfb-run
// when it is installed (tests/CMakeLists.txt).
//
// Input: sources with the same values in every bin, so that every column of
// a plot reads the same value.

#include <cmath>
#include <memory>
#include <vector>

#include <QQuickItem>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QtTest>

#include "abstract/source.h"
#include "charttrace.h"
#include "frequencyaxis.h"
#include "frequencyplotitem.h"
#include "spectrogramitem.h"
#include "timeplotitem.h"
#include "valueaxis.h"

using namespace Charts;

namespace {

class FlatSource : public Abstract::Source
{
public:
    FlatSource(float magnitude, float coherence, float module)
        : Abstract::Source(nullptr)
    {
        const unsigned int fftSize = 16384, sampleRate = 48000;
        std::vector<FTData> data(fftSize / 2);
        for (unsigned int i = 0; i < data.size(); ++i) {
            data[i].frequency = static_cast<float>(double(i) * sampleRate / fftSize);
            data[i].magnitude = magnitude;
            data[i].coherence = coherence;
            data[i].module = module;
            data[i].peakSquared = module * module;
            data[i].phase.polar(0.f);
        }
        setFrequencyDomainData(std::move(data));
    }
    // every curve and time reads `dBFS`
    void setLevel(float dBFS)
    {
        for (auto &level : m_levelsData) {
            level.second = dBFS;
        }
    }
    void update()
    {
        emit readyRead();
    }
    Shared::Source clone() const override
    {
        return {};
    }
};

std::shared_ptr<FlatSource> flatSource(float magnitude, float coherence, float module = 0.01f)
{
    return std::make_shared<FlatSource>(magnitude, coherence, module);
}

// The rows of column x (in item pixels) where red is at least `threshold`,
// and the most red there.
struct Column {
    int first = -1;
    int last = -1;
    int maxRed = 0;
};

Column redIn(const QImage &image, double x, int threshold)
{
    Column column;
    const double scale = image.devicePixelRatio();
    const int px = static_cast<int>(x * scale);
    for (int y = 0; y < image.height(); ++y) {
        const QRgb pixel = image.pixel(px, y);
        if (qGreen(pixel) > 16 || qBlue(pixel) > 16) {
            continue;   // not the trace
        }
        column.maxRed = std::max(column.maxRed, qRed(pixel));
        if (qRed(pixel) >= threshold) {
            if (column.first < 0) {
                column.first = y;
            }
            column.last = y;
        }
    }
    return column;
}

} // namespace

class TestChartRender : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void magnitudeIsDrawnAtItsValue();
    void lowCoherenceFadesToTheFloor();
    void spectrogramShowsTheLevel();
    void spectrogramPausesAndRestarts();
    void levelHistoryIsDrawn();

private:
    std::unique_ptr<QQuickWindow> m_window;
};

void TestChartRender::initTestCase()
{
    m_window = std::make_unique<QQuickWindow>();
    m_window->setColor(Qt::black);
    m_window->resize(400, 300);
    m_window->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_window.get()));
    const auto api = m_window->rendererInterface()->graphicsApi();
    if (api == QSGRendererInterface::Software) {
        if (qEnvironmentVariableIsSet("APP_REQUIRE_RHI")) {
            QFAIL("Qt Quick runs on its software backend, which draws no charts");
        }
        QSKIP("Qt Quick runs on its software backend, which draws no charts; "
              "run with a display (xvfb-run on Linux) to test them");
    }
    qInfo() << "graphics API" << api << "on" << QGuiApplication::platformName();
}

// A trace at +6.02 dB (magnitude 2) on a -18..18 dB axis 300 px high is at
// y = 300 * (18 - 6.02) / 36 = 99.8 px in every column. Tolerance: the line
// is 2 px wide, so it covers y +-1 px; a pixel is drawn when its centre is
// inside, so the rows drawn are within 1 px of y, plus 0.5 px for the
// centre of a row and 0.5 px for a device pixel ratio that is not 1.
void TestChartRender::magnitudeIsDrawnAtItsValue()
{
    const auto source = flatSource(2.f, 1.f);
    ChartTrace trace{Shared::Source(source)};
    trace.setColor(QColor(255, 0, 0));
    trace.setWidth(2);
    FrequencyAxis axis;
    ValueAxis value;
    value.setLowerLimit(-36);
    value.setUpperLimit(36);
    value.setRange(-18, 18);

    auto plot = std::make_unique<FrequencyPlotItem>(m_window->contentItem());
    plot->setSize(QSizeF(400, 300));
    plot->setAxis(&axis);
    plot->setValueAxis(&value);
    plot->setTraces({&trace});

    const QImage image = m_window->grabWindow();
    QVERIFY(!image.isNull());
    const double scale = image.devicePixelRatio();
    const double y = value.toPosition(20 * std::log10(2.0), 300) * scale;
    for (double x = 4; x < 400; x += 8) {
        const auto column = redIn(image, x, 128);
        QVERIFY2(column.first >= 0, qPrintable(QString("no trace at x = %1").arg(x)));
        QVERIFY2(column.first + 0.5 >= y - (1 + 1) * scale && column.last + 0.5 <= y + (1 + 1) * scale,
                 qPrintable(QString("rows %1 to %2 at x = %3, for y = %4")
                            .arg(column.first).arg(column.last).arg(x).arg(y)));
        // coherence 1: no fade
        QCOMPARE(column.maxRed, 255);
    }
}

// Coherence 0.5 is below the threshold (0.7): the trace is drawn at the
// floor's alpha, 0.2 (FrequencyPlotItem::COHERENCE_FLOOR), premultiplied:
// red 0.2 * 255 = 51 over black. Tolerance 2: the colour is rounded to 8
// bits in the vertex and again in the blend.
void TestChartRender::lowCoherenceFadesToTheFloor()
{
    const auto source = flatSource(1.f, 0.5f);
    ChartTrace trace{Shared::Source(source)};
    trace.setColor(QColor(255, 0, 0));
    FrequencyAxis axis;
    ValueAxis value;
    value.setRange(-18, 18);

    auto plot = std::make_unique<FrequencyPlotItem>(m_window->contentItem());
    plot->setSize(QSizeF(400, 300));
    plot->setAxis(&axis);
    plot->setValueAxis(&value);
    plot->setTraces({&trace});

    const QImage image = m_window->grabWindow();
    const int expected = qRound(FrequencyPlotItem::COHERENCE_FLOOR * 255);
    for (double x = 4; x < 400; x += 8) {
        const auto column = redIn(image, x, 1);
        QVERIFY2(column.first >= 0, qPrintable(QString("no trace at x = %1").arg(x)));
        QVERIFY2(std::abs(column.maxRed - expected) <= 2,
                 qPrintable(QString("red %1 at x = %2").arg(column.maxRed).arg(x)));
    }
}

// A level of -50 dBFS (module 10^-2.5) on the default -90..10 dB scale is
// 40 % up inferno. After more updates than the spectrogram has rows, every
// row shows it. Tolerance 1 per channel: linear texture filtering between
// equal texels, rounded to 8 bits.
void TestChartRender::spectrogramShowsTheLevel()
{
    const auto source = flatSource(1.f, 1.f, static_cast<float>(std::pow(10.0, -2.5)));
    ChartTrace trace{Shared::Source(source)};
    FrequencyAxis axis;

    auto item = std::make_unique<SpectrogramItem>(m_window->contentItem());
    item->setSize(QSizeF(400, 300));
    item->setAxis(&axis);
    item->setTrace(&trace);
    m_window->grabWindow();     // the first frame: one row

    const quint64 before = trace.revision();
    for (int i = 0; i < SpectrogramItem::ROWS + 10; ++i) {
        source->update();
    }
    QCoreApplication::processEvents();  // the revisions are counted on this thread
    QCOMPARE(trace.revision() - before, quint64(SpectrogramItem::ROWS + 10));

    const QImage image = m_window->grabWindow();
    const double scale = image.devicePixelRatio();
    const QRgb expected = infernoColor(0.4f);
    for (double y : {2.0, 150.0, 297.0}) {
        for (double x : {4.0, 200.0, 396.0}) {
            const QRgb pixel = image.pixel(static_cast<int>(x * scale), static_cast<int>(y * scale));
            QVERIFY2(std::abs(qRed(pixel) - qRed(expected)) <= 1
                     && std::abs(qGreen(pixel) - qGreen(expected)) <= 1
                     && std::abs(qBlue(pixel) - qBlue(expected)) <= 1,
                     qPrintable(QString("%1 at (%2, %3), not %4").arg(pixel, 8, 16).arg(x).arg(y)
                                .arg(expected, 8, 16)));
        }
    }
}

// Paused, the spectrogram adds no rows, and resuming adds none for the
// updates it missed; a new dB range starts an empty history (rows keep the
// colours they were written with). "Shows the level" means within 1 per
// channel of inferno at 40 %, as above; "empty" means more than 8 away in
// some channel, far outside that filtering error.
void TestChartRender::spectrogramPausesAndRestarts()
{
    const auto source = flatSource(1.f, 1.f, static_cast<float>(std::pow(10.0, -2.5)));
    ChartTrace trace{Shared::Source(source)};
    FrequencyAxis axis;
    auto item = std::make_unique<SpectrogramItem>(m_window->contentItem());
    item->setSize(QSizeF(400, 300));
    item->setAxis(&axis);
    item->setTrace(&trace);
    item->setPaused(true);

    const QRgb expected = infernoColor(0.4f);
    auto distance = [&](const QImage &image, double x, double y) {
        const double scale = image.devicePixelRatio();
        const QRgb pixel = image.pixel(static_cast<int>(x * scale), static_cast<int>(y * scale));
        return std::max({std::abs(qRed(pixel) - qRed(expected)), std::abs(qGreen(pixel) - qGreen(expected)),
                         std::abs(qBlue(pixel) - qBlue(expected))});
    };
    auto updates = [&](int count) {
        for (int i = 0; i < count; ++i) {
            source->update();
        }
        QCoreApplication::processEvents();
    };

    m_window->grabWindow();
    updates(SpectrogramItem::ROWS + 10);
    QImage image = m_window->grabWindow();
    QVERIFY2(distance(image, 200, 2) > 8, "paused: no rows");
    QVERIFY(distance(image, 200, 150) > 8);

    item->setPaused(false);
    image = m_window->grabWindow();
    QVERIFY2(distance(image, 200, 150) > 8, "resumed: the missed updates are not added");
    updates(SpectrogramItem::ROWS + 10);
    image = m_window->grabWindow();
    QVERIFY(distance(image, 200, 2) <= 1);
    QVERIFY(distance(image, 200, 150) <= 1);
    QVERIFY(distance(image, 200, 297) <= 1);

    item->setMinDb(-100);
    image = m_window->grabWindow();
    QVERIFY2(distance(image, 200, 150) > 8, "a new range: an empty history");
}

// The level plot keeps a sample per source update and draws them against
// the seconds before now. At -30 dBFS (110 dB SPL) on a 62..140 dB axis
// 300 px high, the line is at y = 300 * (140 - 110) / 78 = 115.4 px.
// Tolerance as in magnitudeIsDrawnAtItsValue.
void TestChartRender::levelHistoryIsDrawn()
{
    const auto source = flatSource(1.f, 1.f);
    source->setLevel(-30.f);
    ChartTrace trace{Shared::Source(source)};
    trace.setColor(QColor(255, 0, 0));
    trace.setWidth(2);
    ValueAxis time;
    time.setVertical(false);
    time.setLowerLimit(-600);
    time.setUpperLimit(0);
    time.setRange(-1, 0);
    ValueAxis value;
    value.setLowerLimit(20);
    value.setUpperLimit(140);
    value.setRange(62, 140);

    auto plot = std::make_unique<TimePlotItem>(m_window->contentItem());
    plot->setSize(QSizeF(400, 300));
    plot->setType(TimePlotItem::Level);
    plot->setTimeAxis(&time);
    plot->setValueAxis(&value);
    plot->setTraces({&trace});

    // a sample every 25 ms for half a second: the right half of the plot.
    // The first frame records the first sample, and the half second starts
    // once it is drawn, however long the first frame takes (a slow one on
    // GitHub's virtual Macs left the samples short of half a second).
    source->update();
    m_window->grabWindow();
    QElapsedTimer clock;
    clock.start();
    while (clock.elapsed() < 500) {
        source->update();
        QTest::qWait(25);
        m_window->grabWindow();
    }
    const QImage image = m_window->grabWindow();
    const double scale = image.devicePixelRatio();
    const double y = value.toPosition(110, 300) * scale;
    for (double x = 220; x < 392; x += 8) {
        const auto column = redIn(image, x, 128);
        QVERIFY2(column.first >= 0, qPrintable(QString("no trace at x = %1").arg(x)));
        QVERIFY2(column.first + 0.5 >= y - (1 + 1) * scale && column.last + 0.5 <= y + (1 + 1) * scale,
                 qPrintable(QString("rows %1 to %2 at x = %3, for y = %4")
                            .arg(column.first).arg(column.last).arg(x).arg(y)));
    }
}

QTEST_MAIN(TestChartRender)
#include "tst_chartrender.moc"
