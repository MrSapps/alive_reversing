#pragma once

#include "Types.hpp"
#include <functional>
#include <memory>
#include <string>
#include <vector>

class BaseMap;

// What Automation (the script runner) asks of the bot, whichever game's bot it is: Bot::Driver (Oddysee, Bot/BotDriver.cpp) or
// BotAe::Driver (Exodus, BotAe/BotDriver.cpp). Plain types only: Automation knows nothing of either bot's namespace.
class IBotDriver
{
public:
    enum class State
    {
        eIdle,
        eRunning,
        eDone,
        eStuck,
    };
    enum class AskStatus
    {
        eWorking,
        eDone,
        eFailed,
    };
    struct AbeNow
    {
        s32 mX = 0;
        s32 mY = 0;
        u32 mFrame = 0;
        std::string mMove;
    };

    virtual ~IBotDriver() = default;

    // "bot <profile>": whether the text parses; Start also takes it
    virtual bool ProfileOk(const std::string& text, std::string& error) = 0;
    virtual void Start(const std::string& profile) = 0;
    virtual void Stop() = 0;
    // "bot_order <file>", before "bot": the text of a file that names what to do first on a path (BotCore/Order.hpp); false when it can not be taken
    // The table of the moves the game made on each path (bake_moves.py), for the map
    virtual bool TakeMoves(const std::string& /*text*/, std::string& error)
    {
        error = "this bot has no use for a table of moves";
        return false;
    }
    virtual bool TakeOrder(const std::string& /*text*/, std::string& error)
    {
        error = "this bot takes no order";
        return false;
    }
    // The bot acts on what the last frame left
    virtual void Turn(BaseMap& map, bool betweenFrames) = 0;
    // The frames of the tries the game is asked are not frames of the run
    virtual bool OracleTrying() = 0;

    virtual State GetState() = 0;
    virtual std::string Why() = 0;
    virtual std::string Report() = 0;
    virtual std::string ReportWithOracle() = 0;
    virtual std::string InputsText() = 0;
    virtual const std::string& LogText() = 0;
    virtual std::string Trace() = 0;
    virtual void StartTrace() = 0;
    virtual s32 Restores() = 0;
    virtual s32 Deaths() = 0;
    virtual bool OnErrandBackTo(s32 level, s32 path) = 0;
    virtual AbeNow Abe() = 0;

    virtual void GoTo(s32 x, s32 y, bool flag) = 0;
    // bot_do: args as the script gave them, `bits` = the buttons parsed from the argument the command takes them from
    virtual void Do(const std::vector<std::string>& args, u32 bits) = 0;
    virtual bool PilotBusy() = 0;
    virtual bool PilotDone() = 0;
    virtual std::string PilotWhy() = 0;

    virtual bool NavDump(BaseMap& map, bool saves, std::string& text) = 0;
    // Has the game do each move from each cell of this path once, a turn a call; true when it is over, with what came of them (Bot/World/MoveProbe.hpp)
    virtual bool ProbeMoves(BaseMap&, bool /*betweenFrames*/, std::string&) { return true; }
    // expect_oracle_clean
    virtual bool OracleClean(bool pass, std::string& why) = 0;
    // bot_ask: one call per frame until it is not eWorking. `step` is the command's progress (Automation's mStep)
    virtual AskStatus Ask(BaseMap& map, bool betweenFrames, const std::vector<std::string>& args, const std::string& oracleLine,
                          const std::function<std::string(const std::string&)>& loadFile, s32& step, std::string& out, std::string& error) = 0;

    static std::unique_ptr<IBotDriver> MakeAo(); // Bot/BotDriver.cpp
    static std::unique_ptr<IBotDriver> MakeAe(); // BotAe/BotDriver.cpp
};
