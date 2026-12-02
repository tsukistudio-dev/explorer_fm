#include "mainwindow.h"
#include <QStorageInfo>
#include <QColorDialog>
#ifndef Q_OS_WIN
#include <unistd.h>
#endif

QList<MainWindow *> &MainWindow::windows() { static QList<MainWindow *> w; return w; }
static QSettings &S() { static QSettings s; return s; }

QToolButton *MainWindow::cmdButton(const QString &icon, const QString &text, const QString &tip, QMenu *menu) {
    auto *b = new QToolButton; b->setObjectName("cmd"); b->setIcon(glyphIcon(icon)); b->setIconSize(QSize(18, 18)); b->setToolTip(tip); b->setFocusPolicy(Qt::NoFocus);
    if (!text.isEmpty()) { b->setText(text); b->setToolButtonStyle(Qt::ToolButtonTextBesideIcon); }
    if (menu) { b->setMenu(menu); b->setPopupMode(QToolButton::InstantPopup); }
    return b;
}
static QFrame *vsep() { auto *f = new QFrame; f->setObjectName("sep"); f->setFixedHeight(20); return f; }

MainWindow::MainWindow(const QStringList &startPaths, bool restore) {
    windows() << this; m_primary = windows().size() == 1;
    setWindowTitle("Explorer"); setWindowIcon(folderIcon()); resize(1180, 740); setMinimumSize(640, 420);
    m_ops = new FileOps(this);
    buildUi(); buildActions(); buildMenus();
    m_sessionTimer.setSingleShot(true); m_sessionTimer.setInterval(800); connect(&m_sessionTimer, &QTimer::timeout, this, &MainWindow::saveSession);
    bool restored = false;
    if (restore && startPaths.isEmpty() && S().contains("session/tabs")) {
        QStringList tabs = S().value("session/tabs").toStringList(); int active = S().value("session/active", 0).toInt();
        for (auto &t : tabs) {
            QStringList h = t.split('\n'); int pos = h.takeLast().toInt(); if (h.isEmpty()) continue;
            int i = addTab(QString(), false); static_cast<FolderView *>(m_stack->widget(i))->restoreHistory(h, pos); restored = true; }
        if (restored) m_tabs->setCurrentIndex(qBound(0, active, m_tabs->count() - 1));
    }
    if (!restored) {
        QStringList paths = startPaths; if (paths.isEmpty()) paths << S().value("startFolder", QDir::homePath()).toString();
        for (auto &p : paths) addTab(p, true);
    }
    if (S().contains("geometry") && m_primary && restore) restoreGeometry(S().value("geometry").toByteArray());
    m_split->setSizes({S().value("sidebarWidth", 230).toInt(), 800, 300});
    setPanel(S().value("panel", 0).toInt());
    m_side->setVisible(S().value("sidebarVisible", true).toBool());
    updateActions();
}
MainWindow::~MainWindow() { windows().removeAll(this); }

FolderView *MainWindow::cur() const { if (m_pane2 && m_act2 && m_w2->isVisible()) return m_pane2; return static_cast<FolderView *>(m_stack->currentWidget()); }
void MainWindow::setActivePane(bool second) {
    if (second && !splitActive()) second = false;
    bool changed = (m_act2 != second); m_act2 = second;
    if (splitActive()) { m_strip1->setStyleSheet(QString("background:%1;").arg(second ? "transparent" : T.accent.name())); m_strip2->setStyleSheet(QString("background:%1;").arg(second ? T.accent.name() : "transparent")); }
    if (changed) { updateNav(); updateStatus(); updateActions(); updatePanel(); if (cur()) { m_side->setCurrent(cur()->currentPath()); setWindowTitle(cur()->title() + " - Explorer"); } }
}
void MainWindow::toggleSplit() {
    if (!m_pane2) {
        m_pane2 = new FolderView; m_pane2->setSingleClick(S().value("singleClick", false).toBool());
        m_pane2->model()->setShowHidden(S().value("showHidden", false).toBool()); m_pane2->model()->setTypeFilter(m_typeFilter);
        m_pane2->setHeaderState(S().value("detailsHeader").toByteArray());
        m_w2 = new QWidget; auto *l2 = new QVBoxLayout(m_w2); l2->setContentsMargins(0, 0, 0, 0); l2->setSpacing(0);
        m_strip2 = new QWidget; m_strip2->setFixedHeight(2); l2->addWidget(m_strip2); l2->addWidget(m_pane2); m_panes->addWidget(m_w2);
        connectView(m_pane2);
        connect(m_pane2, &FolderView::focused, this, [this] { setActivePane(true); });
        m_w2->hide();
    }
    bool on = !m_w2->isVisible();
    if (on) { QString p = static_cast<FolderView *>(m_stack->currentWidget())->currentPath(); m_w2->show(); m_strip1->show(); m_panes->setSizes({1, 1}); m_pane2->navigate(p.isEmpty() || p.contains("://") ? QDir::homePath() : p); setActivePane(true); }
    else { m_act2 = false; m_w2->hide(); m_strip1->hide(); updateNav(); updateStatus(); updateActions(); updatePanel(); }
}

