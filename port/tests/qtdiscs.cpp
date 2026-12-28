// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only
//
// qtdiscs.cpp [BITMAPS [COPIES [still]]] -- are moving items whole on the screen? The scene of the example qt6quick at full speed, while a thread
// copies the screen through the window server and measures the two discs. "still": the discs do not move, all have to be whole.
#include <QtQuick>
#include <memory>
#include <cstdio>
#include <phq_native.h>

extern "C" int native_watch(int count, int waitUs, int width, int *damaged, int *moved);

using namespace Qt::StringLiterals;

static const char Scene[] = R"QML(
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic

Pane {
    id: root
    padding: 12
    RowLayout {
        anchors.fill: parent
        spacing: 16
        Item {
            id: sky
            Layout.fillWidth: true
            Layout.fillHeight: true
            readonly property real way: Math.min(width, height) / 2 - 18
            property real turn: 0
            Repeater {
                model: [1, 0.62]
                Rectangle {
                    required property real modelData
                    anchors.centerIn: parent
                    width: 2 * sky.way * modelData; height: width; radius: width / 2
                    color: "transparent"; border.color: "#808890"
                }
            }
            Rectangle { anchors.centerIn: parent; width: 56; height: 56; radius: 28; color: "#ffc93c" }
            Rectangle {
                width: 30; height: 30; radius: 15; color: "#3a86d8"
                x: sky.width / 2 + sky.way * Math.cos(sky.turn) - 15
                y: sky.height / 2 + sky.way * Math.sin(sky.turn) - 15
            }
            Rectangle {
                width: 18; height: 18; radius: 9; color: "#e4572e"
                x: sky.width / 2 + 0.62 * sky.way * Math.cos(2.05 * sky.turn) - 9
                y: sky.height / 2 + 0.62 * sky.way * Math.sin(2.05 * sky.turn) - 9
            }
            FrameAnimation {
                running: go.checked && !still && Qt.application.state === Qt.ApplicationActive
                onTriggered: sky.turn += frameTime * speed.value
            }
        }
        ColumnLayout {
            Layout.fillWidth: false
            Layout.preferredWidth: 230
            Layout.fillHeight: true
            Label { text: "Qt Quick"; font.pixelSize: 26 }
            Label { text: "Speed " + speed.value.toFixed(1) }
            Slider { id: speed; Layout.fillWidth: true; from: 0.1; to: 4; value: 4 }
            Switch { id: go; text: "Go"; checked: true }
            Item { Layout.fillHeight: true }
        }
    }
}
)QML";

int main(int argc, char **argv)
{
    if (argc > 1)
        qputenv("QT_QPA_PHOREPOC_BITMAPS", argv[1]);
    const int copies = argc > 2 ? atoi(argv[2]) : 300;
    QGuiApplication app(argc, argv);
    QQuickView view;
    view.engine()->rootContext()->setContextProperty("still"_L1, argc > 3);
    QQmlComponent component(view.engine());
    component.setData(Scene, QUrl("qt6quick.qml"_L1));
    QObject *root = component.create();
    if (!root) {
        qWarning("%s", qPrintable(component.errorString()));
        return 1;
    }
    view.setTitle("Qt Quick"_L1);
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    view.setContent(QUrl("qt6quick.qml"_L1), &component, root);
    view.showMaximized();
    int frames = 0;
    QObject::connect(&view, &QQuickWindow::frameSwapped, &app, [&] { ++frames; }, Qt::DirectConnection);
    std::unique_ptr<QThread> watcher;
    QTimer::singleShot(3000, &app, [&] {
        const int before = frames;
        watcher.reset(QThread::create([&, before] {
            QElapsedTimer t; t.start();
            int damaged = 0, moved = 0;
            const int r = native_watch(copies, 37000, 390, &damaged, &moved);
            char line[160];
            const int n = snprintf(line, sizeof line, "[qtdiscs] error %d, %d copies, %d elsewhere than the one before, %d damaged, %d frames in %d ms", r, copies, moved,
                                   damaged, frames - before, int(t.elapsed()));
            phq_debug_print(line, n);
            const int m = snprintf(line, sizeof line, "[qtdiscs] done, %d failures", r ? 1 : damaged);
            phq_debug_print(line, m);
            QMetaObject::invokeMethod(&app, &QCoreApplication::quit, Qt::QueuedConnection);
        }));
        watcher->start();
    });
    const int result = app.exec();
    if (watcher)
        watcher->wait();
    return result;
}
