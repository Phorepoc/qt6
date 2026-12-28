// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only
//
// qtquicktest.cpp -- Qt Quick with the software renderer: a window with a rectangle, text and mouse areas; the scene is compiled from its
// source at the start. "qtquicktest gl": the same with OpenGL ES, for comparison
#include <QtQuick>
#include <phq_native.h>

using namespace Qt::StringLiterals;

extern "C" long long native_free_ram(void);
extern "C" int native_heap_used(void);
extern "C" long long native_cpu(long long interval, int trace);

static void trace(QtMsgType, const QMessageLogContext &, const QString &text)
{
    const QByteArray b = "[qtquick] " + text.toUtf8();
    phq_debug_print(b.constData(), int(b.size()));
}

static const char Scene[] = R"QML(
import QtQuick
Rectangle {
    id: root
    color: "#f4f1ea"
    property int taps: 0
    property bool running: true
    property bool whole: false      // repaint everything in each frame
    Rectangle {
        id: button
        width: 220; height: 90; radius: 16
        anchors.centerIn: parent
        color: area.pressed ? "#0f5e8c" : "#1b4d89"
        Behavior on color { ColorAnimation { duration: 150 } }
        Text { anchors.centerIn: parent; color: "white"; font.pixelSize: 24; text: root.taps ? "Tapped " + root.taps : "Tap here" }
        MouseArea { id: area; anchors.fill: parent; onClicked: { root.taps++; console.log("tapped", root.taps, mouseX, mouseY) } }
    }
    Text { anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: 24 } font.pixelSize: 20
           text: "Qt Quick " + root.width + " x " + root.height + ", " + Qt.platform.os }
    Rectangle { width: 40; height: 40; color: "#e4572e"; y: parent.height - 60
        SequentialAnimation on x { loops: Animation.Infinite; running: root.running
            NumberAnimation { from: 10; to: root.width - 50; duration: 2000; easing.type: Easing.InOutQuad }
            NumberAnimation { from: root.width - 50; to: 10; duration: 2000; easing.type: Easing.InOutQuad } }
    }
    Rectangle { anchors.fill: parent; visible: root.whole; opacity: 0.2
        SequentialAnimation on color { loops: Animation.Infinite; running: root.whole
            ColorAnimation { from: "#e4572e"; to: "#1b4d89"; duration: 1500 }
            ColorAnimation { from: "#1b4d89"; to: "#e4572e"; duration: 1500 } } }
    Component.onCompleted: console.log("scene complete:", [3, 1, 2].sort().map(x => x * x).join(), JSON.stringify({ a: [1, 2.5] }), Math.sqrt(2))
}
)QML";

int main(int argc, char **argv)
{
    qInstallMessageHandler(trace);
    const long long ram = native_free_ram();
    const int heap = native_heap_used();
    const bool gl = argc > 1 && !strcmp(argv[1], "gl");
    QQuickWindow::setGraphicsApi(gl ? QSGRendererInterface::OpenGL : QSGRendererInterface::Software);
    if (gl) {
        QQuickWindow::setSceneGraphBackend("rhi"_L1);             // (alone, setGraphicsApi() does not change the default of the platform)
        QLoggingCategory::setFilterRules("qt.scenegraph.general=true\nqt.rhi.general=true"_L1);
    }
    QGuiApplication app(argc, argv);
    QElapsedTimer clock;
    clock.start();
    {
        QJSEngine js;
        const QJSValue v = js.evaluate("let s = 0; for (let i = 0; i < 3000000; ++i) s = (s * 31 + i) % 1000003; s"_L1);
        qInfo("JavaScript: %s, %lld ms", qPrintable(v.toString()), clock.restart());
    }
    QQuickView view;
    qInfo("import paths %s", qPrintable(view.engine()->importPathList().join(u' ')));
    QQmlComponent c(view.engine());
    c.setData(Scene, QUrl("inline.qml"_L1));
    QObject *root = c.create();
    for (const QQmlError &e : c.errors())
        qInfo("%s", qPrintable(e.toString()));
    if (!root)
        return 1;
    qInfo("scene made in %lld ms", clock.restart());
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    view.setContent(QUrl("inline.qml"_L1), &c, root);
    int frames = 0, counted = 0;
    QList<qint64> gaps;
    QElapsedTimer gap;
    QObject::connect(&view, &QQuickWindow::frameSwapped, &view, [&] {
        if (++frames == 1)
            qInfo("first frame after %lld ms, renderer: %s", clock.elapsed(), view.rendererInterface()->graphicsApi() == QSGRendererInterface::Software ? "software" : view.rendererInterface()->graphicsApi() == QSGRendererInterface::OpenGL ? "OpenGL ES" : "other");
        if (gap.isValid())
            gaps.append(gap.nsecsElapsed());
        gap.start();
        ++counted;
    });
    // Three times ten seconds: the small animation, everything repainted, nothing moving. The first three seconds are not counted.
    QTimer step;
    QElapsedTimer span;
    int phase = -1;
    const char *const names[] = { "small animation", "whole window", "still" };
    QObject::connect(&step, &QTimer::timeout, &view, [&] {
        if (phase >= 0) {
            const qint64 us = span.nsecsElapsed() / 1000;
            std::sort(gaps.begin(), gaps.end());
            const auto at = [&](double q) { return gaps.isEmpty() ? 0.0 : gaps.at(qsizetype(q * (gaps.size() - 1))) / 1e6; };
            qInfo("%s: %d frames in %lld ms = %.1f per second; between two: median %.1f, 95 %% %.1f, longest %.1f ms", names[phase], counted, us / 1000,
                  counted * 1e6 / us, at(0.5), at(0.95), at(1));
            const long long own = native_cpu(us, 1);
            qInfo("%s: this program %.1f %% of one processor, %.2f ms for a frame", names[phase], own * 100.0 / us, counted ? own / 1000.0 / counted : 0.0);
        }
        if (++phase == 3) {
            qInfo("RAM: %lld KiB free, %lld KiB less than at the start of main(), heap %d KiB more", native_free_ram() / 1024, (ram - native_free_ram()) / 1024, (native_heap_used() - heap) / 1024);
            qInfo("measured: done, 0 failures");
            step.stop();
            root->setProperty("running", true);
            return;
        }
        root->setProperty("running", phase < 2);
        root->setProperty("whole", phase == 1);
        step.start(10000);
        QTimer::singleShot(0, &view, [&] { native_cpu(0, 0); gaps.clear(); gap.invalidate(); counted = 0; span.start(); });
    });
    step.start(3000);
    view.showMaximized();
    return app.exec();
}
