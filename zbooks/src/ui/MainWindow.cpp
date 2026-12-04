#include "ui/MainWindow.h"
#include <QDateTime>
#include <QDir>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHash>
#include <QInputDialog>
#include <QLabel>
#include <QMessageBox>
#include <QShortcut>
#include <QStackedWidget>
#include <QVBoxLayout>
#include "storage/CompanyFolder.h"
#include "ui/ButtonBar.h"
#include "ui/ChartOfAccountsScreen.h"
#include "ui/CreateLedgerScreen.h"
#include "ui/GatewayScreen.h"
#include "ui/LedgerListScreen.h"
#include "ui/ReportScreens.h"
#include "ui/PlaceholderScreen.h"
#include "ui/VoucherScreen.h"

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle("ZBooks");
    setMinimumSize(900, 650);

    auto* root = new QWidget;
    root->setObjectName("root");
    setCentralWidget(root);
    auto* col = new QVBoxLayout(root);
    col->setContentsMargins(0, 0, 0, 0);
    col->setSpacing(0);

    // Top bar: app name | screen title | company name
    auto* top = new QWidget;
    top->setObjectName("topBar");
    top->setFixedHeight(34);
    auto* th = new QHBoxLayout(top);
    th->setContentsMargins(12, 0, 12, 0);
    m_title = new QLabel;
    m_title->setObjectName("screenTitle");
    m_company = new QLabel(tr("No company selected"));
    th->addWidget(new QLabel("ZBooks"));
    th->addStretch(1);
    th->addWidget(m_title);
    th->addStretch(1);
    th->addWidget(m_company);
    col->addWidget(top);

    // Middle: screen stack | right button bar
    auto* mid = new QHBoxLayout;
    mid->setSpacing(0);
    m_stack = new QStackedWidget;
    m_bar = new ButtonBar;
    mid->addWidget(m_stack, 1);
    mid->addWidget(m_bar);
    col->addLayout(mid, 1);

    auto* hint = new QLabel(tr("Esc: Back     Ctrl+Q: Quit     Up/Down + Enter: Select"));
    hint->setObjectName("statusHint");
    col->addWidget(hint);

    // Global keys
    auto* esc = new QShortcut(QKeySequence("Esc"), this);
    connect(esc, &QShortcut::activated, this, &MainWindow::pop);
    auto* quit = new QShortcut(QKeySequence("Ctrl+Q"), this);
    connect(quit, &QShortcut::activated, this, &MainWindow::confirmQuit);

    auto* gateway = new GatewayScreen;
    connect(gateway, &GatewayScreen::activated, this, &MainWindow::handleAction);
    push(gateway);
}

void MainWindow::push(Screen* s) {
    connect(s, &Screen::openScreen, this, &MainWindow::push);
    connect(s, &Screen::closeRequested, this, &MainWindow::pop);
    connect(s, &Screen::chromeChanged, this, &MainWindow::refreshChrome);
    m_stack->addWidget(s);
    m_screens.push_back(s);
    showCurrent();
}

void MainWindow::pop() {
    if (m_screens.size() <= 1) { confirmQuit(); return; }   // Esc on Gateway = quit prompt
    if (!m_screens.last()->confirmClose()) return;       // e.g. unsaved voucher
    Screen* s = m_screens.takeLast();
    m_stack->removeWidget(s);
    s->deleteLater();
    showCurrent();
}

void MainWindow::refreshChrome() {
    Screen* s = m_screens.last();
    m_title->setText(s->title());
    m_bar->setButtons(s->buttons());
}

void MainWindow::showCurrent() {
    Screen* s = m_screens.last();
    m_stack->setCurrentWidget(s);
    refreshChrome();
    s->onShown();
}

