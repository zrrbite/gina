/*
 * The big numbers: their size at each scale, and that they fit where asked.
 */

#include "../../core/tests/check.hpp"
#include "huge.hpp"
#include "textkit/row.hpp"

#include <string>

using gina::hugeNumber;
using gina::hugeRows;
using gina::hugeScaleFor;
using gina::hugeWidth;

static void testRowsAreHalfTheScaledPixelRows()
{
    CHECK(hugeRows(1) == 4); // 7 pixel rows, two per cell
    CHECK(hugeRows(2) == 7);
    CHECK(hugeRows(3) == 11);
}

static void testWidthsFollowTheGlyphs()
{
    // A digit is 5 pixels plus 1 of spacing; '.' and ':' are 2 plus 1.
    CHECK(hugeWidth("8", 1) == 6);
    CHECK(hugeWidth("250.4", 1) == 4 * 6 + 3);
    CHECK(hugeWidth("250.4", 3) == 3 * (4 * 6 + 3));
    CHECK(hugeWidth("1:23", 2) == 2 * (6 + 3 + 6 + 6));
}

static void testEveryRowIsExactlyTheWidth()
{
    for (int s = 1; s <= 4; ++s)
    {
        const auto rows = hugeNumber("-250.4:", s);
        CHECK(static_cast<int>(rows.size()) == hugeRows(s));
        for (const auto &r : rows)
        {
            CHECK(textkit::displayWidth(r) == hugeWidth("-250.4:", s));
        }
    }
}

static void testAnEightIsInkedTopToBottom()
{
    const auto rows = hugeNumber("8", 2);
    for (const auto &r : rows)
    {
        CHECK(r.find_first_not_of(' ') != std::string::npos);
    }
}

static void testTheScaleFitsTheSpace()
{
    // The office Pi: 100 columns, about 16 rows left for the weight.
    CHECK(hugeScaleFor("888.8", 100, 16) == 3);
    CHECK(hugeScaleFor("888.8", 80, 10) == 2);
    CHECK(hugeScaleFor("888.8", 20, 3) == 0); // too small even at 1
}

// The names on the first screen, and the g after a size: a few letters too.
static void testTheLettersTheScreensNeedAreDrawn()
{
    for (const char *word : {"BARISTA", "WIFE", "g", "ABCDEFGHIJKLMNOPQRSTUVWXYZ"})
    {
        for (const char *c = word; *c != '\0'; ++c)
        {
            bool inked = false;
            for (const std::string &row : gina::hugeNumber(std::string(1, *c), 1))
            {
                inked = inked || row.find("\xE2\x96") != std::string::npos;
            }
            CHECK(inked);
            CHECK(gina::hugeWidth(std::string(1, *c), 1) == gina::hugeWidth("8", 1));
        }
    }
}

// Martin: "keep your idea", æ, ø and å in names. A letter each, as wide
// as the others, each its own drawing.
static void testTheDanishLettersAreDrawn()
{
    CHECK(gina::hugeWidth("ÆØÅ", 1) == gina::hugeWidth("AOA", 1));
    CHECK(gina::hugeWidth("KØD", 2) == gina::hugeWidth("KOD", 2));
    for (const char *l : {"Æ", "Ø", "Å"})
    {
        const auto drawn = gina::hugeNumber(l, 1);
        bool inked = false;
        for (const std::string &row : drawn)
        {
            inked = inked || row.find("\xE2\x96") != std::string::npos;
        }
        CHECK(inked);
        CHECK(gina::hugeWidth(l, 1) == gina::hugeWidth("8", 1));
        CHECK(drawn != gina::hugeNumber("A", 1) && drawn != gina::hugeNumber("O", 1) &&
              drawn != gina::hugeNumber("E", 1));
    }
    CHECK(gina::hugeNumber("Æ", 1) != gina::hugeNumber("Å", 1));
}

// A muted timer's mark: a speaker as wide as a digit and a cross of three
// pixels, both inked, at any scale. A name can't hold either.
static void testTheMutedMarkIsDrawn()
{
    CHECK(gina::hugeWidth(gina::HUGE_SPEAKER, 1) == gina::hugeWidth("8", 1));
    CHECK(gina::hugeWidth(gina::HUGE_CROSS, 1) == 4);
    CHECK(gina::hugeWidth(gina::HUGE_CROSS, 3) == 12);
    for (const char *mark : {gina::HUGE_SPEAKER, gina::HUGE_CROSS})
    {
        for (int scale = 1; scale <= 3; ++scale)
        {
            int inked = 0;
            for (const std::string &row : gina::hugeNumber(mark, scale))
            {
                inked += row.find("\xE2\x96") != std::string::npos ? 1 : 0;
                CHECK(textkit::displayWidth(row) == gina::hugeWidth(mark, scale));
            }
            CHECK(inked >= 2);
        }
    }
    // The speaker is a block with a cone, the cross three pixels each way.
    CHECK(gina::hugeNumber(gina::HUGE_SPEAKER, 1)[1] ==
          "\xE2\x96\x88\xE2\x96\x88\xE2\x96\x88\xE2\x96\x88\xE2\x96\x88 ");
    CHECK(gina::hugeNumber(gina::HUGE_CROSS, 1)[1] == "\xE2\x96\x80\xE2\x96\x84\xE2\x96\x80 ");
    const std::string named =
        std::string("Loud ") + gina::HUGE_SPEAKER + " " + gina::HUGE_CROSS + " 2";
    CHECK(gina::hugeText(named) == "LOUD 2");
}

// MUSIC's names in the big font (the review): æøå as ÆØÅ, accents folded,
// & as +, and nothing the font would leave blank.
static void testHugeTextIsWhatTheFontDraws()
{
    CHECK(gina::hugeText("Børn") == "BØRN");
    CHECK(gina::hugeText("P4 København") == "P4 KØBENHAVN");
    CHECK(gina::hugeText("Café & co") == "CAFE + CO");
    CHECK(gina::hugeText("Rock 'n' Roll!") == "ROCK N ROLL");
    CHECK(gina::hugeText("Ünïçödé ß") == "UNICODE SS");
    CHECK(gina::hugeText("Christmas Hits \xF0\x9F\x8E\x84") == "CHRISTMAS HITS");
    CHECK(gina::hugeText("2:30 + 50%") == "2:30 + 50%");
}

int main()
{
    testTheMutedMarkIsDrawn();
    testHugeTextIsWhatTheFontDraws();
    testTheLettersTheScreensNeedAreDrawn();
    testTheDanishLettersAreDrawn();
    testRowsAreHalfTheScaledPixelRows();
    testWidthsFollowTheGlyphs();
    testEveryRowIsExactlyTheWidth();
    testAnEightIsInkedTopToBottom();
    testTheScaleFitsTheSpace();
    return ginatest::summary("huge");
}
