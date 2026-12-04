#pragma once
#include <QString>
#include <QVector>
#include "core/Books.h"

namespace core {

struct ReportRow {
    QString text;
    Paise amount = 0;
    QString target;          // "group:<id>" or "ledger:<id>" for drill-down, "" if none
    bool bold = false;
    bool blank = false;      // padding row so both sides line up
};

// Tally-style two-sided statement (left = Dr side / Liabilities, right = Cr side / Assets).
struct TwoSided {
    QVector<ReportRow> left, right;
    Paise leftTotal = 0, rightTotal = 0;
};

struct TbRow {
    QString text;
    QString target;
    bool isGroup = false;
    bool bold = false;
    LedgerTotals t;          // signed
};

struct LedgerLine {
    QDate date;
    QString particulars;
    QString type;
    qint64 number = 0;
    QString voucherId;
    Paise debit = 0, credit = 0;
    Paise balance = 0;       // signed running balance after this line
};

// Gross profit / net profit for the period are returned through the out-parameters (profit positive).
TwoSided profitAndLoss(const Books& b, Paise* grossProfit = nullptr, Paise* netProfit = nullptr);
TwoSided balanceSheet(const Books& b);
// Children of `parentGroupId` (empty = top level): sub-groups first, then ledgers directly under it.
QVector<TbRow> trialBalance(const Books& b, const QString& parentGroupId);
QVector<LedgerLine> ledgerAccount(const Books& b, const QString& ledgerId);

struct GstLine { Paise taxable = 0, cgst = 0, sgst = 0, igst = 0; Paise tax() const { return cgst + sgst + igst; } };
struct GstSummary {
    GstLine outward;   // Sales vouchers: taxable value + GST collected
    GstLine inward;    // Purchase vouchers: taxable value + GST paid (input credit)
    GstLine net() const { GstLine n; n.cgst = outward.cgst - inward.cgst; n.sgst = outward.sgst - inward.sgst; n.igst = outward.igst - inward.igst; return n; }
};
GstSummary gstSummary(const Books& b);

struct TdsRow { QString ledgerId, name, section; int rateBp = 0; Paise deducted = 0, paid = 0, payable = 0; };
QVector<TdsRow> tdsSummary(const Books& b);

} // namespace core
