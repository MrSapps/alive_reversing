#pragma once

#include "../Action.hpp"

// Turn a bomb (UXB) that is off on by hand, by the same keys as Defuse: whoever walks over it from then on is blown up (Ambush).
// May know: the bomb's place (View).
namespace BotCore {

class Arm final : public Action
{
public:
    explicit Arm(const Bomb& bomb) : mBomb(bomb) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Needs() const override { return {In(Who::Abe(), {PlaceKind::eBesideBomb, mBomb.mId})}; }
    Facts Changes() const override { return {Armed(mBomb.mId)}; }
    Lines Do(const View& view) const override;
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    std::string Text() const override { return "Arm bomb#" + std::to_string(mBomb.mId); }
    static void Find(const View& view, Offers& offers); // every one that is off

private:
    Bomb mBomb;
};

} // namespace BotCore
