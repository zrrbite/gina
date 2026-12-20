#include "kitchen/voice.hpp"

#include "kitchen/sourdough.hpp"

#include <cctype>
#include <cstddef>
#include <set>
#include <vector>

namespace kitchen
{

namespace
{

// The small words of each language, lower case, æøå spelt aa, ae, oe (a
// message with the letters themselves is Danish already), and words a
// kitchen's messages use. Words the two share, or nearly, are in neither,
// since they made sentences go the wrong way: i, for, man, time, have, over,
// under, at, hand, film, bus, and to (two), is (ice), her, den, men, far,
// mad, bare, dig, dine, mine, sin, sit, tag, give, bag, oven.
const std::set<std::string> DANISH = {
    "af",     "aften",   "alle",      "blive",    "bliver",    "da",       "de",       "dej",
    "dejen",  "der",     "det",       "din",      "dit",       "du",       "efter",    "eller",
    "en",     "er",      "et",        "faa",      "faerdig",   "faerdige", "faerdigt", "foer",
    "fra",    "gaa",     "godmorgen", "godnat",   "gryde",     "gryden",   "han",      "har",
    "hent",   "hjem",    "hun",       "husk",     "hvad",      "hvis",     "hvor",     "hvornaar",
    "ikke",   "ind",     "inden",     "ja",       "jeg",       "jer",      "kage",     "kagen",
    "kan",    "klar",    "klokken",   "koekken",  "koekkenet", "kog",      "koge",     "kom",
    "kommer", "kylling", "kyllingen", "lave",     "lektier",   "lige",     "med",      "mere",
    "mig",    "min",     "minut",     "minutter", "mit",       "mor",      "morgen",   "naar",
    "ned",    "nej",     "noget",     "nu",       "og",        "om",       "op",       "os",
    "ovn",    "ovnen",   "paa",       "pande",    "panden",    "piger",    "piller",   "roer",
    "saa",    "seng",    "sig",       "skal",     "sko",       "skole",    "sluk",     "snart",
    "sove",   "spis",    "spise",     "stue",     "taend",     "tage",     "tak",      "tid",
    "til",    "toej",    "ud",        "var",      "vend",      "vent",     "vi",       "vil",
};
const std::set<std::string> ENGLISH = {
    "a",    "an",     "and",     "are",  "back", "be",    "bed",    "boil",  "breakfast", "cat",
    "come", "dinner", "dishes",  "do",   "dog",  "done",  "dont",   "eat",   "food",      "from",
    "get",  "girls",  "go",      "has",  "home", "in",    "it",     "its",   "kids",      "leave",
    "lets", "lunch",  "minutes", "my",   "now",  "of",    "off",    "on",    "our",       "out",
    "pick", "pills",  "please",  "pot",  "put",  "ready", "school", "shoes", "stir",      "take",
    "that", "the",    "their",   "they", "this", "turn",  "up",     "was",   "wash",      "we",
    "what", "when",   "where",   "who",  "will", "with",  "you",    "your",
};

// A Latin letter of UTF-8's two-byte range starts with 0xC3: 0x80-0x9E
// upper case (not 0x97, ×), 0xA0-0xBE lower (not 0xB7, ÷), 0x20 apart.
std::string recase(const std::string &_text, bool _upper)
{
    std::string out = _text;
    for (std::size_t i = 0; i < out.size(); ++i)
    {
        const auto c = static_cast<unsigned char>(out[i]);
        if (c < 0x80)
        {
            out[i] = static_cast<char>(_upper ? std::toupper(c) : std::tolower(c));
        }
        else if (c == 0xC3 && i + 1 < out.size())
        {
            const auto d = static_cast<unsigned char>(out[i + 1]);
            if (_upper && d >= 0xA0 && d <= 0xBE && d != 0xB7)
            {
                out[i + 1] = static_cast<char>(d - 0x20);
            }
            else if (!_upper && d >= 0x80 && d <= 0x9E && d != 0x97)
            {
                out[i + 1] = static_cast<char>(d + 0x20);
            }
            ++i;
        }
    }
    return out;
}

bool hasDanishLetter(const std::string &_text)
{
    for (const char *l : {"æ", "ø", "å", "Æ", "Ø", "Å"})
    {
        if (_text.find(l) != std::string::npos)
        {
            return true;
        }
    }
    return false;
}

// Lower-case words: runs of letters and digits, an apostrophe dropped
// ("don't" is "dont").
std::vector<std::string> words(const std::string &_text)
{
    std::vector<std::string> out;
    std::string w;
    for (const char ch : lowerCase(_text))
    {
        const auto c = static_cast<unsigned char>(ch);
        if (std::isalnum(c) || c >= 0x80)
        {
            w += ch;
        }
        else if (c != '\'')
        {
            if (!w.empty())
            {
                out.push_back(w);
            }
            w.clear();
        }
    }
    if (!w.empty())
    {
        out.push_back(w);
    }
    return out;
}

// The first letter (a whole UTF-8 one) in capitals, the rest lower case.
std::string firstCapital(const std::string &_title)
{
    std::size_t n = 1;
    while (n < _title.size() && (static_cast<unsigned char>(_title[n]) & 0xC0) == 0x80)
    {
        ++n;
    }
    return upperCase(_title.substr(0, n)) + lowerCase(_title.substr(n));
}

} // namespace

std::string upperCase(const std::string &_text)
{
    return recase(_text, true);
}

std::string lowerCase(const std::string &_text)
{
    return recase(_text, false);
}

std::optional<Voice> parseVoice(const std::string &_text)
{
    const std::string t = lowerCase(_text);
    if (t == "da")
    {
        return Voice::Danish;
    }
    if (t == "en")
    {
        return Voice::English;
    }
    return std::nullopt;
}

std::string voiceCode(Voice _v)
{
    return _v == Voice::Danish ? "da" : "en";
}

std::string voiceName(Voice _v)
{
    return _v == Voice::Danish ? "Danish voice" : "English voice";
}

Voice guessVoice(const std::string &_text, Voice _default)
{
    if (hasDanishLetter(_text))
    {
        return Voice::Danish;
    }
    int danish = 0;
    int english = 0;
    for (const std::string &w : words(_text))
    {
        danish += DANISH.count(w) > 0 ? 1 : 0;
        english += ENGLISH.count(w) > 0 ? 1 : 0;
    }
    if (danish == english)
    {
        return _default;
    }
    return danish > english ? Voice::Danish : Voice::English;
}

std::string danishSpelling(const std::string &_text)
{
    struct Pair
    {
        const char *from;
        const char *to;
    };
    static const Pair PAIRS[] = {
        {"AA", "Å"}, {"Aa", "Å"}, {"aa", "å"}, {"AE", "Æ"}, {"Ae", "Æ"},
        {"ae", "æ"}, {"OE", "Ø"}, {"Oe", "Ø"}, {"oe", "ø"},
    };
    std::string out;
    for (std::size_t i = 0; i < _text.size();)
    {
        bool swapped = false;
        for (const Pair &p : PAIRS)
        {
            if (_text.compare(i, 2, p.from) == 0)
            {
                out += p.to;
                i += 2;
                swapped = true;
                break;
            }
        }
        if (!swapped)
        {
            out += _text[i++];
        }
    }
    return out;
}

std::string doneSentence(const std::string &_title, Voice _v)
{
    if (_title.empty())
    {
        return _v == Voice::Danish ? "En timer er færdig." : "A timer is done.";
    }
    const std::string words = firstCapital(_title);
    return _v == Voice::Danish ? danishSpelling(words) + " er færdig." : words + " is done.";
}

std::string spokenMessage(const std::string &_message, Voice _v)
{
    return _v == Voice::Danish ? danishSpelling(_message) : _message;
}

std::string testSentence(Voice _v)
{
    return _v == Voice::Danish ? "Dette er køkkentimeren." : "This is the kitchen timer.";
}

Voice alarmVoice(const std::string &_step, const std::string &_message, std::optional<Voice> _asked,
                 Voice _default)
{
    if (_asked)
    {
        return *_asked;
    }
    if (bakeStepOf(_step))
    {
        return Voice::English;
    }
    return _message.empty() ? _default : guessVoice(_message, _default);
}

std::string alarmSentence(const std::string &_step, const std::string &_message, Voice _v)
{
    return _message.empty() ? doneSentence(_step, _v) : spokenMessage(_message, _v);
}

} // namespace kitchen
