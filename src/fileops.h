#pragma once
#include "common.h"

struct UndoItem {
    enum Kind { Copy, Move, Trash, NewFolder, NewFile, Link } kind;
    QString label;
    QVector<QPair<QString, QString>> pairs;   // Copy/Move/Link: src->dst ; Trash: original->trashedPath ; New*: path->path
};

class FileOps : public QObject {
    Q_OBJECT
public:
    explicit FileOps(QWidget *parentWidget);
    enum Resolution { Replace, Skip, KeepBoth, Cancel };

    void paste(const QStringList &srcs, const QString &destDir, bool move);
    void duplicate(const QStringList &srcs);
    void trash(const QStringList &paths);
    void deletePermanently(const QStringList &paths);
    void restoreFromTrash(const QStringList &trashedPaths);
    void emptyTrash();
    void rename(const QString &path, const QString &newName);
    void newFolder(const QString &dir, const QString &name = QString());
    void newFile(const QString &dir, const QString &name = QString());
    void symlink(const QString &target, const QString &dir);
    void undo(); void redo();
    bool canUndo() const { return !m_undo.isEmpty(); } bool canRedo() const { return !m_redo.isEmpty(); }
    bool busy() const { return m_running; }
    void setConflictPolicy(int r) { m_forced = r; }
    void pause(bool on); void cancel();
    bool paused() const { return m_paused; }

    static QString uniqueName(const QString &dir, const QString &name, const QString &sep = " - Copy");
    static QString trashOne(const QString &path, QString *err = nullptr);   // returns trashed path
    static bool restoreOne(const QString &trashed, QString *restoredTo = nullptr);
    static bool moveAny(const QString &src, const QString &dst, QString *err = nullptr);

signals:
    void progress(int percent, const QString &label, double bytesPerSec, int etaSec);
    void started(const QString &label);
    void finished(const QString &label);
    void failed(const QString &msg);
    void undoStateChanged();
    void createdPaths(const QStringList &paths);

private:
    struct Ctx;
    void enqueue(const QString &label, std::function<void(Ctx &)> job);
    void runNext();
    Resolution askConflict(const QString &src, const QString &dst, bool &applyAll);
    bool copyTree(Ctx &c, const QString &src, const QString &dst, UndoItem &u, bool move);
    qint64 totalSize(const QString &p);
    void pushUndo(const UndoItem &u);
    void doUndoItem(const UndoItem &u, bool reverse);

    QWidget *m_w;
    struct Job { QString label; std::function<void(Ctx &)> fn; };
    QQueue<Job> m_queue; bool m_running = false;
    QVector<UndoItem> m_undo, m_redo;
    std::atomic_bool m_cancel{false}, m_paused{false};
    QMutex m_pm; QWaitCondition m_pc;
    int m_applyAll = -1, m_forced = -1;
    friend struct Ctx;
};
