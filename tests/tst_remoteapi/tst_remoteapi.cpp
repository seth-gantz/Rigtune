// SPDX-License-Identifier: GPL-3.0-or-later
/**
 *  The remote protocol (engine/remote/, ARCHITECTURE T15) is generated from
 *  Qt properties. The server sends every property of a source or of the
 *  generator, and publishes changes of those not marked
 *  REVISION NO_API_REVISION; the client writes received fields back by
 *  property name. Each value is converted by a switch on the property's
 *  type. A renamed property, or one whose type falls into another case,
 *  changes the protocol without any compiler error.
 *
 *  snapshot() lists every property of each class the protocol reads or
 *  writes, with how the protocol treats it, and compares the list with
 *  remoteapi.txt. To accept a change on purpose, run the test with
 *  APP_UPDATE_REMOTEAPI=1, which rewrites remoteapi.txt, and review the
 *  diff.
 *
 *  This file also builds with Qt 5 (qt5/tst_remoteapi.pro), against the
 *  unported sources of tests-ci, where it uses QMetaProperty::type() and
 *  revision() as the old code did. The committed remoteapi.txt is the same
 *  for both builds.
 *
 *  No tolerances: the comparisons are exact.
 */
#include <QtTest>
#include <QColor>
#include <QFile>
#include <QMetaObject>
#include <QMetaProperty>
#include <QTextStream>

#include "meta/metabase.h"
#include "source/measurement.h"
#include "source/stored.h"
#include "source/union.h"
#include "source/standardline.h"
#include "source/group.h"
#include "source/equalizer.h"
#include "source/filtersource.h"
#include "generator/generator.h"
#include "remote/item.h"
#include "remote/items/measurementitem.h"
#include "remote/items/storeditem.h"
#include "remote/items/groupitem.h"
#include "remote/generatorremote.h"

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#include "remote/apiproperty.h"
#endif

namespace {

// The type id the protocol's switches see.
int protocolTypeId(const QMetaProperty &property)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    return remote::propertyTypeId(property);
#else
    return static_cast<int>(property.type());
#endif
}

// Whether the server publishes changes of the property.
bool published(const QMetaProperty &property)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    return remote::isApiProperty(property);
#else
    return property.revision() != NO_API_REVISION;
#endif
}

// How the protocol's switches convert a value of this type. Int, UInt,
// Long and every user type are all read and written with toInt(), so they
// are one kind here. (Qt 5 reports an enum whose metatype is not
// registered yet as Int and a registered one as UserType; the protocol
// cannot tell them apart.)
QString jsonKind(int typeId)
{
    switch (typeId) {
    case QMetaType::Bool:
        return QStringLiteral("bool");
    case QMetaType::UInt:
    case QMetaType::Int:
    case QMetaType::Long:
    case QMetaType::User:
        return QStringLiteral("int");
    case QMetaType::Float:
        return QStringLiteral("float");
    case QMetaType::Double:
        return QStringLiteral("double");
    case QMetaType::QString:
        return QStringLiteral("string");
    case QMetaType::QColor:
        return QStringLiteral("color");
    default:
        return QStringLiteral("none");
    }
}

struct ProtocolClass {
    const char *name;
    const QMetaObject *metaObject;
};

// Sources the server publishes (whatever the source list holds), the
// generator it can expose, and the client's items and remote generator.
const ProtocolClass kClasses[] = {
    {"Measurement",             &Measurement::staticMetaObject},
    {"Stored",                  &Stored::staticMetaObject},
    {"Union",                   &Union::staticMetaObject},
    {"StandardLine",            &StandardLine::staticMetaObject},
    {"Source::Group",           &Source::Group::staticMetaObject},
    {"Source::Equalizer",       &Source::Equalizer::staticMetaObject},
    {"FilterSource",            &FilterSource::staticMetaObject},
    {"Generator",               &Generator::staticMetaObject},
    {"remote::Item",            &remote::Item::staticMetaObject},
    {"remote::MeasurementItem", &remote::MeasurementItem::staticMetaObject},
    {"remote::StoredItem",      &remote::StoredItem::staticMetaObject},
    {"remote::GroupItem",       &remote::GroupItem::staticMetaObject},
    {"remote::GeneratorRemote", &remote::GeneratorRemote::staticMetaObject},
};

