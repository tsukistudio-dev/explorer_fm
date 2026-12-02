#include "dirmodel.h"
#ifndef Q_OS_WIN
#include <pwd.h>
#endif
#include <sys/stat.h>

static QString permString(QFileDevice::Permissions p) {
    QString s;
    const QFileDevice::Permission f[] = {QFileDevice::ReadOwner, QFileDevice::WriteOwner, QFileDevice::ExeOwner, QFileDevice::ReadGroup, QFileDevice::WriteGroup, QFileDevice::ExeGroup, QFileDevice::ReadOther, QFileDevice::WriteOther, QFileDevice::ExeOther};
    const char *c = "rwxrwxrwx";
    for (int i = 0; i < 9; ++i) s += (p & f[i]) ? c[i] : '-';
    return s;
}
Entry makeEntry(const QFileInfo &fi, QMimeDatabase &db, QHash<uint, QString> &owners) {
    Entry e; e.name = fi.fileName(); e.path = fi.absoluteFilePath(); e.isLink = fi.isSymLink();
    e.isDir = fi.isDir(); e.hidden = e.name.startsWith('.');
    e.suffix = e.isDir ? QString() : fi.suffix();
    e.mtime = fi.lastModified(); e.ctime = fi.birthTime();
    e.size = e.isDir ? 0 : fi.size();
    e.perms = permString(fi.permissions());
#ifdef Q_OS_WIN
    (void)owners; e.owner = fi.owner();
#else
    uint uid = fi.ownerId();
    if (!owners.contains(uid)) { auto *pw = getpwuid(uid); owners[uid] = pw ? QString::fromLocal8Bit(pw->pw_name) : QString::number(uid); }
    e.owner = owners[uid];
#endif
    if (e.isDir) e.type = QObject::tr("File folder");
    else {
        auto mt = db.mimeTypeForFile(fi, QMimeDatabase::MatchExtension);
        e.type = (!e.suffix.isEmpty() && mt.isDefault()) ? e.suffix.toUpper() + QObject::tr(" File") : mt.comment();
        if (e.type.isEmpty()) e.type = QObject::tr("File");
    }
    return e;
}
static QVector<Entry> scanDirectory(const QString &path, bool hidden) {
    QVector<Entry> out; QMimeDatabase db; QHash<uint, QString> owners;
    QDir::Filters f = QDir::AllEntries | QDir::NoDotAndDotDot | QDir::System;
    if (hidden) f |= QDir::Hidden;
    QDirIterator it(path, f);
    while (it.hasNext()) { it.next(); out.push_back(makeEntry(it.fileInfo(), db, owners)); }
    return out;
}

DirModel::DirModel(QObject *p) : QAbstractTableModel(p) {
    m_coll.setNumericMode(true); m_coll.setCaseSensitivity(Qt::CaseInsensitive);
    m_debounce.setSingleShot(true); m_debounce.setInterval(150);
    connect(&m_debounce, &QTimer::timeout, this, &DirModel::refresh);
    connect(&m_watch, &QFileSystemWatcher::directoryChanged, this, [this] { m_debounce.start(); });
    connect(&Thumbs::inst(), &Thumbs::ready, this, [this](const QString &path) {
        int r = m_index.value(path, -1); if (r >= 0) emit dataChanged(index(r, 0), index(r, 0), {Qt::DecorationRole}); });
}
void DirModel::reindex() { m_index.clear(); for (int i = 0; i < m_rows.size(); ++i) m_index[m_rows[i].path] = i; }

