#include "GameEngine.hpp"
#include "platform.h"
#include <algorithm>
#include <cmath>
#include <cstring>

void GameEngine::start(const Beatmap& m, bool alt, const uint32_t* laneBindings) {
    static const uint32_t FACE = SQUARE | TRIANGLE | CROSS | CIRCLE;
    static const uint32_t k4[2][4] = {{LEFT, DOWN, TRIANGLE, CIRCLE},
                                      {L1, LEFT | DOWN, FACE, R1}};
    static const uint32_t k7[2][7] = {{LEFT, UP, RIGHT, L1 | R1, SQUARE, TRIANGLE, CIRCLE},
                                      {LEFT, DOWN, RIGHT, CROSS, SQUARE, TRIANGLE, CIRCLE}};
    map = m;
    total = judged = combo = maxCombo = endTime = 0;
    memset(count, 0, sizeof count);
    health = 1;
    lastJudgeAt = -1e9;
    lastJudge = MARV;
    for (int i = 0; i < 7; i++) {
        lanes[i].clear();
        next[i] = 0;
        holding[i] = down[i] = false;
        flash[i] = -1e9;
        mask[i] = i >= m.keys ? 0 :
                  m.keys == 4 && laneBindings ? laneBindings[i] :
                  m.keys == 4 ? k4[alt][i] : k7[alt][i];
    }
    for (size_t i = 0; i < m.notes.size(); i++) {
        const Note& n = m.notes[i];
        lanes[n.lane].push_back((int)i);
        total += n.end ? 2 : 1;
        endTime = std::max(endTime, std::max(n.time, n.end));
    }
}

double GameEngine::window(Judge j) const {       // osu!mania windows in ms
    static const double base[6] = {16, 64, 97, 127, 151, 188};
    return j == MARV ? 16 : base[j] - 3 * map.od;
}
Judge GameEngine::rate(double e) const {
    for (int j = MARV; j < MISS; j++)
        if (e <= window((Judge)j)) return (Judge)j;
    return MISS;
}

void GameEngine::judge(Judge j, double t) {
    static const double hp[6] = {0.012, 0.01, 0.005, 0, -0.03, -0.06};
    count[j]++;
    judged++;
    combo = j == MISS ? 0 : combo + 1;
    maxCombo = std::max(maxCombo, combo);
    health = std::min(1.0, health + hp[j]);
    lastJudge = j;
    lastJudgeAt = t;
}

void GameEngine::press(int l, double t) {
    if (holding[l] || next[l] >= lanes[l].size()) return;
    const Note& n = map.notes[lanes[l][next[l]]];
    double d = t - n.time;
    if (d < -window(MISS)) return;         // too early to count
    Judge j = rate(std::fabs(d));
    judge(j, t);
    if (j != MISS) flash[l] = t;
    if (n.end && j != MISS) { holding[l] = true; return; }
    if (n.end) judge(MISS, t);             // the tail is lost with the head
    next[l]++;
}

void GameEngine::release(int l, double t) {
    if (!holding[l]) return;
    const Note& n = map.notes[lanes[l][next[l]]];
    double d = t - n.end;                  // tail windows are 1.5x wider
    Judge j = d < -window(BAD) * 1.5 ? MISS : std::min(rate(std::fabs(d) / 1.5), BAD);
    judge(j, t);
    if (j != MISS) flash[l] = t;
    holding[l] = false;
    next[l]++;
}

void GameEngine::buttons(uint32_t prev, uint32_t cur, double t) {
    update(t);
    for (int l = 0; l < map.keys; l++) {
        down[l] = cur & mask[l];
        if (cur & ~prev & mask[l]) press(l, t);
        else if (!down[l]) release(l, t);
    }
}

void GameEngine::update(double t) {
    for (int l = 0; l < map.keys; l++)
        while (next[l] < lanes[l].size()) {
            const Note& n = map.notes[lanes[l][next[l]]];
            if (holding[l]) {
                if (t <= n.end + window(BAD) * 1.5) break;
                judge(BAD, t);             // held far too long
                holding[l] = false;
            } else {
                if (t - n.time <= window(BAD)) break;
                judge(MISS, t);
                if (n.end) judge(MISS, t);
            }
            next[l]++;
        }
}

double GameEngine::accuracy() const {
    if (!judged) return 100;
    return (300.0 * (count[MARV] + count[PERF]) + 200 * count[GREAT] + 100 * count[GOOD]
            + 50 * count[BAD]) / (3.0 * judged);
}
int GameEngine::score() const {
    double s = 305.0 * count[MARV] + 300 * count[PERF] + 200 * count[GREAT]
             + 100 * count[GOOD] + 50 * count[BAD];
    return total ? (int)(1000000 * s / (305.0 * total)) : 0;
}
const char* GameEngine::grade() const {
    double a = accuracy();
    return a >= 100 ? "SS" : a >= 95 ? "S" : a >= 90 ? "A" : a >= 80 ? "B" : a >= 70 ? "C" : "D";
}
