#pragma once
#include <string>
#include <vector>
struct Note { int time, end, lane; };               // end == 0 for tap notes
struct Beatmap {
    std::string dir, path, audio, background, title, artist, creator, version;
    int keys = 0;
    int audioLeadIn = 0;
    float od = 5, bpm = 0;
    std::vector<Note> notes;
};
bool parseBeatmap(const std::string& dir, const std::string& file, Beatmap& out);
std::vector<Beatmap> scanSongs(const std::string& root);
