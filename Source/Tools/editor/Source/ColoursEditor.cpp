#include "ColoursEditor.hpp"
#include "../../relive_lib/SpriteFx.hpp"
#include "Dialogs.hpp"
#include "../../relive_lib/LevelColours.hpp"
#include <QCheckBox>
#include <QColorDialog>
#include <QIcon>
#include <QPixmap>
#include <QPainter>
#include <QComboBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QStyledItemDelegate>
#include <QTableWidget>
#include <QVBoxLayout>
#include <algorithm>

// A cell that is a drop-down: the classes, or the recolour (effect) files
class ColoursChoiceDelegate final : public QStyledItemDelegate
{
public:
    ColoursChoiceDelegate(std::function<QStringList()> choices, QObject* parent)
        : QStyledItemDelegate(parent), mChoices(std::move(choices))
    {
    }
    QWidget* createEditor(QWidget* parent, const QStyleOptionViewItem&, const QModelIndex&) const override
    {
        auto* combo = new QComboBox(parent);
        combo->setEditable(true); // a class or a file that is not in the list can be typed
        combo->addItems(mChoices());
        return combo;
    }
    void setEditorData(QWidget* editor, const QModelIndex& index) const override
    {
        static_cast<QComboBox*>(editor)->setCurrentText(index.data(Qt::EditRole).toString());
    }
    void setModelData(QWidget* editor, QAbstractItemModel* model, const QModelIndex& index) const override
    {
        model->setData(index, static_cast<QComboBox*>(editor)->currentText(), Qt::EditRole);
    }

private:
    std::function<QStringList()> mChoices;
};

static QStringList ClassNames()
{
    QStringList out;
    for (const std::string& c : LevelColours::KnownClasses())
    {
        out << QString::fromStdString(c);
    }
    return out;
}

