// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only
//
// qt6widgets.cpp -- an example with Qt Widgets: a list of things to do that is kept between two starts
#include <QtWidgets>

using namespace Qt::StringLiterals;

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QWidget window;
    window.setWindowTitle("Qt Widgets"_L1);
    auto *edit = new QLineEdit;
    edit->setPlaceholderText("What is to be done?"_L1);
    auto *add = new QPushButton("Add"_L1);
    auto *remove = new QPushButton("Remove done"_L1);
    auto *list = new QListWidget;
    auto *state = new QLabel;
    auto *grid = new QGridLayout(&window);
    grid->addWidget(edit, 0, 0);
    grid->addWidget(add, 0, 1);
    grid->addWidget(list, 1, 0, 1, 2);
    grid->addWidget(state, 2, 0);
    grid->addWidget(remove, 2, 1);

    QSettings settings(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/todo.ini"_L1, QSettings::IniFormat);
    auto append = [list](const QString &text, bool done) {
        auto *item = new QListWidgetItem(text, list);
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
        item->setCheckState(done ? Qt::Checked : Qt::Unchecked);
    };
    const int n = settings.beginReadArray("things"_L1);
    for (int i = 0; i < n; ++i) {
        settings.setArrayIndex(i);
        append(settings.value("text"_L1).toString(), settings.value("done"_L1).toBool());
    }
    settings.endArray();
    if (n == 0)
        append(u"Try Qt"_s, false);

    auto changed = [&] {
        int done = 0;
        settings.remove("things"_L1);
        settings.beginWriteArray("things"_L1, list->count());
        for (int i = 0; i < list->count(); ++i) {
            const bool checked = list->item(i)->checkState() == Qt::Checked;
            done += checked;
            settings.setArrayIndex(i);
            settings.setValue("text"_L1, list->item(i)->text());
            settings.setValue("done"_L1, checked);
        }
        settings.endArray();
        state->setText(u"%1 of %2 done, Qt %3"_s.arg(done).arg(list->count()).arg(QLatin1StringView(qVersion())));
    };
    auto enter = [&] {
        if (const QString text = edit->text().trimmed(); !text.isEmpty()) {
            append(text, false);
            edit->clear();
            changed();
        }
    };
    QObject::connect(add, &QPushButton::clicked, &window, enter);
    QObject::connect(edit, &QLineEdit::returnPressed, &window, enter);
    QObject::connect(list, &QListWidget::itemChanged, &window, changed);
    QObject::connect(remove, &QPushButton::clicked, &window, [&] {
        for (int i = list->count(); i-- > 0; )
            if (list->item(i)->checkState() == Qt::Checked)
                delete list->takeItem(i);
        changed();
    });
    changed();
    window.showMaximized();
    return app.exec();
}
