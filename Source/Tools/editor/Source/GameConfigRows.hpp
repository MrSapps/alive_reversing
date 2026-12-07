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
    // The rule as one sentence ("when ... then ..."), and whether the game reads a column for a rule of this trigger (StoryConfig::Parse and its evaluators, StoryRules.cpp): on_arrive uses level, from,
    // when, unless, sets, clears; while_going_to and while_in: level, when, unless, sets, clears, abilities; on_camera: level, path, camera, when, unless and its go (sets, clears, abilities, door are not
    // applied: Abe.cpp:6999 takes only the go); on_door: level, door id, when, unless, sets, clears, door state (OnDoor)
    static QString RuleSentence(const nlohmann::json& rule);
    static bool RuleColumnUsed(const std::string& kind, int column);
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

    // The game's start (game_config.json "start", DATA_DRIVEN.md 13.15): the menu's own screens, or a new game in a level at a camera (optionally at x, y, half scale, at the camera's continue point or
    // start controller). The keys of the form: start.mode ("menu" or "level"), start.level, start.path, start.camera, start.x, start.y (empty: not set), start.scale ("full" or "half"), start.at
    // ("camera_default", "continue_point" or "start"). Keys of the start object the form has no field for are kept.
    static const std::vector<std::string>& StartKeys();
    static QString StartKeyText(const nlohmann::json& config, const std::string& key);
    // Changes one key of the config's start. `menuLevel`: what the mode "menu" sets the level to; `firstLevel`: the level "level" mode starts from when the level is the menu or credits. False and `error` if the text is wrong.
    static bool SetStartKey(nlohmann::json& config, const std::string& key, const QString& text, const std::string& menuLevel, const std::string& firstLevel, std::string& error);
    // What the editor knows about the start camera (read from the level's path file)
    struct StartFacts final
    {
        bool mKnown = false; // the path file was found and read
        bool mHasCamera = false;
        bool mHasContinuePoint = false;
        bool mHasStartController = false;
    };
    // The warnings the form shows under the start (the engine's behaviour in 13.15): a menu level with a position (ignored), x without y, a continue point or start controller the camera has not (the camera's
    // default is used), a camera the path has not, a level nobody has declared. `levels`: the names the level drop-down offers.
    static QStringList StartWarnings(const nlohmann::json& config, const QStringList& levels, const StartFacts& facts);

    static bool IsLevel(const QString& name);
    static bool ParseInt(const QString& text, int& out);
};