void DirModel::setRoot(const QString &path) {
    if (!m_watch.directories().isEmpty()) m_watch.removePaths(m_watch.directories());
    m_root = path; m_results = false; m_virtual = false; ++m_gen;
    beginResetModel(); m_all.clear(); m_rows.clear(); m_index.clear(); endResetModel();
    m_watch.addPath(path);
    startScan(true);
}
void DirModel::refresh() {
    if (m_results || m_virtual || m_root.isEmpty()) return;
    if (!QFileInfo(m_root).isDir()) { emit rootGone(); return; }
    if (!m_watch.directories().contains(m_root)) m_watch.addPath(m_root);
    startScan(false);
}
void DirModel::startScan(bool full) {
    int gen = ++m_gen; m_loading = true; emit loadedChanged();
    QString root = m_root; bool hid = m_hidden;
    auto *w = new QFutureWatcher<QVector<Entry>>(this);
    connect(w, &QFutureWatcherBase::finished, this, [=]() {
        if (gen == m_gen) { m_loading = false; applyNew(w->result(), full); }
        w->deleteLater(); });
    w->setFuture(QtConcurrent::run([=]() { return scanDirectory(root, hid); }));
}
bool DirModel::passes(const Entry &e) const {
    if (!m_hidden && e.hidden) return false;
    if (!m_nameFilter.isEmpty() && !e.name.contains(m_nameFilter, Qt::CaseInsensitive)) return false;
    if (m_cat.isEmpty()) return true;
    if (m_cat == "folders") return e.isDir;
    if (e.isDir) return true;           // keep navigable folders visible when filtering by type
    return categoryOf(e.suffix) == m_cat;
}
QPair<int, QString> DirModel::groupOf(const Entry &e, int g) {
    switch (g) {
    case GName: { QChar c = e.name.isEmpty() ? QChar('#') : e.name[0].toUpper(); if (c.isDigit()) return {0, "0-9"}; if (!c.isLetter()) return {1, "#"}; return {2, QString(c)}; }
    case GType: return {0, e.isDir ? QObject::tr("File folder") : (e.type.isEmpty() ? QObject::tr("File") : e.type)};
    case GDate: {
        QDate d = e.mtime.date(), t = QDate::currentDate(); qint64 days = d.daysTo(t);
        if (days <= 0) return {0, QObject::tr("Today")}; if (days == 1) return {1, QObject::tr("Yesterday")};
        if (d.weekNumber() == t.weekNumber() && d.year() == t.year()) return {2, QObject::tr("Earlier this week")};
        if (days < 14) return {3, QObject::tr("Last week")}; if (d.month() == t.month() && d.year() == t.year()) return {4, QObject::tr("Earlier this month")};
        if (d.year() == t.year()) return {5, QObject::tr("Earlier this year")}; return {6, QObject::tr("A long time ago")}; }
    case GSize: {
        if (e.isDir) return {0, QObject::tr("Folder")}; qint64 z = e.size;
        if (z == 0) return {1, QObject::tr("Empty (0 KB)")}; if (z < 16 * 1024) return {2, QObject::tr("Tiny (0 - 16 KB)")}; if (z < (1 << 20)) return {3, QObject::tr("Small (16 KB - 1 MB)")};
        if (z < 128 << 20) return {4, QObject::tr("Medium (1 - 128 MB)")}; if (z < (1LL << 30)) return {5, QObject::tr("Large (128 MB - 1 GB)")}; return {6, QObject::tr("Huge (over 1 GB)")}; }
    }
    return {0, QString()};
}
void DirModel::setGroup(int g) { if (g == m_group) return; m_group = g; rebuild(true); }
bool DirModel::lessThan(const Entry &a, const Entry &b) const {
    if (m_group != GNone) {
        auto ga = groupOf(a, m_group), gb = groupOf(b, m_group);
        if (ga.first != gb.first) return m_sortOrder == Qt::AscendingOrder ? ga.first < gb.first : ga.first > gb.first;
        int gc = m_coll.compare(ga.second, gb.second);
        if (gc != 0) return m_sortOrder == Qt::AscendingOrder ? gc < 0 : gc > 0;
    } else if (a.isDir != b.isDir) return a.isDir;
    int c = 0;
    switch (m_sortCol) {
    case CModified: c = a.mtime < b.mtime ? -1 : (a.mtime > b.mtime ? 1 : 0); break;
    case CCreated: c = a.ctime < b.ctime ? -1 : (a.ctime > b.ctime ? 1 : 0); break;
    case CType: c = m_coll.compare(a.type, b.type); break;
    case CSize: c = a.size < b.size ? -1 : (a.size > b.size ? 1 : 0); break;
    case CPerms: c = a.perms.compare(b.perms); break;
    case COwner: c = m_coll.compare(a.owner, b.owner); break;
    case CLocation: c = m_coll.compare(QFileInfo(a.path).path(), QFileInfo(b.path).path()); break;
    default: break;
    }
    if (c == 0) c = m_coll.compare(a.name, b.name);
    if (c == 0) c = a.path.compare(b.path);
    return m_sortOrder == Qt::AscendingOrder ? c < 0 : c > 0;
}
void DirModel::applyNew(QVector<Entry> raw, bool full) {
    m_all = std::move(raw); rebuild(full);
    emit loadedChanged();
}
void DirModel::rebuild(bool full) {
    QVector<Entry> nv; nv.reserve(m_all.size());
    for (const auto &e : m_all) if (passes(e)) nv.push_back(e);
    auto cmp = [this](const Entry &a, const Entry &b) { return lessThan(a, b); };
    std::sort(nv.begin(), nv.end(), cmp);
    if (full || m_rows.isEmpty()) {
        beginResetModel(); m_rows = nv; reindex(); endResetModel(); return;
    }
    QHash<QString, int> newIdx; for (int i = 0; i < nv.size(); ++i) newIdx[nv[i].path] = i;
    for (int i = m_rows.size() - 1; i >= 0; --i)
        if (!newIdx.contains(m_rows[i].path)) { beginRemoveRows({}, i, i); m_rows.remove(i); endRemoveRows(); }
    reindex();
    bool changed = false;
    for (int i = 0; i < m_rows.size(); ++i) {
        const Entry &n = nv[newIdx[m_rows[i].path]];
        if (n.size != m_rows[i].size || n.mtime != m_rows[i].mtime || n.perms != m_rows[i].perms) { m_rows[i] = n; changed = true; emit dataChanged(index(i, 0), index(i, NCols - 1)); }
    }
    for (const auto &n : nv) if (!m_index.contains(n.path)) {
        int pos = std::lower_bound(m_rows.begin(), m_rows.end(), n, cmp) - m_rows.begin();
        beginInsertRows({}, pos, pos); m_rows.insert(pos, n); endInsertRows(); reindex();
    }
    if (changed) resort();
}
void DirModel::resort() {
    emit layoutAboutToBeChanged();
    QModelIndexList old = persistentIndexList(); QVector<QString> oldPaths;
    for (auto &i : old) oldPaths << m_rows[i.row()].path;
    std::stable_sort(m_rows.begin(), m_rows.end(), [this](const Entry &a, const Entry &b) { return lessThan(a, b); });
    reindex();
    QModelIndexList nw; for (int k = 0; k < old.size(); ++k) nw << index(m_index.value(oldPaths[k], 0), old[k].column());
    changePersistentIndexList(old, nw);
    emit layoutChanged();
}
void DirModel::setShowHidden(bool on) { if (m_hidden == on) return; m_hidden = on; if (m_results || m_virtual) rebuild(false); else startScan(false); }
void DirModel::setTypeFilter(const QString &c) { m_cat = c; if (m_results || m_virtual || !m_loading) rebuild(false); }
void DirModel::setNameFilter(const QString &s) { m_nameFilter = s; rebuild(false); }
void DirModel::beginResults() {
    if (!m_watch.directories().isEmpty()) m_watch.removePaths(m_watch.directories());
    ++m_gen; m_results = true; m_virtual = false; beginResetModel(); m_all.clear(); m_rows.clear(); m_index.clear(); endResetModel();
}
void DirModel::appendResults(const QVector<Entry> &v) {
    QVector<Entry> add; for (const auto &e : v) if (passes(e) && !m_index.contains(e.path)) add << e;
    m_all += v;
    if (add.isEmpty()) return;
    // progressive: append in found order, then sort lazily when sorting by non-name? keep insertion sorted
    auto cmp = [this](const Entry &a, const Entry &b) { return lessThan(a, b); };
    std::sort(add.begin(), add.end(), cmp);
    if (m_rows.isEmpty()) { beginInsertRows({}, 0, add.size() - 1); m_rows = add; endInsertRows(); reindex(); return; }
    beginInsertRows({}, m_rows.size(), m_rows.size() + add.size() - 1); m_rows += add; endInsertRows(); reindex();
}
void DirModel::setVirtualList(const QVector<Entry> &v) {
    if (!m_watch.directories().isEmpty()) m_watch.removePaths(m_watch.directories());
    ++m_gen; m_virtual = true; m_results = false; m_all = v; rebuild(true);
}
int DirModel::fileCount() const { int n = 0; for (auto &e : m_rows) if (!e.isDir) ++n; return n; }
int DirModel::dirCount() const { int n = 0; for (auto &e : m_rows) if (e.isDir) ++n; return n; }
QVector<QString> DirModel::allPaths() const { QVector<QString> v; for (auto &e : m_rows) v << e.path; return v; }

