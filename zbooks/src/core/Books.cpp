#include "core/Books.h"

namespace core {

bool Books::isUnder(const QString& groupId, const QString& ancestorId) const {
    QString g = groupId;
    for (int guard = 0; !g.isEmpty() && guard < 64; ++guard) {
        if (g == ancestorId) return true;
        g = groupById.value(g).parentId;
    }
    return false;
}

LedgerTotals Books::groupTotals(const QString& groupId) const {
    LedgerTotals t;
    for (const Ledger& l : ledgers) {
        if (!isUnder(l.groupId, groupId)) continue;
        const LedgerTotals lt = totals.value(l.id);
        t.opening += lt.opening; t.debit += lt.debit; t.credit += lt.credit;
    }
    return t;
}

Books Books::load(IGroupRepository& g, ILedgerRepository& l, IVoucherRepository& v, const QDate& from, const QDate& to) {
    Books b;
    b.from = from;
    b.to = to;
    b.groups = g.list();
    b.ledgers = l.list();
    for (const Group& x : b.groups) b.groupById.insert(x.id, x);
    for (const Ledger& x : b.ledgers) {
        b.ledgerById.insert(x.id, x);
        LedgerTotals t;
        t.opening = x.openingIsDebit ? x.openingBalance : -x.openingBalance;
        b.totals.insert(x.id, t);
    }

    for (const Voucher& vo : v.findByDateRange(QDate(2000, 1, 1), to)) {
        const bool inPeriod = vo.date >= from;
        for (const VoucherEntry& e : vo.entries) {
            auto it = b.totals.find(e.ledgerId);
            if (it == b.totals.end()) continue;
            if (!inPeriod)        it->opening += e.isDebit ? e.amount : -e.amount;
            else if (e.isDebit)   it->debit += e.amount;
            else                  it->credit += e.amount;
        }
        if (inPeriod) b.periodVouchers.push_back(vo);
    }

    for (const Ledger& x : b.ledgers) {          // profit & loss ledgers restart at zero each period
        const QString nat = b.natureOf(x);
        if (nat == "Income" || nat == "Expense") {
            LedgerTotals& t = b.totals[x.id];
            b.priorProfitSigned += t.opening;
            t.opening = 0;
        }
    }
    return b;
}

} // namespace core
