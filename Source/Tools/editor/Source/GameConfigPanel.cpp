#include "GameConfigPanel.hpp"
#include "GameConfigDocument.hpp"
#include "GameConfigRows.hpp"
#include "Dialogs.hpp"
#include <QComboBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QRegularExpression>
#include <QPushButton>
#include <QSpinBox>
#include <QStyledItemDelegate>
#include <QTabWidget>
#include <QScrollBar>
#include <QTableWidget>
#include <QSplitter>
#include <tuple>
#include <QGroupBox>
#include <QVBoxLayout>
#include <QFormLayout>
#include <algorithm>

namespace
{
    // A cell that is chosen from a list: a drop-down in the cell
    class ChoiceDelegate final : public QStyledItemDelegate
    {
    public:
        ChoiceDelegate(QStringList choices, bool allowEmpty, QObject* parent)
            : QStyledItemDelegate(parent), mChoices([choices]() { return choices; }), mAllowEmpty(allowEmpty)
        {
        }
        // The choices are asked when the editor opens (a list that changes: the levels of the mod); a name that is not in it can be typed
        ChoiceDelegate(std::function<QStringList()> choices, bool allowEmpty, QObject* parent)
            : QStyledItemDelegate(parent), mChoices(std::move(choices)), mAllowEmpty(allowEmpty), mEditable(true)
        {
        }
        QWidget* createEditor(QWidget* parent, const QStyleOptionViewItem&, const QModelIndex&) const override
        {
            auto* combo = new QComboBox(parent);
            combo->setEditable(mEditable);
            if (mAllowEmpty)
            {
                combo->addItem(QString());
            }
            combo->addItems(mChoices());
            return combo;
        }
        void setEditorData(QWidget* editor, const QModelIndex& index) const override
        {
            auto* combo = static_cast<QComboBox*>(editor);
            const QString text = index.data(Qt::EditRole).toString();
            if (mEditable)
            {
                combo->setCurrentText(text);
            }
            else
            {
                combo->setCurrentIndex(std::max(0, combo->findText(text)));
            }
        }
        void setModelData(QWidget* editor, QAbstractItemModel* model, const QModelIndex& index) const override
        {
            model->setData(index, static_cast<QComboBox*>(editor)->currentText(), Qt::EditRole);
        }

    private:
        std::function<QStringList()> mChoices;
        bool mAllowEmpty;
        bool mEditable = false;
    };

    QStringList LevelList()
    {
        QStringList out;
        for (const std::string& n : GameConfigDocument::LevelNames())
        {
            out << QString::fromStdString(n);
        }
        return out;
    }

} // namespace

static QString Str(const nlohmann::json& j, const char* key)
{
    return j.contains(key) && j[key].is_string() ? QString::fromStdString(j[key].get<std::string>()) : QString();
}

static QString Num(const nlohmann::json& j, const char* key)
{
    return j.contains(key) && j[key].is_number_integer() ? QString::number(j[key].get<int>()) : QString();
}

static void Fail(std::string* error, const std::string& text)
{
    if (error)
    {
        *error = text;
    }
}

// The JSON array a table shows: the document's key, or the `then` of the selected ending
nlohmann::json* GameConfigPanel::ArrayOf(nlohmann::json& j, const std::string& table, bool create) const
{
    if (table == "ending_steps")
    {
        if (!j.contains("endings") || !j["endings"].is_array() || mSelectedEnding < 0 || mSelectedEnding >= static_cast<int>(j["endings"].size()))
        {
            return nullptr;
        }
        nlohmann::json& ending = j["endings"][static_cast<std::size_t>(mSelectedEnding)];
        if (create && (!ending.contains("then") || !ending["then"].is_array()))
        {
            ending["then"] = nlohmann::json::array();
        }
        return ending.contains("then") && ending["then"].is_array() ? &ending["then"] : nullptr;
    }
    if (create && (!j.contains(table) || !j[table].is_array()))
    {
        j[table] = nlohmann::json::array();
    }
    return j.contains(table) && j[table].is_array() ? &j[table] : nullptr;
}

static std::vector<QString> RowText(const std::string& table, const nlohmann::json& row)
{
    if (table == "rules")
    {
        return GameConfigRows::RuleRowText(row);
    }
    if (table == "endings")
    {
        return GameConfigRows::EndingRowText(row);
    }
    if (table == "ending_steps")
    {
        return GameConfigRows::StepRowText(row);
    }
    return GameConfigRows::ListRowText(table, row);
}

static bool FromRow(const std::string& table, const std::vector<QString>& cells, const nlohmann::json& base, const std::vector<std::string>& declared, nlohmann::json& out, std::string& error)
{
    if (table == "rules")
    {
        return GameConfigRows::RuleFromRow(cells, base, declared, out, error);
    }
    if (table == "endings")
    {
        return GameConfigRows::EndingFromRow(cells, base, declared, out, error);
    }
    if (table == "ending_steps")
    {
        return GameConfigRows::StepFromRow(cells, base, out, error);
    }
    return GameConfigRows::ListRowFromText(table, cells, base, out, error);
}

static nlohmann::json NewRow(const std::string& table)
{
    if (table == "rules")
    {
        const auto levels = GameConfigDocument::LevelNames();
        return {{"on_arrive", {{"level", levels.empty() ? "mines" : levels.front()}}}};
    }
    if (table == "endings")
    {
        return GameConfigRows::NewEnding();
    }
    if (table == "ending_steps")
    {
        return GameConfigRows::NewStep();
    }
    nlohmann::json row = nlohmann::json::object();
    for (const GameConfigRows::ListColumn& col : GameConfigRows::SpecOf(table).mColumns)
    {
        row[col.mKey] = col.mType == GameConfigRows::ListColumn::Int ? nlohmann::json(0) : nlohmann::json(col.mType == GameConfigRows::ListColumn::Level ? GameConfigDocument::LevelNames().front() : std::string());
    }
    return row;
}

