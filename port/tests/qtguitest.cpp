// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only
//
// qtguitest.cpp -- a window with widgets: a text, a button, a line to type in, a clock; it says in the kernel trace what it receives.
// "Measure" (or the key F2) draws frames as fast as they go and reports their time and the memory in use; "Dialog" (F3) opens a modal
// dialog of Qt, "Native" (F4) a note of the system that waits in a loop of its own, while the clock must go on.
#include <QtWidgets>
#include <phq_native.h>

using namespace Qt::StringLiterals;
extern "C" long long native_free_ram(void);
extern "C" int native_heap_used(void);
extern "C" unsigned native_us(void);
extern "C" void native_sync(void);
extern "C" int native_note(void);

static void trace(QtMsgType, const QMessageLogContext &, const QString &text)
{
    const QByteArray b = "[qtgui] " + text.toUtf8();
    phq_debug_print(b.constData(), int(b.size()));
}
static long long freeAtStart;
static QElapsedTimer sinceStart;

static void memory(const char *when)
{
    const long long now = native_free_ram();
    qInfo("memory %s: %lld KiB more than at main(), %d KiB of heap in use; free in the system %lld KiB", when, (freeAtStart - now) / 1024, native_heap_used() / 1024, now / 1024);
}

// something that changes everywhere in every frame
class Canvas : public QWidget
{
public:
    int frame = 0;
    bool text = false;
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QLinearGradient g(0, 0, width(), height());
        g.setColorAt(0, QColor::fromHsv((frame * 3) % 360, 120, 90));
        g.setColorAt(1, QColor::fromHsv((frame * 3 + 90) % 360, 160, 200));
        p.fillRect(rect(), g);
        p.setPen(QPen(Qt::white, 2));
        p.setBrush(QColor(255, 255, 255, 60));
        for (int i = 0; i < 12; ++i) {
            const qreal a = (frame * 2 + i * 30) * M_PI / 180;
            p.drawEllipse(QPointF(width() / 2 + cos(a) * width() / 3, height() / 2 + sin(a) * height() / 3), 18, 18);
        }
        if (text) {
            for (int y = 16; y < height(); y += 18)
                p.drawText(6, y, u"The quick brown fox jumps over the lazy dog, frame %1"_s.arg(frame));
        }
    }
};

