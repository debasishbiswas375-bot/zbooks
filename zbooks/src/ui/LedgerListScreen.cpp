#include "ui/LedgerListScreen.h"
#include <QFrame>
#include <QLabel>
#include <QListWidget>
#include <QVBoxLayout>
#include "storage/CompanySession.h"
#include "ui/CreateLedgerScreen.h"

LedgerListScreen::LedgerListScreen(storage::CompanySession* session, QWidget* parent) : Screen(parent), m_session(session) {
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 30, 0, 0);
    auto* box = new QFrame;
    box->setObjectName("gatewayBox");
    box->setFixedWidth(520);
    auto* v = new QVBoxLayout(box);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);
    auto* header = new QLabel(tr("List of Ledgers"));
    header->setObjectName("gatewayHeader");
    header->setAlignment(Qt::AlignCenter);
    v->addWidget(header);
    m_list = new QListWidget;
    m_list->setFrameShape(QFrame::NoFrame);
    m_list->setMinimumHeight(420);
    v->addWidget(m_list);
    outer->addWidget(box, 0, Qt::AlignHCenter | Qt::AlignTop);
    outer->addStretch(1);

    connect(m_list, &QListWidget::itemActivated, this, [this](QListWidgetItem*) {
        const int i = m_list->currentRow();
        if (i >= 0 && i < m_ledgers.size()) emit openScreen(new CreateLedgerScreen(m_session, &m_ledgers[i]));
    });
}

QList<ButtonSpec> LedgerListScreen::buttons() {
    return {ButtonSpec{"Esc", tr("Quit"), QKeySequence(), [this] { emit closeRequested(); }}};
}

void LedgerListScreen::onShown() {
    const int keep = m_list->currentRow();
    m_ledgers = m_session->ledgers().list();
    m_list->clear();
    for (const core::Ledger& l : m_ledgers) {
        core::Group g;
        m_session->groups().find(l.groupId, &g);
        m_list->addItem(QString("%1      (%2)").arg(l.name, g.name));
    }
    if (m_list->count() > 0) m_list->setCurrentRow(qBound(0, keep, m_list->count() - 1));
    m_list->setFocus();
}
