#include "fileops.h"
#include <sys/stat.h>
#ifndef Q_OS_WIN
#include <unistd.h>
#endif
#include <QStorageInfo>

struct FileOps::Ctx {
    FileOps *o; qint64 total = 0, done = 0; QElapsedTimer t; QString label; QStringList errors; QStringList created;
    int lastPct = -1; qint64 lastTick = 0;
    void tick(qint64 add) {
        done += add; qint64 now = t.elapsed();
        if (now - lastTick < 120 && done < total) return;
        lastTick = now; double bps = now > 0 ? done * 1000.0 / now : 0;
        int eta = bps > 1 ? int((total - done) / bps) : 0;
        int pct = total ? int(done * 100 / total) : 0;
        QMetaObject::invokeMethod(o, [=]() { emit o->progress(pct, label, bps, eta); }, Qt::QueuedConnection);
    }
    void waitIfPaused() { QMutexLocker l(&o->m_pm); while (o->m_paused && !o->m_cancel) o->m_pc.wait(&o->m_pm, 200); }
};

FileOps::FileOps(QWidget *w) : QObject(w), m_w(w) {}

QString FileOps::uniqueName(const QString &dir, const QString &name, const QString &sep) {
    if (!QFileInfo::exists(dir + "/" + name) && !QFileInfo(dir + "/" + name).isSymLink()) return name;
    QFileInfo fi(name); QString base = fi.completeBaseName(), suf = fi.suffix();
    if (base.isEmpty()) { base = name; suf.clear(); }
    for (int i = 1;; ++i) {
        QString n = base + (i == 1 ? sep : sep + QString(" (%1)").arg(i)) + (suf.isEmpty() ? "" : "." + suf);
        if (!QFileInfo::exists(dir + "/" + n) && !QFileInfo(dir + "/" + n).isSymLink()) return n;
    }
}
bool FileOps::moveAny(const QString &src, const QString &dst, QString *err) {
    if (::rename(src.toLocal8Bit().constData(), dst.toLocal8Bit().constData()) == 0) return true;
    if (errno != EXDEV) { if (err) *err = QString::fromLocal8Bit(strerror(errno)); return false; }
    // cross-device: copy then remove
    QFileInfo fi(src);
    if (fi.isSymLink()) { if (!QFile::link(fi.symLinkTarget(), dst)) return false; return QFile::remove(src); }
    if (fi.isDir()) {
        if (!QDir().mkpath(dst)) return false;
        QDirIterator it(src, QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);
        while (it.hasNext()) { it.next(); if (!moveAny(it.filePath(), dst + "/" + it.fileName(), err)) return false; }
        return QDir().rmdir(src);
    }
    if (!QFile::copy(src, dst)) { if (err) *err = "copy failed"; return false; }
    QFile::setPermissions(dst, fi.permissions());
    return QFile::remove(src);
}

