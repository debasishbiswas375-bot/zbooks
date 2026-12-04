#include "storage/SqliteRepositories.h"
#include <QHash>
#include <QUuid>
#include "core/FinancialYear.h"
#include "core/Tax.h"
#include "core/VoucherRules.h"

namespace storage {

using core::Group;
using core::Ledger;

static Group readGroup(Stmt& st) { return Group{st.text(0), st.text(1), st.text(2), st.text(3)}; }

static Ledger readLedger(Stmt& st) {
    Ledger l;
    l.id = st.text(0);
    l.name = st.text(1);
    l.groupId = st.text(2);
    l.openingBalance = st.int64(3);
    l.openingIsDebit = st.int64(4) != 0;
    l.gstRateBp = int(st.int64(5));
    l.taxKind = st.text(6);
    l.taxDir = st.text(7);
    l.taxSection = st.text(8);
    l.gstin = st.text(9);
    l.pan = st.text(10);
    return l;
}

QVector<Group> SqliteGroupRepository::list() {
    QVector<Group> out;
    Stmt st(m_s.masters(), "SELECT id,name,parent_id,nature FROM groups ORDER BY name");
    while (st.step()) out.push_back(readGroup(st));
    return out;
}

bool SqliteGroupRepository::find(const QString& id, Group* out) {
    Stmt st(m_s.masters(), "SELECT id,name,parent_id,nature FROM groups WHERE id=?1");
    st.bind(1, id);
    if (!st.step()) return false;
    if (out) *out = readGroup(st);
    return true;
}

QVector<Ledger> SqliteLedgerRepository::list() {
    QVector<Ledger> out;
    Stmt st(m_s.masters(), "SELECT id,name,group_id,opening_paise,opening_is_debit,gst_rate_bp,tax_kind,tax_dir,tax_section,gstin,pan FROM ledgers ORDER BY name");
    while (st.step()) out.push_back(readLedger(st));
    return out;
}

bool SqliteLedgerRepository::find(const QString& id, Ledger* out) {
    Stmt st(m_s.masters(), "SELECT id,name,group_id,opening_paise,opening_is_debit,gst_rate_bp,tax_kind,tax_dir,tax_section,gstin,pan FROM ledgers WHERE id=?1");
    st.bind(1, id);
    if (!st.step()) return false;
    if (out) *out = readLedger(st);
    return true;
}

bool SqliteLedgerRepository::save(const Ledger& l, QString* err) {
    const QString name = l.name.trimmed();
    if (name.isEmpty()) { if (err) *err = QStringLiteral("Ledger name cannot be empty."); return false; }
    if (!l.gstin.trimmed().isEmpty() && !core::isValidGstin(l.gstin)) { if (err) *err = QStringLiteral("The GSTIN is not valid (15 characters, with a correct check letter)."); return false; }
    if (!l.pan.trimmed().isEmpty() && !core::isValidPan(l.pan)) { if (err) *err = QStringLiteral("The PAN is not valid (format AAAAA9999A)."); return false; }
    if (l.gstRateBp < 0 || l.gstRateBp > 10000) { if (err) *err = QStringLiteral("The rate must be between 0 and 100 percent."); return false; }
    if (l.openingBalance < 0) { if (err) *err = QStringLiteral("Opening balance cannot be negative."); return false; }

    Db& db = m_s.masters();
    {   // The name must be unique across ledgers AND groups (same rule as Tally).
        Stmt dup(db, "SELECT 1 FROM ledgers WHERE name=?1 COLLATE NOCASE AND id<>?2 "
                     "UNION ALL SELECT 1 FROM groups WHERE name=?1 COLLATE NOCASE");
        dup.bind(1, name).bind(2, l.id);
        if (dup.step()) { if (err) *err = QStringLiteral("A ledger or group named \"%1\" already exists.").arg(name); return false; }
    }
    {
        Stmt g(db, "SELECT 1 FROM groups WHERE id=?1");
        g.bind(1, l.groupId);
        if (!g.step()) { if (err) *err = QStringLiteral("Please choose a valid group."); return false; }
    }

    return m_s.transact(db, QStringLiteral("masters.zdb"), [&](QString* e) {
        Stmt up(db, "INSERT INTO ledgers(id,name,group_id,opening_paise,opening_is_debit,gst_rate_bp,tax_kind,tax_dir,tax_section,gstin,pan) "
                    "VALUES(?1,?2,?3,?4,?5,?6,?7,?8,?9,?10,?11) "
                    "ON CONFLICT(id) DO UPDATE SET name=excluded.name, group_id=excluded.group_id, "
                    "opening_paise=excluded.opening_paise, opening_is_debit=excluded.opening_is_debit, "
                    "gst_rate_bp=excluded.gst_rate_bp, tax_kind=excluded.tax_kind, tax_dir=excluded.tax_dir, "
                    "tax_section=excluded.tax_section, gstin=excluded.gstin, pan=excluded.pan");
        up.bind(1, l.id).bind(2, name).bind(3, l.groupId)
          .bind(4, qint64(l.openingBalance)).bind(5, qint64(l.openingIsDebit ? 1 : 0))
          .bind(6, qint64(l.gstRateBp)).bind(7, l.taxKind).bind(8, l.taxDir)
          .bind(9, l.taxSection.trimmed()).bind(10, l.gstin.trimmed().toUpper()).bind(11, l.pan.trimmed().toUpper());
        if (!up.run()) { if (e) *e = up.error(); return false; }
        return true;
    }, err);
}

bool SqliteLedgerRepository::remove(const QString& id, QString* err) {
    Db& db = m_s.masters();
    {
        Stmt st(db, "SELECT reserved FROM ledgers WHERE id=?1");
        st.bind(1, id);
        if (!st.step()) { if (err) *err = QStringLiteral("Ledger not found."); return false; }
        if (st.int64(0) != 0) { if (err) *err = QStringLiteral("Built-in ledgers cannot be deleted."); return false; }
    }
    if (m_s.vouchers().isLedgerUsed(id)) {
        if (err) *err = QStringLiteral("This ledger has transactions, so it cannot be deleted.");
        return false;
    }
    return m_s.transact(db, QStringLiteral("masters.zdb"), [&](QString* e) {
        Stmt del(db, "DELETE FROM ledgers WHERE id=?1");
        del.bind(1, id);
        if (!del.run()) { if (e) *e = del.error(); return false; }
        return true;
    }, err);
}

// ---------------- vouchers ----------------
qint64 SqliteVoucherRepository::nextNumber(const QString& type, const QDate& date) {
    Db* db = m_s.voucherDb(date, false, nullptr);
    if (!db) return 1;
    Stmt st(*db, "SELECT COALESCE(MAX(number),0)+1 FROM vouchers WHERE type=?1");
    st.bind(1, type);
    return st.step() ? st.int64(0) : 1;
}

static bool insertEntries(Db& db, const core::Voucher& v, QString* e);

bool SqliteVoucherRepository::save(core::Voucher& v, QString* err) {
    QHash<QString, Ledger> byId;
    for (const Ledger& l : m_s.ledgers().list()) byId.insert(l.id, l);
    const QString problem = core::validateVoucher(v, byId);
    if (!problem.isEmpty()) { if (err) *err = problem; return false; }

    Db* db = m_s.voucherDb(v.date, true, err);
    if (!db) return false;
    const QString file = core::vouchersFileName(core::fyLabel(v.date));

    const QString oldId = v.id;
    const qint64 oldNumber = v.number;
    if (v.id.isEmpty()) v.id = QUuid::createUuid().toString(QUuid::WithoutBraces);

    const bool ok = m_s.transact(*db, file, [&](QString* e) {
        if (v.number == 0) {                       // numbered inside the transaction: no duplicates
            Stmt n(*db, "SELECT COALESCE(MAX(number),0)+1 FROM vouchers WHERE type=?1");
            n.bind(1, v.type);
            if (!n.step()) { if (e) *e = n.error(); return false; }
            v.number = n.int64(0);
        }
        Stmt head(*db, "INSERT INTO vouchers(id,type,number,date,narration) VALUES(?1,?2,?3,?4,?5)");
        head.bind(1, v.id).bind(2, v.type).bind(3, v.number)
            .bind(4, v.date.toString(Qt::ISODate)).bind(5, v.narration);
        if (!head.run()) { if (e) *e = QStringLiteral("Could not save the voucher: ") + head.error(); return false; }

        return insertEntries(*db, v, e);
    }, err);
    if (!ok) { v.id = oldId; v.number = oldNumber; }
    return ok;
}

static bool insertEntries(Db& db, const core::Voucher& v, QString* e) {
    int line = 0;
    for (const core::VoucherEntry& en : v.entries) {
        Stmt row(db, "INSERT INTO entries(voucher_id,line_no,ledger_id,amount_paise,is_debit) VALUES(?1,?2,?3,?4,?5)");
        row.bind(1, v.id).bind(2, qint64(++line)).bind(3, en.ledgerId)
           .bind(4, qint64(en.amount)).bind(5, qint64(en.isDebit ? 1 : 0));
        if (!row.run()) { if (e) *e = QStringLiteral("Could not save a voucher line: ") + row.error(); return false; }
    }
    return true;
}

bool SqliteVoucherRepository::update(const core::Voucher& v, const QDate& originalDate, QString* err) {
    if (core::fyLabel(v.date) != core::fyLabel(originalDate)) {
        if (err) *err = QStringLiteral("The new date is in a different financial year. Delete this voucher and enter it again there.");
        return false;
    }
    QHash<QString, Ledger> byId;
    for (const Ledger& l : m_s.ledgers().list()) byId.insert(l.id, l);
    const QString problem = core::validateVoucher(v, byId);
    if (!problem.isEmpty()) { if (err) *err = problem; return false; }

    Db* db = m_s.voucherDb(originalDate, false, err);
    if (!db) { if (err && err->isEmpty()) *err = QStringLiteral("Voucher file for that year was not found."); return false; }
    {
        Stmt chk(*db, "SELECT 1 FROM vouchers WHERE id=?1");
        chk.bind(1, v.id);
        if (!chk.step()) { if (err) *err = QStringLiteral("This voucher no longer exists."); return false; }
    }
    return m_s.transact(*db, core::vouchersFileName(core::fyLabel(originalDate)), [&](QString* e) {
        Stmt head(*db, "UPDATE vouchers SET date=?2, narration=?3 WHERE id=?1");
        head.bind(1, v.id).bind(2, v.date.toString(Qt::ISODate)).bind(3, v.narration);
        if (!head.run()) { if (e) *e = head.error(); return false; }
        Stmt del(*db, "DELETE FROM entries WHERE voucher_id=?1");
        del.bind(1, v.id);
        if (!del.run()) { if (e) *e = del.error(); return false; }
        return insertEntries(*db, v, e);
    }, err);
}

bool SqliteVoucherRepository::remove(const QString& id, const QDate& date, QString* err) {
    Db* db = m_s.voucherDb(date, false, err);
    if (!db) { if (err && err->isEmpty()) *err = QStringLiteral("Voucher file for that year was not found."); return false; }
    return m_s.transact(*db, core::vouchersFileName(core::fyLabel(date)), [&](QString* e) {
        Stmt a(*db, "DELETE FROM entries WHERE voucher_id=?1");
        a.bind(1, id);
        if (!a.run()) { if (e) *e = a.error(); return false; }
        Stmt b(*db, "DELETE FROM vouchers WHERE id=?1");
        b.bind(1, id);
        if (!b.run()) { if (e) *e = b.error(); return false; }
        return true;
    }, err);
}

bool SqliteVoucherRepository::isLedgerUsed(const QString& ledgerId) {
    for (const QString& fy : m_s.financialYears()) {
        Db* db = m_s.voucherDb(QDate(fy.left(4).toInt(), 4, 1), false, nullptr);
        if (!db) continue;
        Stmt st(*db, "SELECT 1 FROM entries WHERE ledger_id=?1 LIMIT 1");
        st.bind(1, ledgerId);
        if (st.step()) return true;
    }
    return false;
}

QVector<core::Voucher> SqliteVoucherRepository::findByDateRange(const QDate& from, const QDate& to) {
    QVector<core::Voucher> out;
    for (int fy = core::fyStartYear(from); fy <= core::fyStartYear(to); ++fy) {
        Db* db = m_s.voucherDb(QDate(fy, 4, 1), false, nullptr);
        if (!db) continue;
        Stmt st(*db, "SELECT id,type,number,date,narration FROM vouchers WHERE date>=?1 AND date<=?2 ORDER BY date,rowid");
        st.bind(1, from.toString(Qt::ISODate)).bind(2, to.toString(Qt::ISODate));
        while (st.step()) {
            core::Voucher v;
            v.id = st.text(0); v.type = st.text(1); v.number = st.int64(2);
            v.date = QDate::fromString(st.text(3), Qt::ISODate); v.narration = st.text(4);
            Stmt en(*db, "SELECT ledger_id,amount_paise,is_debit FROM entries WHERE voucher_id=?1 ORDER BY line_no");
            en.bind(1, v.id);
            while (en.step()) v.entries.push_back({en.text(0), en.int64(1), en.int64(2) != 0});
            out.push_back(v);
        }
    }
    return out;
}

} // namespace storage
