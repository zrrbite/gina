/*
 * Which voice an alarm is spoken in, Danish or English, and what it says:
 * a message as written, or the timer's name and "is done" / "er færdig".
 */

#include "check.hpp"
#include "kitchen/voice.hpp"

using kitchen::Voice;

// Martin: "lets try to guess if its english or danish". Sentences, not
// single words; a word both languages have counts for neither.
static void testTheVoiceIsGuessedFromTheWords()
{
    CHECK(kitchen::guessVoice("Nu skal I gå i skole", Voice::English) == Voice::Danish);
    CHECK(kitchen::guessVoice("Time to go to school", Voice::Danish) == Voice::English);
    CHECK(kitchen::guessVoice("Husk madpakken til i morgen", Voice::English) == Voice::Danish);
    CHECK(kitchen::guessVoice("Take the pizza out", Voice::Danish) == Voice::English);
    CHECK(kitchen::guessVoice("Is it done", Voice::Danish) == Voice::English);
    CHECK(kitchen::guessVoice("Det er tid til at lave mad", Voice::English) == Voice::Danish);
    CHECK(kitchen::guessVoice("Get your shoes on, we leave now", Voice::Danish) == Voice::English);
    CHECK(kitchen::guessVoice("Kartoflerne skal af nu!", Voice::English) == Voice::Danish);
}

// "I cant type the danish chars on my keyboard in the kitchen": Danish
// written with aa, ae and oe is still Danish.
static void testDanishWithoutDanishLettersIsDanish()
{
    CHECK(kitchen::guessVoice("Nu skal I gaa i skole", Voice::English) == Voice::Danish);
    CHECK(kitchen::guessVoice("Koekkenet er faerdigt", Voice::English) == Voice::Danish);
    CHECK(kitchen::guessVoice("Husk at gaa paa toilettet", Voice::English) == Voice::Danish);
}

// One word, or nothing to go by: the default.
static void testAWordOfBothIsTheDefault()
{
    CHECK(kitchen::guessVoice("pizza", Voice::Danish) == Voice::Danish);
    CHECK(kitchen::guessVoice("pizza", Voice::English) == Voice::English);
    CHECK(kitchen::guessVoice("", Voice::English) == Voice::English);
    CHECK(kitchen::guessVoice("i", Voice::English) == Voice::English);
}

// Piper's Danish voice reads "gaa" as g-a-a, so it's given "gå".
static void testDanishSpellingForTheVoice()
{
    CHECK(kitchen::danishSpelling("Nu skal I gaa i skole") == "Nu skal I gå i skole");
    CHECK(kitchen::danishSpelling("Koekken er faerdig") == "Køkken er færdig");
    CHECK(kitchen::danishSpelling("AARHUS") == "ÅRHUS");
    CHECK(kitchen::danishSpelling("Aarhus") == "Århus");
    CHECK(kitchen::danishSpelling("Æble og kød") == "Æble og kød");
}

static void testTheSentencesInBothVoices()
{
    CHECK(kitchen::doneSentence("COIL FOLD 3", Voice::English) == "Coil fold 3 is done.");
    CHECK(kitchen::doneSentence("OVEN", Voice::English) == "Oven is done.");
    CHECK(kitchen::doneSentence("PIZZA", Voice::Danish) == "Pizza er færdig.");
    CHECK(kitchen::doneSentence("KØD", Voice::Danish) == "Kød er færdig.");
    CHECK(kitchen::doneSentence("ÆBLER", Voice::Danish) == "Æbler er færdig.");
    CHECK(kitchen::doneSentence("KOEKKEN", Voice::Danish) == "Køkken er færdig.");
    CHECK(kitchen::doneSentence("", Voice::English) == "A timer is done.");
    CHECK(kitchen::doneSentence("", Voice::Danish) == "En timer er færdig.");
    CHECK(kitchen::spokenMessage("Nu skal I gaa i skole", Voice::Danish) == "Nu skal I gå i skole");
    CHECK(kitchen::spokenMessage("Time to go", Voice::English) == "Time to go");
    CHECK(kitchen::testSentence(Voice::Danish) == "Dette er køkkentimeren.");
    CHECK(kitchen::testSentence(Voice::English) == "This is the kitchen timer.");
}

