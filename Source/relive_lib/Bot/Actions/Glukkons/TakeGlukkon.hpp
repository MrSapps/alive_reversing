#pragma once

#include "GlukkonErrand.hpp"

// He takes over a Glukkon with a chant from its screen: the game takes one before any Slig that is there (Abe::FindObjectToPossess), and the pad is its some 35 frames
// after that. From then on what is done is the Glukkon's (Who) until it is spent. One that is not there is called first (CallGlukkon).
// May know: the Glukkons (WorldView). About 40 lines (TakeGlukkon.cpp), LeaveGlukkon in the same file.
namespace BotCore {

class TakeGlukkon final : public Action
{
public:
    TakeGlukkon(const Glukkon& glukkon, const std::vector<u32>& others) : mGlukkon(glukkon), mOthers(others) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override { return {In(Who::Abe(), {PlaceKind::eSligScreen, mGlukkon.mId}), ItIsThere(mGlukkon.mId)}; }
    Facts ExpectedResult() const override { return {Holds(mGlukkon.mId), Fact{HoldsNobody().mKey, 0}, Changed(mGlukkon.StopperKey())}; }
    Facts Keeps(const WorldView&) const override; // (another taken in its place fails the try)
    Lines InputToPerform(const WorldView&) const override;
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    bool IsAMatterOfWhen() const override { return true; } // (it has to stay on his screen as long as the chant takes, and it runs for help from one)
    How DoneBy() const override { return How::eTake; }
    std::string Text() const override { return "Take over Glukkon#" + std::to_string(mGlukkon.mId); }
    static void Find(const WorldView& view, PossibleActions& offers);

private:
    Glukkon mGlukkon;
    std::vector<u32> mOthers;
};

// Himself again: the chant held is its end (Glukkon::Brain_3_PlayerControlled). A boss dies by himself once his film has been shown, and is not let go before that
class LeaveGlukkon final : public GlukkonErrand
{
public:
    explicit LeaveGlukkon(const Glukkon& glukkon) : GlukkonErrand(glukkon, {}) {}
    Facts Preconditions() const override;
    Facts ExpectedResult() const override { return Spent(); }
    Lines InputToPerform(const WorldView&) const override;
    bool EndsPossession() const override { return true; }
    std::string Text() const override { return "Leave " + Name(); }
    static void Find(const WorldView& view, PossibleActions& offers);
};

} // namespace BotCore
