#include "sidebar.h"
#include <QStorageInfo>
#include <fcntl.h>
#ifndef Q_OS_WIN
#include <unistd.h>
#endif

class SideDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter *p, const QStyleOptionViewItem &o, const QModelIndex &i) const override {
        QString kind = i.data(Sidebar::KindRole).toString();
        if (kind == "header") {
            p->save(); QFont f = o.font; f.setPointSizeF(f.pointSizeF() - 1.5); f.setBold(true); f.setLetterSpacing(QFont::AbsoluteSpacing, 0.8); p->setFont(f); p->setPen(T.sub);
            p->drawText(o.rect.adjusted(8, 6, 0, 0), Qt::AlignLeft | Qt::AlignVCenter, i.data().toString()); p->restore(); return; }
        QStyledItemDelegate::paint(p, o, i);
        if (kind == "drive" && i.data(Sidebar::MountedRole).toBool()) {
            QString path = i.data(Sidebar::PathRole).toString(); QStorageInfo si(path);
            if (si.bytesTotal() > 0) {
                double used = 1.0 - double(si.bytesAvailable()) / si.bytesTotal();
                QRect b(o.rect.left() + 34, o.rect.bottom() - 5, o.rect.width() - 44, 3);
                p->save(); p->setPen(Qt::NoPen); p->setBrush(T.hover.lighter(180)); QColor bg = T.sub; bg.setAlpha(60); p->setBrush(bg); p->drawRoundedRect(b, 1.5, 1.5);
                p->setBrush(used > 0.9 ? QColor("#C42B1C") : T.accent); p->drawRoundedRect(QRect(b.left(), b.top(), int(b.width() * used), b.height()), 1.5, 1.5); p->restore();
            }
        }
    }
    QSize sizeHint(const QStyleOptionViewItem &o, const QModelIndex &i) const override {
        QSize s = QStyledItemDelegate::sizeHint(o, i);
        if (i.data(Sidebar::KindRole).toString() == "header") return QSize(s.width(), 28);
        if (i.data(Sidebar::KindRole).toString() == "drive") return QSize(s.width(), qMax(s.height(), 34));
        return QSize(s.width(), qMax(s.height(), T.density ? 32 : 28));
    }
};

Sidebar::Sidebar(QWidget *p) : QTreeWidget(p) {
    setObjectName("sidebar"); setHeaderHidden(true); setIndentation(14); setIconSize(QSize(16, 16)); setFrameShape(QFrame::NoFrame);
    setAnimated(false); setExpandsOnDoubleClick(false); setEditTriggers(NoEditTriggers); setContextMenuPolicy(Qt::CustomContextMenu);
    setItemDelegate(new SideDelegate(this)); setVerticalScrollMode(ScrollPerPixel);
    setDragDropMode(QAbstractItemView::DragDrop); setAcceptDrops(true); setDropIndicatorShown(true);
    m_pinned = QSettings().value("pinned").toStringList();
    if (!QSettings().contains("pinned")) m_pinned.clear();
    connect(this, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem *it, int) {
        QString k = it->data(0, KindRole).toString(); if (k == "header") return;
        QString path = it->data(0, PathRole).toString();
        if (k == "drive" && !it->data(0, MountedRole).toBool()) { emit contextRequested(it, QCursor::pos()); return; }
        if (!path.isEmpty()) emit navigateTo(path); });
    connect(this, &QTreeWidget::itemExpanded, this, [this](QTreeWidgetItem *it) { if (it->childCount() == 1 && it->child(0)->data(0, KindRole).toString() == "placeholder") { delete it->takeChild(0); addDirChildren(it); } });
    connect(this, &QTreeWidget::customContextMenuRequested, this, [this](const QPoint &pt) { auto *it = itemAt(pt); if (it && it->data(0, KindRole).toString() != "header") emit contextRequested(it, viewport()->mapToGlobal(pt)); });
    m_remount.setSingleShot(true); m_remount.setInterval(400); connect(&m_remount, &QTimer::timeout, this, [this] { rebuild(); });
    m_mountFd = ::open("/proc/self/mountinfo", O_RDONLY);
    if (m_mountFd >= 0) { m_mountWatch = new QSocketNotifier(m_mountFd, QSocketNotifier::Exception, this); connect(m_mountWatch, &QSocketNotifier::activated, this, [this] { m_remount.start(); }); }
}
QTreeWidgetItem *Sidebar::mk(QTreeWidgetItem *parent, const QString &label, const QString &path, const QIcon &ic, const QString &kind) {
    auto *it = parent ? new QTreeWidgetItem(parent) : new QTreeWidgetItem(this);
    it->setText(0, label); it->setIcon(0, ic); it->setData(0, PathRole, path); it->setData(0, KindRole, kind);
    it->setToolTip(0, path.contains("://") ? label : path); return it;
}
void Sidebar::header(const QString &label) { auto *it = new QTreeWidgetItem(this); it->setText(0, label.toUpper()); it->setData(0, KindRole, "header"); it->setFlags(Qt::ItemIsEnabled); }
void Sidebar::addDirChildren(QTreeWidgetItem *it) {
    QString path = it->data(0, PathRole).toString(); QDir d(path);
    for (auto &s : d.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::IgnoreCase | QDir::LocaleAware)) {
        auto *c = mk(it, s, d.absoluteFilePath(s), folderIcon(), "tree"); c->setData(0, DeviceRole, QString());
        if (!QDir(d.absoluteFilePath(s)).entryList(QDir::Dirs | QDir::NoDotAndDotDot).isEmpty()) mk(c, "", "", QIcon(), "placeholder");
    }
}
void Sidebar::pin(const QString &p) { if (!m_pinned.contains(p)) { m_pinned << p; QSettings().setValue("pinned", m_pinned); rebuild(); emit pinsChanged(); } }
void Sidebar::unpin(const QString &p) { if (m_pinned.removeAll(p)) { QSettings().setValue("pinned", m_pinned); rebuild(); emit pinsChanged(); } }

