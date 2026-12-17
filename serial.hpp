#ifndef SERIAL_HPP
#define SERIAL_HPP

#include <string>

bool open_port(const std::string& name);
int read_port(char* buf, int capacity);
bool write_all(const char* buf, int size);
void close_port();

#endif
