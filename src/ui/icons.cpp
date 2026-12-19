#include "ui/icons.h"

#include <QFont>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPixmap>
#include <QPointF>
#include <QPolygonF>
#include <QRect>
#include <QRectF>
#include <stdexcept>

QIcon makeOfficeIcon(const QString &name) {
    const QColor blue(0x2b, 0x57, 0x9a);
    const QColor dark(0x32, 0x31, 0x30);
    const QColor gray(0x5f, 0x63, 0x68);

    QPixmap pm(18, 18);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);

    QPen linePen(gray, 1.4);
    linePen.setCapStyle(Qt::RoundCap);

    if (name == "align_left") {
        p.setPen(QPen(dark, 1.5));
        p.drawLine(2, 3, 16, 3);
        p.drawLine(2, 6, 12, 6);
        p.drawLine(2, 9, 16, 9);
        p.drawLine(2, 12, 10, 12);
        p.drawLine(2, 15, 14, 15);
    } else if (name == "align_center") {
        p.setPen(QPen(dark, 1.5));
        p.drawLine(2, 3, 16, 3);
        p.drawLine(4, 6, 14, 6);
        p.drawLine(2, 9, 16, 9);
        p.drawLine(5, 12, 13, 12);
        p.drawLine(3, 15, 15, 15);
    } else if (name == "align_right") {
        p.setPen(QPen(dark, 1.5));
        p.drawLine(2, 3, 16, 3);
        p.drawLine(6, 6, 16, 6);
        p.drawLine(2, 9, 16, 9);
        p.drawLine(8, 12, 16, 12);
        p.drawLine(4, 15, 16, 15);
    } else if (name == "align_justify") {
        p.setPen(QPen(dark, 1.5));
        for (int y : {3, 6, 9, 12, 15})
            p.drawLine(2, y, 16, y);
    } else if (name == "bold") {
        QFont f("Segoe UI", 11);
        f.setBold(true);
        p.setFont(f);
        p.setPen(dark);
        p.drawText(QRect(0, 0, 18, 18), Qt::AlignCenter, "B");
    } else if (name == "italic") {
        QFont f("Segoe UI", 11);
        f.setItalic(true);
        p.setFont(f);
        p.setPen(dark);
        p.drawText(QRect(0, 0, 18, 18), Qt::AlignCenter, "I");
    } else if (name == "underline") {
        QFont f("Segoe UI", 10);
        p.setFont(f);
        p.setPen(dark);
        p.drawText(QRect(0, -1, 18, 16), Qt::AlignCenter, "U");
        QPen pen(dark, 1.4);
        pen.setCapStyle(Qt::RoundCap);
        p.setPen(pen);
        p.drawLine(4, 15, 14, 15);
    } else if (name == "strike") {
        QFont f("Segoe UI", 10);
        p.setFont(f);
        p.setPen(dark);
        p.drawText(QRect(0, -1, 18, 16), Qt::AlignCenter, "S");
        QPen pen(dark, 1.4);
        pen.setCapStyle(Qt::RoundCap);
        p.setPen(pen);
        p.drawLine(2, 9, 16, 9);
    } else if (name == "sup") {
        QFont f("Segoe UI", 9);
        p.setFont(f);
        p.setPen(dark);
        p.drawText(QRect(0, 3, 11, 15), Qt::AlignCenter, "x");
        QFont f2("Segoe UI", 7);
        f2.setBold(true);
        p.setFont(f2);
        p.setPen(blue);
        p.drawText(QRect(10, 0, 8, 9), Qt::AlignCenter, "2");
    } else if (name == "sub") {
        QFont f("Segoe UI", 9);
        p.setFont(f);
        p.setPen(dark);
        p.drawText(QRect(0, 0, 11, 14), Qt::AlignCenter, "x");
        QFont f2("Segoe UI", 7);
        f2.setBold(true);
        p.setFont(f2);
        p.setPen(blue);
        p.drawText(QRect(10, 9, 8, 9), Qt::AlignCenter, "2");
    } else if (name == "font_color") {
        QFont f("Segoe UI", 10);
        f.setBold(true);
        p.setFont(f);
        p.setPen(dark);
        p.drawText(QRect(0, -1, 18, 14), Qt::AlignCenter, "A");
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0xc7, 0x25, 0x4e));
        p.drawRect(3, 14, 12, 3);
    } else if (name == "highlight") {
        p.save();
        p.translate(9, 8);
        p.rotate(45);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0xff, 0xd2, 0x00));
        p.drawRect(-2, -8, 4, 10);
        p.setBrush(dark);
        p.drawRect(-2, 2, 4, 3);
        p.restore();
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0xff, 0xd2, 0x00));
        p.drawRect(2, 15, 14, 2);
    } else if (name == "clear_fmt") {
        QFont f("Segoe UI", 10);
        f.setBold(true);
        p.setFont(f);
        p.setPen(dark);
        p.drawText(QRect(0, -2, 18, 14), Qt::AlignCenter, "A");
        p.save();
        p.translate(11, 11);
        p.rotate(-30);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0xe7, 0x48, 0x56));
        p.drawRect(-4, -2, 8, 4);
        p.setBrush(QColor(0xf4, 0xf4, 0xf4));
        p.drawRect(-4, 2, 8, 2);
        p.restore();
    } else if (name == "indent_inc") {
        QPen pen(blue, 1.6);
        pen.setCapStyle(Qt::RoundCap);
        pen.setJoinStyle(Qt::RoundJoin);
        p.setPen(pen);
        p.drawLine(2, 5, 9, 5);
        p.drawLine(9, 5, 5.5, 1.5);
        p.drawLine(9, 5, 5.5, 8.5);
        p.setPen(linePen);
        p.drawLine(2, 11, 16, 11);
        p.drawLine(6, 15, 16, 15);
    } else if (name == "indent_dec") {
        QPen pen(blue, 1.6);
        pen.setCapStyle(Qt::RoundCap);
        pen.setJoinStyle(Qt::RoundJoin);
        p.setPen(pen);
        p.drawLine(9, 5, 2, 5);
        p.drawLine(2, 5, 5.5, 1.5);
        p.drawLine(2, 5, 5.5, 8.5);
        p.setPen(linePen);
        p.drawLine(2, 11, 16, 11);
        p.drawLine(6, 15, 16, 15);
    } else if (name == "list_bullet") {
        p.setPen(Qt::NoPen);
        p.setBrush(blue);
        for (double y : {4.0, 9.0, 14.0})
            p.drawEllipse(QRectF(2, y - 1.75, 3.5, 3.5));
        p.setBrush(Qt::NoBrush);
        p.setPen(linePen);
        for (double y : {4.0, 9.0, 14.0})
            p.drawLine(QPointF(9, y), QPointF(16, y));
    } else if (name == "list_number") {
        QFont f("Segoe UI", 6);
        f.setBold(true);
        p.setFont(f);
        p.setPen(blue);
        const char *digits[] = {"1", "2", "3"};
        for (int i = 0; i < 3; ++i)
            p.drawText(QRect(0, i * 5, 7, 6), Qt::AlignCenter, digits[i]);
        p.setPen(linePen);
        for (int i = 0; i < 3; ++i) {
            double y = 3 + i * 5;
            p.drawLine(QPointF(9, y), QPointF(16, y));
        }
    } else if (name == "line_numbers") {
        p.setPen(QPen(blue, 1.4));
        p.drawLine(7, 2, 7, 16);
        QFont f("Segoe UI", 5);
        f.setBold(true);
        p.setFont(f);
        p.setPen(blue);
        const char *digits[] = {"1", "2", "3"};
        for (int i = 0; i < 3; ++i)
            p.drawText(QRect(0, 1 + i * 5, 6, 5), Qt::AlignCenter, digits[i]);
        p.setPen(linePen);
        for (int i = 0; i < 3; ++i) {
            double y = 3 + i * 5;
            p.drawLine(QPointF(10, y), QPointF(16, y));
        }
    } else if (name == "table") {
        p.setPen(Qt::NoPen);
        p.setBrush(blue);
        p.drawRect(2, 2, 14, 4);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(dark, 1.2));
        p.drawRect(2, 2, 14, 14);
        p.drawLine(6, 2, 6, 16);
        p.drawLine(11, 2, 11, 16);
        p.drawLine(2, 6, 16, 6);
        p.drawLine(2, 11, 16, 11);
    } else if (name == "hr") {
        QPen grayPen(gray, 1.2, Qt::SolidLine, Qt::RoundCap);
        p.setPen(grayPen);
        p.drawLine(2, 3, 16, 3);
        p.drawLine(2, 6, 16, 6);
        QPen pen(blue, 2.0);
        pen.setCapStyle(Qt::RoundCap);
        p.setPen(pen);
        p.drawLine(2, 9, 16, 9);
        p.setPen(grayPen);
        p.drawLine(2, 12, 16, 12);
        p.drawLine(2, 15, 16, 15);
    } else if (name == "link") {
        p.save();
        p.translate(9, 9);
        p.rotate(-45);
        QPen pen(blue, 1.6);
        pen.setJoinStyle(Qt::RoundJoin);
        p.setPen(pen);
        p.drawRoundedRect(QRectF(-8.5, -2.5, 9.5, 5), 2.5, 2.5);
        p.drawRoundedRect(QRectF(-1, -2.5, 9.5, 5), 2.5, 2.5);
        p.restore();
    } else if (name == "image") {
        p.setPen(QPen(dark, 1.3));
        p.drawRect(2, 3, 14, 12);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0xff, 0xb9, 0x00));
        p.drawEllipse(QRectF(10.5, 5, 3, 3));
        p.setBrush(Qt::NoBrush);
        QPen pen(blue, 1.4);
        pen.setCapStyle(Qt::RoundCap);
        pen.setJoinStyle(Qt::RoundJoin);
        p.setPen(pen);
        p.drawPolyline(QPolygonF({QPointF(3, 13), QPointF(7, 8), QPointF(10, 12),
                                  QPointF(12, 10), QPointF(15, 13)}));
    } else if (name == "emoji") {
        p.setPen(QPen(QColor(0xd1, 0x9c, 0x00), 1.0));
        p.setBrush(QColor(0xff, 0xcf, 0x4d));
        p.drawEllipse(QRectF(1, 1, 15.5, 15.5));
        p.setPen(Qt::NoPen);
        p.setBrush(dark);
        p.drawEllipse(QRectF(5, 6, 2, 3));
        p.drawEllipse(QRectF(11, 6, 2, 3));
        p.setBrush(Qt::NoBrush);
        QPen pen(dark, 1.3);
        pen.setCapStyle(Qt::RoundCap);
        p.setPen(pen);
        p.drawArc(QRect(4, 4, 10, 9), 200 * 16, 140 * 16);
    }
    p.end();
    return QIcon(pm);
}

