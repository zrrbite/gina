#pragma once

namespace gina
{
// Moves _at, where a list has rolled to, towards _to, the chosen entry, over
// _dtS seconds: quickly at first, slower as it nears, and exactly there once
// it is close, so that a list at rest can be told by comparing the two.
void roll(double &_at, double _to, double _dtS);
} // namespace gina
