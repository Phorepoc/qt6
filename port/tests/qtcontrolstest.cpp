// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only
//
// qtcontrolstest.cpp -- Qt Quick Controls with the Basic style and Layouts, drawn in software. Nothing of them is linked: the imports find
// their folders in \resource\qt6\qml and load the plug-ins through the stubs there. What the controls do goes to the kernel trace.
#include <QtQuick>
#include <phq_native.h>

using namespace Qt::StringLiterals;

extern "C" long long native_free_ram(void);
extern "C" int native_heap_used(void);
extern "C" long long native_cpu(long long interval, int trace);

static void trace(QtMsgType, const QMessageLogContext &, const QString &text)
{
    const QByteArray b = "[qtcontrols] " + text.toUtf8();
    phq_debug_print(b.constData(), int(b.size()));
}

static const char Scene[] = R"QML(
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic

Pane {
    id: root
    padding: 8
    ColumnLayout {
        anchors.fill: parent
        spacing: 4
        TabBar {
            id: tabs
            Layout.fillWidth: true
            onCurrentIndexChanged: console.log("tab", currentIndex)
            TabButton { text: "Controls" }
            TabButton { text: "List" }
            TabButton { text: "Text" }
        }
        StackLayout {
            currentIndex: tabs.currentIndex
            Layout.fillWidth: true
            Layout.fillHeight: true
            GridLayout {
                columns: 3
                columnSpacing: 12
                rowSpacing: 2
                Button { text: "Button"; highlighted: true; onClicked: { bar.value = (bar.value + 0.1) % 1.05; console.log("button clicked") } }
                CheckBox { text: "Check box"; checked: true; onToggled: console.log("check box", checked) }
                Switch { text: "Switch"; onToggled: console.log("switch", checked) }
                ComboBox {
                    Layout.preferredWidth: 180
                    model: ["First", "Second", "Third", "Fourth"]
                    onActivated: (index) => console.log("combo box", index, currentText)
                }
                RadioButton { text: "One"; checked: true; onToggled: console.log("one", checked) }
                RadioButton { text: "Two"; onToggled: console.log("two", checked) }
                Slider { Layout.fillWidth: true; Layout.columnSpan: 2; value: 0.3; onMoved: bar.value = value; onPressedChanged: if (!pressed) console.log("slider", value.toFixed(2)) }
                SpinBox { value: 5; onValueModified: console.log("spin box", value) }
                ProgressBar { id: bar; Layout.fillWidth: true; Layout.columnSpan: 2; value: 0.3 }
                Button { text: "Dialog"; onClicked: dialog.open() }
            }
            ListView {
                id: list
                clip: true
                model: 200
                delegate: ItemDelegate {
                    required property int index
                    width: ListView.view.width
                    text: "Entry " + index
                    highlighted: ListView.isCurrentItem
                    onClicked: { list.currentIndex = index; console.log("entry", index) }
                }
                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AlwaysOn }
                onMovementEnded: console.log("list moved to", Math.round(contentY))
            }
            ColumnLayout {
                TextField { Layout.fillWidth: true; placeholderText: "A line"; onTextEdited: console.log("text field", text) }
                ScrollView { Layout.fillWidth: true; Layout.fillHeight: true
                    TextArea { placeholderText: "Several lines"; wrapMode: TextArea.Wrap; onTextChanged: console.log("text area", text.length) } }
            }
        }
    }
    Dialog {
        id: dialog
        anchors.centerIn: parent
        modal: true
        title: "A dialog"
        standardButtons: Dialog.Ok | Dialog.Cancel
        Label { text: "Drawn by Qt Quick Controls" }
        onAccepted: console.log("dialog accepted")
        onRejected: console.log("dialog rejected")
        onOpened: console.log("dialog open")
    }
}
)QML";

int main(int argc, char **argv)
{
    qInstallMessageHandler(trace);
    const long long ram = native_free_ram();
    const int heap = native_heap_used();
    QQuickWindow::setGraphicsApi(QSGRendererInterface::Software);
    QGuiApplication app(argc, argv);
    QElapsedTimer clock;
    clock.start();
    if (app.arguments().contains("trace"_L1)) {                    // qtcontrolstest trace: how the modules are looked for
        QLoggingCategory::setFilterRules("qt.qml.import.debug=true"_L1);
        const QString dir = QLibraryInfo::path(QLibraryInfo::QmlImportsPath);
        qInfo("modules in %s, exists %d, canonical '%s'", qPrintable(dir), QDir(dir).exists(), qPrintable(QDir(dir).canonicalPath()));
        const QDir d("C:/resource/qt6/qml/QtQuick"_L1);
        qInfo() << d.path() << d.exists() << d.canonicalPath() << d.entryList();
        QDir made(QDir::tempPath() + "/names"_L1);                 // does the system keep the case of a short name it writes itself?
        made.removeRecursively();
        made.mkpath("."_L1);
        for (const QString &n : { u"small"_s, u"Mixed"_s, u"LARGE"_s, u"small.qml"_s }) {
            QFile f(made.filePath(n));
            qInfo("%s: %d", qPrintable(f.fileName()), f.open(QIODevice::WriteOnly));
        }
        qInfo() << made.entryList(QDir::Files);
    }
    QQuickView view;
    qInfo("import paths %s", qPrintable(view.engine()->importPathList().join(u' ')));
    QQmlComponent c(view.engine());
    c.setData(Scene, QUrl("inline.qml"_L1));
    QObject *root = c.create();
    for (const QQmlError &e : c.errors())
        qInfo("%s", qPrintable(e.toString()));
    if (!root) {
        qInfo("no scene: done, 1 failures");
        return 1;
    }
    qInfo("scene made in %lld ms", clock.restart());
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    view.setContent(QUrl("inline.qml"_L1), &c, root);
    bool first = true;
    QObject::connect(&view, &QQuickWindow::frameSwapped, &view, [&] {
        if (!first)
            return;
        first = false;
        qInfo("first frame after %lld ms", clock.elapsed());
        QTimer::singleShot(2000, &view, [&] {
            qInfo("RAM: %lld KiB less free than at the start of main(), heap %d KiB more", (ram - native_free_ram()) / 1024, (native_heap_used() - heap) / 1024);
            qInfo("window is open %d x %d", view.width(), view.height());
        });
    });
    view.showMaximized();
    return app.exec();
}
