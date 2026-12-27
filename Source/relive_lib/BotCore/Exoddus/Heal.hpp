#pragma once

#include "../Action.hpp"

// Heal the sick of one screen: with the healing power on him his chant sends a ring over the whole screen, and each sick Mudokon it meets is itself again (the
// game: Abe's chant, AbilityRing, Mudokon::VPossessed). A sick one hears no word, so whatever it is wanted for comes after this.
// May know: the Mudokons that are sick (View), the chant's key (Line).
namespace BotCore {

class Heal final : public Action
{
public:
    explicit Heal(const std::vector<u32>& sick) : mSick(sick) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Needs() const override { return {In(Who::Abe(), {PlaceKind::eHello, mSick.front()}), Heals()}; }
    Facts Changes() const override;
    // (the power is used up; where the story gives it again at once the game shows it)
    Facts Leaves(const View&) const override { return {Heals()}; }
    Lines Do(const View& view) const override;
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    std::string Text() const override { return "Heal the " + std::to_string(mSick.size()) + " sick with #" + std::to_string(mSick.front()); }
    static void Find(const View& view, Offers& offers); // the sick of each screen

private:
    std::vector<u32> mSick;
};

} // namespace BotCore