GameConfigPanel::GameConfigPanel(QWidget* parent)
    : QWidget(parent)
{
    setObjectName("gameConfigPanel");
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    mStatus = new QLabel(this);
    mStatus->setObjectName("gameStatus");
    mStatus->setWordWrap(true);
    layout->addWidget(mStatus);
    // Inherited sections (GameConfigMerge): a page whose section the mod's own file does not have shows the game's, read-only, with a banner and the Override action; an overridden page has Remove override
    mMissing = new QLabel(this);
    mMissing->setObjectName("gameMissingSections");
    mMissing->setWordWrap(true);
    layout->addWidget(mMissing);
    {
        auto* buttons = new QHBoxLayout();
        mCopyGame = new QPushButton(tr("Override in this mod"), this);
        mCopyGame->setObjectName("gameOverrideSection");
        mRemoveOverride = new QPushButton(tr("Remove override (inherit from the game)"), this);
        mRemoveOverride->setObjectName("gameRemoveOverride");
        buttons->addWidget(mCopyGame);
        buttons->addWidget(mRemoveOverride);
        buttons->addStretch(1);
        layout->addLayout(buttons);
    }
    connect(mCopyGame, &QPushButton::clicked, this, [this]()
        {
            if (mDoc)
            {
                mDoc->OverrideSections(SectionsOfTab(mTabs->currentIndex()));
            }
        });
    connect(mRemoveOverride, &QPushButton::clicked, this, [this]()
        {
            if (mDoc)
            {
                mDoc->RemoveOverride(SectionsOfTab(mTabs->currentIndex()));
            }
        });
    mTabs = new QTabWidget(this);
    mTabs->setObjectName("gameTabs");
    layout->addWidget(mTabs, 1);
    connect(mTabs, &QTabWidget::currentChanged, this, [this]() { UpdateBanner(); });

    // Switches
    {
        auto* page = new QWidget(mTabs);
        auto* l = new QVBoxLayout(page);
        l->addWidget(new QLabel(tr("Global switches: named, never cleared by a level change, saved with the game. Fields that take a switch accept one of these names."), page));
        mSwitchList = new QListWidget(page);
        mSwitchList->setObjectName("gameSwitchList");
        l->addWidget(mSwitchList, 2);
        auto* buttons = new QHBoxLayout();
        for (const char* what : {"Add", "Rename", "Delete"})
        {
            auto* b = new QPushButton(tr(what), page);
            b->setObjectName(QString("gameSwitch%1").arg(what));
            buttons->addWidget(b);
            connect(b, &QPushButton::clicked, this, [this, what]()
                {
                    std::string error;
                    const auto item = mSwitchList->currentItem();
                    const std::string selected = item ? item->text().toStdString() : std::string();
                    bool ok = true;
                    if (std::string(what) == "Delete")
                    {
                        ok = DeleteSwitch(selected, &error);
                    }
                    else if (std::string(what) == "Add")
                    {
                        bool accepted = false;
                        const QString name = Dialogs::GetText(this, tr("Add global switch"), tr("Name (letters, digits and _)"), QLineEdit::Normal, QString(), &accepted);
                        ok = !accepted || AddSwitch(name.toStdString(), &error);
                    }
                    else if (!selected.empty())
                    {
                        bool accepted = false;
                        const QString name = Dialogs::GetText(this, tr("Rename global switch"), tr("New name (every use in the rules and the paths is renamed)"), QLineEdit::Normal, QString::fromStdString(selected), &accepted);
                        ok = !accepted || RenameSwitch(selected, name.toStdString(), &error);
                    }
                    if (!ok)
                    {
                        emit Message(QString::fromStdString(error));
                    }
                });
        }
        l->addLayout(buttons);
        l->addWidget(new QLabel(tr("Used by:"), page));
        mUsages = new QListWidget(page);
        mUsages->setObjectName("gameSwitchUsages");
        l->addWidget(mUsages, 2);
        mTabs->addTab(page, tr("Switches"));
        connect(mSwitchList, &QListWidget::currentRowChanged, this, [this]()
            {
                ShowUsages();
            });
    }
    // Rules and lists
    const auto makeTable = [this](const char* objectName, const QStringList& headers)
    {
        auto* page = new QWidget(mTabs);
        auto* l = new QVBoxLayout(page);
        auto* table = new QTableWidget(0, headers.size(), page);
        table->setObjectName(objectName);
        table->setHorizontalHeaderLabels(headers);
        table->horizontalHeader()->setStretchLastSection(true);
        l->addWidget(table, 1);
        auto* buttons = new QHBoxLayout();
        auto* add = new QPushButton(tr("Add row"), page);
        add->setObjectName(QString("%1Add").arg(objectName));
        auto* del = new QPushButton(tr("Delete row"), page);
        del->setObjectName(QString("%1Delete").arg(objectName));
        buttons->addWidget(add);
        buttons->addWidget(del);
        l->addLayout(buttons);
        const std::string objectNameText = objectName;
        const std::string name = objectNameText == "gameRulesTable" ? "rules" : (objectNameText == "gameLevelSelectTable" ? "level_select" : (objectNameText == "gameDemosTable" ? "demos" : (objectNameText == "gameEndingsTable" ? "endings" : (objectNameText == "gameEndingStepsTable" ? "ending_steps" : "movie_select"))));
        connect(add, &QPushButton::clicked, this, [this, name]()
            {
                std::string error;
                if (!AddRow(name, &error))
                {
                    emit Message(QString::fromStdString(error));
                }
            });
        connect(del, &QPushButton::clicked, this, [this, name, table]()
            {
                std::string error;
                if (table->currentRow() >= 0 && !DeleteRow(name, table->currentRow(), &error))
                {
                    emit Message(QString::fromStdString(error));
                }
            });
        connect(table, &QTableWidget::cellChanged, this, [this, name, table](int row, int column)
            {
                if (mRebuilding)
                {
                    return;
                }
                std::string error;
                if (!SetCell(name, row, column, table->item(row, column)->text(), &error))
                {
                    emit Message(QString::fromStdString(error));
                }
            });
        return std::make_pair(page, table);
    };
    {
        QStringList headers;
        for (int i = 0; i < GameConfigRows::kRuleColumnCount; ++i)
        {
            headers << GameConfigRows::RuleColumnTitle(i);
        }
        auto [page, table] = makeTable("gameRulesTable", headers);
        mRules = table;
        table->setItemDelegateForColumn(GameConfigRows::kKind, new ChoiceDelegate([]
            {
                QStringList kinds;
                for (const std::string& k : GameConfigRows::TriggerKinds())
                {
                    kinds << QString::fromStdString(k);
                }
                return kinds;
            }(), false, table));
        table->setItemDelegateForColumn(GameConfigRows::kLevel, new ChoiceDelegate(LevelChoicesFn(), false, table));
        table->setItemDelegateForColumn(GameConfigRows::kFrom, new ChoiceDelegate(LevelChoicesFn(), true, table));
        // One column: the rule as a sentence. The other columns are still the cells of the document (SetCell, the automation), hidden; the details form beside the list edits them
        table->setColumnCount(GameConfigRows::kRuleColumnCount + 1);
        table->setHorizontalHeaderItem(GameConfigRows::kRuleColumnCount, new QTableWidgetItem(tr("Rule")));
        for (int c = 0; c < GameConfigRows::kRuleColumnCount; ++c)
        {
            table->setColumnHidden(c, true);
        }
        table->horizontalHeader()->setStretchLastSection(true);
        table->setSelectionBehavior(QAbstractItemView::SelectRows);
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        // list buttons: duplicate, up, down next to add and delete
        if (auto* buttons = qobject_cast<QHBoxLayout*>(page->layout()->itemAt(1)->layout()))
        {
            for (const auto& [text, objectName, delta] : {std::make_tuple(tr("Duplicate"), "gameRulesTableDuplicate", 0), std::make_tuple(tr("Move up"), "gameRulesTableUp", -1), std::make_tuple(tr("Move down"), "gameRulesTableDown", 1)})
            {
                auto* button = new QPushButton(text, page);
                button->setObjectName(objectName);
                buttons->addWidget(button);
                connect(button, &QPushButton::clicked, this, [this, table, d = delta]()
                    {
                        std::string error;
                        const int row = table->currentRow();
                        const bool ok = d == 0 ? DuplicateRule(row, &error) : MoveRule(row, d, &error);
                        if (!ok && !error.empty())
                        {
                            emit Message(QString::fromStdString(error));
                        }
                    });
            }
        }
        // The details of the selected rule: only the fields the game reads for its trigger
        auto* splitter = new QSplitter(Qt::Horizontal, mTabs);
        splitter->setObjectName("gameRulesSplitter");
        splitter->addWidget(page);
        auto* details = new QGroupBox(tr("The selected rule"), splitter);
        details->setObjectName("gameRuleDetails");
        auto* detailsLayout = new QVBoxLayout(details);
        mRuleSentence = new QLabel(details);
        mRuleSentence->setObjectName("gameRuleSentence");
        mRuleSentence->setWordWrap(true);
        mRuleSentence->setTextInteractionFlags(Qt::TextSelectableByMouse);
        detailsLayout->addWidget(mRuleSentence);
        auto* form = new QFormLayout();
        detailsLayout->addLayout(form);
        mRuleKept = new QLabel(details);
        mRuleKept->setObjectName("gameRuleKept");
        mRuleKept->setWordWrap(true);
        detailsLayout->addWidget(mRuleKept);
        detailsLayout->addStretch(1);
        splitter->addWidget(details);
        splitter->setStretchFactor(0, 3);
        splitter->setStretchFactor(1, 2);
        static const char* const kLabels[] = {"Trigger", "Level", "Coming from level", "Path", "Camera", "Door id", "Only when these switches are set", "Only when these are not set", "Then set", "Then clear", "Then give / send / door state"};
        mRuleForm.assign(GameConfigRows::kRuleColumnCount, RuleField());
        for (int column = 0; column < GameConfigRows::kRuleColumnCount; ++column)
        {
            QWidget* editor = nullptr;
            QWidget* rowWidget = new QWidget(details);
            auto* rowLayout = new QHBoxLayout(rowWidget);
            rowLayout->setContentsMargins(0, 0, 0, 0);
            if (column == GameConfigRows::kEffect)
            {
                // The effects the game knows: a door's start state, an ability (healing in AE, shrykull in AO) and a send to a camera. The suggestions change with the trigger (SyncRuleForm)
                auto* combo = new QComboBox(rowWidget);
                combo->setEditable(true);
                combo->setInsertPolicy(QComboBox::NoInsert);
                editor = combo;
                connect(combo, QOverload<int>::of(&QComboBox::activated), this, [this, column, combo](int) { RuleFormEdited(column, combo->currentText()); });
                connect(combo->lineEdit(), &QLineEdit::editingFinished, this, [this, column, combo]() { RuleFormEdited(column, combo->currentText()); });
            }
            else if (column == GameConfigRows::kKind || column == GameConfigRows::kLevel || column == GameConfigRows::kFrom)
            {
                auto* combo = new QComboBox(rowWidget);
                combo->setEditable(column != GameConfigRows::kKind);
                if (column == GameConfigRows::kKind)
                {
                    for (const std::string& k : GameConfigRows::TriggerKinds())
                    {
                        combo->addItem(QString::fromStdString(k));
                    }
                }
                else
                {
                    if (column == GameConfigRows::kFrom)
                    {
                        combo->addItem(QString());
                    }
                    combo->addItems(LevelChoices());
                }
                editor = combo;
                connect(combo, &QComboBox::currentTextChanged, this, [this, column](const QString& text) { RuleFormEdited(column, text); });
            }
            else
            {
                auto* edit = new QLineEdit(rowWidget);
                editor = edit;
                connect(edit, &QLineEdit::editingFinished, this, [this, column, edit]() { RuleFormEdited(column, edit->text()); });
            }
            editor->setObjectName(QString("gameRuleField_%1").arg(column));
            editor->setToolTip(GameConfigRows::RuleColumnHelp(column));
            rowLayout->addWidget(editor, 1);
            if (column >= GameConfigRows::kWhen && column <= GameConfigRows::kClears)
            {
                // several switches: the names separated by commas; the drop-down adds one
                auto* add = new QComboBox(rowWidget);
                add->setObjectName(QString("gameRuleAdd_%1").arg(column));
                add->setToolTip(tr("Add a global switch to the list"));
                rowLayout->addWidget(add);
                connect(add, QOverload<int>::of(&QComboBox::activated), this, [this, column, add, editor](int index)
                    {
                        if (index <= 0)
                        {
                            return;
                        }
                        auto* edit = qobject_cast<QLineEdit*>(editor);
                        const QString name = add->itemText(index);
                        edit->setText(edit->text().trimmed().isEmpty() ? name : edit->text().trimmed() + QStringLiteral(", ") + name);
                        add->setCurrentIndex(0);
                        RuleFormEdited(column, edit->text());
                    });
            }
            auto* label = new QLabel(tr(kLabels[column]), details);
            form->addRow(label, rowWidget);
            mRuleForm[static_cast<size_t>(column)] = {label, editor, rowWidget};
        }
        connect(table, &QTableWidget::currentCellChanged, this, [this, table](int row)
            {
                UpdateRuleSentence(table, row);
                SyncRuleForm();
            });
        mTabs->addTab(splitter, tr("Story rules"));
    }
    // Flow
    {
        auto* page = new QWidget(mTabs);
        auto* form = new QFormLayout(page);
        const auto levelCombo = [&](const char* name, bool allowEmpty)
        {
            auto* c = new QComboBox(page);
            c->setObjectName(name);
            c->setEditable(true); // a level that is not in the list can be typed (kept, shown in red)
            c->setInsertPolicy(QComboBox::NoInsert);
            if (allowEmpty)
            {
                c->addItem(QString());
            }
            c->addItems(LevelChoices());
            return c;
        };
        mStartLevel = levelCombo("gameStartLevel", true);
        mStartPath = new QSpinBox(page);
        mStartPath->setObjectName("gameStartPath");
        mStartPath->setRange(0, 99);
        mStartCamera = new QSpinBox(page);
        mStartCamera->setObjectName("gameStartCamera");
        mStartCamera->setRange(0, 99);
        mMenuLevel = levelCombo("gameMenuLevel", true);
        mCreditsLevel = levelCombo("gameCreditsLevel", true);
        mEntryGreeting = levelCombo("gameEntryGreeting", true);
        mStartMode = new QComboBox(page);
        mStartMode->setObjectName("gameStartMode");
        mStartMode->addItem(tr("Menu (the original screens)"), "menu");
        mStartMode->addItem(tr("A level (a new game there)"), "level");
        mStartX = new QLineEdit(page);
        mStartX->setObjectName("gameStartX");
        mStartX->setPlaceholderText(tr("not set"));
        mStartY = new QLineEdit(page);
        mStartY->setObjectName("gameStartY");
        mStartY->setPlaceholderText(tr("not set"));
        mStartScale = new QComboBox(page);
        mStartScale->setObjectName("gameStartScale");
        mStartScale->addItem(tr("Full"), "full");
        mStartScale->addItem(tr("Half (in the background)"), "half");
        mStartAt = new QComboBox(page);
        mStartAt->setObjectName("gameStartAt");
        mStartAt->addItem(tr("The camera's default"), "camera_default");
        mStartAt->addItem(tr("The camera's continue point"), "continue_point");
        mStartAt->addItem(tr("The camera's start controller"), "start");
        mStartWarnings = new QLabel(page);
        mStartWarnings->setObjectName("gameStartWarnings");
        mStartWarnings->setWordWrap(true);
        mStartWarnings->setStyleSheet("QLabel { color: rgb(240, 170, 40); }");
        form->addRow(tr("The game starts at"), mStartMode);
        form->addRow(tr("  level"), mStartLevel);
        form->addRow(tr("  path"), mStartPath);
        form->addRow(tr("  camera"), mStartCamera);
        form->addRow(tr("  Abe stands at x"), mStartX);
        form->addRow(tr("  and y"), mStartY);
        form->addRow(tr("  scale"), mStartScale);
        form->addRow(tr("  or at"), mStartAt);
        form->addRow(QString(), mStartWarnings);
        form->addRow(tr("Menu level"), mMenuLevel);
        form->addRow(tr("Credits level"), mCreditsLevel);
        form->addRow(tr("Abe greets on entering"), mEntryGreeting);
        mTabs->addTab(page, tr("Start and flow"));
        const auto onCombo = [this](QComboBox* c, const char* key)
        {
            const auto commit = [this, c, key]()
            {
                std::string error;
                if (!SetFlow(key, c->currentText().trimmed(), &error))
                {
                    emit Message(QString::fromStdString(error));
                    RebuildFlow();
                }
            };
            connect(c, QOverload<int>::of(&QComboBox::activated), this, commit);
            connect(c->lineEdit(), &QLineEdit::editingFinished, this, commit);
        };
        onCombo(mStartLevel, "start.level");
        const auto onData = [this](QComboBox* c, const char* key)
        {
            connect(c, QOverload<int>::of(&QComboBox::activated), this, [this, c, key]()
                {
                    std::string error;
                    if (!SetFlow(key, c->currentData().toString(), &error))
                    {
                        emit Message(QString::fromStdString(error));
                        RebuildFlow();
                    }
                });
        };
        onData(mStartMode, "start.mode");
        onData(mStartScale, "start.scale");
        onData(mStartAt, "start.at");
        for (const auto& [edit, key] : {std::pair<QLineEdit*, const char*>{mStartX, "start.x"}, {mStartY, "start.y"}})
        {
            connect(edit, &QLineEdit::editingFinished, this, [this, edit, key]()
                {
                    std::string error;
                    if (!mRebuilding && !SetFlow(key, edit->text(), &error))
                    {
                        emit Message(QString::fromStdString(error));
                        RebuildFlow();
                    }
                });
        }
        onCombo(mMenuLevel, "menu_level");
        onCombo(mCreditsLevel, "credits_level");
        onCombo(mEntryGreeting, "entry_greeting");
        connect(mStartPath, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int v)
            {
                std::string error;
                if (!mRebuilding)
                {
                    SetFlow("start.path", QString::number(v), &error);
                }
            });
        connect(mStartCamera, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int v)
            {
                std::string error;
                if (!mRebuilding)
                {
                    SetFlow("start.camera", QString::number(v), &error);
                }
            });
    }
    {
        auto [page, table] = makeTable("gameLevelSelectTable", {});
        mLevelSelect = table;
        mTabs->addTab(page, tr("Level select"));
        auto [page2, table2] = makeTable("gameDemosTable", {});
        mDemos = table2;
        mTabs->addTab(page2, tr("Demos"));
        auto [page3, table3] = makeTable("gameMovieSelectTable", {});
        mMovieSelect = table3;
        mTabs->addTab(page3, tr("Movie select"));
        for (const std::string name : {"level_select", "demos", "movie_select"})
        {
            QTableWidget* t = TableOf(name);
            const GameConfigRows::ListSpec& spec = GameConfigRows::SpecOf(name);
            t->setColumnCount(static_cast<int>(spec.mColumns.size()));
            QStringList headers;
            for (std::size_t i = 0; i < spec.mColumns.size(); ++i)
            {
                headers << tr(spec.mColumns[i].mTitle);
                if (spec.mColumns[i].mType == GameConfigRows::ListColumn::Level)
                {
                    t->setItemDelegateForColumn(static_cast<int>(i), new ChoiceDelegate(LevelChoicesFn(), false, t));
                }
            }
            t->setHorizontalHeaderLabels(headers);
        }
    }
    // Endings: one row each, and below the screens that follow a key press for the selected one
    {
        auto* page = new QWidget(mTabs);
        auto* l = new QVBoxLayout(page);
        l->addWidget(new QLabel(tr("The endings, in the order they are tried: the first whose condition holds is played."), page));
        auto [endingsPage, endings] = makeTable("gameEndingsTable", {});
        mEndings = endings;
        QStringList headers;
        for (int i = 0; i < GameConfigRows::EndingColumnCount(); ++i)
        {
            headers << GameConfigRows::EndingColumnTitle(i);
            mEndings->setHorizontalHeaderItem(i, nullptr);
        }
        mEndings->setColumnCount(GameConfigRows::EndingColumnCount());
        mEndings->setHorizontalHeaderLabels(headers);
        for (int i = 0; i < GameConfigRows::EndingColumnCount(); ++i)
        {
            mEndings->horizontalHeaderItem(i)->setToolTip(GameConfigRows::EndingColumnHelp(i));
        }
        mEndings->setItemDelegateForColumn(3, new ChoiceDelegate(LevelChoicesFn(), true, mEndings));
        for (int i = 8; i < 16; ++i)
        {
            mEndings->setItemDelegateForColumn(i, new ChoiceDelegate(QStringList{"yes", "no"}, true, mEndings));
        }
        mEndings->setItemDelegateForColumn(7, new ChoiceDelegate(QStringList{"yes", "no"}, true, mEndings));
        // Side by side: the endings (a name and what makes it play, the rest in a form for the selected one) and, beside them, the screens that follow each key press of that ending
        auto* splitter = new QSplitter(Qt::Horizontal, page);
        splitter->setObjectName("gameEndingsSplitter");
        auto* left = new QWidget(splitter);
        auto* leftLayout = new QVBoxLayout(left);
        leftLayout->setContentsMargins(0, 0, 0, 0);
        endingsPage->setMinimumHeight(170);
        leftLayout->addWidget(endingsPage, 3);
        // Only the name and the condition are columns; every other column of the row is a field of the form below (the same cells: an edit of the form is an edit of the cell)
        for (int i = 3; i < GameConfigRows::EndingColumnCount(); ++i)
        {
            mEndings->setColumnHidden(i, true);
        }
        auto* details = new QGroupBox(tr("Details of the selected ending"), left);
        details->setObjectName("gameEndingDetails");
        auto* form = new QFormLayout(details);
        static const char* const kLabels[] = {"First screen: level", "First screen: path", "First screen: camera", "Movies of the first screen (comma separated)", "Free all animations first",
            "Make Abe invincible", "Give infinite throwables", "Kill Abe", "Clear the restart tally", "Restore the tally", "Remove the pause menu", "Stop the gas", "Give Abe a throwable", "Switches turned off (comma separated)"};
        mEndingForm.assign(GameConfigRows::EndingColumnCount(), nullptr);
        for (int column = 3; column < GameConfigRows::EndingColumnCount(); ++column)
        {
            QWidget* editor = nullptr;
            const bool flag = column == 7 || (column >= 8 && column < 16);
            if (column == 3)
            {
                auto* combo = new QComboBox(details);
                combo->setEditable(true);
                editor = combo;
                connect(combo, &QComboBox::currentTextChanged, this, [this, column](const QString& text) { EndingFormEdited(column, text); });
            }
            else if (flag)
            {
                auto* combo = new QComboBox(details);
                combo->addItems({QString(), QStringLiteral("yes"), QStringLiteral("no")});
                editor = combo;
                connect(combo, &QComboBox::currentTextChanged, this, [this, column](const QString& text) { EndingFormEdited(column, text); });
            }
            else
            {
                auto* edit = new QLineEdit(details);
                editor = edit;
                connect(edit, &QLineEdit::editingFinished, this, [this, column, edit]() { EndingFormEdited(column, edit->text()); });
            }
            editor->setObjectName(QString("gameEndingField_%1").arg(column));
            editor->setToolTip(GameConfigRows::EndingColumnHelp(column));
            mEndingForm[static_cast<size_t>(column)] = editor;
            form->addRow(tr(kLabels[column - 3]), editor);
        }
        leftLayout->addWidget(details, 0);
        auto* right = new QWidget(splitter);
        auto* rightLayout = new QVBoxLayout(right);
        rightLayout->setContentsMargins(0, 0, 0, 0);
        rightLayout->addWidget(new QLabel(tr("Screens after each key press, for the selected ending:"), right));
        auto [stepsPage, steps] = makeTable("gameEndingStepsTable", {});
        mEndingSteps = steps;
        mEndingSteps->setColumnCount(GameConfigRows::StepColumnCount());
        QStringList stepHeaders;
        for (int i = 0; i < GameConfigRows::StepColumnCount(); ++i)
        {
            stepHeaders << GameConfigRows::StepColumnTitle(i);
        }
        mEndingSteps->setHorizontalHeaderLabels(stepHeaders);
        mEndingSteps->setItemDelegateForColumn(0, new ChoiceDelegate(LevelChoicesFn(), true, mEndingSteps));
        mEndingSteps->setItemDelegateForColumn(4, new ChoiceDelegate(QStringList{"yes", "no"}, true, mEndingSteps));

        rightLayout->addWidget(stepsPage, 1);
        splitter->setStretchFactor(0, 3);
        splitter->setStretchFactor(1, 2);
        l->addWidget(splitter, 1);
        connect(mEndings, &QTableWidget::currentCellChanged, this, [this](int row)
            {
                if (!mRebuilding && row != mSelectedEnding)
                {
                    SelectEnding(row);
                }
            });
        mTabs->addTab(page, tr("Endings"));
    }
    connect(this, &GameConfigPanel::Message, this, [this](const QString& text)
        {
            mStatus->setText(text);
        });
}

