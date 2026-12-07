#include "LcdPreview.hpp"
#include "../../relive_lib/LcdLayout.hpp"
#include "../../relive_lib/LcdMessages.hpp"
#include "../../relive_lib/MeterLayout.hpp"
#include <QPolygonF>
#include "../../relive_lib/data_conversion/EditorMapObjects.hpp"
#include <QObject>
#include <algorithm>

// The font is drawn in PC pixels (640 wide) for the 368 world units of a screen (relive_lib/LcdLayout.hpp)
static const double kWorldPerPc = 23.0 / 40.0;

static void AddGlyphs(LcdPreview& out, const std::vector<LcdLayout::Glyph>& glyphs, double originX, double originY)
{
    for (const LcdLayout::Glyph& g : glyphs)
    {
        LcdPreview::Quad quad;
        quad.mDest = QRectF(originX + g.mX * kWorldPerPc, originY + g.mY, g.mWidth * kWorldPerPc, g.mHeight);
        quad.mSource = QRectF(g.mU, g.mV, g.mCharWidth, g.mCharHeight);
        out.mQuads.push_back(quad);
    }
}

// A counter or board row: laid out at its world position, drawn from the scene's origin
static void AddRow(LcdPreview& out, GameType game, const LcdLayout::Row& row)
{
    AddGlyphs(out, LcdLayout::LayoutString(game, LcdLayout::Atlas(game), row.mText.c_str(), row.mX, static_cast<s16>(row.mY), FP_FromInteger(1), row.mMaxRenderWidth, false, 60, nullptr), 0.0, 0.0);
}

static QString RowsText(const std::vector<LcdLayout::Row>& rows)
{
    QStringList parts;
    for (const auto& row : rows)
    {
        parts << QString::fromStdString(row.mText).trimmed();
    }
    return parts.join(QStringLiteral(" / "));
}

QRectF LcdPreview::Bounds() const
{
    QRectF all;
    for (const Quad& q : mQuads)
    {
        all = all.united(q.mDest);
    }
    for (const Poly& p : mPolys)
    {
        all = all.united(QPolygonF(QVector<QPointF>{p.mPoints[0], p.mPoints[1], p.mPoints[2], p.mPoints[3]}).boundingRect());
    }
    return all;
}

