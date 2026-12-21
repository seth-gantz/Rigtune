// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls
import App.Ui

// A dB value with one decimal, typed or stepped by 0.1 dB, written with the
// minus sign (D41). The SpinBox counts tenths of a dB.
SpinBox {
    id: box

    property real decibels: 0
    signal edited(real decibels)

    from: -9999
    to: 9999
    editable: true
    value: Math.round(decibels * 10)
    onValueModified: box.edited(value / 10)

    textFromValue: (tenths) => (tenths < 0 ? "\u2212" : "") + (Math.abs(tenths) / 10).toFixed(1) + " dB"
    valueFromText: (text) => Math.round(parseFloat(text.replace("\u2212", "-").replace(",", ".")) * 10)
    validator: RegularExpressionValidator {
        regularExpression: /[-−]?\d{0,4}([.,]\d)?( ?dB)?/
    }
}
