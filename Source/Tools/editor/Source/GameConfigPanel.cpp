#include "GameConfigPanel.hpp"
#include "GameConfigDocument.hpp"
#include "Dialogs.hpp"
#include <QComboBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QRegularExpression>
#include <QPushButton>
#include <QSpinBox>
#include <QStyledItemDelegate>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QFormLayout>
#include <algorithm>

namespace
{
    // The rule triggers, in the order the engine documents them
    const std::vector<std::string>& TriggerKinds()
    {
        static const std::vector<std::string> kinds = {"on_arrive", "while_going_to", "while_in", "on_camera", "on_door"};
        return kinds;
    }

    // A cell that is chosen from a list: a drop-down in the cell
    class ChoiceDelegate final : public QStyledItemDelegate
    {
    public:
        ChoiceDelegate(QStringList choices, bool allowEmpty, QObject* parent)
            : QStyledItemDelegate(parent), mChoices(std::move(choices)), mAllowEmpty(allowEmpty)
        {
        }
        QWidget* createEditor(QWidget* parent, const QStyleOptionViewItem&, const QModelIndex&) const override
        {
            auto* combo = new QComboBox(parent);
            if (mAllowEmpty)
            {
                combo->addItem(QString());
            }
            combo->addItems(mChoices);
            return combo;
        }
        void setEditorData(QWidget* editor, const QModelIndex& index) const override
        {
            auto* combo = static_cast<QComboBox*>(editor);
            combo->setCurrentIndex(std::max(0, combo->findText(index.data(Qt::EditRole).toString())));
        }
        void setModelData(QWidget* editor, QAbstractItemModel* model, const QModelIndex& index) const override
        {
            model->setData(index, static_cast<QComboBox*>(editor)->currentText(), Qt::EditRole);
        }

    private:
        QStringList mChoices;
        bool mAllowEmpty;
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

    bool IsLevel(const QString& name)
    {
        const auto levels = GameConfigDocument::LevelNames();
        return std::find(levels.begin(), levels.end(), name.toStdString()) != levels.end();
    }

    bool ParseInt(const QString& text, int& out)
    {
        bool ok = false;
        out = text.trimmed().toInt(&ok);
        return ok;
    }

    // "a, 12, b" -> a switch list (a number is a level switch, a name must be a declared global switch)
    bool ParseSwitches(const QString& text, const std::vector<std::string>& declared, nlohmann::json& out, std::string& error)
    {
        out = nlohmann::json::array();
        for (const QString& part : text.split(QRegularExpression("[,;\\s]+"), Qt::SkipEmptyParts))
        {
            int number = 0;
            if (ParseInt(part, number))
            {
                if (number < 2 || number > 255)
                {
                    error = "A level switch is 2 to 255: " + part.toStdString();
                    return false;
                }
                out.push_back(number);
                continue;
            }
            if (std::find(declared.begin(), declared.end(), part.toStdString()) == declared.end())
            {
                error = "No global switch is declared with the name " + part.toStdString() + " (add it in the Switches tab)";
                return false;
            }
            out.push_back(part.toStdString());
        }
        return true;
    }

    QString SwitchesText(const nlohmann::json& j, const char* key)
    {
        QStringList parts;
        if (j.contains(key) && j[key].is_array())
        {
            for (const auto& v : j[key])
            {
                parts << (v.is_string() ? QString::fromStdString(v.get<std::string>()) : QString::number(v.get<int>()));
            }
        }
        return parts.join(", ");
    }

    QString Str(const nlohmann::json& j, const char* key)
    {
        return j.contains(key) && j[key].is_string() ? QString::fromStdString(j[key].get<std::string>()) : QString();
    }
    QString Num(const nlohmann::json& j, const char* key)
    {
        return j.contains(key) && j[key].is_number_integer() ? QString::number(j[key].get<int>()) : QString();
    }

