#include "common.h"
#include <QImageReader>
#include <QCryptographicHash>
#include <QStorageInfo>

QString humanSize(qint64 b) {
    if (b < 1024) return QString::number(b) + " B";
    double v = b; const char *u[] = {"KB", "MB", "GB", "TB", "PB"}; int i = -1;
    do { v /= 1024; ++i; } while (v >= 1024 && i < 4);
    return QString::number(v, 'f', v < 10 ? 2 : (v < 100 ? 1 : 0)) + " " + u[i];
}
// Under Flatpak the app data dir is sandboxed, so use the real (host) data dir for the shared freedesktop Trash.
static QString trashBase() {
    QByteArray h = qgetenv("HOST_XDG_DATA_HOME"); if (!h.isEmpty()) return QString::fromLocal8Bit(h);
    if (qEnvironmentVariableIsSet("FLATPAK_ID")) return QDir::homePath() + "/.local/share";
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
}
QString trashFilesDir() { return trashBase() + "/Trash/files"; }
QString trashInfoDir() { return trashBase() + "/Trash/info"; }
bool isInTrash(const QString &p) { return p.startsWith(trashFilesDir()); }

// ---------------- line glyphs (own drawings, 24x24 grid) ----------------
static void drawGlyph(QPainter *p, const QRectF &r, const QString &n, QColor c) {
    qreal s = qMin(r.width(), r.height());
    p->translate(r.center().x() - s / 2, r.center().y() - s / 2);
    p->scale(s / 24.0, s / 24.0);
    QPen pen(c, s < 20 ? 1.7 : 1.5); pen.setCapStyle(Qt::RoundCap); pen.setJoinStyle(Qt::RoundJoin);
    p->setPen(pen); p->setBrush(Qt::NoBrush);
    auto L = [&](qreal a, qreal b, qreal x, qreal y) { p->drawLine(QPointF(a, b), QPointF(x, y)); };
    auto poly = [&](std::initializer_list<QPointF> pts) { QVector<QPointF> v(pts); p->drawPolyline(v.constData(), v.size()); };
    auto RR = [&](qreal x, qreal y, qreal w, qreal h, qreal rad = 2) { p->drawRoundedRect(QRectF(x, y, w, h), rad, rad); };
    auto dot = [&](qreal x, qreal y, qreal rad) { p->save(); p->setBrush(c); p->setPen(Qt::NoPen); p->drawEllipse(QPointF(x, y), rad, rad); p->restore(); };
    if (n == "back") { L(19, 12, 5, 12); poly({{11, 6}, {5, 12}, {11, 18}}); }
    else if (n == "forward") { L(5, 12, 19, 12); poly({{13, 6}, {19, 12}, {13, 18}}); }
    else if (n == "up") { L(12, 19, 12, 5); poly({{6, 11}, {12, 5}, {18, 11}}); }
    else if (n == "refresh") { p->drawArc(QRectF(5, 5, 14, 14), 30 * 16, 290 * 16); poly({{17, 3.5}, {18.5, 7.5}, {14.5, 8.5}}); }
    else if (n == "search") { p->drawEllipse(QPointF(10.5, 10.5), 6, 6); L(15, 15, 20, 20); }
    else if (n == "plus") { L(12, 5, 12, 19); L(5, 12, 19, 12); }
    else if (n == "close") { L(6, 6, 18, 18); L(18, 6, 6, 18); }
    else if (n == "chev-right") poly({{9, 6}, {15, 12}, {9, 18}});
    else if (n == "chev-down") poly({{6, 9}, {12, 15}, {18, 9}});
    else if (n == "chev-left") poly({{15, 6}, {9, 12}, {15, 18}});
    else if (n == "check") poly({{5, 12.5}, {10, 17}, {19, 7}});
    else if (n == "new") { RR(4, 4, 16, 16, 3); L(12, 8, 12, 16); L(8, 12, 16, 12); }
    else if (n == "cut") { p->drawEllipse(QPointF(7, 17), 2.6, 2.6); p->drawEllipse(QPointF(17, 17), 2.6, 2.6); L(8.5, 15, 16.5, 4); L(15.5, 15, 7.5, 4); }
    else if (n == "copy") { RR(8, 8, 12, 12, 2.5); p->drawArc(QRectF(4, 4, 12, 12), 90 * 16, 180 * 16); L(10, 4, 14, 4); L(4, 10, 4, 14); poly({{4, 10}, {4, 7}, {7, 4}, {10, 4}}); }
    else if (n == "paste") { RR(5, 6, 14, 15, 2.5); RR(9, 3, 6, 4, 1.5); }
    else if (n == "rename") { RR(3, 8, 18, 8, 2); L(12, 5, 12, 19); L(10, 5, 14, 5); L(10, 19, 14, 19); }
    else if (n == "delete") { L(5, 7, 19, 7); L(9, 7, 9, 4.5); L(9, 4.5, 15, 4.5); L(15, 4.5, 15, 7); poly({{6.5, 7}, {7.5, 20}, {16.5, 20}, {17.5, 7}}); L(10.5, 10.5, 10.5, 16.5); L(13.5, 10.5, 13.5, 16.5); }
    else if (n == "share") { RR(5, 10, 14, 10, 2); L(12, 15, 12, 3.5); poly({{8, 7.5}, {12, 3.5}, {16, 7.5}}); }
    else if (n == "sort") { L(8, 5, 8, 19); poly({{4.5, 15.5}, {8, 19}, {11.5, 15.5}}); L(16, 19, 16, 5); poly({{12.5, 8.5}, {16, 5}, {19.5, 8.5}}); }
    else if (n == "view") { RR(4, 4, 7, 7, 1.5); RR(13, 4, 7, 7, 1.5); RR(4, 13, 7, 7, 1.5); RR(13, 13, 7, 7, 1.5); }
    else if (n == "filter") { poly({{4, 5}, {20, 5}, {14, 12.5}, {14, 19}, {10, 17}, {10, 12.5}, {4, 5}}); }
    else if (n == "more") { dot(5, 12, 1.6); dot(12, 12, 1.6); dot(19, 12, 1.6); }
    else if (n == "details") { RR(3.5, 4.5, 17, 15, 2.5); L(14.5, 4.5, 14.5, 19.5); L(16.7, 9, 18.5, 9); L(16.7, 12, 18.5, 12); }
    else if (n == "preview") { RR(3.5, 4.5, 17, 15, 2.5); L(14.5, 4.5, 14.5, 19.5); p->drawRect(QRectF(16.2, 8, 2.6, 3.6)); }
    else if (n == "home") { poly({{4, 11.5}, {12, 4.5}, {20, 11.5}}); poly({{6, 10}, {6, 19.5}, {18, 19.5}, {18, 10}}); poly({{10, 19.5}, {10, 14}, {14, 14}, {14, 19.5}}); }
    else if (n == "desktop") { RR(3.5, 5, 17, 11, 2); L(9, 20, 15, 20); L(12, 16, 12, 20); }
    else if (n == "download") { L(12, 4, 12, 15); poly({{7.5, 10.5}, {12, 15}, {16.5, 10.5}}); L(5, 19.5, 19, 19.5); }
    else if (n == "document") { poly({{6, 3.5}, {14, 3.5}, {18.5, 8}, {18.5, 20.5}, {6, 20.5}, {6, 3.5}}); poly({{14, 3.5}, {14, 8}, {18.5, 8}}); L(9, 13, 15.5, 13); L(9, 16.5, 15.5, 16.5); }
    else if (n == "pictures") { RR(3.5, 5, 17, 14, 2); poly({{4, 17}, {9, 11.5}, {13, 15.5}, {15.5, 13}, {20, 17.5}}); dot(15.5, 9, 1.3); }
    else if (n == "music") { L(9, 17.5, 9, 5.5); L(9, 5.5, 18.5, 4); L(18.5, 4, 18.5, 15.5); p->drawEllipse(QPointF(7, 17.5), 2.2, 2.2); p->drawEllipse(QPointF(16.5, 15.5), 2.2, 2.2); }
    else if (n == "video") { RR(3.5, 5, 17, 14, 2); poly({{10, 9}, {15, 12}, {10, 15}, {10, 9}}); }
    else if (n == "drive") { RR(3.5, 8, 17, 9, 2.5); dot(16.5, 12.5, 1.1); L(6.5, 12.5, 11, 12.5); }
    else if (n == "usb") { RR(8, 3.5, 8, 10, 1.5); L(10.5, 6, 10.5, 8); L(13.5, 6, 13.5, 8); L(12, 13.5, 12, 20.5); }
    else if (n == "network") { RR(3.5, 4.5, 17, 10, 2); L(12, 14.5, 12, 18); L(7, 19.5, 17, 19.5); }
    else if (n == "eject") { poly({{5, 14}, {12, 6}, {19, 14}, {5, 14}}); L(5, 18.5, 19, 18.5); }
    else if (n == "star") { poly({{12, 3.8}, {14.4, 9.2}, {20.2, 9.7}, {15.8, 13.6}, {17.2, 19.4}, {12, 16.3}, {6.8, 19.4}, {8.2, 13.6}, {3.8, 9.7}, {9.6, 9.2}, {12, 3.8}}); }
    else if (n == "pin") { poly({{9, 4}, {15, 4}, {14, 10}, {17.5, 13}, {6.5, 13}, {10, 10}, {9, 4}}); L(12, 13, 12, 20); }
    else if (n == "recent") { p->drawEllipse(QPointF(12, 12), 8, 8); poly({{12, 7}, {12, 12}, {15.5, 14}}); }
    else if (n == "folder") { poly({{3.5, 7}, {3.5, 18.5}, {20.5, 18.5}, {20.5, 8.5}, {11, 8.5}, {9.5, 6}, {3.5, 6}, {3.5, 7}}); }
    else if (n == "terminal") { RR(3.5, 5, 17, 14, 2); poly({{7, 10}, {10, 12.5}, {7, 15}}); L(12, 15, 16, 15); }
    else if (n == "undo") { poly({{9, 6}, {4.5, 10.5}, {9, 15}}); p->drawArc(QRectF(5, 7, 14, 11), 90 * 16, -180 * 16); L(5, 10.5, 12, 10.5); }
    else if (n == "redo") { poly({{15, 6}, {19.5, 10.5}, {15, 15}}); p->drawArc(QRectF(5, 7, 14, 11), 90 * 16, 180 * 16); L(19, 10.5, 12, 10.5); }
    else if (n == "archive") { RR(4, 4, 16, 16, 2); L(12, 4, 12, 14); L(10.5, 7, 13.5, 7); L(10.5, 10, 13.5, 10); RR(10, 13.5, 4, 3.5, 1); }
    else if (n == "props") { RR(4, 4, 16, 16, 3); L(12, 11, 12, 17); dot(12, 7.8, 1.1); }
    else if (n == "window") { RR(3.5, 5, 17, 14, 2); L(3.5, 9, 20.5, 9); }
    else if (n == "tab") { RR(3.5, 7, 17, 12, 2); L(8, 7, 8, 4.5); L(8, 4.5, 14, 4.5); L(14, 4.5, 14, 7); }
    else if (n == "link") { RR(3.5, 9.5, 9, 5, 2.5); RR(11.5, 9.5, 9, 5, 2.5); }
    else if (n == "restore") { poly({{9, 6}, {4.5, 10.5}, {9, 15}}); L(5, 10.5, 15, 10.5); p->drawArc(QRectF(10, 10.5, 9, 8), 90 * 16, -180 * 16); }
    else if (n == "split") { RR(3.5, 4.5, 17, 15, 2.5); L(12, 4.5, 12, 19.5); }
    else { RR(4, 4, 16, 16, 3); }
}
QIcon glyphIcon(const QString &name) {
    return QIcon(new DrawnIconEngine([name](QPainter *p, const QRectF &r, QIcon::Mode m) {
        QColor c = T.text; if (m == QIcon::Disabled) c = T.sub, c.setAlpha(120);
        drawGlyph(p, r, name, c); }));
}
QIcon glyphIconColor(const QString &name, QColor col) {
    return QIcon(new DrawnIconEngine([name, col](QPainter *p, const QRectF &r, QIcon::Mode m) {
        QColor c = col; if (m == QIcon::Disabled) c.setAlpha(100);
        drawGlyph(p, r, name, c); }));
}

