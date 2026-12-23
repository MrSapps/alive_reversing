#pragma once
#include <QColor>
#include <QPointF>
#include <QRectF>
#include <QString>
#include <vector>
#include "../../relive_lib/GameType.hpp"

class MapObjectBase;

// What the LCD text of an object looks like where the game draws it: the scrolling LCD screens show their message as it reads once scrolled in, the status boards and counters
// show digits. The layout is the game's own (relive_lib/LcdLayout.hpp, shared with the game objects); this turns it into rectangles of the font sheet and of the scene.
// Display only.
struct LcdPreview final
{
    struct Quad final
    {
        // In the scene (world units: the font is drawn 640 wide for the 368 of a screen, so x is 23/40 of the font's pixels)
        QRectF mDest;
        // In the font sheet (pixels)
        QRectF mSource;
    };
    // A Gouraud quad (the colourful meter's gauge: its bars), in the scene, a colour per corner
    struct Poly final
    {
        QPointF mPoints[4];
        QColor mColours[4];
    };
    std::vector<Poly> mPolys;
    // The coloured font sheet of the game's data the glyphs come from: "ledfont_1", "ledfont_2", "ledfont_red" or "ledfont_colourful_meter"
    QString mSheet;
    std::vector<Quad> mQuads;
    // Where the text is clipped to (the screen's window); not valid for a counter
    QRectF mClip;
    bool mHasClip = false;
    // What the game draws only later (a meter that starts empty shows nothing at the start): drawn faded, as what it will be
    bool mFaded = false;
    // For the tooltip: which message and what it says, or that the game fills the numbers in at run time
    QString mTooltip;

    bool Empty() const
    {
        return mQuads.empty() && mPolys.empty();
    }
    // Everything it draws, in the scene
    QRectF Bounds() const;
    // False for a type that shows no LCD text
    static bool For(const MapObjectBase& object, GameType game, LcdPreview& out);
};
