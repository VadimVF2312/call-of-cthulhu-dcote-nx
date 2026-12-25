// Unattended test runs: COC_INPUT="6:start 12:a 14.5:down 20-25:ly+" presses buttons on port 0 at those seconds after
// the first poll, for 0.15 s or the given span. Unset, the pads are left alone.
#include "common/input_script.h"

#include <chrono>
#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>

#include "core/input.h"
#include "core/log.h"

namespace game {

namespace {

struct Step {
    double from = 0, to = 0;
    std::string key;
};

std::vector<Step> Parse() {
    std::vector<Step> steps;
    const char* text = std::getenv("COC_INPUT");
    std::istringstream in(text ? text : "");
    for (std::string word; in >> word;) {
        size_t colon = word.find(':'), dash = word.find('-');
        if (colon == std::string::npos) continue;
        Step s;
        s.from = std::atof(word.c_str());
        s.to = dash < colon ? std::atof(word.c_str() + dash + 1) : s.from + 0.15;
        s.key = word.substr(colon + 1);
        steps.push_back(s);
    }
    return steps;
}

void Press(input::Pad& p, const std::string& key) {
    static const char* const kButtons[] = {"up", "down", "left", "right", "start", "back", "l3", "r3"};
    static const char* const kAnalog[] = {"a", "b", "x", "y", "black", "white", "lt", "rt"};
    for (int i = 0; i < 8; i++) {
        if (key == kButtons[i]) p.buttons |= uint16_t(1 << i);
        if (key == kAnalog[i]) p.analog[i] = 0xFF;
    }
    if (key.size() != 3) return;
    int16_t v = key[2] == '-' ? -32767 : 32767;
    if (key.compare(0, 2, "lx") == 0) p.lx = v;
    if (key.compare(0, 2, "ly") == 0) p.ly = v;
    if (key.compare(0, 2, "rx") == 0) p.rx = v;
    if (key.compare(0, 2, "ry") == 0) p.ry = v;
}

}  // namespace

void ScriptedPad(int port, input::Pad& p) {
    using clock = std::chrono::steady_clock;
    static const std::vector<Step> steps = Parse();
    if (port != 0 || steps.empty()) return;
    static const clock::time_point start = clock::now();
    double t = std::chrono::duration<double>(clock::now() - start).count();
    p = {};  // a real controller does not disturb the run
    p.connected = true;
    for (const Step& s : steps)
        if (t >= s.from && t < s.to) Press(p, s.key);
}

}  // namespace game
