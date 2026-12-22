// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef APP_LAYOUTVIEWMODEL_H
#define APP_LAYOUTVIEWMODEL_H

#include <QJsonObject>
#include <QObject>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

class Settings;

// The plot stack: which plots, in what proportions (DESIGN.md §5.2), and
// the one smoothing setting for all its frequency plots (§5.3).
class LayoutViewModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by AppViewModel")

    Q_PROPERTY(int layout READ layout WRITE setLayout NOTIFY layoutChanged)
    Q_PROPERTY(QStringList layoutNames READ layoutNames CONSTANT)
    Q_PROPERTY(QString layoutName READ layoutName NOTIFY layoutChanged)
    // [{type: PlotType, share: 0-1}], top to bottom
    Q_PROPERTY(QVariantList plots READ plots NOTIFY layoutChanged)
    Q_PROPERTY(QVariantList customPlots READ customPlots WRITE setCustomPlots NOTIFY layoutChanged)
    Q_PROPERTY(QStringList plotTypeNames READ plotTypeNames CONSTANT)
    Q_PROPERTY(int smoothing READ smoothing WRITE setSmoothing NOTIFY smoothingChanged)
    Q_PROPERTY(QStringList smoothingNames READ smoothingNames CONSTANT)
    Q_PROPERTY(int pointsPerOctave READ pointsPerOctave NOTIFY smoothingChanged)
    // The saved layout preset the stack came from (§13), until the layout
    // changes; empty for none.
    Q_PROPERTY(QString presetName READ presetName NOTIFY presetNameChanged)

public:
    enum Layout { TransferFunction, RtaSpl, Impulse, Spectrogram, Custom };
    Q_ENUM(Layout)

    // The plot types of the Custom layout (§5.2), in its list order, and
    // the SPL panel (§7). CompareDifference and CompareDifferencePhase are
    // Compare's own plots (§8, D76), which no layout offers.
    enum PlotType { Magnitude, Phase, Coherence, Rta, GroupDelay, ImpulseResponse, StepResponse, LevelOverTime,
                    SpectrogramPlot, SplPanel, CompareDifference, CompareDifferencePhase };
    Q_ENUM(PlotType)

    static constexpr int MAX_PLOTS = 4;
    static constexpr int DEFAULT_SMOOTHING = 3;   // 1/12 octave, as in OSM

    explicit LayoutViewModel(Settings &settings, QObject *parent = nullptr);

    int layout() const;
    void setLayout(int layout);
    QStringList layoutNames() const;
    QString layoutName() const;

    QVariantList plots() const;
    QList<int> plotTypes() const;
    QVariantList customPlots() const;
    // Any change to the plot list makes the layout Custom (D4). At most
    // MAX_PLOTS; duplicates and unknown types are dropped.
    void setCustomPlots(const QVariantList &types);
    QStringList plotTypeNames() const;

    int smoothing() const;
    void setSmoothing(int index);
    QStringList smoothingNames() const;
    int pointsPerOctave() const;   // 0 for Off: raw bins
    QString presetName() const;
    Q_INVOKABLE void setPresetName(const QString &name);

    // §17.2, what a screen reader reads for the plots: "Magnitude and phase
    // plots, 3 traces, 20 hertz to 20 kilohertz, crosshair at 1.25
    // kilohertz". `plots` as the plot stack has them, {type, share} each;
    // the range only when a frequency plot is shown, the crosshair only
    // when there is one (NaN: none).
    Q_INVOKABLE QString plotSummary(const QVariantList &plots, int traces, double min, double max,
                                    double crosshair, bool pinned) const;

    QJsonObject toJson() const;
    void fromJson(const QJsonObject &object);

signals:
    void layoutChanged();
    void smoothingChanged();
    void presetNameChanged();

private:
    Settings &m_settings;
    int m_layout;
    QList<int> m_custom {Magnitude, Phase};
    int m_smoothing;
    QString m_presetName;
};

#endif // APP_LAYOUTVIEWMODEL_H
