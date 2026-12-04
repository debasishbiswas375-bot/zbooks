#pragma once
#include <QDate>
#include <QString>
#include <QVector>
#include <QtGlobal>

namespace core {

// Money is ALWAYS stored as whole paise (integer). Never use float/double for accounts.
using Paise = qint64;

struct Group  { QString id; QString name; QString parentId; QString nature; };  // nature: Asset/Liability/Income/Expense

struct Ledger {
    QString id;                // stable ID (never the name - names can be renamed)
    QString name;
    QString groupId;
    Paise   openingBalance = 0;
    bool    openingIsDebit = true;
    // --- tax set-up (milestone 5) ---
    int     gstRateBp = 0;     // rate in basis points: 18% = 1800. Used by Sales/Purchase ledgers (GST) and TDS ledgers
    QString taxKind;           // Duties & Taxes ledgers: "CGST", "SGST", "IGST" or "TDS"; otherwise ""
    QString taxDir;            // "Output" (collected on sales) or "Input" (paid on purchases)
    QString taxSection;        // TDS section, e.g. "194C"
    QString gstin;             // party ledgers
    QString pan;
};

struct VoucherEntry { QString ledgerId; Paise amount = 0; bool isDebit = true; };

struct Voucher {
    QString id;
    QString type;              // Payment, Receipt, Journal, Contra, Sales, Purchase
    qint64  number = 0;
    QDate   date;
    QString narration;
    QVector<VoucherEntry> entries;

    // Double-entry rule: total debits must equal total credits.
    bool isBalanced() const {
        if (entries.size() < 2) return false;
        Paise dr = 0, cr = 0;
        for (const auto& e : entries) (e.isDebit ? dr : cr) += e.amount;
        return dr == cr && dr > 0;
    }
};

} // namespace core
