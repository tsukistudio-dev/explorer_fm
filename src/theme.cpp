#include "common.h"
Theme T;

void Theme::update() {
    if (dark) {
        bg = "#202020"; panel = "#2b2b2b"; content = "#191919"; text = "#ffffff"; sub = "#a0a0a0";
        border = "#383838"; hover = QColor(255, 255, 255, 14); header = "#202020";
        selected = accent; selected.setAlpha(60); selectedBorder = accent.lighter(130);
    } else {
        bg = "#f3f3f3"; panel = "#ffffff"; content = "#ffffff"; text = "#1b1b1b"; sub = "#616161";
        border = "#e0e0e0"; hover = QColor(0, 0, 0, 12); header = "#ffffff";
        selected = accent; selected.setAlpha(38); selectedBorder = accent;
    }
}
static QString rgba(const QColor &c) {
    return QString("rgba(%1,%2,%3,%4)").arg(c.red()).arg(c.green()).arg(c.blue()).arg(c.alphaF(), 0, 'f', 3);
}
QString buildStyleSheet() {
    const int rowPad = T.density ? 6 : 2;
    QString s = R"(
* { outline: 0; }
QMainWindow, QDialog { background: %bg%; }
QWidget#central { background: %bg%; }
QWidget#chrome { background: %panel%; border-top-right-radius: 8px; }
QWidget { color: %text%; }
QToolTip { background: %panel%; color: %text%; border: 1px solid %border%; padding: 3px 6px; }
QToolButton { background: transparent; border: 1px solid transparent; border-radius: 4px; padding: 4px 6px; }
QToolButton:hover { background: %hover%; }
QToolButton:pressed { background: %hover2%; }
QToolButton:checked { background: %hover2%; }
QToolButton:disabled { color: %sub%; }
QToolButton::menu-indicator { image: none; width: 0; }
QToolButton#cmd { padding: 4px 8px; }
QFrame#sep { background: %border%; max-width: 1px; min-width: 1px; }
QLineEdit { background: %panel%; border: 1px solid %border%; border-bottom: 1px solid %sub%; border-radius: 4px; padding: 3px 6px; selection-background-color: %accent%; selection-color: white; }
QLineEdit:focus { border-bottom: 2px solid %accent%; }
QWidget#addrframe { background: %panel%; border: 1px solid %border%; border-radius: 4px; }
QWidget#addrframe QLineEdit { border: none; background: transparent; }
QListView, QTreeView, QTreeWidget { background: %content%; border: none; alternate-background-color: %content%; }
QWidget#viewframe { background: %content%; border: 1px solid %border%; border-radius: 6px; }
QTreeWidget#sidebar { background: %bg%; }
QTreeView::item, QListView::item, QTreeWidget::item { padding: %pad%px 2px; border-radius: 4px; }
QTreeView::item:hover, QListView::item:hover, QTreeWidget::item:hover { background: %hover%; }
QTreeView::item:selected, QListView::item:selected, QTreeWidget::item:selected { background: %sel%; color: %text%; }
QTreeView::branch { background: transparent; }
QHeaderView { background: %content%; }
QHeaderView::section { background: %content%; color: %sub%; border: none; border-right: 1px solid %border%; padding: 4px 8px; }
QHeaderView::section:hover { background: %hover%; }
QScrollBar:vertical { background: transparent; width: 12px; margin: 0; }
QScrollBar::handle:vertical { background: %sub%; border-radius: 3px; min-height: 30px; margin: 2px 3px; }
QScrollBar:horizontal { background: transparent; height: 12px; }
QScrollBar::handle:horizontal { background: %sub%; border-radius: 3px; min-width: 30px; margin: 3px 2px; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }
QMenu { background: %panel%; border: 1px solid %border%; border-radius: 8px; padding: 4px; }
QMenu::item { padding: 5px 28px 5px 28px; border-radius: 4px; margin: 1px 2px; }
QMenu::item:selected { background: %hover2%; }
QMenu::item:disabled { color: %sub%; }
QMenu::separator { height: 1px; background: %border%; margin: 4px 8px; }
QTabBar { background: %bg%; }
QTabBar::tab { background: transparent; color: %sub%; padding: 6px 10px 6px 12px; min-width: 120px; max-width: 220px; border-top-left-radius: 8px; border-top-right-radius: 8px; margin-right: 1px; }
QTabBar::tab:hover { background: %hover%; }
QTabBar::tab:selected { background: %panel%; color: %text%; }
QTabBar::close-button { subcontrol-position: right; border-radius: 3px; }
QStatusBar { background: %bg%; color: %sub%; }
QStatusBar::item { border: none; }
QSplitter::handle { background: transparent; }
QProgressBar { background: %hover2%; border: none; border-radius: 3px; height: 6px; text-align: center; color: transparent; }
QProgressBar::chunk { background: %accent%; border-radius: 3px; }
QPushButton { background: %panel%; border: 1px solid %border%; border-radius: 4px; padding: 5px 14px; }
QPushButton:hover { background: %hover2%; }
QPushButton:default { background: %accent%; color: white; border-color: %accent%; }
QComboBox, QSpinBox { background: %panel%; border: 1px solid %border%; border-radius: 4px; padding: 3px 6px; }
QPlainTextEdit, QTextEdit { background: %content%; border: none; }
QGroupBox { border: 1px solid %border%; border-radius: 6px; margin-top: 8px; padding-top: 8px; }
QGroupBox::title { subcontrol-origin: margin; left: 8px; color: %sub%; }
QTabWidget::pane { border: 1px solid %border%; border-radius: 4px; }
)";
    QColor h2 = T.hover; h2.setAlpha(T.dark ? 28 : 24);
    s.replace("%bg%", T.bg.name()).replace("%panel%", T.panel.name()).replace("%content%", T.content.name())
     .replace("%text%", T.text.name()).replace("%sub%", T.sub.name()).replace("%border%", T.border.name())
     .replace("%hover2%", rgba(h2)).replace("%hover%", rgba(T.hover)).replace("%sel%", rgba(T.selected))
     .replace("%accent%", T.accent.name()).replace("%pad%", QString::number(rowPad));
    return s;
}
void applyTheme(QApplication &app) {
    T.update();
    QPalette p;
    p.setColor(QPalette::Window, T.bg); p.setColor(QPalette::WindowText, T.text);
    p.setColor(QPalette::Base, T.content); p.setColor(QPalette::AlternateBase, T.content);
    p.setColor(QPalette::Text, T.text); p.setColor(QPalette::Button, T.panel);
    p.setColor(QPalette::ButtonText, T.text); p.setColor(QPalette::ToolTipBase, T.panel);
    p.setColor(QPalette::ToolTipText, T.text); p.setColor(QPalette::Highlight, T.accent);
    p.setColor(QPalette::HighlightedText, Qt::white); p.setColor(QPalette::PlaceholderText, T.sub);
    p.setColor(QPalette::Disabled, QPalette::Text, T.sub);
    app.setPalette(p);
    QFont f = app.font();
    if (!T.fontFamily.isEmpty()) f.setFamily(T.fontFamily);
    f.setPointSizeF(T.fontSize);
    app.setFont(f);
    app.setStyleSheet(buildStyleSheet());
}
