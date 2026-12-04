#pragma once
#include <QDate>
#include <QHash>
#include <QVector>
#include "core/Models.h"
#include "core/Repository.h"

namespace core {

// Signed convention everywhere in reports: Debit = positive, Credit = negative.
struct LedgerTotals {
    Paise opening = 0;   // balance brought forward at the start of the period
    Paise debit = 0;     // period debits
    Paise credit = 0;    // period credits
    Paise closing() const { return opening + debit - credit; }
    bool isZero() const { return opening == 0 && debit == 0 && credit == 0; }
};

// Everything the reports need for one period [from, to]: masters + all vouchers up to `to`,
// already totalled per ledger. Opening balances roll forward automatically from earlier years.
// Income/Expense ledgers start every period at zero; what they earned before goes into priorProfitSigned
// (it shows up as "Profit & Loss A/c" on the Balance Sheet).
class Books {
public:
    static Books load(IGroupRepository& groups, ILedgerRepository& ledgers, IVoucherRepository& vouchers,
                      const QDate& from, const QDate& to);

    QDate from, to;
    QVector<Group> groups;
    QVector<Ledger> ledgers;
    QHash<QString, Group> groupById;
    QHash<QString, Ledger> ledgerById;
    QHash<QString, LedgerTotals> totals;      // by ledger id
    QVector<Voucher> periodVouchers;          // vouchers dated within [from, to], oldest first
    Paise priorProfitSigned = 0;              // Dr positive: a past PROFIT is negative

    QString natureOf(const Ledger& l) const { return groupById.value(l.groupId).nature; }
    bool isUnder(const QString& groupId, const QString& ancestorId) const;
    LedgerTotals groupTotals(const QString& groupId) const;     // group + all sub-groups + their ledgers
};

} // namespace core
