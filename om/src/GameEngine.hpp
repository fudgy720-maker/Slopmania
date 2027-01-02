#pragma once
#include "BeatmapParser.hpp"
#include <stdint.h>
enum Judge { MARV, PERF, GREAT, GOOD, BAD, MISS };
struct GameEngine {
    Beatmap map;
    size_t next[7];
    std::vector<int> lanes[7];             // note indices per lane
    bool holding[7], down[7];
    double flash[7];
    uint32_t mask[7];
    int count[6], combo, maxCombo, judged, total, endTime;
    double health, lastJudgeAt;
    Judge lastJudge;

    void start(const Beatmap& m, bool altLayout, const uint32_t* laneBindings = nullptr);
    void buttons(uint32_t prev, uint32_t cur, double t);
    void update(double t);
    double accuracy() const;               // 0..100
    int score() const;
    const char* grade() const;
    bool failed() const { return health <= 0; }
    bool finished(double t) const { return judged >= total && t > endTime + 1500; }
private:
    void press(int lane, double t);
    void release(int lane, double t);
    void judge(Judge j, double t);
    Judge rate(double error) const;
    double window(Judge j) const;
};
