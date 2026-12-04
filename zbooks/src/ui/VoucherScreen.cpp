#include "ui/VoucherScreen.h"
#include <QComboBox>
#include <QCompleter>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QStringListModel>
#include <QTimer>
#include <QVBoxLayout>
#include "core/FinancialYear.h"
#include "core/Money.h"
#include "core/Tax.h"
#include "core/VoucherRules.h"
#include "storage/CompanySession.h"
#include "ui/CreateLedgerScreen.h"

namespace {
const char* kRole = "zRole";
const char* kRowIdx = "zRow";
enum Role { RSide = 0, RLedger = 1, RAmount = 2, RDate = 10, RNarration = 11, RSupply = 12 };
}

VoucherScreen::VoucherScreen(storage::CompanySession* session, const QString& type, QWidget* parent)
    : Screen(parent), m_session(session), m_type(type) {
    m_curDate = m_session->lastVoucherDate.isValid() ? m_session->lastVoucherDate : QDate::currentDate();
    buildUi();
    loadLedgers();
    clearForm();
}

VoucherScreen::VoucherScreen(storage::CompanySession* session, const core::Voucher& v, QWidget* parent)
    : Screen(parent), m_session(session), m_type(v.type) {
    m_editing = true;
    m_editId = v.id;
    m_origDate = v.date;
    m_number = v.number;
    m_curDate = v.date;
    buildUi();
    loadLedgers();
    clearForm();
    populate(v);
}

void VoucherScreen::buildUi() {
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 20, 0, 0);
    auto* box = new QFrame;
    box->setObjectName("formBox");
    box->setFixedWidth(780);
    auto* v = new QVBoxLayout(box);
    v->setContentsMargins(0, 0, 0, 12);
    v->setSpacing(0);

    m_header = new QLabel;
    m_header->setObjectName("gatewayHeader");
    m_header->setAlignment(Qt::AlignCenter);
    v->addWidget(m_header);

    auto* top = new QHBoxLayout;
    top->setContentsMargins(20, 12, 20, 4);
    m_date = new QLineEdit;
    m_date->setFixedWidth(130);
    m_weekday = new QLabel;
    top->addWidget(new QLabel(tr("Date")));
    top->addWidget(m_date);
    top->addWidget(m_weekday);
    top->addStretch(1);
    m_supplyLabel = new QLabel(tr("Supply"));
    m_supply = new QComboBox;
    m_supply->addItems({tr("Within state (CGST + SGST)"), tr("Other state (IGST)")});
    top->addWidget(m_supplyLabel);
    top->addWidget(m_supply);
    v->addLayout(top);

    m_gridHost = new QWidget;
    m_grid = new QGridLayout(m_gridHost);
    m_grid->setContentsMargins(20, 4, 20, 4);
    m_grid->setSpacing(6);
    m_grid->setColumnStretch(1, 1);
    m_grid->setColumnMinimumWidth(0, 80);
    m_grid->setColumnMinimumWidth(2, 170);
    m_grid->addWidget(new QLabel(tr("Dr / Cr")), 0, 0);
    m_grid->addWidget(new QLabel(tr("Particulars")), 0, 1);
    auto* amtHead = new QLabel(tr("Amount"));
    amtHead->setAlignment(Qt::AlignRight);
    m_grid->addWidget(amtHead, 0, 2);
    v->addWidget(m_gridHost);

    m_totals = new QLabel;
    m_totals->setObjectName("voucherTotals");
    m_totals->setAlignment(Qt::AlignRight);
    m_totals->setContentsMargins(20, 4, 20, 4);
    v->addWidget(m_totals);

    auto* nl = new QFormLayout;
    nl->setContentsMargins(20, 4, 20, 4);
    m_narration = new QLineEdit;
    nl->addRow(tr("Narration"), m_narration);
    v->addLayout(nl);

    m_status = new QLabel;
    m_status->setContentsMargins(20, 2, 20, 0);
    v->addWidget(m_status);

    outer->addWidget(box, 0, Qt::AlignHCenter | Qt::AlignTop);
    outer->addStretch(1);

    m_date->setProperty(kRole, RDate);
    m_narration->setProperty(kRole, RNarration);
    m_supply->setProperty(kRole, RSupply);
    m_supply->installEventFilter(this);
    connect(m_supply, &QComboBox::currentIndexChanged, this, [this] { refreshTotals(); });
    m_date->installEventFilter(this);
    m_narration->installEventFilter(this);
}