ColoursEditor::ColoursEditor(QWidget* parent)
    : QWidget(parent)
{
    setObjectName("coloursEditor");
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    mNote = new QLabel(this);
    mNote->setObjectName("coloursNote");
    mNote->setWordWrap(true);
    layout->addWidget(mNote);
    mOverride = new QCheckBox(tr("This path has colours of its own (replacing the level's)"), this);
    mOverride->setObjectName("coloursOverride");
    mOverride->setVisible(false);
    layout->addWidget(mOverride);
    connect(mOverride, &QCheckBox::toggled, this, [this](bool on)
        {
            if (!mRebuilding && mOverrideToggle)
            {
                mOverrideToggle(on);
            }
        });
    mBody = new QWidget(this);
    auto* body = new QVBoxLayout(mBody);
    body->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(mBody);

    body->addWidget(new QLabel(tr("Tints: the colour objects of a class are made with (a class with no row has no tint)"), mBody));
    mTints = new QTableWidget(0, 5, mBody);
    mTints->setObjectName("coloursTintsTable");
    mTints->setHorizontalHeaderLabels({tr("Class"), tr("Red"), tr("Green"), tr("Blue"), tr("Colour")});
    mTints->horizontalHeader()->setStretchLastSection(true);
    mTints->setItemDelegateForColumn(0, new ColoursChoiceDelegate(ClassNames, mTints));
    mTints->setMinimumHeight(170);
    body->addWidget(mTints, 2);
    auto* tintButtons = new QHBoxLayout();
    auto* addTint = new QPushButton(tr("Add tint"), mBody);
    addTint->setObjectName("coloursAddTint");
    auto* removeTint = new QPushButton(tr("Remove tint"), mBody);
    removeTint->setObjectName("coloursRemoveTint");
    tintButtons->addWidget(addTint);
    tintButtons->addWidget(removeTint);
    body->addLayout(tintButtons);
    connect(addTint, &QPushButton::clicked, this, [this]()
        {
            std::string error;
            AddTint(std::string(), &error);
        });
    connect(removeTint, &QPushButton::clicked, this, [this]()
        {
            std::string error;
            if (mTints->currentRow() >= 0 && mTints->item(mTints->currentRow(), 0))
            {
                RemoveTint(mTints->item(mTints->currentRow(), 0)->text().toStdString(), &error);
            }
        });
    connect(mTints, &QTableWidget::cellChanged, this, [this](int row, int column)
        {
            if (mRebuilding || column > 3)
            {
                return;
            }
            std::string error;
            const std::string cls = mTints->item(row, 0)->text().toStdString();
            if (column == 0)
            {
                // the class was changed: find the row's old class from the tables (rows are in the map's order)
                auto it = mTables.mTints.begin();
                std::advance(it, row);
                SetTintClass(it->first, cls, &error);
            }
            else
            {
                bool okR = false, okG = false, okB = false;
                const int r = mTints->item(row, 1)->text().toInt(&okR);
                const int g = mTints->item(row, 2)->text().toInt(&okG);
                const int b = mTints->item(row, 3)->text().toInt(&okB);
                if (!okR || !okG || !okB || !SetTint(cls, r, g, b, &error))
                {
                    Rebuild();
                }
            }
        });
    connect(mTints, &QTableWidget::cellClicked, this, [this](int row, int column)
        {
            if (column == 4)
            {
                PickColour(row);
            }
        });

    body->addWidget(new QLabel(tr("Recolours: the colour effect the objects of a class are drawn with (a .pal file of the mod's or the game's data: sprites are true colour now, so the file is a colour change, not a palette)"), mBody));
    mPalettes = new QTableWidget(0, 2, mBody);
    mPalettes->setObjectName("coloursPalettesTable");
    mPalettes->setHorizontalHeaderLabels({tr("Class"), tr("Effect file (.pal)")});
    mPalettes->horizontalHeader()->setStretchLastSection(true);
    mPalettes->setItemDelegateForColumn(0, new ColoursChoiceDelegate(ClassNames, mPalettes));
    mPalettes->setItemDelegateForColumn(1, new ColoursChoiceDelegate([this]()
        {
            return mPaletteChoices ? mPaletteChoices() : QStringList();
        }, mPalettes));
    mPalettes->setMinimumHeight(80);
    body->addWidget(mPalettes, 1);
    auto* palNote = new QLabel(tr("The editor's previews show the recolour and the tint, in the renderers' order: the colour change first, then the tint."), mBody);
    palNote->setObjectName("coloursPaletteNote");
    palNote->setWordWrap(true);
    body->addWidget(palNote);
    auto* palButtons = new QHBoxLayout();
    auto* addPal = new QPushButton(tr("Add recolour"), mBody);
    addPal->setObjectName("coloursAddPalette");
    auto* removePal = new QPushButton(tr("Remove recolour"), mBody);
    removePal->setObjectName("coloursRemovePalette");
    palButtons->addWidget(addPal);
    palButtons->addWidget(removePal);
    body->addLayout(palButtons);
    connect(addPal, &QPushButton::clicked, this, [this]()
        {
            std::string error;
            AddPalette(std::string(), &error);
        });
    connect(removePal, &QPushButton::clicked, this, [this]()
        {
            std::string error;
            if (mPalettes->currentRow() >= 0 && mPalettes->item(mPalettes->currentRow(), 0))
            {
                RemovePalette(mPalettes->item(mPalettes->currentRow(), 0)->text().toStdString(), &error);
            }
        });
    connect(mPalettes, &QTableWidget::cellChanged, this, [this](int row, int column)
        {
            if (mRebuilding)
            {
                return;
            }
            std::string error;
            auto it = mTables.mPalettes.begin();
            std::advance(it, row);
            if (column == 0)
            {
                SetPaletteClass(it->first, mPalettes->item(row, 0)->text().toStdString(), &error);
            }
            else
            {
                SetPalette(it->first, mPalettes->item(row, 1)->text().toStdString(), &error);
            }
        });
    Clear();
}

void ColoursEditor::Clear()
{
    mTables = ColourTables();
    mEditable = false;
    mApply = nullptr;
    mNote->setText(QString());
    mBody->setVisible(false);
    mOverride->setVisible(false);
    setVisible(false);
}

