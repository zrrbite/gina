#pragma once

/*
 * Saving a small file whole or not at all: written beside the old one, then
 * put in its place. A full card or a power cut leaves the old file, where
 * writing over it would leave an empty one.
 *
 * It isn't forced to the card (fsync), which would hold the screen up at
 * each arrow press on a recipe: after a power cut the last few seconds'
 * changes may be missing, but the file is the old one or the new.
 */

#include <string>

namespace gina
{

// Makes the folder if it isn't there. A link is followed, and the file keeps
// its permissions. False, with the old file untouched, when it can't be saved.
bool saveFile(const std::string &_path, const std::string &_text);

} // namespace gina
