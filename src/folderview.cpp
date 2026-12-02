#include "folderview.h"
#include <QStorageInfo>

QString viewModeName(ViewMode m) {
    switch (m) {
    case ViewMode::XL: return QObject::tr("Extra large icons"); case ViewMode::Large: return QObject::tr("Large icons");
    case ViewMode::Medium: return QObject::tr("Medium icons"); case ViewMode::Small: return QObject::tr("Small icons");
    case ViewMode::List: return QObject::tr("List"); case ViewMode::Details: return QObject::tr("Details");
    case ViewMode::Tiles: return QObject::tr("Tiles"); case ViewMode::Content: return QObject::tr("Content"); }
    return {};
}

// ---------- delegate ----------
static void drawWrapped(QPainter *p, const QRect &r, const QString &text, int maxLines, Qt::Alignment al, const QFont &f) {
    QTextLayout tl(text, f); QTextOption to; to.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere); to.setAlignment(al); tl.setTextOption(to);
    tl.beginLayout(); QVector<QTextLine> lines;
    while (true) { QTextLine l = tl.createLine(); if (!l.isValid()) break; l.setLineWidth(r.width()); lines << l; if (lines.size() > maxLines) break; }
    tl.endLayout();
    QFontMetrics fm(f); int y = r.top(); int n = qMin(lines.size(), maxLines);
    for (int k = 0; k < n; ++k) {
        QString s = text.mid(lines[k].textStart(), lines[k].textLength()).trimmed();
        if (k == maxLines - 1 && lines.size() > maxLines) s = fm.elidedText(text.mid(lines[k].textStart()), Qt::ElideRight, r.width());
        p->drawText(QRect(r.left(), y, r.width(), fm.height()), al | Qt::AlignVCenter, fm.elidedText(s, Qt::ElideRight, r.width()));
        y += fm.height();
    }
}
static int textLinesHeight(const QFont &f, int lines) { return QFontMetrics(f).height() * lines; }

void ItemDelegate::paint(QPainter *p, const QStyleOptionViewItem &o, const QModelIndex &i) const {
    p->save(); p->setRenderHint(QPainter::Antialiasing);
    QRect r = o.rect.adjusted(2, 2, -2, -2);
    bool sel = o.state & QStyle::State_Selected, hov = o.state & QStyle::State_MouseOver;
    if (sel) { p->setBrush(T.selected); p->setPen(QPen(T.selectedBorder, 1)); p->drawRoundedRect(r, 5, 5); }
    else if (hov) { p->setBrush(T.hover); p->setPen(Qt::NoPen); p->drawRoundedRect(r, 5, 5); }
    QIcon ic = i.data(Qt::DecorationRole).value<QIcon>();
    QString name = i.data(Qt::DisplayRole).toString();
    const Entry &e = static_cast<const DirModel *>(i.model())->entry(i.row());
    QFont f = o.font;
    p->setPen(T.text);
    bool dim = e.hidden;
    if (dim) p->setOpacity(0.6);
    if (mode == ViewMode::Tiles || mode == ViewMode::Content) {
        int ip = mode == ViewMode::Tiles ? 48 : 32;
        QRect ir(r.left() + 8, r.center().y() - ip / 2, ip, ip);
        ic.paint(p, ir, Qt::AlignCenter);
        QRect tr(ir.right() + 10, r.top() + 4, r.right() - ir.right() - 14, r.height() - 8);
        QFontMetrics fm(f); QFont sf = f; sf.setPointSizeF(f.pointSizeF() - 1);
        QString l2, l3;
        if (mode == ViewMode::Tiles) { l2 = e.type; l3 = e.isDir ? QString() : humanSize(e.size); }
        else { l2 = e.type + (e.isDir ? "" : "  |  " + humanSize(e.size)); l3 = QObject::tr("Date modified: ") + e.mtime.toString("dd/MM/yyyy hh:mm"); }
        int lines = l3.isEmpty() ? 2 : 3; int lh = fm.height();
        int y = tr.center().y() - lh * lines / 2;
        p->setFont(f); p->setPen(T.text); p->drawText(QRect(tr.left(), y, tr.width(), lh), Qt::AlignLeft | Qt::AlignVCenter, fm.elidedText(name, Qt::ElideMiddle, tr.width()));
        p->setFont(sf); p->setPen(T.sub);
        p->drawText(QRect(tr.left(), y + lh, tr.width(), lh), Qt::AlignLeft | Qt::AlignVCenter, QFontMetrics(sf).elidedText(l2, Qt::ElideRight, tr.width()));
        if (!l3.isEmpty()) p->drawText(QRect(tr.left(), y + 2 * lh, tr.width(), lh), Qt::AlignLeft | Qt::AlignVCenter, QFontMetrics(sf).elidedText(l3, Qt::ElideRight, tr.width()));
    } else {
        QRect ir(r.left() + (r.width() - iconPx) / 2, r.top() + 6, iconPx, iconPx);
        ic.paint(p, ir, Qt::AlignCenter);
        QRect tr(r.left() + 3, ir.bottom() + 5, r.width() - 6, r.bottom() - ir.bottom() - 5);
        if (!(o.state & QStyle::State_Editing)) { p->setFont(f); drawWrapped(p, tr, name, mode == ViewMode::Medium ? 2 : 3, Qt::AlignHCenter, f); }
    }
    p->restore();
}
QSize ItemDelegate::sizeHint(const QStyleOptionViewItem &o, const QModelIndex &) const {
    if (mode == ViewMode::Tiles) return QSize(260, 62);
    if (mode == ViewMode::Content) return QSize(o.widget ? qMax(300, o.widget->width() - 24) : 600, 52);
    int lines = mode == ViewMode::Medium ? 2 : 3;
    return QSize(iconPx + 34, iconPx + 18 + textLinesHeight(o.font, lines));
}
void ItemDelegate::updateEditorGeometry(QWidget *e, const QStyleOptionViewItem &o, const QModelIndex &) const {
    if (mode == ViewMode::Tiles || mode == ViewMode::Content) { int off = (mode == ViewMode::Tiles ? 48 : 32) + 18; e->setGeometry(o.rect.adjusted(off, o.rect.height() / 2 - 14, -4, -(o.rect.height() / 2 - 14))); }
    else e->setGeometry(QRect(o.rect.left() + 2, o.rect.top() + iconPx + 10, o.rect.width() - 4, 26));
}