void MainWindow::handleAction(const QString& id) {
    if (id == "company.create") { createCompany(); return; }
    if (id == "company.select") { selectCompany(); return; }
    if (id == "quit")           { confirmQuit();   return; }

    if (id == "master.create") { if (requireCompany()) push(new CreateLedgerScreen(m_session.get())); return; }
    if (id == "company.backup") { backupCompany(); return; }
    if (id == "rep.gst") { if (requireCompany()) push(new GstSummaryScreen(m_session.get())); return; }
    if (id == "rep.tds") { if (requireCompany()) push(new TdsSummaryScreen(m_session.get())); return; }
    if (id == "master.alter")  { if (requireCompany()) push(new LedgerListScreen(m_session.get())); return; }
    if (id == "txn.daybook")   { if (requireCompany()) push(new DayBookScreen(m_session.get())); return; }
    if (id == "rep.tb")        { if (requireCompany()) push(new TrialBalanceScreen(m_session.get())); return; }
    if (id == "rep.pl")        { if (requireCompany()) push(new TwoSidedScreen(m_session.get(), false)); return; }
    if (id == "rep.bs")        { if (requireCompany()) push(new TwoSidedScreen(m_session.get(), true)); return; }
    if (id == "master.chart")  { if (requireCompany()) push(new ChartOfAccountsScreen(m_session.get())); return; }

    static const QHash<QString, QString> voucherTypes = {
        {"voucher.contra", "Contra"}, {"voucher.payment", "Payment"},
        {"voucher.receipt", "Receipt"}, {"voucher.journal", "Journal"}, {"voucher.sales", "Sales"},
        {"voucher.purchase", "Purchase"}, {"txn.vouchers", "Payment"}};
    if (voucherTypes.contains(id)) { if (requireCompany()) push(new VoucherScreen(m_session.get(), voucherTypes.value(id))); return; }

    static const QHash<QString, QString> titles = {
        {"master.create", "Masters - Create"},   {"master.alter", "Masters - Alter"},
        {"master.chart", "Chart of Accounts"},   {"txn.vouchers", "Vouchers"},
        {"txn.daybook", "Day Book"},             {"rep.bs", "Balance Sheet"},
        {"rep.pl", "Profit & Loss"},             {"rep.tb", "Trial Balance"},
        {"voucher.contra", "Voucher - Contra"},  {"voucher.payment", "Voucher - Payment"},
        {"voucher.receipt", "Voucher - Receipt"},{"voucher.journal", "Voucher - Journal"},
        {"voucher.sales", "Voucher - Sales"},    {"voucher.purchase", "Voucher - Purchase"},
    };
    push(new PlaceholderScreen(titles.value(id, id)));
}

bool MainWindow::requireCompany() {
    if (m_session) return true;
    QMessageBox::information(this, tr("No company"), tr("Please create or select a company first."));
    return false;
}

void MainWindow::createCompany() {
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("Create Company"), tr("Company name:"),
                                               QLineEdit::Normal, QString(), &ok).trimmed();
    if (!ok || name.isEmpty()) return;

    const QString parentDir = QFileDialog::getExistingDirectory(this, tr("Where should the company data folder be created?"));
    if (parentDir.isEmpty()) return;

    const QString pw1 = QInputDialog::getText(this, tr("Create Company"),
        tr("Choose a password (min 6 characters).\nThe data is encrypted with it. If you forget it, the data CANNOT be recovered."),
        QLineEdit::Password, QString(), &ok);
    if (!ok) return;
    const QString pw2 = QInputDialog::getText(this, tr("Create Company"), tr("Type the password again:"),
                                              QLineEdit::Password, QString(), &ok);
    if (!ok) return;
    if (pw1 != pw2) { QMessageBox::warning(this, tr("Create Company"), tr("The passwords do not match.")); return; }

    const QString dir = QDir(parentDir).filePath(storage::CompanyFolder::safeFolderName(name));
    QString err;
    auto session = storage::CompanySession::create(dir, name, pw1, &err);
    if (!session) { QMessageBox::warning(this, tr("Create Company"), err); return; }
    m_session = std::move(session);
    m_company->setText(m_session->manifest().companyName);
}

void MainWindow::selectCompany() {
    const QString dir = QFileDialog::getExistingDirectory(this, tr("Select company data folder"));
    if (dir.isEmpty()) return;

    bool ok = false;
    const QString pw = QInputDialog::getText(this, tr("Select Company"), tr("Company password:"),
                                             QLineEdit::Password, QString(), &ok);
    if (!ok) return;

    QString err;
    auto session = storage::CompanySession::open(dir, pw, &err);
    if (!session) { QMessageBox::warning(this, tr("Select Company"), err); return; }
    m_session = std::move(session);
    m_company->setText(m_session->manifest().companyName);
}

void MainWindow::backupCompany() {
    if (!requireCompany()) return;
    const QString parent = QFileDialog::getExistingDirectory(this, tr("Where should the backup be saved?"));
    if (parent.isEmpty()) return;
    const QString name = storage::CompanyFolder::safeFolderName(m_session->manifest().companyName) +
                         "-backup-" + QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss");
    const QString dest = QDir(parent).filePath(name);
    QString err;
    if (!m_session->backupTo(dest, &err)) { QMessageBox::warning(this, tr("Backup"), err); return; }
    QMessageBox::information(this, tr("Backup"),
        tr("Backup saved to:\n%1\n\nIt is encrypted with the same password. To restore, use Select Company and choose that folder.").arg(dest));
}

void MainWindow::confirmQuit() {
    const auto r = QMessageBox::question(this, tr("Quit"), tr("Do you want to quit ZBooks?"),
                                         QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (r == QMessageBox::Yes) close();
}
