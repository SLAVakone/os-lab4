#include "storage.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

namespace fs = std::filesystem;

static void clear_dir(const std::string& dir) {
    std::error_code ec;
    fs::create_directories(dir, ec);
    for (const auto& e : fs::directory_iterator(dir, ec)) {
        std::string ext = e.path().extension().string();
        if (ext == ".csv" || ext == ".tmp") fs::remove(e.path(), ec);
    }
}

static std::string read_file(const std::string& path) {
    std::ifstream in(path);
    if (!in.is_open()) return "";
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

int main() {
    const std::string dir = "./test_storage";
    int fails = 0;

    {
        std::cout << "=== Test 1: Hour boundary ===\n";
        clear_dir(dir);
        Storage s;
        s.init(dir);
        long long hour_start = 3600000;
        s.on_measurement_test(hour_start + 3590, 10);
        s.on_measurement_test(hour_start + 3595, 14);
        s.on_measurement_test(hour_start + 3600, 20);
        s.service_test(hour_start + 3600);
        std::string content = read_file(dir + "/hourly.csv");
        std::cout << "hourly.csv:\n" << content << "\n";
        bool ok = content.find(std::to_string(hour_start) + ",2,12.00") != std::string::npos;
        std::cout << (ok ? "PASS" : "FAIL") << "\n\n";
        if (!ok) ++fails;
    }

    {
        std::cout << "=== Test 2: No data ===\n";
        clear_dir(dir);
        Storage s;
        s.init(dir);
        long long hour_start = 7200000;
        s.on_measurement_test(hour_start + 100, 5);
        s.service_test(hour_start + 3600);
        std::string content = read_file(dir + "/hourly.csv");
        std::cout << "hourly.csv:\n" << content << "\n";
        bool ok = content.find(std::to_string(hour_start) + ",1,5.00") != std::string::npos;
        std::cout << (ok ? "PASS" : "FAIL") << "\n\n";
        if (!ok) ++fails;
    }

    {
        std::cout << "=== Test 3: Day ===\n";
        clear_dir(dir);
        Storage s;
        s.init(dir);
        long long day_start = 8640000;
        s.on_measurement_test(day_start + 100, 10);
        s.on_measurement_test(day_start + 200, 30);
        s.on_measurement_test(day_start + 300, 30);
        s.on_measurement_test(day_start + 400, 30);
        s.service_test(day_start + 86400);
        std::string content = read_file(dir + "/daily.csv");
        std::cout << "daily.csv:\n" << content << "\n";
        bool ok = content.find(std::to_string(day_start) + ",4,25.00") != std::string::npos;
        std::cout << (ok ? "PASS" : "FAIL") << "\n\n";
        if (!ok) ++fails;
    }

    {
        std::cout << "=== Test 4: Raw cleanup ===\n";
        clear_dir(dir);
        Storage s;
        s.init(dir);
        long long now = 1700000000;
        s.on_measurement_test(now - 86400 - 100, 1);
        s.on_measurement_test(now - 86400 - 50, 2);
        s.on_measurement_test(now - 86400, 3);
        s.on_measurement_test(now - 100, 4);
        s.cleanup_test(now);
        std::string content = read_file(dir + "/raw.csv");
        std::cout << "raw.csv after cleanup:\n" << content << "\n";
        bool has_old = content.find(std::to_string(now - 86400 - 100)) != std::string::npos;
        bool has_boundary = content.find(std::to_string(now - 86400)) != std::string::npos;
        bool has_recent = content.find(std::to_string(now - 100)) != std::string::npos;
        bool ok = !has_old && has_boundary && has_recent;
        std::cout << (ok ? "PASS" : "FAIL") << "\n\n";
        if (!ok) ++fails;
    }

    {
        std::cout << "=== Test 5: Restart ===\n";
        clear_dir(dir);
        long long hour_start = 1699999200;   // кратно 3600
        {
            Storage s1;
            s1.init(dir);
            s1.on_measurement_test(hour_start + 100, 10);
            s1.on_measurement_test(hour_start + 200, 20);
        }
        Storage s2;
        s2.init(dir);
        s2.recover_test(hour_start + 300);
        s2.on_measurement_test(hour_start + 300, 30);
        s2.service_test(hour_start + 3600);
        std::string content = read_file(dir + "/hourly.csv");
        std::cout << "hourly.csv after recovery:\n" << content << "\n";
        bool ok = content.find(std::to_string(hour_start) + ",3,20.00") != std::string::npos;
        std::cout << (ok ? "PASS" : "FAIL") << "\n\n";
        if (!ok) ++fails;
    }

    std::cout << "Total fails: " << fails << "\n";
    return fails;
}