// Details-view delegate: draws a group header band above the first row of each group.
class GroupDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    static int hh(const QFont &f) { return QFontMetrics(f).height() + 14; }
    QSize sizeHint(const QStyleOptionViewItem &o, const QModelIndex &i) const override {
        QSize s = QStyledItemDelegate::sizeHint(o, i); if (!i.data(DirModel::GroupRole).toString().isEmpty()) s.setHeight(s.height() + hh(o.font)); return s; }
    void paint(QPainter *p, const QStyleOptionViewItem &o, const QModelIndex &i) const override {
        QString g = i.data(DirModel::GroupRole).toString();
        if (g.isEmpty()) { QStyledItemDelegate::paint(p, o, i); return; }
        int h = hh(o.font); QStyleOptionViewItem o2 = o; o2.rect.adjust(0, h, 0, 0);
        QStyledItemDelegate::paint(p, o2, i);
        if (i.column() == 0) {
            p->save(); QFont f = o.font; f.setBold(true); f.setPointSizeF(f.pointSizeF() + 1); p->setFont(f); p->setPen(T.accent);
            QRect r(o.rect.left() + 8, o.rect.top(), o.rect.width() - 16, h); p->drawText(r, Qt::AlignLeading | Qt::AlignVCenter, g);
            p->restore();
        }
        p->save(); p->setPen(T.border); p->drawLine(o.rect.left(), o.rect.top() + h - 3, o.rect.right(), o.rect.top() + h - 3); p->restore();
    }
};
void FolderView::setGroup(int g) {
    m_model->setGroup(g);
    m_tree->setUniformRowHeights(g == DirModel::GNone);
    m_tree->setItemDelegate(g == DirModel::GNone ? new QStyledItemDelegate(m_tree) : static_cast<QAbstractItemDelegate *>(new GroupDelegate(m_tree)));
    m_tree->doItemsLayout();
}
// ---------- folder view ----------
FolderView::FolderView(QWidget *parent) : QWidget(parent) {
    m_model = new DirModel(this);
    m_stack = new QStackedWidget(this);
    m_list = new QListView; m_tree = new QTreeView;
    for (QAbstractItemView *v : {(QAbstractItemView *)m_list, (QAbstractItemView *)m_tree}) {
        v->setModel(m_model); v->setSelectionMode(QAbstractItemView::ExtendedSelection);
        v->setDragEnabled(true); v->setAcceptDrops(true); v->setDropIndicatorShown(true);
        v->setDragDropMode(QAbstractItemView::DragDrop); v->setDefaultDropAction(Qt::MoveAction);
        v->setContextMenuPolicy(Qt::CustomContextMenu); v->setEditTriggers(QAbstractItemView::EditKeyPressed);
        v->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel); v->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
        v->setMouseTracking(true); v->setFrameShape(QFrame::NoFrame);
        v->viewport()->installEventFilter(this); v->installEventFilter(this);
        connect(v, &QAbstractItemView::customContextMenuRequested, this, [this, v](const QPoint &pt) {
            QModelIndex ix = v->indexAt(pt);
            if (ix.isValid() && !v->selectionModel()->isSelected(ix)) { v->selectionModel()->select(ix, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows); v->setCurrentIndex(ix); }
            if (!ix.isValid()) v->clearSelection();
            emit contextMenuRequested(v->viewport()->mapToGlobal(pt), ix.isValid()); });
        connect(v, &QAbstractItemView::doubleClicked, this, [this](const QModelIndex &i) { if (!m_single) onActivated(i); });
        connect(v, &QAbstractItemView::clicked, this, [this](const QModelIndex &i) { if (m_single && QApplication::keyboardModifiers() == Qt::NoModifier) onActivated(i); });
    }
    m_del = new ItemDelegate(this);
    m_list->setItemDelegate(m_del);
    m_list->setSelectionRectVisible(true); m_list->setResizeMode(QListView::Adjust);
    m_list->setMovement(QListView::Static); m_list->setUniformItemSizes(true); m_list->setTextElideMode(Qt::ElideRight);
    m_tree->setRootIsDecorated(false); m_tree->setItemsExpandable(false); m_tree->setAllColumnsShowFocus(true);
    m_tree->setSortingEnabled(true); m_tree->setUniformRowHeights(true); m_tree->setIconSize(QSize(20, 20));
    QHeaderView *h = m_tree->header(); h->setSectionsMovable(true); h->setStretchLastSection(false); h->setSectionResizeMode(QHeaderView::Interactive);
    h->setContextMenuPolicy(Qt::CustomContextMenu); h->setSortIndicatorShown(true);
    connect(h, &QHeaderView::customContextMenuRequested, this, [this](const QPoint &p) { headerMenu(m_tree->header()->mapToGlobal(p)); });
    h->resizeSection(DirModel::CName, 320); h->resizeSection(DirModel::CModified, 150); h->resizeSection(DirModel::CType, 170); h->resizeSection(DirModel::CSize, 90);
    h->resizeSection(DirModel::CCreated, 150); h->resizeSection(DirModel::CPerms, 100); h->resizeSection(DirModel::COwner, 90); h->resizeSection(DirModel::CLocation, 260);
    for (int c : {DirModel::CCreated, DirModel::CPerms, DirModel::COwner, DirModel::CLocation}) m_tree->setColumnHidden(c, true);
    m_tree->sortByColumn(DirModel::CName, Qt::AscendingOrder);

    m_empty = new QLabel(tr("This folder is empty."), this); m_empty->setAlignment(Qt::AlignCenter);
    m_empty->setStyleSheet(QString("color:%1;background:transparent;").arg(T.sub.name())); m_empty->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_empty->hide();

    m_stack->addWidget(m_list); m_stack->addWidget(m_tree);
    auto *lay = new QVBoxLayout(this); lay->setContentsMargins(0, 0, 0, 0); lay->addWidget(m_stack);
    for (QAbstractItemView *v : {(QAbstractItemView *)m_list, (QAbstractItemView *)m_tree})
        connect(v->selectionModel(), &QItemSelectionModel::selectionChanged, this, [this] { emit selectionChanged(); });
    // share selection between views
    m_tree->setSelectionModel(m_list->selectionModel());
    connect(m_list->selectionModel(), &QItemSelectionModel::selectionChanged, this, [this] { emit selectionChanged(); });
    connect(m_model, &DirModel::loadedChanged, this, [this] {
        m_empty->setVisible(!m_model->loading() && m_model->rowCount() == 0 && !m_searching);
        m_empty->setText(m_model->isResults() ? tr("No matching items.") : tr("This folder is empty."));
        m_empty->setGeometry(rect()); emit statusChanged(); });
    connect(m_model, &QAbstractItemModel::rowsInserted, this, [this] {
        m_empty->hide(); emit statusChanged();
        if (!m_pendingEdit.isEmpty()) { int r = m_model->rowOfPath(m_pendingEdit); if (r >= 0) { QString p = m_pendingEdit; m_pendingEdit.clear(); selectPaths({p}); activeView()->edit(m_model->index(r, 0)); } } });
    connect(m_model, &QAbstractItemModel::rowsRemoved, this, [this] { emit statusChanged(); });
    connect(m_model, &QAbstractItemModel::modelReset, this, [this] { emit statusChanged(); });
    connect(m_model, &DirModel::rootGone, this, [this] { QString p = m_path; while (!p.isEmpty() && !QFileInfo(p).isDir()) p = QFileInfo(p).absolutePath(); navigate(p.isEmpty() ? QDir::homePath() : p); });
    setViewMode(ViewMode::Details, false);
}
FolderView::~FolderView() { cancelSearch(); }

