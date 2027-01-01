// SPDX-License-Identifier: GPL-3.0-only
// Draws a QR code, black on white with the margin readers need, also on a dark background.
// Sailfish has a reader for them (Amber.QrFilter) but nothing that draws them.
#ifndef CLOUDY_QRCODE_H
#define CLOUDY_QRCODE_H

#include <QImage>
#include <QQuickPaintedItem>

class QrCode : public QQuickPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(QString text READ text WRITE setText NOTIFY textChanged)
    Q_PROPERTY(bool valid READ valid NOTIFY textChanged) // false: no text, or too long for a code

public:
    explicit QrCode(QQuickItem *parent = nullptr);

    QString text() const { return m_text; }
    void setText(const QString &text);
    bool valid() const { return !m_code.isNull(); }
    void paint(QPainter *painter) override;

    // One pixel for each square of the code, with its margin. Null if there is no code for the text.
    static QImage draw(const QString &text);

signals:
    void textChanged();

private:
    QString m_text;
    QImage m_code;
};

#endif
