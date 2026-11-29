#include "Dialogs.hpp"
#include <QElapsedTimer>
#include <algorithm>
#include <QFileDialog>
#include <QInputDialog>
#include <QTimer>

static int sWatchdogMs = 0;
static QElapsedTimer sClock;
static qint64 sLastCommandMs = 0;
static QStringList sUnanswered;

static qint64 NowMs()
{
    if (!sClock.isValid())
    {
        sClock.start();
    }
    return sClock.elapsed();
}

void Dialogs::SetWatchdogMs(int ms)
{
    sWatchdogMs = ms;
}

int Dialogs::WatchdogMs()
{
    return sWatchdogMs;
}

void Dialogs::NoteCommand()
{
    sLastCommandMs = NowMs();
}

QString Dialogs::TakeUnanswered()
{
    const QString text = sUnanswered.join(", ");
    sUnanswered.clear();
    return text;
}

// Calls `close` once nothing has answered the modal for the watchdog's time; `name` goes into the error of the command that opened it
template <typename Close>
static void Watch(QTimer& timer, const QString& name, Close close)
{
    const qint64 opened = NowMs();
    timer.setInterval(50);
    QObject::connect(&timer, &QTimer::timeout, &timer, [&timer, name, opened, close]()
        {
            if (NowMs() - std::max(opened, sLastCommandMs) >= sWatchdogMs)
            {
                timer.stop();
                sUnanswered.append(name);
                close();
            }
        });
    timer.start();
}

int Dialogs::Exec(QDialog& dialog, bool exempt)
{
    if (sWatchdogMs <= 0 || exempt)
    {
        return dialog.exec();
    }
    QTimer timer;
    const QString name = dialog.windowTitle().isEmpty() ? QString::fromLatin1(dialog.metaObject()->className()) : dialog.windowTitle();
    Watch(timer, "dialog '" + name + "'", [&dialog]()
        {
            dialog.reject();
        });
    return dialog.exec();
}

QAction* Dialogs::ExecMenu(QMenu& menu, const QPoint& globalPos)
{
    if (sWatchdogMs <= 0)
    {
        return menu.exec(globalPos);
    }
    QTimer timer;
    Watch(timer, "context menu", [&menu]()
        {
            menu.close();
        });
    return menu.exec(globalPos);
}

static QMessageBox::StandardButton Resolve(const QMessageBox& box, QMessageBox::StandardButtons buttons)
{
    if (box.clickedButton())
    {
        return box.standardButton(box.clickedButton());
    }
    // Closed without an answer: what Escape gives
    if (buttons & QMessageBox::Cancel)
    {
        return QMessageBox::Cancel;
    }
    if (buttons & QMessageBox::No)
    {
        return QMessageBox::No;
    }
    return buttons & QMessageBox::Ok ? QMessageBox::Ok : QMessageBox::NoButton;
}

static QMessageBox::StandardButton Show(QMessageBox::Icon icon, QWidget* parent, const QString& title, const QString& text, QMessageBox::StandardButtons buttons, QMessageBox::StandardButton def)
{
    QMessageBox box(icon, title, text, buttons, parent);
    box.setDefaultButton(def);
    Dialogs::ExecBox(box);
    return Resolve(box, buttons);
}

int Dialogs::ExecBox(QMessageBox& box)
{
    if (sWatchdogMs <= 0)
    {
        return box.exec();
    }
    QTimer timer;
    Watch(timer, "message box '" + box.windowTitle() + ": " + box.text().left(70) + "'", [&box]()
        {
            box.reject();
        });
    return box.exec();
}

QMessageBox::StandardButton Dialogs::Information(QWidget* parent, const QString& title, const QString& text, QMessageBox::StandardButtons buttons, QMessageBox::StandardButton def)
{
    return sWatchdogMs <= 0 ? QMessageBox::information(parent, title, text, buttons, def) : Show(QMessageBox::Information, parent, title, text, buttons, def);
}

QMessageBox::StandardButton Dialogs::Warning(QWidget* parent, const QString& title, const QString& text, QMessageBox::StandardButtons buttons, QMessageBox::StandardButton def)
{
    return sWatchdogMs <= 0 ? QMessageBox::warning(parent, title, text, buttons, def) : Show(QMessageBox::Warning, parent, title, text, buttons, def);
}

QMessageBox::StandardButton Dialogs::Critical(QWidget* parent, const QString& title, const QString& text, QMessageBox::StandardButtons buttons, QMessageBox::StandardButton def)
{
    return sWatchdogMs <= 0 ? QMessageBox::critical(parent, title, text, buttons, def) : Show(QMessageBox::Critical, parent, title, text, buttons, def);
}