QAbstractItemView *FolderView::activeView() const { return m_mode == ViewMode::Details ? (QAbstractItemView *)m_tree : (QAbstractItemView *)m_list; }
QString FolderView::title() const {
    if (m_model->isResults()) return tr("Search results");
    if (m_path == "recent://") return tr("Recent"); if (m_path == "thispc://") return tr("This PC");
    if (isTrash()) return tr("Trash");
    if (m_path == "/") return tr("File System");
    if (m_path == QDir::homePath()) return tr("Home");
    return QFileInfo(m_path).fileName();
}
QVector<Entry> FolderView::selectedEntries() const {
    QVector<Entry> v; QSet<int> seen;
    for (auto &i : activeView()->selectionModel()->selectedIndexes()) if (!seen.contains(i.row())) { seen << i.row(); v << m_model->entry(i.row()); }
    return v;
}
QStringList FolderView::selectedPaths() const { QStringList l; for (auto &e : selectedEntries()) l << e.path; return l; }
void FolderView::selectPaths(const QStringList &ps) {
    auto *sm = activeView()->selectionModel(); sm->clearSelection(); QModelIndex last;
    for (auto &p : ps) { int r = m_model->rowOfPath(p); if (r >= 0) { QModelIndex ix = m_model->index(r, 0); sm->select(ix, QItemSelectionModel::Select | QItemSelectionModel::Rows); last = ix; } }
    if (last.isValid()) { sm->setCurrentIndex(last, QItemSelectionModel::NoUpdate); activeView()->scrollTo(last); }
}
void FolderView::editWhenAppears(const QString &path) {
    int r = m_model->rowOfPath(path);
    if (r >= 0) { selectPaths({path}); activeView()->edit(m_model->index(r, 0)); } else { m_pendingEdit = path; m_model->refresh(); }
}
void FolderView::restoreHistory(const QStringList &h, int pos) { m_hist = h; m_hpos = qBound(0, pos, h.size() - 1); if (!h.isEmpty()) navigate(h[m_hpos], false); }

