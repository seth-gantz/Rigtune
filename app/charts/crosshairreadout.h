// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef CHARTS_CROSSHAIRREADOUT_H
#define CHARTS_CROSSHAIRREADOUT_H

#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include "frequencyplotitem.h"

namespace Charts {

// The crosshair's readout box (DESIGN.md §5.5): at `frequency`, one row per
// visible trace with its value in each of `types`, read as the values
// table reads them (ValuesTableModel::valueAt, D39). The bands are read at
// most every 200 ms while `active`; moving the crosshair only interpolates.
class CrosshairReadout : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QList<Charts::ChartTrace *> traces READ traces WRITE setTraces NOTIFY settingsChanged)
    // FrequencyPlot.Type values, in the order the plots are stacked
    Q_PROPERTY(QList<int> types READ types WRITE setTypes NOTIFY settingsChanged)
    Q_PROPERTY(int pointsPerOctave READ pointsPerOctave WRITE setPointsPerOctave NOTIFY settingsChanged)
    Q_PROPERTY(bool rtaSpl READ rtaSpl WRITE setRtaSpl NOTIFY settingsChanged)
    Q_PROPERTY(qreal frequency READ frequency WRITE setFrequency NOTIFY frequencyChanged)
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY settingsChanged)
    // metres, or feet when true (Preferences)
    Q_PROPERTY(bool feet READ feet WRITE setFeet NOTIFY settingsChanged)
    // "1.25 kHz", "0.80 ms", "27.4 cm"
    Q_PROPERTY(QString frequencyText READ frequencyText NOTIFY rowsChanged)
    Q_PROPERTY(QString periodText READ periodText NOTIFY rowsChanged)
    Q_PROPERTY(QString wavelengthText READ wavelengthText NOTIFY rowsChanged)
    // [{name, color, values: [text per type]}]
    Q_PROPERTY(QVariantList rows READ rows NOTIFY rowsChanged)

public:
    // the speed of sound the wavelength uses (§5.5)
    static constexpr double SPEED_OF_SOUND = 343.0;

    explicit CrosshairReadout(QObject *parent = nullptr);

    QList<ChartTrace *> traces() const;
    void setTraces(const QList<ChartTrace *> &traces);
    QList<int> types() const
    {
        return m_types;
    }
    void setTypes(const QList<int> &types);
    int pointsPerOctave() const
    {
        return m_pointsPerOctave;
    }
    void setPointsPerOctave(int value);
    bool rtaSpl() const
    {
        return m_rtaSpl;
    }
    void setRtaSpl(bool value);
    qreal frequency() const
    {
        return m_frequency;
    }
    void setFrequency(qreal frequency);
    bool active() const
    {
        return m_timer.isActive();
    }
    void setActive(bool active);
    bool feet() const
    {
        return m_feet;
    }
    void setFeet(bool feet);

    QString frequencyText() const;
    QString periodText() const;
    QString wavelengthText() const;
    QVariantList rows() const;

    // the value of trace `trace` in `types[typeIndex]`, in display units
    // (NaN outside the data), as of the last refresh()
    Q_INVOKABLE float value(int trace, int typeIndex) const;

    static QString wavelength(double frequency, bool feet);
    static QString period(double frequency);

    Q_INVOKABLE void refresh();

signals:
    void settingsChanged();
    void frequencyChanged();
    void rowsChanged();

private:
    FrequencyPlotItem::Settings settingsFor(int type) const;

    QList<QPointer<ChartTrace>> m_traces;
    QList<int> m_types;
    int m_pointsPerOctave = 12;
    bool m_rtaSpl = false;
    bool m_feet = false;
    qreal m_frequency = 1000;
    QTimer m_timer;
    // per trace, per type
    std::vector<std::vector<std::vector<Analysis::Band>>> m_bands;
};

} // namespace Charts

#endif // CHARTS_CROSSHAIRREADOUT_H
