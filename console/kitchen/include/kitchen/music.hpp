#pragma once

/*
 * MUSIC: the Sonos favorites and playlists, played from the console
 * (docs/superpowers/specs/2026-12-20-music-design.md, and for the playlists
 * 2026-12-21-sonos-playlists-design.md). tools/sonos_music.py
 * talks to the speakers; this says what /music's words ask of it, and reads
 * what it answers, so both can be tested.
 */

#include <string>
#include <vector>

namespace kitchen
{

// A favorite, as the Sonos app saved it (a playlist, an album, a station),
// or a playlist made in the Sonos app, its service "Sonos playlist".
struct Favorite
{
    std::string name;    // "Fantasy Playlist", as the screen shows it
    std::string service; // "YouTube Music"; empty when Sonos names none
    std::string listed;  // the name as list said it, emoji and all
};

// The script's arguments for the words after /music. None, or "list": the
// list. stop (pause), louder (up, +), quieter (down, -) and next (skip),
// any case, when alone. Anything else plays: {"play", the words}.
std::vector<std::string> musicArgs(const std::vector<std::string> &_words);

// list's lines, "<n>\t<name>\t<service>", in order; other lines skipped.
std::vector<Favorite> parseFavorites(const std::string &_out);

// Enter on MUSIC: the script's arguments to play _f, the list's _n-th
// (from 1), and only it. Its number, and the name list gave it for the
// script to check: a list changed since then plays it by that name, or
// nothing. The option goes first, so it isn't taken for one of play's words.
std::vector<std::string> playListed(int _n, const Favorite &_f);

// A run's first line that isn't blank, as plainText, or _otherwise when it
// said nothing.
std::string musicReply(const std::string &_out, const std::string &_otherwise);

// _s without what a terminal draws two cells wide or none (emoji and the
// joiners and selectors between them, symbols, CJK, combining marks), the
// spaces they leave closed up: the console counts a letter a cell, and a
// wider one pushes the row past the screen.
std::string plainText(const std::string &_s);

// Left and Right on MUSIC: one run of the volume at a time. The presses
// while one runs are added up, at most MOST steps either way, and go as one
// run when it ends; so a held arrow can't stack up runs and turn the
// speakers to full before the first one answers.
class VolumeSteps
{
public:
    static constexpr int MOST = 2;
    // _dir +1 louder, -1 quieter: the script's arguments to run now, or none
    // while one runs.
    std::vector<std::string> press(int _dir);
    // The run ended: the next one's arguments, or none (and then idle).
    std::vector<std::string> ended();
    // The run couldn't start: nothing is running.
    void reset();

private:
    bool running_ = false;
    int pending_ = 0;
};

} // namespace kitchen
