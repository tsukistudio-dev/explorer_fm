#pragma once
#include "common.h"
#include "folderview.h"
#include "fileops.h"
#include "addressbar.h"
#include "sidebar.h"
#include "preview.h"

struct ClosedTab { QStringList hist; int pos; };

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(const QStringList &startPaths = {}, bool restoreSession = false);
    ~MainWindow();
    FolderView *cur() const;
    int addTab(const QString &path, bool activate = true);
    void saveSession();
    static QList<MainWindow *> &windows();
    // used by the test harness
    FolderView *view() const { return cur(); }
    void setPanel(int mode);   // 0 none 1 details 2 preview
    Sidebar *sidebar() const { return m_side; }
    FileOps *ops() const { return m_ops; }
    void doSearch(const QString &q);
    void quickLook();
    void showProperties(const QStringList &paths);
    void applyAllSettings();
    void toggleTheme(bool dark);
    void toggleSplit();
    void setActivePane(bool second);
    bool splitActive() const { return m_w2 && m_w2->isVisible(); }

protected:
    void closeEvent(QCloseEvent *e) override;
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    void buildUi(); void buildActions(); void buildMenus();
    void connectView(FolderView *v);
    void onTabChanged(int idx);
    void closeTab(int idx);
    void reopenClosed();
    void duplicateTab(int idx);
    void moveTabToWindow(int idx);
    void updateActions(); void updateStatus(); void updateNav(); void updatePanel();
    void doOpen(const QStringList &paths);
    void openWith(const QString &path, const QString &desktopFile);
    void openTerminal(const QString &dir);
    void copyToClipboard(bool cut);
    void paste();
    void deleteSelected(bool permanent);
    void renameSelected();
    void showContext(const QPoint &pos, bool onItem);
    void showSidebarContext(QTreeWidgetItem *it, const QPoint &pos);
    QMenu *buildItemMenu(bool expanded);
    QMenu *buildEmptyMenu();
    QMenu *openWithMenu(const QString &path);
    void compress(const QStringList &paths);
    void extract(const QStringList &paths, bool toFolder);
    void batchRename(const QStringList &paths);
    void focusSearch();
    void runSearch();
    void newItemMenu(QMenu *m);
    void navigateTo(const QString &p);
    void toast(const QString &msg);
    void drivesAction(const QString &dev, const QString &verb, const QString &mount);
    QString dirForNew() const;
    void createFolder();
    QToolButton *cmdButton(const QString &icon, const QString &text, const QString &tip, QMenu *menu = nullptr);

    QTabBar *m_tabs; QStackedWidget *m_stack; QToolButton *m_plus;
    QToolButton *m_back, *m_fwd, *m_up, *m_refresh, *m_histBtn;
    AddressBar *m_addr; QLineEdit *m_search; QToolButton *m_searchOpts;
    QWidget *m_cmdBar; QToolButton *bNew, *bCut, *bCopy, *bPaste, *bRename, *bShare, *bDelete, *bSort, *bView, *bFilter, *bMore, *bDetails, *bPreview;
    Sidebar *m_side; QSplitter *m_split; PreviewWidget *m_pane; QWidget *m_viewFrame;
    QLabel *m_lblItems, *m_lblSel, *m_lblFree; QProgressBar *m_prog; QLabel *m_progLbl; QToolButton *m_pauseBtn, *m_cancelBtn; QToolButton *sbDetails, *sbIcons;
    FileOps *m_ops; QVector<ClosedTab> m_closed; QDialog *m_quick = nullptr; PreviewWidget *m_quickPv = nullptr;
    QTimer m_sessionTimer; bool m_primary = false; int m_panel = 0;
    QAction *aUndo, *aRedo, *aNewTab, *aCloseTab, *aReopen, *aNextTab, *aPrevTab, *aNewWin, *aCut, *aCopy, *aPaste, *aRename, *aDelete, *aPermDelete, *aBack, *aFwd, *aUp, *aRefresh,
            *aAddr, *aSearch, *aNewFolder, *aProps, *aCopyPath, *aQuick, *aHidden, *aDetailsPane, *aPreviewPane, *aSidebar, *aSelectAll, *aTerminal, *aEscape;
    QSplitter *m_panes = nullptr; QWidget *m_w1 = nullptr, *m_w2 = nullptr, *m_strip1 = nullptr, *m_strip2 = nullptr; FolderView *m_pane2 = nullptr; bool m_act2 = false; QAction *aSplit = nullptr, *aSwitchPane = nullptr;
    SearchOpts m_so; QString m_typeFilter;
};
