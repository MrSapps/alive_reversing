#pragma once

#include "../GameViewHelpers.hpp"
#include "../GameSide.hpp"

// Oddysee's side of the reader (GameSide.hpp): its Abe, its words, its map rules and its pieces of the world, by AO's own enums.
namespace Bot {

class AoSide final : public GameSide
{
public:
    BaseAliveGameObject* Abe() const override
    {
        return AO::gAbe;
    }
    Move ClassifyMotion(s16 motion) const override;
    Through ThroughOf(s16 motion) const override;
    bool ChantMotion(s16 motion) const override;
    bool PullsUpMotion(s16 motion) const override
    {
        return motion == static_cast<s16>(AO::eAbeMotions::Motion_64_LedgeAscend);
    }
    bool LetsDownMotion(s16 motion) const override
    {
        return motion == static_cast<s16>(AO::eAbeMotions::Motion_65_LedgeDescend);
    }
    BaseAliveGameObject* Mount() const override
    {
        return AO::gElum && sControlledCharacter == AO::gElum ? AO::gElum : nullptr;
    }
    void StandAbeIdle() const override;
    void CrouchAbe() const override;
    const char* DeathWithoutObject(s16 motion) const override;
    bool SligKnowsOfAbe(BaseAliveGameObject& slig) const override;
    bool GameEnds() const override;
    s32 SwitchOfTheEnd() const override;
    s32 Rescued() const override
    {
        return AO::gRescuedMudokons;
    }
    s32 Killed() const override
    {
        return AO::gKilledMudokons;
    }
    Word WordOf(s32 event) const override;
    s32 WordsSaid(Word (&events)[32]) const override;
    MudDoing MudAct(s32 motion) const override;
    MapRules Rules() const override;
    // (AO's engine holds every one open 20 frames, whatever its TLV says: TrapDoor's constructor)
    s32 TrapDoorOpenFrames(s32) const override
    {
        return 20;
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
    s32 AccountsForOnTheWayIn(BinaryPath& path) const override;
    const BaseAliveGameObject* WhomAChantTakes() const override;
    BaseAliveGameObject* TheMount() const override;
    const BaseGameObject* WhatHoldsTheMount() const override;
    void Probe(GameNote& note) const override;
    SligDoing SligDoingOf(s16 motion) const override;
    SligSays SligSaysOf(s16 motion) const override;
    u32 SligGetHimKey() const override { return Btn::eSpeak3; } // (AO's Input.cpp makes the pad's third speak key its GameSpeak4)
    Talk TalkOf(const Guid& tlvGuid) const override;
    s32 Carried() const override;
    bool CarriesMeat() const override;
    bool LetsGoOfAThrow() const override;
    bool HasShrykull() const override;
    s32 FollowAtOnce() const override
    {
        return 1;
    }
    s32 CellsAFollowerStopsFromHim() const override;
    // (a Slog spawner is a hunter; what else Oddysee has is all in the reader's own list, Things.cpp)
    bool ThingOf(const relive::Path_TLV& tlv, Entity& thing) const override;
    std::vector<KennelNow> KennelsAbout() const override;
    bool AStoneIsLeftByAKey() const override
    {
        return false;
    }
    bool JumpsOutOfARoll() const override
    {
        return true;
    }
    bool SlidesIntoAWell() const override
    {
        return false; // (measured in the Scrabanian Temple's path 9: the way that ended in one was lost)
    }
    bool SleepingSlogsAreKeptByTheirNoise() const override
    {
        return false;
    }
    void ReadWorld(Reading& reading) const override;
};

} // namespace Bot
