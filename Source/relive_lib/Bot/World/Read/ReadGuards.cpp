#include "../GameViewHelpers.hpp"

namespace Bot {

// What the map says of the barriers of a path and the switches it sets for good, for the level's graph (LevelGraph::ShutBy): a barrier on the
// screen of a way out, over the same floor, is in the way to it; a set-on zone of a switch that nothing in the path sets back sets it for good.
void GameView::SummaryGuards(const NavInput& in, PathSummary& summary)
{
    std::set<s32> backs;
    for (const NavFeature& f : in.mFeatures)
    {
        if (f.mKind == FeatureKind::eSwitchZone && f.mA != 0)
        {
            backs.insert(f.mSwitch);
        }
    }
    for (const NavFeature& f : in.mFeatures)
    {
        if (f.mKind == FeatureKind::eSwitchZone && f.mA == 0 && f.mSwitch > 1 && f.mSwitch < 256 && backs.count(f.mSwitch) == 0 &&
            std::find(summary.mSets.begin(), summary.mSets.end(), f.mSwitch) == summary.mSets.end())
        {
            Goap::AddOnce(summary.mSetsForGood, f.mSwitch);
        }
    }
    if (in.mCamW <= 0 || in.mCamH <= 0)
    {
        return;
    }
    const auto screen = [&in](const NavFeature& f)
    { return std::make_pair((f.mX1 + f.mX2) / 2 / in.mCamW, (f.mY2 - 5) / in.mCamH); };
    for (const NavFeature& way : in.mFeatures)
    {
        const bool out = way.mDestPath >= 0 && (way.mKind == FeatureKind::eDoor || way.mKind == FeatureKind::ePathExit || way.mKind == FeatureKind::eLevelLoader);
        for (const NavFeature& wall : out ? in.mFeatures : NoneOf<NavFeature>())
        {
            if (wall.mKind == FeatureKind::eBarrier && wall.mSwitch > 1 && wall.mSwitch < 256 && screen(wall) == screen(way) && wall.mY1 <= way.mY2 && wall.mY2 >= way.mY1)
            {
                PathSummary::Guard guard;
                guard.mLevel = way.mDestLevel;
                guard.mPath = way.mDestPath;
                guard.mSwitch = wall.mSwitch;
                // (open while its switch is as it starts: shut by the other value)
                guard.mShutValue = wall.mStartClosed ? 0 : 1;
                summary.mGuards.push_back(guard);
            }
        }
    }
}

} // namespace Bot
