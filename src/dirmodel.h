#pragma once
#include "common.h"

Entry makeEntry(const QFileInfo &fi, QMimeDatabase &db, QHash<uint, QString> &owners);

class DirModel : public QAbstractTableModel {
    Q_OBJECT
public:
    enum Col { CName, CModified, CType, CSize, CCreated, CPerms, COwner, CLocation, NCols };
    enum Roles { PathRole = Qt::UserRole + 1, IsDirRole, EntryRole, GroupRole };
    enum Group { GNone, GName, GType, GDate, GSize };
    void setGroup(int g);
    int group() const { return m_group; }
    static QPair<int, QString> groupOf(const Entry &e, int g);
    explicit DirModel(QObject *parent = nullptr);

    void setRoot(const QString &path);
    QString root() const { return m_root; }
    void refresh();                         // diff-reload (keeps selection/scroll)
    void setShowHidden(bool on);
    bool showHidden() const { return m_hidden; }
    void setTypeFilter(const QString &cat);  // "", folders, image, video, audio, doc, archive
    QString typeFilter() const { return m_cat; }
    void setNameFilter(const QString &s);    // live filter inside current folder
    // search / virtual listings
    void beginResults();
    void appendResults(const QVector<Entry> &v);
    bool isResults() const { return m_results; }
    void setVirtualList(const QVector<Entry> &v);

    const Entry &entry(int row) const { return m_rows[row]; }
    int rowOfPath(const QString &p) const { return m_index.value(p, -1); }
    int fileCount() const; int dirCount() const;
    QVector<QString> allPaths() const;
    bool loading() const { return m_loading; }

    int rowCount(const QModelIndex &p = {}) const override { return p.isValid() ? 0 : m_rows.size(); }
    int columnCount(const QModelIndex &p = {}) const override { return p.isValid() ? 0 : NCols; }
    QVariant data(const QModelIndex &i, int role) const override;
    QVariant headerData(int s, Qt::Orientation o, int role) const override;
    Qt::ItemFlags flags(const QModelIndex &i) const override;
    bool setData(const QModelIndex &i, const QVariant &v, int role) override;
    void sort(int col, Qt::SortOrder o = Qt::AscendingOrder) override;
    QStringList mimeTypes() const override { return {"text/uri-list"}; }
    QMimeData *mimeData(const QModelIndexList &idx) const override;
    bool canDropMimeData(const QMimeData *, Qt::DropAction, int, int, const QModelIndex &) const override;
    bool dropMimeData(const QMimeData *d, Qt::DropAction a, int r, int c, const QModelIndex &p) override;
    Qt::DropActions supportedDropActions() const override { return Qt::CopyAction | Qt::MoveAction | Qt::LinkAction; }
    Qt::DropActions supportedDragActions() const override { return Qt::CopyAction | Qt::MoveAction; }
    int sortColumn() const { return m_sortCol; }
    Qt::SortOrder sortOrder() const { return m_sortOrder; }

signals:
    void loadedChanged();
    void rootGone();
    void dropRequested(const QStringList &srcs, const QString &destDir, bool copy);
    void renameRequested(const QString &path, const QString &newName);

private:
    void startScan(bool full);
    void applyNew(QVector<Entry> raw, bool full);
    void rebuild(bool full);
    bool lessThan(const Entry &a, const Entry &b) const;
    bool passes(const Entry &e) const;
    void reindex();
    void resort();

    QString m_root; bool m_hidden = false; QString m_cat, m_nameFilter;
    QVector<Entry> m_all, m_rows; QHash<QString, int> m_index;
    int m_sortCol = CName; Qt::SortOrder m_sortOrder = Qt::AscendingOrder;
    QFileSystemWatcher m_watch; QTimer m_debounce;
    int m_gen = 0; bool m_loading = false, m_results = false, m_virtual = false;
    QCollator m_coll; int m_group = GNone;
};