QStringList currentApi()
{
    QStringList lines;
    for (const auto &protocolClass : kClasses) {
        const QMetaObject *metaObject = protocolClass.metaObject;
        for (int i = 0; i < metaObject->propertyCount(); ++i) {
            const QMetaProperty property = metaObject->property(i);
            lines << QStringLiteral("%1.%2 json=%3 published=%4 notify=%5 writable=%6")
                  .arg(QString::fromLatin1(protocolClass.name),
                       QString::fromLatin1(property.name()),
                       jsonKind(protocolTypeId(property)),
                       published(property) ? "yes" : "no",
                       property.hasNotifySignal() ? "yes" : "no",
                       property.isWritable() ? "yes" : "no");
        }
    }
    return lines;
}

QMetaProperty propertyOf(const QMetaObject &metaObject, const char *name)
{
    return metaObject.property(metaObject.indexOfProperty(name));
}

} // namespace

class tst_RemoteApi : public QObject
{
    Q_OBJECT

private slots:
    void snapshot();
    void noApiRevision();
    void enumPropertiesAreInts();
};

void tst_RemoteApi::snapshot()
{
    const QStringList actual = currentApi();
    const QString path = QStringLiteral(REMOTEAPI_SNAPSHOT);

    if (qEnvironmentVariableIsSet("APP_UPDATE_REMOTEAPI")) {
        QFile file(path);
        QVERIFY2(file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text),
                 qPrintable(path));
        QTextStream out(&file);
        out << "# The remote protocol's properties, written by tests/tst_remoteapi.\n"
            << "# Class.property json=<conversion> published=<changes sent> notify writable\n";
        for (const auto &line : actual) {
            out << line << '\n';
        }
        QSKIP("remoteapi.txt rewritten; review the diff");
    }

    QFile file(path);
    QVERIFY2(file.open(QIODevice::ReadOnly | QIODevice::Text), qPrintable(path));
    QStringList expected;
    QTextStream in(&file);
    while (!in.atEnd()) {
        const QString line = in.readLine();
        if (!line.isEmpty() && !line.startsWith('#')) {
            expected << line;
        }
    }

    if (actual != expected) {
        const QString actualPath = QCoreApplication::applicationDirPath()
                                   + QStringLiteral("/remoteapi.actual.txt");
        QFile out(actualPath);
        if (out.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
            QTextStream stream(&out);
            for (const auto &line : actual) {
                stream << line << '\n';
            }
        }
        for (const auto &line : expected) {
            if (!actual.contains(line)) {
                qWarning().noquote() << "missing:" << line;
            }
        }
        for (const auto &line : actual) {
            if (!expected.contains(line)) {
                qWarning().noquote() << "new:    " << line;
            }
        }
        QFAIL(qPrintable(QStringLiteral("the remote API differs from %1; the current list is in %2")
                         .arg(path, actualPath)));
    }
}

// Measurement marks its device and level properties REVISION NO_API_REVISION
// so that the server does not send a change message on every level update.
void tst_RemoteApi::noApiRevision()
{
    const QMetaProperty level = propertyOf(Measurement::staticMetaObject, "level");
    const QMetaProperty gain = propertyOf(Measurement::staticMetaObject, "gain");
    QVERIFY(level.isValid());
    QVERIFY(gain.isValid());

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    // Qt 6 moc stores `REVISION 1` as a QTypeRevision with an unknown major
    // version. The Qt 5 test `revision() != NO_API_REVISION` would therefore
    // publish the level on every update; remote::isApiProperty() does not.
    QCOMPARE(level.revision(), 0xFF01);
    QVERIFY(level.revision() != NO_API_REVISION);
#else
    QCOMPARE(level.revision(), NO_API_REVISION);
#endif
    QCOMPARE(gain.revision(), 0);
    QVERIFY(!published(level));
    QVERIFY(published(gain));
}

// The protocol sends enum properties (Q_ENUM) as integers. Qt 6 reports
// them as user types; the switches' User case calls toInt().
void tst_RemoteApi::enumPropertiesAreInts()
{
    const QMetaProperty mode = propertyOf(Measurement::staticMetaObject, "mode");
    QVERIFY(mode.isValid());
    QVERIFY(mode.isEnumType());
    QCOMPARE(jsonKind(protocolTypeId(mode)), QStringLiteral("int"));
}

QTEST_GUILESS_MAIN(tst_RemoteApi)
#include "tst_remoteapi.moc"