class Window : public QWidget
{
    Q_OBJECT
public:
    Window()
    {
        setWindowTitle(u"Qt %1"_s.arg(QLatin1StringView(qVersion())));
        label = new QLabel(u"Nothing pressed yet"_s);
        label->setAlignment(Qt::AlignCenter);
        button = new QPushButton(u"Press"_s);
        edit = new QLineEdit;
        edit->setPlaceholderText(u"Type here"_s);
        clock = new QLabel;
        auto *measureButton = new QPushButton(u"Measure"_s);
        auto *dialogButton = new QPushButton(u"Dialog"_s);
        auto *nativeButton = new QPushButton(u"Native"_s);
        auto *slider = new QSlider(Qt::Horizontal);
        auto *bar = new QProgressBar;
        auto *row = new QHBoxLayout;
        for (QPushButton *b : { button, measureButton, dialogButton, nativeButton })
            row->addWidget(b);
        auto *l = new QVBoxLayout(this);
        l->addWidget(label);
        l->addLayout(row);
        l->addWidget(edit);
        l->addWidget(slider);
        l->addWidget(bar);
        auto *line = new QHBoxLayout;
        line->addWidget(new QCheckBox(u"A check box: äöü ß Ω"_s));
        auto *combo = new QComboBox;
        combo->addItems({ u"First"_s, u"Second"_s, u"Third"_s });
        connect(combo, &QComboBox::currentTextChanged, this, [](const QString &t) { qInfo("chosen: %s", qPrintable(t)); });
        line->addWidget(combo);
        l->addLayout(line);
        l->addWidget(clock);
        connect(slider, &QSlider::valueChanged, bar, &QProgressBar::setValue);
        connect(slider, &QSlider::valueChanged, this, [](int v) { qInfo("slider %d", v); });
        connect(button, &QPushButton::clicked, this, [this] {
            label->setText(u"Pressed %1 times"_s.arg(++presses));
            qInfo("button pressed %d", presses);
        });
        connect(edit, &QLineEdit::textEdited, this, [](const QString &t) { qInfo("text '%s'", qPrintable(t)); });
        connect(measureButton, &QPushButton::clicked, this, &Window::measure);
        connect(dialogButton, &QPushButton::clicked, this, &Window::dialog);
        connect(nativeButton, &QPushButton::clicked, this, &Window::native);
        for (auto [key, slot] : { std::pair { Qt::Key_F2, &Window::measure }, { Qt::Key_F3, &Window::dialog }, { Qt::Key_F4, &Window::native }, { Qt::Key_A, &Window::animate }, { Qt::Key_S, &Window::animateSlowly } })
            connect(new QShortcut(key, this), &QShortcut::activated, this, slot);
        auto *t = new QTimer(this);
        connect(t, &QTimer::timeout, this, [this] { clock->setText(u"%1 seconds"_s.arg(++ticks)); });
        t->start(1000);
    }

private slots:
    void measure()
    {
        memory("before measuring");
        auto run = [this](const char *what, QWidget *w, int n, auto step) {
            QList<unsigned> paint, whole;
            for (int i = 0; i < n; ++i) {
                const unsigned t = native_us();
                step(i);
                w->repaint();                   // paints and flushes now
                paint.append(native_us() - t);
                native_sync();                  // until the window server has taken it (it waits for the screen)
                whole.append(native_us() - t);
            }
            std::sort(paint.begin(), paint.end());
            std::sort(whole.begin(), whole.end());
            const auto mean = [n](const QList<unsigned> &l) { return std::accumulate(l.begin(), l.end(), 0ull) / n; };
            qInfo("%s, %d x %d, %d frames: painting mean %llu median %u 99%% %u us; until shown mean %llu median %u 99%% %u us", what, w->width(), w->height(), n,
                  mean(paint), paint[n / 2], paint[n * 99 / 100], mean(whole), whole[n / 2], whole[n * 99 / 100]);
        };
        Canvas c;
        c.showFullScreen();
        for (int i = 0; i < 20; ++i)
            QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        run("gradient and circles", &c, 200, [&c](int i) { c.frame = i; });
        c.text = true;
        run("the same with text", &c, 200, [&c](int i) { c.frame = i; });
        memory("while measuring");
        c.close();
        run("the widgets", this, 200, [this](int i) { label->setText(QString::number(i)); });
        memory("after measuring");
        label->setText(u"Measured"_s);
        qInfo("measured, done");
    }
    // frames from the event loop: as many as it gives in 6 seconds, and 5 in a second
    void animate() { animation(0); }
    void animateSlowly() { animation(200); }
    void animation(int interval)
    {
        auto *c = new Canvas;
        c->setAttribute(Qt::WA_DeleteOnClose);
        c->showFullScreen();
        auto *t = new QTimer(c);
        connect(t, &QTimer::timeout, c, [c] { ++c->frame; c->update(); });
        t->start(interval);
        QTimer::singleShot(6000, c, [c, interval] { qInfo("animation, timer %d ms: %d frames in 6 s", interval, c->frame); c->close(); });
    }
    void dialog()
    {
        qInfo("dialog opens");
        const auto r = QMessageBox::question(this, u"A dialog"_s, u"Is this a dialog of Qt?"_s);
        qInfo("dialog closed: %s", r == QMessageBox::Yes ? "yes" : "no");
    }
    void native()
    {
        const int before = ticks;
        QElapsedTimer t;
        t.start();
        const int r = native_note();
        qInfo("native note: %d, %lld ms, clock ticks of Qt meanwhile: %d", r, t.elapsed(), ticks - before);
    }

protected:
    void resizeEvent(QResizeEvent *e) override
    {
        qInfo("window %d x %d at %d,%d of a screen %d x %d", e->size().width(), e->size().height(), x(), y(), screen()->size().width(), screen()->size().height());
        QWidget::resizeEvent(e);
    }
    void keyPressEvent(QKeyEvent *e) override { qInfo() << "key" << Qt::Key(e->key()) << e->text() << e->modifiers(); }
    void paintEvent(QPaintEvent *e) override
    {
        if (!painted) {
            painted = true;
            qInfo("first paint %lld ms after main()", sinceStart.elapsed());
            QTimer::singleShot(1000, this, [this] { memory("with the window open"); qInfo("window is open, %d x %d", width(), height()); });
        }
        QWidget::paintEvent(e);
    }
    void closeEvent(QCloseEvent *e) override { qInfo("window closes"); QWidget::closeEvent(e); }

private:
    QLabel *label, *clock;
    QPushButton *button;
    QLineEdit *edit;
    int presses = 0, ticks = 0;
    bool painted = false;
};

int main(int argc, char **argv)
{
    qInstallMessageHandler(trace);
    freeAtStart = native_free_ram();
    sinceStart.start();
    int r;
    {
        QApplication app(argc, argv);
        qInfo("application after %lld ms; platform %s, font %s %d px, style %s, %lld families", sinceStart.elapsed(), qPrintable(QGuiApplication::platformName()),
              qPrintable(app.font().family()), app.font().pixelSize(), qPrintable(app.style()->name()), qint64(QFontDatabase::families().size()));
        QObject::connect(&app, &QGuiApplication::applicationStateChanged, [](Qt::ApplicationState s) { qInfo() << s; });
        Window w;
        w.show();
        r = app.exec();
        qInfo("event loop ended: %d", r);
    }
    qInfo("application destroyed");
    return r;
}

#include "qtguitest.moc"
