/*
 * MUSIC: what /music's words ask of tools/sonos_music.py, and what it
 * answers (docs/superpowers/specs/2026-12-20-music-design.md).
 */

#include "check.hpp"
#include "kitchen/music.hpp"

using Args = std::vector<std::string>;

static void testNothingAsksForTheList()
{
    CHECK(kitchen::musicArgs({}) == Args{"list"});
    CHECK(kitchen::musicArgs({"list"}) == Args{"list"});
}

static void testTheCommandsAndTheirOtherNames()
{
    CHECK(kitchen::musicArgs({"stop"}) == Args{"stop"});
    CHECK(kitchen::musicArgs({"Pause"}) == Args{"stop"});
    CHECK(kitchen::musicArgs({"louder"}) == Args{"louder"});
    CHECK(kitchen::musicArgs({"up"}) == Args{"louder"});
    CHECK(kitchen::musicArgs({"+"}) == Args{"louder"});
    CHECK(kitchen::musicArgs({"quieter"}) == Args{"quieter"});
    CHECK(kitchen::musicArgs({"DOWN"}) == Args{"quieter"});
    CHECK(kitchen::musicArgs({"-"}) == Args{"quieter"});
    CHECK(kitchen::musicArgs({"next"}) == Args{"next"});
    CHECK(kitchen::musicArgs({"skip"}) == Args{"next"});
}

static void testAnythingElsePlays()
{
    CHECK(kitchen::musicArgs({"2"}) == (Args{"play", "2"}));
    CHECK(kitchen::musicArgs({"jazz", "for", "dinner"}) == (Args{"play", "jazz for dinner"}));
}

// A word is a command only alone: "Stop Making Sense" is a favorite's name.
static void testACommandWordInANamePlays()
{
    CHECK(kitchen::musicArgs({"stop", "making", "sense"}) == (Args{"play", "stop making sense"}));
}

static void testTheListsLines()
{
    const std::vector<kitchen::Favorite> f =
        kitchen::parseFavorites("1\tFantasy\tYouTube Music\n2\tJazz\t\n");
    CHECK(f.size() == 2);
    CHECK(f.size() == 2 && f[0].name == "Fantasy" && f[0].service == "YouTube Music");
    CHECK(f.size() == 2 && f[1].name == "Jazz" && f[1].service.empty());
}

static void testALineThatIsntAFavoriteIsSkipped()
{
    const std::vector<kitchen::Favorite> f =
        kitchen::parseFavorites("warming up\n1\tFantasy\tYouTube Music\nno tabs here\n");
    CHECK(f.size() == 1 && f[0].name == "Fantasy");
    CHECK(kitchen::parseFavorites("").empty());
}

static void testTheReplyIsTheFirstLineWithWords()
{
    CHECK(kitchen::musicReply("\n  \nvolume 25\nmore\n", "x") == "volume 25");
    CHECK(kitchen::musicReply("", "x") == "x");
    CHECK(kitchen::musicReply("stopped", "x") == "stopped");
}

// The review: a held arrow sent a run per key repeat, the speakers to 100
// in two seconds. One run at a time; the presses meanwhile, at most MOST
// steps, go as one when it ends.
static void testAHeldArrowIsOneRunAtATime()
{
    kitchen::VolumeSteps v;
    CHECK(v.press(+1) == Args{"louder"});
    CHECK(v.press(+1).empty());
    CHECK(v.press(+1).empty());
    CHECK(v.press(+1).empty());
    CHECK(v.press(+1).empty());
    CHECK(v.ended() == (Args{"louder", "2"})); // at most MOST steps
    CHECK(v.ended().empty());                  // nothing pressed meanwhile: idle
    CHECK(v.press(-1) == Args{"quieter"});
    CHECK(v.ended().empty());
}

static void testOppositePressesCancel()
{
    kitchen::VolumeSteps v;
    CHECK(v.press(+1) == Args{"louder"});
    CHECK(v.press(+1).empty());
    CHECK(v.press(-1).empty());
    CHECK(v.ended().empty());
    CHECK(v.press(-1) == Args{"quieter"});
    CHECK(v.press(-1).empty());
    CHECK(v.ended() == Args{"quieter"});
}

// A run that couldn't start mustn't leave the arrows dead.
static void testAResetVolumeTakesTheNextPress()
{
    kitchen::VolumeSteps v;
    CHECK(v.press(+1) == Args{"louder"});
    v.reset();
    CHECK(v.press(+1) == Args{"louder"});
}

// The review: emoji are two cells wide in the Pi's terminal and pushed the
// rows past the screen. Names and replies lose them.
static void testWideCharactersAreDropped()
{
    CHECK(kitchen::plainText("Christmas Hits \xF0\x9F\x8E\x84\xF0\x9F\x8E\x85") ==
          "Christmas Hits");
    CHECK(kitchen::plainText("Café del Mar \xE2\x98\x95 & friends") == "Café del Mar & friends");
    // A family: three faces and the joiners between them.
    CHECK(kitchen::plainText(
              "\xF0\x9F\x91\xA8\xE2\x80\x8D\xF0\x9F\x91\xA9\xE2\x80\x8D\xF0\x9F\x91\xA7 "
              "Family") == "Family");
    CHECK(kitchen::plainText("\xE2\x9D\xA4\xEF\xB8\x8F Love") ==
          "Love"); // a heart, and its selector
    CHECK(kitchen::plainText("Børn på Ærø") == "Børn på Ærø");
}

static void testTheListAndTheReplyAreMadePlain()
{
    const std::vector<kitchen::Favorite> f =
        kitchen::parseFavorites("1\tJul \xF0\x9F\x8E\x84\tYouTube Music\n");
    CHECK(f.size() == 1 && f[0].name == "Jul");
    CHECK(kitchen::musicReply("playing Jul \xF0\x9F\x8E\x84 on Kitchen\n", "x") ==
          "playing Jul on Kitchen");
}

// Enter on MUSIC: the item's number, and its name as list said it, for the
// script to check, so a list changed since can't play another one. The
// option goes before play, so it isn't taken for one of play's words.
static void testEnterSendsTheNameTheListGave()
{
    const std::vector<kitchen::Favorite> f = kitchen::parseFavorites(
        "1\tJul \xF0\x9F\x8E\x84\tYouTube Music\n2\t-Chill-\tSonos playlist\n");
    CHECK(f.size() == 2 && f[0].name == "Jul" && f[0].listed == "Jul \xF0\x9F\x8E\x84");
    CHECK(f.size() == 2 &&
          kitchen::playListed(1, f[0]) == (Args{"--expect=Jul \xF0\x9F\x8E\x84", "play", "1"}));
    CHECK(f.size() == 2 && kitchen::playListed(2, f[1]) == (Args{"--expect=-Chill-", "play", "2"}));
}

int main()
{
    testNothingAsksForTheList();
    testTheCommandsAndTheirOtherNames();
    testAnythingElsePlays();
    testACommandWordInANamePlays();
    testTheListsLines();
    testALineThatIsntAFavoriteIsSkipped();
    testTheReplyIsTheFirstLineWithWords();
    testAHeldArrowIsOneRunAtATime();
    testOppositePressesCancel();
    testAResetVolumeTakesTheNextPress();
    testWideCharactersAreDropped();
    testTheListAndTheReplyAreMadePlain();
    testEnterSendsTheNameTheListGave();
    return ginatest::summary("music");
}