QStringList GameConfigPanel::LevelChoices() const
{
    return mLevelProvider ? mLevelProvider() : LevelList();
}

void GameConfigPanel::RefreshLevels()
{
    Rebuild();
}

// The columns of a table that hold a level
static std::vector<int> LevelColumnsOf(const std::string& table)
{
    if (table == "rules")
    {
        return {GameConfigRows::kLevel, GameConfigRows::kFrom};
    }
    if (table == "endings")
    {
        return {3};
    }
    if (table == "ending_steps")
    {
        return {0};
    }
    std::vector<int> out;
    const GameConfigRows::ListSpec& spec = GameConfigRows::SpecOf(table);
    for (std::size_t i = 0; i < spec.mColumns.size(); ++i)
    {
        if (spec.mColumns[i].mType == GameConfigRows::ListColumn::Level)
        {
            out.push_back(static_cast<int>(i));
        }
    }
    return out;
}

bool GameConfigPanel::CellHasUnknownLevel(const std::string& table, int row, int column) const
{
    const QTableWidget* t = TableOf(table);
    const auto cols = LevelColumnsOf(table);
    if (!t || std::find(cols.begin(), cols.end(), column) == cols.end() || !t->item(row, column))
    {
        return false;
    }
    const QString name = t->item(row, column)->text();
    return !name.isEmpty() && !LevelChoices().contains(name);
}

