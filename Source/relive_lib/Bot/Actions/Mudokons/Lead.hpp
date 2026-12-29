#pragma once

#include "../Action.hpp"
#include <set>

// Bring a Mudokon to a portal and leave it standing there: hello until it answers, follow me until it follows, to a chant cell until it stands by the
// portal (StandsBy). It is not chanted out: Rescue does that, from where the Mudokon already stands (so a lead that scared the birds is followed by a
// Go off the screen and back). The same line parts are Rescue's: LeadLine.
// May know: the Mudokon and the portal (WorldView), the words and keys (Line). About 50 lines (Lead.cpp).
namespace BotCore {

class Lead final : public Action
{
public:
    // stretch: the floor it is led along, where the Mudokon has to be to follow him (FloorsItIsLedOn; 0: not known)
    // gates: the switch facts that open what is shut on the Mudokon's way to the portal and kills nobody (a slam door)
    Lead(u32 mudId, u32 portalId, bool hello, s32 cost = kRoughCost, s32 stretch = 0, const Facts& gates = {}) : mMud(mudId), mPortal(portalId), mHello(hello), mCost(cost), mStretch(stretch), mGates(gates) {}

    Who WhoDoes() const override
    {
        return Who::Abe();
    }
    bool Destination(Place& place) const override
    {
        place = {PlaceKind::eChant, mPortal};
        return true;
    }
    Facts Preconditions() const override;
    Facts ExpectedResult() const override;
    Cell EndCell(const WorldView&, std::size_t) const override { return -1; } // (where the Mudokon follows to is the game's)
    Facts Leaves(const WorldView& view) const override;
    Lines InputToPerform(const WorldView& view) const override;
    std::size_t GaitsPerWay() const override;
    std::string WhyNoLine(const WorldView& view) const override;
    Facts Keeps(const WorldView&) const override;
    Facts Ends(const WorldView&) const override;
    s32 Cost(const Bot::NavGraph&) const override
    {
        return mCost;
    }
    std::string Text() const override;

    // The hello and the follow me (where it does not follow him yet), and the map's way to the cell in a gait: it comes after him
    static Line WithHim(const WorldView& view, u32 mud, Cell to, Bot::Gait gait, bool hello);
    // The same until the Mudokon stands by the portal
    static Line LeadLine(const WorldView& view, u32 mud, u32 portal, Cell to, Bot::Gait gait, bool hello);
    // The chant cells of the portal that have a way from where he stands, the nearest first
    static std::vector<Cell> CellsByWay(const WorldView& view, Place chant);
    // The pieces of floor the Mudokon has to be on already to be led to the portal (0: not known)
    static std::set<s32> FloorsItIsLedOn(const WorldView& view, const Mudokon& mud, const Portal& portal);
    static void Find(const WorldView& view, PossibleActions& offers);

private:
    u32 mMud;
    u32 mPortal;
    bool mHello; // else it follows him already: no hello
    s32 mCost;
    s32 mStretch;
    Facts mGates;
};

} // namespace BotCore