// ---------- trash (freedesktop.org Trash spec, home trash + per-mount .Trash-UID) ----------
static QString encodePath(const QString &p) { return QString::fromLatin1(QUrl::toPercentEncoding(p, "/")); }
QString FileOps::trashOne(const QString &path, QString *err) {
    QFileInfo fi(path);
    QString filesDir = trashFilesDir(), infoDir = trashInfoDir();
    QStorageInfo home(QDir::homePath()), src(fi.absolutePath());
#ifndef Q_OS_WIN
    if (src.rootPath() != home.rootPath()) {
        QString top = src.rootPath(); QString td = top + "/.Trash-" + QString::number(getuid());
        filesDir = td + "/files"; infoDir = td + "/info";
    }
#else
    (void)home; (void)src;
#endif
    if (!QDir().mkpath(filesDir) || !QDir().mkpath(infoDir)) { if (err) *err = "Cannot create trash directory on this volume"; return {}; }
    QString name = uniqueName(filesDir, fi.fileName(), "");
    if (name == fi.fileName() && QFileInfo::exists(infoDir + "/" + name + ".trashinfo")) name = uniqueName(filesDir, fi.fileName() + " ", "");
    // unique by file *and* info
    int n = 1; QString base = name;
    while (QFileInfo::exists(filesDir + "/" + name) || QFileInfo(filesDir + "/" + name).isSymLink() || QFileInfo::exists(infoDir + "/" + name + ".trashinfo"))
        name = base + QString(" %1").arg(++n);
    QFile inf(infoDir + "/" + name + ".trashinfo");
    if (!inf.open(QIODevice::WriteOnly)) { if (err) *err = "Cannot write trash info"; return {}; }
    inf.write(("[Trash Info]\nPath=" + encodePath(fi.absoluteFilePath()) + "\nDeletionDate=" + QDateTime::currentDateTime().toString("yyyy-MM-ddThh:mm:ss") + "\n").toUtf8());
    inf.close();
    QString dst = filesDir + "/" + name;
    if (!moveAny(path, dst, err)) { QFile::remove(inf.fileName()); return {}; }
    return dst;
}
bool FileOps::restoreOne(const QString &trashed, QString *restoredTo) {
    QFileInfo fi(trashed);
    QString infoFile = fi.absolutePath() + "/../info/" + fi.fileName() + ".trashinfo";
    infoFile = QDir::cleanPath(infoFile);
    QFile f(infoFile); if (!f.open(QIODevice::ReadOnly)) return false;
    QString orig;
    for (auto &l : QString::fromUtf8(f.readAll()).split('\n')) if (l.startsWith("Path=")) orig = QUrl::fromPercentEncoding(l.mid(5).toUtf8());
    f.close();
    if (orig.isEmpty()) return false;
    if (!QDir::isAbsolutePath(orig)) orig = QDir::cleanPath(fi.absolutePath() + "/../../../" + orig);
    QDir().mkpath(QFileInfo(orig).absolutePath());
    QString dest = orig;
    if (QFileInfo::exists(dest) || QFileInfo(dest).isSymLink()) dest = QFileInfo(orig).absolutePath() + "/" + uniqueName(QFileInfo(orig).absolutePath(), QFileInfo(orig).fileName(), " (restored)");
    if (!moveAny(trashed, dest)) return false;
    QFile::remove(infoFile);
    if (restoredTo) *restoredTo = dest;
    return true;
}

// ---------- queue ----------
void FileOps::enqueue(const QString &label, std::function<void(Ctx &)> job) {
    m_queue.enqueue({label, job}); if (!m_running) runNext();
}
void FileOps::runNext() {
    if (m_queue.isEmpty()) { m_running = false; return; }
    m_running = true; m_cancel = false; m_paused = false; m_applyAll = -1;
    Job j = m_queue.dequeue();
    emit started(j.label);
    auto *w = new QFutureWatcher<void>(this);
    auto *ctx = new Ctx{this}; ctx->label = j.label; ctx->t.start();
    connect(w, &QFutureWatcherBase::finished, this, [=]() {
        emit progress(100, j.label, 0, 0);
        if (!ctx->errors.isEmpty()) emit failed(ctx->errors.mid(0, 6).join("\n"));
        if (!ctx->created.isEmpty()) emit createdPaths(ctx->created);
        emit finished(j.label); emit undoStateChanged();
        delete ctx; w->deleteLater(); runNext(); });
    w->setFuture(QtConcurrent::run([=]() { j.fn(*ctx); }));
}
void FileOps::pause(bool on) { m_paused = on; if (!on) m_pc.wakeAll(); }
void FileOps::cancel() { m_cancel = true; m_paused = false; m_pc.wakeAll(); }

