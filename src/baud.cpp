#include <asm/termbits.h>
#include <sys/ioctl.h>
#include <cerrno>
#include <cstring>
#include <stdexcept>

namespace uart {
int get_baud(int fd) {
    termios2 t{};
    if (ioctl(fd, TCGETS2, &t) < 0)
        throw std::runtime_error(std::string("Read UART speed: ") + strerror(errno));
    return static_cast<int>(t.c_ospeed);
}
void set_baud(int fd, int baud) {
    termios2 t{};
    if (ioctl(fd, TCGETS2, &t) < 0)
        throw std::runtime_error(std::string("Read UART speed: ") + strerror(errno));
    t.c_cflag = (t.c_cflag & ~CBAUD) | BOTHER;
    t.c_ispeed = t.c_ospeed = static_cast<unsigned>(baud);
    if (ioctl(fd, TCSETS2, &t) < 0)
        throw std::runtime_error(std::string("Set UART speed: ") + strerror(errno));
    if (ioctl(fd, TCGETS2, &t) < 0 || t.c_ispeed != static_cast<unsigned>(baud) ||
        t.c_ospeed != static_cast<unsigned>(baud))
        throw std::runtime_error("Driver did not accept the requested baud rate");
}
}