void ColoursEditor::SetSource(const ColourTables& tables, bool editable, const QString& note, Apply apply)
{
    mTables = tables;
    mEditable = editable;
    mApply = std::move(apply);
    mNote->setText(note);
    setVisible(true);
    mBody->setVisible(true);
    Rebuild();
}

void ColoursEditor::SetOverride(bool shown, bool overridden, std::function<void(bool)> toggle)
{
    mOverrideToggle = std::move(toggle);
    mRebuilding = true;
    mOverride->setVisible(shown);
    mOverride->setChecked(overridden);
    mRebuilding = false;
}

void ColoursEditor::Rebuild()
{
    mRebuilding = true;
    mTints->setRowCount(0);
    int row = 0;
    for (const auto& [cls, rgb] : mTables.mTints)
    {
        mTints->insertRow(row);
        mTints->setItem(row, 0, new QTableWidgetItem(QString::fromStdString(cls)));
        for (int c = 0; c < 3; ++c)
        {
            mTints->setItem(row, 1 + c, new QTableWidgetItem(QString::number(rgb[static_cast<std::size_t>(c)])));
        }
        auto* swatch = new QTableWidgetItem(QStringLiteral("#%1%2%3").arg(rgb[0], 2, 16, QLatin1Char('0')).arg(rgb[1], 2, 16, QLatin1Char('0')).arg(rgb[2], 2, 16, QLatin1Char('0')));
        // 127 is "no change" for the game (the renderer shades by colour / 127.5): the swatch shows the colour the objects are multiplied by
        swatch->setBackground(QColor(std::min(255, rgb[0] * 2), std::min(255, rgb[1] * 2), std::min(255, rgb[2] * 2)));
        swatch->setForeground(QColor(0, 0, 0));
        swatch->setFlags(swatch->flags() & ~Qt::ItemIsEditable);
        swatch->setToolTip(tr("Click for a colour picker"));
        mTints->setItem(row, 4, swatch);
        ++row;
    }
    mPalettes->setRowCount(0);
    row = 0;
    for (const auto& [cls, file] : mTables.mPalettes)
    {
        mPalettes->insertRow(row);
        mPalettes->setItem(row, 0, new QTableWidgetItem(QString::fromStdString(cls)));
        auto* fileItem = new QTableWidgetItem(QString::fromStdString(file));
        if (mPaletteChoices && !mPaletteChoices().contains(QString::fromStdString(file)))
        {
            // a name no data root has: the game would stop at it (ResourceManager::LoadPal)
            fileItem->setForeground(QColor(200, 0, 0));
            fileItem->setToolTip(tr("No such effect file in the game's data or the mod: the game cannot load it"));
        }
        float matrix[3][4] = {};
        if (mEffectMatrix && mEffectMatrix(QString::fromStdString(file), matrix))
        {
            // before and after: a strip of reference colours as they are, and the same with the colour change (SpriteFx::ApplyMatrix, what the renderers do)
            static const QRgb refs[] = {qRgb(255, 255, 255), qRgb(200, 60, 40), qRgb(60, 160, 60), qRgb(60, 90, 200), qRgb(210, 180, 90), qRgb(120, 120, 120)};
            QPixmap swatch(12 * 12 + 8, 14);
            swatch.fill(Qt::transparent);
            QPainter painter(&swatch);
            for (int i = 0; i < 6; ++i)
            {
                float c[3] = {qRed(refs[i]) / 255.0f, qGreen(refs[i]) / 255.0f, qBlue(refs[i]) / 255.0f};
                painter.fillRect(i * 12, 0, 12, 14, QColor(refs[i]));
                SpriteFx::ApplyMatrix(matrix, c);
                painter.fillRect(80 + i * 12, 0, 12, 14, QColor(static_cast<int>(c[0] * 255), static_cast<int>(c[1] * 255), static_cast<int>(c[2] * 255)));
            }
            painter.end();
            fileItem->setIcon(QIcon(swatch));
            fileItem->setToolTip(tr("Left: reference colours as they are; right: after this colour change"));
        }
        mPalettes->setItem(row, 1, fileItem);
        ++row;
    }
    for (QTableWidget* t : {mTints, mPalettes})
    {
        t->setEnabled(mEditable);
    }
    for (QPushButton* b : mBody->findChildren<QPushButton*>())
    {
        b->setEnabled(mEditable);
    }
    mRebuilding = false;
}