void FolderView::navigate(const QString &pathIn, bool addHistory) {
    cancelSearch();
    QString path = pathIn;
    if (!path.contains("://")) { path = QDir::cleanPath(QDir::isRelativePath(path) ? QDir::current().absoluteFilePath(path) : path); if (path.isEmpty()) path = "/"; }
    if (!path.contains("://") && !QFileInfo(path).isDir()) { emit errorMessage(tr("Windows cannot find '%1'. Check the spelling and try again.").arg(path)); return; }
    if (!path.contains("://") && !QFileInfo(path).isReadable()) { emit errorMessage(tr("Access denied: you don't have permission to open '%1'.").arg(path)); return; }
    // remember scroll/selection not needed across folders
    m_path = path;
    if (addHistory) { if (m_hpos >= 0 && m_hpos < m_hist.size() - 1) m_hist = m_hist.mid(0, m_hpos + 1); if (m_hist.isEmpty() || m_hist.last() != path) m_hist << path; m_hpos = m_hist.size() - 1; }
    // folder-specific view mode
    QSettings s; int vm = s.value("folderViews/" + QString::fromLatin1(path.toUtf8().toBase64()), -1).toInt();
    if (vm >= 0) setViewMode(ViewMode(vm), false);
    if (path == "thispc://") showThisPC(); else if (path == "recent://") showRecent(); else m_model->setRoot(path);
    emit pathChanged(path); emit statusChanged();
}
void FolderView::back() { if (canBack()) { --m_hpos; navigate(m_hist[m_hpos], false); } }
void FolderView::forward() { if (canForward()) { ++m_hpos; navigate(m_hist[m_hpos], false); } }
void FolderView::up() {
    if (isTrash()) { navigate(QDir::homePath()); return; }
    if (isVirtual()) return;
#ifdef Q_OS_WIN
    if (QDir(m_path).isRoot()) { navigate("thispc://"); return; }
#else
    if (m_path == "/") return;
#endif
    navigate(QFileInfo(m_path).absolutePath()); }