    // The effect of a rule as one line: "give shrykull 60; go necrum 3 10 REWARD.DDV 2287 800; door open"
    QString EffectText(const nlohmann::json& r)
    {
        QStringList parts;
        if (r.contains("abilities") && r["abilities"].is_array())
        {
            for (const auto& a : r["abilities"])
            {
                QString p = "give " + Str(a, "name");
                if (a.contains("ring_frames"))
                {
                    p += " " + Num(a, "ring_frames");
                }
                parts << p;
            }
        }
        if (r.contains("go") && r["go"].is_object())
        {
            const auto& g = r["go"];
            const QString movie = Str(g, "movie");
            parts << QString("go %1 %2 %3 %4 %5 %6").arg(Str(g, "level"), Num(g, "path"), Num(g, "camera"), movie.isEmpty() ? QString("-") : movie, Num(g, "x"), Num(g, "y"));
        }
        if (r.contains("door") && r["door"].is_string())
        {
            parts << "door " + Str(r, "door");
        }
        return parts.join("; ");
    }

    bool ParseEffect(const QString& text, nlohmann::json& rule, std::string& error)
    {
        for (const QString& raw : text.split(';', Qt::SkipEmptyParts))
        {
            const QStringList t = raw.simplified().split(' ', Qt::SkipEmptyParts);
            if (t.isEmpty())
            {
                continue;
            }
            if (t[0] == "give" && t.size() >= 2)
            {
                nlohmann::json a = {{"name", t[1].toStdString()}};
                int ring = 0;
                if (t.size() >= 3 && ParseInt(t[2], ring))
                {
                    a["ring_frames"] = ring;
                }
                if (!rule.contains("abilities"))
                {
                    rule["abilities"] = nlohmann::json::array();
                }
                rule["abilities"].push_back(a);
            }
            else if (t[0] == "go" && t.size() == 7)
            {
                int p = 0, c = 0, x = 0, y = 0;
                if (!IsLevel(t[1]) || !ParseInt(t[2], p) || !ParseInt(t[3], c) || !ParseInt(t[5], x) || !ParseInt(t[6], y))
                {
                    error = "go needs: go <level> <path> <camera> <movie or -> <x> <y>";
                    return false;
                }
                nlohmann::json g = {{"level", t[1].toStdString()}, {"path", p}, {"camera", c}, {"x", x}, {"y", y}};
                if (t[4] != "-")
                {
                    g["movie"] = t[4].toStdString();
                }
                rule["go"] = g;
            }
            else if (t[0] == "door" && t.size() == 2 && (t[1] == "open" || t[1] == "closed"))
            {
                rule["door"] = t[1].toStdString();
            }
            else
            {
                error = "An effect is: give <ability> [frames]; go <level> <path> <camera> <movie or -> <x> <y>; door open|closed";
                return false;
            }
        }
        return true;
    }

    const char* const kRuleColumns[] = {"Trigger", "Level", "From", "Path", "Camera", "Door id", "When", "Unless", "Sets", "Clears", "Effect"};

    enum RuleColumn { kKind, kLevel, kFrom, kPath, kCamera, kDoor, kWhen, kUnless, kSets, kClears, kEffect, kRuleColumnCount };

    std::string KindOf(const nlohmann::json& r)
    {
        for (const std::string& k : TriggerKinds())
        {
            if (r.contains(k))
            {
                return k;
            }
        }
        return std::string();
    }

    std::vector<QString> RuleRowText(const nlohmann::json& r)
    {
        const std::string kind = KindOf(r);
        const nlohmann::json t = kind.empty() ? nlohmann::json::object() : r[kind];
        return {QString::fromStdString(kind), Str(t, "level"), Str(t, "from"), Num(t, "path"), Num(t, "camera"), Num(t, "door_id"), SwitchesText(r, "when"), SwitchesText(r, "unless"), SwitchesText(r, "sets"), SwitchesText(r, "clears"), EffectText(r)};
    }

