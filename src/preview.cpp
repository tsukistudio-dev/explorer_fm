#include "preview.h"
#include <QImageReader>
#ifdef HAVE_QTPDF
#include <QPdfDocument>
#endif

PreviewWidget::PreviewWidget(QWidget *p) : QWidget(p) {
    m_lay = new QVBoxLayout(this); m_lay->setContentsMargins(12, 12, 12, 12); m_lay->setSpacing(10);
    m_title = new QLabel; m_title->setWordWrap(true); QFont f = m_title->font(); f.setBold(true); f.setPointSizeF(f.pointSizeF() + 1); m_title->setFont(f);
    m_stack = new QStackedWidget;
    m_img = new QLabel; m_img->setAlignment(Qt::AlignCenter); m_img->setMinimumSize(80, 80); m_img->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    m_text = new QPlainTextEdit; m_text->setReadOnly(true); m_text->setLineWrapMode(QPlainTextEdit::NoWrap);
    QFont mono = QFontDatabase::systemFont(QFontDatabase::FixedFont); mono.setPointSizeF(9); m_text->setFont(mono);
    m_note = new QLabel; m_note->setAlignment(Qt::AlignCenter); m_note->setWordWrap(true);
    m_stack->addWidget(m_img); m_stack->addWidget(m_text); m_stack->addWidget(m_note);
    m_info = new QWidget; m_infoLay = new QVBoxLayout(m_info); m_infoLay->setContentsMargins(0, 0, 0, 0);
    m_lay->addWidget(m_title); m_lay->addWidget(m_stack, 1); m_lay->addWidget(m_info);
}
void PreviewWidget::setPaths(const QStringList &paths, const QString &folder) {
    m_paths = paths; m_folder = folder; m_path = paths.size() == 1 ? paths[0] : QString(); show_();
}
static QString row(const QString &k, const QString &v) { return QString("<tr><td style='color:%1;padding-right:12px'>%2</td><td>%3</td></tr>").arg(T.sub.name(), k.toHtmlEscaped(), v.toHtmlEscaped()); }