void MainWindow::buildUi() {
    auto *central = new QWidget; central->setObjectName("central"); setCentralWidget(central);
    auto *root = new QVBoxLayout(central); root->setContentsMargins(0, 0, 0, 0); root->setSpacing(0);
    auto *tabRow = new QWidget; auto *tl = new QHBoxLayout(tabRow); tl->setContentsMargins(8, 6, 8, 0); tl->setSpacing(2);
    m_tabs = new QTabBar; m_tabs->setMovable(true); m_tabs->setTabsClosable(false); m_tabs->setExpanding(false); m_tabs->setDrawBase(false);
    m_tabs->setElideMode(Qt::ElideRight); m_tabs->setUsesScrollButtons(true); m_tabs->setContextMenuPolicy(Qt::CustomContextMenu); m_tabs->installEventFilter(this); m_tabs->setIconSize(QSize(16, 16));
    m_plus = new QToolButton; m_plus->setIcon(glyphIcon("plus")); m_plus->setIconSize(QSize(14, 14)); m_plus->setToolTip(tr("New tab (Ctrl+T)")); m_plus->setFocusPolicy(Qt::NoFocus);
    tl->addWidget(m_tabs); tl->addWidget(m_plus); tl->addStretch(1);
    root->addWidget(tabRow);
    auto *chrome = new QWidget; chrome->setObjectName("chrome"); chrome->setAttribute(Qt::WA_StyledBackground, true);
    auto *cv = new QVBoxLayout(chrome); cv->setContentsMargins(8, 6, 8, 4); cv->setSpacing(4);
    auto *nav = new QHBoxLayout; nav->setSpacing(2);
    auto mkNav = [&](const QString &ic, const QString &tip) { auto *b = new QToolButton; b->setIcon(glyphIcon(ic)); b->setIconSize(QSize(18, 18)); b->setToolTip(tip); b->setFocusPolicy(Qt::NoFocus); b->setFixedSize(32, 32); return b; };
    m_back = mkNav("back", tr("Back (Alt+Left)")); m_fwd = mkNav("forward", tr("Forward (Alt+Right)")); m_up = mkNav("up", tr("Up (Alt+Up)")); m_refresh = mkNav("refresh", tr("Refresh (F5)"));
    m_histBtn = new QToolButton; m_histBtn->setIcon(glyphIcon("chev-down")); m_histBtn->setIconSize(QSize(10, 10)); m_histBtn->setFixedSize(16, 32); m_histBtn->setToolTip(tr("Recent locations")); m_histBtn->setFocusPolicy(Qt::NoFocus);
    m_addr = new AddressBar;
    m_search = new QLineEdit; m_search->setPlaceholderText(tr("Search")); m_search->setClearButtonEnabled(true); m_search->setFixedHeight(32); m_search->setMinimumWidth(180); m_search->setMaximumWidth(280);
    m_search->addAction(glyphIcon("search"), QLineEdit::LeadingPosition);
    m_searchOpts = new QToolButton; m_searchOpts->setIcon(glyphIcon("filter")); m_searchOpts->setToolTip(tr("Search options")); m_searchOpts->setFixedSize(32, 32); m_searchOpts->setPopupMode(QToolButton::InstantPopup); m_searchOpts->setFocusPolicy(Qt::NoFocus);
    nav->addWidget(m_back); nav->addWidget(m_fwd); nav->addWidget(m_histBtn); nav->addWidget(m_up); nav->addWidget(m_refresh); nav->addSpacing(4);
    nav->addWidget(m_addr, 1); nav->addSpacing(6); nav->addWidget(m_search); nav->addWidget(m_searchOpts);
    cv->addLayout(nav);
    m_cmdBar = new QWidget; auto *cb = new QHBoxLayout(m_cmdBar); cb->setContentsMargins(0, 0, 0, 0); cb->setSpacing(1);
    bNew = cmdButton("new", tr("New"), tr("New item"), new QMenu(this));
    bCut = cmdButton("cut", "", tr("Cut (Ctrl+X)")); bCopy = cmdButton("copy", "", tr("Copy (Ctrl+C)")); bPaste = cmdButton("paste", "", tr("Paste (Ctrl+V)"));
    bRename = cmdButton("rename", "", tr("Rename (F2)")); bShare = cmdButton("share", "", tr("Open with"), new QMenu(this)); bDelete = cmdButton("delete", "", tr("Delete (Del)"));
    bSort = cmdButton("sort", tr("Sort"), tr("Sort"), new QMenu(this)); bView = cmdButton("view", tr("View"), tr("Change view"), new QMenu(this));
    bFilter = cmdButton("filter", tr("Filter"), tr("Filter by type"), new QMenu(this)); bMore = cmdButton("more", "", tr("See more"), new QMenu(this));
    bDetails = cmdButton("details", "", tr("Details pane (Alt+Shift+P)")); bPreview = cmdButton("preview", "", tr("Preview pane (Alt+P)"));
    bDetails->setCheckable(true); bPreview->setCheckable(true);
    cb->addWidget(bNew); cb->addWidget(vsep()); for (auto *b : {bCut, bCopy, bPaste, bRename, bShare, bDelete}) cb->addWidget(b);
    cb->addWidget(vsep()); cb->addWidget(bSort); cb->addWidget(bView); cb->addWidget(bFilter); cb->addWidget(bMore); cb->addStretch(1);
    cb->addWidget(bDetails); cb->addWidget(bPreview);
    cv->addWidget(m_cmdBar);
    root->addWidget(chrome);
    auto *body = new QWidget; auto *bl = new QHBoxLayout(body); bl->setContentsMargins(6, 0, 6, 0);
    m_split = new QSplitter(Qt::Horizontal); m_split->setChildrenCollapsible(false); m_split->setHandleWidth(6);
    m_side = new Sidebar; m_side->setMinimumWidth(120);
    QStringList hs = S().value("hiddenSections").toStringList(); m_side->hiddenSections = QSet<QString>(hs.begin(), hs.end());
    m_side->rebuild();
    m_viewFrame = new QWidget; m_viewFrame->setObjectName("viewframe"); m_viewFrame->setAttribute(Qt::WA_StyledBackground, true);
    auto *vl = new QVBoxLayout(m_viewFrame); vl->setContentsMargins(1, 1, 1, 1); m_stack = new QStackedWidget;
    m_panes = new QSplitter(Qt::Horizontal); m_panes->setChildrenCollapsible(false); m_panes->setHandleWidth(6); vl->addWidget(m_panes);
    m_w1 = new QWidget; auto *l1 = new QVBoxLayout(m_w1); l1->setContentsMargins(0, 0, 0, 0); l1->setSpacing(0);
    m_strip1 = new QWidget; m_strip1->setFixedHeight(2); m_strip1->hide(); l1->addWidget(m_strip1); l1->addWidget(m_stack); m_panes->addWidget(m_w1);
    m_pane = new PreviewWidget; m_pane->setMinimumWidth(200); m_pane->hide();
    m_split->addWidget(m_side); m_split->addWidget(m_viewFrame); m_split->addWidget(m_pane); m_split->setStretchFactor(1, 1);
    m_split->setCollapsible(0, false);
    bl->addWidget(m_split); root->addWidget(body, 1);
    auto *sb = statusBar(); sb->setSizeGripEnabled(false);
    m_lblItems = new QLabel; m_lblSel = new QLabel; m_lblFree = new QLabel;
    m_prog = new QProgressBar; m_prog->setFixedWidth(160); m_prog->setFixedHeight(6); m_prog->setTextVisible(false); m_progLbl = new QLabel;
    m_pauseBtn = new QToolButton; m_pauseBtn->setIcon(glyphIcon("forward")); m_pauseBtn->setToolTip(tr("Pause / resume")); m_pauseBtn->setCheckable(true);
    m_cancelBtn = new QToolButton; m_cancelBtn->setIcon(glyphIcon("close")); m_cancelBtn->setToolTip(tr("Cancel operation"));
    sb->addWidget(m_lblItems); sb->addWidget(m_lblSel);
    sb->addPermanentWidget(m_progLbl); sb->addPermanentWidget(m_prog); sb->addPermanentWidget(m_pauseBtn); sb->addPermanentWidget(m_cancelBtn); sb->addPermanentWidget(m_lblFree);
    sbDetails = new QToolButton; sbDetails->setIcon(glyphIcon("details")); sbDetails->setToolTip(tr("Details view")); sbDetails->setCheckable(true);
    sbIcons = new QToolButton; sbIcons->setIcon(glyphIcon("view")); sbIcons->setToolTip(tr("Large icons view")); sbIcons->setCheckable(true);
    for (auto *b : {sbDetails, sbIcons}) { b->setFocusPolicy(Qt::NoFocus); sb->addPermanentWidget(b); }
    m_prog->hide(); m_progLbl->hide(); m_pauseBtn->hide(); m_cancelBtn->hide();

    connect(m_plus, &QToolButton::clicked, this, [this] { addTab(QDir::homePath()); });
    connect(m_tabs, &QTabBar::currentChanged, this, &MainWindow::onTabChanged);
    connect(m_tabs, &QTabBar::tabMoved, this, [this](int from, int to) { QWidget *w = m_stack->widget(from); m_stack->removeWidget(w); m_stack->insertWidget(to, w); m_stack->setCurrentIndex(m_tabs->currentIndex()); m_sessionTimer.start(); });
    connect(m_tabs, &QTabBar::customContextMenuRequested, this, [this](const QPoint &pt) {
        int i = m_tabs->tabAt(pt); if (i < 0) return; QMenu m;
        m.addAction(glyphIcon("plus"), tr("New tab"), this, [this] { addTab(QDir::homePath()); });
        m.addAction(glyphIcon("copy"), tr("Duplicate tab"), this, [this, i] { duplicateTab(i); });
        m.addAction(glyphIcon("window"), tr("Move tab to new window"), this, [this, i] { moveTabToWindow(i); });
        m.addSeparator(); m.addAction(glyphIcon("close"), tr("Close tab"), this, [this, i] { closeTab(i); });
        m.addAction(tr("Close other tabs"), this, [this, i] { for (int k = m_tabs->count() - 1; k >= 0; --k) if (k != i) closeTab(k); });
        m.exec(m_tabs->mapToGlobal(pt)); });
    connect(m_back, &QToolButton::clicked, this, [this] { cur()->back(); });
    connect(m_fwd, &QToolButton::clicked, this, [this] { cur()->forward(); });
    connect(m_up, &QToolButton::clicked, this, [this] { cur()->up(); });
    connect(m_refresh, &QToolButton::clicked, this, [this] { cur()->refresh(); });
    connect(m_histBtn, &QToolButton::clicked, this, [this] {
        QMenu m; auto h = cur()->history();
        for (int i = h.size() - 1; i >= 0 && h.size() - i <= 15; --i) { QString p = h[i]; auto *a = m.addAction(p == "recent://" ? tr("Recent") : p == "thispc://" ? tr("This PC") : p, this, [this, i] { cur()->restoreHistory(cur()->history(), i); }); a->setCheckable(true); a->setChecked(i == cur()->historyPos()); }
        m.exec(m_histBtn->mapToGlobal(QPoint(0, m_histBtn->height()))); });
    connect(m_addr, &AddressBar::pathEntered, this, [this](const QString &p) { navigateTo(p); });
    connect(m_search, &QLineEdit::returnPressed, this, &MainWindow::runSearch);
    connect(m_search, &QLineEdit::textChanged, this, [this](const QString &t) { if (t.isEmpty() && cur() && cur()->inSearchResults()) { cur()->cancelSearch(); cur()->navigate(cur()->currentPath(), false); } });
    connect(m_side, &Sidebar::navigateTo, this, &MainWindow::navigateTo);
    connect(m_side, &Sidebar::openInNewTab, this, [this](const QString &p) { addTab(p, false); });
    connect(m_side, &Sidebar::filesDropped, this, [this](const QStringList &s, const QString &d, bool copy) { if (d == trashFilesDir()) m_ops->trash(s); else m_ops->paste(s, d, !copy); });
    connect(m_side, &Sidebar::contextRequested, this, &MainWindow::showSidebarContext);
    connect(m_ops, &FileOps::started, this, [this](const QString &l) { m_progLbl->setText(l); m_prog->setRange(0, 100); m_prog->setValue(0); m_prog->show(); m_progLbl->show(); m_pauseBtn->show(); m_cancelBtn->show(); m_pauseBtn->setChecked(false); });
    connect(m_ops, &FileOps::progress, this, [this](int pct, const QString &l, double bps, int eta) {
        m_prog->setValue(pct);
        QString s = l + QString("  %1%").arg(pct); if (bps > 1) s += "  " + humanSize(qint64(bps)) + "/s"; if (eta > 0) s += tr("  %1 s left").arg(eta); m_progLbl->setText(s); });
    connect(m_ops, &FileOps::finished, this, [this] { QTimer::singleShot(400, this, [this] { if (!m_ops->busy()) { m_prog->hide(); m_progLbl->hide(); m_pauseBtn->hide(); m_cancelBtn->hide(); } }); });
    connect(m_ops, &FileOps::failed, this, [this](const QString &msg) { QMessageBox::warning(this, tr("File operation"), msg); });
    connect(m_ops, &FileOps::undoStateChanged, this, [this] { updateActions(); if (cur()) cur()->refresh(); });
    connect(m_ops, &FileOps::createdPaths, this, [this](const QStringList &) { if (cur()) cur()->refresh(); });
    connect(m_pauseBtn, &QToolButton::toggled, this, [this](bool on) { m_ops->pause(on); m_pauseBtn->setToolTip(on ? tr("Resume") : tr("Pause")); });
    connect(m_cancelBtn, &QToolButton::clicked, this, [this] { m_ops->cancel(); });
    connect(bDetails, &QToolButton::clicked, this, [this] { setPanel(m_panel == 1 ? 0 : 1); });
    connect(bPreview, &QToolButton::clicked, this, [this] { setPanel(m_panel == 2 ? 0 : 2); });
    connect(sbDetails, &QToolButton::clicked, this, [this] { cur()->setViewMode(ViewMode::Details); updateStatus(); });
    connect(sbIcons, &QToolButton::clicked, this, [this] { cur()->setViewMode(ViewMode::Large); updateStatus(); });
    connect(m_split, &QSplitter::splitterMoved, this, [this] { S().setValue("sidebarWidth", m_split->sizes().value(0)); });
}

