#pragma once

#include "AskPort.hpp"
#include <map>
#include <memory>

namespace Bot
{
class AskDesk;
struct AbeState;
class NavGraph;
struct World;
} // namespace Bot

// The core's meeting place with the game, one class for both hosts (the old bot's CoreTurn and BotCore::Host): the look-ahead through an AskDesk, the live game
// for an Until step, the log through the function it is given.
namespace BotCore {

class GamePort final : public AskPort
{
public:
    // world: what the port reads into when it looks at the game (copied). The game and the map from the start: there is no port that can not look
    GamePort(Bot::AskDesk& desk, const std::function<void(const std::string&)>& log, const Bot::World& world, const u64& turn, BaseMap& map, const Bot::NavGraph& nav);
    ~GamePort() override;
    // Each turn: the game and the map of the path it is in
    void Turn(BaseMap& map, const Bot::NavGraph& nav);

    u32 Put(const Bot::Ask& ask) override;
    const Bot::Answer* Get(u32 ticket) override;
    bool CanAsk() const override;
    std::function<bool()> Live(const Fact& fact) override;
    std::function<s32()> AbeCell() override;
    std::function<const BaseAliveGameObject*()> WhoBreaks(const Fact& fact) override;
    u64 StopperKey(ReliveTypes type, const Guid& id, const Guid& tlv) override;
    u64 HunterKey(const Guid& id) const;
    u64 LiftKey(const Guid& stop);
    s32 PredictionDiffs() const override;
    std::string Costs() const override;
    s32 RescuedCount() override;
    std::function<s32()> HeldCell() override;
    std::unique_ptr<WorldView> Look() override;
    void Probe(Bot::GameNote& note) override;
    s32 SwitchValue(s32 switchId) override;
    u32 Frame() const override;
    void Log(const std::string& text) override;

private:
    void Read();
    const Bot::AbeState& Abe();
    std::unique_ptr<Bot::AbeState> mAbe;
    u64 mAbeReadIn = 0;
    u32 mAbeReadFrame = 0;
    u64 mReadIn = 0; // the turn of the game's loop (Host::mTurn) the world was read in
    u32 mReadFrame = 0;
    Bot::AskDesk& mDesk;
    std::function<void(const std::string&)> mLog;
    BaseMap* mMap; // (never null, both)
    const Bot::NavGraph* mNav;
    std::unique_ptr<Bot::World> mWorld;
    const u64& mTurn;
};

} // namespace BotCore
