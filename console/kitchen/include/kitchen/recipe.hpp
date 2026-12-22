#pragma once

/*
 * What the recipes share: an ingredient with its weight, the line that
 * lists a recipe's ingredients, and the reading of a file's line.
 */

#include <string>
#include <vector>

namespace kitchen
{

// One ingredient of a recipe: its weight in grams as it is shown ("573",
// or "1.1" for a gram or two of yeast), and its name ("flour").
struct Part
{
    std::string grams;
    std::string name;
};

// "573 g flour · 355 g water · 115 g sourdough · 17 g salt"
std::string partsLine(const std::vector<Part> &_parts);

// _s without the blanks either side of it: a key or a value from a file.
std::string trimmed(const std::string &_s);

} // namespace kitchen