bool ColoursEditor::Commit(const ColourTables& tables, const QString& text, std::string* error)
{
    if (!mEditable || !mApply)
    {
        if (error)
        {
            *error = "These colours cannot be edited here";
        }
        return false;
    }
    if (tables == mTables)
    {
        return true;
    }
    if (!mApply(tables, text))
    {
        if (error)
        {
            *error = "The change could not be made";
        }
        Rebuild();
        return false;
    }
    mTables = tables;
    Rebuild();
    return true;
}

std::string ColoursEditor::FreeClass(const std::map<std::string, std::array<u8, 3>>& used) const
{
    for (const std::string& c : LevelColours::KnownClasses())
    {
        if (!used.count(c))
        {
            return c;
        }
    }
    return std::string();
}

bool ColoursEditor::AddTint(const std::string& tintClass, std::string* error)
{
    ColourTables t = mTables;
    const std::string cls = tintClass.empty() ? FreeClass(mTables.mTints) : tintClass;
    if (cls.empty() || t.mTints.count(cls))
    {
        if (error)
        {
            *error = "There is a tint for that class already";
        }
        return false;
    }
    t.mTints[cls] = {127, 127, 127};
    return Commit(t, tr("Add tint %1").arg(QString::fromStdString(cls)), error);
}

bool ColoursEditor::SetTint(const std::string& tintClass, int r, int g, int b, std::string* error)
{
    if (r < 0 || r > 255 || g < 0 || g > 255 || b < 0 || b > 255)
    {
        if (error)
        {
            *error = "A tint is 0 to 255 for each of red, green and blue";
        }
        Rebuild();
        return false;
    }
    ColourTables t = mTables;
    t.mTints[tintClass] = {static_cast<u8>(r), static_cast<u8>(g), static_cast<u8>(b)};
    return Commit(t, tr("Change tint %1 to %2, %3, %4").arg(QString::fromStdString(tintClass)).arg(r).arg(g).arg(b), error);
}

bool ColoursEditor::RemoveTint(const std::string& tintClass, std::string* error)
{
    ColourTables t = mTables;
    if (!t.mTints.erase(tintClass))
    {
        if (error)
        {
            *error = "No such tint";
        }
        return false;
    }
    return Commit(t, tr("Remove tint %1").arg(QString::fromStdString(tintClass)), error);
}

bool ColoursEditor::SetTintClass(const std::string& from, const std::string& to, std::string* error)
{
    if (to.empty() || (to != from && mTables.mTints.count(to)))
    {
        if (error)
        {
            *error = to.empty() ? "A tint needs a class" : "There is a tint for that class already";
        }
        Rebuild();
        return false;
    }
    ColourTables t = mTables;
    const auto rgb = t.mTints[from];
    t.mTints.erase(from);
    t.mTints[to] = rgb;
    return Commit(t, tr("Change the class of tint %1 to %2").arg(QString::fromStdString(from), QString::fromStdString(to)), error);
}

bool ColoursEditor::AddPalette(const std::string& tintClass, std::string* error)
{
    ColourTables t = mTables;
    std::string cls = tintClass;
    if (cls.empty())
    {
        for (const std::string& c : LevelColours::KnownClasses())
        {
            if (!t.mPalettes.count(c))
            {
                cls = c;
                break;
            }
        }
    }
    if (cls.empty() || t.mPalettes.count(cls))
    {
        if (error)
        {
            *error = "There is a recolour for that class already";
        }
        return false;
    }
    t.mPalettes[cls] = std::string();
    return Commit(t, tr("Add recolour for %1").arg(QString::fromStdString(cls)), error);
}

