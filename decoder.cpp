#include "decoder.hpp"
#include <sstream>
#include <locale>
#include <cmath>
#include <iostream>

void Decoder::feed(const char* buf, int n) {
    for (int i = 0; i < n; ++i) {
        char c = buf[i];
        if (c == '\n') {
            if (!dropping_) {
                if (!tail_.empty() && tail_.back() == '\r') {
                    tail_.pop_back();
                }
                double value;
                if (parse_number(tail_, value) && callback_) {
                    callback_(value);
                }
            }
            tail_.clear();
            dropping_ = false;
        } else if (!dropping_) {
            if (tail_.size() < 64) {
                tail_ += c;
            } else {
                tail_.clear();
                dropping_ = true;
            }
        }
    }
}

bool Decoder::parse_number(const std::string& line, double& value) {
    if (line.empty()) return false;
    
    std::istringstream in(line);
    in.imbue(std::locale::classic());
    
    if (!(in >> value) || !std::isfinite(value)) return false;
    
    in >> std::ws;
    return in.eof();
}