QIcon makeToolbarIcon(const QString &name) {
    const QColor graphite(0x32, 0x31, 0x30);
    const QColor blue(0x2b, 0x57, 0x9a);
    const QColor green(0x10, 0x7c, 0x41);
    const QColor amber(0xd8, 0x3b, 0x01);
    const QColor white(0xff, 0xff, 0xff);

    auto pen = [](const QColor &color, double w = 1.6) {
        QPen qpen(color);
        qpen.setWidthF(w);
        qpen.setCapStyle(Qt::RoundCap);
        qpen.setJoinStyle(Qt::RoundJoin);
        return qpen;
    };

    QPixmap pix(18, 18);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);

    auto sheet = [&](double x, double y, double w, double h,
                     const QColor &fill, const QColor &outline) {
        const double fold = 3.5;
        QPainterPath path;
        path.moveTo(x, y);
        path.lineTo(x + w - fold, y);
        path.lineTo(x + w, y + fold);
        path.lineTo(x + w, y + h);
        path.lineTo(x, y + h);
        path.closeSubpath();
        p.fillPath(path, fill);
        p.strokePath(path, pen(outline, 1.4));
        QPainterPath corner;
        corner.moveTo(x + w - fold, y);
        corner.lineTo(x + w - fold, y + fold);
        corner.lineTo(x + w, y + fold);
        p.strokePath(corner, pen(outline, 1.4));
    };

    auto plus = [&](double cx, double cy, double r, const QColor &color, double w = 2.2) {
        p.setPen(pen(color, w));
        p.drawLine(QPointF(cx - r, cy), QPointF(cx + r, cy));
        p.drawLine(QPointF(cx, cy - r), QPointF(cx, cy + r));
    };

    auto chevron = [&](double cx, double cy, bool down, const QColor &color) {
        const double d = down ? 2.2 : -2.2;
        QPainterPath path;
        path.moveTo(cx - 4.2, cy - d);
        path.lineTo(cx, cy + d);
        path.lineTo(cx + 4.2, cy - d);
        p.strokePath(path, pen(color, 1.9));
    };

    if (name == "new_tab") {
        QPainterPath folder;
        folder.moveTo(2, 4);
        folder.lineTo(6.5, 4);
        folder.lineTo(8, 6);
        folder.lineTo(16, 6);
        folder.lineTo(16, 14.5);
        folder.lineTo(2, 14.5);
        folder.closeSubpath();
        p.fillPath(folder, graphite);
        p.setPen(Qt::NoPen);
        p.setBrush(white);
        p.drawEllipse(QPointF(13, 12), 3.6, 3.6);
        plus(13, 12, 2.4, blue, 1.8);
    } else if (name == "new_note") {
        sheet(3.5, 1.5, 11, 15, white, graphite);
        plus(9, 9.5, 3, blue);
    } else if (name == "new_subnote") {
        sheet(6.5, 1.5, 9.5, 11.5, QColor(50, 49, 48, 40), graphite);
        sheet(2, 5, 10, 11.5, white, graphite);
        plus(7, 11, 2.4, green, 2.0);
    } else if (name == "rename") {
        p.save();
        p.translate(12.5, 4.5);
        p.rotate(45);
        p.setPen(pen(graphite, 3.0));
        p.drawLine(QPointF(0, -3.5), QPointF(0, 4.5));
        QPainterPath tip;
        tip.moveTo(-1.5, 4.5);
        tip.lineTo(0, 7.8);
        tip.lineTo(1.5, 4.5);
        tip.closeSubpath();
        p.fillPath(tip, graphite);
        p.restore();
        p.setPen(pen(blue, 1.7));
        p.drawLine(QPointF(2.5, 15.5), QPointF(11, 15.5));
    } else if (name == "delete") {
        p.setPen(pen(graphite, 1.6));
        p.drawLine(QPointF(3, 4.5), QPointF(15, 4.5));
        p.drawLine(QPointF(7, 4.5), QPointF(7, 2.6));
        p.drawLine(QPointF(7, 2.6), QPointF(11, 2.6));
        p.drawLine(QPointF(11, 2.6), QPointF(11, 4.5));
        QPainterPath body;
        body.moveTo(4.5, 6.5);
        body.lineTo(13.5, 6.5);
        body.lineTo(12.6, 16);
        body.lineTo(5.4, 16);
        body.closeSubpath();
        p.strokePath(body, pen(graphite, 1.5));
        p.setPen(pen(graphite, 1.2));
        for (double x : {7.0, 9.0, 11.0})
            p.drawLine(QPointF(x, 8.5), QPointF(x, 14));
    } else if (name == "expand_all") {
        chevron(9, 5.5, true, graphite);
        chevron(9, 12, true, blue);
    } else if (name == "collapse_all") {
        chevron(9, 6, false, blue);
        chevron(9, 12.5, false, graphite);
    } else if (name == "encrypt" || name == "decrypt") {
        const bool closed = name == "encrypt";
        QPainterPath shackle;
        shackle.moveTo(5.5, 8.5);
        shackle.lineTo(5.5, 4.5);
        shackle.lineTo(12.5, 4.5);
        shackle.lineTo(12.5, closed ? 8.5 : 6.6);
        p.strokePath(shackle, pen(graphite, 1.8));
        p.setPen(Qt::NoPen);
        p.setBrush(closed ? amber : blue);
        p.drawRoundedRect(QRectF(3.5, 8, 11, 7.5), 1.5, 1.5);
        p.setBrush(white);
        p.drawEllipse(QPointF(9, 11), 1.2, 1.2);
        p.setPen(pen(white, 1.4));
        p.drawLine(QPointF(9, 11.8), QPointF(9, 13.6));
    } else if (name == "outline") {
        sheet(2.5, 1.5, 13, 15, white, graphite);
        QColor strip(graphite);
        strip.setAlpha(50);
        p.setPen(Qt::NoPen);
        p.setBrush(strip);
        p.drawRect(QRectF(3.2, 2.2, 3.6, 13.6));
        p.setPen(pen(graphite, 1.4));
        for (double y : {5.0, 9.0, 13.0})
            p.drawLine(QPointF(8.2, y), QPointF(14, y));
    } else if (name == "print") {
        p.setPen(pen(graphite, 1.3));
        p.setBrush(white);
        p.drawRect(QRectF(5, 1.5, 8, 4.5));
        p.setPen(Qt::NoPen);
        p.setBrush(graphite);
        p.drawRoundedRect(QRectF(2.5, 5.5, 13, 6), 1.2, 1.2);
        p.setBrush(white);
        p.setPen(pen(graphite, 1.3));
        p.drawRect(QRectF(5, 10, 8, 6));
        p.setPen(Qt::NoPen);
        p.setBrush(blue);
        p.drawEllipse(QPointF(13.2, 7.6), 0.9, 0.9);
    } else if (name == "backup") {
        p.setBrush(Qt::NoBrush);
        p.setPen(pen(graphite, 1.5));
        p.drawRoundedRect(QRectF(2.5, 2.5, 13, 13), 1.5, 1.5);
        p.setPen(pen(blue, 1.9));
        p.drawLine(QPointF(9, 5.5), QPointF(9, 10.5));
        QPainterPath head;
        head.moveTo(6.4, 9);
        head.lineTo(9, 12.4);
        head.lineTo(11.6, 9);
        head.closeSubpath();
        p.fillPath(head, blue);
    } else if (name == "export") {
        QPainterPath tray;
        tray.moveTo(3, 10.5);
        tray.lineTo(3, 15);
        tray.lineTo(15, 15);
        tray.lineTo(15, 10.5);
        p.strokePath(tray, pen(graphite, 1.5));
        p.setPen(pen(blue, 1.9));
        p.drawLine(QPointF(9, 11.5), QPointF(9, 3));
        QPainterPath head;
        head.moveTo(6, 5.6);
        head.lineTo(9, 2);
        head.lineTo(12, 5.6);
        head.closeSubpath();
        p.fillPath(head, blue);
    } else if (name == "import") {
        QPainterPath tray;
        tray.moveTo(3.5, 8);
        tray.lineTo(3.5, 15.5);
        tray.lineTo(14.5, 15.5);
        tray.lineTo(14.5, 8);
        p.strokePath(tray, pen(graphite, 1.5));
        p.setPen(pen(blue, 1.9));
        p.drawLine(QPointF(9, 1.5), QPointF(9, 9));
        QPainterPath head;
        head.moveTo(6, 6.6);
        head.lineTo(9, 10.2);
        head.lineTo(12, 6.6);
        head.closeSubpath();
        p.fillPath(head, blue);
    } else if (name == "undo") {
        QPainterPath path;
        path.moveTo(14, 11);
        path.lineTo(13.2, 7.2);
        path.lineTo(11, 4.9);
        path.lineTo(8, 4.1);
        path.lineTo(5, 4.9);
        path.lineTo(3.2, 6.8);
        p.strokePath(path, pen(graphite, 1.8));
        QPainterPath head;
        head.moveTo(1, 6.0);
        head.lineTo(5.6, 6.0);
        head.lineTo(3.3, 10.0);
        head.closeSubpath();
        p.fillPath(head, graphite);
    } else if (name == "redo") {
        QPainterPath path;
        path.moveTo(4, 11);
        path.lineTo(4.8, 7.2);
        path.lineTo(7, 4.9);
        path.lineTo(10, 4.1);
        path.lineTo(13, 4.9);
        path.lineTo(14.8, 6.8);
        p.strokePath(path, pen(graphite, 1.8));
        QPainterPath head;
        head.moveTo(12.4, 6.0);
        head.lineTo(17, 6.0);
        head.lineTo(14.7, 10.0);
        head.closeSubpath();
        p.fillPath(head, graphite);
    } else if (name == "search") {
        p.setBrush(Qt::NoBrush);
        p.setPen(pen(graphite, 1.8));
        p.drawEllipse(QPointF(7.5, 7.5), 4.2, 4.2);
        p.setPen(pen(graphite, 2.0));
        p.drawLine(QPointF(10.6, 10.6), QPointF(15, 15));
    } else {
        p.end();
        throw std::invalid_argument("Неизвестная иконка тулбара: " + name.toStdString());
    }

    p.end();
    return QIcon(pix);
}