    // A row's texts back into the rule `base`; false and an error text if a cell is wrong
    bool RuleFromRow(const std::vector<QString>& c, const nlohmann::json& base, const std::vector<std::string>& declared, nlohmann::json& out, std::string& error)
    {
        out = base.is_object() ? base : nlohmann::json::object();
        for (const std::string& k : TriggerKinds())
        {
            out.erase(k);
        }
        for (const char* k : {"when", "unless", "sets", "clears", "abilities", "go", "door"})
        {
            out.erase(k);
        }
        const std::string kind = c[kKind].toStdString();
        if (std::find(TriggerKinds().begin(), TriggerKinds().end(), kind) == TriggerKinds().end())
        {
            error = "The trigger is one of on_arrive, while_going_to, while_in, on_camera, on_door";
            return false;
        }
        if (!IsLevel(c[kLevel]))
        {
            error = "Not a level: " + c[kLevel].toStdString();
            return false;
        }
        nlohmann::json t = {{"level", c[kLevel].toStdString()}};
        if (kind == "on_arrive" && !c[kFrom].isEmpty())
        {
            if (!IsLevel(c[kFrom]))
            {
                error = "Not a level: " + c[kFrom].toStdString();
                return false;
            }
            t["from"] = c[kFrom].toStdString();
        }
        if (kind == "on_camera")
        {
            int p = 0, cam = 0;
            if (!ParseInt(c[kPath], p) || !ParseInt(c[kCamera], cam))
            {
                error = "An on_camera rule needs a path and a camera";
                return false;
            }
            t["path"] = p;
            t["camera"] = cam;
        }
        if (kind == "on_door")
        {
            int d = 0;
            if (!ParseInt(c[kDoor], d))
            {
                error = "An on_door rule needs a door id";
                return false;
            }
            t["door_id"] = d;
        }
        out[kind] = t;
        const std::pair<RuleColumn, const char*> lists[] = {{kWhen, "when"}, {kUnless, "unless"}, {kSets, "sets"}, {kClears, "clears"}};
        for (const auto& [col, key] : lists)
        {
            nlohmann::json list;
            if (!ParseSwitches(c[col], declared, list, error))
            {
                return false;
            }
            if (!list.empty())
            {
                out[key] = list;
            }
        }
        return ParseEffect(c[kEffect], out, error);
    }