QStringList GameConfigPanel::StartWarnings() const
{
    if (!mDoc)
    {
        return QStringList();
    }
    GameConfigRows::StartFacts facts;
    const nlohmann::json effectiveStart = mDoc->EffectiveJson();
    const nlohmann::json& j = effectiveStart;
    if (mStartFacts && j.contains("start") && j["start"].is_object() && j["start"].contains("level") && j["start"]["level"].is_string())
    {
        facts = mStartFacts(j["start"]["level"].get<std::string>(), j["start"].value("path", 1), j["start"].value("camera", 1));
    }
    return GameConfigRows::StartWarnings(j, LevelChoices(), facts);
}

void GameConfigPanel::UpdateStartWarnings()
{
    mStartWarnings->setText(StartWarnings().join(QStringLiteral("\n")));
}

bool GameConfigPanel::FlowHasUnknownLevel(const std::string& key) const
{
    const QString name = FlowText(key);
    return !name.isEmpty() && (key == "start.level" || key == "menu_level" || key == "credits_level" || key == "entry_greeting") && !LevelChoices().contains(name);
}

QTableWidget* GameConfigPanel::TableOf(const std::string& table) const
{
    return table == "rules" ? mRules : (table == "level_select" ? mLevelSelect : (table == "demos" ? mDemos : (table == "movie_select" ? mMovieSelect : (table == "endings" ? mEndings : (table == "ending_steps" ? mEndingSteps : nullptr)))));
}

