#pragma once

#include <QString>
#include <QWidget>
#include <functional>
#include <string>
#include <vector>
#include "GameConfigRows.hpp"
#include "nlohmann/json.hpp"

class GameConfigDocument;
class QComboBox;
class QLineEdit;
class QLabel;
class QPushButton;
class QListWidget;
class QPlainTextEdit;
class QSpinBox;
class QTableWidget;
class QTabWidget;

// The editor of a mod's game_config.json (GameConfigDocument): tabs for the global switches, the story rules, where the game starts and which levels are its menu and credits, and the menus' lists
// (level select, demos, movie select) and the endings. Every change is an edit of the document (one undo step); the tables are rebuilt from the document when it changes, so an undo shows at once.
//
// Everything a click does is a public member that takes plain values (the automation calls the same ones): the cells of a table are edited by SetCell, which validates the text and says why when it
// refuses, and the cell goes back to what the document has.
class GameConfigPanel final : public QWidget
{
    Q_OBJECT
public:
    explicit GameConfigPanel(QWidget* parent = nullptr);

    void SetDocument(GameConfigDocument* doc);
    GameConfigDocument* Document() const
    {
        return mDoc;
    }

    // What the window does about the paths of the mod when a switch is renamed (the open tabs are changed as undo steps of their own) or asked about (the usages in the paths): set by the main window
    struct PathHooks final
    {
        // How many places in the mod's paths name the switch (open tabs as they are now, closed files as they are on disk), with a line per path for the usages list
        std::function<int(const std::string& name, std::vector<QString>* where)> mUsagesInPaths;
    };
    // The levels the level cells offer (the original 28 and the data's and the mod's levels): asked when a drop-down opens and when a table is shown. A level name that is not in it is accepted as typed
    // and shown in red (the engine would make it a level with no files), as an undeclared switch is.
    void SetLevelProvider(std::function<QStringList()> provider)
    {
        mLevelProvider = std::move(provider);
    }
    QStringList LevelChoices() const;
    std::function<QStringList()> LevelChoicesFn()
    {
        return [this]() { return LevelChoices(); };
    }
    // What the editor knows about the start camera (the window reads the level's path file): used for the warnings under the start form
    using StartFactsFn = std::function<GameConfigRows::StartFacts(const std::string& level, int path, int camera)>;
    void SetStartFactsProvider(StartFactsFn provider)
    {
        mStartFacts = std::move(provider);
    }
    // The warnings the start form shows (GameConfigRows::StartWarnings), one text each
    QStringList StartWarnings() const;
    // Whether a cell of a table (or a flow key) holds a level name that no level has: shown in red
    bool CellHasUnknownLevel(const std::string& table, int row, int column) const;
    bool FlowHasUnknownLevel(const std::string& key) const;
    // Shows the tables again (the levels changed)
    void RefreshLevels();
    void SetPathHooks(PathHooks hooks)
    {
        mHooks = std::move(hooks);
    }

    // The switches. Each returns false and sets `error` when it refuses.
    bool AddSwitch(const std::string& name, std::string* error);
    bool RenameSwitch(const std::string& from, const std::string& to, std::string* error);
    bool DeleteSwitch(const std::string& name, std::string* error);
    // Every use of the switch: the document's rules and endings, then the paths
    std::vector<QString> UsagesOf(const std::string& name) const;

    // The tables by name: "rules", "level_select", "demos", "movie_select", "endings", and "ending_steps" (the screens after a key press of the selected ending)
    bool AddRow(const std::string& table, std::string* error);
    bool DeleteRow(const std::string& table, int row, std::string* error);
    // Sets a cell by the text a user would type
    bool SetCell(const std::string& table, int row, int column, const QString& text, std::string* error);
    // The cell texts of a table, row by row (for tests and the automation)
    std::vector<std::vector<QString>> TableText(const std::string& table) const;
    // What the table widget shows (cell by cell): equal to TableText when the view follows the document
    std::vector<std::vector<QString>> ShownText(const std::string& table) const;
    // Whether the table's own horizontal scroll bar has something to scroll (the rules table is meant to fit the panel)
    bool TableNeedsHorizontalScroll(const std::string& table) const;
    // What the flow widgets show, in the order of FlowKeys()
    std::vector<QString> ShownFlow() const;
    static const std::vector<std::string>& FlowKeys();

