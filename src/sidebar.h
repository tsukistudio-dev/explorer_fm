#pragma once
#include "common.h"

class Sidebar : public QTreeWidget {
    Q_OBJECT
public:
    enum Roles { PathRole = Qt::UserRole, KindRole, DeviceRole, MountedRole };
    explicit Sidebar(QWidget *p = nullptr);
    void rebuild();
    void setCurrent(const QString &path);
    QStringList pinned() const { return m_pinned; }
    void pin(const QString &path); void unpin(const QString &path);
    bool isPinned(const QString &p) const { return m_pinned.contains(p); }
    QSet<QString> hiddenSections;     // "pinned","thispc","network","trash","recent"
signals:
    void navigateTo(const QString &path);
    void openInNewTab(const QString &path);
    void openInNewWindow(const QString &path);
    void filesDropped(const QStringList &srcs, const QString &dest, bool copy);
    void contextRequested(QTreeWidgetItem *it, const QPoint &globalPos);
    void pinsChanged();
protected:
    void dropEvent(QDropEvent *e) override;
    void dragMoveEvent(QDragMoveEvent *e) override;
    void dragEnterEvent(QDragEnterEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
private:
    QTreeWidgetItem *mk(QTreeWidgetItem *parent, const QString &label, const QString &path, const QIcon &ic, const QString &kind);
    void addDirChildren(QTreeWidgetItem *it);
    void header(const QString &label);
    QStringList m_pinned; QSocketNotifier *m_mountWatch = nullptr; int m_mountFd = -1; QTimer m_remount;
    QTreeWidgetItem *m_pinHeader = nullptr;
};
