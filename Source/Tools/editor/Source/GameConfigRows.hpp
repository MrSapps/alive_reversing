#pragma once

#include <QString>
#include <QStringList>
#include <string>
#include <vector>
#include "nlohmann/json.hpp"

// The rows of the game node's tables as text, and back: no widgets, so they can be tested alone. A row's cells are text a user types; a row is a JSON object of game_config.json. FromRow functions
// start from the row as it is now and change only the keys the cells stand for, so every key the editor has no column for is kept, and a row whose cells were not changed comes back equal.
class GameConfigRows
{
public:
    // The story rules: kind, level, from, path, camera, door id, when, unless, sets, clears, effect
    enum RuleColumn
    {
        kKind,
        kLevel,
        kFrom,
        kPath,
        kCamera,
        kDoor,
        kWhen,
        kUnless,
        kSets,
        kClears,
        kEffect,
        kRuleColumnCount
    };
    static const std::vector<std::string>& TriggerKinds();
    static QString RuleColumnTitle(int column);
    static std::vector<QString> RuleRowText(const nlohmann::json& rule);
    static bool RuleFromRow(const std::vector<QString>& cells, const nlohmann::json& base, const std::vector<std::string>& declared, nlohmann::json& out, std::string& error);
    // What the Effect column accepts, for its tooltip
    static QString EffectHelp();
    static QString RuleColumnHelp(int column);

    // The menus' lists
    struct ListColumn final
    {
        const char* mTitle;
        const char* mKey;
        enum Type
        {
            Text,
            Int,
            Level
        } mType;
    };
    struct ListSpec final
    {
        const char* mName;
        std::vector<ListColumn> mColumns;
    };
    static const ListSpec& SpecOf(const std::string& name);
    static std::vector<QString> ListRowText(const std::string& name, const nlohmann::json& row);
    static bool ListRowFromText(const std::string& name, const std::vector<QString>& cells, const nlohmann::json& base, nlohmann::json& out, std::string& error);

    // The endings (one row each) and the screens after a key press (`then`, one row each). In the cells a flag is "" (not in the file), "yes" or "no".
    static int EndingColumnCount();
    static QString EndingColumnTitle(int column);
    static QString EndingColumnHelp(int column);
    static std::vector<QString> EndingRowText(const nlohmann::json& ending);
    static bool EndingFromRow(const std::vector<QString>& cells, const nlohmann::json& base, const std::vector<std::string>& declared, nlohmann::json& out, std::string& error);
    static int StepColumnCount();
    static QString StepColumnTitle(int column);
    static std::vector<QString> StepRowText(const nlohmann::json& step);
    static bool StepFromRow(const std::vector<QString>& cells, const nlohmann::json& base, nlohmann::json& out, std::string& error);
    // A new row
    static nlohmann::json NewEnding();
    static nlohmann::json NewStep();

    static bool IsLevel(const QString& name);
    static bool ParseInt(const QString& text, int& out);
};
