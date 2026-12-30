#pragma once

#include "../../BotDriver.hpp"
#include "../Ask/AskDesk.hpp"
#include "../Planner/Profile.hpp"
#include "../World/Maps.hpp"
#include "../Planner/Order.hpp"
#include "HubDoors.hpp"
#include "../World/RoundAbout.hpp"
#include "Route.hpp"
#include "WayBack.hpp"
#include "Film.hpp"
#include "../Ask/BeastSurvey.hpp"
#include "../Ask/TrackSurvey.hpp"
#include <memory>
#include <string>
#include <vector>

namespace Bot
{
class NavGraph;
class MoveProbe;
struct World;
struct AbeState;
} // namespace Bot

// The script's bot: it reads the world, keeps the map of each path, gives the Oracle its turns and
// lets the Owner play the paths of the route (Route.hpp). Nothing here plays a path that is not on it.
namespace BotCore {

class Owner;
class WorldView;
class GamePort;

class Host final : public IBotDriver, public Bot::AskDesk
{
public:
    Host();
    ~Host() override;

    bool ProfileOk(const std::string& text, std::string& error) override;
    void Start(const std::string& profile) override;
    void Stop() override;
    bool TakeOrder(const std::string& text, std::string& error) override
    {
        return Order::Parse(text, mOrder, error);
    }
    void Turn(BaseMap& map, bool betweenFrames) override;
    void OnStuck(std::function<void(BaseMap&)> tell) override { mTellStuck = std::move(tell); }
    bool OracleTrying() override;
    State GetState() override;
    std::string Why() override;
    std::string Report() override;
    std::string ReportWithOracle() override;
    // The pads of the game as it was kept (Film.hpp): a script's "replay" plays it with no bot
    std::string InputsText() override { return mFilm.Text(); }
    const std::string& LogText() override;
    std::string Trace() override { return std::string(); }
    void StartTrace() override {}
    s32 Restores() override;
    s32 Deaths() override { return 0; }
    bool OnErrandBackTo(s32, s32) override { return false; }
    AbeNow Abe() override;
    void GoTo(s32, s32, bool) override {}
    void Do(const std::vector<std::string>&, u32) override {}
    bool PilotBusy() override { return false; }
    bool PilotDone() override { return true; }
    std::string PilotWhy() override { return std::string(); }
    bool NavDump(BaseMap& map, bool saves, std::string& text) override;
    bool ProbeMoves(BaseMap& map, bool betweenFrames, std::string& text) override;
    bool OracleClean(bool pass, std::string& why) override;
    AskStatus Ask(BaseMap& map, bool betweenFrames, const std::vector<std::string>& args, const std::string& oracleLine,
                  const std::function<std::string(const std::string&)>& loadFile, s32& step, std::string& out, std::string& error) override;

    // One line for the log, with the frame and where Abe is
    void Log(const std::string& text);

private:
    bool Saves() const { return mProfile.mEnding == Bot::Ending::eSaveAll; }
    void TakeTurn(BaseMap& map, bool betweenFrames);
    bool PlayPath(BaseMap& map);
    void EnterPath(BaseMap& map, const WorldView& view, const Route::Stop& stop);
    void LeavePath(BaseMap& map);
    void PutBack();
    std::string Report(const Owner& owner) const;
    bool IsOver(BaseMap& map, const WorldView& view);
    void End(const std::string& why);

    Bot::Profile mProfile;
    Order mOrder;
    State mState = State::eIdle;
    std::string mWhy;
    std::string mEnd; // the core's own report when it is done
    std::string mLog;
    std::function<void(BaseMap&)> mTellStuck;
    std::unique_ptr<Bot::World> mWorld;
    std::unique_ptr<Bot::AbeState> mAbe;
    Maps mMaps;
    Route mRoute;
    HubDoors mHubDoors;
    RoundAbout mRoundAbout;
    std::unique_ptr<GamePort> mPort;
    std::unique_ptr<Owner> mOwner;
    std::unique_ptr<Bot::MoveProbe> mProbe;
    WayBack mWayBack;
    Film mFilm;
    BeastSurvey mBeasts; // which rings a beast he takes over pulls, asked of the game where he stands on its screen
    TrackSurvey mSurvey; // where the rails take what goes on them, asked of the game where he stands by it
    u64 mTurn = 1; // of the game's loop
    Cell mCellBefore = -1; // where he was when the last line was asked for
    s32 mOwnerLevel = -1;
    s32 mOwnerPath = -1;
    s32 mDoneLevel = -1;
    s32 mDonePath = -1;
};

} // namespace BotCore
