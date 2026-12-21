// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef APP_PRESETSVIEWMODEL_H
#define APP_PRESETSVIEWMODEL_H

#include <optional>

#include <QJsonObject>
#include <QList>
#include <QMetaObject>
#include <QObject>
#include <QStringList>
#include <QUrl>
#include <QUuid>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

namespace audio {
class Client;
}
class DeviceListViewModel;
class GeneratorViewModel;
class LayoutViewModel;
class Measurement;
class PresetStore;
class Settings;
class SplViewModel;
class TracesViewModel;

// The three kinds of preset (DESIGN.md §13, D69): saving, loading,
// checking and managing them. PresetStore keeps the files.
//
// * I/O: the selected live measurement's interface, inputs, delay, gain
//   and reference gain, its calibration file, the interface's sample rate
//   and the test signal's outputs. Loading it is one undo step.
// * Layout: the layout, smoothing and the SPL tiles from the view models,
//   and the plots' settings, heights and axis ranges, which only the plot
//   stack has: QML passes them in and gets them back (viewStateRestored).
//   Loading it is not an undo step: layouts are navigation (D14).
// * Analysis: FFT size, window, averaging, input filter and smoothing, on
//   the selected live measurement (one undo step), or on all of them.
//
// A preset is checked when it is loaded or imported: values the engine
// would load without checking are refused, as in .osm files (OsmFile).
class PresetsViewModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by AppViewModel")

    Q_PROPERTY(QStringList ioNames READ ioNames NOTIFY changed)
    Q_PROPERTY(QStringList layoutNames READ layoutNames NOTIFY changed)       // saved ones
    Q_PROPERTY(QStringList analysisNames READ analysisNames NOTIFY changed)   // "Default" first
    Q_PROPERTY(QString startupPreset READ startupPreset WRITE setStartupPreset NOTIFY changed)
    // The analysis preset the selected live measurement and the smoothing
    // match, empty for none ("Custom"), as the Inspector's row shows it.
    // Of presets with the same values, the one last saved or loaded.
    Q_PROPERTY(QString currentAnalysis READ currentAnalysis NOTIFY currentAnalysisChanged)
    Q_PROPERTY(bool hasMeasurement READ hasMeasurement NOTIFY currentAnalysisChanged)

public:
    enum Kind { Io, Layout, Analysis };
    Q_ENUM(Kind)

    PresetsViewModel(PresetStore &store, Settings &settings, audio::Client &audio, TracesViewModel &traces,
                     LayoutViewModel &layout, SplViewModel &spl, GeneratorViewModel &generator,
                     DeviceListViewModel &inputs, QObject *parent = nullptr);
    ~PresetsViewModel() override;

    QStringList ioNames() const;
    QStringList layoutNames() const;
    QStringList analysisNames() const;
    QString startupPreset() const;
    void setStartupPreset(const QString &name);   // empty: none
    QString currentAnalysis() const;
    bool hasMeasurement() const;

    // --- Manage presets… (§13): saved presets; built-in ones can't change
    Q_INVOKABLE QStringList savedNames(int kind) const;
    Q_INVOKABLE bool isBuiltIn(int kind, const QString &name) const;
    Q_INVOKABLE bool exists(int kind, const QString &name) const;
    // Why `name` can't name a saved preset, or empty. A taken name is
    // refused only when renaming `renaming` to it; saving replaces.
    Q_INVOKABLE QString nameProblem(int kind, const QString &name, const QString &renaming = {}) const;
    // `base`, or "base (2)"... free among saved and built-in names
    Q_INVOKABLE QString uniqueName(int kind, const QString &base) const;
    // A new preset's name: the interface's for I/O (as Setup ⑤), the
    // layout's, or "Analysis"; made unique.
    Q_INVOKABLE QString suggestedName(int kind) const;
    Q_INVOKABLE bool rename(int kind, const QString &from, const QString &to);
    Q_INVOKABLE QString duplicate(int kind, const QString &name);   // the copy's name, or empty
    Q_INVOKABLE bool remove(int kind, const QString &name);
    // A preset file of any kind, saved under a free name; false, with
    // message(), if it isn't one or its values can't be loaded.
    Q_INVOKABLE bool importFile(const QUrl &file);
    Q_INVOKABLE bool exportFile(int kind, const QString &name, const QUrl &file);

    // --- I/O
    // From the selected live measurement (or the first) and the test signal.
    Q_INVOKABLE bool saveIo(const QString &name);
    // On the selected live measurement, or a new one: one undo step, "Load
    // I/O preset 'X'". A missing interface: everything else is loaded, the
    // measurement keeps its interface and interfaceMissing() is emitted.
    // False if the preset is missing or damaged.
    Q_INVOKABLE bool loadIo(const QString &name);

    // --- layout
    // `view`: the plot stack's own state, as PlotStack.viewState() gives it
    Q_INVOKABLE bool saveLayout(const QString &name, const QVariantMap &view);
    Q_INVOKABLE bool loadLayout(const QString &name);

    // --- analysis
    Q_INVOKABLE bool saveAnalysis(const QString &name);
    Q_INVOKABLE bool loadAnalysis(const QString &name);
    // The selected measurement's analysis settings on every other live
    // measurement: one undo step.
    Q_INVOKABLE void applyAnalysisToAll();

    // A preset's values, built-in ones too; empty if missing or damaged.
    QJsonObject preset(int kind, const QString &name) const;
    // Why a preset of `kind` can't be loaded, for the log; empty if it can.
    QString check(int kind, const QJsonObject &preset) const;
    static QJsonObject analysisOf(const Measurement &measurement, int smoothing);
    static QJsonObject defaultAnalysis();   // OSM's defaults: Meta::Measurement, 1/12 octave
    // A preset's gain or reference gain, if it has a usable one.
    static std::optional<float> levelOf(const QJsonObject &preset, const char *key);
    static QString kindKey(int kind);       // PresetStore's folder

    // An I/O preset's channels: more than any interface offers.
    static constexpr int MAX_CHANNELS = 1024;
    // The Inspector's gain fields (DecibelBox) go to ±999.9 dB.
    static constexpr double MAX_LEVEL = 1000;
    // The Inspector's "Average of last N" goes to 128.
    static constexpr int MAX_FIFO = 128;

signals:
    void changed();
    void currentAnalysisChanged();
    void interfaceMissing(QString name);
    // A layout preset was loaded: PlotStack puts its plots back.
    void viewStateRestored(QVariantMap view);
    void imported(int kind, QString name);
    void message(QString text);   // for a banner

private:
    int liveRow() const;          // the selected live measurement, or the first; -1
    int selectedLiveRow() const;  // the selected one only
    void followSelection();
    void applyAnalysis(Measurement &measurement, const QJsonObject &preset);
    // preset(), saying in message() when it is there but damaged (§13)
    QJsonObject loadable(int kind, const QString &name);
    static bool sameAnalysis(const QJsonObject &a, const QJsonObject &b);

    PresetStore &m_store;
    Settings &m_settings;
    audio::Client &m_audio;
    TracesViewModel &m_traces;
    LayoutViewModel &m_layout;
    SplViewModel &m_spl;
    GeneratorViewModel &m_generator;
    DeviceListViewModel &m_inputs;

    QUuid m_followed;
    QString m_lastAnalysis;   // saved or loaded last
    QList<QMetaObject::Connection> m_connections;
};

#endif // APP_PRESETSVIEWMODEL_H