FileOps::Resolution FileOps::askConflict(const QString &src, const QString &dst, bool &applyAll) {
    if (m_forced >= 0) return Resolution(m_forced);
    if (m_applyAll >= 0) return Resolution(m_applyAll);
    int res = Cancel; bool all = false;
    QMetaObject::invokeMethod(this, [&]() {
        QFileInfo s(src), d(dst);
        QMessageBox box(m_w); box.setIcon(QMessageBox::Question);
        box.setWindowTitle(tr("Replace or Skip Files"));
        box.setText(tr("The destination already has an item named \"%1\"").arg(d.fileName()));
        box.setInformativeText(tr("Source: %1 (%2, modified %3)\nDestination: %4 (%5, modified %6)")
            .arg(s.absoluteFilePath(), s.isDir() ? tr("folder") : humanSize(s.size()), s.lastModified().toString("dd/MM/yyyy hh:mm"))
            .arg(d.absoluteFilePath(), d.isDir() ? tr("folder") : humanSize(d.size()), d.lastModified().toString("dd/MM/yyyy hh:mm")));
        auto *rep = box.addButton(tr("Replace"), QMessageBox::AcceptRole);
        auto *skip = box.addButton(tr("Skip"), QMessageBox::RejectRole);
        auto *keep = box.addButton(tr("Keep Both"), QMessageBox::ActionRole);
        auto *can = box.addButton(tr("Cancel"), QMessageBox::DestructiveRole);
        auto *cb = new QCheckBox(tr("Apply to all")); box.setCheckBox(cb);
        box.exec(); auto *c = box.clickedButton();
        res = c == rep ? Replace : c == skip ? Skip : c == keep ? KeepBoth : Cancel; all = cb->isChecked();
    }, Qt::BlockingQueuedConnection);
    if (all && res != Cancel) m_applyAll = res;
    applyAll = all; return Resolution(res);
}
qint64 FileOps::totalSize(const QString &p) {
    QFileInfo fi(p); if (fi.isSymLink() || !fi.isDir()) return fi.size() ? fi.size() : 1;
    qint64 t = 1; QDirIterator it(p, QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System, QDirIterator::Subdirectories);
    while (it.hasNext()) { it.next(); QFileInfo f = it.fileInfo(); t += (f.isDir() && !f.isSymLink()) ? 1 : qMax<qint64>(1, f.size()); }
    return t;
}