void PreviewWidget::show_() {
    ++m_gen;
    while (auto *it = m_infoLay->takeAt(0)) { if (it->widget()) it->widget()->deleteLater(); delete it; }
    m_stack->setVisible(m_mode == Preview || m_path.isEmpty());
    if (m_paths.size() > 1) {
        qint64 tot = 0; for (auto &p : m_paths) { QFileInfo fi(p); if (!fi.isDir()) tot += fi.size(); }
        m_title->setText(tr("%1 items selected").arg(m_paths.size())); m_note->setText(tr("Total size of files: %1").arg(humanSize(tot))); m_stack->setCurrentWidget(m_note); m_stack->show(); return; }
    if (m_path.isEmpty()) {
        m_title->setText(QFileInfo(m_folder).fileName()); m_note->setText(tr("Select a file to see its details or preview.")); m_stack->setCurrentWidget(m_note); m_stack->show(); return; }
    QFileInfo fi(m_path);
    m_title->setText(fi.fileName());
    auto *lbl = new QLabel; lbl->setTextFormat(Qt::RichText); lbl->setWordWrap(true);
    QMimeDatabase db; QString html = "<table>";
    html += row(tr("Type"), fi.isDir() ? tr("File folder") : db.mimeTypeForFile(fi).comment());
    if (!fi.isDir()) html += row(tr("Size"), humanSize(fi.size()));
    html += row(tr("Date modified"), fi.lastModified().toString("dd/MM/yyyy hh:mm"));
    if (fi.birthTime().isValid()) html += row(tr("Date created"), fi.birthTime().toString("dd/MM/yyyy hh:mm"));
    html += row(tr("Owner"), fi.owner());
    html += row(tr("Location"), fi.absolutePath());
    if (categoryOf(fi.suffix()) == "image") { QImageReader r(m_path); if (r.size().isValid()) html += row(tr("Dimensions"), QString("%1 x %2").arg(r.size().width()).arg(r.size().height())); }
    html += "</table>"; lbl->setText(html); m_infoLay->addWidget(lbl);
    if (fi.isDir()) {
        auto *b = new QPushButton(tr("Calculate folder size")); m_infoLay->addWidget(b);
        connect(b, &QPushButton::clicked, this, [this, b, fi] {
            b->setEnabled(false); b->setText(tr("Calculating..."));
            QPointer<QPushButton> pb(b);
            auto *w = new QFutureWatcher<QPair<qint64, int>>(this);
            connect(w, &QFutureWatcherBase::finished, this, [w, pb] { if (pb) pb->setText(QObject::tr("%1 in %2 items").arg(humanSize(w->result().first)).arg(w->result().second)); w->deleteLater(); });
            QString path = fi.absoluteFilePath();
            w->setFuture(QtConcurrent::run([path]() { qint64 t = 0; int n = 0; QDirIterator it(path, QDir::Files | QDir::Hidden | QDir::NoSymLinks, QDirIterator::Subdirectories); while (it.hasNext()) { it.next(); t += it.fileInfo().size(); ++n; } return qMakePair(t, n); }));
        });
    }
    if (m_mode == Preview || m_large) renderPreview(m_path);
    else { m_stack->hide(); }
    if (m_large) m_info->show();
}
void PreviewWidget::renderPreview(const QString &path) {
    QFileInfo fi(path); QString sfx = fi.suffix().toLower(), cat = categoryOf(sfx);
    m_stack->show();
    auto iconFallback = [&](const QString &note) {
        QIcon ic = fi.isDir() ? folderIcon() : fileIcon(sfx); m_img->setPixmap(ic.pixmap(QSize(128, 128))); m_stack->setCurrentWidget(m_img);
        if (!note.isEmpty()) m_title->setText(m_title->text() + "\n" + note); };
    if (fi.isDir()) { iconFallback(QString()); return; }
    int gen = m_gen; QPointer<PreviewWidget> self(this);
    if (cat == "image" && sfx != "psd" && sfx != "ai") {
        QSize target = m_stack->size().expandedTo(QSize(200, 200)) * devicePixelRatioF();
        m_img->clear(); m_stack->setCurrentWidget(m_img);
        QtConcurrent::run([=]() {
            QImageReader rd(path); rd.setAutoTransform(true); QSize os = rd.size();
            if (os.isValid() && (os.width() > target.width() || os.height() > target.height())) { os.scale(target, Qt::KeepAspectRatio); rd.setScaledSize(os); }
            QImage img = rd.read();
            QMetaObject::invokeMethod(qApp, [=]() { if (!self || self->m_gen != gen) return;
                if (img.isNull()) { self->m_note->setText(tr("Cannot preview this image (format plugin not available).")); self->m_stack->setCurrentWidget(self->m_note); return; }
                QPixmap pm = QPixmap::fromImage(img); pm.setDevicePixelRatio(self->devicePixelRatioF());
                QSize box = self->m_img->size(); self->m_img->setPixmap(pm.scaled(box * self->devicePixelRatioF(), Qt::KeepAspectRatio, Qt::SmoothTransformation)); self->m_img->pixmap().setDevicePixelRatio(self->devicePixelRatioF()); }, Qt::QueuedConnection);
        });
        return;
    }
    if (sfx == "pdf") {
#ifdef HAVE_QTPDF
        auto *doc = new QPdfDocument(this);
        if (doc->load(path) == QPdfDocument::Error::None && doc->pageCount() > 0) {
            QSizeF ps = doc->pagePointSize(0); QSize box = m_stack->size().expandedTo(QSize(300, 300));
            qreal sc = qMin(box.width() / ps.width(), box.height() / ps.height());
            QImage im = doc->render(0, QSize(int(ps.width() * sc), int(ps.height() * sc)));
            m_img->setPixmap(QPixmap::fromImage(im)); m_stack->setCurrentWidget(m_img); m_title->setText(m_title->text() + tr("  (page 1 of %1)").arg(doc->pageCount()));
        } else { m_note->setText(tr("Cannot preview this PDF (encrypted or damaged).")); m_stack->setCurrentWidget(m_note); }
        doc->deleteLater(); return;
#else
        m_note->setText(tr("PDF preview needs Qt PDF, which this build was compiled without.")); m_stack->setCurrentWidget(m_note); return;
#endif
    }
    if (cat == "archive" && sfx != "iso" && sfx != "deb" && sfx != "rpm" && sfx != "appimage" && sfx != "dmg") {
        QStringList args; QString prog;
        if (sfx == "zip") {
#ifdef Q_OS_WIN
            prog = "tar"; args = {"-tf", path};
#else
            prog = "unzip"; args = {"-l", path};
#endif
        } else if (sfx == "7z" || sfx == "rar") { prog = "7z"; args = {"l", path}; } else { prog = "tar"; args = {"-tf", path}; }
        if (QStandardPaths::findExecutable(prog).isEmpty()) { m_note->setText(tr("Archive preview needs '%1' installed.").arg(prog)); m_stack->setCurrentWidget(m_note); return; }
        m_text->setPlainText(tr("Reading archive...")); m_stack->setCurrentWidget(m_text);
        auto *pr = new QProcess(this);
        connect(pr, &QProcess::finished, this, [=]() { if (self && self->m_gen == gen) { QString out = QString::fromLocal8Bit(pr->readAllStandardOutput()); self->m_text->setPlainText(out.section('\n', 0, 400)); } pr->deleteLater(); });
        pr->start(prog, args); QTimer::singleShot(8000, pr, [pr] { if (pr->state() != QProcess::NotRunning) pr->kill(); });
        return;
    }
    if (cat == "text" || cat == "code" || sfx.isEmpty() || QMimeDatabase().mimeTypeForFile(fi).inherits("text/plain")) {
        QFile f(path);
        if (f.open(QIODevice::ReadOnly)) {
            QByteArray b = f.read(96 * 1024);
            if (b.contains('\0')) { iconFallback(tr("Binary file, no preview")); return; }
            m_text->setPlainText(QString::fromUtf8(b)); if (f.size() > b.size()) m_text->appendPlainText(tr("\n... (truncated)"));
            m_stack->setCurrentWidget(m_text); return;
        }
    }
    if (cat == "video" || cat == "audio") {
        QIcon th = Thumbs::inst().get(Entry{fi.fileName(), path, {}, {}, {}, {}, fi.suffix(), false, false, false, fi.size(), fi.lastModified(), {}});
        iconFallback(tr("Media preview shows a thumbnail only in this build")); if (!th.isNull()) m_img->setPixmap(th.pixmap(QSize(256, 256))); return;
    }
    iconFallback(tr("No preview available. Install a preview provider for this type."));
}
