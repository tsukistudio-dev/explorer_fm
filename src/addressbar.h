#pragma once
#include "common.h"

class AddressBar : public QWidget {
    Q_OBJECT
public:
    explicit AddressBar(QWidget *p = nullptr);
    void setPath(const QString &path, const QString &displayOverride = QString());
    void startEdit();
    QString path() const { return m_path; }
signals:
    void pathEntered(const QString &path);
protected:
    void mousePressEvent(QMouseEvent *e) override;
    void resizeEvent(QResizeEvent *e) override;
    bool eventFilter(QObject *o, QEvent *e) override;
private:
    void rebuild();
    void stopEdit();
    QWidget *m_crumbs; QHBoxLayout *m_cl; QLineEdit *m_edit; QToolButton *m_icon;
    QString m_path, m_display; QStringList m_parts; QCompleter *m_comp; QFileSystemModel *m_fsm;
};
