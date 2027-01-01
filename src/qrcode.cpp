// SPDX-License-Identifier: GPL-3.0-only
#include "qrcode.h"

#include <QPainter>

#include "3rdparty/qrcodegen/qrcodegen.hpp"

namespace {
const int Margin = 4; // squares, as the standard asks for
}

QrCode::QrCode(QQuickItem *parent) : QQuickPaintedItem(parent)
{
    setAntialiasing(false);
}

void QrCode::setText(const QString &text)
{
    if (text == m_text)
        return;
    m_text = text;
    m_code = draw(text);
    emit textChanged();
    update();
}

QImage QrCode::draw(const QString &text)
{
    if (text.isEmpty())
        return QImage();
    try {
        using qrcodegen::QrCode;
        const QrCode code = QrCode::encodeText(text.toUtf8().constData(), QrCode::Ecc::MEDIUM);
        const int size = code.getSize();
        QImage image(size + 2 * Margin, size + 2 * Margin, QImage::Format_RGB32);
        image.fill(Qt::white);
        for (int y = 0; y < size; ++y) {
            for (int x = 0; x < size; ++x) {
                if (code.getModule(x, y))
                    image.setPixel(x + Margin, y + Margin, qRgb(0, 0, 0));
            }
        }
        return image;
    } catch (const qrcodegen::data_too_long &) {
        return QImage();
    }
}

void QrCode::paint(QPainter *painter)
{
    if (m_code.isNull())
        return;
    // Whole pixels for each square: then all of them have the same size and sharp edges.
    const int scale = qMax(1, int(qMin(width(), height())) / m_code.width());
    const int side = scale * m_code.width();
    painter->fillRect(boundingRect(), Qt::white);
    painter->drawImage(QRect((int(width()) - side) / 2, (int(height()) - side) / 2, side, side), m_code);
}