QMessageBox::StandardButton Dialogs::Question(QWidget* parent, const QString& title, const QString& text, QMessageBox::StandardButtons buttons, QMessageBox::StandardButton def)
{
    return sWatchdogMs <= 0 ? QMessageBox::question(parent, title, text, buttons, def) : Show(QMessageBox::Question, parent, title, text, buttons, def);
}

// The file dialogs of Qt's static functions, as objects (the static ones cannot be closed from outside); Qt's own dialog, not the desktop's
static QString RunFileDialog(QWidget* parent, const QString& title, const QString& dir, const QString& filter, QFileDialog::FileMode mode, QFileDialog::AcceptMode accept, QFileDialog::Options options)
{
    QFileDialog dialog(parent, title, dir, filter);
    dialog.setFileMode(mode);
    dialog.setAcceptMode(accept);
    dialog.setOptions(options | QFileDialog::DontUseNativeDialog);
    if (Dialogs::Exec(dialog) == QDialog::Accepted && !dialog.selectedFiles().isEmpty())
    {
        return dialog.selectedFiles().first();
    }
    return QString();
}

QString Dialogs::OpenFileName(QWidget* parent, const QString& title, const QString& dir, const QString& filter)
{
    return sWatchdogMs <= 0 ? QFileDialog::getOpenFileName(parent, title, dir, filter) : RunFileDialog(parent, title, dir, filter, QFileDialog::ExistingFile, QFileDialog::AcceptOpen, {});
}

QString Dialogs::SaveFileName(QWidget* parent, const QString& title, const QString& dir, const QString& filter)
{
    return sWatchdogMs <= 0 ? QFileDialog::getSaveFileName(parent, title, dir, filter) : RunFileDialog(parent, title, dir, filter, QFileDialog::AnyFile, QFileDialog::AcceptSave, {});
}

QString Dialogs::ExistingDirectory(QWidget* parent, const QString& title, const QString& dir)
{
    return sWatchdogMs <= 0 ? QFileDialog::getExistingDirectory(parent, title, dir) : RunFileDialog(parent, title, dir, QString(), QFileDialog::Directory, QFileDialog::AcceptOpen, QFileDialog::ShowDirsOnly);
}

int Dialogs::GetInt(QWidget* parent, const QString& title, const QString& label, int value, int min, int max, int step, bool* ok)
{
    if (sWatchdogMs <= 0)
    {
        return QInputDialog::getInt(parent, title, label, value, min, max, step, ok);
    }
    QInputDialog dialog(parent);
    dialog.setWindowTitle(title);
    dialog.setLabelText(label);
    dialog.setInputMode(QInputDialog::IntInput);
    dialog.setIntRange(min, max);
    dialog.setIntValue(value);
    dialog.setIntStep(step);
    const bool accepted = Exec(dialog) == QDialog::Accepted;
    if (ok)
    {
        *ok = accepted;
    }
    return accepted ? dialog.intValue() : value;
}

QString Dialogs::GetItem(QWidget* parent, const QString& title, const QString& label, const QStringList& items, int current, bool editable, bool* ok)
{
    if (sWatchdogMs <= 0)
    {
        return QInputDialog::getItem(parent, title, label, items, current, editable, ok);
    }
    QInputDialog dialog(parent);
    dialog.setWindowTitle(title);
    dialog.setLabelText(label);
    dialog.setComboBoxItems(items);
    dialog.setComboBoxEditable(editable);
    if (current >= 0 && current < items.size())
    {
        dialog.setTextValue(items[current]);
    }
    const bool accepted = Exec(dialog) == QDialog::Accepted;
    if (ok)
    {
        *ok = accepted;
    }
    return accepted ? dialog.textValue() : QString();
}

QString Dialogs::GetText(QWidget* parent, const QString& title, const QString& label, QLineEdit::EchoMode echo, const QString& text, bool* ok)
{
    if (sWatchdogMs <= 0)
    {
        return QInputDialog::getText(parent, title, label, echo, text, ok);
    }
    QInputDialog dialog(parent);
    dialog.setWindowTitle(title);
    dialog.setLabelText(label);
    dialog.setTextEchoMode(echo);
    dialog.setTextValue(text);
    const bool accepted = Exec(dialog) == QDialog::Accepted;
    if (ok)
    {
        *ok = accepted;
    }
    return accepted ? dialog.textValue() : QString();
}
