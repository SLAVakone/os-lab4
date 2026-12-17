#include "serial.hpp"
#include <iostream>
#include <sstream>
#include <iomanip>
#include <locale>
#include <thread>
#include <chrono>

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "Usage: " << argv[0] << " <port>\n";
        return 1;
    }
    
    if (!open_port(argv[1])) {
        std::cerr << "Failed to open port\n";
        return 1;
    }
    
    std::cout << "Simulator started on " << argv[1] << "\n";
    
    for (int i = 0; i < 20; ++i) {
        double value = 20.0 + (i % 5) * 0.5;
        
        std::ostringstream out;
        out.imbue(std::locale::classic());
        out << std::fixed << std::setprecision(2) << value << "\n";
        std::string msg = out.str();
        
        if (!write_all(msg.data(), static_cast<int>(msg.size()))) {
            std::cerr << "Write failed\n";
            break;
        }
        
        std::cout << "Sent: " << msg;
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
    
    close_port();
    std::cout << "Simulator stopped\n";
    return 0;
}