void Sidebar::rebuild() {
    QString cur; if (currentItem()) cur = currentItem()->data(0, PathRole).toString();
    QSet<QString> expanded; for (auto *it : findItems("*", Qt::MatchWildcard | Qt::MatchRecursive)) if (it->isExpanded()) expanded << it->data(0, PathRole).toString();
    clear(); m_pinHeader = nullptr;
    QString home = QDir::homePath();
    auto *h = mk(nullptr, tr("Home"), home, glyphIcon("home"), "home");
    struct D { QStandardPaths::StandardLocation l; const char *icon; const char *name; };
    for (D d : {D{QStandardPaths::DesktopLocation, "desktop", "Desktop"}, D{QStandardPaths::DownloadLocation, "download", "Downloads"}, D{QStandardPaths::DocumentsLocation, "document", "Documents"},
                D{QStandardPaths::PicturesLocation, "pictures", "Pictures"}, D{QStandardPaths::MusicLocation, "music", "Music"}, D{QStandardPaths::MoviesLocation, "video", "Videos"}}) {
        QString p = QStandardPaths::writableLocation(d.l); if (p.isEmpty() || p == home || !QFileInfo(p).isDir()) continue;
        auto *c = mk(h, QFileInfo(p).fileName(), p, glyphIcon(d.icon), "quick");
        if (!QDir(p).entryList(QDir::Dirs | QDir::NoDotAndDotDot).isEmpty()) mk(c, "", "", QIcon(), "placeholder");
    }
    h->setExpanded(true);
    if (!hiddenSections.contains("recent")) mk(nullptr, tr("Recent"), "recent://", glyphIcon("recent"), "recent");
    if (!hiddenSections.contains("pinned")) {
        header(tr("Pinned"));
        for (auto &p : m_pinned) { if (!QFileInfo(p).isDir()) continue; auto *it = mk(nullptr, QFileInfo(p).fileName().isEmpty() ? p : QFileInfo(p).fileName(), p, folderIcon(), "pinned"); it->setFlags(it->flags() | Qt::ItemIsDragEnabled); }
        if (m_pinned.isEmpty()) { auto *hint = new QTreeWidgetItem(this); hint->setText(0, tr("Drag folders here to pin them")); hint->setFlags(Qt::NoItemFlags); hint->setForeground(0, T.sub); hint->setData(0, KindRole, "hint"); }
    }
    if (!hiddenSections.contains("thispc")) {
        auto *pc = mk(nullptr, tr("This PC"), "thispc://", glyphIcon("desktop"), "thispc");
#ifdef Q_OS_WIN
        QSet<QString> seen;
        for (const QStorageInfo &si : QStorageInfo::mountedVolumes()) {
            if (!si.isValid() || !si.isReady()) continue; QString root = si.rootPath(); if (seen.contains(root)) continue; seen << root;
            QString dl = root.left(2); QString label = si.displayName().isEmpty() ? dl : si.displayName() + " (" + dl + ")";
            auto *it = mk(pc, label, root, driveIcon(false), "drive"); it->setData(0, MountedRole, true);
            it->setToolTip(0, QString("%1  (%2, %3 free of %4)").arg(root, si.fileSystemType(), humanSize(si.bytesAvailable()), humanSize(si.bytesTotal())));
        }
        pc->setExpanded(true);
    }
    if (false) { QTreeWidgetItem *pc = nullptr; QSet<QString> seen;
#else
        mk(pc, tr("File System"), "/", glyphIcon("drive"), "drive")->setData(0, MountedRole, true);
        if (!QDir("/").entryList(QDir::Dirs | QDir::NoDotAndDotDot).isEmpty()) {}
        QSet<QString> seen{"/"};
#endif
        for (const QStorageInfo &si : QStorageInfo::mountedVolumes()) {
            if (!si.isValid() || !si.isReady()) continue; QString fs = si.fileSystemType(), root = si.rootPath();
            if (seen.contains(root)) continue;
            if (QStringList{"tmpfs","devtmpfs","proc","sysfs","overlay","squashfs","cgroup2","devpts","securityfs","pstore","bpf","tracefs","debugfs","fusectl","configfs","mqueue","hugetlbfs","autofs","binfmt_misc","efivarfs","ramfs","rpc_pipefs","nsfs"}.contains(fs)) continue;
            if (QFileInfo(root).fileName().startsWith(".")) continue;
            if (root.startsWith("/sys") || root.startsWith("/proc") || root.startsWith("/dev") || root.startsWith("/snap") || root.startsWith("/run/user") || root == "/boot" || root == "/boot/efi" || root.startsWith("/var/lib/docker") || root.startsWith("/etc/") || isSandboxMount(root)) continue;
            bool net = QStringList{"nfs","nfs4","cifs","smb3","smbfs","sshfs","fuse.sshfs","davfs","fuse.gvfsd-fuse","9p","ceph"}.contains(fs) || fs.startsWith("fuse.rclone");
            if (net) continue;
            seen << root;
            QString dev = QString::fromLocal8Bit(si.device());
            bool rem = root.startsWith("/media/") || root.startsWith("/run/media/") || root.startsWith("/mnt/");
            QString devName = QFileInfo(dev).fileName(); QString blk = devName; blk.remove(QRegularExpression("p?\\d+$"));
            QFile rf("/sys/block/" + blk + "/removable"); if (rf.open(QIODevice::ReadOnly) && rf.readAll().trimmed() == "1") rem = true;
            QString label = si.displayName(); if (label.isEmpty() || label == root) label = QFileInfo(root).fileName();
            auto *it = mk(pc, label + (rem ? "" : ""), root, driveIcon(rem), "drive");
            it->setData(0, MountedRole, true); it->setData(0, DeviceRole, dev); it->setToolTip(0, QString("%1  (%2, %3 free of %4)").arg(root, fs, humanSize(si.bytesAvailable()), humanSize(si.bytesTotal())));
            it->setData(0, Qt::UserRole + 10, rem);
        }
        pc->setExpanded(true);
    }
    if (!hiddenSections.contains("network")) {
        QTreeWidgetItem *net = nullptr;
        for (const QStorageInfo &si : QStorageInfo::mountedVolumes()) {
            QString fs = si.fileSystemType();
            bool isnet = QStringList{"nfs","nfs4","cifs","smb3","smbfs","sshfs","fuse.sshfs","davfs","9p","ceph"}.contains(fs) || fs.startsWith("fuse.rclone");
            if (!isnet || !si.isValid()) continue;
            if (!net) { net = mk(nullptr, tr("Network"), QString(), glyphIcon("network"), "networkhdr"); }
            auto *it = mk(net, si.displayName().isEmpty() ? si.rootPath() : si.displayName(), si.rootPath(), glyphIcon("network"), "drive"); it->setData(0, MountedRole, true); it->setData(0, DeviceRole, QString::fromLocal8Bit(si.device()));
        }
#ifndef Q_OS_WIN
        QDir gv(QString("/run/user/%1/gvfs").arg(getuid()));
        for (auto &n : gv.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) { if (!net) net = mk(nullptr, tr("Network"), QString(), glyphIcon("network"), "networkhdr"); mk(net, n, gv.absoluteFilePath(n), glyphIcon("network"), "drive")->setData(0, MountedRole, true); }
#endif
        if (net) net->setExpanded(true);
    }
    if (!hiddenSections.contains("trash")) mk(nullptr, tr("Trash"), trashFilesDir(), glyphIcon("delete"), "trash");
    for (auto *it : findItems("*", Qt::MatchWildcard | Qt::MatchRecursive)) {
        QString k = it->data(0, KindRole).toString();
        if ((k == "tree" || k == "quick" || k == "pinned") && expanded.contains(it->data(0, PathRole).toString()) && !it->isExpanded()) {
            if (it->childCount() == 0 && k == "pinned") continue; it->setExpanded(true); }
    }
    setCurrent(cur);
}
void Sidebar::setCurrent(const QString &path) {
    QTreeWidgetItem *best = nullptr; int bestLen = -1;
    for (auto *it : findItems("*", Qt::MatchWildcard | Qt::MatchRecursive)) {
        QString k = it->data(0, KindRole).toString(), p = it->data(0, PathRole).toString();
        if (p.isEmpty() || k == "placeholder") continue;
        if (p == path) { best = it; bestLen = 100000; break; }
    }
    blockSignals(true);
    if (best) { setCurrentItem(best); scrollToItem(best); } else { setCurrentItem(nullptr); clearSelection(); }
    blockSignals(false);
}
void Sidebar::mouseReleaseEvent(QMouseEvent *e) {
    if (e->button() == Qt::MiddleButton) { auto *it = itemAt(e->pos()); if (it) { QString p = it->data(0, PathRole).toString(); if (!p.isEmpty() && !p.contains("://")) emit openInNewTab(p); } return; }
    QTreeWidget::mouseReleaseEvent(e);
}
void Sidebar::dragEnterEvent(QDragEnterEvent *e) { if (e->mimeData()->hasUrls() || e->source() == this) e->acceptProposedAction(); }
void Sidebar::dragMoveEvent(QDragMoveEvent *e) {
    auto *it = itemAt(e->position().toPoint());
    if (e->mimeData()->hasUrls()) { e->acceptProposedAction(); return; }
    QTreeWidget::dragMoveEvent(e); (void)it;
}
void Sidebar::dropEvent(QDropEvent *e) {
    QPoint pos = e->position().toPoint(); auto *it = itemAt(pos);
    if (e->source() == this && currentItem() && currentItem()->data(0, KindRole).toString() == "pinned") {
        // reorder pinned
        QString moving = currentItem()->data(0, PathRole).toString();
        int from = m_pinned.indexOf(moving); int to = m_pinned.size() - 1;
        if (it && it->data(0, KindRole).toString() == "pinned") { to = m_pinned.indexOf(it->data(0, PathRole).toString()); QRect r = visualItemRect(it); if (pos.y() > r.center().y() && to < from) ++to; if (pos.y() < r.center().y() && to > from) --to; }
        if (from >= 0 && to >= 0 && from != to) { m_pinned.move(from, to); QSettings().setValue("pinned", m_pinned); rebuild(); emit pinsChanged(); }
        e->accept(); return;
    }
    if (e->mimeData()->hasUrls()) {
        QStringList srcs; for (auto &u : e->mimeData()->urls()) if (u.isLocalFile()) srcs << u.toLocalFile();
        QString k = it ? it->data(0, KindRole).toString() : QString();
        if (k == "pinned" || k == "header" || !it || it->data(0, PathRole).toString().isEmpty() || k == "hint") {
            bool pinned = false; for (auto &s : srcs) if (QFileInfo(s).isDir()) { pin(s); pinned = true; }
            if (pinned) { e->acceptProposedAction(); return; }
        }
        QString dest = it ? it->data(0, PathRole).toString() : QString();
        if (!dest.isEmpty() && !dest.contains("://") && k != "header") { if (k == "pinned" || k == "quick" || k == "tree" || k == "home" || k == "drive" || k == "trash") { emit filesDropped(srcs, dest, e->dropAction() == Qt::CopyAction); e->acceptProposedAction(); return; } }
    }
    e->ignore();
}
