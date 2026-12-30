#include "Route.hpp"
#include <algorithm>

namespace BotCore {

static const s32 kAgainAtMost = 3; // search: another time the creatures of it stand elsewhere

void Route::Set(const std::vector<std::string>& parts, const std::vector<std::string>& whole)
{
    mParts = parts;
    mWhole = whole;
    mAt = 0;
    mAgain.clear();
}

Route::Stop Route::PartOf(const std::string& entry)
{
    Stop stop;
    stop.mPlays = true;
    const std::size_t plus = entry.find('+');
    const std::size_t arrow = entry.find('>');
    stop.mOnlyMud = plus == std::string::npos ? 0 : static_cast<u32>(std::stoul(entry.substr(plus + 1)));
    if (arrow != std::string::npos)
    {
        const std::string next = entry.substr(arrow + 1, plus == std::string::npos ? plus : plus - arrow - 1);
        const std::size_t slash = next.find('/');
        stop.mNextLevel = slash == std::string::npos ? "" : next.substr(0, slash);
        stop.mNextPath = std::stoi(slash == std::string::npos ? next : next.substr(slash + 1));
    }
    return stop;
}

bool Route::Again()
{
    if (!mParts.empty() || mAt == 0 || mAgain[mAt] >= kAgainAtMost)
    {
        return false;
    }
    mAgain[mAt]++;
    mAt--;
    return true;
}

bool Route::GoesRoundBy(const std::string& level, s32 path, s32 back)
{
    if (!mParts.empty() || mAt >= mWhole.size())
    {
        return false;
    }
    mWhole.insert(mWhole.begin() + static_cast<std::ptrdiff_t>(mAt) + 1, {level + "/" + std::to_string(path), level + "/" + std::to_string(back)});
    mAgain.clear(); // (by the places of the route)
    return true;
}

Route::Stop Route::In(const std::string& level, s32 path)
{
    const std::string here = level + "/" + std::to_string(path);
    const auto part = std::find_if(mParts.begin(), mParts.end(), [&here](const std::string& entry) { return entry.substr(0, entry.find_first_of(">+")) == here; });
    if (part != mParts.end())
    {
        return PartOf(*part);
    }
    const auto at = mParts.empty() ? std::find(mWhole.begin() + static_cast<std::ptrdiff_t>(std::min(mAt, mWhole.size())), mWhole.end(), here) : mWhole.end();
    if (at == mWhole.end())
    {
        return {};
    }
    mAt = static_cast<std::size_t>(at - mWhole.begin());
    Stop stop = at + 1 == mWhole.end() ? PartOf(here) : PartOf(here + ">" + *(at + 1));
    if (mWhole.end() - at > 2)
    {
        const Stop next = PartOf(*(at + 1) + ">" + *(at + 2));
        stop.mAfterLevel = next.mNextLevel;
        stop.mAfterPath = next.mNextPath;
    }
    return stop;
}

} // namespace BotCore