void GameConfigPanel::ShowPage(int page)
{
    if (mTabs && page >= 0 && page < mTabs->count())
    {
        mTabs->setCurrentIndex(page);
    }
}

QStringList GameConfigPanel::PageNames()
{
    return {QObject::tr("Switches"), QObject::tr("Story rules"), QObject::tr("Start and flow"), QObject::tr("Level select"), QObject::tr("Demos"), QObject::tr("Movie select"), QObject::tr("Endings")};
}

void GameConfigPanel::SetDocument(GameConfigDocument* doc)
{
    QObject::disconnect(mDocConnection);
    mDoc = doc;
    if (mDoc)
    {
        mDocConnection = connect(mDoc, &GameConfigDocument::Changed, this, [this]()
            {
                Rebuild();
            });
    }
    Rebuild();
}

void GameConfigPanel::Rebuild()
{
    mRebuilding = true;
    RebuildSwitches();
    const int keptRule = mRules ? mRules->currentRow() : -1;
    for (const char* t : {"rules", "level_select", "demos", "movie_select", "endings", "ending_steps"})
    {
        RebuildTable(t);
    }
    if (mRules && keptRule >= 0 && keptRule < mRules->rowCount())
    {
        mRules->setCurrentCell(keptRule, GameConfigRows::kRuleColumnCount); // (the selected rule stays selected after an edit)
    }
    RebuildFlow();
    mRebuilding = false;
    SyncEndingForm();
    UpdateBanner();
    if (mRuleSentence)
    {
        UpdateRuleSentence(TableOf("rules"), TableOf("rules")->currentRow());
        SyncRuleForm();
    }
    setEnabled(mDoc != nullptr);
}

void GameConfigPanel::RebuildSwitches()
{
    const QString keep = mSwitchList->currentItem() ? mSwitchList->currentItem()->text() : QString();
    mSwitchList->clear();
    if (mDoc)
    {
        for (const std::string& n : mDoc->SwitchNames())
        {
            mSwitchList->addItem(QString::fromStdString(n));
        }
        // the game's names the mod did not list: shown after the mod's own, not editable here
        const auto own = mDoc->SwitchNames();
        for (const std::string& n : mDoc->EffectiveSwitchNames())
        {
            if (std::find(own.begin(), own.end(), n) == own.end())
            {
                auto* item = new QListWidgetItem(QString::fromStdString(n) + tr("  (from the game)"), mSwitchList);
                item->setFlags(item->flags() & ~(Qt::ItemIsSelectable | Qt::ItemIsEnabled));
            }
        }
    }
    const auto found = mSwitchList->findItems(keep, Qt::MatchExactly);
    if (!found.isEmpty())
    {
        mSwitchList->setCurrentItem(found.first());
    }
    ShowUsages();
}

void GameConfigPanel::ShowUsages()
{
    mUsages->clear();
    if (mDoc && mSwitchList->currentItem())
    {
        for (const QString& u : UsagesOf(mSwitchList->currentItem()->text().toStdString()))
        {
            mUsages->addItem(u);
        }
    }
}

std::vector<QString> GameConfigPanel::UsagesOf(const std::string& name) const
{
    std::vector<QString> out = mDoc ? mDoc->UsagesIn(name) : std::vector<QString>();
    if (mHooks.mUsagesInPaths)
    {
        mHooks.mUsagesInPaths(name, &out);
        // closed files still have the name from the last save
        const std::string inFiles = mDoc ? mDoc->SavedNameOf(name) : std::string();
        if (!inFiles.empty() && inFiles != name)
        {
            mHooks.mUsagesInPaths(inFiles, &out);
        }
    }
    return out;
}

void GameConfigPanel::RebuildTable(const std::string& name)
{
    QTableWidget* table = TableOf(name);
    table->setRowCount(0);
    if (!mDoc)
    {
        return;
    }
    nlohmann::json copy = mDoc->EffectiveJson();
    const nlohmann::json* rows = ArrayOf(copy, name, false);
    if (!rows)
    {
        return;
    }
    table->setRowCount(static_cast<int>(rows->size()));
    int r = 0;
    for (const auto& row : *rows)
    {
        const std::vector<QString> cells = RowText(name, row);
        for (std::size_t c = 0; c < cells.size(); ++c)
        {
            auto* item = new QTableWidgetItem(cells[c]);
            table->setItem(r, static_cast<int>(c), item);
            if (name == "rules")
            {
                // A column the game does not read for this kind of rule is greyed and not edited (the value in the file is kept)
                const std::string kind = cells[GameConfigRows::kKind].toStdString();
                if (!GameConfigRows::RuleColumnUsed(kind, static_cast<int>(c)))
                {
                    item->setFlags(item->flags() & ~Qt::ItemIsEditable);
                    item->setForeground(QBrush(Qt::gray));
                    item->setToolTip(tr("The game does not read this for a %1 rule").arg(QString::fromStdString(kind)));
                }
            }
        }
        if (name == "rules")
        {
            auto* sentence = new QTableWidgetItem(GameConfigRows::RuleSentence(row));
            sentence->setFlags(sentence->flags() & ~Qt::ItemIsEditable);
            sentence->setToolTip(sentence->text()); // (a long sentence is cut by the column: the whole is here)
            table->setItem(r, GameConfigRows::kRuleColumnCount, sentence);
        }
        if (name == "rules" && table->item(r, GameConfigRows::kKind))
        {
            // The rule as one sentence: in the tooltip of its first cell, and in the line under the table for the selected rule
            table->item(r, GameConfigRows::kKind)->setToolTip(GameConfigRows::RuleSentence(row));
        }
        ++r;
    }
    if (name == "rules")
    {
        for (int c = 0; c < GameConfigRows::kRuleColumnCount; ++c)
        {
            table->horizontalHeaderItem(c)->setToolTip(GameConfigRows::RuleColumnHelp(c));
        }
        // Narrow columns, so the table fits the panel: short ones fit their text, the long text of the others is cut off and in the tooltip, and the effect takes what is left
        static const int widths[GameConfigRows::kRuleColumnCount] = {90, 118, 118, 44, 64, 62, 98, 98, 98, 98, 100};
        table->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
        table->setTextElideMode(Qt::ElideRight);
        for (int c = 0; c < GameConfigRows::kRuleColumnCount; ++c)
        {
            table->setColumnWidth(c, widths[c]);
        }
        table->horizontalHeader()->setSectionResizeMode(GameConfigRows::kEffect, QHeaderView::Stretch);
        for (int r = 0; r < table->rowCount(); ++r)
        {
            for (int c = 0; c < GameConfigRows::kRuleColumnCount; ++c)
            {
                if (QTableWidgetItem* item = table->item(r, c))
                {
                    const QString text = item->text();
                    item->setToolTip(c == GameConfigRows::kEffect ? (text.isEmpty() ? GameConfigRows::EffectHelp() : text + "\n\n" + GameConfigRows::EffectHelp()) : text);
                }
            }
        }
    }
    else
    {
        table->resizeColumnsToContents();
    }
    // A level that no level of the game or the mod has: kept as typed, in red
    {
        const QStringList known = LevelChoices();
        for (const int col : LevelColumnsOf(name))
        {
            for (int r = 0; r < table->rowCount(); ++r)
            {
                QTableWidgetItem* item = table->item(r, col);
                if (item && !item->text().isEmpty() && !known.contains(item->text()))
                {
                    item->setForeground(QColor(220, 60, 60));
                    item->setToolTip(tr("No level of the game or of the open mod has this name: the engine would make a level with no files. The name is kept."));
                }
            }
        }
    }
    if (name == "endings" && mSelectedEnding >= 0 && mSelectedEnding < table->rowCount())
    {
        table->setCurrentCell(mSelectedEnding, 0);
    }
}

