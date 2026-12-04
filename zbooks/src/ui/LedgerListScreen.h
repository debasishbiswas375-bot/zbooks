#pragma once
#include "core/Models.h"
#include "ui/Screen.h"

namespace storage { class CompanySession; }
class QListWidget;

// "Alter": pick a ledger (type its first letters to jump), Enter opens it for alteration.
class LedgerListScreen : public Screen {
    Q_OBJECT
public:
    explicit LedgerListScreen(storage::CompanySession* session, QWidget* parent = nullptr);
    QString title() const override { return tr("List of Ledgers"); }
    QList<ButtonSpec> buttons() override;
    void onShown() override;
private:
    storage::CompanySession* m_session;
    QListWidget* m_list;
    QVector<core::Ledger> m_ledgers;
};