    // The menus' lists
    struct ListColumn final
    {
        const char* mTitle;
        const char* mKey;
        enum Type { Text, Int, Level } mType;
    };
    struct ListSpec final
    {
        const char* mName;
        std::vector<ListColumn> mColumns;
    };
    const ListSpec& SpecOf(const std::string& name)
    {
        static const ListSpec levelSelect = {"level_select", {{"Name", "name", ListColumn::Text}, {"Level", "level", ListColumn::Level}, {"Path", "path", ListColumn::Int}, {"Camera", "camera", ListColumn::Int}, {"Start scale", "start_scale", ListColumn::Int}, {"Abe x", "abe_x", ListColumn::Int}, {"Abe y", "abe_y", ListColumn::Int}}};
        static const ListSpec demos = {"demos", {{"Name", "name", ListColumn::Text}, {"Level", "level", ListColumn::Level}, {"Path", "path", ListColumn::Int}, {"Camera", "camera", ListColumn::Int}, {"Demo id", "demo_id", ListColumn::Int}}};
        static const ListSpec movies = {"movie_select", {{"Name", "name", ListColumn::Text}, {"Movie", "movie", ListColumn::Text}}};
        return name == "level_select" ? levelSelect : (name == "demos" ? demos : movies);
    }
} // namespace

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
    mTabs = new QTabWidget(this);
    mTabs->setObjectName("gameTabs");
    layout->addWidget(mTabs, 1);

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
        const std::string name = std::string(objectName) == "gameRulesTable" ? "rules" : (std::string(objectName) == "gameLevelSelectTable" ? "level_select" : (std::string(objectName) == "gameDemosTable" ? "demos" : "movie_select"));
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
        for (const char* h : kRuleColumns)
        {
            headers << tr(h);
        }
        auto [page, table] = makeTable("gameRulesTable", headers);
        mRules = table;
        table->setItemDelegateForColumn(kKind, new ChoiceDelegate([]
            {
                QStringList kinds;
                for (const std::string& k : TriggerKinds())
                {
                    kinds << QString::fromStdString(k);
                }
                return kinds;
            }(), false, table));
        table->setItemDelegateForColumn(kLevel, new ChoiceDelegate(LevelList(), false, table));
        table->setItemDelegateForColumn(kFrom, new ChoiceDelegate(LevelList(), true, table));
        mTabs->addTab(page, tr("Story rules"));
    }
    // Flow
    {
        auto* page = new QWidget(mTabs);
        auto* form = new QFormLayout(page);
        const auto levelCombo = [&](const char* name, bool allowEmpty)
        {
            auto* c = new QComboBox(page);
            c->setObjectName(name);
            if (allowEmpty)
            {
                c->addItem(QString());
            }
            c->addItems(LevelList());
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
        form->addRow(tr("Game starts in level"), mStartLevel);
        form->addRow(tr("  path"), mStartPath);
        form->addRow(tr("  camera"), mStartCamera);
        form->addRow(tr("Menu level"), mMenuLevel);
        form->addRow(tr("Credits level"), mCreditsLevel);
        form->addRow(tr("Abe greets on entering"), mEntryGreeting);
        mTabs->addTab(page, tr("Start and flow"));
        const auto onCombo = [this](QComboBox* c, const char* key)
        {
            connect(c, QOverload<int>::of(&QComboBox::activated), this, [this, c, key]()
                {
                    std::string error;
                    if (!SetFlow(key, c->currentText(), &error))
                    {
                        emit Message(QString::fromStdString(error));
                    }
                });
        };
        onCombo(mStartLevel, "start.level");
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
            const ListSpec& spec = SpecOf(name);
            t->setColumnCount(static_cast<int>(spec.mColumns.size()));
            QStringList headers;
            for (std::size_t i = 0; i < spec.mColumns.size(); ++i)
            {
                headers << tr(spec.mColumns[i].mTitle);
                if (spec.mColumns[i].mType == ListColumn::Level)
                {
                    t->setItemDelegateForColumn(static_cast<int>(i), new ChoiceDelegate(LevelList(), false, t));
                }
            }
            t->setHorizontalHeaderLabels(headers);
        }
    }
    // Endings
    {
        auto* page = new QWidget(mTabs);
        auto* l = new QVBoxLayout(page);
        l->addWidget(new QLabel(tr("The endings, in the order they are tried, as JSON (see DATA_DRIVEN.md section 13)."), page));
        mEndings = new QPlainTextEdit(page);
        mEndings->setObjectName("gameEndingsText");
        l->addWidget(mEndings, 1);
        auto* apply = new QPushButton(tr("Apply endings"), page);
        apply->setObjectName("gameEndingsApply");
        l->addWidget(apply);
        connect(apply, &QPushButton::clicked, this, [this]()
            {
                std::string error;
                if (!SetEndings(mEndings->toPlainText(), &error))
                {
                    emit Message(QString::fromStdString(error));
                }
            });
        mTabs->addTab(page, tr("Endings"));
    }
    connect(this, &GameConfigPanel::Message, this, [this](const QString& text)
        {
            mStatus->setText(text);
        });
}

QTableWidget* GameConfigPanel::TableOf(const std::string& table) const
{
    return table == "rules" ? mRules : (table == "level_select" ? mLevelSelect : (table == "demos" ? mDemos : (table == "movie_select" ? mMovieSelect : nullptr)));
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
    for (const char* t : {"rules", "level_select", "demos", "movie_select"})
    {
        RebuildTable(t);
    }
    RebuildFlow();
    mEndings->setPlainText(mDoc && mDoc->Json().contains("endings") ? QString::fromStdString(mDoc->Json()["endings"].dump(2)) : QString());
    mRebuilding = false;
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
    if (!mDoc || !mDoc->Json().contains(name) || !mDoc->Json()[name].is_array())
    {
        return;
    }
    const auto& rows = mDoc->Json()[name];
    table->setRowCount(static_cast<int>(rows.size()));
    int r = 0;
    for (const auto& row : rows)
    {
        std::vector<QString> cells;
        if (name == "rules")
        {
            cells = RuleRowText(row);
        }
        else
        {
            for (const ListColumn& col : SpecOf(name).mColumns)
            {
                cells.push_back(col.mType == ListColumn::Int ? Num(row, col.mKey) : Str(row, col.mKey));
            }
        }
        for (std::size_t c = 0; c < cells.size(); ++c)
        {
            table->setItem(r, static_cast<int>(c), new QTableWidgetItem(cells[c]));
        }
        ++r;
    }
    table->resizeColumnsToContents();
}

