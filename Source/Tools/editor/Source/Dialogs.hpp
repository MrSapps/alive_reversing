#pragma once

#include <QAction>
#include <QDialog>
#include <QMenu>
#include <QMessageBox>
#include <QPoint>
#include <QString>
#include <QStringList>
#include <QLineEdit>

// Every modal the editor shows goes through here (message boxes, file/input dialogs, QDialog::exec, context menus), so that an automated editor can never hang in one.
//
// Normally each function is exactly the Qt call it replaces. With the watchdog on (the editor was started with --automation-socket) the modal runs with a timer: if no automation command arrives
// for `watchdogMs` after the modal opened (nothing is answering it), it is rejected, and the command that opened it fails with an error that names the dialog (AutomationServer::HandleFrame).
// A test that wants to answer a dialog sends its commands (clicks on the dialog's widgets) as before: every command counts as activity.
class Dialogs final
{
public:
    // 0 switches the watchdog off. The automation server turns it on (default 1000 ms); `set_dialog_timeout_ms` changes it.
    static void SetWatchdogMs(int ms);
    static int WatchdogMs();
    // Called for every automation command that is received
    static void NoteCommand();
    // The modals the watchdog closed since the last call, as text for an error message (empty: none)
    static QString TakeUnanswered();

    // QDialog::exec(). `exempt`: never closed by the watchdog (a progress dialog that closes itself when its work is done)
    static int Exec(QDialog& dialog, bool exempt = false);
    static QAction* ExecMenu(QMenu& menu, const QPoint& globalPos);

    static QMessageBox::StandardButton Information(QWidget* parent, const QString& title, const QString& text, QMessageBox::StandardButtons buttons = QMessageBox::Ok, QMessageBox::StandardButton def = QMessageBox::NoButton);
    static QMessageBox::StandardButton Warning(QWidget* parent, const QString& title, const QString& text, QMessageBox::StandardButtons buttons = QMessageBox::Ok, QMessageBox::StandardButton def = QMessageBox::NoButton);
    static QMessageBox::StandardButton Critical(QWidget* parent, const QString& title, const QString& text, QMessageBox::StandardButtons buttons = QMessageBox::Ok, QMessageBox::StandardButton def = QMessageBox::NoButton);
    static QMessageBox::StandardButton Question(QWidget* parent, const QString& title, const QString& text, QMessageBox::StandardButtons buttons = QMessageBox::Yes | QMessageBox::No, QMessageBox::StandardButton def = QMessageBox::NoButton);
    // A message box a caller built itself (custom text/buttons): its result as QMessageBox::exec() gives it
    static int ExecBox(QMessageBox& box);

    static QString OpenFileName(QWidget* parent, const QString& title, const QString& dir, const QString& filter = QString());
    static QString SaveFileName(QWidget* parent, const QString& title, const QString& dir, const QString& filter = QString());
    static QString ExistingDirectory(QWidget* parent, const QString& title, const QString& dir = QString());

    static int GetInt(QWidget* parent, const QString& title, const QString& label, int value, int min, int max, int step, bool* ok);
    static QString GetItem(QWidget* parent, const QString& title, const QString& label, const QStringList& items, int current, bool editable, bool* ok);
    static QString GetText(QWidget* parent, const QString& title, const QString& label, QLineEdit::EchoMode echo, const QString& text, bool* ok);
};