// ---------------- colourful file-type icons ----------------
static void paintFolder(QPainter *p, const QRectF &r, QIcon::Mode) {
    qreal s = qMin(r.width(), r.height());
    QRectF b(r.center().x() - s / 2, r.center().y() - s / 2, s, s);
    auto X = [&](qreal v) { return b.left() + v * s / 100; };
    auto Y = [&](qreal v) { return b.top() + v * s / 100; };
    auto W = [&](qreal v) { return v * s / 100; };
    p->setPen(Qt::NoPen);
    QPainterPath back; back.addRoundedRect(QRectF(X(5), Y(16), W(90), W(70)), W(7), W(7));
    back.addRoundedRect(QRectF(X(5), Y(11), W(38), W(18)), W(6), W(6));
    p->setBrush(QColor("#E5A117")); p->drawPath(back.simplified());
    // paper edge
    p->setBrush(QColor("#FBFBFB")); p->drawRoundedRect(QRectF(X(11), Y(25), W(78), W(40)), W(3), W(3));
    QPainterPath front; front.addRoundedRect(QRectF(X(5), Y(32), W(90), W(54)), W(7), W(7));
    p->setBrush(QColor("#FFC93C")); p->drawPath(front);
    p->setBrush(QColor("#FFD866")); p->drawRoundedRect(QRectF(X(5), Y(32), W(90), W(22)), W(7), W(7));
    p->setBrush(QColor("#FFC93C")); p->drawRect(QRectF(X(5), Y(44), W(90), W(12)));
}
QIcon folderIcon() {
    static QIcon ic(new DrawnIconEngine([](QPainter *p, const QRectF &r, QIcon::Mode m) { paintFolder(p, r, m); }));
    return ic;
}
QString categoryOf(const QString &sfx) {
    static const QHash<QString, QString> m = [] {
        QHash<QString, QString> h;
        for (auto s : {"jpg","jpeg","png","gif","webp","bmp","svg","tif","tiff","ico","heic","heif","avif","psd","ai","xcf"}) h[s] = "image";
        for (auto s : {"mp4","mkv","mov","avi","webm","wmv","flv","m4v","mpg","mpeg"}) h[s] = "video";
        for (auto s : {"mp3","wav","flac","ogg","m4a","aac","opus","wma"}) h[s] = "audio";
        for (auto s : {"pdf","doc","docx","odt","rtf","xls","xlsx","ods","ppt","pptx","odp","indd","epub","csv"}) h[s] = "doc";
        for (auto s : {"zip","tar","gz","xz","bz2","7z","rar","zst","tgz","deb","rpm","iso","dmg","appimage"}) h[s] = "archive";
        for (auto s : {"c","cpp","h","hpp","py","js","ts","java","rs","go","sh","json","xml","html","css","yml","yaml","toml","cmake","qml","php","rb","lua","sql"}) h[s] = "code";
        for (auto s : {"txt","md","log","ini","conf","cfg"}) h[s] = "text";
        return h; }();
    return m.value(sfx.toLower(), "other");
}
bool isThumbable(const QString &s) {
    QString c = categoryOf(s);
    return c == "image" || c == "video" || s.toLower() == "pdf";
}
static QColor badgeColor(const QString &sfx) {
    static const QHash<QString, QColor> m = {
        {"pdf", "#D93025"}, {"doc", "#2B579A"}, {"docx", "#2B579A"}, {"odt", "#2B579A"}, {"rtf", "#2B579A"},
        {"xls", "#217346"}, {"xlsx", "#217346"}, {"ods", "#217346"}, {"csv", "#217346"},
        {"ppt", "#D24726"}, {"pptx", "#D24726"}, {"odp", "#D24726"}, {"ai", "#FF7C00"}, {"psd", "#001E36"}, {"indd", "#49021F"}};
    if (m.contains(sfx)) return m[sfx];
    QString c = categoryOf(sfx);
    if (c == "image") return "#8E44AD"; if (c == "video") return "#6D4AE0"; if (c == "audio") return "#E0457B";
    if (c == "archive") return "#C98A0B"; if (c == "code") return "#12877F"; if (c == "text") return "#6B7280";
    return "#7A8794";
}
static void paintFile(QPainter *p, const QRectF &r, const QString &sfx, bool link) {
    qreal s = qMin(r.width(), r.height());
    QRectF b(r.center().x() - s / 2, r.center().y() - s / 2, s, s);
    auto X = [&](qreal v) { return b.left() + v * s / 100; };
    auto Y = [&](qreal v) { return b.top() + v * s / 100; };
    auto W = [&](qreal v) { return v * s / 100; };
    QPainterPath pg; pg.moveTo(X(20), Y(6)); pg.lineTo(X(62), Y(6)); pg.lineTo(X(82), Y(26)); pg.lineTo(X(82), Y(94)); pg.lineTo(X(20), Y(94)); pg.closeSubpath();
    p->setPen(QPen(QColor("#B8BEC6"), qMax(0.8, W(2)))); p->setBrush(QColor("#F7F8FA")); p->drawPath(pg);
    QPainterPath fold; fold.moveTo(X(62), Y(6)); fold.lineTo(X(62), Y(26)); fold.lineTo(X(82), Y(26)); fold.closeSubpath();
    p->setBrush(QColor("#DDE1E6")); p->drawPath(fold);
    QColor bc = badgeColor(sfx.toLower());
    if (s >= 30 && !sfx.isEmpty()) {
        QRectF br(X(8), Y(52), W(62), W(30));
        p->setPen(Qt::NoPen); p->setBrush(bc); p->drawRoundedRect(br, W(5), W(5));
        QString t = sfx.left(4).toUpper();
        QFont f; f.setBold(true); f.setPixelSize(qMax(6, int(W(t.size() > 3 ? 15 : 18)))); p->setFont(f); p->setPen(Qt::white);
        p->drawText(br, Qt::AlignCenter, t);
    } else {
        p->setPen(Qt::NoPen); p->setBrush(bc); p->drawRoundedRect(QRectF(X(8), Y(56), W(50), W(24)), W(4), W(4));
    }
    if (link) { p->setBrush(QColor("#0078D4")); p->setPen(QPen(Qt::white, qMax(0.8, W(2)))); p->drawEllipse(QRectF(X(66), Y(66), W(28), W(28)));
        p->drawLine(QPointF(X(73), Y(87)), QPointF(X(87), Y(73))); p->drawLine(QPointF(X(78), Y(73)), QPointF(X(87), Y(73))); p->drawLine(QPointF(X(87), Y(73)), QPointF(X(87), Y(82))); }
}
QIcon fileIcon(const QString &suffix, bool isLink) {
    static QHash<QString, QIcon> cache;
    QString k = suffix.toLower() + (isLink ? "!l" : "");
    auto it = cache.find(k);
    if (it != cache.end()) return *it;
    QString sfx = suffix.toLower();
    QIcon ic(new DrawnIconEngine([sfx, isLink](QPainter *p, const QRectF &r, QIcon::Mode) { paintFile(p, r, sfx, isLink); }));
    cache.insert(k, ic); return ic;
}
QIcon driveIcon(bool removable) { return glyphIcon(removable ? "usb" : "drive"); }