std::vector<std::string> GameConfigPanel::SectionsOfTab(int index) const
{
    switch (index)
    {
        case 1:
            return {"rules"};
        case 2:
            return {"start", "entry_greeting", "backstory_movie", "menu_level", "credits_level"};
        case 3:
            return {"level_select"};
        case 4:
            return {"demos"};
        case 5:
            return {"movie_select"};
        case 6:
            return {"endings"};
        default:
            return {};
    }
}

void GameConfigPanel::UpdateBanner()
{
    if (!mMissing || !mTabs)
    {
        return;
    }
    const std::vector<std::string> keys = mDoc ? SectionsOfTab(mTabs->currentIndex()) : std::vector<std::string>();
    std::vector<std::string> inherited, own;
    for (const std::string& key : keys)
    {
        if (mDoc->SectionIsOwn(key))
        {
            own.push_back(key);
        }
        else if (mDoc->GameHasSection(key))
        {
            inherited.push_back(key);
        }
    }
    QStringList inheritedNames;
    for (const std::string& k : inherited)
    {
        inheritedNames << QString::fromStdString(k);
    }
    QString text;
    if (mDoc && mTabs->currentIndex() == 0)
    {
        text = tr("The game's switch names are inherited: they are listed after yours, cannot be renamed or removed here, and every rule and drop-down can use them. Your own names are added.");
    }
    else if (!inherited.empty() && own.empty())
    {
        text = tr("From the game: this page shows what the game does (read-only). Override it in this mod to change it; the mod's file then holds its own copy of %1.").arg(inheritedNames.join(", "));
    }
    else if (!inherited.empty())
    {
        text = tr("Part of this page is from the game (%1) and part is this mod's own; changing a field of an inherited part overrides it.").arg(inheritedNames.join(", "));
    }
    else if (!own.empty())
    {
        text = tr("This mod's own section: it replaces the game's (an empty one means none in the game). Remove the override to inherit the game's again.");
    }
    mMissing->setText(text);
    mMissing->setVisible(!text.isEmpty());
    mCopyGame->setVisible(!inherited.empty() && mTabs->currentIndex() != 0);
    mRemoveOverride->setVisible(!own.empty() && mTabs->currentIndex() != 0 && mTabs->currentIndex() != 2 ? true : (!own.empty() && mTabs->currentIndex() == 2));
    // an inherited page is a read-only look: a table page is disabled while its section is the game's; the flow page stays editable (a field overrides its own key)
    for (int i = 1; i < mTabs->count(); ++i)
    {
        const std::vector<std::string> pageKeys = SectionsOfTab(i);
        bool allInherited = !pageKeys.empty() && mDoc;
        for (const std::string& k : pageKeys)
        {
            allInherited = allInherited && mDoc && !mDoc->SectionIsOwn(k) && mDoc->GameHasSection(k);
        }
        mTabs->widget(i)->setEnabled(i == 2 || !allInherited);
    }
}

void GameConfigPanel::SelectEnding(int row)
{
    mSelectedEnding = row;
    const bool was = mRebuilding;
    mRebuilding = true;
    RebuildTable("ending_steps");
    mRebuilding = was;
    SyncEndingForm();
}

void GameConfigPanel::UpdateRuleSentence(QTableWidget* table, int row)
{
    QString text;
    if (mDoc && row >= 0 && row < table->rowCount())
    {
        const nlohmann::json effective = mDoc->EffectiveJson();
        const nlohmann::json& rules = effective.contains("rules") ? effective["rules"] : nlohmann::json::array();
        if (rules.is_array() && row < static_cast<int>(rules.size()))
        {
            text = tr("This rule: ") + GameConfigRows::RuleSentence(rules[static_cast<size_t>(row)]);
        }
    }
    mRuleSentence->setText(text.isEmpty() ? tr("Select a rule to edit it. Only the fields the game reads for its trigger are shown.") : text);
}

void GameConfigPanel::SelectRule(int row)
{
    if (mRules && row >= 0 && row < mRules->rowCount())
    {
        mRules->setCurrentCell(row, GameConfigRows::kRuleColumnCount);
    }
}

void GameConfigPanel::SyncRuleForm()
{
    if (mRuleForm.empty() || !mRules)
    {
        return;
    }
    const int row = mRules->currentRow();
    const bool valid = row >= 0 && row < mRules->rowCount() && mDoc;
    std::string kind;
    if (valid && mRules->item(row, GameConfigRows::kKind))
    {
        kind = mRules->item(row, GameConfigRows::kKind)->text().toStdString();
    }
    QStringList kept;
    for (int column = 0; column < GameConfigRows::kRuleColumnCount; ++column)
    {
        RuleField& f = mRuleForm[static_cast<size_t>(column)];
        const QString text = valid && mRules->item(row, column) ? mRules->item(row, column)->text() : QString();
        const QSignalBlocker block(f.mEditor);
        f.mEditor->setEnabled(valid && mDoc->ReadOnlyReason().empty());
        if (auto* combo = qobject_cast<QComboBox*>(f.mEditor))
        {
            combo->setCurrentText(text);
        }
        else if (auto* edit = qobject_cast<QLineEdit*>(f.mEditor))
        {
            edit->setText(text);
        }
        if (auto* add = f.mRow->findChild<QComboBox*>(QString("gameRuleAdd_%1").arg(column)))
        {
            const QSignalBlocker b2(add);
            add->clear();
            add->addItem(tr("+ switch"));
            if (mDoc)
            {
                for (const std::string& n : mDoc->EffectiveSwitchNames())
                {
                    add->addItem(QString::fromStdString(n));
                }
            }
        }
        if (column == GameConfigRows::kEffect)
        {
            auto* combo = qobject_cast<QComboBox*>(f.mEditor);
            const QSignalBlocker b3(combo);
            const QString keep = combo->currentText();
            combo->clear();
            combo->addItem(QString());
            if (kind == "on_door")
            {
                combo->addItems({QStringLiteral("door open"), QStringLiteral("door closed")});
            }
            else if (kind == "while_in" || kind == "while_going_to")
            {
                combo->addItems({QStringLiteral("give healing 200000"), QStringLiteral("give shrykull 32000")});
            }
            else if (kind == "on_camera")
            {
                combo->addItem(QStringLiteral("go <level> <path> <camera> <movie or -> <x> <y>"));
            }
            combo->setEditable(kind != "on_door");
            combo->setCurrentText(keep);
        }
        const bool used = !valid || GameConfigRows::RuleColumnUsed(kind, column);
        f.mLabel->setVisible(used);
        f.mRow->setVisible(used);
        if (valid && !used && !text.isEmpty())
        {
            kept << QString::fromLatin1(GameConfigRows::RuleColumnTitle(column).toLatin1());
        }
    }
    mRuleKept->setVisible(!kept.isEmpty());
    mRuleKept->setText(tr("Not used by the game for this trigger, kept in the file: %1.").arg(kept.join(", ")));
}

void GameConfigPanel::RuleFormEdited(int column, const QString& text)
{
    const int row = mRules ? mRules->currentRow() : -1;
    if (mRebuilding || row < 0 || row >= mRules->rowCount() || !mRules->item(row, column) || mRules->item(row, column)->text() == text)
    {
        return;
    }
    if (column == GameConfigRows::kKind)
    {
        // A new trigger needs what it reads: the cells of the row with the trigger changed and the fields it needs given a value if they are empty, as one edit
        std::vector<QString> cells;
        for (int c = 0; c < GameConfigRows::kRuleColumnCount; ++c)
        {
            cells.push_back(mRules->item(row, c) ? mRules->item(row, c)->text() : QString());
        }
        cells[GameConfigRows::kKind] = text;
        const std::string kind = text.toStdString();
        if (kind == "on_camera")
        {
            for (int c : {static_cast<int>(GameConfigRows::kPath), static_cast<int>(GameConfigRows::kCamera)})
            {
                if (cells[static_cast<size_t>(c)].isEmpty())
                {
                    cells[static_cast<size_t>(c)] = QStringLiteral("1");
                }
            }
        }
        if (kind == "on_door" && cells[GameConfigRows::kDoor].isEmpty())
        {
            cells[GameConfigRows::kDoor] = QStringLiteral("1");
        }
        nlohmann::json copy = mDoc->Json();
        const nlohmann::json* rules = ArrayOf(copy, "rules", false);
        nlohmann::json newRule;
        std::string error;
        if (rules && row < static_cast<int>(rules->size()) && GameConfigRows::RuleFromRow(cells, (*rules)[static_cast<size_t>(row)], mDoc->EffectiveSwitchNames(), newRule, error))
        {
            mDoc->Edit(tr("Change the trigger of rule %1 to %2").arg(row + 1).arg(text), [&](nlohmann::json& j)
                {
                    if (nlohmann::json* r = ArrayOf(j, "rules", false))
                    {
                        (*r)[static_cast<size_t>(row)] = newRule;
                    }
                });
        }
        else if (!error.empty())
        {
            emit Message(QString::fromStdString(error));
        }
        SyncRuleForm();
        return;
    }
    // the cell's own edit path validates and commits it (one undo step); a refused edit shows its message and the form goes back to the cell
    mRules->item(row, column)->setText(text);
    SyncRuleForm();
}

