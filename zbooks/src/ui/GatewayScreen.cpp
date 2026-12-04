#include "ui/GatewayScreen.h"
#include <QFrame>
#include <QLabel>
#include <QListWidget>
#include <QVBoxLayout>

namespace {
struct Item { const char* id; const char* text; };   // id == nullptr -> section header / spacer
const Item kItems[] = {
    {nullptr, "Company"},
    {"company.create", "Create Company"},
    {"company.select", "Select Company"},
    {"company.backup", "Backup Company"},
    {nullptr, "Masters"},
    {"master.create",  "Create"},
    {"master.alter",   "Alter"},
    {"master.chart",   "Chart of Accounts"},
    {nullptr, "Transactions"},
    {"txn.vouchers",   "Vouchers"},
    {"txn.daybook",    "Day Book"},
    {nullptr, "Reports"},
    {"rep.bs",         "Balance Sheet"},
    {"rep.pl",         "Profit & Loss"},
    {"rep.tb",         "Trial Balance"},
    {"rep.gst",        "GST Summary"},
    {"rep.tds",        "TDS Summary"},
    {nullptr, ""},
    {"quit",           "Quit"},
};
}

GatewayScreen::GatewayScreen(QWidget* parent) : Screen(parent) {
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 30, 0, 0);

    auto* box = new QFrame;
    box->setObjectName("gatewayBox");
    box->setFixedWidth(400);
    auto* v = new QVBoxLayout(box);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);

    auto* header = new QLabel(tr("Gateway of ZBooks"));
    header->setObjectName("gatewayHeader");
    header->setAlignment(Qt::AlignCenter);
    v->addWidget(header);

    m_list = new QListWidget;
    m_list->setFrameShape(QFrame::NoFrame);
    m_list->setFocusPolicy(Qt::StrongFocus);
    for (const Item& it : kItems) {
        auto* li = new QListWidgetItem(QString::fromUtf8(it.text));
        if (it.id) li->setData(Qt::UserRole, QString::fromLatin1(it.id));
        else       li->setFlags(Qt::NoItemFlags);        // headers can't be selected
        m_list->addItem(li);
    }
    m_list->setFixedHeight(m_list->sizeHintForRow(0) * m_list->count() + 6);
    m_list->setCurrentRow(1);                            // first real item
    v->addWidget(m_list);

    outer->addWidget(box, 0, Qt::AlignHCenter | Qt::AlignTop);
    outer->addStretch(1);

    connect(m_list, &QListWidget::itemActivated, this, [this](QListWidgetItem* it) {
        const QString id = it->data(Qt::UserRole).toString();
        if (!id.isEmpty()) emit activated(id);
    });
}

QList<ButtonSpec> GatewayScreen::buttons() {
    auto voucher = [this](const char* key, const QString& name, const char* id) {
        return ButtonSpec{QString::fromLatin1(key), name, QKeySequence(QString::fromLatin1(key)),
                          [this, id] { emit activated(QString::fromLatin1(id)); }};
    };
    return {
        voucher("F4", tr("Contra"),   "voucher.contra"),
        voucher("F5", tr("Payment"),  "voucher.payment"),
        voucher("F6", tr("Receipt"),  "voucher.receipt"),
        voucher("F7", tr("Journal"),  "voucher.journal"),
        voucher("F8", tr("Sales"),    "voucher.sales"),
        voucher("F9", tr("Purchase"), "voucher.purchase"),
    };
}

void GatewayScreen::onShown() { m_list->setFocus(); }