bool FileOps::copyTree(Ctx &c, const QString &src, const QString &dst, UndoItem &u, bool move) {
    if (m_cancel) return false;
    c.waitIfPaused();
    QFileInfo si(src);
    // never copy a folder into itself
    if (si.isDir() && !si.isSymLink() && (QFileInfo(dst).absoluteFilePath() + "/").startsWith(si.absoluteFilePath() + "/")) {
        c.errors << tr("Cannot copy or move \"%1\" into itself.").arg(si.fileName()); return true; }
    QString target = dst;
    bool exists = QFileInfo::exists(target) || QFileInfo(target).isSymLink();
    if (exists) {
        if (QFileInfo(src).absoluteFilePath() == QFileInfo(target).absoluteFilePath()) {
            if (move) return true;   // moving onto itself: nothing to do
            target = QFileInfo(dst).absolutePath() + "/" + uniqueName(QFileInfo(dst).absolutePath(), QFileInfo(dst).fileName());
        } else {
            bool all; Resolution r = askConflict(src, dst, all);
            if (r == Cancel) { m_cancel = true; return false; }
            if (r == Skip) { c.tick(totalSize(src)); return true; }
            if (r == KeepBoth) target = QFileInfo(dst).absolutePath() + "/" + uniqueName(QFileInfo(dst).absolutePath(), QFileInfo(dst).fileName());
            else if (r == Replace) {
                if (si.isDir() && QFileInfo(target).isDir() && !QFileInfo(target).isSymLink()) {
                    // merge folders: copy children individually
                    QDirIterator it(src, QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);
                    while (it.hasNext()) { it.next(); if (!copyTree(c, it.filePath(), target + "/" + it.fileName(), u, move)) return false; }
                    if (move) QDir().rmdir(src);
                    return true;
                }
                QString err; if (trashOne(target, &err).isEmpty()) { c.errors << tr("Could not replace \"%1\": %2").arg(target, err); return true; }
            }
        }
    }
    if (move) {
        QString err;
        if (::rename(src.toLocal8Bit().constData(), target.toLocal8Bit().constData()) == 0) {
            c.tick(totalSize(target)); u.pairs << qMakePair(src, target); c.created << target; return true; }
        if (errno != EXDEV) { c.errors << tr("Cannot move \"%1\": %2").arg(si.fileName(), QString::fromLocal8Bit(strerror(errno))); return true; }
    }
    if (si.isSymLink()) {
        if (!QFile::link(si.symLinkTarget(), target)) { c.errors << tr("Cannot copy link \"%1\"").arg(si.fileName()); return true; }
        u.pairs << qMakePair(src, target); c.created << target; if (move) QFile::remove(src); c.tick(1); return true;
    }
    if (si.isDir()) {
        if (!QDir().mkpath(target)) { c.errors << tr("Cannot create folder \"%1\"").arg(target); return true; }
        QFile::setPermissions(target, si.permissions() | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
        u.pairs << qMakePair(src, target); c.created << target; c.tick(1);
        bool ok = true;
        QDirIterator it(src, QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);
        UndoItem dummy;   // children are covered by the top-level pair
        while (it.hasNext()) { it.next(); if (!copyTree(c, it.filePath(), target + "/" + it.fileName(), dummy, move)) { ok = false; break; } }
        if (ok && move) QDir().rmdir(src);
        return ok;
    }
    QFile in(src), out(target);
    if (!in.open(QIODevice::ReadOnly)) { c.errors << tr("Cannot read \"%1\"").arg(src); return true; }
    if (!out.open(QIODevice::WriteOnly)) { c.errors << tr("Cannot write \"%1\": %2").arg(target, out.errorString()); return true; }
    QByteArray buf(1 << 20, 0);
    while (!in.atEnd()) {
        if (m_cancel) { out.close(); QFile::remove(target); return false; }
        c.waitIfPaused();
        qint64 n = in.read(buf.data(), buf.size());
        if (n < 0) { c.errors << tr("Read error on \"%1\"").arg(src); out.close(); QFile::remove(target); return true; }
        if (out.write(buf.constData(), n) != n) { c.errors << tr("Write error on \"%1\" (disk full?)").arg(target); out.close(); QFile::remove(target); return true; }
        c.tick(n);
    }
    out.close(); out.setPermissions(si.permissions());
    u.pairs << qMakePair(src, target); c.created << target;
    if (move) QFile::remove(src);
    c.tick(1);
    return true;
}
void FileOps::paste(const QStringList &srcs, const QString &destDir, bool move) {
    QString label = (move ? tr("Moving ") : tr("Copying ")) + (srcs.size() == 1 ? QFileInfo(srcs[0]).fileName() : tr("%1 items").arg(srcs.size()));
    enqueue(label, [=](Ctx &c) {
        for (auto &s : srcs) c.total += totalSize(s);
        UndoItem u{move ? UndoItem::Move : UndoItem::Copy, label, {}};
        for (auto &s : srcs) {
            if (m_cancel) break;
            if (!copyTree(c, s, destDir + "/" + QFileInfo(s).fileName(), u, move)) break;
        }
        if (!u.pairs.isEmpty()) QMetaObject::invokeMethod(this, [=]() { pushUndo(u); }, Qt::QueuedConnection);
    });
}
void FileOps::duplicate(const QStringList &srcs) {
    enqueue(tr("Duplicating"), [=](Ctx &c) {
        for (auto &s : srcs) c.total += totalSize(s);
        UndoItem u{UndoItem::Copy, tr("Duplicate"), {}};
        for (auto &s : srcs) {
            QFileInfo fi(s); QString dst = fi.absolutePath() + "/" + uniqueName(fi.absolutePath(), fi.fileName());
            if (!copyTree(c, s, dst, u, false)) break;
        }
        if (!u.pairs.isEmpty()) QMetaObject::invokeMethod(this, [=]() { pushUndo(u); }, Qt::QueuedConnection);
    });
}
void FileOps::trash(const QStringList &paths) {
    enqueue(tr("Moving to Trash"), [=](Ctx &c) {
        UndoItem u{UndoItem::Trash, tr("Delete"), {}}; c.total = paths.size();
        for (auto &p : paths) {
            QString err; QString t = trashOne(p, &err);
            if (t.isEmpty()) c.errors << tr("Could not move \"%1\" to Trash: %2").arg(QFileInfo(p).fileName(), err);
            else u.pairs << qMakePair(p, t);
            c.tick(1);
        }
        if (!u.pairs.isEmpty()) QMetaObject::invokeMethod(this, [=]() { pushUndo(u); }, Qt::QueuedConnection);
    });
}
static bool removeRecursively(const QString &p) {
    QFileInfo fi(p);
    if (fi.isSymLink() || !fi.isDir()) return QFile::remove(p);
    return QDir(p).removeRecursively();
}
void FileOps::deletePermanently(const QStringList &paths) {
    enqueue(tr("Deleting"), [=](Ctx &c) {
        c.total = paths.size();
        for (auto &p : paths) { if (!removeRecursively(p)) c.errors << tr("Could not delete \"%1\"").arg(QFileInfo(p).fileName());
            // also remove trashinfo when deleting from trash
            if (isInTrash(p)) QFile::remove(trashInfoDir() + "/" + QFileInfo(p).fileName() + ".trashinfo");
            c.tick(1); }
    });
}
void FileOps::emptyTrash() {
    enqueue(tr("Emptying Trash"), [=](Ctx &c) {
        QDir f(trashFilesDir()); auto items = f.entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);
        c.total = items.size();
        for (auto &i : items) { removeRecursively(i.absoluteFilePath()); c.tick(1); }
        for (auto &i : QDir(trashInfoDir()).entryInfoList(QDir::Files | QDir::Hidden)) QFile::remove(i.absoluteFilePath());
    });
}
void FileOps::restoreFromTrash(const QStringList &ps) {
    enqueue(tr("Restoring"), [=](Ctx &c) {
        UndoItem u{UndoItem::Move, tr("Restore"), {}}; c.total = ps.size();
        for (auto &p : ps) { QString to; if (restoreOne(p, &to)) { u.pairs << qMakePair(p, to); c.created << to; } else c.errors << tr("Could not restore \"%1\"").arg(QFileInfo(p).fileName()); c.tick(1); }
    });
}
void FileOps::rename(const QString &path, const QString &newName) {
    QFileInfo fi(path);
    if (newName.contains('/') || newName == "." || newName == "..") { emit failed(tr("The name \"%1\" is not valid.").arg(newName)); return; }
    QString dst = fi.absolutePath() + "/" + newName;
    if (QFileInfo::exists(dst) || QFileInfo(dst).isSymLink()) { emit failed(tr("An item named \"%1\" already exists here. Nothing was renamed.").arg(newName)); return; }
    QString err;
    if (!moveAny(path, dst, &err)) { emit failed(tr("Cannot rename \"%1\": %2").arg(fi.fileName(), err)); return; }
    pushUndo({UndoItem::Move, tr("Rename"), {qMakePair(path, dst)}});
    emit createdPaths({dst});
}
void FileOps::newFolder(const QString &dir, const QString &name) {
    QString n = uniqueName(dir, name.isEmpty() ? tr("New folder") : name, "");
    if (n == (name.isEmpty() ? tr("New folder") : name)) {} else { QString b = name.isEmpty() ? tr("New folder") : name; n = uniqueName(dir, b, ""); int i = 2; while (QFileInfo::exists(dir + "/" + n)) n = b + QString(" (%1)").arg(i++); }
    if (!QDir().mkdir(dir + "/" + n)) { emit failed(tr("Cannot create folder here (permission denied?)")); return; }
    pushUndo({UndoItem::NewFolder, tr("New folder"), {qMakePair(dir + "/" + n, dir + "/" + n)}});
    emit createdPaths({dir + "/" + n});
}
void FileOps::newFile(const QString &dir, const QString &name) {
    QString b = name.isEmpty() ? tr("New file.txt") : name, n = b; int i = 2;
    while (QFileInfo::exists(dir + "/" + n)) { QFileInfo fi(b); n = fi.completeBaseName() + QString(" (%1)").arg(i++) + (fi.suffix().isEmpty() ? "" : "." + fi.suffix()); }
    QFile f(dir + "/" + n);
    if (!f.open(QIODevice::NewOnly)) { emit failed(tr("Cannot create file here: %1").arg(f.errorString())); return; }
    f.close();
    pushUndo({UndoItem::NewFile, tr("New file"), {qMakePair(dir + "/" + n, dir + "/" + n)}});
    emit createdPaths({dir + "/" + n});
}
void FileOps::symlink(const QString &target, const QString &dir) {
    QString n = uniqueName(dir, QFileInfo(target).fileName() + " - link", "");
    if (!QFile::link(target, dir + "/" + n)) { emit failed(tr("Cannot create symbolic link here")); return; }
    pushUndo({UndoItem::Link, tr("Create link"), {qMakePair(target, dir + "/" + n)}});
    emit createdPaths({dir + "/" + n});
}