void MainWindow::buildActions() {
    auto mk = [&](const QString &text, const QKeySequence &ks, std::function<void()> slot, const QString &icon = QString()) {
        auto *a = new QAction(text, this); if (!ks.isEmpty()) a->setShortcut(ks);
        if (!icon.isEmpty()) a->setIcon(glyphIcon(icon)); connect(a, &QAction::triggered, this, [slot] { slot(); }); addAction(a); return a; };
    aNewTab = mk(tr("New tab"), QKeySequence("Ctrl+T"), [this] { addTab(cur() && !cur()->isVirtual() ? cur()->currentPath() : QDir::homePath()); });
    aCloseTab = mk(tr("Close tab"), QKeySequence("Ctrl+W"), [this] { closeTab(m_tabs->currentIndex()); });
    aReopen = mk(tr("Reopen closed tab"), QKeySequence("Ctrl+Shift+T"), [this] { reopenClosed(); });
    aNextTab = mk(tr("Next tab"), QKeySequence("Ctrl+Tab"), [this] { m_tabs->setCurrentIndex((m_tabs->currentIndex() + 1) % m_tabs->count()); });
    aPrevTab = mk(tr("Previous tab"), QKeySequence("Ctrl+Shift+Tab"), [this] { m_tabs->setCurrentIndex((m_tabs->currentIndex() + m_tabs->count() - 1) % m_tabs->count()); });
    aNewWin = mk(tr("New window"), QKeySequence("Ctrl+N"), [this] { auto *w = new MainWindow({QDir::homePath()}); w->setAttribute(Qt::WA_DeleteOnClose); w->show(); });
    aCut = mk(tr("Cut"), QKeySequence("Ctrl+X"), [this] { copyToClipboard(true); }, "cut");
    aCopy = mk(tr("Copy"), QKeySequence("Ctrl+C"), [this] { copyToClipboard(false); }, "copy");
    aPaste = mk(tr("Paste"), QKeySequence("Ctrl+V"), [this] { paste(); }, "paste");
    aRename = mk(tr("Rename"), QKeySequence("F2"), [this] { renameSelected(); }, "rename");
    aDelete = mk(tr("Delete"), QKeySequence("Del"), [this] { deleteSelected(false); }, "delete");
    mk(tr("Delete"), QKeySequence("Ctrl+D"), [this] { deleteSelected(false); });
    aPermDelete = mk(tr("Delete permanently"), QKeySequence("Shift+Del"), [this] { deleteSelected(true); });
    aUndo = mk(tr("Undo"), QKeySequence("Ctrl+Z"), [this] { m_ops->undo(); }, "undo");
    aRedo = mk(tr("Redo"), QKeySequence("Ctrl+Y"), [this] { m_ops->redo(); }, "redo");
    mk(tr("Redo"), QKeySequence("Ctrl+Shift+Z"), [this] { m_ops->redo(); });
    aBack = mk(tr("Back"), QKeySequence("Alt+Left"), [this] { cur()->back(); });
    aFwd = mk(tr("Forward"), QKeySequence("Alt+Right"), [this] { cur()->forward(); });
    aUp = mk(tr("Up"), QKeySequence("Alt+Up"), [this] { cur()->up(); });
    mk(tr("Up"), QKeySequence("Backspace"), [this] { if (!m_search->hasFocus() && !(QApplication::focusWidget() && qobject_cast<QLineEdit *>(QApplication::focusWidget()))) cur()->up(); });
    aRefresh = mk(tr("Refresh"), QKeySequence("F5"), [this] { cur()->refresh(); });
    mk(tr("Refresh"), QKeySequence("Ctrl+R"), [this] { cur()->refresh(); });
    aAddr = mk(tr("Address bar"), QKeySequence("Ctrl+L"), [this] { m_addr->startEdit(); });
    mk(tr("Address bar"), QKeySequence("Alt+D"), [this] { m_addr->startEdit(); });
    mk(tr("Address bar"), QKeySequence("F4"), [this] { m_addr->startEdit(); });
    aSearch = mk(tr("Search"), QKeySequence("Ctrl+F"), [this] { focusSearch(); });
    mk(tr("Search"), QKeySequence("Ctrl+E"), [this] { focusSearch(); });
    mk(tr("Search"), QKeySequence("F3"), [this] { focusSearch(); });
    aNewFolder = mk(tr("New folder"), QKeySequence("Ctrl+Shift+N"), [this] { createFolder(); }, "new");
    aProps = mk(tr("Properties"), QKeySequence("Alt+Return"), [this] { auto p = cur()->selectedPaths(); showProperties(p.isEmpty() ? QStringList{cur()->currentPath()} : p); }, "props");
    aCopyPath = mk(tr("Copy as path"), QKeySequence("Ctrl+Shift+C"), [this] { auto p = cur()->selectedPaths(); if (p.isEmpty()) p << cur()->currentPath(); QStringList q; for (auto &s : p) q << "\"" + s + "\""; QApplication::clipboard()->setText(q.join("\n")); toast(tr("Path copied")); });
    aHidden = mk(tr("Show hidden files"), QKeySequence("Ctrl+H"), [this] { S().setValue("showHidden", !S().value("showHidden", false).toBool()); applyAllSettings(); });
    aDetailsPane = mk(tr("Details pane"), QKeySequence("Alt+Shift+P"), [this] { setPanel(m_panel == 1 ? 0 : 1); });
    aPreviewPane = mk(tr("Preview pane"), QKeySequence("Alt+P"), [this] { setPanel(m_panel == 2 ? 0 : 2); });
    aSplit = mk(tr("Split view (dual pane)"), QKeySequence("Ctrl+Shift+D"), [this] { toggleSplit(); });
    aSwitchPane = mk(tr("Switch pane"), QKeySequence("F6"), [this] { if (splitActive()) { setActivePane(!m_act2); cur()->activeView()->setFocus(); } });
    aSidebar = mk(tr("Navigation pane"), QKeySequence("Ctrl+B"), [this] { bool v = !m_side->isVisible(); m_side->setVisible(v); S().setValue("sidebarVisible", v); });
    aTerminal = mk(tr("Open in terminal"), QKeySequence("Ctrl+Alt+T"), [this] { openTerminal(cur()->isVirtual() ? QDir::homePath() : cur()->currentPath()); }, "terminal");
    aEscape = mk(tr("Cancel"), QKeySequence("Esc"), [this] { if (cur()->searching() || cur()->inSearchResults()) { m_search->clear(); cur()->cancelSearch(); cur()->navigate(cur()->currentPath(), false); } else if (m_quick && m_quick->isVisible()) m_quick->hide(); });
    for (int i = 0; i < 8; ++i) mk(tr("View %1").arg(i + 1), QKeySequence(QString("Ctrl+%1").arg(i + 1)), [this, i] { cur()->setViewMode(ViewMode(i)); updateStatus(); });
    mk(tr("Open"), QKeySequence("Ctrl+O"), [this] { doOpen(cur()->selectedPaths()); });
    mk(tr("Quit"), QKeySequence("Ctrl+Q"), [] { qApp->closeAllWindows(); });
    connect(bNew->menu(), &QMenu::aboutToShow, this, [this] { bNew->menu()->clear(); newItemMenu(bNew->menu()); });
    connect(bCut, &QToolButton::clicked, aCut, &QAction::trigger); connect(bCopy, &QToolButton::clicked, aCopy, &QAction::trigger);
    connect(bPaste, &QToolButton::clicked, aPaste, &QAction::trigger); connect(bRename, &QToolButton::clicked, aRename, &QAction::trigger);
    connect(bDelete, &QToolButton::clicked, aDelete, &QAction::trigger);
    connect(bShare->menu(), &QMenu::aboutToShow, this, [this] {
        auto *m = bShare->menu(); m->clear(); auto p = cur()->selectedPaths();
        if (p.size() != 1 || QFileInfo(p[0]).isDir()) { m->addAction(tr("Select a single file to see applications"))->setEnabled(false); return; }
        QMenu *src = openWithMenu(p[0]); for (auto *a : src->actions()) { a->setParent(m); m->addAction(a); } });
}
void MainWindow::createFolder() {
    QString d = dirForNew(); QString base = tr("New folder"), n = base; int i = 2; while (QFileInfo::exists(d + "/" + n)) n = base + QString(" (%1)").arg(i++);
    m_ops->newFolder(d, base); cur()->editWhenAppears(d + "/" + n);
}

