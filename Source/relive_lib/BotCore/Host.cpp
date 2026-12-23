#include "Host.hpp"
#include "GamePort.hpp"
#include "Owner.hpp"
#include "View.hpp"
#include "../Bot/Checkpoint.hpp"
#include "../Bot/GameView.hpp"
#include "../Bot/NavGraph.hpp"
#include "../Bot/World.hpp"
#include "../BaseMap.hpp"
#include "../logger.hpp"

namespace BotCore {

struct Host::PathMap
{
    s32 mLevel = 0;
    s32 mPath = 0;
    std::unique_ptr<Bot::NavGraph> mNav;
};

Host::Host() : mWorld(std::make_unique<Bot::World>()), mAbe(std::make_unique<Bot::AbeState>()) {}

Host::~Host() = default;

bool Host::ProfileOk(const std::string& text, std::string& error)
{
    Bot::Profile profile;
    return Bot::Profile::Parse(text, profile, error);
}

void Host::Start(const std::string& text)
{
    std::string error;
    Bot::Profile::Parse(text, mProfile, error);
    AllowAsking(!mProfile.mNoAsk);
    mState = State::eRunning;
    mWhy.clear();
    mEnd.clear();
    mOwner.reset();
    mPort.reset();
    mDoneLevel = -1;
    mDonePath = -1;
    Log("start profile " + mProfile.Text());
}

void Host::Stop()
{
    mState = State::eIdle;
    mOwner.reset();
    mPort.reset();
}

void Host::Log(const std::string& text)
{
    char head[96]; // packing: a line of the report
    snprintf(head, sizeof(head), "f=%u %d,%d ", mAbe->mFrame, mAbe->mX, mAbe->mY);
    mLog += head;
    mLog += text;
    mLog += "\n";
    LOG_INFO("[bot] %s%s", head, text.c_str());
}

const Bot::NavGraph& Host::MapOf(BaseMap& map, s32 level, s32 path)
{
    for (const PathMap& m : mMaps)
    {
        if (m.mLevel == level && m.mPath == path)
        {
            return *m.mNav;
        }
    }
    Bot::NavInput input = Bot::GameView::BuildNavInput(map, mProfile.mEnding == Bot::Ending::eSaveAll);
    input.mSaves = mProfile.mEnding == Bot::Ending::eSaveAll;
    PathMap made;
    made.mLevel = level;
    made.mPath = path;
    made.mNav = std::make_unique<Bot::NavGraph>();
    made.mNav->Build(input);
    Log("nav graph for " + Bot::GameView::LevelName(level) + " " + std::to_string(path) + ": " + std::to_string(made.mNav->Nodes().size()) + " cells, " + std::to_string(made.mNav->Edges().size()) + " edges");
    mMaps.push_back(std::move(made));
    return *mMaps.back().mNav;
}

// Thinking is free (as Bot::Turn): while the core has a question to put, the game does not take a turn; only a "can't ask now" waits for a frame.
void Host::Turn(BaseMap& map, bool betweenFrames)
{
    if (StepAsk(map, betweenFrames, nullptr))
    {
        return;
    }
    static const u32 kMaxQuestionsATurn = 2000; // search: a bound against a core that asks for ever without a frame passing: past it is a FAULT
    for (u32 asked = 0; asked < kMaxQuestionsATurn; asked++)
    {
        TakeNewAnswer();
        if (mState != State::eRunning || !PlayPath(map) || !betweenFrames || !AskWaiting() || StepAsk(map, betweenFrames, nullptr))
        {
            return;
        }
    }
    End("FAULT: more than " + std::to_string(kMaxQuestionsATurn) + " asks without a frame passing (asks so far " + std::to_string(Asks()) + ")");
}

// The run ends here, stuck, with the reason in the log and the report
void Host::End(const std::string& why)
{
    Log("[core] " + why);
    mWhy = "core: " + why;
    mState = State::eStuck;
    mOwner.reset();
}

// While the profile lists the path, the core plays it
bool Host::PlayPath(BaseMap& map)
{
    *mAbe = Bot::GameView::ReadAbe(map);
    s32 dest = -1;
    u32 only = 0;
    u32 sligId = 0;
    s32 sligCells = 0;
    const Bot::AbeState& abe = *mAbe;
    if (mProfile.mCoreIn.empty() || !abe.mValid || abe.mTransition || !Owner::Takes(mProfile, Bot::GameView::LevelName(abe.mLevel), abe.mPath, dest, only, sligId, sligCells) ||
        (mDoneLevel == abe.mLevel && mDonePath == abe.mPath))
    {
        if (mOwner && abe.mValid && (abe.mLevel != mOwnerLevel || abe.mPath != mOwnerPath))
        {
            mOwner.reset();
        }
        return mOwner != nullptr;
    }
    const Bot::NavGraph& nav = MapOf(map, abe.mLevel, abe.mPath);
    Bot::GameView::ReadWorld(map, *mWorld);
    const View view(*mWorld, abe, nav);
    const bool saves = mProfile.mEnding == Bot::Ending::eSaveAll;
    // The next path of the list is another game to it: what was planned and learned in the last one ends at the door
    if (mOwner && (mOwnerLevel != abe.mLevel || mOwnerPath != abe.mPath))
    {
        Log("[core] left " + Bot::GameView::LevelName(mOwnerLevel) + " " + std::to_string(mOwnerPath) + ": " + mOwner->Report(view));
        mOwner.reset();
        mPort.reset();
    }
    if (!mOwner)
    {
        mPort = std::make_unique<GamePort>(*this, [this](const std::string& text) { Log(text); }, *mWorld, abe.mPath);
        mOwner = std::make_unique<Owner>(*mPort);
        mOwnerLevel = abe.mLevel;
        mOwnerPath = abe.mPath;
        mOwner->Enter(view, dest, saves, only, sligId, sligCells);
        Log("[core] in " + Bot::GameView::LevelName(abe.mLevel) + " " + std::to_string(abe.mPath));
    }
    if (!RewindFault().empty())
    {
        End("FAULT: rewind: " + RewindFault());
        return true;
    }
    mPort->Turn(map, nav);
    switch (mOwner->Step(view))
    {
        case BotCore::Turn::eDone:
            Log("[core] done: " + mOwner->Report(view));
            mEnd = "core f=" + std::to_string(abe.mFrame) + " " + mOwner->Report(view);
            mDoneLevel = mOwnerLevel;
            mDonePath = mOwnerPath;
            mOwner.reset();
            mState = State::eDone;
            return false;
        case BotCore::Turn::eStuck:
            Log("[core] stuck: " + mOwner->TheRunner().Why() + " | " + mOwner->Report(view));
            mWhy = "core: " + mOwner->TheRunner().Why();
            mState = State::eStuck;
            mOwner.reset();
            return true;
        default:
            return true;
    }
}

bool Host::OracleTrying()
{
    return Trying();
}

IBotDriver::State Host::GetState()
{
    return mState;
}

std::string Host::Why()
{
    return mWhy;
}

std::string Host::Report()
{
    const char* state = mState == State::eDone ? "done" : mState == State::eStuck ? "stuck" : mState == State::eRunning ? "running" : "idle";
    std::string out = "bot f=" + std::to_string(mAbe->mFrame) + " " + Bot::GameView::LevelName(mAbe->mLevel) + "/" + std::to_string(mAbe->mPath) + "/" + std::to_string(mAbe->mCamera) +
                      " profile=" + mProfile.Text() + " state=" + state + (Trying() ? " in_a_try" : "") + " rescued=" + std::to_string(mWorld->mRescued) + " killed=" + std::to_string(mWorld->mKilled) + "\n";
    if (!mEnd.empty())
    {
        out += mEnd + "\n";
    }
    if (!mWhy.empty())
    {
        out += "why " + mWhy + "\n";
    }
    return out;
}

std::string Host::ReportWithOracle()
{
    return Report() + ReportLine() + "\n";
}

std::string Host::InputsText()
{
    return std::string();
}

std::string Host::LogText()
{
    return mLog;
}

std::string Host::Trace()
{
    return std::string();
}

void Host::StartTrace() {}

s32 Host::Restores()
{
    return AskDesk::Restores();
}

s32 Host::Deaths()
{
    return 0;
}

bool Host::OnErrandBackTo(s32, s32)
{
    return false;
}

IBotDriver::AbeNow Host::Abe()
{
    AbeNow now;
    now.mX = mAbe->mX;
    now.mY = mAbe->mY;
    now.mFrame = mAbe->mFrame;
    now.mMove = Bot::MoveName(mAbe->mMove);
    return now;
}

void Host::GoTo(s32, s32, bool) {}

void Host::Do(const std::vector<std::string>&, u32) {}

bool Host::PilotBusy()
{
    return false;
}

bool Host::PilotDone()
{
    return true;
}

std::string Host::PilotWhy()
{
    return std::string();
}

bool Host::NavDump(BaseMap& map, bool saves, std::string& text)
{
    Bot::NavInput input = Bot::GameView::BuildNavInput(map);
    input.mSaves = input.mSaves || saves;
    Bot::NavGraph graph;
    graph.Build(input);
    text = graph.Text();
    return true;
}

bool Host::OracleClean(bool pass, std::string& why)
{
    return Clean(pass, why);
}

IBotDriver::AskStatus Host::Ask(BaseMap&, bool, const std::vector<std::string>&, const std::string&, const std::function<std::string(const std::string&)>&, s32&, std::string&, std::string& error)
{
    error = "bot_ask needs the old bot (RELIVE_BOT_OLD=ON)";
    return AskStatus::eFailed;
}

} // namespace BotCore

std::unique_ptr<IBotDriver> IBotDriver::MakeAo()
{
    return std::make_unique<BotCore::Host>();
}
