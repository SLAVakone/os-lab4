#ifndef DECODER_HPP
#define DECODER_HPP

#include <string>
#include <functional>

class Decoder {
public:
    using Callback = std::function<void(double)>;
    
    void set_callback(Callback cb) { callback_ = cb; }
    void feed(const char* buf, int n);
    
private:
    std::string tail_;
    bool dropping_ = false;
    Callback callback_;
    
    bool parse_number(const std::string& line, double& value);
};

#endif
