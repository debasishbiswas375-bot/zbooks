#include "storage/VouchersSchema.h"

namespace storage::vouchers {

namespace {
struct Step { int version; const char* sql; };

// Same rule as masters: add new steps at the end, never edit an old one.
const Step kSteps[] = {
    {1, R"(
        CREATE TABLE vouchers(
            id        TEXT PRIMARY KEY,
            type      TEXT NOT NULL CHECK(type IN ('Contra','Payment','Receipt','Journal','Sales','Purchase')),
            number    INTEGER NOT NULL CHECK(number > 0),
            date      TEXT NOT NULL,
            narration TEXT NOT NULL DEFAULT '',
            UNIQUE(type, number)
        );
        CREATE TABLE entries(
            voucher_id   TEXT NOT NULL REFERENCES vouchers(id) ON DELETE CASCADE,
            line_no      INTEGER NOT NULL,
            ledger_id    TEXT NOT NULL,          -- points into masters.zdb (a different file, so no FK)
            amount_paise INTEGER NOT NULL CHECK(amount_paise > 0),
            is_debit     INTEGER NOT NULL,
            PRIMARY KEY(voucher_id, line_no)
        );
        CREATE INDEX idx_vouchers_date ON vouchers(date);
        CREATE INDEX idx_entries_ledger ON entries(ledger_id);
    )"},
};
}

bool migrate(Db& db, QString* err) {
    const int current = db.userVersion();
    for (const Step& s : kSteps) {
        if (s.version <= current) continue;
        if (!db.begin(err)) return false;
        if (!db.exec(QString::fromUtf8(s.sql), err) || !db.setUserVersion(s.version, err)) { db.rollback(); return false; }
        if (!db.commit(err)) { db.rollback(); return false; }
    }
    return true;
}

} // namespace storage::vouchers
