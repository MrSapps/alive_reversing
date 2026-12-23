#include "RecoveryDialogs.hpp"
#include <QCheckBox>
#include <QDateTime>
#include <QDialogButtonBox>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

RecoveryDialog::RecoveryDialog(QWidget* pParent, std::vector<RecoveryInfo> copies, std::function<bool(const RecoveryInfo&)> recover, std::function<void(const RecoveryInfo&)> discard)
    : QDialog(pParent)
{
    setObjectName("RecoveryDialog");
    setWindowTitle(tr("Recover unsaved work"));

    auto* pLayout = new QVBoxLayout(this);
    auto* pHelp = new QLabel(tr("The editor did not close these documents cleanly (it may have crashed). "
                                "Recovering opens a document with its changes, still unsaved: nothing is written to its file until you save. "
                                "The undo history and the selection are not recovered."),
        this);
    pHelp->setObjectName("recoveryHelp");
    pHelp->setWordWrap(true);
    pLayout->addWidget(pHelp);

    for (size_t i = 0; i < copies.size(); i++)
    {
        const RecoveryInfo info = copies[i];
        auto* pRow = new QWidget(this);
        auto* pRowLayout = new QHBoxLayout(pRow);
        pRowLayout->setContentsMargins(0, 0, 0, 0);

        QString what = info.mNeverSaved ? tr("%1 (never saved)").arg(info.mName) : info.mOriginalPath;
        const QString when = QDateTime::fromMSecsSinceEpoch(info.mTimeMs).toString(Qt::DefaultLocaleShortDate);
        auto* pLabel = new QLabel(tr("%1 - last change kept %2").arg(what, when), pRow);
        pLabel->setObjectName(QString("recoveryLabel_%1").arg(i));
        pRowLayout->addWidget(pLabel, 1);

        auto* pRecover = new QPushButton(tr("Recover"), pRow);
        pRecover->setObjectName(QString("recoverButton_%1").arg(i));
        auto* pDiscard = new QPushButton(tr("Discard"), pRow);
        pDiscard->setObjectName(QString("discardButton_%1").arg(i));
        pRowLayout->addWidget(pRecover);
        pRowLayout->addWidget(pDiscard);
        pLayout->addWidget(pRow);

        // Each button decides its row and then the row is done.
        connect(pRecover, &QPushButton::clicked, this, [=]()
            {
                if (recover(info))
                {
                    pRow->setEnabled(false);
                }
            });
        connect(pDiscard, &QPushButton::clicked, this, [=]()
            {
                discard(info);
                pRow->setEnabled(false);
            });
    }

    auto* pButtons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    pButtons->button(QDialogButtonBox::Close)->setText(tr("Decide later"));
    pButtons->button(QDialogButtonBox::Close)->setObjectName("recoveryCloseButton");
    connect(pButtons, &QDialogButtonBox::rejected, this, &QDialog::accept);
    pLayout->addWidget(pButtons);
}

AutosaveSettingsDialog::AutosaveSettingsDialog(QWidget* pParent, bool enabled, int delaySeconds)
    : QDialog(pParent)
{
    setObjectName("AutosaveSettingsDialog");
    setWindowTitle(tr("Autosave"));

    auto* pLayout = new QFormLayout(this);
    mEnabled = new QCheckBox(tr("Keep a recovery copy of unsaved work"), this);
    mEnabled->setObjectName("chkAutosave");
    mEnabled->setChecked(enabled);
    pLayout->addRow(mEnabled);

    mDelay = new QSpinBox(this);
    mDelay->setObjectName("spnAutosaveDelay");
    mDelay->setRange(1, 600);
    mDelay->setSuffix(tr(" s"));
    mDelay->setValue(delaySeconds);
    pLayout->addRow(tr("Write it this long after the last change"), mDelay);

    auto* pButtons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(pButtons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(pButtons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    pLayout->addRow(pButtons);
}

bool AutosaveSettingsDialog::Enabled() const
{
    return mEnabled->isChecked();
}

int AutosaveSettingsDialog::DelaySeconds() const
{
    return mDelay->value();
}