// ---------------------------------------------------------------- chrome
QList<ButtonSpec> VoucherScreen::buttons() {
    if (m_editing) {
        return {
            ButtonSpec{"Alt+C", tr("Create Ledger"), QKeySequence("Alt+C"), [this] { emit openScreen(new CreateLedgerScreen(m_session)); }},
            ButtonSpec{"Ctrl+A", tr("Accept"), QKeySequence("Ctrl+A"), [this] { accept(); }},
            ButtonSpec{"Alt+D", tr("Delete"), QKeySequence("Alt+D"), [this] { deleteVoucher(); }},
            ButtonSpec{"Esc", tr("Quit"), QKeySequence(), [this] { emit closeRequested(); }},
        };
    }
    auto typeButton = [this](const char* key, const QString& label, const char* type) {
        return ButtonSpec{QString::fromLatin1(key), label, QKeySequence(QString::fromLatin1(key)),
                          [this, type] { setType(QString::fromLatin1(type)); }};
    };
    return {
        typeButton("F4", tr("Contra"),  "Contra"),
        typeButton("F5", tr("Payment"), "Payment"),
        typeButton("F6", tr("Receipt"), "Receipt"),
        typeButton("F7", tr("Journal"), "Journal"),
        typeButton("F8", tr("Sales"),   "Sales"),
        typeButton("F9", tr("Purchase"), "Purchase"),
        ButtonSpec{"Alt+C", tr("Create Ledger"), QKeySequence("Alt+C"),
                   [this] { emit openScreen(new CreateLedgerScreen(m_session)); }},
        ButtonSpec{"Ctrl+A", tr("Accept"), QKeySequence("Ctrl+A"), [this] { accept(); }},
        ButtonSpec{"Esc", tr("Quit"), QKeySequence(), [this] { emit closeRequested(); }},
    };
}

void VoucherScreen::onShown() {
    loadLedgers();                                   // picks up a ledger created with Alt+C
    for (Row& r : m_rows) updateCompleter(r);
    if (m_lastFocus) m_lastFocus->setFocus();
    else { m_date->setFocus(); m_date->selectAll(); }
}

