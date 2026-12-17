#include "decoder.hpp"
#include <iostream>
#include <vector>

int run_test(const char* name, const std::vector<std::pair<const char*, int>>& blocks,
             const std::vector<double>& expected) {
    std::cout << "=== " << name << " ===\n";
    std::vector<double> results;
    Decoder dec;
    dec.set_callback([&](double v) {
        results.push_back(v);
        std::cout << "  -> " << v << "\n";
    });

    for (auto& [data, n] : blocks) {
        std::cout << "feeding " << n << " bytes: \"";
        for (int i = 0; i < n; ++i) {
            char c = data[i];
            if (c == '\r') std::cout << "\\r";
            else if (c == '\n') std::cout << "\\n";
            else std::cout << c;
        }
        std::cout << "\"\n";
        dec.feed(data, n);
    }

    bool ok = (results.size() == expected.size());
    if (ok) {
        for (size_t i = 0; i < results.size(); ++i) {
            if (results[i] != expected[i]) { ok = false; break; }
        }
    }
    std::cout << (ok ? "PASS" : "FAIL") << "\n\n";
    return ok ? 0 : 1;
}

int main() {
    int fails = 0;

    fails += run_test("Test 1: fragmented",
        {{"21.", 3}, {"5\r\n22.0\n2", 9}},
        {21.5, 22.0});

    fails += run_test("Test 2: simple",
        {{"3.0\n", 4}},
        {3.0});

    fails += run_test("Test 3: bad data",
        {{"bad\n12x\n", 7}},
        {});

    std::string longline(65, '9');
    fails += run_test("Test 4: long line then valid",
        {{longline.c_str(), 65}, {"\n5.0\n", 5}},
        {5.0});

    std::cout << "Total fails: " << fails << "\n";
    return fails;
}
