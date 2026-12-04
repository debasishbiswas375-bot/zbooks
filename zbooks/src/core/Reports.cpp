#include "core/Reports.h"

namespace core {

namespace {

struct Item { QString id, name; Paise amount; };

void padToSameLength(QVector<ReportRow>& a, QVector<ReportRow>& b) {
    ReportRow blank; blank.blank = true;
    while (a.size() < b.size()) a.push_back(blank);
    while (b.size() < a.size()) b.push_back(blank);
}

ReportRow row(const QString& text, Paise amount, const QString& target = QString(), bool bold = false) {
    ReportRow r; r.text = text; r.amount = amount; r.target = target; r.bold = bold; return r;
}

void addItems(QVector<ReportRow>& side, const QVector<Item>& items) {
    for (const Item& i : items) side.push_back(row(i.name, i.amount, "group:" + i.id));
}

Paise sum(const QVector<Item>& v) { Paise s = 0; for (const Item& i : v) s += i.amount; return s; }

} // namespace

TwoSided profitAndLoss(const Books& b, Paise* grossOut, Paise* netOut) {
    QVector<Item> tradeL, tradeR, pnlL, pnlR;
    for (const Group& g : b.groups) {
        if (!g.parentId.isEmpty()) continue;
        const LedgerTotals t = b.groupTotals(g.id);
        if (g.nature == "Expense") {
            const Paise amt = t.debit - t.credit;
            if (amt == 0) continue;
            ((g.id == "grp.purchase" || g.id == "grp.directexp") ? tradeL : pnlL).push_back({g.id, g.name, amt});
        } else if (g.nature == "Income") {
            const Paise amt = t.credit - t.debit;
            if (amt == 0) continue;
            ((g.id == "grp.sales" || g.id == "grp.directinc") ? tradeR : pnlR).push_back({g.id, g.name, amt});
        }
    }

    TwoSided r;
    // ---- trading part ----
    addItems(r.left, tradeL);
    addItems(r.right, tradeR);
    const Paise gross = sum(tradeR) - sum(tradeL);                  // profit positive
    padToSameLength(r.left, r.right);
    if (gross >= 0) r.left.push_back(row("Gross Profit c/o", gross, QString(), true));
    else            r.right.push_back(row("Gross Loss c/o", -gross, QString(), true));
    padToSameLength(r.left, r.right);
    const Paise tradeTotal = sum(tradeL) + (gross >= 0 ? gross : 0);
    r.left.push_back(row("Total", tradeTotal, QString(), true));
    r.right.push_back(row("Total", tradeTotal, QString(), true));

    // ---- profit & loss part ----
    if (gross >= 0) r.right.push_back(row("Gross Profit b/f", gross, QString(), true));
    else            r.left.push_back(row("Gross Loss b/f", -gross, QString(), true));
    addItems(r.left, pnlL);
    addItems(r.right, pnlR);
    const Paise net = gross + sum(pnlR) - sum(pnlL);
    padToSameLength(r.left, r.right);
    if (net >= 0) r.left.push_back(row("Net Profit", net, QString(), true));
    else          r.right.push_back(row("Net Loss", -net, QString(), true));
    padToSameLength(r.left, r.right);
    const Paise plTotal = (gross < 0 ? -gross : 0) + sum(pnlL) + (net >= 0 ? net : 0);
    r.left.push_back(row("Total", plTotal, QString(), true));
    r.right.push_back(row("Total", plTotal, QString(), true));
    r.leftTotal = r.rightTotal = plTotal;

    if (grossOut) *grossOut = gross;
    if (netOut) *netOut = net;
    return r;
}

TwoSided balanceSheet(const Books& b) {
    Paise net = 0;
    profitAndLoss(b, nullptr, &net);

    TwoSided r;
    for (const Group& g : b.groups) {
        if (!g.parentId.isEmpty()) continue;
        const Paise closing = b.groupTotals(g.id).closing();
        if (closing == 0) continue;
        if (g.nature == "Liability")      r.left.push_back(row(g.name, -closing, "group:" + g.id));
        else if (g.nature == "Asset")     r.right.push_back(row(g.name, closing, "group:" + g.id));
    }
    const Paise plAccount = -b.priorProfitSigned + net;              // credit (profit) positive
    if (plAccount != 0) r.left.push_back(row("Profit & Loss A/c", plAccount, QString(), true));

    for (const ReportRow& x : r.left)  r.leftTotal += x.amount;
    for (const ReportRow& x : r.right) r.rightTotal += x.amount;
    const Paise diff = r.leftTotal - r.rightTotal;                   // opening balances that don't tally
    if (diff > 0)      { r.right.push_back(row("Difference in Opening Balances", diff, QString(), true)); r.rightTotal += diff; }
    else if (diff < 0) { r.left.push_back(row("Difference in Opening Balances", -diff, QString(), true)); r.leftTotal += -diff; }

    padToSameLength(r.left, r.right);
    r.left.push_back(row("Total", r.leftTotal, QString(), true));
    r.right.push_back(row("Total", r.rightTotal, QString(), true));
    return r;
}

QVector<TbRow> trialBalance(const Books& b, const QString& parentGroupId) {
    QVector<TbRow> out;
    for (const Group& g : b.groups) {
        if (g.parentId != parentGroupId) continue;
        const LedgerTotals t = b.groupTotals(g.id);
        if (t.isZero()) continue;
        TbRow r; r.text = g.name; r.target = "group:" + g.id; r.isGroup = true; r.bold = true; r.t = t;
        out.push_back(r);
    }
    if (!parentGroupId.isEmpty()) {
        for (const Ledger& l : b.ledgers) {
            if (l.groupId != parentGroupId) continue;
            const LedgerTotals t = b.totals.value(l.id);
            if (t.isZero()) continue;
            TbRow r; r.text = l.name; r.target = "ledger:" + l.id; r.t = t;
            out.push_back(r);
        }
        return out;
    }
    // Top level: carry the profit/loss of earlier periods, and expose any opening-balance mismatch.
    if (b.priorProfitSigned != 0) {
        TbRow r; r.text = "Profit & Loss A/c"; r.bold = true; r.t.opening = b.priorProfitSigned;
        out.push_back(r);
    }
    Paise openingSum = 0;
    for (const TbRow& r : out) openingSum += r.t.opening;
    if (openingSum != 0) {
        TbRow r; r.text = "Difference in Opening Balances"; r.bold = true; r.t.opening = -openingSum;
        out.push_back(r);
    }
    return out;
}

QVector<LedgerLine> ledgerAccount(const Books& b, const QString& ledgerId) {
    QVector<LedgerLine> out;
    Paise running = b.totals.value(ledgerId).opening;
    for (const Voucher& v : b.periodVouchers) {
        Paise dr = 0, cr = 0;
        for (const VoucherEntry& e : v.entries) if (e.ledgerId == ledgerId) (e.isDebit ? dr : cr) += e.amount;
        if (dr == 0 && cr == 0) continue;

        QStringList others;                                          // the ledgers on the opposite side
        for (const VoucherEntry& e : v.entries) {
            if (e.ledgerId == ledgerId || e.isDebit == (dr > 0)) continue;
            const QString n = b.ledgerById.value(e.ledgerId).name;
            if (!others.contains(n)) others << n;
        }
        LedgerLine l;
        l.date = v.date; l.type = v.type; l.number = v.number; l.voucherId = v.id;
        l.particulars = others.join(", ");
        l.debit = dr; l.credit = cr;
        running += dr - cr;
        l.balance = running;
        out.push_back(l);
    }
    return out;
}

GstSummary gstSummary(const Books& b) {
    GstSummary g;
    for (const Voucher& v : b.periodVouchers) {
        const bool sales = v.type == "Sales", purchase = v.type == "Purchase";
        if (!sales && !purchase) continue;
        GstLine& line = sales ? g.outward : g.inward;
        for (const VoucherEntry& e : v.entries) {
            const Ledger l = b.ledgerById.value(e.ledgerId);
            const Paise signedAmt = e.isDebit ? e.amount : -e.amount;          // Dr +
            const Paise forSide = sales ? -signedAmt : signedAmt;               // Sales: credits count, Purchase: debits count
            if (l.groupId == "grp.sales" || l.groupId == "grp.purchase") line.taxable += forSide;
            else if (l.taxKind == "CGST") line.cgst += forSide;
            else if (l.taxKind == "SGST") line.sgst += forSide;
            else if (l.taxKind == "IGST") line.igst += forSide;
        }
    }
    return g;
}

QVector<TdsRow> tdsSummary(const Books& b) {
    QVector<TdsRow> out;
    for (const Ledger& l : b.ledgers) {
        if (l.taxKind != "TDS") continue;
        const LedgerTotals t = b.totals.value(l.id);
        TdsRow r;
        r.ledgerId = l.id; r.name = l.name; r.section = l.taxSection; r.rateBp = l.gstRateBp;
        r.deducted = t.credit; r.paid = t.debit; r.payable = -t.closing();       // credit balance = still to be deposited
        out.push_back(r);
    }
    return out;
}

} // namespace core
