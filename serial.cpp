#include "serial.hpp"
#include <iostream>

#ifdef _WIN32
#include <windows.h>
static HANDLE port = INVALID_HANDLE_VALUE;
#else
#include <fcntl.h>
#include <unistd.h>
#include <termios.h>
#include <poll.h>
#include <cerrno>
static int fd = -1;
#endif

bool open_port(const std::string& name) {
#ifdef _WIN32
    std::string path = "\\\\.\\" + name;
    port = CreateFileA(path.c_str(), GENERIC_READ | GENERIC_WRITE,
                       0, nullptr, OPEN_EXISTING, 0, nullptr);
    if (port == INVALID_HANDLE_VALUE) {
        std::cerr << "Failed to open " << path << "\n";
        return false;
    }
    
    DCB dcb{};
    dcb.DCBlength = sizeof(dcb);
    if (!GetCommState(port, &dcb)) {
        CloseHandle(port);
        port = INVALID_HANDLE_VALUE;
        return false;
    }
    
    dcb.BaudRate = CBR_9600;
    dcb.ByteSize = 8;
    dcb.Parity = NOPARITY;
    dcb.StopBits = ONESTOPBIT;
    dcb.fBinary = TRUE;
    dcb.fParity = FALSE;
    dcb.fOutxCtsFlow = FALSE;
    dcb.fOutxDsrFlow = FALSE;
    dcb.fDsrSensitivity = FALSE;
    dcb.fOutX = FALSE;
    dcb.fInX = FALSE;
    dcb.fRtsControl = RTS_CONTROL_DISABLE;
    dcb.fDtrControl = DTR_CONTROL_DISABLE;
    dcb.fNull = FALSE;
    dcb.fAbortOnError = FALSE;
    
    if (!SetCommState(port, &dcb)) {
        CloseHandle(port);
        port = INVALID_HANDLE_VALUE;
        return false;
    }
    
    COMMTIMEOUTS tm{};
    tm.ReadIntervalTimeout = MAXDWORD;
    tm.ReadTotalTimeoutConstant = 200;
    tm.WriteTotalTimeoutConstant = 1000;
    
    if (!SetCommTimeouts(port, &tm)) {
        CloseHandle(port);
        port = INVALID_HANDLE_VALUE;
        return false;
    }
    
    return true;
#else
    fd = open(name.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (fd < 0) {
        std::cerr << "Failed to open " << name << ": " << strerror(errno) << "\n";
        return false;
    }
    
    termios tty{};
    if (tcgetattr(fd, &tty) != 0) {
        close(fd);
        fd = -1;
        return false;
    }
    
    cfmakeraw(&tty);
    cfsetispeed(&tty, B9600);
    cfsetospeed(&tty, B9600);
    
    tty.c_cflag &= ~(CSIZE | PARENB | CSTOPB);
    tty.c_cflag |= CS8 | CLOCAL | CREAD;
#ifdef CRTSCTS
    tty.c_cflag &= ~CRTSCTS;
#endif
    tty.c_iflag &= ~(IXON | IXOFF | IXANY);
    tty.c_cc[VMIN] = 0;
    tty.c_cc[VTIME] = 0;
    
    if (tcsetattr(fd, TCSANOW, &tty) != 0) {
        close(fd);
        fd = -1;
        return false;
    }
    
    return true;
#endif
}

int read_port(char* buf, int capacity) {
#ifdef _WIN32
    if (port == INVALID_HANDLE_VALUE) return -1;
    DWORD n = 0;
    if (!ReadFile(port, buf, capacity, &n, nullptr)) {
        std::cerr << "ReadFile error: " << GetLastError() << "\n";
        return -1;
    }
    return static_cast<int>(n);
#else
    if (fd < 0) return -1;
    
    pollfd item{fd, POLLIN, 0};
    int r = poll(&item, 1, 200);
    if (r < 0) return errno == EINTR ? 0 : -1;
    if (r == 0) return 0;
    if (item.revents & (POLLERR | POLLHUP | POLLNVAL)) return -1;
    if (!(item.revents & POLLIN)) return 0;
    
    ssize_t n = read(fd, buf, capacity);
    if (n < 0 && (errno == EAGAIN || errno == EINTR)) return 0;
    return static_cast<int>(n);
#endif
}

bool write_all(const char* buf, int size) {
#ifdef _WIN32
    if (port == INVALID_HANDLE_VALUE) return false;
    int offset = 0;
    while (offset < size) {
        DWORD written = 0;
        if (!WriteFile(port, buf + offset, size - offset, &written, nullptr)) {
            return false;
        }
        if (written == 0) break;
        offset += written;
    }
    return offset == size;
#else
    if (fd < 0) return false;
    int offset = 0;
    while (offset < size) {
        ssize_t n = write(fd, buf + offset, size - offset);
        if (n < 0) {
            if (errno == EAGAIN || errno == EINTR) continue;
            return false;
        }
        if (n == 0) break;
        offset += n;
    }
    return offset == size;
#endif
}

void close_port() {
#ifdef _WIN32
    if (port != INVALID_HANDLE_VALUE) {
        CloseHandle(port);
        port = INVALID_HANDLE_VALUE;
    }
#else
    if (fd >= 0) {
        close(fd);
        fd = -1;
    }
#endif
}
