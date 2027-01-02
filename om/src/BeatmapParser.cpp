#include "BeatmapParser.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <strings.h>
#include <sys/stat.h>
#include <vector>

static std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}

bool parseBeatmap(const std::string& dir, const std::string& file, Beatmap& m) {
    m = Beatmap();
    m.dir = dir;
    m.path = dir + "/" + file;
    FILE* f = fopen(m.path.c_str(), "rb");
    if (!f) return false;
    char buf[4096];
    std::string section;
    int mode = 0;
    while (fgets(buf, sizeof buf, f)) {
        std::string line = trim(buf);
        if (line.empty() || line.compare(0, 2, "//") == 0) continue;
        if (line[0] == '[') { section = line; continue; }
        size_t c = line.find(':');
        std::string key = c == std::string::npos ? "" : trim(line.substr(0, c));
        std::string val = c == std::string::npos ? "" : trim(line.substr(c + 1));
        if (section == "[General]") {
            if (key == "AudioFilename") m.audio = val;
            if (key == "AudioLeadIn") m.audioLeadIn = atoi(val.c_str());
            if (key == "Mode") mode = atoi(val.c_str());
        } else if (section == "[Metadata]") {
            if (key == "Title") m.title = val;
            if (key == "Artist") m.artist = val;
            if (key == "Creator") m.creator = val;
            if (key == "Version") m.version = val;
        } else if (section == "[Difficulty]") {
            if (key == "CircleSize") m.keys = (int)atof(val.c_str());
            if (key == "OverallDifficulty") m.od = (float)atof(val.c_str());
        } else if (section == "[TimingPoints]") {
            double t, beat;
            if (m.bpm == 0 && sscanf(line.c_str(), "%lf,%lf", &t, &beat) == 2 && beat > 0)
                m.bpm = (float)(60000.0 / beat);
        } else if (section == "[Events]" && line.compare(0, 4, "0,0,") == 0) {
            size_t first = line.find('"');
            size_t last = first == std::string::npos ? std::string::npos : line.find('"', first + 1);
            if (first != std::string::npos && last != std::string::npos) {
                std::string name = line.substr(first + 1, last - first - 1);
                bool safe = !name.empty() && name[0] != '/' && name[0] != '\\';
                size_t start = 0;
                while (safe && start < name.size()) {
                    size_t end = name.find_first_of("/\\", start);
                    std::string part = name.substr(start, end == std::string::npos
                                                               ? std::string::npos
                                                               : end - start);
                    if (part.empty() || part == "." || part == "..")
                        safe = false;
                    if (end == std::string::npos)
                        break;
                    start = end + 1;
                }
                if (safe) {
                    for (char& ch : name)
                        if (ch == '\\') ch = '/';
                    m.background = name;
                }
            }
        } else if (section == "[HitObjects]") {
            int x, y, time, type, sound;
            int n = sscanf(line.c_str(), "%d,%d,%d,%d,%d", &x, &y, &time, &type, &sound);
            if (n < 5 || m.keys <= 0) continue;
            int lane = std::max(0, std::min(m.keys - 1,
                                            (int)floor(x * (double)m.keys / 512.0)));
            int end = 0;
            if (type & 128) {
                size_t start = 0;
                for (int field = 0; field < 5; ++field) {
                    start = line.find(',', start);
                    if (start == std::string::npos)
                        break;
                    ++start;
                }
                if (start != std::string::npos && start < line.size()) {
                    char* endPtr = nullptr;
                    long parsed = strtol(line.c_str() + start, &endPtr, 10);
                    if (endPtr != line.c_str() + start)
                        end = (int)parsed;
                }
            }
            if (!(type & 128) || end <= time) end = 0;
            m.notes.push_back({time, end, lane});
        }
    }
    fclose(f);
    std::stable_sort(m.notes.begin(), m.notes.end(),
                     [](const Note& a, const Note& b) { return a.time < b.time; });
    return mode == 3 && (m.keys == 4 || m.keys == 7) && !m.notes.empty() && !m.audio.empty();
}

static void findBeatmaps(const std::string& dir, unsigned depth,
                         std::vector<Beatmap>& maps) {
    if (depth > 16)
        return;
    DIR* handle = opendir(dir.c_str());
    if (!handle)
        return;
    dirent* entry;
    while ((entry = readdir(handle)) != nullptr) {
        if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, ".."))
            continue;
        const std::string path = dir + "/" + entry->d_name;
        struct stat st {};
        if (lstat(path.c_str(), &st) != 0 || S_ISLNK(st.st_mode))
            continue;
        if (S_ISDIR(st.st_mode)) {
            findBeatmaps(path, depth + 1, maps);
            continue;
        }
        const size_t size = strlen(entry->d_name);
        if (!S_ISREG(st.st_mode) || size <= 4 ||
            strcasecmp(entry->d_name + size - 4, ".osu"))
            continue;
        Beatmap map;
        if (parseBeatmap(dir, entry->d_name, map))
            maps.push_back(map);
    }
    closedir(handle);
}

std::vector<Beatmap> scanSongs(const std::string& root) {
    std::vector<Beatmap> maps;
    findBeatmaps(root, 0, maps);
    std::stable_sort(maps.begin(), maps.end(), [](const Beatmap& a, const Beatmap& b) {
        if (a.artist != b.artist) return a.artist < b.artist;
        if (a.title != b.title) return a.title < b.title;
        return a.version < b.version;
    });
    return maps;
}
