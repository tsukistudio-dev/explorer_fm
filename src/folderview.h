#pragma once
#include "common.h"
#include "dirmodel.h"

enum class ViewMode { XL, Large, Medium, Small, List, Details, Tiles, Content };
QString viewModeName(ViewMode m);

struct SearchOpts {
    QString query, root, cat;
    bool subfolders = true, caseSensitive = false, content = false;
    qint64 minSize = -1, maxSize = -1;
    QDate since;
};

class ItemDelegate : public QStyledItemDelegate {
    Q_OBJECT
public:
    explicit ItemDelegate(QObject *p = nullptr) : QStyledItemDelegate(p) {}
    ViewMode mode = ViewMode::Medium;
    int iconPx = 48;
    void paint(QPainter *p, const QStyleOptionViewItem &o, const QModelIndex &i) const override;
    QSize sizeHint(const QStyleOptionViewItem &o, const QModelIndex &i) const override;
    void updateEditorGeometry(QWidget *e, const QStyleOptionViewItem &o, const QModelIndex &i) const override;
};

class FolderView : public QWidget {
    Q_OBJECT
public:
    explicit FolderView(QWidget *parent = nullptr);
    ~FolderView();
    DirModel *model() const { return m_model; }
    QString currentPath() const { return m_path; }
    QString title() const;
    bool isVirtual() const { return m_path.contains("://"); }
    bool isTrash() const { return m_path == trashFilesDir(); }
    QStringList selectedPaths() const;
    QVector<Entry> selectedEntries() const;
    ViewMode viewMode() const { return m_mode; }
    QAbstractItemView *activeView() const;
    QStringList history() const { return m_hist; }
    int historyPos() const { return m_hpos; }
    void restoreHistory(const QStringList &h, int pos);
    bool canBack() const { return m_hpos > 0; } bool canForward() const { return m_hpos < m_hist.size() - 1; }

    void setViewMode(ViewMode m, bool remember = true);
    void setGroup(int g);
    void setSingleClick(bool on) { m_single = on; }
    void editWhenAppears(const QString &path);
    void selectPaths(const QStringList &p);
    void headerMenu(const QPoint &pos);
    QByteArray headerState() const;
    void setHeaderState(const QByteArray &b);

    // search
    void startSearch(const SearchOpts &o);
    void cancelSearch();
    bool searching() const { return m_searching; }
    bool inSearchResults() const { return m_model->isResults(); }

public slots:
    void navigate(const QString &path, bool addHistory = true);
    void back(); void forward(); void up(); void refresh();

signals:
    void pathChanged(const QString &path);
    void selectionChanged();
    void statusChanged();
    void newTabRequested(const QString &path);
    void contextMenuRequested(const QPoint &globalPos, bool onItem);
    void quickLookRequested();
    void fileActivated(const QString &path);
    void searchStateChanged(bool running);
    void viewModeChanged(ViewMode m);
    void errorMessage(const QString &msg);
    void focused();

private:
    void applyMode();
    void onActivated(const QModelIndex &i);
    bool eventFilter(QObject *o, QEvent *e) override;
    void showThisPC();
    void showRecent();

    DirModel *m_model; QListView *m_list; QTreeView *m_tree; QStackedWidget *m_stack;
    ItemDelegate *m_del; QLabel *m_empty;
    QString m_path; QStringList m_hist; int m_hpos = -1;
    ViewMode m_mode = ViewMode::Details; bool m_single = false;
    QString m_pendingEdit; bool m_searching = false;
    std::shared_ptr<std::atomic_bool> m_cancelFlag; QString m_searchLabel;
    int m_searchGen = 0;
};
