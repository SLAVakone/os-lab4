#ifndef STORAGE_HPP
#define STORAGE_HPP

#include <string>
#include <map>
#include <vector>

struct Aggregate {
    double sum = 0;
    long long count = 0;
    void add(double x) { sum += x; ++count; }
    double mean() const { return count > 0 ? sum / count : 0; }
};

class Storage {
public:
    bool init(const std::string& dir);

    bool on_measurement(long long t, double value);
    void on_measurement_test(long long t, double value);

    bool service(long long now);
    void service_test(long long now);

    bool recover();
    void recover_test(long long now);

    void cleanup(long long now);
    void cleanup_test(long long now);

    bool load_hourly();
    bool load_daily();
    bool load_raw_into(std::map<long long, Aggregate>& hours,
                       std::map<long long, Aggregate>& days,
                       long long now);

private:
    std::string dir_;
    std::map<long long, Aggregate> hours_;
    std::map<long long, Aggregate> days_;

    bool write_raw(long long t, double value);
    bool upsert_period(const std::string& file, long long k, const Aggregate& a);
    bool recover_at(long long now);
};

#endif
