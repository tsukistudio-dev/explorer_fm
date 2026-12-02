#pragma once
#include "common.h"

class PreviewWidget : public QWidget {
    Q_OBJECT
public:
    explicit PreviewWidget(QWidget *p = nullptr);
    enum Mode { Details, Preview };
    void setMode(Mode m) { m_mode = m; show_(); }
    void setPaths(const QStringList &paths, const QString &folder);
    QString currentPath() const { return m_path; }
    void setLarge(bool b) { m_large = b; }
private:
    void show_();
    void renderPreview(const QString &path);
    QWidget *infoBlock(const QString &path);
    QVBoxLayout *m_lay; QLabel *m_title; QStackedWidget *m_stack; QLabel *m_img; QPlainTextEdit *m_text; QLabel *m_note; QWidget *m_info; QVBoxLayout *m_infoLay;
    QString m_path, m_folder; QStringList m_paths; Mode m_mode = Details; bool m_large = false; int m_gen = 0;
};
