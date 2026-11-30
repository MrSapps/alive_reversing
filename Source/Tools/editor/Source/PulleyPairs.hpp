#pragma once

#include "../../../relive_lib/ObjectInit/PulleyInit.hpp"
#include <map>
#include <vector>

class MapObjectBase;
class Model;

// Which pulley TLV each lift point of a path uses, by the game's own lookup (PulleyInit::Find, which AliveLibAE/LiftPoint.cpp calls), run for each lift point and kept until the model changes. Both ends know
// the other: a lift has a pulley (its wheel and rope tops), a pulley has the lifts that use it; a pulley no lift finds, and a lift whose column has pulleys but none that fits, are the warnings.
class PulleyPairs final
{
public:
    struct LiftEnd
    {
        bool mHasPulley = false;
        const MapObjectBase* mPulley = nullptr;
        PulleyInit::Found mFound;
        PulleyInit::Ropes mRopes;
        bool mPulleysInColumn = false; // there are pulleys in the lift's column of cameras (so one was expected)
    };

    static PulleyPairs Build(const Model& model);

    const LiftEnd* ForLift(const MapObjectBase* lift) const
    {
        const auto it = mLifts.find(lift);
        return it == mLifts.end() ? nullptr : &it->second;
    }
    // The lifts that use the pulley (empty: none does)
    std::vector<const MapObjectBase*> LiftsOf(const MapObjectBase* pulley) const
    {
        const auto it = mPulleys.find(pulley);
        return it == mPulleys.end() ? std::vector<const MapObjectBase*>() : it->second;
    }

private:
    std::map<const MapObjectBase*, LiftEnd> mLifts;
    std::map<const MapObjectBase*, std::vector<const MapObjectBase*>> mPulleys;
};
