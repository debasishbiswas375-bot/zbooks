#pragma once
#include "core/Repository.h"
#include "storage/CompanySession.h"

namespace storage {

class SqliteGroupRepository : public core::IGroupRepository {
public:
    explicit SqliteGroupRepository(CompanySession& s) : m_s(s) {}
    QVector<core::Group> list() override;
    bool find(const QString& id, core::Group* out) override;
private:
    CompanySession& m_s;
};

class SqliteLedgerRepository : public core::ILedgerRepository {
public:
    explicit SqliteLedgerRepository(CompanySession& s) : m_s(s) {}
    QVector<core::Ledger> list() override;
    bool find(const QString& id, core::Ledger* out) override;
    bool save(const core::Ledger& ledger, QString* err) override;
    bool remove(const QString& id, QString* err) override;
private:
    CompanySession& m_s;
};

class SqliteVoucherRepository : public core::IVoucherRepository {
public:
    explicit SqliteVoucherRepository(CompanySession& s) : m_s(s) {}
    QVector<core::Voucher> findByDateRange(const QDate& from, const QDate& to) override;
    bool save(core::Voucher& voucher, QString* err) override;
    qint64 nextNumber(const QString& type, const QDate& date) override;
    bool update(const core::Voucher& voucher, const QDate& originalDate, QString* err) override;
    bool remove(const QString& id, const QDate& date, QString* err) override;
    bool isLedgerUsed(const QString& ledgerId) override;
private:
    CompanySession& m_s;
};

} // namespace storage
