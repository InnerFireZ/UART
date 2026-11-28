#include "core.hpp"
#include <algorithm>
#include <array>
#include <cerrno>
#include <cstring>
#include <cstdio>
#include <exception>
#include <cstdlib>
#include <ctime>
#include <fcntl.h>
#include <fstream>
#include <iomanip>
#include <poll.h>
#include <sstream>
#include <stdexcept>
#include <sys/file.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace fs = std::filesystem;
namespace uart {
namespace {
constexpr const char* grove = "/sys/class/leds/grove_fun/brightness";
[[noreturn]] void fail(const std::string& what) {
    throw std::runtime_error(what + ": " + strerror(errno));
}
std::string read_file(const fs::path& path) {
    std::ifstream file(path);
    if (!file) throw std::runtime_error("Cannot read " + path.string());
    std::ostringstream out;
    out << file.rdbuf();
    return out.str();
}
void write_all(int fd, std::string_view data) {
    while (!data.empty()) {
        ssize_t n = write(fd, data.data(), data.size());
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) fail("Write");
        data.remove_prefix(static_cast<size_t>(n));
    }
}
void set_grove(std::string_view value) {
    int fd = open(grove, O_WRONLY | O_CLOEXEC);
    if (fd < 0) fail("Grove mode needs permission; see docs/HARDWARE.md");
    try { write_all(fd, value); }
    catch (...) { close(fd); throw; }
    close(fd);
}
fs::path user_path(const char* env, const char* suffix) {
    if (const char* p = getenv(env); p && *p) return fs::path(p) / "UART";
    const char* p = getenv("HOME");
    if (!p || !*p) throw std::runtime_error("HOME is not set");
    return fs::path(p) / suffix / "UART";
}
bool tty_path(const std::string& s) {
    return s.rfind("/dev/ttyS", 0) == 0 || s.rfind("/dev/ttyAMA", 0) == 0 ||
           s.rfind("/dev/ttyUSB", 0) == 0 || s.rfind("/dev/ttyACM", 0) == 0 ||
           s.rfind("/dev/serial", 0) == 0 || s.rfind("/dev/pts/", 0) == 0;
}
}
fs::path config_path() { return user_path("XDG_CONFIG_HOME", ".config") / "settings"; }
fs::path data_path() { return user_path("XDG_DATA_HOME", ".local/share"); }

void Settings::validate() const {
    if (hex && log_view) throw std::runtime_error("Choose one receive view");
    if (!tty_path(device) || device.size() > 256 || device.find_first_of("\r\n") != std::string::npos ||
        route < 0 || route > 2 || baud < 50 || baud > 4000000 || bits < 5 || bits > 8 ||
        parity < 0 || parity > 4 || stops < 1 || stops > 2 || flow < 0 || flow > 2 ||
        ending < 0 || ending > 3 || backspace < 0 || backspace > 1 || font < 0 || font > 1 || color > 0xffffff)
        throw std::runtime_error("Invalid UART settings");
    if (route != 2 && flow == 1)
        throw std::runtime_error("Header/Grove expose TX/RX only; RTS/CTS needs a USB adapter");
    if (rx_only && flow == 2)
        throw std::runtime_error("Receive only requires software flow control off to prevent automatic TX");
    if (route != 2 && device != "/dev/ttyS0" && device != "/dev/serial0" && device != "/dev/ttyAMA0")
        throw std::runtime_error("Select USB/custom for this device");
}
Settings Settings::load(const fs::path& path) {
    Settings s;
    if (!fs::exists(path)) return s;
    std::istringstream f(read_file(path));
    std::string key;
    while (f >> key) {
        if (key == "device") f >> std::quoted(s.device);
        else if (key == "route") f >> s.route;
        else if (key == "baud") f >> s.baud;
        else if (key == "bits") f >> s.bits;
        else if (key == "parity") f >> s.parity;
        else if (key == "stops") f >> s.stops;
        else if (key == "flow") f >> s.flow;
        else if (key == "ending") f >> s.ending;
        else if (key == "backspace") f >> s.backspace;
        else if (key == "font") f >> s.font;
        else if (key == "echo") f >> s.echo;
        else if (key == "rx_only") f >> s.rx_only;
        else if (key == "ansi") f >> s.ansi;
        else if (key == "hex") f >> s.hex;
        else if (key == "log_view") f >> s.log_view;
        else if (key == "color") f >> std::hex >> s.color >> std::dec;
        else throw std::runtime_error("Unknown setting: " + key);
        if (!f) throw std::runtime_error("Corrupt UART settings: " + key);
    }
    s.validate();
    return s;
}
void Settings::save(const fs::path& path) const {
    validate();
    fs::create_directories(path.parent_path());
    std::ostringstream out;
    out << "device " << std::quoted(device) << '\n';
#define SAVE(x) out << #x " " << x << '\n'
    SAVE(route); SAVE(baud); SAVE(bits); SAVE(parity); SAVE(stops); SAVE(flow);
    SAVE(ending); SAVE(backspace); SAVE(font); SAVE(echo); SAVE(rx_only); SAVE(ansi); SAVE(hex); SAVE(log_view);
#undef SAVE
    out << "color " << std::hex << color << '\n';
    std::string temp = path.string() + ".XXXXXX";
    int fd = mkstemp(temp.data());
    if (fd < 0) fail("Create settings");
    try {
        write_all(fd, out.str());
        if (fsync(fd) < 0) fail("Save settings");
        if (close(fd) < 0) { fd = -1; fail("Close settings"); }
        fd = -1;
        if (rename(temp.c_str(), path.c_str()) < 0) fail("Replace settings");
    } catch (...) { if (fd >= 0) close(fd); unlink(temp.c_str()); throw; }
}
std::string LogDecoder::feed(std::string_view bytes) {
    std::string text;
    for (char byte:bytes) {
        pending_+=byte;
        while (!pending_.empty()) {
            if (static_cast<unsigned char>(pending_[0])!=0x7e) { pending_.erase(0,1); continue; }
            if (pending_.size()<4) break;
            auto size=static_cast<unsigned char>(pending_[1]);
            if (size<8 || (pending_[0]^pending_[1]^pending_[2]^pending_[3])) {
                pending_.erase(0,1); continue;
            }
            if (pending_.size()<size) break;
            auto payload=std::string_view(pending_).substr(8,size-8);
            if (!payload.empty() && std::all_of(payload.begin(),payload.end(),[](unsigned char c){return c>=32 && c<=126;})) {
                text.append(payload); text.append("\r\n");
            }
            pending_.erase(0,size);
        }
    }
    return text;
}