void FolderView::refresh() { if (m_model->isResults()) return; if (m_path == "thispc://") showThisPC(); else if (m_path == "recent://") showRecent(); else m_model->refresh(); }

void FolderView::onActivated(const QModelIndex &i) {
    if (!i.isValid()) return;
    const Entry &e = m_model->entry(i.row());
    if (e.isDir) navigate(e.path); else emit fileActivated(e.path);
}
void FolderView::showThisPC() {
    QVector<Entry> v;
    for (const QStorageInfo &si : QStorageInfo::mountedVolumes()) {
        if (!si.isValid() || !si.isReady()) continue; QString fs = si.fileSystemType();
#ifdef Q_OS_WIN
        { Entry e; e.path = si.rootPath(); QString dn = si.displayName(); QString dl = si.rootPath().left(2); e.name = dn.isEmpty() ? dl : dn + " (" + dl + ")"; e.isDir = true; e.size = si.bytesTotal(); e.type = tr("%1 free of %2 (%3)").arg(humanSize(si.bytesAvailable()), humanSize(si.bytesTotal()), fs); e.mtime = QDateTime::currentDateTime(); v << e; continue; }
#endif
        if (QStringList{"tmpfs","devtmpfs","proc","sysfs","overlay","squashfs","cgroup2","devpts","securityfs","pstore","bpf","tracefs","debugfs","fusectl","configfs","mqueue","hugetlbfs","autofs","binfmt_misc","efivarfs"}.contains(fs)) continue;
        if (QFileInfo(si.rootPath()).fileName().startsWith(".")) continue;
        if (si.rootPath().startsWith("/sys") || si.rootPath().startsWith("/proc") || si.rootPath().startsWith("/dev") || si.rootPath().startsWith("/snap") || isSandboxMount(si.rootPath())) continue;
        Entry e; e.path = si.rootPath(); e.name = si.displayName().isEmpty() || si.displayName() == si.rootPath() ? (si.rootPath() == "/" ? tr("File System") : si.rootPath()) : si.displayName();
        e.isDir = true; e.size = si.bytesTotal(); e.type = tr("%1 free of %2 (%3)").arg(humanSize(si.bytesAvailable()), humanSize(si.bytesTotal()), fs);
        e.mtime = QDateTime::currentDateTime(); v << e;
    }
    m_model->setVirtualList(v);
}
void FolderView::showRecent() {
    QStringList rec = QSettings().value("recentFiles").toStringList(); QVector<Entry> v; QMimeDatabase db; QHash<uint, QString> ow;
    for (auto &p : rec) { QFileInfo fi(p); if (fi.exists()) v << makeEntry(fi, db, ow); }
    m_model->setVirtualList(v);
}

