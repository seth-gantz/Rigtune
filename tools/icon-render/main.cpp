// SPDX-License-Identifier: GPL-3.0-or-later
//
// icon-render <file.svg> <size>:<file.png>...
//
// Draws the SVG into a transparent square of each size and saves it as PNG,
// for packaging/icons/make_icons.py. An offline tool, so QPainter is fine
// here (CLAUDE.md rule 6 is about live charts).

#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QSvgRenderer>

#include <cstdio>

int main(int argc, char *argv[])
{
    QGuiApplication application(argc, argv);
    const auto arguments = application.arguments();
    if (arguments.size() < 3) {
        std::fprintf(stderr, "usage: icon-render <file.svg> <size>:<file.png>...\n");
        return 2;
    }
    QSvgRenderer svg(arguments.at(1));
    if (!svg.isValid()) {
        std::fprintf(stderr, "icon-render: can't read %s\n", qPrintable(arguments.at(1)));
        return 1;
    }
    for (qsizetype i = 2; i < arguments.size(); ++i) {
        const auto colon = arguments.at(i).indexOf(QLatin1Char(':'));
        bool ok = false;
        const int size = arguments.at(i).left(colon).toInt(&ok);
        const auto file = arguments.at(i).mid(colon + 1);
        if (colon < 1 || !ok || size < 1 || size > 4096 || file.isEmpty()) {
            std::fprintf(stderr, "icon-render: expected <size>:<file.png>, got %s\n", qPrintable(arguments.at(i)));
            return 2;
        }
        QImage image(size, size, QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        {
            QPainter painter(&image);
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setRenderHint(QPainter::SmoothPixmapTransform);
            svg.render(&painter, QRectF(0, 0, size, size));
        }
        // straight alpha, as PNG stores it; no gamma or time chunks, so the
        // same input gives the same bytes
        if (!image.convertToFormat(QImage::Format_ARGB32).save(file, "PNG", 0)) {
            std::fprintf(stderr, "icon-render: can't write %s\n", qPrintable(file));
            return 1;
        }
    }
    return 0;
}