std::vector<std::string> serial_devices() {
    std::vector<std::string> out;
    for (auto p : {"/dev/serial0", "/dev/ttyS0", "/dev/ttyAMA0"})
        if (fs::exists(p)) out.emplace_back(p);
    std::error_code error;
    for (const auto& p : fs::directory_iterator("/dev", error)) {
        auto name = p.path().filename().string();
        if (name.rfind("ttyUSB", 0) == 0 || name.rfind("ttyACM", 0) == 0) out.push_back(p.path());
    }
    return out;
}
std::string line_ending(int n) {
    static const std::array<std::string,4> endings = {"\r", "\n", "\r\n", ""};
    return endings.at(n);
}
std::string parse_hex(std::string_view s) {
    std::string out;
    int high = -1;
    for (unsigned char c : s) {
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') continue;
        int n = c >= '0' && c <= '9' ? c-'0' : c >= 'a' && c <= 'f' ? c-'a'+10 : c >= 'A' && c <= 'F' ? c-'A'+10 : -1;
        if (n < 0) throw std::runtime_error("Hex accepts pairs of 0-9 A-F, separated by spaces");
        if (high < 0) high = n;
        else { out += static_cast<char>(high * 16 + n); high = -1; }
    }
    if (high >= 0) throw std::runtime_error("Hex needs complete byte pairs");
    return out;
}
std::string hex_dump(std::string_view bytes, uint64_t offset) {
    std::ostringstream out;
    out << std::hex << std::setfill('0');
    for (size_t i=0; i<bytes.size(); i+=8) {
        out << std::setw(8) << offset+i << "  ";
        std::string ascii;
        for (size_t j=0; j<8; ++j) {
            if (i+j < bytes.size()) {
                unsigned char c = bytes[i+j];
                out << std::setw(2) << static_cast<unsigned>(c) << ' ';
                ascii += c >= 32 && c <=126 ? static_cast<char>(c) : '.';
            } else out << "   ";
        }
        out << ' ' << ascii << "\r\n";
    }
    return out.str();
}
Serial::~Serial() { disconnect(); }
void Serial::connect(const Settings& s) {
    s.validate();
    if (connected()) throw std::runtime_error("Disconnect before changing the serial format");
    cleanup_error.clear();
    fd_ = open(s.device.c_str(), (s.rx_only ? O_RDONLY : O_RDWR) | O_NOCTTY | O_NONBLOCK | O_CLOEXEC);
    if (fd_ < 0) fail("Open " + s.device + " (permissions: dialout; see Hardware help)");
    try {
        if (!isatty(fd_)) throw std::runtime_error("Selected device is not a serial tty");
        if (flock(fd_, LOCK_EX | LOCK_NB) < 0 || ioctl(fd_, TIOCEXCL) < 0) fail("UART is busy");
        if (tcgetattr(fd_, &original_) < 0) fail("Read serial format");
        original_baud_ = get_baud(fd_);
        have_original_ = true;
        rx_only_ = s.rx_only;
        original_lines_ = 0;
        if (ioctl(fd_, TIOCMGET, &original_lines_) < 0) original_lines_ = -1;
        termios t = original_;
        cfmakeraw(&t);
        t.c_cflag &= ~(CSIZE | PARENB | PARODD | CSTOPB | CRTSCTS | CMSPAR);
        const tcflag_t sizes[] = {CS5, CS6, CS7, CS8};
        t.c_cflag |= sizes[s.bits-5] | CLOCAL | CREAD;
        t.c_cflag &= ~HUPCL;
        t.c_iflag &= ~(INPCK | ISTRIP | IXON | IXOFF | IXANY);
        if (s.parity) {
            t.c_cflag |= PARENB;
            if (s.parity == 2 || s.parity == 3) t.c_cflag |= PARODD;
            if (s.parity >= 3) t.c_cflag |= CMSPAR;
            t.c_iflag |= INPCK;
        }
        if (s.stops == 2) t.c_cflag |= CSTOPB;
        if (s.flow == 1) t.c_cflag |= CRTSCTS;
        if (s.flow == 2) t.c_iflag |= IXON | IXOFF;
        t.c_cc[VMIN] = 1; t.c_cc[VTIME] = 0;
        if (tcsetattr(fd_, TCSANOW, &t) < 0) fail("Set serial format");
        set_baud(fd_, s.baud);
        termios actual{};
        if (tcgetattr(fd_, &actual) < 0) fail("Verify serial format");
        constexpr tcflag_t mask = CSIZE | PARENB | PARODD | CSTOPB | CRTSCTS | CMSPAR;
        if ((actual.c_cflag & mask) != (t.c_cflag & mask))
            throw std::runtime_error("Driver rejected data bits/parity/stop bits/flow settings");
        if (s.route == 1) {
            grove_original_ = read_file(grove);
            if (grove_original_.find_first_not_of("0\r\n ") != std::string::npos) {
                set_grove("0\n");
                grove_changed_ = true;
            }
        }
        received = transmitted = 0;
    } catch (...) { disconnect(); throw; }
}
void Serial::disconnect() {
    if (fd_ >= 0) {
        if (breaking_ && ioctl(fd_, TIOCCBRK) < 0) cleanup_error = "Could not release BREAK";
        if (have_original_ && tcsetattr(fd_, TCSANOW, &original_) < 0) cleanup_error = "Could not restore serial format";
        if (have_original_) {
            try { set_baud(fd_, original_baud_); }
            catch (const std::exception& e) { cleanup_error = e.what(); }
        }
        if (lines_changed_ && original_lines_ >= 0 && ioctl(fd_, TIOCMSET, &original_lines_) < 0)
            cleanup_error = "Could not restore modem lines";
        ioctl(fd_, TIOCNXCL);
        close(fd_); fd_ = -1;
    }
    have_original_ = breaking_ = lines_changed_ = false;
    pending_.clear();
    if (grove_changed_) {
        try { set_grove(grove_original_); }
        catch (const std::exception& e) { cleanup_error = e.what(); }
        grove_changed_ = false;
    }
}
void Serial::send(std::string_view bytes) {
    if (!connected()) throw std::runtime_error("Connect to a UART first");
    if (rx_only_) throw std::runtime_error("Receive only is on; TX is blocked");
    if (pending_.size()+bytes.size() > 65536) throw std::runtime_error("TX queue full; wait for the target");
    pending_.append(bytes);
}
void Serial::pump(const std::function<void(std::string_view)>& receive, uint64_t now) {
    if (!connected()) return;
    if (breaking_ && now >= break_end_) {
        if (ioctl(fd_, TIOCCBRK) < 0) fail("End BREAK");
        breaking_ = false;
    }
    pollfd p{fd_, static_cast<short>(POLLIN | (pending_.empty() ? 0 : POLLOUT)), 0};
    if (poll(&p, 1, 0) < 0) { if (errno == EINTR) return; fail("Poll UART"); }
    bool failed = p.revents & (POLLHUP | POLLERR | POLLNVAL);
    if (failed && !(p.revents & POLLIN)) throw std::runtime_error("Serial device disconnected or failed");
    if (!failed && (p.revents & POLLOUT) && !pending_.empty()) {
        ssize_t n = write(fd_, pending_.data(), pending_.size());
        if (n > 0) { transmitted += static_cast<uint64_t>(n); pending_.erase(0, static_cast<size_t>(n)); }
        else if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) fail("UART TX");
    }
    std::array<char,4096> buf{};
    for (size_t budget=0; budget<65536; budget+=buf.size()) {
        ssize_t n = read(fd_, buf.data(), buf.size());
        if (n > 0) { received += static_cast<uint64_t>(n); receive({buf.data(), static_cast<size_t>(n)}); }
        else if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)) break;
        else if (!n) throw std::runtime_error("Serial device closed");
        else fail("UART RX");
    }
    if (failed) throw std::runtime_error("Serial device disconnected after final RX data");
}
void Serial::send_break(uint64_t now) {
    if (fd_ < 0) throw std::runtime_error("Connect before sending BREAK");
    if (rx_only_) throw std::runtime_error("Receive only blocks BREAK");
    if (ioctl(fd_, TIOCSBRK) < 0) fail("Send BREAK");
    breaking_ = true; break_end_ = now+250;
}
void Serial::change_baud(int baud) {
    if (baud<50 || baud>4000000) throw std::runtime_error("Baud must be between 50 and 4000000");
    if (!connected()) throw std::runtime_error("Connect to a UART first");
    int queued=0;
    if (ioctl(fd_,TIOCOUTQ,&queued)<0) fail("Check UART TX queue");
    if (!pending_.empty() || queued || breaking_) throw std::runtime_error("Wait for TX/BREAK to finish before changing baud");
    int previous=get_baud(fd_);
    try { set_baud(fd_,baud); }
    catch (...) {
        auto original=std::current_exception();
        try { set_baud(fd_,previous); }
        catch (...) { disconnect(); throw std::runtime_error("Baud change failed; port closed because the previous speed could not be restored"); }
        std::rethrow_exception(original);
    }
}
int Serial::modem_lines() const {
    int lines = 0;
    if (fd_ < 0 || ioctl(fd_, TIOCMGET, &lines) < 0) fail("Modem lines unavailable");
    return lines;
}
void Serial::toggle_line(int bit) {
    if (rx_only_) throw std::runtime_error("Receive only blocks modem-line changes");
    int lines = modem_lines() ^ bit;
    if (ioctl(fd_, TIOCMSET, &lines) < 0) fail("Set modem line");
    lines_changed_ = true;
}
fs::path PowerRails::file(int rail) const {
    static const std::array<const char*,2> names={"ext_5v_out","grove_5v_out"};
    return root_/names.at(rail)/"brightness";
}
bool PowerRails::on(int rail) const {
    std::istringstream input(read_file(file(rail)));
    int value=-1; std::string extra;
    if (!(input>>value) || value<0 || value>255 || (input>>extra))
        throw std::runtime_error("Invalid 5V output status");
    return value!=0;
}
void PowerRails::set(int rail, bool value) {
    bool previous=on(rail);
    if (previous==value) return;
    int fd=open(file(rail).c_str(),O_WRONLY|O_TRUNC|O_CLOEXEC);
    if (fd<0) fail("5V output needs GPIO permission");
    if (value) enabled_.at(rail)=true;
    try { write_all(fd,value?"1\n":"0\n"); }
    catch (...) { close(fd); throw; }
    close(fd);
    if (on(rail)!=value) throw std::runtime_error("5V output did not accept the requested state");
    if (!value) enabled_.at(rail)=false;
}
void PowerRails::shutdown() {
    std::string errors;
    for (int rail=0;rail<2;++rail) if (enabled_[rail]) {
        try { set(rail,false); enabled_[rail]=false; }
        catch (const std::exception& e) { errors+=(errors.empty()?"":"; ")+std::string(e.what()); }
    }
    if (!errors.empty()) throw std::runtime_error("Could not switch off app-enabled 5V: "+errors);
}
PowerRails::~PowerRails() {
    try { shutdown(); }
    catch (const std::exception& e) { fprintf(stderr,"UART power cleanup: %s\n",e.what()); }
}
Capture::~Capture() { if (fd_ >= 0) close(fd_); }
void Capture::start(const fs::path& directory) {
    if (active()) return;
    fs::create_directories(directory);
    std::string pattern = (directory / "rx-XXXXXX.bin").string();
    fd_ = mkstemps(pattern.data(),4);
    if (fd_ < 0) fail("Create RX capture");
    fcntl(fd_, F_SETFD, FD_CLOEXEC);
    path = pattern; size_ = 0;
}
void Capture::stop() {
    if (fd_ < 0) return;
    int fd = fd_; fd_ = -1;
    int sync_error = fsync(fd) < 0 ? errno : 0;
    int close_error = close(fd) < 0 ? errno : 0;
    if (sync_error || close_error) { errno = sync_error ? sync_error : close_error; fail("Save capture"); }
}
void Capture::append(std::string_view bytes) {
    if (!active()) return;
    // shortcut: captures stop at 128 MiB, add rotation if longer sessions need it.
    if (size_+bytes.size() > 128*1024*1024) {
        stop(); throw std::runtime_error("Capture reached 128 MiB; start a new capture");
    }
    try { write_all(fd_, bytes); size_ += bytes.size(); }
    catch (...) { close(fd_); fd_ = -1; throw; }
}
}