// ---------- view modes ----------
void FolderView::setViewMode(ViewMode m, bool remember) {
    m_mode = m; applyMode();
    if (remember && !m_path.isEmpty() && !isVirtual()) QSettings().setValue("folderViews/" + QString::fromLatin1(m_path.toUtf8().toBase64()), int(m));
    emit viewModeChanged(m);
}
void FolderView::applyMode() {
    m_del->mode = m_mode;
    if (m_mode == ViewMode::Details) { m_stack->setCurrentWidget(m_tree); m_tree->setFocus(); return; }
    m_stack->setCurrentWidget(m_list);
    int ip = 48; QSize grid;
    m_list->setWrapping(true); m_list->setFlow(QListView::LeftToRight); m_list->setUniformItemSizes(true); m_list->setSpacing(2);
    switch (m_mode) {
    case ViewMode::XL: ip = 224; m_list->setViewMode(QListView::IconMode); break;
    case ViewMode::Large: ip = 96; m_list->setViewMode(QListView::IconMode); break;
    case ViewMode::Medium: ip = 48; m_list->setViewMode(QListView::IconMode); break;
    case ViewMode::Small: ip = 16; m_list->setViewMode(QListView::ListMode); grid = QSize(230, 24); break;
    case ViewMode::List: ip = 16; m_list->setViewMode(QListView::ListMode); m_list->setFlow(QListView::TopToBottom); grid = QSize(230, 24); break;
    case ViewMode::Tiles: ip = 48; m_list->setViewMode(QListView::ListMode); grid = QSize(270, 66); break;
    case ViewMode::Content: ip = 32; m_list->setViewMode(QListView::ListMode); m_list->setWrapping(false); grid = QSize(); break;
    default: break;
    }
    m_list->setMovement(QListView::Static); m_list->setResizeMode(QListView::Adjust);
    m_del->iconPx = ip; m_list->setIconSize(QSize(ip, ip));
    bool custom = m_mode == ViewMode::XL || m_mode == ViewMode::Large || m_mode == ViewMode::Medium || m_mode == ViewMode::Tiles || m_mode == ViewMode::Content;
    m_list->setItemDelegate(custom ? static_cast<QAbstractItemDelegate *>(m_del) : new QStyledItemDelegate(m_list));
    m_list->setUniformItemSizes(m_mode != ViewMode::Content);
    m_list->setGridSize(grid);
    m_list->setSpacing(m_mode == ViewMode::Small || m_mode == ViewMode::List ? 0 : 4);
    if (m_mode == ViewMode::Content) m_list->setGridSize(QSize());
    m_list->doItemsLayout(); m_list->setFocus();
}
QByteArray FolderView::headerState() const { return m_tree->header()->saveState(); }
void FolderView::setHeaderState(const QByteArray &b) { if (!b.isEmpty()) m_tree->header()->restoreState(b); }
void FolderView::headerMenu(const QPoint &pos) {
    QMenu m; QHeaderView *h = m_tree->header();
    for (int c = 0; c < DirModel::NCols; ++c) {
        if (c == DirModel::CName) continue;
        if (c == DirModel::CLocation && !m_model->isResults()) continue;
        auto *a = m.addAction(m_model->headerData(c, Qt::Horizontal, Qt::DisplayRole).toString()); a->setCheckable(true); a->setChecked(!h->isSectionHidden(c));
        connect(a, &QAction::toggled, this, [h, c](bool on) { h->setSectionHidden(c, !on); });
    }
    m.exec(pos);
}

bool FolderView::eventFilter(QObject *o, QEvent *e) {
    if (e->type() == QEvent::FocusIn || e->type() == QEvent::MouseButtonPress) emit focused();
    if (e->type() == QEvent::MouseButtonRelease) {
        auto *me = static_cast<QMouseEvent *>(e);
        if (me->button() == Qt::MiddleButton) {
            auto *vp = qobject_cast<QWidget *>(o); auto *v = qobject_cast<QAbstractItemView *>(vp ? vp->parentWidget() : nullptr);
            if (v) { QModelIndex ix = v->indexAt(me->pos()); if (ix.isValid() && m_model->entry(ix.row()).isDir) { emit newTabRequested(m_model->entry(ix.row()).path); return true; } }
        }
    } else if (e->type() == QEvent::KeyPress) {
        auto *ke = static_cast<QKeyEvent *>(e);
        auto *v = qobject_cast<QAbstractItemView *>(o);
        if (v) {
            if (ke->key() == Qt::Key_Space && ke->modifiers() == Qt::NoModifier && !v->selectionModel()->selectedIndexes().isEmpty()) { emit quickLookRequested(); return true; }
            if ((ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter) && !qobject_cast<QLineEdit *>(QApplication::focusWidget())) { onActivated(v->currentIndex()); return true; }
        }
    } else if (e->type() == QEvent::Resize && o == activeView()->viewport()) { m_empty->setGeometry(rect()); }
    return QWidget::eventFilter(o, e);
}

