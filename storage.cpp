#include "storage.hpp"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <locale>
#include <sstream>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {

const char* RAW_HEADER = "timestamp,temp";
const char* PERIOD_HEADER = "start,count,mean";

bool is_data_line(const std::string& s) {
    return !s.empty() && std::isdigit(static_cast<unsigned char>(s[0]));
}

long long key_of(const std::string& line) {
    return std::strtoll(line.c_str(), nullptr, 10);
}

bool read_data_lines(const std::string& file, std::vector<std::string>& lines) {
    std::ifstream in(file);
    if (!in.is_open()) return false;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (is_data_line(line)) lines.push_back(line);
    }
    return true;
}

bool replace_file(const std::string& tmp, const std::string& file) {
#ifdef _WIN32
    return MoveFileExA(tmp.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
#else
    return std::rename(tmp.c_str(), file.c_str()) == 0;
#endif
}

bool write_lines(const std::string& file, const std::string& header,
                 const std::vector<std::string>& lines) {
    std::string tmp = file + ".tmp";
    {
        std::ofstream out(tmp, std::ios::trunc);
        if (!out.is_open()) return false;
        out << header << "\n";
        for (const auto& l : lines) out << l << "\n";
        out.flush();
        if (!out.good()) {
            out.close();
            std::remove(tmp.c_str());
            return false;
        }
    }
    if (!replace_file(tmp, file)) {
        std::cerr << "Failed to replace " << file << "\n";
        std::remove(tmp.c_str());
        return false;
    }
    return true;
}

bool parse_period(const std::string& line, long long& k, long long& count, double& mean) {
    std::istringstream iss(line);
    iss.imbue(std::locale::classic());
    char c1 = 0, c2 = 0;
    if (!(iss >> k >> c1 >> count >> c2 >> mean)) return false;
    return c1 == ',' && c2 == ',' && count > 0;
}

bool to_utc(long long t, std::tm& out) {
    std::time_t tt = static_cast<std::time_t>(t);
#ifdef _WIN32
    return gmtime_s(&out, &tt) == 0;
#else
    return gmtime_r(&tt, &out) != nullptr;
#endif
}

long long from_utc(std::tm tm) {
#ifdef _WIN32
    return static_cast<long long>(_mkgmtime(&tm));
#else
    return static_cast<long long>(timegm(&tm));
#endif
}

int days_in_month(int year, int mon0) {
    static const int d[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    bool leap = (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
    if (mon0 == 1 && leap) return 29;
    return d[mon0];
}

long long month_ago_hour(long long now) {
    std::tm tm{};
    if (!to_utc(now, tm)) return 0;
    int year = tm.tm_year + 1900;
    int mon = tm.tm_mon - 1;
    if (mon < 0) { mon = 11; --year; }
    int mday = std::min(tm.tm_mday, days_in_month(year, mon));
    std::tm r{};
    r.tm_year = year - 1900;
    r.tm_mon = mon;
    r.tm_mday = mday;
    r.tm_hour = tm.tm_hour;
    r.tm_min = 0;
    r.tm_sec = 0;
    return from_utc(r);
}

long long year_start(long long now) {
    std::tm tm{};
    if (!to_utc(now, tm)) return 0;
    std::tm r{};
    r.tm_year = tm.tm_year;
    r.tm_mon = 0;
    r.tm_mday = 1;
    return from_utc(r);
}

bool filter_file(const std::string& file, const std::string& header, long long cutoff) {
    std::vector<std::string> lines;
    if (!read_data_lines(file, lines)) return true;
    std::vector<std::string> kept;
    for (const auto& l : lines)
        if (key_of(l) >= cutoff) kept.push_back(l);
    if (kept.size() == lines.size()) return true;
    return write_lines(file, header, kept);
}

}  // namespace

bool Storage::init(const std::string& dir) {
    dir_ = dir;
    return true;
}

bool Storage::write_raw(long long t, double value) {
    std::string file = dir_ + "/raw.csv";
    bool need_header;
    {
        std::ifstream chk(file);
        need_header = !chk.is_open() || chk.peek() == std::ifstream::traits_type::eof();
    }
    std::ofstream out(file, std::ios::app);
    if (!out.is_open()) return false;

    std::ostringstream line;
    line.imbue(std::locale::classic());
    line << t << "," << std::fixed << std::setprecision(2) << value << "\n";

    if (need_header) out << RAW_HEADER << "\n";
    out << line.str();
    out.flush();
    return out.good();
}

bool Storage::on_measurement(long long t, double value) {
    if (!write_raw(t, value)) {
        std::cerr << "Failed to write raw.csv\n";
        return false;
    }
    long long hour = (t / 3600) * 3600;
    long long day = (t / 86400) * 86400;
    hours_[hour].add(value);
    days_[day].add(value);
    return true;
}

void Storage::on_measurement_test(long long t, double value) {
    on_measurement(t, value);
}

bool Storage::upsert_period(const std::string& file, long long k, const Aggregate& a) {
    std::vector<std::string> lines;
    read_data_lines(file, lines);

    lines.erase(std::remove_if(lines.begin(), lines.end(),
                               [k](const std::string& l) { return key_of(l) == k; }),
                lines.end());

    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << k << "," << a.count << "," << std::fixed << std::setprecision(2) << a.mean();
    lines.push_back(out.str());

    std::sort(lines.begin(), lines.end(),
              [](const std::string& x, const std::string& y) { return key_of(x) < key_of(y); });

    return write_lines(file, PERIOD_HEADER, lines);
}

bool Storage::service(long long now) {
    bool ok = true;

    for (auto it = hours_.begin(); it != hours_.end();) {
        if (it->first + 3600 <= now) {
            if (upsert_period(dir_ + "/hourly.csv", it->first, it->second)) {
                it = hours_.erase(it);
            } else {
                ok = false;
                ++it;
            }
        } else {
            ++it;
        }
    }

    for (auto it = days_.begin(); it != days_.end();) {
        if (it->first + 86400 <= now) {
            if (upsert_period(dir_ + "/daily.csv", it->first, it->second)) {
                it = days_.erase(it);
            } else {
                ok = false;
                ++it;
            }
        } else {
            ++it;
        }
    }

    return ok;
}

void Storage::service_test(long long now) { service(now); }

bool Storage::load_hourly() {
    std::vector<std::string> lines;
    if (!read_data_lines(dir_ + "/hourly.csv", lines)) return true;
    for (const auto& l : lines) {
        long long k, count;
        double mean;
        if (parse_period(l, k, count, mean)) {
            Aggregate a;
            a.count = count;
            a.sum = mean * count;
            hours_[k] = a;
        } else {
            std::cerr << "Bad line in hourly.csv: " << l << "\n";
        }
    }
    return true;
}

bool Storage::load_daily() {
    std::vector<std::string> lines;
    if (!read_data_lines(dir_ + "/daily.csv", lines)) return true;
    for (const auto& l : lines) {
        long long k, count;
        double mean;
        if (parse_period(l, k, count, mean)) {
            Aggregate a;
            a.count = count;
            a.sum = mean * count;
            days_[k] = a;
        } else {
            std::cerr << "Bad line in daily.csv: " << l << "\n";
        }
    }
    return true;
}

bool Storage::load_raw_into(std::map<long long, Aggregate>& hours,
                            std::map<long long, Aggregate>& days,
                            long long /*now*/) {
    std::vector<std::string> lines;
    if (!read_data_lines(dir_ + "/raw.csv", lines)) return true;
    for (const auto& l : lines) {
        std::istringstream iss(l);
        iss.imbue(std::locale::classic());
        long long t;
        double v;
        char c = 0;
        if (iss >> t >> c >> v && c == ',') {
            hours[(t / 3600) * 3600].add(v);
            days[(t / 86400) * 86400].add(v);
        }
    }
    return true;
}

bool Storage::recover_at(long long now) {
    if (!load_hourly()) return false;
    if (!load_daily()) return false;

    std::map<long long, Aggregate> raw_hours, raw_days;
    if (!load_raw_into(raw_hours, raw_days, now)) return false;

    for (auto& kv : raw_hours) {
        if (hours_.find(kv.first) == hours_.end()) hours_[kv.first] = kv.second;
    }

    for (auto& kv : raw_days) {
        long long k = kv.first;
        if (days_.find(k) != days_.end()) continue;
        Aggregate sum;
        for (auto& h : hours_) {
            if (h.first >= k && h.first < k + 86400) {
                sum.sum += h.second.sum;
                sum.count += h.second.count;
            }
        }
        days_[k] = sum;
    }
    return true;
}

bool Storage::recover() {
    long long now = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    return recover_at(now);
}

void Storage::recover_test(long long now) { recover_at(now); }

void Storage::cleanup(long long now) {
    if (!service(now)) {
        std::cerr << "Cleanup skipped: failed to save closed periods\n";
        return;
    }

    if (!filter_file(dir_ + "/raw.csv", RAW_HEADER, now - 86400))
        std::cerr << "Failed to clean raw.csv\n";
    if (!filter_file(dir_ + "/hourly.csv", PERIOD_HEADER, month_ago_hour(now)))
        std::cerr << "Failed to clean hourly.csv\n";
    if (!filter_file(dir_ + "/daily.csv", PERIOD_HEADER, year_start(now)))
        std::cerr << "Failed to clean daily.csv\n";
}

void Storage::cleanup_test(long long now) { cleanup(now); }
