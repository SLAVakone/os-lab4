#include "serial.hpp"
#include "decoder.hpp"
#include "storage.hpp"
#include <iostream>
#include <chrono>
#include <csignal>

static volatile bool running = true;

void signal_handler(int) {
    running = false;
}

static long long unix_now() {
    return std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
}

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "Usage: " << argv[0] << " <port>\n";
        std::cerr << "Linux:   " << argv[0] << " /dev/pts/3\n";
        std::cerr << "Windows: " << argv[0] << " COM5\n";
        return 1;
    }

    signal(SIGINT, signal_handler);

    Storage storage;
    if (!storage.init(".")) {
        std::cerr << "Failed to init storage\n";
        return 1;
    }
    if (!storage.recover()) {
        std::cerr << "Failed to recover state\n";
        return 1;
    }
    storage.service(unix_now());
    storage.cleanup(unix_now());

    Decoder decoder;
    bool write_failed = false;
    decoder.set_callback([&](double value) {
        if (!storage.on_measurement(unix_now(), value)) {
            std::cerr << "Fatal: cannot write raw.csv, stopping\n";
            write_failed = true;
            running = false;
        }
    });

    if (!open_port(argv[1])) {
        std::cerr << "Failed to open port\n";
        return 1;
    }

    std::cout << "Logger started on " << argv[1] << "\n";

    auto last_cleanup = std::chrono::steady_clock::now();
    char buf[256];
    while (running) {
        int n = read_port(buf, sizeof(buf));
        if (n < 0) {
            std::cerr << "Read error\n";
            break;
        }
        if (n > 0) {
            decoder.feed(buf, n);
        }

        long long now = unix_now();
        storage.service(now);

        auto steady = std::chrono::steady_clock::now();
        if (steady - last_cleanup >= std::chrono::seconds(60)) {
            storage.cleanup(now);
            last_cleanup = steady;
        }
    }

    storage.service(unix_now());
    close_port();
    std::cout << "Logger stopped\n";
    return write_failed ? 1 : 0;
}
