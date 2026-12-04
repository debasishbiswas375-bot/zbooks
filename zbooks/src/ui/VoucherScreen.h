#pragma once
#include <QPointer>
#include <QVector>
#include "core/Models.h"
#include "ui/Screen.h"

namespace storage { class CompanySession; }
class QComboBox;
class QCompleter;
class QGridLayout;
class QLabel;
class QLineEdit;
class QStringListModel;

// Accounting voucher entry for Contra / Payment / Receipt / Journal (F4-F7 switch type).
// Flow: Date -> lines (Dr/Cr, Particulars, Amount) -> Narration. The next line is added
// automatically with the balancing amount pre-filled; when Dr = Cr, Enter jumps to Narration.
// Ctrl+A saves, Alt+C creates a ledger on the fly, Esc leaves (asks first if data was typed).
class VoucherScreen : public Screen {
    Q_OBJECT
public:
    // New voucher of the given type...
    VoucherScreen(storage::CompanySession* session, const QString& type, QWidget* parent = nullptr);
    // ...or alteration of an existing voucher (opened from Day Book / ledger account). Alt+D deletes it.
    VoucherScreen(storage::CompanySession* session, const core::Voucher& existing, QWidget* parent = nullptr);
    QString title() const override { return tr("Voucher - %1").arg(m_type); }
    QList<ButtonSpec> buttons() override;
    void onShown() override;
    bool confirmClose() override;

protected:
    bool eventFilter(QObject* w, QEvent* e) override;

private:
    struct Row {
        QComboBox* side = nullptr;
        QLineEdit* ledger = nullptr;
        QLineEdit* amount = nullptr;
        QStringListModel* model = nullptr;
    };

    void buildUi();
    void populate(const core::Voucher& v);
    void deleteVoucher();
    QString signature() const;
    struct Invoice {                            // Sales / Purchase: what will actually be saved
        QVector<core::VoucherEntry> entries;
        core::Paise taxable = 0, cgst = 0, sgst = 0, igst = 0, total = 0;
        QString error;
    };
    bool isSalesPurchase() const { return m_type == "Sales" || m_type == "Purchase"; }
    bool interState() const;
    Invoice computeInvoice(bool strict) const;
    void updateSupplyVisibility();
    void removeLastRow();
    void loadLedgers();
    void setType(const QString& type);
    void clearForm();
    int  addRow(bool isDebit, core::Paise amount);
    void updateCompleter(Row& r);
    void updateHeader();
    void refreshTotals();
    bool dirty() const;
    bool firstRowIsDebit() const;
    void focusRowStart(int i);
    bool commitDate();                      // parse + apply the date field
    bool resolveLedger(int i);              // text -> real ledger name, with rule checks
    void handleEnter(QWidget* w);
    void onAmountEntered(int i);
    void accept();
    void showError(const QString& msg);
    void showOk(const QString& msg);
    const core::Ledger* ledgerByName(const QString& name) const;

    storage::CompanySession* m_session;
    QString m_type;
    QDate m_curDate;
    QVector<core::Ledger> m_ledgers;
    QVector<Row> m_rows;
    QPointer<QWidget> m_lastFocus;
    bool m_editing = false;
    bool m_closing = false;         // set right before leaving after a save/delete, so Esc doesn't ask again
    QString m_editId;
    QDate m_origDate;
    qint64 m_number = 0;
    QString m_initialSig;

    QLabel* m_header;
    QLineEdit* m_date;
    QLabel* m_weekday;
    QLabel* m_supplyLabel;
    QComboBox* m_supply;
    QWidget* m_gridHost;
    QGridLayout* m_grid;
    QLabel* m_totals;
    QLineEdit* m_narration;
    QLabel* m_status;
};
