#pragma once
#include "ui/Screen.h"

class QListWidget;

// The "Gateway" main menu: Up/Down to move, Enter to open.
// F4..F9 jump straight to voucher entry, like Tally.
class GatewayScreen : public Screen {
    Q_OBJECT
public:
    explicit GatewayScreen(QWidget* parent = nullptr);
    QString title() const override { return tr("Gateway"); }
    QList<ButtonSpec> buttons() override;
    void onShown() override;

signals:
    void activated(const QString& actionId);

private:
    QListWidget* m_list;
};
