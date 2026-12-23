#pragma once

#include <QDialog>
#include <functional>
#include <vector>
#include "RecoveryStore.hpp"

class QCheckBox;
class QSpinBox;

// Lists the recovery copies an earlier editor left (it did not close those documents cleanly) and
// asks, per document, whether to recover it or discard it. Closing the dialog decides nothing: the
// copies that are left are offered again at the next start.
class RecoveryDialog final : public QDialog
{
    Q_OBJECT
public:
    // recover/discard are called for the row's copy when its button is pressed; recover returns false
    // if the copy could not be opened (the row stays so it can be tried again or discarded).
    RecoveryDialog(QWidget* pParent, std::vector<RecoveryInfo> copies, std::function<bool(const RecoveryInfo&)> recover, std::function<void(const RecoveryInfo&)> discard);
};

// The autosave settings: on or off, and how long after the last change the copy is written.
class AutosaveSettingsDialog final : public QDialog
{
    Q_OBJECT
public:
    AutosaveSettingsDialog(QWidget* pParent, bool enabled, int delaySeconds);

    bool Enabled() const;
    int DelaySeconds() const;

private:
    QCheckBox* mEnabled = nullptr;
    QSpinBox* mDelay = nullptr;
};
