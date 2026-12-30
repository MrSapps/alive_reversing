#pragma once

#include "../GameSide.hpp"
#include "../GameView.hpp"

enum class SecurityDoorStates : s16;

// Exoddus' side of the reader (GameSide.hpp): its Abe, its words, its map rules and its pieces of the world, by AE's own enums.
// Its files include no header of Oddysee.
namespace Bot {

class AeSide final : public GameSide
{
public:
    BaseAliveGameObject* Abe() const override;
    Move ClassifyMotion(s16 motion) const override;
    Through ThroughOf(s16 motion) const override;
    bool ChantMotion(s16 motion) const override;
    bool PullsUpMotion(s16 motion) const override;
    bool LetsDownMotion(s16 motion) const override;
    // (nothing is ridden in Exoddus that he sits on: the mine car is a thing he is in)
    BaseAliveGameObject* Mount() const override
    {
        return nullptr;
    }
    bool MountStands(s32& x, s32& y) const override;
    void StandAbeIdle() const override;
    void CrouchAbe() const override;
    const char* DeathWithoutObject(s16 motion) const override;
    bool SligKnowsOfAbe(BaseAliveGameObject& slig) const override;
    bool GameEnds() const override;
    s32 SwitchOfTheEnd() const override { return -1; }
    s32 Rescued() const override;
    s32 Killed() const override;
    Word WordOf(s32 event) const override;
    s32 WordsSaid(Word (&events)[32]) const override;
    MudDoing MudAct(s32 motion) const override;
    MapRules Rules() const override;
    // (its TLV's stay-open time, and never none)
    s32 TrapDoorOpenFrames(s32 tlvStayOpenTime) const override
    {
        return tlvStayOpenTime > 1 ? tlvStayOpenTime : 1;
    }
    bool MudokonRunsIntoAPortal(const FP& absDx, const FP& absDy) const override;
    bool ScaresDoves(ReliveTypes type, const FP& absDx, const FP& absDy, const FP& scale, const FP& portalScale) const override;
    s32 CellsAHopIntoAPortal() const override;
    s32 CellsARunJumpIntoAPortal() const override;
    bool MudokonHearsSpeech(bool inCurrentCamera, bool deaf) const override;
    bool PullsALeverFrom(s32 x, s32 tlvLeft, s32 tlvRight, const FP& gridStep, bool facingLeft) const override;
    Placement::Game PlacementRules() const override;
    bool Hunts(BaseAliveGameObject& creature) const override;
    s32 ParamiteHunger(BaseAliveGameObject& paramite) const override;
    s32 AccountsForOnTheWayIn(BinaryPath&) const override { return 0; }
    const BaseAliveGameObject* WhomAChantTakes() const override;
    FlownAt Flown() const override; // (Ae/AeFliers.cpp)
    AirRoom AirRoomOf(bool fart) const override;
    bool MudokonsStopAtLowCeilings() const override { return false; }
    bool CountsTheMinesBehind() const override { return false; }
    s32 GlukkonJump() const override; // (Ae/AeGlukkons.cpp)
    HeldBody Held() const override; // (Ae/AeBodies.cpp)
    void Probe(GameNote& note) const override;
    SligDoing SligDoingOf(s16 motion) const override;
    SligSays SligSaysOf(s16 motion) const override;
    u32 SligGetHimKey() const override { return Btn::eSpeak4; }
    Talk TalkOf(const Guid& tlvGuid) const override; // (Ae/AeTalk.cpp)
    static Talk HowFar(::SecurityDoorStates state);
    s32 Carried() const override;
    bool CarriesMeat() const override;
    bool LetsGoOfAThrow() const override;
    bool HasShrykull() const override;
    s32 CellsAFollowerStopsFromHim() const override;
    // (every one that hears him: "all o' ya" stands up all of a screen, Mudokon's brains of work)
    s32 FollowAtOnce() const override
    {
        return 99;
    }
    bool ThingOf(const relive::Path_TLV& tlv, Entity& thing) const override;
    std::vector<KennelNow> KennelsAbout() const override; // (Ae/AeWorld.cpp)
    bool AStoneIsLeftByAKey() const override
    {
        return true;
    }
    bool JumpsOutOfARoll() const override
    {
        return false;
    }
    bool SlidesIntoAWell() const override
    {
        return true;
    }
    bool SleepingSlogsAreKeptByTheirNoise() const override
    {
        return true;
    }
    bool AGunKicksBack() const override
    {
        return true;
    }
    s32 GunKicksBackIn() const override; // (Ae/AeBodies.cpp)
    void ReadWorld(Reading& reading) const override;

    static void AddThoseWhoMayDress(World& world); // (Ae/AeNaked.cpp)
    // Which of the live Sligs out of a locker its entity number n stands for (-1: none, it is dead or not dressed yet). One of them dies, whichever: the first that stood for one is it no more
    static s32 OutOfTheLocker(s32 n, s32 most, s32 live) { return n >= most - live ? n - (most - live) : -1; }

private:
    // Exoddus' own pieces of the world (Ae/AeWorld.cpp, Ae/AeMudokons.cpp)
    static void ReadTheSligs(Reading& reading);
    static void ReadWhereAbeIsAndWhatHeHas(Reading& reading);
    static void ReadTheUxbs(Reading& reading);
    static void ReadTheSlogs(Reading& reading);
    static void ReadTheMudokons(Reading& reading);
    static void ReadTheMineCar(Reading& reading);
    static bool BeastTakesAKey(BaseAliveGameObject& beast); // (a Paramite or a Scrab: it stands, or hangs still in a web)
    static void ReadTheBeasts(Reading& reading); // (Ae/AeBeasts.cpp)
    static void ReadTheSpiritLocks(Reading& reading); // (Ae/AeLocks.cpp)
    static void ReadTheBrewMachines(Reading& reading); // (Ae/AeBrew.cpp)
    static void ReadTheFliers(Reading& reading); // (Ae/AeFliers.cpp)
    static void ReadTheNaked(Reading& reading); // (Ae/AeNaked.cpp)
    static bool IsALocker(const World& world, std::size_t entity); // (of trousers: a Slig of the bot's that is there once one has dressed)
    static void ReadWhoDressed(World& world, const std::vector<Guid>& cameFrom); // (the same; whose TLV each Slig of the world came from)
    static void ReadTheGlukkons(Reading& reading); // (Ae/AeGlukkons.cpp)
    static Talk VoiceLockTalk(const Guid& tlvGuid);
};

} // namespace Bot