// ---------- undo / redo ----------
void FileOps::pushUndo(const UndoItem &u) { m_undo.push_back(u); if (m_undo.size() > 100) m_undo.pop_front(); m_redo.clear(); emit undoStateChanged(); }
void FileOps::undo() { if (m_undo.isEmpty() || m_running) return; UndoItem u = m_undo.takeLast(); m_redo.push_back(u); doUndoItem(u, true); emit undoStateChanged(); }
void FileOps::redo() { if (m_redo.isEmpty() || m_running) return; UndoItem u = m_redo.takeLast(); m_undo.push_back(u); doUndoItem(u, false); emit undoStateChanged(); }
void FileOps::doUndoItem(const UndoItem &u, bool rev) {
    enqueue((rev ? tr("Undo: ") : tr("Redo: ")) + u.label, [=](Ctx &c) {
        c.total = u.pairs.size(); QString err;
        for (int k = 0; k < u.pairs.size(); ++k) {
            const auto &pr = u.pairs[k];
            switch (u.kind) {
            case UndoItem::Move:
                if (rev) { if (QFileInfo::exists(pr.first)) c.errors << tr("Cannot undo: \"%1\" already exists").arg(pr.first); else if (!moveAny(pr.second, pr.first, &err)) c.errors << err; }
                else { if (QFileInfo::exists(pr.second)) c.errors << tr("Cannot redo: \"%1\" already exists").arg(pr.second); else if (!moveAny(pr.first, pr.second, &err)) c.errors << err; }
                break;
            case UndoItem::Copy: case UndoItem::NewFolder: case UndoItem::NewFile: case UndoItem::Link: {
                if (rev) { QString t = trashOne(pr.second, &err); if (t.isEmpty()) c.errors << err; }
                else {
                    if (u.kind == UndoItem::NewFolder) QDir().mkpath(pr.second);
                    else if (u.kind == UndoItem::NewFile) { QFile f(pr.second); f.open(QIODevice::WriteOnly); }
                    else if (u.kind == UndoItem::Link) QFile::link(pr.first, pr.second);
                    else { UndoItem d; copyTree(c, pr.first, pr.second, d, false); }
                }
                break; }
            case UndoItem::Trash:
                if (rev) { if (!restoreOne(pr.second)) c.errors << tr("Cannot restore \"%1\" (was it emptied from Trash?)").arg(QFileInfo(pr.first).fileName()); }
                else { QString t = trashOne(pr.first, &err); if (t.isEmpty()) c.errors << err; }
                break;
            }
            c.tick(1);
        }
    });
}
