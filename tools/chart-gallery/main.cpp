// SPDX-License-Identifier: GPL-3.0-or-later
//
// chart-gallery: every plot type with synthetic data, both themes, any
// scale, and the stress page with four live transfer-function measurements
// (PLAN.md §2.2). A development tool, not shipped.
//
//   chart-gallery [--page tf|groupdelay|rta|impulse|step|level|spectrogram|stress|table]
//                 [--theme dark|light] [--scale 1|1.5|2] [--size 1280x800]
//                 [--screenshot file.png [--delay ms]]
//                 [--benchmark [--duration s] [--warm-up s] [--check]]

#include <chrono>
#include <cstdio>

#include <QCommandLineParser>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QSurfaceFormat>
#include <QTimer>
#include <QtQml/qqmlextensionplugin.h>

#include "audio/plugins/simulated.h"
#include "benchmark.h"
#include "gallery.h"

Q_IMPORT_QML_PLUGIN(App_ChartsPlugin)
Q_IMPORT_QML_PLUGIN(App_UiPlugin)
Q_IMPORT_QML_PLUGIN(App_GalleryPlugin)

int main(int argc, char *argv[])
{
    // the interface size is QT_SCALE_FACTOR (DESIGN.md D16), which has to
    // be set before the application exists
    for (int i = 1; i + 1 < argc; ++i) {
        if (qstrcmp(argv[i], "--scale") == 0) {
            qputenv("QT_SCALE_FACTOR", argv[i + 1]);
        }
    }
    // 4x multisampling smooths the trace edges (DESIGN.md §19 D31)
    QSurfaceFormat format = QSurfaceFormat::defaultFormat();
    format.setSamples(4);
    QSurfaceFormat::setDefaultFormat(format);

    QGuiApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("chart-gallery"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Every plot type, and the stress test (PLAN.md §2.2)"));
    parser.addHelpOption();
    QCommandLineOption pageOption("page", "The page to open.", "name", "tf");
    QCommandLineOption themeOption("theme", "dark or light.", "theme", "dark");
    QCommandLineOption scaleOption("scale", "Interface scale (QT_SCALE_FACTOR).", "factor", "1");
    QCommandLineOption sizeOption("size", "Window size in logical pixels.", "WxH", "1280x800");
    QCommandLineOption screenshotOption("screenshot", "Save the window to this file and quit.", "file");
    QCommandLineOption delayOption("delay", "Milliseconds before the screenshot.", "ms", "1500");
    QCommandLineOption benchmarkOption("benchmark", "Run the stress page and print the metrics.");
    QCommandLineOption durationOption("duration", "Benchmark length in seconds.", "s", "60");
    QCommandLineOption warmUpOption("warm-up", "Seconds before the benchmark starts measuring.", "s", "5");
    QCommandLineOption checkOption("check", "Exit with status 2 if the benchmark misses a target.");
    parser.addOptions({pageOption, themeOption, scaleOption, sizeOption, screenshotOption, delayOption,
                       benchmarkOption, durationOption, warmUpOption, checkOption});
    parser.process(app);

    const bool benchmark = parser.isSet(benchmarkOption);
    const QString page = benchmark ? QStringLiteral("stress") : parser.value(pageOption);

    Gallery gallery;
    QQmlApplicationEngine engine;
    engine.setInitialProperties({
        {"controller", QVariant::fromValue<QObject *>(&gallery)},
        {"dark", parser.value(themeOption) != QLatin1String("light")},
        {"page", page},
    });
    engine.loadFromModule("App.Gallery", "Gallery");
    if (engine.rootObjects().isEmpty()) {
        return 1;
    }
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    if (!window) {
        return 1;
    }
    const auto size = parser.value(sizeOption).split('x');
    if (size.size() == 2) {
        window->resize(size[0].toInt(), size[1].toInt());
    }

    if (parser.isSet(screenshotOption)) {
        const QString file = parser.value(screenshotOption);
        QTimer::singleShot(parser.value(delayOption).toInt(), &app, [window, file]() {
            const bool saved = window->grabWindow().save(file);
            std::fprintf(stderr, "%s %s\n", saved ? "saved" : "could not save", qPrintable(file));
            QCoreApplication::exit(saved ? 0 : 1);
        });
    }

    if (benchmark) {
        const bool check = parser.isSet(checkOption);
        Benchmark::Scenario scenario;
        scenario.name = QStringLiteral("chart-gallery stress page: 4 transfer functions, FFT 16384, 48 kHz");
        scenario.start = [&gallery]() {
            gallery.setMeasuring(true);
        };
        scenario.transforms = [&gallery]() {
            return gallery.transforms();
        };
        scenario.stalls = [&gallery]() {
            return gallery.plugin().stalls();
        };
        auto *run = new Benchmark(window, scenario, std::chrono::seconds(parser.value(durationOption).toInt()),
                                  std::chrono::seconds(parser.value(warmUpOption).toInt()), &app);
        QObject::connect(run, &Benchmark::finished, &app, [check](const Benchmark::Result &result) {
            std::printf("%s\n\n%s", qPrintable(result.json()), qPrintable(result.table()));
            std::fflush(stdout);
            QCoreApplication::exit(check && !result.meetsTargets() ? 2 : 0);
        });
        run->start();
    }

    return app.exec();
}
