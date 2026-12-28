// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only
//
// qttexttest.cpp -- text input, clipboard, theme and mouse. Every step goes to the kernel trace. Function keys, as they pass the FEP:
//   F2 the state of the focus widget   F3 a query of the framework, whose editor pastes at once and copies what it has on OK
//   F4 the next theme, with Shift upright and back   F11 a query of the framework, as on a device without a keyboard   F12 the input panel on / off, as on a device without a keyboard
#include <QtWidgets>
#include <phq_native.h>

using namespace Qt::StringLiterals;
extern "C" int native_theme(int which);
extern "C" int native_orientation(int upright);
extern "C" int native_query(unsigned short *to, int max, int clipboard);
extern "C" int native_no_keyboard(void);

static void trace(QtMsgType, const QMessageLogContext &, const QString &text)
{
    const QByteArray b = "[qttext] " + text.toUtf8();
    phq_debug_print(b.constData(), int(b.size()));
}

class Window : public QWidget
{
    Q_OBJECT
public:
    Window()
    {
        setWindowTitle(u"Text"_s);
        line = new QLineEdit;
        line->setPlaceholderText(u"A line"_s);
        password = new QLineEdit;
        password->setEchoMode(QLineEdit::Password);
        password->setPlaceholderText(u"Password"_s);
        number = new QLineEdit;
        number->setInputMethodHints(Qt::ImhDigitsOnly);
        number->setPlaceholderText(u"Digits"_s);
        text = new QTextEdit;
        text->setPlaceholderText(u"Several lines"_s);
        list = new QListWidget;
        for (int i = 0; i < 30; ++i)
            list->addItem(u"Entry %1"_s.arg(i));
        list->setMaximumWidth(150);
        list->setMouseTracking(true);
        connect(list, &QListWidget::itemEntered, this, [](QListWidgetItem *i) { qInfo("hover over '%s'", qPrintable(i->text())); });
        auto *row = new QHBoxLayout;
        row->addWidget(line, 2);
        row->addWidget(password, 1);
        row->addWidget(number, 1);
        auto *row2 = new QHBoxLayout;
        row2->addWidget(text);
        row2->addWidget(list);
        auto *l = new QVBoxLayout(this);
        l->addLayout(row);
        l->addLayout(row2);
        for (QLineEdit *e : { line, password, number })
            connect(e, &QLineEdit::textChanged, this, [e](const QString &t) { qInfo("%s: text '%s'", qPrintable(e->placeholderText()), qPrintable(t)); });
        connect(text, &QTextEdit::textChanged, this, [this] { qInfo() << "text edit:" << text->toPlainText(); });
        connect(QGuiApplication::clipboard(), &QClipboard::dataChanged, this, [] { qInfo() << "clipboard changed:" << QGuiApplication::clipboard()->text(); });
        connect(QGuiApplication::inputMethod(), &QInputMethod::visibleChanged, this, [] { qInfo("input panel visible: %d", QGuiApplication::inputMethod()->isVisible()); });
        qApp->installEventFilter(this);
    }
    static void colours(const char *when)
    {
        const QPalette p = QGuiApplication::palette();
        qInfo() << when << "window" << p.window().color().name() << p.windowText().color().name() << "base" << p.base().color().name() << p.text().color().name()
                << "button" << p.button().color().name() << p.buttonText().color().name() << "highlight" << p.highlight().color().name()
                << p.highlightedText().color().name() << "font" << QGuiApplication::font().family() << QGuiApplication::font().pixelSize();
    }

protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        const bool widget = o->isWidgetType();
        switch (e->type()) {
        case QEvent::InputMethod: {
            auto *i = static_cast<QInputMethodEvent *>(e);
            qInfo() << "input method:" << o->metaObject()->className() << "preedit" << i->preeditString() << "commit" << i->commitString()
                    << "replace" << i->replacementStart() << i->replacementLength() << "attributes" << i->attributes().size();
            break;
        }
        case QEvent::KeyPress: {
            auto *k = static_cast<QKeyEvent *>(e);
            if (o != focusWidget())
                break;
            qInfo() << "key" << Qt::Key(k->key()) << k->text() << k->modifiers();
            if (k->key() >= Qt::Key_F1 && k->key() <= Qt::Key_F12)
                return command(k->key());
            break;
        }
        case QEvent::FocusIn:
            if (widget)
                qInfo() << "focus" << o->metaObject()->className();
            break;
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonRelease:
        case QEvent::Wheel:
        case QEvent::ContextMenu:
            if (widget)
                qInfo() << e;
            break;
        case QEvent::Enter:
        case QEvent::Leave:
            if (o == line || o == text)
                qInfo() << (o == line ? "line" : "text edit") << e->type();
            break;
        case QEvent::ApplicationPaletteChange:
            if (o == qApp)
                colours("palette changed:");
            break;
        default:
            break;
        }
        return QWidget::eventFilter(o, e);
    }

private:
    bool command(int key)
    {
        unsigned short buffer[256];
        switch (key) {
        case Qt::Key_F2: {
            QInputMethodQueryEvent q(Qt::ImQueryAll);
            QCoreApplication::sendEvent(focusWidget(), &q);
            qInfo() << "state: surrounding" << q.value(Qt::ImSurroundingText).toString() << "cursor" << q.value(Qt::ImCursorPosition).toInt() << "anchor"
                    << q.value(Qt::ImAnchorPosition).toInt() << "selection" << q.value(Qt::ImCurrentSelection).toString() << "clipboard" << QGuiApplication::clipboard()->text()
                    << "panel" << QGuiApplication::inputMethod()->isVisible();
            return true;
        }
        case Qt::Key_F4:
            if (QGuiApplication::keyboardModifiers() & Qt::ShiftModifier) {
                static bool upright = false;
                upright = !upright;
                qInfo("orientation: %d", native_orientation(upright));
                QTimer::singleShot(3000, this, [this] {
                    qInfo() << "window" << window()->geometry() << "screen" << screen()->geometry() << screen()->orientation();
                });
                return true;
            }
            qInfo("theme %d: %d", theme, native_theme(theme));
            theme = (theme + 1) % 4;
            return true;
        case Qt::Key_F3:
        case Qt::Key_F11: {
            if (key == Qt::Key_F11)
                qInfo("no keyboard: %d", native_no_keyboard());
            const int n = native_query(buffer, 256, key == Qt::Key_F3);
            qInfo() << "query of the framework:" << n << QString::fromUtf16(reinterpret_cast<char16_t *>(buffer), qMax(0, n));
            return true;
        }
        case Qt::Key_F12: {
            qInfo("no keyboard: %d", native_no_keyboard());
            QInputMethod *m = QGuiApplication::inputMethod();
            m->setVisible(!m->isVisible());
            qInfo("input panel: asked, visible %d", m->isVisible());
            return true;
        }
        default:
            return false;
        }
    }

    QLineEdit *line, *password, *number;
    QTextEdit *text;
    QListWidget *list;
    int theme = 0;
};

int main(int argc, char **argv)
{
    qInstallMessageHandler(trace);
    qputenv("QT_QPA_PHOREPOC_THEME_DEBUG", "1");
    int r;
    {
        QApplication app(argc, argv);
        Window::colours("colours at the start:");
        Window w;
        w.show();
        QTimer::singleShot(1500, [] { qInfo("window is open"); });
        r = app.exec();
        qInfo("event loop ended: %d", r);
    }
    qInfo("application destroyed");
    return r;
}

#include "qttexttest.moc"
