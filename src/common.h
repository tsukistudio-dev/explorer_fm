#pragma once
#include <QtWidgets>
#include <QtConcurrent>
#include <functional>

// ---------- theme ----------
struct Theme {
    bool dark = true;
    QColor accent{0, 120, 212};
    QString fontFamily;      // empty = default
    int fontSize = 10;
    int density = 0;         // 0 compact, 1 comfortable
    int thumbSize = 256;
    QColor bg, panel, content, text, sub, border, hover, selected, selectedBorder, header;
    void update();
};
extern Theme T;
QString buildStyleSheet();
void applyTheme(QApplication &app);

// ---------- icons ----------
class DrawnIconEngine : public QIconEngine {
public:
    using Fn = std::function<void(QPainter *, const QRectF &, QIcon::Mode)>;
    explicit DrawnIconEngine(Fn f) : fn(std::move(f)) {}
    void paint(QPainter *p, const QRect &r, QIcon::Mode m, QIcon::State) override {
        p->save(); p->setRenderHint(QPainter::Antialiasing); fn(p, r, m); p->restore(); }
    QPixmap pixmap(const QSize &sz, QIcon::Mode m, QIcon::State s) override {
        QPixmap pm(sz); pm.fill(Qt::transparent); QPainter p(&pm);
        paint(&p, QRect(QPoint(0, 0), sz), m, s); return pm; }
    QIconEngine *clone() const override { return new DrawnIconEngine(fn); }
private:
    Fn fn;
};
QIcon glyphIcon(const QString &name);                 // theme-tinted line icon
QIcon glyphIconColor(const QString &name, QColor c);
QIcon folderIcon();
QIcon fileIcon(const QString &suffix, bool isLink = false);
QIcon driveIcon(bool removable);
QString categoryOf(const QString &suffix);            // image/video/audio/doc/archive/code/text/other
bool isThumbable(const QString &suffix);

// ---------- entries ----------
struct Entry {
    QString name, path, location, type, perms, owner, suffix;
    bool isDir = false, isLink = false, hidden = false;
    qint64 size = 0;
    QDateTime mtime, ctime;
};
QString humanSize(qint64 b);
QString trashFilesDir();
QString trashInfoDir();
bool isInTrash(const QString &path);

// thumbnails
class Thumbs : public QObject {
    Q_OBJECT
public:
    static Thumbs &inst();
    QIcon get(const Entry &e);   // returns invalid QIcon if not ready (and queues job)
signals:
    void ready(const QString &path);
private:
    Thumbs();
    QHash<QString, QPixmap> cache;
    QSet<QString> pending;
    QThreadPool pool;
};

// Skips mounts that only exist inside a Flatpak sandbox (runtime, /run/host binds), so they do not clutter the drive list.
bool isSandboxMount(const QString &root);
