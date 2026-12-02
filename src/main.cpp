#include "mainwindow.h"
#include <QCommandLineParser>

void installLanguage(QApplication &, const QString &);
int main(int argc, char **argv) {
    QApplication app(argc, argv);
    QApplication::setApplicationName("explorer"); QApplication::setOrganizationName("explorer"); QApplication::setApplicationDisplayName("Explorer");
    QApplication::setStyle("Fusion");
    QCommandLineParser p; p.addHelpOption();
    QCommandLineOption shot("shot", "Save screenshot and exit", "file"), delay("delay", "ms before screenshot", "ms", "1500"), theme("theme", "dark|light", "t"), view("view", "view mode 0-7", "n"),
        sel("select", "select file name", "name"), panel("panel", "0|1|2", "n"), nosession("no-session", "do not restore session"), settingsDir("config", "settings directory", "dir"), size("size", "WxH", "wh"),
        search("search", "run search", "text"), lang("lang", "en|ar", "code"), group("group", "0-4", "n"), split("split", "open dual pane with second folder", "dir");
    p.addOptions({shot, delay, theme, view, sel, panel, nosession, settingsDir, size, search, lang, group, split});
    p.addPositionalArgument("paths", "Folders to open", "[paths...]");
    p.process(app);
    if (p.isSet(settingsDir)) QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, p.value(settingsDir));
    QSettings s;
    if (p.isSet(lang)) s.setValue("lang", p.value(lang));
    installLanguage(app, s.value("lang", "en").toString());
    if (p.isSet(theme)) s.setValue("dark", p.value(theme) != "light");
    T.dark = s.value("dark", true).toBool(); T.accent = QColor(s.value("accent", "#0078D4").toString()); T.fontSize = s.value("fontSize", 10).toInt();
    T.fontFamily = s.value("fontFamily").toString(); T.density = s.value("density", 0).toInt(); T.thumbSize = s.value("thumbSize", 256).toInt();
    applyTheme(app);
    QStringList paths = p.positionalArguments(); for (auto &x : paths) x = QDir::cleanPath(QFileInfo(x).absoluteFilePath());
    auto *w = new MainWindow(paths, !p.isSet(nosession) && !p.isSet(shot));
    if (p.isSet(size)) { auto wh = p.value(size).split('x'); w->resize(wh[0].toInt(), wh[1].toInt()); }
    w->show();
    if (p.isSet(view)) w->view()->setViewMode(ViewMode(p.value(view).toInt()), false);
    if (p.isSet(split)) { w->toggleSplit(); w->view()->navigate(p.value(split)); }
    if (p.isSet(group)) w->view()->setGroup(p.value(group).toInt());
    if (p.isSet(panel)) w->setPanel(p.value(panel).toInt());
    QString searchText = p.value(search), selName = p.value(sel), out = p.value(shot);
    if (p.isSet(search)) QTimer::singleShot(300, w, [w, searchText] { w->doSearch(searchText); });
    if (p.isSet(shot)) {
        int d = p.value(delay).toInt();
        QTimer::singleShot(d, &app, [w, selName, out]() {
            if (!selName.isEmpty()) { auto *m = w->view()->model(); for (int i = 0; i < m->rowCount(); ++i) if (m->entry(i).name == selName) w->view()->selectPaths({m->entry(i).path}); }
            QTimer::singleShot(500, qApp, [w, out]() { w->grab().save(out); QApplication::quit(); });
        });
    }
    return app.exec();
}