bool VoucherScreen::confirmClose() {
    if (m_closing || !dirty()) return true;
    return QMessageBox::question(this, tr("Voucher"), tr("Discard this voucher?"),
                                 QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes;
}

// ---------------------------------------------------------------- state
void VoucherScreen::loadLedgers() { m_ledgers = m_session->ledgers().list(); }

const core::Ledger* VoucherScreen::ledgerByName(const QString& name) const {
    for (const core::Ledger& l : m_ledgers)
        if (l.name.compare(name.trimmed(), Qt::CaseInsensitive) == 0) return &l;
    return nullptr;
}

bool VoucherScreen::firstRowIsDebit() const { return m_type == "Receipt" || m_type == "Journal" || m_type == "Sales"; }

bool VoucherScreen::interState() const { return m_supply->currentIndex() == 1; }

void VoucherScreen::updateSupplyVisibility() {
    const bool sp = isSalesPurchase();
    m_supplyLabel->setVisible(sp);
    m_supply->setVisible(sp);
}

QString VoucherScreen::signature() const {
    QString s = m_date->text().trimmed() + "|" + m_narration->text().trimmed();
    for (const Row& r : m_rows)
        s += "|" + QString::number(r.side->currentIndex()) + ":" + r.ledger->text().trimmed() + ":" + r.amount->text().trimmed();
    return s;
}

bool VoucherScreen::dirty() const {
    if (m_editing) return signature() != m_initialSig;
    if (!m_narration->text().trimmed().isEmpty()) return true;
    for (const Row& r : m_rows)
        if (!r.ledger->text().trimmed().isEmpty() || !r.amount->text().trimmed().isEmpty()) return true;
    return false;
}

void VoucherScreen::setType(const QString& type) {
    if (m_editing || type == m_type) return;
    if (dirty() && QMessageBox::question(this, tr("Voucher"), tr("Changing the voucher type clears the lines entered. Continue?"),
                                         QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return;
    m_type = type;
    clearForm();
    emit chromeChanged();                            // top bar title + button bar
    m_lastFocus = nullptr;
    m_date->setFocus();
    m_date->selectAll();
}

void VoucherScreen::clearForm() {
    for (Row& r : m_rows) { delete r.side; delete r.ledger; delete r.amount; }   // completer/model are children
    m_rows.clear();
    m_narration->clear();
    m_status->clear();
    m_supply->setCurrentIndex(0);
    updateSupplyVisibility();
    addRow(firstRowIsDebit(), 0);
    m_date->setText(m_curDate.toString("dd-MM-yyyy"));
    updateHeader();
    refreshTotals();
}

int VoucherScreen::addRow(bool isDebit, core::Paise amount) {
    const int i = m_rows.size();
    Row r;
    r.side = new QComboBox;
    r.side->addItems({tr("Dr"), tr("Cr")});
    r.side->setCurrentIndex(isDebit ? 0 : 1);
    r.ledger = new QLineEdit;
    r.amount = new QLineEdit;
    r.amount->setAlignment(Qt::AlignRight);
    if (amount > 0) r.amount->setText(core::formatRupees(amount));

    r.model = new QStringListModel(r.ledger);
    auto* comp = new QCompleter(r.model, r.ledger);
    comp->setCaseSensitivity(Qt::CaseInsensitive);
    comp->setFilterMode(Qt::MatchContains);
    r.ledger->setCompleter(comp);

    const struct { QWidget* w; int role; } parts[] = {{r.side, RSide}, {r.ledger, RLedger}, {r.amount, RAmount}};
    for (const auto& p : parts) {
        p.w->setProperty(kRole, p.role);
        p.w->setProperty(kRowIdx, i);
        p.w->installEventFilter(this);
    }
    m_grid->addWidget(r.side, i + 1, 0);
    m_grid->addWidget(r.ledger, i + 1, 1);
    m_grid->addWidget(r.amount, i + 1, 2);

    connect(r.amount, &QLineEdit::textChanged, this, [this] { refreshTotals(); });
    connect(r.side, &QComboBox::currentIndexChanged, this, [this, i] {
        if (i < m_rows.size()) { updateCompleter(m_rows[i]); refreshTotals(); }
    });
    m_rows.push_back(r);
    updateCompleter(m_rows.last());
    if (i == 0 && m_type != "Journal" && !m_editing) m_rows[0].side->setEnabled(false);   // Payment=Cr, Receipt=Dr, Contra=Cr
    if (isSalesPurchase()) {                         // party first (side fixed), then items on the opposite side
        m_rows[i].side->setEnabled(false);
        if (i == 0) { m_rows[0].amount->setReadOnly(true); m_rows[0].amount->setPlaceholderText(tr("auto")); }
    }
    refreshTotals();                                 // a pre-filled amount counts immediately
    return i;
}

void VoucherScreen::updateCompleter(Row& r) {
    QStringList names;
    const bool isDr = r.side->currentIndex() == 0;
    for (const core::Ledger& l : m_ledgers)
        if (core::ledgerAllowed(m_type, isDr, l.groupId) && !(isSalesPurchase() && !l.taxKind.isEmpty())) names << l.name;
    r.model->setStringList(names);
}

void VoucherScreen::updateHeader() {
    const qint64 no = m_editing ? m_number : m_session->vouchers().nextNumber(m_type, m_curDate);
    m_header->setText(m_editing ? tr("%1 Voucher (Alteration)     No. %2").arg(m_type).arg(no)
                                : tr("%1 Voucher     No. %2").arg(m_type).arg(no));
    m_weekday->setText(tr("%1   (Financial year %2)").arg(QLocale::c().dayName(m_curDate.dayOfWeek()), core::fyLabel(m_curDate)));
}

void VoucherScreen::refreshTotals() {
    if (isSalesPurchase()) {
        const Invoice inv = computeInvoice(false);
        if (!m_rows.isEmpty()) {                     // the party line shows the invoice total
            m_rows[0].amount->blockSignals(true);
            m_rows[0].amount->setText(inv.total > 0 ? core::formatRupees(inv.total) : QString());
            m_rows[0].amount->blockSignals(false);
        }
        QString t = tr("Taxable  %1").arg(core::formatRupees(inv.taxable));
        if (inv.cgst) t += tr("      CGST  %1").arg(core::formatRupees(inv.cgst));
        if (inv.sgst) t += tr("      SGST  %1").arg(core::formatRupees(inv.sgst));
        if (inv.igst) t += tr("      IGST  %1").arg(core::formatRupees(inv.igst));
        t += tr("      Invoice total  %1").arg(core::formatRupees(inv.total));
        m_totals->setText(t);
        return;
    }
    core::Paise dr = 0, cr = 0;
    for (const Row& r : m_rows) {
        core::Paise p = 0;
        if (core::parseRupees(r.amount->text(), &p)) (r.side->currentIndex() == 0 ? dr : cr) += p;
    }
    QString t = tr("Dr  %1        Cr  %2").arg(core::formatRupees(dr), core::formatRupees(cr));
    if (dr != cr) t += tr("        Difference  %1").arg(core::formatRupees(qAbs(dr - cr)));
    m_totals->setText(t);
}

void VoucherScreen::showError(const QString& msg) { m_status->setStyleSheet("color:#b00020;"); m_status->setText(msg); }
void VoucherScreen::showOk(const QString& msg)    { m_status->setStyleSheet("color:#1b6e3a;"); m_status->setText(msg); }

// ---------------------------------------------------------------- key flow
void VoucherScreen::focusRowStart(int i) {
    Row& r = m_rows[i];
    if (m_type == "Journal") r.side->setFocus(); else r.ledger->setFocus();
}

bool VoucherScreen::eventFilter(QObject* w, QEvent* e) {
    if (e->type() == QEvent::FocusIn) {
        if (auto* wid = qobject_cast<QWidget*>(w)) m_lastFocus = wid;
        // Tally-style: entering a field selects its content, so typing replaces a pre-filled amount/date.
        if (auto* le = qobject_cast<QLineEdit*>(w)) QTimer::singleShot(0, le, &QLineEdit::selectAll);
    } else if (e->type() == QEvent::ShortcutOverride) {      // let Ctrl+A reach "Accept" from text boxes
        auto* k = static_cast<QKeyEvent*>(e);
        if (k->key() == Qt::Key_A && (k->modifiers() & Qt::ControlModifier)) { e->ignore(); return true; }
    } else if (e->type() == QEvent::KeyPress) {
        auto* k = static_cast<QKeyEvent*>(e);
        if (k->key() == Qt::Key_Return || k->key() == Qt::Key_Enter) {
            handleEnter(qobject_cast<QWidget*>(w));
            return true;
        }
    }
    return Screen::eventFilter(w, e);
}

bool VoucherScreen::commitDate() {
    QDate d;
    if (!core::parseVoucherDate(m_date->text(), m_curDate, &d)) {
        showError(tr("Enter a valid date, e.g. 15-04-2026, or just 15 for the 15th of this month."));
        return false;
    }
    m_curDate = d;
    m_date->setText(d.toString("dd-MM-yyyy"));
    updateHeader();
    m_status->clear();
    return true;
}

bool VoucherScreen::resolveLedger(int i) {
    Row& r = m_rows[i];
    const QString text = r.ledger->text().trimmed();
    if (text.isEmpty()) { showError(tr("Select a ledger.")); return false; }
    const bool isDr = r.side->currentIndex() == 0;

    const core::Ledger* found = ledgerByName(text);
    if (!found) {                                    // accept a unique partial match
        const core::Ledger* only = nullptr;
        int n = 0;
        for (const core::Ledger& l : m_ledgers)
            if (core::ledgerAllowed(m_type, isDr, l.groupId) && l.name.contains(text, Qt::CaseInsensitive)) { only = &l; ++n; }
        if (n == 1) found = only;
    }
    if (!found) { showError(tr("No ledger \"%1\" here. Press Alt+C to create one.").arg(text)); return false; }
    if (!core::ledgerAllowed(m_type, isDr, found->groupId)) {
        showError(tr("\"%1\" cannot be used on the %2 side of a %3 voucher.").arg(found->name, isDr ? "Dr" : "Cr", m_type));
        return false;
    }
    if (isSalesPurchase() && !found->taxKind.isEmpty()) {
        showError(tr("GST ledgers are added automatically from the rate on the Sales/Purchase ledger."));
        return false;
    }
    r.ledger->setText(found->name);
    m_status->clear();
    return true;
}

void VoucherScreen::handleEnter(QWidget* w) {
    if (!w) return;
    const int role = w->property(kRole).toInt();
    const int i = w->property(kRowIdx).isValid() ? w->property(kRowIdx).toInt() : -1;
    switch (role) {
    case RDate:
        if (commitDate()) { if (isSalesPurchase()) m_supply->setFocus(); else focusRowStart(0); }
        break;
    case RSupply:
        focusRowStart(0);
        break;
    case RSide:
        m_rows[i].ledger->setFocus();
        break;
    case RLedger:
        if (isSalesPurchase()) {
            if (i >= 2 && i == m_rows.size() - 1 && m_rows[i].ledger->text().trimmed().isEmpty()) {
                removeLastRow();                      // blank ledger on the last line = no more items
                m_narration->setFocus();
                break;
            }
            if (!resolveLedger(i)) break;
            if (i == 0) {                             // party chosen: go straight to the first item
                if (m_rows.size() == 1) addRow(!firstRowIsDebit(), 0);
                m_rows[1].ledger->setFocus();
            } else {
                m_rows[i].amount->setFocus();
            }
            break;
        }
        if (resolveLedger(i)) m_rows[i].amount->setFocus();
        break;
    case RAmount:
        onAmountEntered(i);
        break;
    case RNarration:
        accept();
        break;
    }
}

void VoucherScreen::onAmountEntered(int i) {
    Row& r = m_rows[i];
    if (isSalesPurchase()) {
        core::Paise a = 0;
        if (i == 0) return;                           // invoice total is automatic
        if (!core::parseRupees(r.amount->text(), &a) || a == 0) {
            showError(tr("Enter the taxable amount as a number greater than zero, e.g. 10,000.00"));
            return;
        }
        r.amount->setText(core::formatRupees(a));
        m_status->clear();
        const int next = (i + 1 < m_rows.size()) ? i + 1 : addRow(!firstRowIsDebit(), 0);
        m_rows[next].ledger->setFocus();
        return;
    }
    core::Paise p = 0;
    const bool blank = r.amount->text().trimmed().isEmpty();
    if (!blank && (!core::parseRupees(r.amount->text(), &p) || p == 0)) {
        showError(tr("Enter the amount as a number greater than zero, e.g. 1,25,000.50"));
        return;
    }

    if (!blank) r.amount->setText(core::formatRupees(p));          // show as 25,000.00

    core::Paise dr = 0, cr = 0;
    int filled = 0;
    for (const Row& x : m_rows) {
        core::Paise a = 0;
        if (core::parseRupees(x.amount->text(), &a) && a > 0) { (x.side->currentIndex() == 0 ? dr : cr) += a; ++filled; }
    }
    if (blank && !(filled >= 2 && dr == cr)) { showError(tr("Enter an amount.")); return; }

    m_status->clear();
    if (dr == cr && filled >= 2) { m_narration->setFocus(); return; }     // balanced: on to narration

    if (i + 1 < m_rows.size()) { focusRowStart(i + 1); return; }
    const bool needCr = dr > cr;                                          // next line takes the short side
    const int n = addRow(!needCr, qAbs(dr - cr));
    focusRowStart(n);
}

// ---------------------------------------------------------------- save
void VoucherScreen::accept() {
    if (!commitDate()) { m_date->setFocus(); return; }

    core::Voucher v;
    v.type = m_type;
    v.date = m_curDate;
    v.narration = m_narration->text().trimmed();
    if (isSalesPurchase()) {
        for (int i = 0; i < m_rows.size(); ++i) {
            const Row& r = m_rows[i];
            if (i > 0 && r.ledger->text().trimmed().isEmpty() && r.amount->text().trimmed().isEmpty()) continue;
            if (!resolveLedger(i)) { r.ledger->setFocus(); return; }
        }
        const Invoice inv = computeInvoice(true);
        if (!inv.error.isEmpty()) { showError(inv.error); return; }
        v.entries = inv.entries;
    }
    for (int i = 0; !isSalesPurchase() && i < m_rows.size(); ++i) {
        const Row& r = m_rows[i];
        if (r.ledger->text().trimmed().isEmpty() && r.amount->text().trimmed().isEmpty()) continue;   // unused line
        if (!resolveLedger(i)) { r.ledger->setFocus(); return; }
        core::Paise p = 0;
        if (!core::parseRupees(r.amount->text(), &p) || p == 0) {
            showError(tr("Enter a valid amount on every line."));
            r.amount->setFocus();
            return;
        }
        v.entries.push_back({ledgerByName(r.ledger->text())->id, p, r.side->currentIndex() == 0});
    }

    QHash<QString, core::Ledger> byId;
    for (const core::Ledger& l : m_ledgers) byId.insert(l.id, l);
    const QString problem = core::validateVoucher(v, byId);
    if (!problem.isEmpty()) { showError(problem); return; }

    if (m_editing) {
        v.id = m_editId;
        v.number = m_number;
        QString uerr;
        if (!m_session->vouchers().update(v, m_origDate, &uerr)) { QMessageBox::warning(this, tr("Voucher"), uerr); return; }
        m_session->lastVoucherDate = v.date;
        m_closing = true;
        emit closeRequested();
        return;
    }

    if (!m_session->hasFinancialYear(v.date) &&
        QMessageBox::question(this, tr("New financial year"),
                              tr("There are no vouchers yet for financial year %1.\nStart books for %1 now?").arg(core::fyLabel(v.date)),
                              QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes) != QMessageBox::Yes) {
        m_date->setFocus();
        return;
    }

    QString err;
    if (!m_session->vouchers().save(v, &err)) { QMessageBox::warning(this, tr("Voucher"), err); return; }

    m_session->lastVoucherDate = v.date;
    clearForm();                                     // fresh voucher, same type and date
    showOk(tr("%1 voucher no. %2 saved.").arg(v.type).arg(v.number));
    m_lastFocus = nullptr;
    m_date->setFocus();
    m_date->selectAll();
}

// ---------------------------------------------------------------- alteration
void VoucherScreen::populate(const core::Voucher& v) {
    for (Row& r : m_rows) { delete r.side; delete r.ledger; delete r.amount; }
    m_rows.clear();
    if (isSalesPurchase()) {
        updateSupplyVisibility();
        const bool partyDr = firstRowIsDebit();
        bool partyDone = false;
        for (const core::VoucherEntry& e : v.entries) {
            const core::Ledger* led = nullptr;
            for (const core::Ledger& l : m_ledgers) if (l.id == e.ledgerId) led = &l;
            if (!led) continue;
            if (led->taxKind == "IGST") m_supply->setCurrentIndex(1);
            if (!led->taxKind.isEmpty()) continue;                    // GST lines are rebuilt on save
            if (e.isDebit == partyDr && !partyDone) {                 // the party line
                if (m_rows.isEmpty()) addRow(partyDr, 0);
                m_rows[0].ledger->setText(led->name);
                partyDone = true;
            } else if (e.isDebit != partyDr) {
                if (m_rows.isEmpty()) addRow(partyDr, 0);
                const int i = addRow(!partyDr, e.amount);
                m_rows[i].ledger->setText(led->name);
            }
        }
    } else
    for (const core::VoucherEntry& e : v.entries) {
        const int i = addRow(e.isDebit, e.amount);
        for (const core::Ledger& l : m_ledgers)
            if (l.id == e.ledgerId) m_rows[i].ledger->setText(l.name);
    }
    m_narration->setText(v.narration);
    m_date->setText(v.date.toString("dd-MM-yyyy"));
    updateHeader();
    refreshTotals();
    m_initialSig = signature();
}

void VoucherScreen::deleteVoucher() {
    if (!m_editing) return;
    if (QMessageBox::question(this, tr("Delete voucher"), tr("Delete this voucher permanently?"),
                              QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;
    QString err;
    if (!m_session->vouchers().remove(m_editId, m_origDate, &err)) { QMessageBox::warning(this, tr("Delete voucher"), err); return; }
    m_closing = true;
    emit closeRequested();
}

// ---------------------------------------------------------------- Sales / Purchase invoice
void VoucherScreen::removeLastRow() {
    if (m_rows.size() <= 1) return;
    Row r = m_rows.takeLast();
    delete r.side; delete r.ledger; delete r.amount;
}

// Builds the lines that will be saved: party (invoice total) + each item + GST lines worked out from the
// rate on each Sales/Purchase ledger. Within-state supplies split into CGST + SGST, other-state into IGST.
VoucherScreen::Invoice VoucherScreen::computeInvoice(bool strict) const {
    Invoice inv;
    if (m_rows.isEmpty()) return inv;
    const bool partyDr = firstRowIsDebit();
    const QString dir = (m_type == "Sales") ? "Output" : "Input";

    const core::Ledger* party = ledgerByName(m_rows[0].ledger->text());
    QVector<core::VoucherEntry> items;
    for (int i = 1; i < m_rows.size(); ++i) {
        const QString name = m_rows[i].ledger->text().trimmed();
        core::Paise a = 0;
        const bool amountOk = core::parseRupees(m_rows[i].amount->text(), &a) && a > 0;
        const core::Ledger* l = name.isEmpty() ? nullptr : ledgerByName(name);
        if (!l || !amountOk) {
            if (strict && (!name.isEmpty() || !m_rows[i].amount->text().trimmed().isEmpty()))
                inv.error = tr("Complete line %1: choose a ledger and enter the amount.").arg(i);
            continue;
        }
        items.push_back({l->id, a, !partyDr});
        inv.total += a;
        if ((l->groupId == "grp.sales" || l->groupId == "grp.purchase") && l->gstRateBp > 0) {
            const core::GstAmounts g = core::gstOn(a, l->gstRateBp, interState());
            inv.taxable += a;
            inv.cgst += g.cgst; inv.sgst += g.sgst; inv.igst += g.igst;
        }
    }
    if (!inv.error.isEmpty()) return inv;

    auto taxLine = [&](const char* kind, core::Paise amount) {
        if (amount <= 0) return;
        for (const core::Ledger& l : m_ledgers)
            if (l.taxKind == kind && l.taxDir == dir) {
                items.push_back({l.id, amount, !partyDr});
                inv.total += amount;
                return;
            }
        inv.error = tr("No \"%1 %2\" ledger found. Create one under Duties & Taxes (Tax type %2, %1).").arg(dir, kind);
    };
    taxLine("CGST", inv.cgst);
    taxLine("SGST", inv.sgst);
    taxLine("IGST", inv.igst);
    if (!inv.error.isEmpty()) return inv;

    if (strict && !party) { inv.error = tr("Select the party ledger on the first line."); return inv; }
    if (strict && items.isEmpty()) { inv.error = tr("Add at least one item line."); return inv; }
    if (party && inv.total > 0) inv.entries.push_back({party->id, inv.total, partyDr});
    inv.entries += items;
    return inv;
}
