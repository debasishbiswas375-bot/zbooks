#include "ui/Theme.h"
#include <QApplication>
#include <QFont>

namespace theme {

static const char* kStyle = R"(
QMainWindow, #root { background: #f3f6f8; }
QLabel { color: #10303a; }

#topBar { background: #0f4c5c; }
#topBar QLabel { color: #ffffff; font-weight: 600; }
#screenTitle { font-size: 15px; }

#buttonBar { background: #d5e4ec; border-left: 1px solid #9db5c2; }
#buttonBar QPushButton {
    text-align: left; padding: 6px 10px;
    background: #eef4f8; color: #10303a;
    border: 1px solid #9db5c2; border-radius: 0;
}
#buttonBar QPushButton:hover { background: #fff3c4; }

#gatewayBox { background: #ffffff; border: 1px solid #9db5c2; }
#gatewayHeader { background: #0f4c5c; color: #ffffff; padding: 7px; font-weight: 600; }

QListWidget { background: #ffffff; border: none; outline: 0; font-size: 14px; color: #10303a; }
QListWidget::item { padding: 5px 16px; }
QListWidget::item:selected { background: #f6c744; color: #10303a; }
QListWidget::item:disabled { color: #0f4c5c; font-weight: bold; }

QTreeWidget { background: #ffffff; border: none; outline: 0; font-size: 14px; color: #10303a; }
QTreeWidget::item { padding: 3px 4px; }
QTreeWidget::item:selected { background: #f6c744; color: #10303a; }
QHeaderView::section { background: #0f4c5c; color: #ffffff; padding: 5px 8px; border: none; font-weight: 600; }

QTableWidget { background: #ffffff; border: none; outline: 0; font-size: 14px; color: #10303a; gridline-color: #ffffff; }
QTableWidget::item { padding: 3px 8px; }
QTableWidget::item:selected { background: #f6c744; color: #10303a; }
#reportSubtitle { background: #e3edf2; color: #10303a; padding: 5px 12px; border-bottom: 1px solid #9db5c2; }
#formBox { background: #ffffff; border: 1px solid #9db5c2; }
#formBox QLabel { font-size: 14px; }
QLineEdit, QComboBox { background: #ffffff; color: #10303a; border: 1px solid #9db5c2; padding: 5px 8px; font-size: 14px; }
QLineEdit:focus, QComboBox:focus { border: 2px solid #f6c744; }

#voucherTotals { color: #35505c; font-weight: 600; }
#statusHint { background: #d5e4ec; color: #35505c; padding: 4px 12px; border-top: 1px solid #9db5c2; }
#placeholderText { font-size: 16px; color: #35505c; }
)";

void apply(QApplication& app) {
    QFont f = app.font();
    f.setPointSize(11);
    app.setFont(f);
    app.setStyleSheet(QString::fromUtf8(kStyle));
}

} // namespace theme