QVariant DirModel::data(const QModelIndex &i, int role) const {
    if (!i.isValid() || i.row() >= m_rows.size()) return {};
    const Entry &e = m_rows[i.row()];
    if (role == PathRole) return e.path;
    if (role == IsDirRole) return e.isDir;
    if (role == GroupRole) { if (m_group == GNone) return QString(); auto g = groupOf(e, m_group); if (i.row() > 0 && groupOf(m_rows[i.row() - 1], m_group).second == g.second) return QString(); return g.second; }
    if (role == Qt::DecorationRole && i.column() == CName) {
        if (e.isDir) return folderIcon();
        QIcon th = Thumbs::inst().get(e); if (!th.isNull()) return th;
        return fileIcon(e.suffix, e.isLink);
    }
    if (role == Qt::TextAlignmentRole && i.column() == CSize) return int(Qt::AlignRight | Qt::AlignVCenter);
    if (role == Qt::ToolTipRole && i.column() == CName) return e.path;
    if (role == Qt::DisplayRole || role == Qt::EditRole) {
        switch (i.column()) {
        case CName: return e.name;
        case CModified: return QLocale().toString(e.mtime, "dd/MM/yyyy hh:mm");
        case CType: return e.type;
        case CSize: return e.isDir ? QString() : humanSize(e.size);
        case CCreated: return e.ctime.isValid() ? QLocale().toString(e.ctime, "dd/MM/yyyy hh:mm") : QString();
        case CPerms: return e.perms;
        case COwner: return e.owner;
        case CLocation: return QFileInfo(e.path).path();
        }
    }
    return {};
}
QVariant DirModel::headerData(int s, Qt::Orientation o, int role) const {
    if (o != Qt::Horizontal || role != Qt::DisplayRole) return {};
    static const char *n[] = {"Name", "Date modified", "Type", "Size", "Date created", "Permissions", "Owner", "Location"};
    return tr(n[s]);
}
Qt::ItemFlags DirModel::flags(const QModelIndex &i) const {
    Qt::ItemFlags f = Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsDragEnabled;
    if (!i.isValid()) return f | Qt::ItemIsDropEnabled;
    if (i.column() == CName) f |= Qt::ItemIsEditable;
    if (m_rows[i.row()].isDir) f |= Qt::ItemIsDropEnabled;
    return f;
}
bool DirModel::setData(const QModelIndex &i, const QVariant &v, int role) {
    if (role != Qt::EditRole || i.column() != CName) return false;
    QString nn = v.toString().trimmed();
    if (nn.isEmpty() || nn == m_rows[i.row()].name) return false;
    emit renameRequested(m_rows[i.row()].path, nn);
    return false;   // the real rename happens async, watcher updates the row
}
void DirModel::sort(int col, Qt::SortOrder o) {
    m_sortCol = col; m_sortOrder = o;
    if (m_rows.size() > 1) resort();
}
QMimeData *DirModel::mimeData(const QModelIndexList &idx) const {
    auto *m = new QMimeData; QList<QUrl> urls; QSet<int> seen;
    for (auto &i : idx) if (!seen.contains(i.row())) { seen.insert(i.row()); urls << QUrl::fromLocalFile(m_rows[i.row()].path); }
    m->setUrls(urls); return m;
}
bool DirModel::canDropMimeData(const QMimeData *d, Qt::DropAction, int, int, const QModelIndex &p) const {
    if (!d->hasUrls()) return false;
    if (m_results || m_virtual) return false;
    if (p.isValid() && !m_rows[p.row()].isDir) return false;
    return true;
}
bool DirModel::dropMimeData(const QMimeData *d, Qt::DropAction a, int, int, const QModelIndex &p) {
    if (!canDropMimeData(d, a, 0, 0, p)) return false;
    QString dest = p.isValid() ? m_rows[p.row()].path : m_root;
    QStringList srcs; for (auto &u : d->urls()) if (u.isLocalFile()) srcs << u.toLocalFile();
    if (srcs.isEmpty()) return false;
    emit dropRequested(srcs, dest, a == Qt::CopyAction);
    return true;
}
