#include "addressbar.h"

AddressBar::AddressBar(QWidget *p) : QWidget(p) {
    setObjectName("addrframe"); setAttribute(Qt::WA_StyledBackground, true);
    setFixedHeight(32); setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    auto *lay = new QHBoxLayout(this); lay->setContentsMargins(6, 0, 4, 0); lay->setSpacing(2);
    m_icon = new QToolButton; m_icon->setIcon(folderIcon()); m_icon->setIconSize(QSize(18, 18)); m_icon->setAutoRaise(true); m_icon->setFocusPolicy(Qt::NoFocus);
    lay->addWidget(m_icon);
    m_crumbs = new QWidget; m_cl = new QHBoxLayout(m_crumbs); m_cl->setContentsMargins(0, 0, 0, 0); m_cl->setSpacing(0);
    lay->addWidget(m_crumbs, 1);
    m_edit = new QLineEdit; m_edit->hide(); lay->addWidget(m_edit, 1);
    m_fsm = new QFileSystemModel(this); m_fsm->setFilter(QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden); m_fsm->setRootPath(QDir::rootPath());
    m_comp = new QCompleter(m_fsm, this); m_comp->setCaseSensitivity(Qt::CaseSensitive); m_comp->setCompletionMode(QCompleter::PopupCompletion);
    m_edit->setCompleter(m_comp);
    m_edit->installEventFilter(this);
    connect(m_edit, &QLineEdit::returnPressed, this, [this] { QString t = m_edit->text().trimmed(); if (t.startsWith('~')) t = QDir::homePath() + t.mid(1); stopEdit(); emit pathEntered(t); });
    connect(m_edit, &QLineEdit::editingFinished, this, [this] { if (!m_comp->popup()->isVisible()) stopEdit(); });
}
void AddressBar::startEdit() {
    m_crumbs->hide(); m_edit->setText(m_path.contains("://") ? QString() : m_path); m_edit->show(); m_edit->setFocus(); m_edit->selectAll();
}
void AddressBar::stopEdit() { if (!m_edit->isVisible()) return; m_edit->hide(); m_crumbs->show(); }
bool AddressBar::eventFilter(QObject *o, QEvent *e) {
    if (o == m_edit && e->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(e)->key() == Qt::Key_Escape) { stopEdit(); return true; }
    if (o == m_edit && e->type() == QEvent::FocusOut) { QTimer::singleShot(100, this, [this] { if (!m_edit->hasFocus() && !m_comp->popup()->isVisible()) stopEdit(); }); }
    return QWidget::eventFilter(o, e);
}
void AddressBar::mousePressEvent(QMouseEvent *e) { if (e->button() == Qt::LeftButton) startEdit(); }
void AddressBar::resizeEvent(QResizeEvent *e) { QWidget::resizeEvent(e); rebuild(); }

void AddressBar::setPath(const QString &path, const QString &disp) { m_path = path; m_display = disp; stopEdit(); rebuild(); }

void AddressBar::rebuild() {
    while (auto *it = m_cl->takeAt(0)) { if (it->widget()) it->widget()->deleteLater(); delete it; }
    struct Seg { QString label, path; };
    QVector<Seg> segs;
    if (m_path == "recent://") segs << Seg{tr("Recent"), m_path};
    else if (m_path == "thispc://") segs << Seg{tr("This PC"), m_path};
    else if (m_path == trashFilesDir()) { segs << Seg{tr("Trash"), m_path}; }
    else {
        QString home = QDir::homePath();
        QString p = m_path;
        if (p == home || p.startsWith(home + "/")) {
            segs << Seg{tr("Home"), home};
            QString rest = p.mid(home.size()); QString acc = home;
            for (auto &s : rest.split('/', Qt::SkipEmptyParts)) { acc += "/" + s; segs << Seg{s, acc}; }
        } else {
#ifdef Q_OS_WIN
            QString acc;
            if (p.size() >= 2 && p[1] == ':') { acc = p.left(2); segs << Seg{acc, acc + "/"}; p = p.mid(2); }
            else if (p.startsWith("//")) { segs << Seg{tr("Network"), "//"}; acc = "/"; }
            for (auto &s : p.split('/', Qt::SkipEmptyParts)) { acc += "/" + s; segs << Seg{s, acc}; }
#else
            segs << Seg{tr("File System"), "/"}; QString acc;
            for (auto &s : p.split('/', Qt::SkipEmptyParts)) { acc += "/" + s; segs << Seg{s, acc}; }
#endif
        }
    }
    if (!m_display.isEmpty()) segs << Seg{m_display, QString()};
    // choose how many leading segments fit
    QFontMetrics fm(font()); int avail = width() - 70; int total = 0; int start = segs.size();
    for (int i = segs.size() - 1; i >= 0; --i) { int w = fm.horizontalAdvance(segs[i].label) + 34; if (total + w > avail && i < segs.size() - 1) break; total += w; start = i; }
    if (start > 0) {
        auto *more = new QToolButton; more->setIcon(glyphIcon("more")); more->setIconSize(QSize(14, 14)); more->setAutoRaise(true); more->setPopupMode(QToolButton::InstantPopup);
        auto *m = new QMenu(more);
        for (int i = start - 1; i >= 0; --i) { QString pp = segs[i].path; m->addAction(segs[i].label, this, [this, pp] { emit pathEntered(pp); }); }
        more->setMenu(m); m_cl->addWidget(more);
    }
    for (int i = start; i < segs.size(); ++i) {
        auto *b = new QToolButton; b->setText(segs[i].label); b->setAutoRaise(true); b->setFocusPolicy(Qt::NoFocus);
        QString pp = segs[i].path; if (!pp.isEmpty()) connect(b, &QToolButton::clicked, this, [this, pp] { emit pathEntered(pp); });
        else b->setEnabled(false);
        m_cl->addWidget(b);
        if (i < segs.size() - 1 && !pp.isEmpty() && !pp.contains("://")) {
            auto *c = new QToolButton; c->setIcon(glyphIcon("chev-right")); c->setIconSize(QSize(12, 12)); c->setAutoRaise(true); c->setFocusPolicy(Qt::NoFocus);
            c->setStyleSheet("QToolButton{padding:4px 1px;}");
            connect(c, &QToolButton::clicked, this, [this, c, pp] {
                QMenu m; QDir d(pp); QStringList subs = d.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::IgnoreCase);
                int n = 0; for (auto &s : subs) { if (++n > 60) { m.addAction(tr("..."))->setEnabled(false); break; } m.addAction(folderIcon(), s, this, [this, pp, s] { emit pathEntered(QDir::cleanPath(pp + "/" + s)); }); }
                if (subs.isEmpty()) m.addAction(tr("(no subfolders)"))->setEnabled(false);
                m.exec(c->mapToGlobal(QPoint(0, c->height()))); });
            m_cl->addWidget(c);
        }
    }
    m_cl->addStretch(1);
}
