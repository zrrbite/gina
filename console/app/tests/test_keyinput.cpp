/*
 * Typed bytes as whole keys.
 */

#include "../../core/tests/check.hpp"
#include "keyinput.hpp"

#include <string>

using gina::keyLength;
using gina::popLetter;

static void testOneByteKeys()
{
    CHECK(keyLength("a", 0) == 1);
    CHECK(keyLength("ab", 0) == 1);
    CHECK(keyLength("\x1b", 0) == 1);
    CHECK(keyLength("\x1b\x1b", 0) == 1); // Esc twice is two keys
    CHECK(keyLength("\x1b/", 0) == 1);
}

static void testEscapeSequencesAreOneKey()
{
    CHECK(keyLength("\x1b[3~", 0) == 4);   // Delete
    CHECK(keyLength("x\x1b[3~y", 1) == 4); // and only it
    CHECK(keyLength("\x1b[15~", 0) == 5);  // F5
    CHECK(keyLength("\x1b[H", 0) == 3);    // Home
    CHECK(keyLength("\x1b[1;5C", 0) == 6); // Ctrl-Right
    CHECK(keyLength("\x1bOP", 0) == 3);    // F1
    CHECK(keyLength("\x1b[[Am", 0) == 4);  // F1, the Linux console's
    CHECK(keyLength("\x1b[3", 0) == 3);    // cut off
    CHECK(keyLength("\x1b[", 0) == 2);
    CHECK(keyLength("\x1b[3\x1b[A", 0) == 3); // the next key is left alone
}

static void testLettersAreOneKey()
{
    CHECK(keyLength("øl", 0) == 2);
    CHECK(keyLength("løg", 1) == 2);
    CHECK(keyLength("\xF0\x9F\x8E\x84!", 0) == 4);
}

static void testBackspaceTakesAWholeLetter()
{
    std::string s = "/timer 9 røå";
    popLetter(s);
    CHECK(s == "/timer 9 rø");
    popLetter(s);
    CHECK(s == "/timer 9 r");
    popLetter(s);
    CHECK(s == "/timer 9 ");
    s.clear();
    popLetter(s);
    CHECK(s.empty());
}

int main()
{
    testOneByteKeys();
    testEscapeSequencesAreOneKey();
    testLettersAreOneKey();
    testBackspaceTakesAWholeLetter();
    return ginatest::summary("keyinput");
}
