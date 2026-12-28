// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only
//
// qt6quick.cpp -- an example with Qt Quick and its Controls: a planet on its way, with a slider for the speed
#include <QtQuick>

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
                running: go.checked && Qt.application.state === Qt.ApplicationActive
                onTriggered: sky.turn += frameTime * speed.value
            }
        }
        ColumnLayout {
            Layout.fillWidth: false
            Layout.preferredWidth: 230
            Layout.fillHeight: true
            Label { text: "Qt Quick"; font.pixelSize: 26 }
            Label { text: "Speed " + speed.value.toFixed(1) }
            Slider { id: speed; Layout.fillWidth: true; from: 0.1; to: 4; value: 1 }
            Switch { id: go; text: "Go"; checked: true }
            Item { Layout.fillHeight: true }
        }
    }
}
)QML";

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    QQuickView view;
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
    return app.exec();
}
