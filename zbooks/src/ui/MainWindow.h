#pragma once
#include <QMainWindow>
#include <QVector>
#include <memory>
#include "storage/CompanySession.h"

class QStackedWidget;
class QLabel;
class ButtonBar;
class Screen;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

private slots:
    void push(Screen* s);
    void pop();
    void handleAction(const QString& id);

private:
    void showCurrent();
    void refreshChrome();
    void createCompany();
    void selectCompany();
    void confirmQuit();
    void backupCompany();
    bool requireCompany();

    QStackedWidget* m_stack;
    ButtonBar* m_bar;
    QLabel* m_title;
    QLabel* m_company;
    QVector<Screen*> m_screens;
    std::unique_ptr<storage::CompanySession> m_session;
};