static void testTheVoiceSetting()
{
    CHECK(kitchen::parseVoice("da") == Voice::Danish);
    CHECK(kitchen::parseVoice("EN") == Voice::English);
    CHECK(!kitchen::parseVoice("de"));
    CHECK(kitchen::voiceCode(Voice::Danish) == "da");
    CHECK(kitchen::voiceName(Voice::English) == "English voice");
}

// The review's sentences: words both languages have ("to" is Danish for
// two, "her" English for hende) decided them wrong. Kitchen sentences, under
// either setting.
static void testKitchenSentencesUnderEitherDefault()
{
    using kitchen::guessVoice;
    using kitchen::Voice;
    for (const Voice d : {Voice::Danish, Voice::English})
    {
        for (const char *da : {"Vent to minutter", "Sluk for ovnen", "Roer i gryden",
                               "Pizza i ovnen", "Husk at tage to piller", "Spis din is",
                               "Vend kyllingen", "Hent Zoe fra skole", "Nu skal I gaa i skole"})
        {
            CHECK(guessVoice(da, d) == Voice::Danish);
        }
        for (const char *en :
             {"Give the cat her food", "Pick up her bag", "Time to go to school", "Dinner is ready",
              "Stir the pot", "Turn the oven off", "Take the pizza out"})
        {
            CHECK(guessVoice(en, d) == Voice::English);
        }
    }
}

// Which voice an alarm gets, and what it says: the dk or en asked for; a
// SOURDOUGH step English; else the message's language; else the setting.
static void testTheAlarmsVoiceAndSentence()
{
    using kitchen::alarmSentence;
    using kitchen::alarmVoice;
    using kitchen::Voice;
    CHECK(alarmVoice("PIZZA", "", std::nullopt, Voice::Danish) == Voice::Danish);
    CHECK(alarmVoice("PIZZA", "", std::nullopt, Voice::English) == Voice::English);
    CHECK(alarmVoice("COIL FOLD 2", "", std::nullopt, Voice::Danish) == Voice::English);
    CHECK(alarmVoice("COIL FOLD 2", "", Voice::Danish, Voice::English) == Voice::Danish);
    CHECK(alarmVoice("TE", "Time to go to school", std::nullopt, Voice::Danish) == Voice::English);
    CHECK(alarmVoice("SKOLE", "Nu skal I gaa", std::nullopt, Voice::English) == Voice::Danish);
    CHECK(alarmVoice("HEJ", "Hello girls", Voice::Danish, Voice::English) == Voice::Danish);
    CHECK(alarmVoice("PIZZA", "", Voice::English, Voice::Danish) == Voice::English);

    CHECK(alarmSentence("PIZZA", "", Voice::Danish) == "Pizza er færdig.");
    CHECK(alarmSentence("COIL FOLD 2", "", Voice::English) == "Coil fold 2 is done.");
    CHECK(alarmSentence("SKOLE", "Nu skal I gaa i skole", Voice::Danish) == "Nu skal I gå i skole");
    CHECK(alarmSentence("TE", "Time to go", Voice::English) == "Time to go");
}

int main()
{
    testTheVoiceIsGuessedFromTheWords();
    testDanishWithoutDanishLettersIsDanish();
    testAWordOfBothIsTheDefault();
    testDanishSpellingForTheVoice();
    testTheSentencesInBothVoices();
    testTheVoiceSetting();
    testKitchenSentencesUnderEitherDefault();
    testTheAlarmsVoiceAndSentence();
    return ginatest::summary("voice");
}
