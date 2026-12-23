#include "LinkRoute.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <gtest/gtest.h>

using LinkRoute::Polyline;

static bool Clear(const Polyline& line, const std::vector<QRectF>& obstacles)
{
    for (const QRectF& o : obstacles)
    {
        if (LinkRoute::Crosses(line, o))
        {
            return false;
        }
    }
    return true;
}

TEST(LinkRoute, AFreeWayIsAStraightLineFromEdgeToEdge)
{
    const QRectF a(0, 0, 20, 20);
    const QRectF b(200, 0, 20, 20);
    const Polyline line = LinkRoute::Auto(a, b, {QRectF(100, 100, 30, 30)}, 0, 1);
    ASSERT_EQ(line.size(), 2u);
    EXPECT_NEAR(line.front().x(), 20.0, 0.01);
    EXPECT_NEAR(line.back().x(), 200.0, 0.01);
}

TEST(LinkRoute, AnObjectInTheWayIsGoneAroundWithHorizontalAndVerticalParts)
{
    const QRectF a(0, 100, 20, 20);
    const QRectF b(300, 100, 20, 20);
    const std::vector<QRectF> obstacles = {QRectF(130, 60, 40, 100)};
    const Polyline line = LinkRoute::Auto(a, b, obstacles, 0, 1);
    ASSERT_GT(line.size(), 2u);
    EXPECT_TRUE(Clear(line, obstacles)) << "the route goes through the object";
    for (size_t i = 1; i < line.size(); ++i)
    {
        const bool horizontal = std::abs(line[i].y() - line[i - 1].y()) < 0.01;
        const bool vertical = std::abs(line[i].x() - line[i - 1].x()) < 0.01;
        EXPECT_TRUE(horizontal || vertical) << "part " << i << " is not horizontal or vertical";
    }
    // The same input, the same route
    EXPECT_EQ(LinkRoute::Auto(a, b, obstacles, 0, 1), line);
}

TEST(LinkRoute, TheEndObjectsAreNotObstaclesAndAWallOfObjectsStillGivesALine)
{
    const QRectF a(0, 0, 20, 20);
    const QRectF b(100, 0, 20, 20);
    // an object that overlaps the end it touches does not block the way out
    const Polyline line = LinkRoute::Auto(a, b, {QRectF(-5, -5, 30, 30)}, 0, 1);
    EXPECT_EQ(line.size(), 2u);
    // a wall with no gap in the region: the route may be the straight line (never empty)
    std::vector<QRectF> wall;
    for (int i = -20; i < 40; ++i)
    {
        wall.push_back(QRectF(50, i * 30, 10, 30));
    }
    EXPECT_GE(LinkRoute::Auto(a, b, wall, 0, 1).size(), 2u);
}

TEST(LinkRoute, ParallelLinksBetweenTheSameObjectsDoNotLieOnEachOther)
{
    const QRectF a(0, 0, 40, 40);
    const QRectF b(200, 0, 40, 40);
    const Polyline l0 = LinkRoute::Auto(a, b, {}, 0, 3);
    const Polyline l1 = LinkRoute::Auto(a, b, {}, 1, 3);
    const Polyline l2 = LinkRoute::Auto(a, b, {}, 2, 3);
    EXPECT_NE(l0, l1);
    EXPECT_NE(l1, l2);
    EXPECT_GT(std::abs(l0.front().y() - l2.front().y()), 10.0);
}

TEST(LinkRoute, ALabelGoesWhereNoOtherLabelObjectOrLineIs)
{
    const Polyline own{{0, 0}, {200, 0}};
    const Polyline other{{100, -50}, {100, 50}};
    // The middle is crossed by the other line: the label moves along its own line
    const auto t = LinkRoute::PlaceLabel(own, 40, 18, std::nullopt, {}, {&other});
    ASSERT_TRUE(t.has_value());
    const QRectF box = LinkRoute::LabelBox(LinkRoute::PointAt(own, *t), 40, 18);
    EXPECT_FALSE(LinkRoute::Crosses(other, box));
    EXPECT_NE(*t, 0.5);
    // another label in the way too
    const QRectF taken = LinkRoute::LabelBox(LinkRoute::PointAt(own, *t), 40, 18);
    const auto t2 = LinkRoute::PlaceLabel(own, 40, 18, std::nullopt, {taken}, {&other});
    ASSERT_TRUE(t2.has_value());
    EXPECT_FALSE(LinkRoute::LabelBox(LinkRoute::PointAt(own, *t2), 40, 18).intersects(taken));
    // nowhere free
    EXPECT_FALSE(LinkRoute::PlaceLabel(own, 40, 18, std::nullopt, {QRectF(-100, -100, 500, 200)}, {}).has_value());
    // the preferred place is kept when it is free
    const auto kept = LinkRoute::PlaceLabel(own, 40, 18, 0.2, {}, {});
    ASSERT_TRUE(kept.has_value());
    EXPECT_EQ(*kept, 0.2);
}

TEST(LinkRoute, TheBusiestPathsLinksAreRoutedFast)
{
    // 400 objects of 24 by 24 on a grid of a path, 250 links between random-looking pairs (a fixed sequence)
    std::vector<QRectF> objects;
    for (int i = 0; i < 400; ++i)
    {
        objects.push_back(QRectF((i % 40) * 90.0, (i / 40) * 70.0, 24, 24));
    }
    // (the best of three runs: a program that shares the core makes one run up to 1.6 times as long, code that is slow is slow in all three)
    double ms = 0.0;
    int bent = 0;
    for (int run = 0; run < 3; ++run)
    {
        const auto start = std::chrono::steady_clock::now();
        bent = 0;
        for (int k = 0; k < 250; ++k)
        {
            const int a = (k * 37) % 400;
            const int b = (k * 91 + 13) % 400;
            if (a == b)
            {
                continue;
            }
            std::vector<QRectF> obstacles;
            for (int i = 0; i < 400; ++i)
            {
                if (i != a && i != b)
                {
                    obstacles.push_back(objects[i]);
                }
            }
            const Polyline line = LinkRoute::Auto(objects[a], objects[b], obstacles, 0, 1);
            bent += line.size() > 2 ? 1 : 0;
            EXPECT_TRUE(line.size() == 2 || Clear(line, obstacles)) << "link " << k;
        }
        const double took = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        ms = run == 0 ? took : std::min(ms, took);
    }
    std::printf("LINKROUTE 250 links among 400 objects: %.1f ms (%d bent)\n", ms, bent);
    EXPECT_LT(ms, 3000.0) << "(a Debug build with ASan)";
}
