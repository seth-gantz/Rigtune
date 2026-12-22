// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef WAVELENGTHVIEWMODEL_H
#define WAVELENGTHVIEWMODEL_H

#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

// The wavelength calculator (DESIGN.md §11, OSM's right-click calculator):
// frequency, period, wavelength and half wavelength, each set from any of
// the others, at 343 m/s (the crosshair readout's speed), in metres or
// feet. One frequency holds the state, so converting back and forth does
// not drift.
class WavelengthViewModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(double frequency READ frequency WRITE setFrequency NOTIFY changed)          // Hz
    Q_PROPERTY(double period READ period WRITE setPeriod NOTIFY changed)                   // ms
    Q_PROPERTY(double wavelength READ wavelength WRITE setWavelength NOTIFY changed)       // m or ft
    Q_PROPERTY(double halfWavelength READ halfWavelength WRITE setHalfWavelength NOTIFY changed)
    Q_PROPERTY(bool feet READ feet WRITE setFeet NOTIFY changed)
    Q_PROPERTY(QString lengthUnit READ lengthUnit NOTIFY changed)

public:
    static constexpr double FOOT = 0.3048;   // metres, exactly

    explicit WavelengthViewModel(QObject *parent = nullptr);

    double frequency() const
    {
        return m_frequency;
    }
    double period() const;
    double wavelength() const;
    double halfWavelength() const;
    bool feet() const
    {
        return m_feet;
    }
    QString lengthUnit() const;

    // Each ignores a value that is not a positive, finite number.
    void setFrequency(double hertz);
    void setPeriod(double milliseconds);
    void setWavelength(double length);
    void setHalfWavelength(double length);
    void setFeet(bool feet);

    // 4 significant digits, without an exponent from 0.0001 to 99 999
    Q_INVOKABLE static QString number(double value);
    // a typed number, with a point or a comma; NaN if it is not one
    Q_INVOKABLE static double parse(const QString &text);

signals:
    void changed();

private:
    double metres(double length) const;

    double m_frequency = 1000;
    bool m_feet = false;
};

#endif // WAVELENGTHVIEWMODEL_H