    // The flow keys: "start.level", "start.path", "start.camera", "menu_level", "credits_level", "entry_greeting", "backstory_movie"
    bool SetFlow(const std::string& key, const QString& text, std::string* error);
    QString FlowText(const std::string& key) const;
    // The ending whose screens (`then`) the second endings table shows (-1: none)
    void SelectEnding(int row);
    void SelectRule(int row);
    void EndingFormEdited(int column, const QString& text);
    void SyncEndingForm();
    std::vector<std::string> SectionsOfTab(int index) const;
    void UpdateBanner();
    void UpdateRuleSentence(QTableWidget* table, int row);
    void SyncRuleForm();
    void RuleFormEdited(int column, const QString& text);
    // The rule list's buttons: a copy of the selected rule right after it, and the selected rule one place up or down (each one undo step)
    bool DuplicateRule(int row, std::string* error = nullptr);
    bool MoveRule(int row, int delta, std::string* error = nullptr);
    int SelectedEnding() const
    {
        return mSelectedEnding;
    }

signals:
    void Message(const QString& text);

private:
    void Rebuild();
    void RebuildSwitches();
    void RebuildTable(const std::string& table);
    void RebuildFlow();
    void ShowUsages();
    QTableWidget* TableOf(const std::string& table) const;
    nlohmann::json* ArrayOf(nlohmann::json& j, const std::string& table, bool create) const;

    GameConfigDocument* mDoc = nullptr;
    std::function<QStringList()> mLevelProvider;
    StartFactsFn mStartFacts;
    PathHooks mHooks;
    bool mRebuilding = false;

    QLabel* mMissing = nullptr;
    QPushButton* mCopyGame = nullptr;
    QPushButton* mRemoveOverride = nullptr;
    QLabel* mRuleSentence = nullptr;
    struct RuleField final
    {
        QWidget* mLabel = nullptr;
        QWidget* mEditor = nullptr; // the widget whose value is the cell (a combo or a line edit)
        QWidget* mRow = nullptr;    // what is shown or hidden for the trigger
    };
    std::vector<RuleField> mRuleForm; // by column of the rules table
    QLabel* mRuleKept = nullptr;
    QLabel* mStatus = nullptr;
    QTabWidget* mTabs = nullptr;
public:
    // The page (tab) of the panel that is shown: 0 Switches, 1 Story rules, 2 Start and flow, 3 Level select, 4 Demos, 5 Movie select, 6 Endings
    void ShowPage(int page);
    static QStringList PageNames();
private:
    QListWidget* mSwitchList = nullptr;
    QListWidget* mUsages = nullptr;
    QTableWidget* mRules = nullptr;
    QTableWidget* mLevelSelect = nullptr;
    QTableWidget* mDemos = nullptr;
    QTableWidget* mMovieSelect = nullptr;
    QComboBox* mStartLevel = nullptr;
    QComboBox* mStartMode = nullptr;
    QLineEdit* mStartX = nullptr;
    QLineEdit* mStartY = nullptr;
    QComboBox* mStartScale = nullptr;
    QComboBox* mStartAt = nullptr;
    QLabel* mStartWarnings = nullptr;
    void UpdateStartWarnings();
    QSpinBox* mStartPath = nullptr;
    QSpinBox* mStartCamera = nullptr;
    QComboBox* mMenuLevel = nullptr;
    QComboBox* mCreditsLevel = nullptr;
    QComboBox* mEntryGreeting = nullptr;
    QTableWidget* mEndings = nullptr;
    std::vector<QWidget*> mEndingForm; // the details form of the selected ending, by column of the endings table
    QTableWidget* mEndingSteps = nullptr;
    int mSelectedEnding = -1;
    QMetaObject::Connection mDocConnection;
};
