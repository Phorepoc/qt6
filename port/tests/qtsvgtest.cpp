// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only
//
// qtsvgtest.cpp -- pictures: SVG with QtSvg (renderer, image format plug-in, icon engine plug-in), and JPEG, ICO, GIF through their
// image format plug-ins, which QtGui finds and loads at run time
#include <QtWidgets>
#include <QtSvg>
#include <phq_native.h>

using namespace Qt::StringLiterals;

static void trace(QtMsgType, const QMessageLogContext &, const QString &text)
{
    const QByteArray b = "[qtsvg] " + text.toUtf8();
    phq_debug_print(b.constData(), int(b.size()));
}

static const char Picture[] = R"SVG(<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" viewBox="0 0 240 240">
<defs>
 <linearGradient id="sky" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#1b4d89"/><stop offset="1" stop-color="#9fd3f5"/></linearGradient>
 <radialGradient id="sun"><stop offset="0" stop-color="#fff6c2"/><stop offset="0.6" stop-color="#ffc83d"/><stop offset="1" stop-color="#ffc83d" stop-opacity="0"/></radialGradient>
 <path id="gull" d="M0 0 q8 -10 16 0 q8 -10 16 0" fill="none" stroke="#fff" stroke-width="2.5" stroke-linecap="round"/>
</defs>
<rect width="240" height="240" rx="28" fill="url(#sky)"/>
<circle cx="178" cy="66" r="44" fill="url(#sun)"/>
<use xlink:href="#gull" x="40" y="60"/><use xlink:href="#gull" transform="translate(84 40) scale(.7) rotate(-8)"/>
<path d="M0 178 C40 160 70 196 120 178 S200 160 240 178 V212 a28 28 0 0 1 -28 28 H28 a28 28 0 0 1 -28 -28 Z" fill="#0f5e8c"/>
<g transform="translate(52 96)"><path d="M58 0 V72 H4 Z" fill="#fff"/><path d="M64 14 V72 H112 C104 44 88 24 64 14 Z" fill="#e4572e"/>
<path d="M-6 80 H122 L104 102 H14 Z" fill="#6b3f1d" stroke="#3d2410" stroke-width="2" stroke-linejoin="round"/></g>
<text x="120" y="226" font-size="20" text-anchor="middle" fill="#fff">SVG in Qt 6</text>
</svg>)SVG";

// GIF, 2 bits a pixel: a clear code before each two pixels keeps the codes at 3 bits, so no dictionary is needed
static QByteArray gif(int w, int h)
{
    QByteArray f("GIF89a"), codes;
    const char size[] = { char(w), 0, char(h), 0 };
    f.append(size, 4).append("\x91\x00\x00", 3).append("\x1e\x88\xe5\xff\xc1\x07\x43\xa0\x47\xe5\x39\x35", 12);
    f.append("\x2c\x00\x00\x00\x00", 5).append(size, 4).append('\0').append('\x02');
    quint32 bits = 0;
    int n = 0;
    auto put = [&](int code) { bits |= quint32(code) << n; for (n += 3; n >= 8; n -= 8, bits >>= 8) codes += char(bits); };
    for (int i = 0; i < w * h; ++i) {
        if (i % 2 == 0)
            put(4);
        put((i % w) * 2 / w + (i / w) * 2 / h * 2);
    }
    put(5);
    codes += char(bits);
    for (qsizetype i = 0; i < codes.size(); i += 255) {
        const QByteArray part = codes.mid(i, 255);
        f.append(char(part.size())).append(part);
    }
    return f.append("\0;", 2);
}

class Window : public QWidget
{
public:
    Window() : svg(QByteArray(Picture))
    {
        qInfo("formats: %s", QImageReader::supportedImageFormats().join(' ').constData());
        qInfo("SVG: valid %d, %d x %d", svg.isValid(), svg.defaultSize().width(), svg.defaultSize().height());
        QImage drawn(64, 64, QImage::Format_RGB32);
        QPainter p(&drawn);
        QConicalGradient g(32, 32, 20);
        g.setColorAt(0, Qt::red);
        g.setColorAt(0.33, Qt::green);
        g.setColorAt(0.66, Qt::blue);
        g.setColorAt(1, Qt::red);
        p.fillRect(drawn.rect(), g);
        p.end();
        for (const char *format : { "jpg", "ico" }) {
            QBuffer b;
            b.open(QIODevice::WriteOnly);
            const bool ok = drawn.save(&b, format, 95);
            add(format, b.data(), ok);
        }
        add("gif", gif(64, 64), true);
        add("svg", Picture, true);
        QFile f("C:/Data/qtsvgtest.svg"_L1);
        if (f.open(QIODevice::WriteOnly))
            f.write(Picture);
        f.close();
        icon = QIcon(f.fileName());
        qInfo("icon of an SVG file: %d, 48: %d", !icon.isNull(), icon.pixmap(48).width());
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        QElapsedTimer t;
        t.start();
        p.fillRect(rect(), QColor(0xf4, 0xf1, 0xea));
        const int s = qMin(width() * 55 / 100, height()) - 16;
        svg.render(&p, QRectF(8, 8, s, s));
        const qint64 us = t.nsecsElapsed() / 1000;
        int x = s + 24, y = 8;
        const int cell = (width() - x - 8) / 2;
        for (const auto &[name, image] : std::as_const(pictures)) {
            if (image.isNull())
                p.fillRect(x, y, 64, 64, Qt::magenta);
            else
                p.drawImage(QRect(x, y, 64, 64), image);
            p.drawText(x, y + 82, name);
            x += cell;
            if (x + 64 > width()) {
                x = s + 24;
                y += 92;
            }
        }
        icon.paint(&p, QRect(s + 24, y, 48, 48));
        p.drawText(s + 80, y + 30, "QIcon"_L1);
        qInfo("painted: the SVG at %d x %d in %lld us", s, s, us);
    }

private:
    void add(const char *format, const QByteArray &data, bool written)
    {
        QBuffer b;
        b.setData(data);
        b.open(QIODevice::ReadOnly);
        QImageReader r(&b);
        const QByteArray seen = r.format();
        const QImage i = r.read();
        qInfo("%s: written %d (%lld bytes), seen as '%s', read %d x %d %s", format, written, qint64(data.size()), seen.constData(), i.width(), i.height(),
              i.isNull() ? qPrintable(r.errorString()) : "");
        pictures.append({ QString::fromLatin1(format).toUpper(), i });
    }
    QSvgRenderer svg;
    QList<std::pair<QString, QImage>> pictures;
    QIcon icon;
};

int main(int argc, char **argv)
{
    qInstallMessageHandler(trace);
    QApplication app(argc, argv);
    qInfo("platform %s, library paths %s", qPrintable(app.platformName()), qPrintable(app.libraryPaths().join(u' ')));
    Window w;
    w.setWindowTitle("Qt pictures"_L1);
    w.showMaximized();
    return app.exec();
}