bool GameConfigPanel::DuplicateRule(int row, std::string* error)
{
    nlohmann::json copy = mDoc ? mDoc->Json() : nlohmann::json::object();
    const nlohmann::json* rows = mDoc ? ArrayOf(copy, "rules", false) : nullptr;
    if (!rows || row < 0 || row >= static_cast<int>(rows->size()))
    {
        Fail(error, "Select a rule first");
        return false;
    }
    return mDoc->Edit(tr("Duplicate rule %1").arg(row + 1), [&](nlohmann::json& j)
        {
            if (nlohmann::json* r = ArrayOf(j, "rules", false))
            {
                r->insert(r->begin() + row + 1, (*r)[static_cast<size_t>(row)]);
            }
        });
}

bool GameConfigPanel::MoveRule(int row, int delta, std::string* error)
{
    nlohmann::json copy = mDoc ? mDoc->Json() : nlohmann::json::object();
    const nlohmann::json* rows = mDoc ? ArrayOf(copy, "rules", false) : nullptr;
    if (!rows || row < 0 || row >= static_cast<int>(rows->size()) || row + delta < 0 || row + delta >= static_cast<int>(rows->size()))
    {
        Fail(error, "");
        return false;
    }
    return mDoc->Edit(tr("Move rule %1 %2").arg(row + 1).arg(delta < 0 ? tr("up") : tr("down")), [&](nlohmann::json& j)
        {
            if (nlohmann::json* r = ArrayOf(j, "rules", false))
            {
                std::swap((*r)[static_cast<size_t>(row)], (*r)[static_cast<size_t>(row + delta)]);
            }
        });
}

void GameConfigPanel::SyncEndingForm()
{
    if (!mEndings)
    {
        return;
    }
    const int row = mSelectedEnding >= 0 && mSelectedEnding < mEndings->rowCount() ? mSelectedEnding : mEndings->currentRow();
    for (int column = 3; column < static_cast<int>(mEndingForm.size()); ++column)
    {
        QWidget* w = mEndingForm[static_cast<size_t>(column)];
        if (!w)
        {
            continue;
        }
        const QSignalBlocker block(w);
        w->setEnabled(row >= 0 && row < mEndings->rowCount() && mDoc && mDoc->ReadOnlyReason().empty());
        const QString text = row >= 0 && row < mEndings->rowCount() && mEndings->item(row, column) ? mEndings->item(row, column)->text() : QString();
        if (auto* combo = qobject_cast<QComboBox*>(w))
        {
            combo->setCurrentText(text);
        }
        else if (auto* edit = qobject_cast<QLineEdit*>(w))
        {
            edit->setText(text);
        }
    }
}

void GameConfigPanel::EndingFormEdited(int column, const QString& text)
{
    const int row = mSelectedEnding >= 0 ? mSelectedEnding : mEndings->currentRow();
    if (mRebuilding || row < 0 || row >= mEndings->rowCount() || !mEndings->item(row, column) || mEndings->item(row, column)->text() == text)
    {
        return;
    }
    // the cell's own edit path commits it to the document (and may refuse it with a message)
    mEndings->item(row, column)->setText(text);
}

void GameConfigPanel::RebuildFlow()
{
    const QStringList known = LevelChoices();
    const auto setCombo = [&](QComboBox* c, const QString& text)
    {
        // the list as it is now (a level was made), the value as it is in the file (kept as typed; red when no level has the name)
        c->clear();
        c->addItem(QString());
        c->addItems(known);
        c->setCurrentText(text);
        const bool unknown = !text.isEmpty() && !known.contains(text);
        c->setStyleSheet(unknown ? QStringLiteral("QComboBox { color: rgb(220, 60, 60); }") : QString());
        c->setToolTip(unknown ? tr("No level of the game or of the open mod has this name: the engine would make a level with no files. The name is kept.") : QString());
    };
    nlohmann::json empty = nlohmann::json::object();
    const nlohmann::json effectiveJson = mDoc ? mDoc->EffectiveJson() : empty;
    const nlohmann::json& j = effectiveJson;
    const nlohmann::json start = j.contains("start") && j["start"].is_object() ? j["start"] : empty;
    setCombo(mStartLevel, Str(start, "level"));
    mStartPath->setValue(start.value("path", 0));
    mStartCamera->setValue(start.value("camera", 0));
    mStartMode->setCurrentIndex(std::max(0, mStartMode->findData(GameConfigRows::StartKeyText(j, "start.mode"))));
    mStartX->setText(GameConfigRows::StartKeyText(j, "start.x"));
    mStartY->setText(GameConfigRows::StartKeyText(j, "start.y"));
    mStartScale->setCurrentIndex(std::max(0, mStartScale->findData(GameConfigRows::StartKeyText(j, "start.scale"))));
    mStartAt->setCurrentIndex(std::max(0, mStartAt->findData(GameConfigRows::StartKeyText(j, "start.at"))));
    // (in the menu mode a position, a scale and "at" mean nothing)
    const bool isLevelStart = GameConfigRows::StartKeyText(j, "start.mode") == QLatin1String("level");
    for (QWidget* w : std::vector<QWidget*>{mStartX, mStartY, mStartScale, mStartAt})
    {
        w->setEnabled(isLevelStart);
    }
    setCombo(mMenuLevel, Str(j, "menu_level"));
    setCombo(mCreditsLevel, Str(j, "credits_level"));
    UpdateStartWarnings();
    setCombo(mEntryGreeting, j.contains("entry_greeting") && j["entry_greeting"].is_object() ? Str(j["entry_greeting"], "level") : QString());
}

bool GameConfigPanel::AddSwitch(const std::string& name, std::string* error)
{
    return mDoc && mDoc->AddSwitch(name, error);
}

bool GameConfigPanel::RenameSwitch(const std::string& from, const std::string& to, std::string* error)
{
    if (!mDoc)
    {
        return false;
    }
    if (!mDoc->RenameSwitch(from, to, error))
    {
        return false;
    }
    return true;
}

bool GameConfigPanel::DeleteSwitch(const std::string& name, std::string* error)
{
    if (!mDoc)
    {
        return false;
    }
    int inPaths = 0;
    if (mHooks.mUsagesInPaths)
    {
        inPaths = mHooks.mUsagesInPaths(name, nullptr);
        const std::string inFiles = mDoc->SavedNameOf(name);
        if (!inFiles.empty() && inFiles != name)
        {
            inPaths += mHooks.mUsagesInPaths(inFiles, nullptr);
        }
    }
    return mDoc->DeleteSwitch(name, inPaths > 0, error);
}

bool GameConfigPanel::AddRow(const std::string& table, std::string* error)
{
    if (!mDoc || !TableOf(table))
    {
        Fail(error, "No such table");
        return false;
    }
    if (table == "ending_steps" && mSelectedEnding < 0)
    {
        Fail(error, "Select an ending first");
        return false;
    }
    if (table != "ending_steps" && !mDoc->SectionIsOwn(table) && mDoc->GameHasSection(table))
    {
        mDoc->OverrideSections({table}); // a row added to an inherited section overrides it: the game's rows come first, then the new one
    }
    return mDoc->Edit(tr("Add a row to %1").arg(QString::fromStdString(table)), [&](nlohmann::json& j)
        {
            if (nlohmann::json* rows = ArrayOf(j, table, true))
            {
                rows->push_back(NewRow(table));
            }
        });
}

