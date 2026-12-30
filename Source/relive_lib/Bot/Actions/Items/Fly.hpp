#pragma once

#include "../Action.hpp"
#include "../../World/AirMap.hpp"

// What he does through the air in another body, from the chant to being himself again, as one line: the look-ahead plays all of it or none.
// His fart after a brew: let go, taken over with a chant (it takes his fart first, on whatever screen), flown to a thing and blown up there with the chant key.
// A flying Slig on his screen: taken over, flown to where its grenades reach a thing, to a lever or a lock he has no way to, or only blown up where it is.
// The way is the pilot's (FlyerPilot) over the path's air (AirWays); from which place about the thing it is hit, and whether he and the flyer live so long, is the game's
// answer: each place about it is a line of its own.
// May know: WorldView (brews, fliers, targets, levers), AirWays, the pilot. About 230 lines (Fly.cpp), what is offered 110 (FlyFind.cpp).
namespace BotCore {

class AirWays;

class Fly final : public Action
{
public:
    enum class Job : u8
    {
        eBlast, // (the fart) goes off by the thing
        eBomb,  // grenades at the thing
        ePull,  // a lever
        eSay,   // a lock's code
        eLetGo, // nothing but its end: it was in his way
    };
    // What it is about: the thing (eBlast, eBomb), or the lever (ePull, eSay) with its place as the target's
    struct Errand final
    {
        Job mJob = Job::eBlast;
        AirTarget mTarget;
        Lever mLever;
        bool mHimself = false; // (ePull) he has a way to it on foot too: dearer than that
        u32 mMachine = 0; // (eBlast) the brew machine he flies from beside it (0: he has a brew, and flies from where he is)
    };
    // flier: unused for a fart. gates: the switches that open the only way through the air
    Fly(const Errand& errand, const Flier& flier, const Facts& gates) : mErrand(errand), mFlier(flier), mGates(gates) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override;
    Facts ExpectedResult() const override;
    Facts ComesLater() const override;
    // Nothing hits a flying Slig before he lets it go: who does is named
    Facts Keeps(const WorldView&) const override { return IsFart() ? Facts() : Facts{FlyerWhole()}; }
    Lines InputToPerform(const WorldView& view) const override;
    std::string WhyNoLine(const WorldView& view) const override;
    s32 Cost(const Bot::NavGraph&) const override { return (mErrand.mHimself ? kTimesHisOwn : 1) * 2 * kRoughCost; } // (dearer than what he does on his own feet)
    std::string Text() const override;
    Tried WhatItTries() const override { return Tried::eCell; } // (from elsewhere the air may be open)
    bool IsAMatterOfWhen() const override { return true; }      // (a flying Slig goes its round, a Slig its beat)
    bool IsHeard() const override { return true; }
    u32 TakesSlig() const override { return mErrand.mTarget.mSlig ? mErrand.mTarget.mId : 0; } // (that one ends: its calm is no wish)
    static void Find(const WorldView& view, PossibleActions& offers);

private:
    static const s32 kTimesHisOwn = 4; // search: dearer than his own way to it
    static const s32 kOver = 22; // search: about the height over a floor at which a body hangs by what stands on it
    // A point about the thing, and the side it is faced from there (a grenade, a lever)
    struct Stand final
    {
        s32 mX = 0;
        s32 mY = 0;
        bool mLeft = false;
    };
    static std::vector<Stand> StandsFor(Job job);
    static void FindFarts(const WorldView& view, PossibleActions& offers);
    static void FindFor(const WorldView& view, const Flier& flier, PossibleActions& offers);
    static bool Leads(const AirWays& air, const Errand& errand, Facts& gates);
    static Errand OfALever(const WorldView& view, Job job, const Lever& lever);
    static AirPoint BeginsAt(const WorldView& view, const Flier& flier, bool fart, u32 machine);
    bool IsFart() const { return mErrand.mJob == Job::eBlast; }
    bool IsOfALever() const { return mErrand.mJob == Job::ePull || mErrand.mJob == Job::eSay; }
    Line WhatItDoesThere(const Stand& stand) const;
    Errand mErrand;
    Flier mFlier;
    Facts mGates;
};

} // namespace BotCore