void GameConfigPanel::RebuildFlow()
{
    const auto setCombo = [](QComboBox* c, const QString& text)
    {
        c->setCurrentIndex(std::max(0, c->findText(text)));
    };
    nlohmann::json empty = nlohmann::json::object();
    const nlohmann::json& j = mDoc ? mDoc->Json() : empty;
    const nlohmann::json start = j.contains("start") && j["start"].is_object() ? j["start"] : empty;
    setCombo(mStartLevel, Str(start, "level"));
    mStartPath->setValue(start.value("path", 0));
    mStartCamera->setValue(start.value("camera", 0));
    setCombo(mMenuLevel, Str(j, "menu_level"));
    setCombo(mCreditsLevel, Str(j, "credits_level"));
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

static void Fail(std::string* error, const std::string& text)
{
    if (error)
    {
        *error = text;
    }
}

bool GameConfigPanel::AddRow(const std::string& table, std::string* error)
{
    if (!mDoc || !TableOf(table))
    {
        Fail(error, "No such table");
        return false;
    }
    return mDoc->Edit(tr("Add a row to %1").arg(QString::fromStdString(table)), [&](nlohmann::json& j)
        {
            if (!j.contains(table) || !j[table].is_array())
            {
                j[table] = nlohmann::json::array();
            }
            if (table == "rules")
            {
                const auto levels = GameConfigDocument::LevelNames();
                j[table].push_back({{"on_arrive", {{"level", levels.empty() ? "mines" : levels.front()}}}});
            }
            else
            {
                nlohmann::json row = nlohmann::json::object();
                for (const ListColumn& col : SpecOf(table).mColumns)
                {
                    row[col.mKey] = col.mType == ListColumn::Int ? nlohmann::json(0) : nlohmann::json(col.mType == ListColumn::Level ? GameConfigDocument::LevelNames().front() : std::string());
                }
                j[table].push_back(row);
            }
        });
}

bool GameConfigPanel::DeleteRow(const std::string& table, int row, std::string* error)
{
    if (!mDoc || !TableOf(table) || !mDoc->Json().contains(table) || row < 0 || row >= static_cast<int>(mDoc->Json()[table].size()))
    {
        Fail(error, "No such row");
        return false;
    }
    return mDoc->Edit(tr("Delete row %1 of %2").arg(row + 1).arg(QString::fromStdString(table)), [&](nlohmann::json& j)
        {
            j[table].erase(j[table].begin() + row);
        });
}

bool GameConfigPanel::SetCell(const std::string& table, int row, int column, const QString& text, std::string* error)
{
    if (!mDoc || !TableOf(table) || !mDoc->Json().contains(table) || row < 0 || row >= static_cast<int>(mDoc->Json()[table].size()))
    {
        Fail(error, "No such row");
        return false;
    }
    std::vector<QString> cells = TableText(table).at(static_cast<std::size_t>(row));
    if (column < 0 || column >= static_cast<int>(cells.size()))
    {
        Fail(error, "No such column");
        return false;
    }
    cells[static_cast<std::size_t>(column)] = text.trimmed();
    nlohmann::json newRow;
    std::string err;
    const nlohmann::json& oldRow = mDoc->Json()[table][static_cast<std::size_t>(row)];
    if (table == "rules")
    {
        if (!RuleFromRow(cells, oldRow, mDoc->SwitchNames(), newRow, err))
        {
            Fail(error, err);
            Rebuild();
            return false;
        }
    }
    else
    {
        newRow = oldRow;
        const ListSpec& spec = SpecOf(table);
        for (std::size_t c = 0; c < spec.mColumns.size(); ++c)
        {
            const ListColumn& col = spec.mColumns[c];
            if (col.mType == ListColumn::Int)
            {
                int v = 0;
                if (!ParseInt(cells[c], v))
                {
                    Fail(error, std::string(col.mTitle) + " is a number");
                    Rebuild();
                    return false;
                }
                newRow[col.mKey] = v;
            }
            else if (col.mType == ListColumn::Level)
            {
                if (!IsLevel(cells[c]))
                {
                    Fail(error, "Not a level: " + cells[c].toStdString());
                    Rebuild();
                    return false;
                }
                newRow[col.mKey] = cells[c].toStdString();
            }
            else if (cells[c].isEmpty() && std::string(col.mKey) == "movie")
            {
                newRow[col.mKey] = "";
            }
            else
            {
                newRow[col.mKey] = cells[c].toStdString();
            }
        }
    }
    return mDoc->Edit(tr("Change %1 row %2").arg(QString::fromStdString(table)).arg(row + 1), [&](nlohmann::json& j)
        {
            j[table][static_cast<std::size_t>(row)] = newRow;
        },
        reinterpret_cast<std::uintptr_t>(this) + static_cast<std::uintptr_t>(row * 64 + column));
}

std::vector<std::vector<QString>> GameConfigPanel::TableText(const std::string& name) const
{
    std::vector<std::vector<QString>> out;
    if (!mDoc || !mDoc->Json().contains(name) || !mDoc->Json()[name].is_array())
    {
        return out;
    }
    for (const auto& row : mDoc->Json()[name])
    {
        std::vector<QString> cells;
        if (name == "rules")
        {
            cells = RuleRowText(row);
        }
        else
        {
            for (const ListColumn& col : SpecOf(name).mColumns)
            {
                cells.push_back(col.mType == ListColumn::Int ? Num(row, col.mKey) : Str(row, col.mKey));
            }
        }
        out.push_back(std::move(cells));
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
        for (int c = 0; c < table->columnCount(); ++c)
        {
            cells.push_back(table->item(r, c) ? table->item(r, c)->text() : QString());
        }
        out.push_back(std::move(cells));
    }
    return out;
}

const std::vector<std::string>& GameConfigPanel::FlowKeys()
{
    static const std::vector<std::string> keys = {"start.level", "start.path", "start.camera", "menu_level", "credits_level", "entry_greeting"};
    return keys;
}

std::vector<QString> GameConfigPanel::ShownFlow() const
{
    return {mStartLevel->currentText(), QString::number(mStartPath->value()), QString::number(mStartCamera->value()), mMenuLevel->currentText(), mCreditsLevel->currentText(), mEntryGreeting->currentText()};
}

QString GameConfigPanel::ShownEndings() const
{
    return mEndings->toPlainText();
}

bool GameConfigPanel::SetFlow(const std::string& key, const QString& text, std::string* error)
{
    if (!mDoc)
    {
        return false;
    }
    const bool isLevelKey = key == "start.level" || key == "menu_level" || key == "credits_level" || key == "entry_greeting";
    if (isLevelKey && !text.isEmpty() && !IsLevel(text))
    {
        Fail(error, "Not a level: " + text.toStdString());
        return false;
    }
    int number = 0;
    if ((key == "start.path" || key == "start.camera") && !ParseInt(text, number))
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

QString GameConfigPanel::FlowText(const std::string& key) const
{
    if (!mDoc)
    {
        return QString();
    }
    const nlohmann::json& j = mDoc->Json();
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

bool GameConfigPanel::SetEndings(const QString& jsonText, std::string* error)
{
    if (!mDoc)
    {
        return false;
    }
    const nlohmann::json parsed = nlohmann::json::parse(jsonText.toStdString(), nullptr, false);
    if (parsed.is_discarded() || !parsed.is_array())
    {
        Fail(error, "The endings are a JSON list");
        return false;
    }
    return mDoc->Edit(tr("Change the endings"), [&](nlohmann::json& j)
        {
            j["endings"] = parsed;
        });
}
