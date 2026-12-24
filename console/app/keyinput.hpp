#pragma once

/*
 * Typed bytes as whole keys. A letter outside ASCII is two to four bytes, and
 * a key like Delete or F5 is an escape sequence: taken a byte at a time, the
 * first loses half an ø to Backspace, and the second reads as Esc.
 */

#include <cstddef>
#include <string>

namespace gina
{

// Bytes of the key starting at _pos, at least 1: an escape sequence (Delete's
// ESC [ 3 ~, F1's ESC [ [ A on the Linux console or ESC O P elsewhere), a
// UTF-8 letter, or one byte. A cut-off one is as long as what is there. Esc
// alone, or before anything else, is 1.
std::size_t keyLength(const std::string &_keys, std::size_t _pos);

// Takes the last letter off, all its bytes.
void popLetter(std::string &_text);

} // namespace gina