// ---------------- thumbnails ----------------
Thumbs &Thumbs::inst() { static Thumbs t; return t; }
Thumbs::Thumbs() { pool.setMaxThreadCount(qMax(2, QThread::idealThreadCount() / 2)); }

static QString thumbCacheDir() {
    QString d = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/thumbs";
    QDir().mkpath(d); return d;
}
static QImage makeThumb(const QString &path, const QString &sfx, int sz) {
    QString cat = categoryOf(sfx);
    QImage img;
    if (cat == "image" && sfx.toLower() != "psd" && sfx.toLower() != "ai") {
        QImageReader rd(path); rd.setAutoTransform(true);
        QSize os = rd.size();
        if (os.isValid() && (os.width() > sz || os.height() > sz)) { os.scale(sz, sz, Qt::KeepAspectRatio); rd.setScaledSize(os); }
        img = rd.read();
    }
    if (img.isNull()) {  // XDG thumbnails created by other file managers
        QString uri = QUrl::fromLocalFile(path).toEncoded();
        QString h = QString::fromLatin1(QCryptographicHash::hash(uri.toUtf8(), QCryptographicHash::Md5).toHex());
        QString base = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + "/thumbnails/";
        for (auto d : {"xlarge", "large", "normal"}) { QImage t(base + d + "/" + h + ".png"); if (!t.isNull()) { img = t; break; } }
    }
    auto runTool = [&](const QString &prog, const QStringList &args, const QString &out) {
        if (QStandardPaths::findExecutable(prog).isEmpty()) return QImage();
        QProcess pr; pr.start(prog, args); if (!pr.waitForFinished(8000)) { pr.kill(); return QImage(); }
        QImage t(out); QFile::remove(out); return t; };
    if (img.isNull() && cat == "video") {
        QString out = QDir::temp().filePath(QString("exp-th-%1.png").arg(QUuid::createUuid().toString(QUuid::Id128)));
        img = runTool("ffmpegthumbnailer", {"-i", path, "-o", out, "-s", QString::number(sz), "-q", "6"}, out);
    }
    if (img.isNull() && sfx.toLower() == "pdf") {
        QString out = QDir::temp().filePath(QString("exp-th-%1").arg(QUuid::createUuid().toString(QUuid::Id128)));
        QImage t = runTool("pdftoppm", {"-png", "-f", "1", "-l", "1", "-singlefile", "-scale-to", QString::number(sz), path, out}, out + ".png");
        img = t;
    }
    if (img.isNull()) return img;
    if (img.width() > sz || img.height() > sz) img = img.scaled(sz, sz, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    return img;
}
QIcon Thumbs::get(const Entry &e) {
    if (e.isDir || !isThumbable(e.suffix)) return QIcon();
    QString key = e.path + "|" + QString::number(e.mtime.toSecsSinceEpoch()) + "|" + QString::number(e.size);
    auto it = cache.find(key);
    if (it != cache.end()) return it->isNull() ? QIcon() : QIcon(*it);
    if (pending.contains(key)) return QIcon();
    pending.insert(key);
    QString path = e.path, sfx = e.suffix; int sz = T.thumbSize;
    auto *self = this;
    pool.start([=]() {
        QString hash = QString::fromLatin1(QCryptographicHash::hash(key.toUtf8(), QCryptographicHash::Sha1).toHex());
        QString cf = thumbCacheDir() + "/" + QString::number(sz) + "_" + hash + ".png";
        QImage img(cf);
        if (img.isNull()) { img = makeThumb(path, sfx, sz); if (!img.isNull()) img.save(cf, "PNG"); }
        QMetaObject::invokeMethod(self, [=]() {
            self->pending.remove(key);
            self->cache.insert(key, QPixmap::fromImage(img));
            if (self->cache.size() > 4000) { auto i = self->cache.begin(); self->cache.erase(i); }
            if (!img.isNull()) emit self->ready(path);
        }, Qt::QueuedConnection);
    });
    return QIcon();
}

bool isSandboxMount(const QString &root) {
    if (!qEnvironmentVariableIsSet("FLATPAK_ID")) return false;
    for (const char *p : {"/run/host", "/run/flatpak", "/run/gvfs", "/app", "/usr", "/etc", "/var", "/lib", "/lib64", "/bin", "/sbin"})
        if (root == QLatin1String(p) || root.startsWith(QLatin1String(p) + "/")) return true;
    return false;
}