// ---------- search ----------
void FolderView::cancelSearch() {
    if (m_cancelFlag) m_cancelFlag->store(true);
    if (m_searching) { m_searching = false; emit searchStateChanged(false); }
}
void FolderView::startSearch(const SearchOpts &o) {
    cancelSearch();
    m_cancelFlag = std::make_shared<std::atomic_bool>(false);
    auto cancel = m_cancelFlag; int gen = ++m_searchGen;
    m_searching = true; m_model->beginResults(); m_empty->hide();
    if (!m_tree->isColumnHidden(DirModel::CLocation) == false) m_tree->setColumnHidden(DirModel::CLocation, false);
    emit searchStateChanged(true); emit pathChanged(m_path); emit statusChanged();
    QPointer<FolderView> self(this);
    QtConcurrent::run([=]() {
        QMimeDatabase db; QHash<uint, QString> owners; QVector<Entry> batch; QElapsedTimer t; t.start();
        QString q = o.query; Qt::CaseSensitivity cs = o.caseSensitive ? Qt::CaseSensitive : Qt::CaseInsensitive;
        bool wild = q.contains('*') || q.contains('?');
        QRegularExpression re; if (wild) re = QRegularExpression(QRegularExpression::wildcardToRegularExpression(q), o.caseSensitive ? QRegularExpression::NoPatternOption : QRegularExpression::CaseInsensitiveOption);
        QString ext; if (q.startsWith("ext:")) { ext = q.mid(4).trimmed(); if (ext.startsWith('.')) ext = ext.mid(1); }
        auto flush = [&]() {
            if (batch.isEmpty()) return; auto b = batch; batch.clear();
            QMetaObject::invokeMethod(qApp, [self, b, gen]() { if (self && self->m_searchGen == gen) self->m_model->appendResults(b); }, Qt::QueuedConnection); };
        QDir::Filters f = QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden;   // hidden filtered by model
        QDirIterator it(o.root, f, o.subfolders ? QDirIterator::Subdirectories : QDirIterator::NoIteratorFlags);
        while (it.hasNext() && !cancel->load()) {
            it.next(); QFileInfo fi = it.fileInfo();
            if (fi.isSymLink() && fi.isDir()) continue;
            bool ok = true;
            if (!q.isEmpty()) {
                if (!ext.isEmpty()) ok = !fi.isDir() && fi.suffix().compare(ext, Qt::CaseInsensitive) == 0;
                else if (wild) ok = re.match(fi.fileName()).hasMatch();
                else ok = fi.fileName().contains(q, cs);
            }
            if (ok && !o.cat.isEmpty()) { if (o.cat == "folders") ok = fi.isDir(); else ok = !fi.isDir() && categoryOf(fi.suffix()) == o.cat; }
            if (ok && o.minSize >= 0 && (fi.isDir() || fi.size() < o.minSize)) ok = false;
            if (ok && o.maxSize >= 0 && (fi.isDir() || fi.size() > o.maxSize)) ok = false;
            if (ok && o.since.isValid() && fi.lastModified().date() < o.since) ok = false;
            if (!ok && o.content && !q.isEmpty() && !wild && ext.isEmpty() && fi.isFile() && fi.size() < 8 * 1024 * 1024) {
                QFile cf(fi.filePath());
                if (cf.open(QIODevice::ReadOnly)) {
                    QByteArray head = cf.read(4096);
                    if (!head.contains('\0')) { cf.seek(0); QByteArray all = cf.readAll(); ok = all.contains(q.toUtf8()) || (!o.caseSensitive && QString::fromUtf8(all).contains(q, Qt::CaseInsensitive)); }
                }
            }
            if (ok) batch << makeEntry(fi, db, owners);
            if (batch.size() >= 200 || (t.elapsed() > 150 && !batch.isEmpty())) { flush(); t.restart(); }
        }
        flush();
        QMetaObject::invokeMethod(qApp, [self, gen]() { if (self && self->m_searchGen == gen) { self->m_searching = false; self->m_model->setNameFilter(QString()); emit self->searchStateChanged(false); emit self->statusChanged();
            self->m_empty->setVisible(self->m_model->rowCount() == 0); self->m_empty->setText(tr("No matching items.")); self->m_empty->setGeometry(self->rect()); } }, Qt::QueuedConnection);
    });
}