bool ColoursEditor::SetPalette(const std::string& tintClass, const std::string& file, std::string* error)
{
    if (!file.empty() && (file.find('/') != std::string::npos || file.find('\\') != std::string::npos || file.size() < 5 || file.substr(file.size() - 4) != ".pal"))
    {
        if (error)
        {
            *error = "A recolour is the name of a .pal file";
        }
        Rebuild();
        return false;
    }
    ColourTables t = mTables;
    t.mPalettes[tintClass] = file;
    return Commit(t, tr("Change recolour of %1 to %2").arg(QString::fromStdString(tintClass), QString::fromStdString(file)), error);
}

bool ColoursEditor::RemovePalette(const std::string& tintClass, std::string* error)
{
    ColourTables t = mTables;
    if (!t.mPalettes.erase(tintClass))
    {
        if (error)
        {
            *error = "No such recolour";
        }
        return false;
    }
    return Commit(t, tr("Remove recolour of %1").arg(QString::fromStdString(tintClass)), error);
}

bool ColoursEditor::SetPaletteClass(const std::string& from, const std::string& to, std::string* error)
{
    if (to.empty() || (to != from && mTables.mPalettes.count(to)))
    {
        if (error)
        {
            *error = to.empty() ? "A recolour needs a class" : "There is a recolour for that class already";
        }
        Rebuild();
        return false;
    }
    ColourTables t = mTables;
    const std::string file = t.mPalettes[from];
    t.mPalettes.erase(from);
    t.mPalettes[to] = file;
    return Commit(t, tr("Change the class of recolour %1 to %2").arg(QString::fromStdString(from), QString::fromStdString(to)), error);
}

void ColoursEditor::PickColour(int row)
{
    if (!mEditable || row < 0 || row >= mTints->rowCount())
    {
        return;
    }
    auto it = mTables.mTints.begin();
    std::advance(it, row);
    // The game multiplies the object by colour / 127.5 (127 is no change = white here): the dialog works in the colour the object ends up with (twice the number, clamped to 255);
    // what the dialog cannot show (more than 127 brightens past white) is edited in the table's numbers. An unchanged colour keeps the stored numbers exactly
    const QColor start(std::min(255, it->second[0] * 2), std::min(255, it->second[1] * 2), std::min(255, it->second[2] * 2));
    QColorDialog dialog(start, this);
    dialog.setWindowTitle(tr("Tint of %1 (white is 127: no change; the numbers in the table can go past it)").arg(QString::fromStdString(it->first)));
    if (Dialogs::Exec(dialog) == QDialog::Accepted)
    {
        const QColor c = dialog.selectedColor();
        if (c != start)
        {
            std::string error;
            SetTint(it->first, (c.red() + 1) / 2, (c.green() + 1) / 2, (c.blue() + 1) / 2, &error);
        }
    }
}

static std::vector<std::vector<QString>> Cells(const QTableWidget* t)
{
    std::vector<std::vector<QString>> out;
    for (int r = 0; r < t->rowCount(); ++r)
    {
        std::vector<QString> cells;
        for (int c = 0; c < t->columnCount(); ++c)
        {
            cells.push_back(t->item(r, c) ? t->item(r, c)->text() : QString());
        }
        out.push_back(std::move(cells));
    }
    return out;
}

std::vector<std::vector<QString>> ColoursEditor::ShownTints() const
{
    auto cells = Cells(mTints);
    for (auto& row : cells)
    {
        row.resize(4); // (without the swatch text)
    }
    return cells;
}

std::vector<std::vector<QString>> ColoursEditor::ShownPalettes() const
{
    return Cells(mPalettes);
}

QColor ColoursEditor::SwatchOf(int row) const
{
    return mTints->item(row, 4) ? mTints->item(row, 4)->background().color() : QColor();
}

QString ColoursEditor::ShownNote() const
{
    return mNote->text();
}

bool ColoursEditor::OverrideShown() const
{
    return !mOverride->isHidden();
}

bool ColoursEditor::Overridden() const
{
    return mOverride->isChecked();
}

void ColoursEditor::SetOverrideChecked(bool on)
{
    mOverride->setChecked(on);
}