bool LcdPreview::For(const MapObjectBase& object, GameType game, LcdPreview& out)
{
    const relive::Path_TLV& base = *object.mBaseTlv;
    const s32 left = base.mTopLeftX;
    const s32 top = base.mTopLeftY;
    const s32 right = left + static_cast<s32>(base.mBottomRightX);
    const s32 bottom = top + static_cast<s32>(base.mBottomRightY);
    const bool isAe = game == GameType::eAe;
    out = LcdPreview();

    switch (base.mTlvType)
    {
        case ReliveTypes::eLCDScreen:
        {
            // AE AliveLibAE/LCDScreen.cpp, AO AliveLibAO/LCDScreen.cpp: a fixed message (and in AE another for when its switch is on) or one picked at random from a range after each pass.
            // The preview shows the fixed one, or the first of the range when there is none, as it reads once scrolled in (not the 31 blanks it scrolls in through).
            const auto& tlv = static_cast<const relive::Path_LCDScreen&>(base);
            const u32 fixedId = static_cast<u32>(tlv.mMessageId1);
            const bool random = fixedId == 0 && tlv.mMessageRandMaxId != 0;
            const u32 id = random ? static_cast<u32>(tlv.mMessageRandMinId) : fixedId;
            const std::string text = LcdMessages::Preview(game, LcdMessages::Get(game, id));
            // The camera at the TLV's own left and middle: the layout is then in world units from there
            const LcdLayout::ScreenLayout layout = LcdLayout::Screen(game, left, top, right, bottom, FP_FromInteger(left), FP_FromInteger((top + bottom) / 2 - 7), 0, 0, 0, 240, false);
            AddGlyphs(out, LcdLayout::ScreenGlyphs(game, layout, text.c_str()), left, (top + bottom) / 2 - 7);
            out.mSheet = QStringLiteral("ledfont_1");
            out.mClip = QRectF(left + layout.mClipWindow.mX * kWorldPerPc, (top + bottom) / 2 - 7 + layout.mClipWindow.mY, layout.mClipWindow.mWidth * kWorldPerPc, layout.mClipWindow.mHeight);
            out.mHasClip = true;
            QString tip = QObject::tr("LCD screen, message %1%2: \"%3\"").arg(id).arg(random ? QObject::tr(" (the first of random messages %1 to %2)").arg(tlv.mMessageRandMinId).arg(tlv.mMessageRandMaxId) : QString()).arg(QString::fromStdString(text).trimmed());
            if (isAe && tlv.mMessageId2 != 0)
            {
                tip += QObject::tr("\nWith its switch on: message %1: \"%2\"").arg(tlv.mMessageId2).arg(QString::fromStdString(LcdMessages::Preview(game, LcdMessages::Get(game, static_cast<u32>(tlv.mMessageId2)))).trimmed());
            }
            tip += QObject::tr("\nThe game scrolls the message through the screen; shown here from its first word.");
            out.mTooltip = tip;
            return true;
        }
        case ReliveTypes::eLCDStatusBoard:
        {
            // The counts are what the game counts while it runs (muds in the level, in this area, rescued and killed): the path's own number of Mudokons and zeros are shown
            const auto& tlv = static_cast<const relive::Path_LCDStatusBoard&>(base);
            const s32 muds = tlv.mNumberOfMuds;
            const std::vector<LcdLayout::Row> rows = isAe ? LcdLayout::StatusBoardAe(left, top, muds, muds, 0, 0) : LcdLayout::StatusBoardAo(left, top, muds, 0, 0);
            for (const auto& row : rows)
            {
                AddRow(out, game, row);
            }
            out.mSheet = QStringLiteral("ledfont_red");
            out.mTooltip = QObject::tr("LCD status board: %1\nThe game fills in the numbers while it runs (shown here: %2 Mudokon(s) and nothing rescued or killed).").arg(RowsText(rows)).arg(muds);
            return true;
        }
        case ReliveTypes::eGasCountDown:
        {
            const auto& tlv = static_cast<const relive::Path_GasCountDown&>(base);
            const s32 seconds = LcdLayout::GasSecondsFromTimer(tlv.mGasCountdownTimer);
            const LcdLayout::Row row = LcdLayout::GasCountDown(game, left, top, seconds);
            AddRow(out, game, row);
            out.mSheet = QStringLiteral("ledfont_red");
            out.mTooltip = QObject::tr("Gas countdown %1\nThe game counts it down while it runs, from the time in the object (%2 frames, 30 a second: %3 seconds).").arg(QString::fromStdString(row.mText)).arg(tlv.mGasCountdownTimer).arg(seconds);
            return true;
        }
        case ReliveTypes::eBrewMachine:
        {
            const auto& tlv = static_cast<const relive::Path_BrewMachine&>(base);
            const LcdLayout::Row row = LcdLayout::BrewMachineCounter(left + 5, top + 10, tlv.mBrewCount);
            AddRow(out, game, row);
            out.mSheet = QStringLiteral("ledfont_red");
            out.mTooltip = QObject::tr("Brew machine counter %1\nThe game counts the bottles left while it runs, from the number in the object (%2).").arg(QString::fromStdString(row.mText)).arg(tlv.mBrewCount);
            return true;
        }
        case ReliveTypes::eColourfulMeter:
        {
            // AliveLibAE/ColourfulMeter.cpp: the gauge (bars along an arc above the TLV) is MeterLayout's, which the game object calls; a start-filled meter starts full and drains when its switch
            // comes on, the others fill as the switches of the group come on; the mines alarm's countdown is only ever shown by one that is not start-filled
            const auto& tlv = static_cast<const relive::Path_ColourfulMeter&>(base);
            const s32 perMeter = MeterLayout::BarsPerMeter(tlv.mNumberOfMeterBars > 0 ? tlv.mNumberOfMeterBars : 1);
            const s32 bars = std::min(MeterLayout::kBarsXCount - 1, tlv.mStartFilled ? MeterLayout::InitialBars(true, false, perMeter, 0) : MeterLayout::InitialBars(false, false, perMeter, tlv.mNumberOfMeterBars));
            for (s32 i = 0; i < bars; i++)
            {
                const MeterLayout::Bar bar = MeterLayout::BarAt(i, left, top, 4, 4);
                Poly poly;
                for (int c = 0; c < 4; c++)
                {
                    poly.mPoints[c] = QPointF(bar.mX[c] * kWorldPerPc, bar.mY[c]);
                    // The game's colours are halves of 255 (127 is full)
                    poly.mColours[c] = QColor(std::min(255, bar.mR[c] * 2), std::min(255, bar.mG[c] * 2), 0);
                }
                out.mPolys.push_back(poly);
            }
            out.mFaded = !tlv.mStartFilled;
            QString tip = QObject::tr("Colourful meter (%1 meters in the group): %2\nThe gauge is what the game draws once all the switches of the group are on; it fills a few bars at a time as each switch comes on. A meter that starts empty shows nothing in the game at the start (checked against a run of mines path 6 camera 2): its gauge is drawn faded here, as what it will be.").arg(tlv.mNumberOfMeterBars).arg(tlv.mStartFilled ? QObject::tr("start filled: full, and it drains when its switch comes on") : QObject::tr("starts empty and fills as the switches come on"));
            if (MeterLayout::CanShowCountdown(tlv.mStartFilled))
            {
                const LcdLayout::Row row = LcdLayout::MeterCountdown(left, top, static_cast<u32>(tlv.mMinesAlarmCountdown) * 30);
                AddRow(out, game, row);
                out.mSheet = QStringLiteral("ledfont_colourful_meter");
                tip += QObject::tr("\nWhen all %1 meters are on it shows the mines alarm countdown (%2 seconds) beside the gauge: %3").arg(tlv.mNumberOfMeterBars).arg(tlv.mMinesAlarmCountdown).arg(QString::fromStdString(row.mText));
            }
            else
            {
                tip += QObject::tr("\nA start-filled meter never shows the countdown.");
            }
            out.mTooltip = tip;
            return true;
        }
        default:
            break;
    }
    return false;
}