bool GameConfigPanel::DeleteRow(const std::string& table, int row, std::string* error)
{
    nlohmann::json copy = mDoc ? mDoc->Json() : nlohmann::json::object();
    const nlohmann::json* rows = mDoc && TableOf(table) ? ArrayOf(copy, table, false) : nullptr;
    if (!rows || row < 0 || row >= static_cast<int>(rows->size()))
    {
        Fail(error, "No such row");
        return false;
    }
    return mDoc->Edit(tr("Delete row %1 of %2").arg(row + 1).arg(QString::fromStdString(table)), [&](nlohmann::json& j)
        {
            if (nlohmann::json* r = ArrayOf(j, table, false))
            {
                r->erase(r->begin() + row);
            }
        });
}

bool GameConfigPanel::SetCell(const std::string& table, int row, int column, const QString& text, std::string* error)
{
    nlohmann::json copy = mDoc ? mDoc->Json() : nlohmann::json::object();
    const nlohmann::json* rows = mDoc && TableOf(table) ? ArrayOf(copy, table, false) : nullptr;
    if (!rows || row < 0 || row >= static_cast<int>(rows->size()))
    {
        Fail(error, "No such row");
        return false;
    }
    std::vector<QString> cells = RowText(table, (*rows)[static_cast<std::size_t>(row)]);
    if (column < 0 || column >= static_cast<int>(cells.size()))
    {
        Fail(error, "No such column");
        return false;
    }
    cells[static_cast<std::size_t>(column)] = text.trimmed();
    nlohmann::json newRow;
    std::string err;
    if (!FromRow(table, cells, (*rows)[static_cast<std::size_t>(row)], mDoc->EffectiveSwitchNames(), newRow, err))
    {
        Fail(error, err);
        Rebuild();
        return false;
    }
    return mDoc->Edit(tr("Change %1 row %2").arg(QString::fromStdString(table)).arg(row + 1), [&](nlohmann::json& j)
        {
            if (nlohmann::json* r = ArrayOf(j, table, false))
            {
                (*r)[static_cast<std::size_t>(row)] = newRow;
            }
        },
        reinterpret_cast<std::uintptr_t>(this) + static_cast<std::uintptr_t>(row * 64 + column));
}

std::vector<std::vector<QString>> GameConfigPanel::TableText(const std::string& name) const
{
    std::vector<std::vector<QString>> out;
    if (!mDoc)
    {
        return out;
    }
    nlohmann::json copy = mDoc->Json();
    const nlohmann::json* rows = ArrayOf(copy, name, false);
    if (!rows)
    {
        return out;
    }
    for (const auto& row : *rows)
    {
        out.push_back(RowText(name, row));
    }
    return out;
}

std::vector<std::vector<QString>> GameConfigPanel::ShownText(const std::string& name) const
{
    std::vector<std::vector<QString>> out;
    const QTableWidget* table = TableOf(name);
    for (int r = 0; table && r < table->rowCount(); ++r)
    {
        std::vector<QString> cells;
        const int columns = name == "rules" ? GameConfigRows::kRuleColumnCount : table->columnCount(); // (the rules table has one more, the sentence, which the document has no cell for)
        for (int c = 0; c < columns; ++c)
        {
            cells.push_back(table->item(r, c) ? table->item(r, c)->text() : QString());
        }
        out.push_back(std::move(cells));
    }
    return out;
}

const std::vector<std::string>& GameConfigPanel::FlowKeys()
{
    static const std::vector<std::string> keys = {"start.mode", "start.level", "start.path", "start.camera", "start.x", "start.y", "start.scale", "start.at", "menu_level", "credits_level", "entry_greeting"};
    return keys;
}

std::vector<QString> GameConfigPanel::ShownFlow() const
{
    return {mStartMode->currentData().toString(), mStartLevel->currentText(), QString::number(mStartPath->value()), QString::number(mStartCamera->value()), mStartX->text(), mStartY->text(), mStartScale->currentData().toString(), mStartAt->currentData().toString(), mMenuLevel->currentText(), mCreditsLevel->currentText(), mEntryGreeting->currentText()};
}


bool GameConfigPanel::SetFlow(const std::string& key, const QString& text, std::string* error)
{
    if (!mDoc)
    {
        return false;
    }
    {
        // a field of an inherited key overrides that key: the game's value is copied in first (its own undo step), then the field is changed
        const std::string top = key.substr(0, key.find('.'));
        if (!mDoc->SectionIsOwn(top) && mDoc->GameHasSection(top))
        {
            mDoc->OverrideSections({top});
        }
    }
    if (key.rfind("start.", 0) == 0 && !(key == "start.level" && text.trimmed().isEmpty()))
    {
        // the start form: the rows' own change of the start object (unknown keys of it are kept)
        std::string err;
        nlohmann::json dry = mDoc->Json();
        const QStringList levels = LevelChoices();
        std::string firstLevel = "mines";
        // (one copy: LevelNames() returns a new vector each call, and a find from the begin() of one to the end() of another ran off into freed memory)
        const std::vector<std::string> gameLevels = GameConfigDocument::LevelNames();
        for (const QString& l : levels)
        {
            if (!gameLevels.empty() && std::find(gameLevels.begin(), gameLevels.end(), l.toStdString()) == gameLevels.end())
            {
                firstLevel = l.toStdString(); // the first level of the mod
                break;
            }
        }
        const std::string menuLevel = dry.value("menu_level", std::string("menu"));
        if (!GameConfigRows::SetStartKey(dry, key, text, menuLevel, firstLevel, err))
        {
            Fail(error, err);
            return false;
        }
        return mDoc->Edit(tr("Change %1").arg(QString::fromStdString(key)), [&](nlohmann::json& j)
            {
                std::string ignored;
                GameConfigRows::SetStartKey(j, key, text, menuLevel, firstLevel, ignored);
            });
    }
    const bool isLevelKey = key == "start.level" || key == "menu_level" || key == "credits_level" || key == "entry_greeting";
    if (isLevelKey && !text.isEmpty() && !GameConfigRows::IsLevel(text))
    {
        Fail(error, "Not a level: " + text.toStdString());
        return false;
    }
    int number = 0;
    if ((key == "start.path" || key == "start.camera") && !GameConfigRows::ParseInt(text, number))
    {
        Fail(error, "A number is needed");
        return false;
    }
    return mDoc->Edit(tr("Change %1").arg(QString::fromStdString(key)), [&](nlohmann::json& j)
        {
            const std::string value = text.toStdString();
            if (key == "start.level" || key == "start.path" || key == "start.camera")
            {
                if (!j.contains("start") || !j["start"].is_object())
                {
                    j["start"] = nlohmann::json::object();
                }
                if (key == "start.level")
                {
                    if (value.empty())
                    {
                        j.erase("start");
                    }
                    else
                    {
                        j["start"]["level"] = value;
                    }
                }
                else
                {
                    j["start"][key == "start.path" ? "path" : "camera"] = number;
                }
            }
            else if (key == "entry_greeting")
            {
                if (value.empty())
                {
                    j.erase(key);
                }
                else
                {
                    j[key] = {{"level", value}};
                }
            }
            else if (value.empty())
            {
                j.erase(key);
            }
            else
            {
                j[key] = value;
            }
        });
}

bool GameConfigPanel::TableNeedsHorizontalScroll(const std::string& table) const
{
    const QTableWidget* t = TableOf(table);
    return t && t->horizontalScrollBar()->maximum() > 0;
}

QString GameConfigPanel::FlowText(const std::string& key) const
{
    if (!mDoc)
    {
        return QString();
    }
    if (key == "start.mode" || key == "start.x" || key == "start.y" || key == "start.scale" || key == "start.at")
    {
        return GameConfigRows::StartKeyText(mDoc->EffectiveJson(), key);
    }
    const nlohmann::json effectiveFlow = mDoc->EffectiveJson();
    const nlohmann::json& j = effectiveFlow;
    if (key == "start.level" || key == "start.path" || key == "start.camera")
    {
        if (!j.contains("start") || !j["start"].is_object())
        {
            return QString();
        }
        return key == "start.level" ? Str(j["start"], "level") : Num(j["start"], key == "start.path" ? "path" : "camera");
    }
    if (key == "entry_greeting")
    {
        return j.contains(key) && j[key].is_object() ? Str(j[key], "level") : QString();
    }
    return Str(j, key.c_str());
}
