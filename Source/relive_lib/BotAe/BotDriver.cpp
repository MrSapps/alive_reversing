#include "../BotDriver.hpp"
#include "Bot.hpp"
#include "LineScript.hpp"
#include "../BaseMap.hpp"
#include "../Automation.hpp"
#include "../GameType.hpp"
#include "../logger.hpp"
#include "../LevelRegistry.hpp"

#include "../Engine.hpp"

namespace BotAe {

// The script runner's view of the bot (BotDriver.hpp)
class Driver final : public IBotDriver
{
public:
    bool ProfileOk(const std::string& text, std::string& error) override
    {
        Profile profile;
        return Profile::Parse(text, profile, error);
    }
    void Start(const std::string& text) override
    {
        Profile profile;
        std::string error;
        Profile::Parse(text, profile, error);
        mBot.Start(profile);
    }
    void Stop() override
    {
        mBot.Stop();
    }
    void Turn(BaseMap& map, bool betweenFrames) override
    {
        mBot.Turn(map, betweenFrames);
    }
    bool OracleTrying() override
    {
        return mBot.TheOracle().Trying();
    }
    State GetState() override
    {
        const BotState state = mBot.State();
        return state == BotState::eDone ? State::eDone : state == BotState::eStuck ? State::eStuck : state == BotState::eRunning ? State::eRunning : State::eIdle;
    }
    std::string Why() override
    {
        return mBot.Why();
    }
    std::string Report() override
    {
        return mBot.Report();
    }
    std::string ReportWithOracle() override
    {
        return mBot.Report() + mBot.TheOracle().ReportLine() + "\n";
    }
    std::string InputsText() override
    {
        return mBot.InputsText();
    }
    const std::string& LogText() override
    {
        return mBot.LogText();
    }
    std::string Trace() override
    {
        return mBot.Trace();
    }
    void StartTrace() override
    {
        mBot.StartTrace();
    }
    s32 Restores() override
    {
        return mBot.Restores();
    }
    s32 Deaths() override
    {
        return mBot.Deaths();
    }
    bool OnErrandBackTo(s32 level, s32 path) override
    {
        return mBot.OnErrandBackTo(level, path);
    }
    AbeNow Abe() override
    {
        const AbeState& abe = mBot.Abe();
        AbeNow now;
        now.mX = abe.mX;
        now.mY = abe.mY;
        now.mFrame = abe.mFrame;
        now.mMove = MoveName(abe.mMove);
        return now;
    }
    void GoTo(s32 x, s32 y, bool flag) override
    {
        mBot.GoTo(x, y, flag);
    }
    void Do(const std::vector<std::string>& args, u32 bits) override
    {
        const std::string& what = args[0];
        if (what == "wait")
        {
            mBot.Do(Prim::Wait(std::stoi(args[1]), bits));
        }
        else if (what == "move")
        {
            Gait gait = Gait::eWalk;
            if (args.size() > 2)
            {
                gait = args[2] == "run" ? Gait::eRun : args[2] == "sneak" ? Gait::eSneak : args[2] == "roll" ? Gait::eRoll : Gait::eWalk;
            }
            mBot.Do(Prim::MoveTo(std::stoi(args[1]), gait));
        }
        else if (what == "runroll")
        {
            mBot.Do(Prim::RunRoll(std::stoi(args[1]), std::stoi(args[2])));
        }
        else if (what == "face")
        {
            mBot.Do(Prim::Face(args[1] == "left"));
        }
        else if (what == "runjump")
        {
            mBot.Do(Prim::RunJump(std::stoi(args[1]), args[2] == "left"));
        }
        else if (what == "walkoff")
        {
            mBot.Do(Prim::WalkOff(args[1] == "left"));
        }
        else
        {
            mBot.Do(Prim::Press(bits, args.size() > 2 ? std::stoi(args[2]) : 12));
        }
    }
    bool PilotBusy() override
    {
        return mBot.PilotBusy();
    }
    bool PilotDone() override
    {
        return mBot.PilotResult() == PilotStatus::eDone;
    }
    std::string PilotWhy() override
    {
        return mBot.PilotWhy();
    }
    bool NavDump(BaseMap& map, bool saves, std::string& text) override
    {
        // (saves: as a run that saves Mudokons has them, NavInput::mSaves and the Domain's)
        NavInput input = GameView::BuildNavInput(map);
        input.mSaves = input.mSaves || saves;
        NavGraph graph;
        graph.Build(input);
        // And the planning problem made from it, as seen from where Abe is
        World world;
        GameView::ReadWorld(map, world);
        const AbeState abe = GameView::ReadAbe(map);
        // (the level's flags, as the bot has them: Bot's planning)
        world.mBarracks = abe.mLevel == static_cast<s32>(EReliveLevelIds::eBarracks) || abe.mLevel == static_cast<s32>(EReliveLevelIds::eBarracks_Ender);
        world.mBrewery = abe.mLevel == static_cast<s32>(EReliveLevelIds::eBrewery) || abe.mLevel == static_cast<s32>(EReliveLevelIds::eBrewery_Ender);
        world.mFeeco = abe.mLevel == static_cast<s32>(EReliveLevelIds::eFeeCoDepot) || abe.mLevel == static_cast<s32>(EReliveLevelIds::eFeeCoDepot_Ender);
        const Domain domain = Domain::Build(graph, world, graph.NodeAt(abe.mX, abe.mY, abe.mHalfScale, 8), nullptr, false, saves);
        std::string regions;
        for (std::size_t i = 0; i < graph.Nodes().size(); i++)
        {
            if (i == 0 || domain.mRegions[i] != domain.mRegions[i - 1] || graph.Nodes()[i].mLine != graph.Nodes()[i - 1].mLine)
            {
                regions += "region " + std::to_string(domain.mRegions[i] + 1) + " from " + std::to_string(graph.Nodes()[i].mX) + "," + std::to_string(graph.Nodes()[i].mY) + "\n";
            }
        }
        text = graph.Text() + regions + domain.Text();
        return true;
    }
    bool OracleClean(bool pass, std::string& why) override
    {
        const Oracle::Counters& c = mBot.TheOracle().Count();
        if (c.mAsks == 0 || c.mRestoreDiffs != 0 || c.mPredictionDiffs != 0 || (pass && mBot.TheOracle().Result().mVerdict != Verdict::ePass))
        {
            why = "the oracle: " + mBot.TheOracle().ReportLine();
            return false;
        }
        return true;
    }
    AskStatus Ask(BaseMap& map, bool betweenFrames, const std::vector<std::string>& args, const std::string& oracleLine,
                  const std::function<std::string(const std::string&)>& loadFile, s32& step, std::string& out, std::string& error) override
    {
        Oracle& oracle = mBot.TheOracle();
        if (step == 0 && !mRewindDone)
        {
            for (std::size_t i = 5; i < args.size(); i++)
            {
                if (args[i] == "load")
                {
                    step = 24;
                }
                else if (args[i].rfind("rewind=", 0) == 0)
                {
                    const std::string spec = args[i].substr(7);
                    const std::size_t colon = spec.find(':');
                    mRewindBack = std::stoi(spec.substr(0, colon));
                    mRewindAfter = colon == std::string::npos ? 0 : std::stoi(spec.substr(colon + 1));
                    step = 20;
                }
            }
            mRewindDone = step == 0;
        }
        if (step == 20)
        {
            if (!betweenFrames || !Checkpoint::CanSave(map))
            {
                return AskStatus::eWorking;
            }
            mRewindCk.Save(map);
            step = 21;
            return AskStatus::eWorking;
        }
        if (step == 21)
        {
            if (betweenFrames && sGnFrame >= mRewindCk.mFrame + static_cast<u32>(mRewindBack))
            {
                mRewindCk.Load(map);
                step = 22;
            }
            return AskStatus::eWorking;
        }
        if (step == 24)
        {
            if (!betweenFrames)
            {
                return AskStatus::eWorking;
            }
            mRewindCk.Load(map);
            mRewindAfter = 0;
            step = 22;
            return AskStatus::eWorking;
        }
        if (step == 22)
        {
            if (mRewindCk.Loading(map, betweenFrames))
            {
                return AskStatus::eWorking;
            }
            mRewindFrame = sGnFrame;
            step = 23;
            return AskStatus::eWorking;
        }
        if (step == 23)
        {
            if (sGnFrame < mRewindFrame + static_cast<u32>(mRewindAfter) || !betweenFrames)
            {
                return AskStatus::eWorking;
            }
            mRewindDone = true;
            step = 0;
        }
        if (step == 0)
        {
            if (!betweenFrames)
            {
                return AskStatus::eWorking;
            }
            ::BotAe::Ask ask;
            if (!LineScript::Parse(args[0] == "-" ? oracleLine : loadFile(args[0]), ask.mLine, error))
            {
                error = "bot_ask " + args[0] + ": " + error;
                return AskStatus::eFailed;
            }
            ask.mStarts.mFirst = std::stoi(args[1]);
            ask.mStarts.mLast = std::stoi(args[2]);
            ask.mStarts.mStep = std::stoi(args[3]);
            ask.mSafeAfter = 0;
            ask.mMaxTries = 1000000;
            for (std::size_t i = 5; i < args.size(); i++)
            {
                const std::string& a = args[i];
                if (a == "all")
                {
                    ask.mStarts.mAll = true;
                }
                else if (a == "play")
                {
                    ask.mPlay = true;
                }
                else if (a.rfind("rewind=", 0) == 0 || a == "load")
                {
                }
                else if (a == "save")
                {
                    mRewindCk.Save(map);
                }
                else if (a == "done=line")
                {
                    ask.mDone.mKind = Goal::Kind::eLineEnd;
                }
                else if (a.rfind("done=switch:", 0) == 0)
                {
                    ask.mDone.mKind = Goal::Kind::eSwitchSet;
                    ask.mDone.mSwitch = std::stoi(a.substr(12));
                }
                else if (a.rfind("done=rest:", 0) == 0)
                {
                    ask.mDone.mKind = Goal::Kind::eAtRest;
                    ask.mDone.mX = std::stoi(a.substr(10));
                }
                else if (a.rfind("safe=", 0) == 0)
                {
                    ask.mSafeAfter = std::stoi(a.substr(5));
                }
                else if (a.rfind("horizon=", 0) == 0)
                {
                    ask.mHorizon = std::stoi(a.substr(8));
                }
                else if (a.rfind("maxtries=", 0) == 0)
                {
                    ask.mMaxTries = std::stoi(a.substr(9));
                }
                else
                {
                    error = "bot_ask: not an option: " + a;
                    return AskStatus::eFailed;
                }
            }
            oracle.Begin(map, ask);
            step = 1;
        }
        // The bot's Update drives the oracle (nothing else of the bot runs meanwhile)
        if (oracle.Active())
        {
            return AskStatus::eWorking;
        }
        const Answer& answer = oracle.Result();
        std::string text;
        char buf[256] = {};
        for (const auto& t : answer.mTried)
        {
            const Answer::Stop* stop = nullptr;
            for (const Answer::Stop& s : answer.mStops)
            {
                if (s.mStart == t.first)
                {
                    stop = &s;
                }
            }
            snprintf(buf, sizeof(buf), "%d %s %d %d %d\n", t.first, t.second ? "PASS" : "FAIL", stop ? static_cast<s32>(stop->mKind) : 0, stop ? stop->mFrame : 0, stop ? static_cast<s32>(stop->mBy) : 0);
            text += buf;
        }
        snprintf(buf, sizeof(buf), "verdict %d start %d tried %zu wall_us %lld cant_ask_reason %d\n", static_cast<s32>(answer.mVerdict), answer.mStart, answer.mTried.size(), static_cast<long long>(answer.mWallUs), answer.mCantAskReason);
        text += buf;
        out = text;
        mRewindDone = false;
        LOG_INFO("[bot_ask] %s", buf);
        LOG_INFO("[bot_ask] %s", oracle.ReportLine().c_str());
        return AskStatus::eDone;
    }

private:
    Bot mBot;
    // bot_ask rewind=<n>[:<m>]: a checkpoint kept, the world run n frames on, put back, run m frames more, and then the ask (a rewind in front of it, as the bot's own)
    Checkpoint mRewindCk;
    s32 mRewindBack = 0;
    s32 mRewindAfter = 0;
    u32 mRewindFrame = 0;
    bool mRewindDone = false;
};

} // namespace BotAe

std::unique_ptr<IBotDriver> IBotDriver::MakeAe()
{
    return std::make_unique<BotAe::Driver>();
}