void MainWindow::buildMenus() {
    connect(bSort->menu(), &QMenu::aboutToShow, this, [this] {
        QMenu *m = bSort->menu(); m->clear(); auto *g = new QActionGroup(m); int sc = cur()->model()->sortColumn();
        struct C { int col; const char *n; };
        for (C c : {C{DirModel::CName, "Name"}, C{DirModel::CModified, "Date modified"}, C{DirModel::CCreated, "Date created"}, C{DirModel::CType, "Type"}, C{DirModel::CSize, "Size"}, C{DirModel::CPerms, "Permissions"}, C{DirModel::COwner, "Owner"}}) {
            auto *a = m->addAction(tr(c.n)); a->setCheckable(true); a->setChecked(sc == c.col); g->addAction(a);
            connect(a, &QAction::triggered, this, [this, c] { cur()->model()->sort(c.col, cur()->model()->sortOrder()); }); }
        m->addSeparator(); auto *g2 = new QActionGroup(m); Qt::SortOrder so = cur()->model()->sortOrder();
        auto *asc = m->addAction(tr("Ascending")); asc->setCheckable(true); asc->setChecked(so == Qt::AscendingOrder); g2->addAction(asc);
        auto *desc = m->addAction(tr("Descending")); desc->setCheckable(true); desc->setChecked(so == Qt::DescendingOrder); g2->addAction(desc);
        m->addSeparator(); { auto *gm = m->addMenu(tr("Group by")); auto *gg = new QActionGroup(gm); int cg = cur()->model()->group();
            for (auto pr : QList<QPair<QString, int>>{{tr("(None)"), DirModel::GNone}, {tr("Name"), DirModel::GName}, {tr("Type"), DirModel::GType}, {tr("Date modified"), DirModel::GDate}, {tr("Size"), DirModel::GSize}}) {
                auto *a = gm->addAction(pr.first); a->setCheckable(true); a->setChecked(cg == pr.second); gg->addAction(a); int gv = pr.second;
                connect(a, &QAction::triggered, this, [this, gv] { cur()->setGroup(gv); }); } }
        connect(asc, &QAction::triggered, this, [this] { cur()->model()->sort(cur()->model()->sortColumn(), Qt::AscendingOrder); });
        connect(desc, &QAction::triggered, this, [this] { cur()->model()->sort(cur()->model()->sortColumn(), Qt::DescendingOrder); }); });
    connect(bView->menu(), &QMenu::aboutToShow, this, [this] {
        QMenu *m = bView->menu(); m->clear(); auto *g = new QActionGroup(m); int i = 0;
        for (ViewMode vm : {ViewMode::XL, ViewMode::Large, ViewMode::Medium, ViewMode::Small, ViewMode::List, ViewMode::Details, ViewMode::Tiles, ViewMode::Content}) {
            auto *a = m->addAction(viewModeName(vm) + "\tCtrl+" + QString::number(++i)); a->setCheckable(true); a->setChecked(cur()->viewMode() == vm); g->addAction(a);
            connect(a, &QAction::triggered, this, [this, vm] { cur()->setViewMode(vm); updateStatus(); }); }
        m->addSeparator();
        auto *h = m->addAction(tr("Show hidden files")); h->setCheckable(true); h->setChecked(S().value("showHidden", false).toBool()); connect(h, &QAction::triggered, aHidden, &QAction::trigger);
        auto *sp = m->addAction(tr("Split view (dual pane)")); sp->setCheckable(true); sp->setChecked(splitActive()); connect(sp, &QAction::triggered, aSplit, &QAction::trigger);
        auto *sb = m->addAction(tr("Navigation pane")); sb->setCheckable(true); sb->setChecked(m_side->isVisible()); connect(sb, &QAction::triggered, aSidebar, &QAction::trigger);
        auto *dp = m->addAction(tr("Details pane")); dp->setCheckable(true); dp->setChecked(m_panel == 1); connect(dp, &QAction::triggered, aDetailsPane, &QAction::trigger);
        auto *pp = m->addAction(tr("Preview pane")); pp->setCheckable(true); pp->setChecked(m_panel == 2); connect(pp, &QAction::triggered, aPreviewPane, &QAction::trigger); });
    connect(bFilter->menu(), &QMenu::aboutToShow, this, [this] {
        QMenu *m = bFilter->menu(); m->clear(); auto *g = new QActionGroup(m);
        struct F { const char *n; const char *k; };
        for (F f : {F{"All items", ""}, F{"Folders only", "folders"}, F{"Images", "image"}, F{"Videos", "video"}, F{"Audio", "audio"}, F{"Documents", "doc"}, F{"Archives", "archive"}, F{"Code", "code"}, F{"Text", "text"}}) {
            auto *a = m->addAction(tr(f.n)); a->setCheckable(true); a->setChecked(m_typeFilter == f.k); g->addAction(a);
            connect(a, &QAction::triggered, this, [this, f] { m_typeFilter = f.k; for (int i = 0; i < m_stack->count(); ++i) static_cast<FolderView *>(m_stack->widget(i))->model()->setTypeFilter(m_typeFilter); bFilter->setText(m_typeFilter.isEmpty() ? tr("Filter") : tr(f.n)); updateStatus(); }); } });
    {
        auto *m = new QMenu(this); m_searchOpts->setMenu(m);
        connect(m, &QMenu::aboutToShow, this, [this, m] {
            m->clear();
            auto chk = [&](const QString &t, bool on, std::function<void(bool)> f) { auto *a = m->addAction(t); a->setCheckable(true); a->setChecked(on); connect(a, &QAction::toggled, this, [f](bool b) { f(b); }); };
            chk(tr("Include subfolders"), m_so.subfolders, [this](bool b) { m_so.subfolders = b; });
            chk(tr("Case sensitive"), m_so.caseSensitive, [this](bool b) { m_so.caseSensitive = b; });
            chk(tr("Search file contents"), m_so.content, [this](bool b) { m_so.content = b; });
            m->addSeparator();
            auto *tm = m->addMenu(tr("Type")); auto *tg = new QActionGroup(tm);
            struct F { const char *n; const char *k; };
            for (F f : {F{"Any", ""}, F{"Folder", "folders"}, F{"Image", "image"}, F{"Video", "video"}, F{"Audio", "audio"}, F{"Document", "doc"}, F{"Archive", "archive"}}) { auto *a = tm->addAction(tr(f.n)); a->setCheckable(true); a->setChecked(m_so.cat == f.k); tg->addAction(a); connect(a, &QAction::triggered, this, [this, f] { m_so.cat = f.k; }); }
            auto *sm = m->addMenu(tr("Size")); auto *sg = new QActionGroup(sm);
            struct Z { const char *n; qint64 mn, mx; };
            for (Z z : {Z{"Any", -1, -1}, Z{"Empty (0 KB)", 0, 0}, Z{"Small (up to 1 MB)", 1, 1 << 20}, Z{"Medium (1 to 100 MB)", 1 << 20, 100LL << 20}, Z{"Large (over 100 MB)", 100LL << 20, -1}}) { auto *a = sm->addAction(tr(z.n)); a->setCheckable(true); a->setChecked(m_so.minSize == z.mn && m_so.maxSize == z.mx); sg->addAction(a); connect(a, &QAction::triggered, this, [this, z] { m_so.minSize = z.mn; m_so.maxSize = z.mx; }); }
            auto *dm = m->addMenu(tr("Date modified")); auto *dg = new QActionGroup(dm);
            struct Dd { const char *n; int days; };
            for (Dd d : {Dd{"Any", 0}, Dd{"Today", 1}, Dd{"Past week", 7}, Dd{"Past month", 30}, Dd{"Past year", 365}}) { auto *a = dm->addAction(tr(d.n)); a->setCheckable(true); a->setChecked((d.days == 0 && !m_so.since.isValid()) || (d.days && m_so.since == QDate::currentDate().addDays(-(d.days - 1)))); dg->addAction(a); connect(a, &QAction::triggered, this, [this, d] { m_so.since = d.days ? QDate::currentDate().addDays(-(d.days - 1)) : QDate(); }); }
        });
    }
    connect(bMore->menu(), &QMenu::aboutToShow, this, [this] {
        QMenu *m = bMore->menu(); m->clear();
        auto addChk = [&](QMenu *mm, const QString &t, bool on, std::function<void(bool)> f) { auto *a = mm->addAction(t); a->setCheckable(true); a->setChecked(on); connect(a, &QAction::triggered, this, [f](bool b) { f(b); }); return a; };
        m->addAction(glyphIcon("undo"), tr("Undo\tCtrl+Z"), aUndo, &QAction::trigger)->setEnabled(m_ops->canUndo());
        m->addAction(glyphIcon("redo"), tr("Redo\tCtrl+Y"), aRedo, &QAction::trigger)->setEnabled(m_ops->canRedo());
        m->addAction(tr("Select all\tCtrl+A"), this, [this] { cur()->activeView()->selectAll(); });
        m->addAction(tr("Select none"), this, [this] { cur()->activeView()->clearSelection(); });
        m->addAction(tr("Invert selection"), this, [this] { auto *md = cur()->model(); if (md->rowCount()) cur()->activeView()->selectionModel()->select(QItemSelection(md->index(0, 0), md->index(md->rowCount() - 1, DirModel::NCols - 1)), QItemSelectionModel::Toggle); });
        m->addSeparator();
        m->addAction(glyphIcon("terminal"), tr("Open in terminal\tCtrl+Alt+T"), aTerminal, &QAction::trigger);
        m->addAction(glyphIcon("props"), tr("Properties\tAlt+Enter"), aProps, &QAction::trigger);
        m->addAction(tr("Open new window\tCtrl+N"), aNewWin, &QAction::trigger);
        m->addSeparator();
        auto *opt = m->addMenu(glyphIcon("props"), tr("Options"));
        auto *th = opt->addMenu(tr("Theme")); auto *tg = new QActionGroup(th);
        auto *td = th->addAction(tr("Dark")); td->setCheckable(true); td->setChecked(T.dark); tg->addAction(td); connect(td, &QAction::triggered, this, [this] { toggleTheme(true); });
        auto *tl = th->addAction(tr("Light")); tl->setCheckable(true); tl->setChecked(!T.dark); tg->addAction(tl); connect(tl, &QAction::triggered, this, [this] { toggleTheme(false); });
        auto *ac = opt->addMenu(tr("Accent color"));
        for (auto pr : QList<QPair<QString, QString>>{{"Blue", "#0078D4"}, {"Teal", "#038387"}, {"Green", "#107C10"}, {"Purple", "#8764B8"}, {"Pink", "#E3008C"}, {"Orange", "#CA5010"}, {"Red", "#C42B1C"}}) { QPixmap pm(14, 14); pm.fill(QColor(pr.second)); ac->addAction(QIcon(pm), pr.first, this, [this, pr] { S().setValue("accent", pr.second); applyAllSettings(); }); }
        ac->addAction(tr("Custom..."), this, [this] { QColor c = QColorDialog::getColor(T.accent, this); if (c.isValid()) { S().setValue("accent", c.name()); applyAllSettings(); } });
        auto *dn = opt->addMenu(tr("Density"));
        for (int d = 0; d < 2; ++d) { auto *a = dn->addAction(d ? tr("Comfortable") : tr("Compact"), this, [this, d] { S().setValue("density", d); applyAllSettings(); }); a->setCheckable(true); a->setChecked(T.density == d); }
        auto *fs = opt->addMenu(tr("Font size"));
        for (int sz : {9, 10, 11, 12, 14}) { auto *a = fs->addAction(QString::number(sz) + " pt", this, [this, sz] { S().setValue("fontSize", sz); applyAllSettings(); }); a->setCheckable(true); a->setChecked(T.fontSize == sz); }
        opt->addAction(tr("Font family..."), this, [this] { bool ok; QFont f = QFontDialog::getFont(&ok, qApp->font(), this); if (ok) { S().setValue("fontFamily", f.family()); applyAllSettings(); } });
        auto *tz = opt->addMenu(tr("Thumbnail size"));
        for (auto pr : QList<QPair<QString, int>>{{"Small (128 px)", 128}, {"Normal (256 px)", 256}, {"High quality (384 px)", 384}}) { auto *a = tz->addAction(pr.first, this, [this, pr] { S().setValue("thumbSize", pr.second); T.thumbSize = pr.second; }); a->setCheckable(true); a->setChecked(T.thumbSize == pr.second); }
        { auto *lg = opt->addMenu(tr("Language")); for (auto pr : QList<QPair<QString, QString>>{{"English", "en"}, {"العربية", "ar"}}) { auto *a = lg->addAction(pr.first, this, [this, pr] { S().setValue("lang", pr.second); toast(tr("Restart the app to apply the language")); }); a->setCheckable(true); a->setChecked(S().value("lang", "en").toString() == pr.second); } }
        opt->addSeparator();
        addChk(opt, tr("Single-click to open items"), S().value("singleClick", false).toBool(), [this](bool b) { S().setValue("singleClick", b); applyAllSettings(); });
        addChk(opt, tr("Always show full (classic) context menu"), S().value("classicMenu", false).toBool(), [](bool b) { S().setValue("classicMenu", b); });
        auto *sec = opt->addMenu(tr("Navigation pane sections"));
        for (auto pr : QList<QPair<QString, QString>>{{"Recent", "recent"}, {"Pinned", "pinned"}, {"This PC", "thispc"}, {"Network", "network"}, {"Trash", "trash"}})
            addChk(sec, pr.first, !m_side->hiddenSections.contains(pr.second), [this, pr](bool on) { if (on) m_side->hiddenSections.remove(pr.second); else m_side->hiddenSections.insert(pr.second); S().setValue("hiddenSections", QStringList(m_side->hiddenSections.begin(), m_side->hiddenSections.end())); m_side->rebuild(); });
        opt->addAction(tr("Use this folder as startup folder"), this, [this] { if (!cur()->isVirtual()) { S().setValue("startFolder", cur()->currentPath()); toast(tr("Startup folder set")); } });
        opt->addAction(tr("Clear thumbnail cache"), this, [] { QDir(QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/thumbs").removeRecursively(); });
        opt->addSeparator();
        opt->addAction(tr("Export settings..."), this, [this] { QString f = QFileDialog::getSaveFileName(this, tr("Export settings"), "explorer-settings.ini"); if (f.isEmpty()) return; QSettings out(f, QSettings::IniFormat); for (auto &k : S().allKeys()) if (!k.startsWith("session/") && k != "geometry") out.setValue(k, S().value(k)); out.sync(); });
        opt->addAction(tr("Import settings..."), this, [this] { QString f = QFileDialog::getOpenFileName(this, tr("Import settings"), QString(), "*.ini"); if (f.isEmpty()) return; QSettings in(f, QSettings::IniFormat); for (auto &k : in.allKeys()) S().setValue(k, in.value(k)); applyAllSettings(); });
        m->addSeparator();
        m->addAction(tr("About Explorer"), this, [this] { QMessageBox::about(this, tr("About Explorer"), tr("Explorer 0.1 for Linux\nA Windows 11-style file manager built with Qt 6 and C++.\nOffline only: no telemetry, no network access.")); });
    });
}

// ---------------- tabs ----------------
int MainWindow::addTab(const QString &path, bool activate) {
    auto *v = new FolderView; v->setSingleClick(S().value("singleClick", false).toBool());
    v->model()->setShowHidden(S().value("showHidden", false).toBool()); v->model()->setTypeFilter(m_typeFilter);
    v->setHeaderState(S().value("detailsHeader").toByteArray());
    int idx = m_stack->addWidget(v); m_tabs->insertTab(idx, folderIcon(), tr("Loading"));
    auto *cl = new QToolButton; cl->setIcon(glyphIcon("close")); cl->setIconSize(QSize(10, 10)); cl->setAutoRaise(true); cl->setToolTip(tr("Close tab")); cl->setFixedSize(18, 18); cl->setFocusPolicy(Qt::NoFocus);
    m_tabs->setTabButton(idx, QTabBar::RightSide, cl);
    connect(cl, &QToolButton::clicked, this, [this, v] { int i = m_stack->indexOf(v); if (i >= 0) closeTab(i); });
    connectView(v); connect(v, &FolderView::focused, this, [this] { if (m_pane2) setActivePane(false); });
    if (!path.isEmpty()) v->navigate(path);
    if (activate) m_tabs->setCurrentIndex(idx);
    return idx;
}
void MainWindow::connectView(FolderView *v) {
    connect(v, &FolderView::pathChanged, this, [this, v](const QString &p) {
        int i = m_stack->indexOf(v); if (i >= 0) { m_tabs->setTabText(i, v->title()); m_tabs->setTabToolTip(i, p); m_tabs->setTabIcon(i, p == trashFilesDir() ? glyphIcon("delete") : p.contains("://") ? glyphIcon("desktop") : folderIcon()); }
        if (v == cur()) { updateNav(); m_side->setCurrent(p); setWindowTitle(v->title() + " - Explorer"); if (!v->searching() && !v->inSearchResults()) m_search->clear(); }
        m_sessionTimer.start(); });
    connect(v, &FolderView::selectionChanged, this, [this, v] { if (v == cur()) { updateStatus(); updateActions(); updatePanel(); } });
    connect(v, &FolderView::statusChanged, this, [this, v] { if (v == cur()) updateStatus(); });
    connect(v, &FolderView::newTabRequested, this, [this](const QString &p) { addTab(p, false); });
    connect(v, &FolderView::contextMenuRequested, this, [this](const QPoint &pt, bool onItem) { showContext(pt, onItem); });
    connect(v, &FolderView::quickLookRequested, this, [this] { quickLook(); });
    connect(v, &FolderView::fileActivated, this, [this](const QString &p) { doOpen({p}); });
    connect(v, &FolderView::errorMessage, this, [this](const QString &m) { QMessageBox::warning(this, tr("Explorer"), m); updateNav(); });
    connect(v, &FolderView::searchStateChanged, this, [this, v](bool running) { if (v == cur()) { if (running) statusBar()->showMessage(tr("Searching..."), 0); else statusBar()->clearMessage(); updateStatus(); } });
    connect(v->model(), &DirModel::dropRequested, this, [this](const QStringList &s, const QString &d, bool copy) {
        bool sameDir = true; for (auto &x : s) if (QFileInfo(x).absolutePath() != d) sameDir = false; if (sameDir && !copy) return; m_ops->paste(s, d, !copy); });
    connect(v->model(), &DirModel::renameRequested, this, [this, v](const QString &p, const QString &n) { m_ops->rename(p, n); v->model()->refresh(); });
    connect(v, &FolderView::viewModeChanged, this, [this](ViewMode) { updateStatus(); });
    connect(v->model(), &DirModel::layoutChanged, this, [this] { updateStatus(); });
    if (auto *tr = v->findChild<QTreeView *>()) {
        connect(tr->header(), &QHeaderView::sectionResized, this, [tr] { S().setValue("detailsHeader", tr->header()->saveState()); });
        connect(tr->header(), &QHeaderView::sectionMoved, this, [tr] { S().setValue("detailsHeader", tr->header()->saveState()); }); }
}
void MainWindow::onTabChanged(int idx) {
    if (idx < 0) return; m_stack->setCurrentIndex(idx); auto *v = cur();
    updateNav(); updateStatus(); updateActions(); updatePanel(); m_side->setCurrent(v->currentPath()); setWindowTitle(v->title() + " - Explorer");
    v->activeView()->setFocus(); m_sessionTimer.start();
}
void MainWindow::closeTab(int idx) {
    if (idx < 0 || idx >= m_tabs->count()) return;
    if (m_tabs->count() == 1) { close(); return; }
    auto *v = static_cast<FolderView *>(m_stack->widget(idx));
    m_closed.push_back({v->history(), v->historyPos()}); if (m_closed.size() > 20) m_closed.pop_front();
    m_tabs->blockSignals(true); m_tabs->removeTab(idx); m_tabs->blockSignals(false);
    m_stack->removeWidget(v); v->deleteLater(); onTabChanged(m_tabs->currentIndex());
}
void MainWindow::reopenClosed() {
    if (m_closed.isEmpty()) return; ClosedTab c = m_closed.takeLast();
    int i = addTab(QString(), true); static_cast<FolderView *>(m_stack->widget(i))->restoreHistory(c.hist, c.pos);
}
void MainWindow::duplicateTab(int idx) {
    auto *v = static_cast<FolderView *>(m_stack->widget(idx)); int i = addTab(QString(), true);
    static_cast<FolderView *>(m_stack->widget(i))->restoreHistory(v->history(), v->historyPos());
}
void MainWindow::moveTabToWindow(int idx) {
    if (m_tabs->count() < 2) return; auto *v = static_cast<FolderView *>(m_stack->widget(idx)); QString p = v->currentPath();
    auto *w = new MainWindow({p}); w->setAttribute(Qt::WA_DeleteOnClose); w->show();
    m_tabs->blockSignals(true); m_tabs->removeTab(idx); m_tabs->blockSignals(false); m_stack->removeWidget(v); v->deleteLater(); onTabChanged(m_tabs->currentIndex());
}
bool MainWindow::eventFilter(QObject *o, QEvent *e) {
    if (o == m_tabs && e->type() == QEvent::MouseButtonRelease && static_cast<QMouseEvent *>(e)->button() == Qt::MiddleButton) {
        int i = m_tabs->tabAt(static_cast<QMouseEvent *>(e)->pos()); if (i >= 0) { closeTab(i); return true; } }
    if (o == m_tabs && e->type() == QEvent::MouseButtonDblClick && static_cast<QMouseEvent *>(e)->button() == Qt::LeftButton && m_tabs->tabAt(static_cast<QMouseEvent *>(e)->pos()) < 0) { addTab(QDir::homePath()); return true; }
    return QMainWindow::eventFilter(o, e);
}
void MainWindow::navigateTo(const QString &p) { cur()->navigate(p); cur()->activeView()->setFocus(); }

// ---------------- state ----------------
void MainWindow::updateNav() {
    auto *v = cur(); if (!v) return;
    m_back->setEnabled(v->canBack()); m_fwd->setEnabled(v->canForward()); m_up->setEnabled(!v->isVirtual() && v->currentPath() != "/");
    m_addr->setPath(v->currentPath(), v->inSearchResults() ? tr("Search results") : QString());
}
void MainWindow::updateActions() {
    auto *v = cur(); if (!v) return; auto sel = v->selectedEntries(); bool any = !sel.isEmpty(); bool ro = v->isVirtual() || v->inSearchResults();
    aCut->setEnabled(any); aCopy->setEnabled(any); aDelete->setEnabled(any); aPermDelete->setEnabled(any); aRename->setEnabled(any);
    bCut->setEnabled(any); bCopy->setEnabled(any); bRename->setEnabled(any); bDelete->setEnabled(any); bShare->setEnabled(sel.size() == 1 && !sel[0].isDir);
    bPaste->setEnabled(!ro); aPaste->setEnabled(!ro); bNew->setEnabled(!ro);
    aUndo->setEnabled(m_ops->canUndo()); aRedo->setEnabled(m_ops->canRedo());
    bDetails->setChecked(m_panel == 1); bPreview->setChecked(m_panel == 2);
}
void MainWindow::updateStatus() {
    auto *v = cur(); if (!v) return; auto *m = v->model();
    int n = m->rowCount(); m_lblItems->setText(tr("%1 item%2").arg(n).arg(n == 1 ? "" : "s"));
    auto sel = v->selectedEntries();
    if (sel.isEmpty()) m_lblSel->setText(QString());
    else { qint64 tot = 0; bool files = false; for (auto &e : sel) if (!e.isDir) { tot += e.size; files = true; }
        m_lblSel->setText("   |   " + tr("%1 item%2 selected").arg(sel.size()).arg(sel.size() == 1 ? "" : "s") + (files ? "   " + humanSize(tot) : QString())); }
    if (!v->isVirtual()) { QStorageInfo si(v->currentPath()); if (si.isValid() && si.bytesTotal() > 0) m_lblFree->setText(tr("%1 free of %2   ").arg(humanSize(si.bytesAvailable()), humanSize(si.bytesTotal()))); else m_lblFree->clear(); } else m_lblFree->clear();
    sbDetails->setChecked(v->viewMode() == ViewMode::Details); sbIcons->setChecked(v->viewMode() == ViewMode::Large);
}
void MainWindow::setPanel(int mode) {
    m_panel = mode; m_pane->setVisible(mode != 0); S().setValue("panel", mode);
    m_pane->setMode(mode == 2 ? PreviewWidget::Preview : PreviewWidget::Details);
    bDetails->setChecked(mode == 1); bPreview->setChecked(mode == 2); updatePanel();
    if (mode) { auto sz = m_split->sizes(); if (sz.size() == 3 && sz[2] < 200) { sz[1] = qMax(300, sz[1] - (300 - sz[2])); sz[2] = 300; m_split->setSizes(sz); } }
}
void MainWindow::updatePanel() { if (m_panel && cur()) m_pane->setPaths(cur()->selectedPaths(), cur()->currentPath()); }
void MainWindow::toast(const QString &msg) { statusBar()->showMessage(msg, 3000); }
QString MainWindow::dirForNew() const { return cur()->isVirtual() ? QDir::homePath() : cur()->currentPath(); }

void MainWindow::applyAllSettings() {
    T.dark = S().value("dark", true).toBool(); T.accent = QColor(S().value("accent", "#0078D4").toString());
    T.fontSize = S().value("fontSize", 10).toInt(); T.fontFamily = S().value("fontFamily").toString(); T.density = S().value("density", 0).toInt(); T.thumbSize = S().value("thumbSize", 256).toInt();
    applyTheme(*qApp);
    for (auto *w : windows()) { for (int i = 0; i < w->m_stack->count(); ++i) { auto *v = static_cast<FolderView *>(w->m_stack->widget(i)); v->model()->setShowHidden(S().value("showHidden", false).toBool()); v->setSingleClick(S().value("singleClick", false).toBool()); } w->m_side->rebuild(); w->update(); }
}
void MainWindow::toggleTheme(bool dark) { S().setValue("dark", dark); applyAllSettings(); }

void MainWindow::saveSession() {
    if (!m_primary) return;
    QStringList tabs;
    for (int i = 0; i < m_stack->count(); ++i) { auto *v = static_cast<FolderView *>(m_stack->widget(i)); tabs << v->history().join('\n') + "\n" + QString::number(v->historyPos()); }
    S().setValue("session/tabs", tabs); S().setValue("session/active", m_tabs->currentIndex()); S().setValue("geometry", saveGeometry()); S().sync();
}
void MainWindow::closeEvent(QCloseEvent *e) { saveSession(); S().setValue("sidebarWidth", m_split->sizes().value(0)); QMainWindow::closeEvent(e); }

// ---------------- opening ----------------
void MainWindow::doOpen(const QStringList &paths) {
    if (paths.size() == 1 && QFileInfo(paths[0]).isDir()) { navigateTo(paths[0]); return; }
    for (auto &p : paths) {
        if (QFileInfo(p).isDir()) { addTab(p, false); continue; }
        QStringList rec = S().value("recentFiles").toStringList(); rec.removeAll(p); rec.prepend(p); while (rec.size() > 40) rec.removeLast(); S().setValue("recentFiles", rec);
        if (!QDesktopServices::openUrl(QUrl::fromLocalFile(p))) QMessageBox::information(this, tr("Open"), tr("No application is associated with this file type, or the desktop opener (xdg-open) is not available."));
    }
}
static QVector<QPair<QString, QString>> appsForMime(const QString &mime) {
    QVector<QPair<QString, QString>> out; QSet<QString> seen;
    for (auto &d : QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation)) {
        QDirIterator it(d, {"*.desktop"}, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) { it.next(); QSettings df(it.filePath(), QSettings::IniFormat); df.beginGroup("Desktop Entry");
            if (df.value("NoDisplay").toBool() || df.value("Type").toString() != "Application") continue;
            QString mt = df.value("MimeType").toStringList().join(";") + ";";
            if (!mt.contains(mime + ";")) continue; QString id = it.fileName(); if (seen.contains(id)) continue; seen << id; out << qMakePair(df.value("Name").toString(), it.filePath()); } }
    return out;
}
QMenu *MainWindow::openWithMenu(const QString &path) {
    auto *m = new QMenu(this); QMimeDatabase db; auto mt = db.mimeTypeForFile(path);
    QStringList mimes = QStringList{mt.name()} + mt.allAncestors(); QSet<QString> seen; int n = 0;
    for (auto &mm : mimes) for (auto &app : appsForMime(mm)) { if (seen.contains(app.second) || n > 12) continue; seen << app.second; ++n; QString df = app.second; m->addAction(app.first, this, [this, path, df] { openWith(path, df); }); }
    if (n == 0) m->addAction(tr("No other applications found"))->setEnabled(false);
    m->addSeparator(); m->addAction(tr("Open with default application"), this, [this, path] { doOpen({path}); });
    return m;
}
void MainWindow::openWith(const QString &path, const QString &desktopFile) {
    QSettings df(desktopFile, QSettings::IniFormat); df.beginGroup("Desktop Entry"); QString exec = df.value("Exec").toString();
    QString q = "\"" + path + "\""; QString u = "\"" + QUrl::fromLocalFile(path).toString() + "\"";
    exec.replace("%f", q).replace("%F", q).replace("%u", u).replace("%U", u); exec.remove(QRegularExpression("%[a-zA-Z]"));
    QStringList parts = QProcess::splitCommand(exec); if (parts.isEmpty()) return; QString prog = parts.takeFirst();
    if (!QProcess::startDetached(prog, parts)) QMessageBox::warning(this, tr("Open with"), tr("Could not launch %1").arg(prog));
}
void MainWindow::openTerminal(const QString &dir) {
#ifdef Q_OS_WIN
    if (QProcess::startDetached("cmd.exe", {"/c", "start", "cmd.exe", "/K"}, QDir::toNativeSeparators(dir))) return;
    return;
#endif
    QStringList cands; QString env = qEnvironmentVariable("TERMINAL"); if (!env.isEmpty()) cands << env;
    cands << "x-terminal-emulator" << "gnome-terminal" << "konsole" << "xfce4-terminal" << "kitty" << "alacritty" << "tilix" << "mate-terminal" << "lxterminal" << "foot" << "xterm";
    for (auto &c : cands) { QString exe = QStandardPaths::findExecutable(c); if (exe.isEmpty()) continue;
        QStringList args; QString b = QFileInfo(exe).fileName();
        if (b == "gnome-terminal" || b == "mate-terminal" || b == "tilix" || b == "xfce4-terminal") args << "--working-directory=" + dir; else if (b == "konsole") args << "--workdir" << dir; else if (b == "alacritty" || b == "foot") args << "--working-directory" << dir; else if (b == "kitty") args << "--directory" << dir;
        if (QProcess::startDetached(exe, args, dir)) return; }
    QMessageBox::information(this, tr("Open in terminal"), tr("No terminal emulator was found. Set the TERMINAL environment variable."));
}

// ---------------- clipboard / delete / rename ----------------
void MainWindow::copyToClipboard(bool cut) {
    auto p = cur()->selectedPaths(); if (p.isEmpty()) return;
    auto *md = new QMimeData; QList<QUrl> urls; QByteArray gnome = cut ? "cut" : "copy";
    for (auto &s : p) { urls << QUrl::fromLocalFile(s); gnome += "\n" + QUrl::fromLocalFile(s).toEncoded(); }
    md->setUrls(urls); md->setData("x-special/gnome-copied-files", gnome); md->setData("application/x-kde-cutselection", cut ? "1" : "0"); md->setText(p.join("\n"));
    QApplication::clipboard()->setMimeData(md);
    toast(cut ? tr("%1 item(s) cut").arg(p.size()) : tr("%1 item(s) copied").arg(p.size()));
}
void MainWindow::paste() {
    if (cur()->isVirtual() || cur()->inSearchResults()) return;
    const QMimeData *md = QApplication::clipboard()->mimeData(); if (!md || !md->hasUrls()) return;
    bool cut = md->data("x-special/gnome-copied-files").startsWith("cut") || md->data("application/x-kde-cutselection") == "1";
    QStringList srcs; for (auto &u : md->urls()) if (u.isLocalFile()) srcs << u.toLocalFile();
    if (srcs.isEmpty() || cur()->isTrash()) return;
    m_ops->paste(srcs, cur()->currentPath(), cut);
    if (cut) QApplication::clipboard()->clear();
}
void MainWindow::deleteSelected(bool permanent) {
    auto p = cur()->selectedPaths(); if (p.isEmpty()) return;
    QString what = p.size() == 1 ? QFileInfo(p[0]).fileName() : tr("these %1 items").arg(p.size());
    if (permanent || cur()->isTrash()) {
        if (QMessageBox::warning(this, tr("Delete permanently"), tr("Permanently delete %1?\nThis cannot be undone.").arg(what), QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes) return;
        m_ops->deletePermanently(p);
    } else m_ops->trash(p);
}
void MainWindow::renameSelected() {
    auto sel = cur()->selectedEntries();
    if (sel.size() > 1) { batchRename(cur()->selectedPaths()); return; }
    if (sel.size() != 1) return; auto *v = cur()->activeView(); int r = cur()->model()->rowOfPath(sel[0].path);
    if (r >= 0) { v->setFocus(); v->edit(cur()->model()->index(r, 0)); }
}
void MainWindow::focusSearch() { m_search->setFocus(); m_search->selectAll(); }
void MainWindow::doSearch(const QString &q) { m_search->setText(q); runSearch(); }
void MainWindow::runSearch() {
    QString q = m_search->text().trimmed();
    if (q.isEmpty() || cur()->isVirtual()) return;
    m_so.query = q; m_so.root = cur()->currentPath(); cur()->startSearch(m_so);
}

// ---------------- context menus ----------------
void MainWindow::newItemMenu(QMenu *m) {
    QString d = dirForNew();
    m->addAction(folderIcon(), tr("Folder"), this, [this] { createFolder(); });
    m->addAction(fileIcon("txt"), tr("Text document"), this, [this, d] { m_ops->newFile(d, tr("New text document.txt")); });
    m->addAction(fileIcon("md"), tr("Markdown document"), this, [this, d] { m_ops->newFile(d, tr("New document.md")); });
    m->addAction(fileIcon("sh"), tr("Shell script"), this, [this, d] { m_ops->newFile(d, tr("New script.sh")); });
    m->addAction(fileIcon(""), tr("Empty file"), this, [this, d] { m_ops->newFile(d, tr("New file")); });
    auto sel = cur()->selectedPaths();
    if (sel.size() == 1) { m->addSeparator(); m->addAction(glyphIcon("link"), tr("Symbolic link to selected item"), this, [this, sel, d] { m_ops->symlink(sel[0], d); }); }
}
static QToolButton *rowBtn(const QString &icon, const QString &tip) { auto *b = new QToolButton; b->setIcon(glyphIcon(icon)); b->setIconSize(QSize(18, 18)); b->setToolTip(tip); b->setAutoRaise(true); b->setFixedSize(40, 34); return b; }
QMenu *MainWindow::buildItemMenu(bool expanded) {
    auto *m = new QMenu(this); auto sel = cur()->selectedEntries(); if (sel.isEmpty()) return m;
    bool single = sel.size() == 1, allDirs = true, anyDir = false; for (auto &e : sel) { allDirs &= e.isDir; anyDir |= e.isDir; }
    QStringList paths = cur()->selectedPaths(); bool inTrash = cur()->isTrash();
    bool classic = expanded || S().value("classicMenu", false).toBool();
    if (inTrash) {
        m->addAction(glyphIcon("restore"), tr("Restore"), this, [this, paths] { m_ops->restoreFromTrash(paths); });
        m->addAction(glyphIcon("delete"), tr("Delete permanently"), this, [this] { deleteSelected(true); });
        m->addSeparator(); m->addAction(glyphIcon("props"), tr("Properties"), this, [this, paths] { showProperties(paths); }); return m;
    }
    if (!classic) {
        auto *w = new QWidget; auto *hl = new QHBoxLayout(w); hl->setContentsMargins(4, 2, 4, 2); hl->setSpacing(2);
        auto add = [&](const char *ic, const QString &tip, std::function<void()> f, bool en = true) { auto *b = rowBtn(ic, tip); b->setEnabled(en); connect(b, &QToolButton::clicked, this, [m, f] { m->close(); QTimer::singleShot(0, f); }); hl->addWidget(b); };
        add("cut", tr("Cut"), [this] { copyToClipboard(true); }); add("copy", tr("Copy"), [this] { copyToClipboard(false); });
        add("rename", tr("Rename"), [this] { renameSelected(); });
        add("share", tr("Open with"), [this, paths] { auto *mm = openWithMenu(paths[0]); mm->exec(QCursor::pos()); mm->deleteLater(); }, single && !anyDir);
        add("delete", tr("Delete"), [this] { deleteSelected(false); });
        auto *wa = new QWidgetAction(m); wa->setDefaultWidget(w); m->addAction(wa); m->addSeparator();
    }
    auto openAct = m->addAction(single && allDirs ? folderIcon() : glyphIcon("folder"), tr("Open") + "\tEnter", this, [this, paths] { doOpen(paths); }); QFont bf = openAct->font(); bf.setBold(true); openAct->setFont(bf);
    if (single && allDirs) {
        QString p = paths[0];
        m->addAction(glyphIcon("tab"), tr("Open in new tab"), this, [this, p] { addTab(p, false); });
        m->addAction(glyphIcon("window"), tr("Open in new window"), this, [p] { auto *w = new MainWindow({p}); w->setAttribute(Qt::WA_DeleteOnClose); w->show(); });
    }
    if (single && !anyDir) { auto *ow = openWithMenu(paths[0]); ow->setTitle(tr("Open with")); ow->setIcon(glyphIcon("share")); m->addMenu(ow); }
    if (classic) {
        m->addSeparator();
        m->addAction(glyphIcon("cut"), tr("Cut") + "\tCtrl+X", this, [this] { copyToClipboard(true); });
        m->addAction(glyphIcon("copy"), tr("Copy") + "\tCtrl+C", this, [this] { copyToClipboard(false); });
        if (single && allDirs) m->addAction(glyphIcon("paste"), tr("Paste into folder"), this, [this, paths] { auto *md = QApplication::clipboard()->mimeData(); if (!md || !md->hasUrls()) return; bool cut = md->data("x-special/gnome-copied-files").startsWith("cut"); QStringList s; for (auto &u : md->urls()) s << u.toLocalFile(); m_ops->paste(s, paths[0], cut); });
        m->addAction(glyphIcon("delete"), tr("Delete") + "\tDel", this, [this] { deleteSelected(false); });
        m->addAction(glyphIcon("delete"), tr("Delete permanently") + "\tShift+Del", this, [this] { deleteSelected(true); });
        m->addAction(glyphIcon("rename"), (single ? tr("Rename") : tr("Batch rename...")) + "\tF2", this, [this] { renameSelected(); });
        m->addAction(glyphIcon("copy"), tr("Duplicate"), this, [this, paths] { m_ops->duplicate(paths); });
        if (single) m->addAction(glyphIcon("link"), tr("Create symbolic link"), this, [this, paths] { m_ops->symlink(paths[0], QFileInfo(paths[0]).absolutePath()); });
    }
    m->addSeparator();
    QString sfx = single ? sel[0].suffix.toLower() : QString();
    if (single && categoryOf(sfx) == "archive" && !allDirs) {
        m->addAction(glyphIcon("archive"), tr("Extract here"), this, [this, paths] { extract(paths, false); });
        m->addAction(glyphIcon("archive"), tr("Extract to folder"), this, [this, paths] { extract(paths, true); });
    }
    m->addAction(glyphIcon("archive"), tr("Compress to ZIP / TAR.GZ"), this, [this, paths] { compress(paths); });
    m->addAction(glyphIcon("copy"), tr("Copy as path") + "\tCtrl+Shift+C", aCopyPath, &QAction::trigger);
    if (single && allDirs) {
        QString p = paths[0]; bool pin = m_side->isPinned(p);
        m->addAction(glyphIcon("pin"), pin ? tr("Unpin from Favorites") : tr("Pin to Favorites"), this, [this, p, pin] { if (pin) m_side->unpin(p); else m_side->pin(p); });
        m->addAction(glyphIcon("terminal"), tr("Open in terminal"), this, [this, p] { openTerminal(p); });
    } else if (single) m->addAction(glyphIcon("terminal"), tr("Open in terminal"), this, [this] { openTerminal(cur()->isVirtual() ? QDir::homePath() : cur()->currentPath()); });
    if ((cur()->inSearchResults() || cur()->currentPath() == "recent://") && single) { QString p = paths[0]; m->addAction(glyphIcon("folder"), tr("Open containing folder"), this, [this, p] { cur()->navigate(QFileInfo(p).absolutePath()); QTimer::singleShot(400, this, [this, p] { cur()->selectPaths({p}); }); }); }
    m->addSeparator();
    m->addAction(glyphIcon("props"), tr("Properties") + "\tAlt+Enter", this, [this, paths] { showProperties(paths); });
    if (!classic) { m->addSeparator(); auto *more = m->addAction(glyphIcon("more"), tr("Show more options"));
        connect(more, &QAction::triggered, this, [this] { QTimer::singleShot(0, this, [this] { auto *mm = buildItemMenu(true); mm->exec(QCursor::pos()); mm->deleteLater(); }); }); }
    return m;
}
QMenu *MainWindow::buildEmptyMenu() {
    auto *m = new QMenu(this); auto *v = cur();
    if (v->isTrash()) { m->addAction(glyphIcon("delete"), tr("Empty Trash"), this, [this] { if (QMessageBox::warning(this, tr("Empty Trash"), tr("Permanently delete all items in the Trash?"), QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) == QMessageBox::Yes) m_ops->emptyTrash(); }); return m; }
    if (v->isVirtual() || v->inSearchResults()) { m->addAction(glyphIcon("refresh"), tr("Refresh"), aRefresh, &QAction::trigger); return m; }
    auto *view = m->addMenu(glyphIcon("view"), tr("View"));
    for (ViewMode vm : {ViewMode::XL, ViewMode::Large, ViewMode::Medium, ViewMode::Small, ViewMode::List, ViewMode::Details, ViewMode::Tiles, ViewMode::Content}) { auto *a = view->addAction(viewModeName(vm)); a->setCheckable(true); a->setChecked(v->viewMode() == vm); connect(a, &QAction::triggered, this, [this, vm] { cur()->setViewMode(vm); }); }
    auto *sort = m->addMenu(glyphIcon("sort"), tr("Sort by"));
    struct C { int col; const char *n; };
    for (C c : {C{DirModel::CName, "Name"}, C{DirModel::CModified, "Date modified"}, C{DirModel::CType, "Type"}, C{DirModel::CSize, "Size"}}) { auto *a = sort->addAction(tr(c.n)); a->setCheckable(true); a->setChecked(v->model()->sortColumn() == c.col); connect(a, &QAction::triggered, this, [this, c] { cur()->model()->sort(c.col, cur()->model()->sortOrder()); }); }
    m->addAction(glyphIcon("refresh"), tr("Refresh") + "\tF5", aRefresh, &QAction::trigger);
    m->addSeparator();
    auto *pa = m->addAction(glyphIcon("paste"), tr("Paste") + "\tCtrl+V", aPaste, &QAction::trigger); pa->setEnabled(QApplication::clipboard()->mimeData() && QApplication::clipboard()->mimeData()->hasUrls());
    m->addAction(glyphIcon("undo"), tr("Undo") + "\tCtrl+Z", aUndo, &QAction::trigger)->setEnabled(m_ops->canUndo());
    auto *nm = m->addMenu(glyphIcon("new"), tr("New")); newItemMenu(nm);
    m->addSeparator();
    m->addAction(glyphIcon("terminal"), tr("Open in terminal"), aTerminal, &QAction::trigger);
    m->addAction(glyphIcon("pin"), m_side->isPinned(v->currentPath()) ? tr("Unpin from Favorites") : tr("Pin to Favorites"), this, [this] { QString p = cur()->currentPath(); if (m_side->isPinned(p)) m_side->unpin(p); else m_side->pin(p); });
    m->addAction(glyphIcon("props"), tr("Properties"), aProps, &QAction::trigger);
    return m;
}
void MainWindow::showContext(const QPoint &pos, bool onItem) {
    QMenu *m = onItem ? buildItemMenu(false) : buildEmptyMenu();
    if (m->actions().isEmpty()) { m->deleteLater(); return; }
    m->exec(pos); m->deleteLater();
}
void MainWindow::showSidebarContext(QTreeWidgetItem *it, const QPoint &pos) {
    QString path = it->data(0, Sidebar::PathRole).toString(), kind = it->data(0, Sidebar::KindRole).toString();
    bool mounted = it->data(0, Sidebar::MountedRole).toBool(); QString dev = it->data(0, Sidebar::DeviceRole).toString();
    QMenu m; if (path.isEmpty()) return;
    m.addAction(glyphIcon("folder"), tr("Open"), this, [this, path] { navigateTo(path); });
    if (!path.contains("://")) { m.addAction(glyphIcon("tab"), tr("Open in new tab"), this, [this, path] { addTab(path, false); });
        m.addAction(glyphIcon("window"), tr("Open in new window"), this, [path] { auto *w = new MainWindow({path}); w->setAttribute(Qt::WA_DeleteOnClose); w->show(); }); }
    if (kind == "pinned") m.addAction(glyphIcon("pin"), tr("Unpin from Favorites"), this, [this, path] { m_side->unpin(path); });
    else if (kind == "tree" || kind == "quick" || kind == "home") m.addAction(glyphIcon("pin"), m_side->isPinned(path) ? tr("Unpin from Favorites") : tr("Pin to Favorites"), this, [this, path] { if (m_side->isPinned(path)) m_side->unpin(path); else m_side->pin(path); });
    if (kind == "trash") m.addAction(glyphIcon("delete"), tr("Empty Trash"), this, [this] { m_ops->emptyTrash(); });
    if (kind == "drive") {
        m.addSeparator();
        if (mounted && path != "/" && dev.startsWith("/dev/")) {
            m.addAction(glyphIcon("eject"), tr("Unmount"), this, [this, dev, path] { drivesAction(dev, "unmount", path); });
            if (it->data(0, Qt::UserRole + 10).toBool()) m.addAction(glyphIcon("eject"), tr("Safely remove (eject)"), this, [this, dev, path] { drivesAction(dev, "eject", path); });
        } else if (mounted && path != "/" && !dev.isEmpty()) m.addAction(glyphIcon("eject"), tr("Disconnect"), this, [this, dev, path] { drivesAction(dev, "umount", path); });
        m.addAction(glyphIcon("props"), tr("Properties"), this, [this, path] { QStorageInfo si(path); QMessageBox::information(this, tr("Drive properties"), tr("Mount point: %1\nDevice: %2\nFile system: %3\nUsed: %4\nFree: %5\nCapacity: %6\nRead-only: %7").arg(path, QString::fromLocal8Bit(si.device()), QString::fromLatin1(si.fileSystemType()), humanSize(si.bytesTotal() - si.bytesAvailable()), humanSize(si.bytesAvailable()), humanSize(si.bytesTotal()), si.isReadOnly() ? tr("yes") : tr("no"))); });
    }
    m.exec(pos);
}
void MainWindow::drivesAction(const QString &dev, const QString &verb, const QString &mount) {
    auto *pr = new QProcess(this); QString prog; QStringList args;
    bool ud = !QStandardPaths::findExecutable("udisksctl").isEmpty();
    if (ud) { prog = "udisksctl"; args = {"unmount", "-b", dev}; } else { prog = "umount"; args = {mount}; }
    connect(pr, &QProcess::finished, this, [=](int code) {
        QString out = QString::fromLocal8Bit(pr->readAllStandardOutput() + pr->readAllStandardError()).trimmed();
        if (code != 0) QMessageBox::warning(this, tr("Drive"), tr("Could not unmount %1:\n%2").arg(mount, out));
        else if (verb == "eject" && ud) { QString d = dev; d.remove(QRegularExpression("p?\\d+$")); QProcess::startDetached("udisksctl", {"power-off", "-b", d}); toast(tr("Safe to remove")); }
        else toast(tr("Unmounted"));
        m_side->rebuild(); pr->deleteLater(); });
    pr->start(prog, args);
}

// ---------------- archives ----------------
void MainWindow::compress(const QStringList &paths) {
    if (paths.isEmpty()) return; QFileInfo f0(paths[0]); QString dir = f0.absolutePath();
    QString base = paths.size() == 1 ? (f0.isDir() || f0.completeBaseName().isEmpty() ? f0.fileName() : f0.completeBaseName()) : tr("Archive");
    #ifdef Q_OS_WIN
    bool zip = true;
#else
    bool zip = !QStandardPaths::findExecutable("zip").isEmpty();
#endif
    QString out = dir + "/" + FileOps::uniqueName(dir, base + (zip ? ".zip" : ".tar.gz"), " (2)");
    QStringList names; for (auto &p : paths) names << QFileInfo(p).fileName();
    auto *pr = new QProcess(this); pr->setWorkingDirectory(dir);
    m_progLbl->setText(tr("Compressing")); m_progLbl->show(); m_prog->setRange(0, 0); m_prog->show();
    connect(pr, &QProcess::finished, this, [=](int code) { m_prog->hide(); m_progLbl->hide(); m_prog->setRange(0, 100);
        if (code != 0) { QFile::remove(out); QMessageBox::warning(this, tr("Compress"), tr("Compression failed:\n%1").arg(QString::fromLocal8Bit(pr->readAllStandardError()))); } else { toast(tr("Created %1").arg(QFileInfo(out).fileName())); cur()->refresh(); }
        pr->deleteLater(); });
    #ifdef Q_OS_WIN
    if (zip) pr->start("tar", QStringList{"-a", "-cf", out} + names); else
#endif
    if (zip) pr->start("zip", QStringList{"-r", "-q", out} + names); else pr->start("tar", QStringList{"-czf", out} + names);
}
void MainWindow::extract(const QStringList &paths, bool toFolder) {
    for (auto &p : paths) {
        QFileInfo fi(p); QString dir = fi.absolutePath(), sfx = fi.suffix().toLower(), dest = dir;
        if (toFolder) { QString b = fi.fileName(); for (auto s : {".tar.gz", ".tar.xz", ".tar.bz2", ".tar.zst", ".tgz", ".zip", ".7z", ".rar", ".tar"}) if (b.endsWith(s)) { b.chop(QString(s).size()); break; } dest = dir + "/" + FileOps::uniqueName(dir, b, " (2)"); QDir().mkpath(dest); }
        QString prog; QStringList args;
        if (sfx == "zip") {
#ifdef Q_OS_WIN
            prog = "tar"; args = {"-xf", QDir::toNativeSeparators(p), "-C", QDir::toNativeSeparators(dest)};
#else
            prog = "unzip"; args = {"-n", "-q", p, "-d", dest};
#endif
        } else if (sfx == "7z" || sfx == "rar") { prog = "7z"; args = {"x", "-y", "-o" + dest, p}; } else { prog = "tar"; args = {"-xf", p, "-C", dest}; }
        if (QStandardPaths::findExecutable(prog).isEmpty()) { QMessageBox::information(this, tr("Extract"), tr("'%1' is required to extract this archive but is not installed.").arg(prog)); continue; }
        auto *pr = new QProcess(this); m_progLbl->setText(tr("Extracting")); m_progLbl->show(); m_prog->setRange(0, 0); m_prog->show();
        connect(pr, &QProcess::finished, this, [=](int code) { m_prog->hide(); m_progLbl->hide(); m_prog->setRange(0, 100); if (code != 0) QMessageBox::warning(this, tr("Extract"), tr("Extraction failed:\n%1").arg(QString::fromLocal8Bit(pr->readAllStandardError() + pr->readAllStandardOutput()))); else { toast(tr("Extracted")); cur()->refresh(); } pr->deleteLater(); });
        pr->start(prog, args);
    }
}

// ---------------- batch rename ----------------
void MainWindow::batchRename(const QStringList &paths) {
    QDialog d(this); d.setWindowTitle(tr("Batch rename (%1 items)").arg(paths.size())); auto *l = new QFormLayout(&d);
    auto *pat = new QLineEdit("{name}_{n}"); auto *start = new QSpinBox; start->setRange(0, 99999); start->setValue(1); auto *pad = new QSpinBox; pad->setRange(1, 6); pad->setValue(1);
    auto *find = new QLineEdit; auto *repl = new QLineEdit; auto *prev = new QPlainTextEdit; prev->setReadOnly(true); prev->setMinimumHeight(140);
    l->addRow(tr("Pattern ({name}, {n}, {ext})"), pat); l->addRow(tr("Start number"), start); l->addRow(tr("Digits"), pad); l->addRow(tr("Find in name"), find); l->addRow(tr("Replace with"), repl); l->addRow(tr("Preview"), prev);
    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel); l->addRow(bb); connect(bb, &QDialogButtonBox::accepted, &d, &QDialog::accept); connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    auto compute = [=]() { QStringList out; int n = start->value(); for (auto &p : paths) { QFileInfo fi(p); QString nm = fi.completeBaseName(); if (!find->text().isEmpty()) nm.replace(find->text(), repl->text());
        QString s = pat->text(); s.replace("{name}", nm).replace("{n}", QString("%1").arg(n++, pad->value(), 10, QChar('0'))).replace("{ext}", fi.suffix());
        if (!fi.suffix().isEmpty() && !pat->text().contains("{ext}")) s += "." + fi.suffix(); out << s; } return out; };
    auto refresh = [=]() { QStringList o = compute(); QStringList lines; for (int i = 0; i < paths.size(); ++i) lines << QFileInfo(paths[i]).fileName() + "  ->  " + o[i]; prev->setPlainText(lines.join("\n")); };
    connect(pat, &QLineEdit::textChanged, &d, refresh); connect(find, &QLineEdit::textChanged, &d, refresh); connect(repl, &QLineEdit::textChanged, &d, refresh);
    connect(start, qOverload<int>(&QSpinBox::valueChanged), &d, refresh); connect(pad, qOverload<int>(&QSpinBox::valueChanged), &d, refresh); refresh();
    if (d.exec() != QDialog::Accepted) return;
    QStringList o = compute(); QSet<QString> uniq(o.begin(), o.end());
    if (uniq.size() != o.size()) { QMessageBox::warning(this, tr("Batch rename"), tr("The new names are not unique. Nothing was renamed. Add {n} to the pattern.")); return; }
    for (int i = 0; i < paths.size(); ++i) m_ops->rename(paths[i], o[i]);
    cur()->refresh();
}

// ---------------- quick look / properties ----------------
void MainWindow::quickLook() {
    auto sel = cur()->selectedPaths(); if (sel.isEmpty()) return;
    if (!m_quick) { m_quick = new QDialog(this, Qt::Tool); m_quick->resize(860, 640); auto *l = new QVBoxLayout(m_quick); l->setContentsMargins(0, 0, 0, 0); m_quickPv = new PreviewWidget; m_quickPv->setLarge(true); l->addWidget(m_quickPv);
        auto *sc = new QShortcut(QKeySequence(Qt::Key_Space), m_quick); connect(sc, &QShortcut::activated, m_quick, &QDialog::hide); }
    if (m_quick->isVisible() && m_quickPv->currentPath() == sel[0]) { m_quick->hide(); return; }
    m_quick->setWindowTitle(QFileInfo(sel[0]).fileName()); m_quickPv->setMode(PreviewWidget::Preview); m_quickPv->setPaths({sel[0]}, cur()->currentPath()); m_quick->show(); m_quick->raise();
}
void MainWindow::showProperties(const QStringList &paths) {
    if (paths.isEmpty()) return;
    QDialog *d = new QDialog(this); d->setAttribute(Qt::WA_DeleteOnClose); d->resize(420, 520);
    d->setWindowTitle(paths.size() == 1 ? tr("%1 Properties").arg(QFileInfo(paths[0]).fileName()) : tr("Properties"));
    auto *lay = new QVBoxLayout(d); auto *tabs = new QTabWidget; lay->addWidget(tabs);
    auto *gen = new QWidget; auto *gl = new QFormLayout(gen); tabs->addTab(gen, tr("General"));
    QFileInfo fi(paths[0]); QMimeDatabase db; auto *sizeLbl = new QLabel(tr("Calculating..."));
    if (paths.size() == 1) {
        auto *head = new QLabel; head->setPixmap((fi.isDir() ? folderIcon() : fileIcon(fi.suffix())).pixmap(48, 48)); auto *nm = new QLabel(fi.fileName()); nm->setWordWrap(true); nm->setTextInteractionFlags(Qt::TextSelectableByMouse);
        auto *hr = new QHBoxLayout; hr->addWidget(head); hr->addWidget(nm, 1); gl->addRow(hr);
        gl->addRow(tr("Type:"), new QLabel(fi.isDir() ? tr("File folder") : db.mimeTypeForFile(fi).comment() + " (" + db.mimeTypeForFile(fi).name() + ")"));
        auto *loc = new QLabel(fi.absolutePath()); loc->setWordWrap(true); loc->setTextInteractionFlags(Qt::TextSelectableByMouse); gl->addRow(tr("Location:"), loc);
        if (fi.isSymLink()) gl->addRow(tr("Link target:"), new QLabel(fi.symLinkTarget()));
        gl->addRow(tr("Size:"), sizeLbl);
        gl->addRow(tr("Modified:"), new QLabel(fi.lastModified().toString("dddd, dd MMMM yyyy hh:mm:ss")));
        if (fi.birthTime().isValid()) gl->addRow(tr("Created:"), new QLabel(fi.birthTime().toString("dddd, dd MMMM yyyy hh:mm:ss")));
        gl->addRow(tr("Accessed:"), new QLabel(fi.lastRead().toString("dddd, dd MMMM yyyy hh:mm:ss")));
    } else { gl->addRow(tr("Selection:"), new QLabel(tr("%1 items").arg(paths.size()))); gl->addRow(tr("Total size:"), sizeLbl); }
    auto *w = new QFutureWatcher<QPair<qint64, int>>(d);
    connect(w, &QFutureWatcherBase::finished, d, [w, sizeLbl] { sizeLbl->setText(QString("%1 (%2 bytes), %3 file%4").arg(humanSize(w->result().first)).arg(w->result().first).arg(w->result().second).arg(w->result().second == 1 ? "" : "s")); });
    w->setFuture(QtConcurrent::run([paths]() { qint64 t = 0; int n = 0; for (auto &p : paths) { QFileInfo f(p); if (f.isDir() && !f.isSymLink()) { QDirIterator it(p, QDir::Files | QDir::Hidden | QDir::NoSymLinks, QDirIterator::Subdirectories); while (it.hasNext()) { it.next(); t += it.fileInfo().size(); ++n; } } else { t += f.size(); ++n; } } return qMakePair(t, n); }));
    auto *perm = new QWidget; auto *pl = new QVBoxLayout(perm); tabs->addTab(perm, tr("Permissions"));
    pl->addWidget(new QLabel(tr("Owner: %1    Group: %2").arg(fi.owner(), fi.group())));
    auto *grid = new QGridLayout; auto boxes = QSharedPointer<QVector<QCheckBox *>>::create(); const char *who[] = {"Owner", "Group", "Others"}; const char *what[] = {"Read", "Write", "Execute"};
    static const QFileDevice::Permission fl[3][3] = {{QFileDevice::ReadOwner, QFileDevice::WriteOwner, QFileDevice::ExeOwner}, {QFileDevice::ReadGroup, QFileDevice::WriteGroup, QFileDevice::ExeGroup}, {QFileDevice::ReadOther, QFileDevice::WriteOther, QFileDevice::ExeOther}};
    for (int c = 0; c < 3; ++c) grid->addWidget(new QLabel(tr(what[c])), 0, c + 1);
    for (int r = 0; r < 3; ++r) { grid->addWidget(new QLabel(tr(who[r])), r + 1, 0); for (int c = 0; c < 3; ++c) { auto *cb = new QCheckBox; cb->setChecked(fi.permissions() & fl[r][c]); grid->addWidget(cb, r + 1, c + 1); boxes->push_back(cb); } }
    pl->addLayout(grid);
    #ifdef Q_OS_WIN
    bool canChange = false;
#else
    bool canChange = paths.size() == 1 && fi.ownerId() == (uint)getuid();
#endif
     auto *recursive = new QCheckBox(tr("Apply to all items inside (folders)")); recursive->setVisible(fi.isDir()); pl->addWidget(recursive);
    auto *apply = new QPushButton(tr("Apply permissions")); apply->setEnabled(canChange); pl->addWidget(apply); if (!canChange) pl->addWidget(new QLabel(tr("Only the owner can change permissions.")));
    pl->addStretch(1);
    QString p0 = paths[0];
    connect(apply, &QPushButton::clicked, d, [=] {
        QFileDevice::Permissions np; for (int r = 0; r < 3; ++r) for (int c = 0; c < 3; ++c) if ((*boxes)[r * 3 + c]->isChecked()) np |= fl[r][c];
        bool ok = QFile::setPermissions(p0, np);
        if (recursive->isChecked() && QFileInfo(p0).isDir()) { QDirIterator it(p0, QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::NoSymLinks, QDirIterator::Subdirectories); while (it.hasNext()) { it.next(); QFile::setPermissions(it.filePath(), np); } }
        if (!ok) QMessageBox::warning(d, tr("Permissions"), tr("Could not change permissions.")); else { toast(tr("Permissions updated")); cur()->refresh(); } });
    auto *bb = new QDialogButtonBox(QDialogButtonBox::Close); connect(bb, &QDialogButtonBox::rejected, d, &QDialog::close); lay->addWidget(bb);
    d->show();
}
