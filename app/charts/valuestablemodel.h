// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef CHARTS_VALUESTABLEMODEL_H
#define CHARTS_VALUESTABLEMODEL_H

#include <QAbstractTableModel>
#include <QPointer>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

#include "frequencyplotitem.h"

namespace Charts {

// "Show values table" (DESIGN.md §5.2, §17.4): a plot's values at the
// 1/3-octave centres from 20 Hz to 20 kHz, one column per visible trace,
// so that values can be read without telling colours apart. Values are
// those the plot draws through: the plot's band values, interpolated in log
// frequency to each centre. Refreshed once a second while `active`.
class ValuesTableModel : public QAbstractTableModel
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QList<Charts::ChartTrace *> traces READ traces WRITE setTraces NOTIFY settingsChanged)
    Q_PROPERTY(Charts::FrequencyPlotItem::Type type READ type WRITE setType NOTIFY settingsChanged)
    Q_PROPERTY(int pointsPerOctave READ pointsPerOctave WRITE setPointsPerOctave NOTIFY settingsChanged)
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY settingsChanged)

public:
    explicit ValuesTableModel(QObject *parent = nullptr);

    // 20, 25, 31.5 ... 20000 Hz (IEC 61260 nominal centres)
    static const QList<qreal> &frequencies();

    QList<ChartTrace *> traces() const;
    void setTraces(const QList<ChartTrace *> &traces);
    FrequencyPlotItem::Type type() const
    {
        return m_settings.type;
    }
    void setType(FrequencyPlotItem::Type type);
    int pointsPerOctave() const
    {
        return m_settings.pointsPerOctave;
    }
    void setPointsPerOctave(int value);
    bool active() const
    {
        return m_timer.isActive();
    }
    void setActive(bool active);

    // the value of trace `column - 1` at row's frequency, in display units;
    // NaN without data
    float value(int row, int column) const;

    // A trace's value at `frequency` from its bands: linear in log
    // frequency between the two bands around it, phase as a complex value
    // (D39), dB SPL with settings.rtaSpl. NaN outside the bands. Shared
    // with CrosshairReadout.
    static float valueAt(const std::vector<Analysis::Band> &bands, double frequency,
                         const FrequencyPlotItem::Settings &settings);
    // "−3.2 dB", "−34°", "97 %", "1.25 ms"; "–" for NaN
    static QString formatValue(FrequencyPlotItem::Type type, float value);

    int rowCount(const QModelIndex &parent = {}) const override;
    int columnCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

    Q_INVOKABLE void refresh();
    // §17.4: the table as shown, tab-separated, the header row first; and
    // that text to the clipboard
    Q_INVOKABLE QString toText() const;
    Q_INVOKABLE void copy() const;

signals:
    void settingsChanged();

private:
    QList<QPointer<ChartTrace>> m_traces;
    FrequencyPlotItem::Settings m_settings;
    QTimer m_timer;
    std::vector<Analysis::Band> m_bands;
    std::vector<std::vector<float>> m_values;   // per trace, per frequency
};

} // namespace Charts

#endif // CHARTS_VALUESTABLEMODEL_H
