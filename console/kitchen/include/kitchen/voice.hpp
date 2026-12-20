#pragma once
/*
 * Which voice an alarm is spoken in, and what it says. Martin's household
 * speaks Danish and some of his alarms are English, so the voice is guessed
 * from the words: "each time we send something to the speakers". The
 * sentences are made here; tools/sonos_chime.py speaks them (--voice da
 * or en).
 */
#include <optional>
#include <string>

namespace kitchen
{

enum class Voice
{
    Danish,
    English
};

// "da" or "en", any case; nothing for another.
std::optional<Voice> parseVoice(const std::string &_text);
std::string voiceCode(Voice _v); // "da", "en"
std::string voiceName(Voice _v); // "Danish voice", "English voice"

// A message's language: æ, ø or å is Danish; else whichever language has
// more of its small common words in it ("er", "skal", "nu" or "is", "the",
// "to"), Danish spelt with aa, ae and oe included. Words both have ("i",
// "for", "time") count for neither; a tie, or no words, is _default.
Voice guessVoice(const std::string &_text, Voice _default);

// Danish typed on an English keyboard, for the Danish voice, which reads
// "gaa" as g-a-a: aa to å, ae to æ, oe to ø, in their case.
std::string danishSpelling(const std::string &_text);

// After the sound: the timer's name as words and "is done." or "er
// færdig.", "Coil fold 3 is done.", "Pizza er færdig.".
std::string doneSentence(const std::string &_title, Voice _v);
// A timer's own message, as the voice is to say it.
std::string spokenMessage(const std::string &_message, Voice _v);
// /sonos test's sentence.
std::string testSentence(Voice _v);

// The voice an alarm is spoken in: the one asked for (dk or en); a
// SOURDOUGH step's English, its name being; else its message's language;
// else _default, the setting.
Voice alarmVoice(const std::string &_step, const std::string &_message, std::optional<Voice> _asked,
                 Voice _default);

// What the speakers say when it ends, in _v: its message, or "<step> is
// done." ("… er færdig.").
std::string alarmSentence(const std::string &_step, const std::string &_message, Voice _v);

// Upper and lower case, ASCII and the Latin letters of UTF-8 (Æ, Ø, Å
// among them); other bytes as they are.
std::string upperCase(const std::string &_text);
std::string lowerCase(const std::string &_text);

} // namespace kitchen
