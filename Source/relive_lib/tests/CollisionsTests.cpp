#include "Collisions.hpp"
#include "CollisionRaycast.hpp"
#include <gtest/gtest.h>

// A trap door that opens clears its line, and who stands there without being carried (a Fleech) is on it still: a load looks for the line the next
// platform would get
TEST(Collisions, TheClearedLineOfAPlatformIsTheFirstFreeOne)
{
    std::vector<PathLine> floors(2);
    Collisions lines(floors);
    PathLine* first = lines.Add_Dynamic_Collision_Line(550, 200, 600, 200, eLineTypes::eDynamicCollision_32);
    PathLine* second = lines.Add_Dynamic_Collision_Line(600, 200, 650, 200, eLineTypes::eDynamicCollision_32);
    EXPECT_NE(lines.Free_Dynamic_Collision_Line(), first);
    EXPECT_NE(lines.Free_Dynamic_Collision_Line(), second);
    first->mRect = {};
    EXPECT_EQ(lines.Free_Dynamic_Collision_Line(), first);
    EXPECT_EQ(lines.Add_Dynamic_Collision_Line(700, 200, 750, 200, eLineTypes::eBackgroundDynamicCollision_36), first);
}
