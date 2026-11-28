#pragma once
#include <cstdint>
#include <array>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <termios.h>
#include <vector>

namespace uart {
struct Settings {
    std::string device = "/dev/ttyS0";
    int route = 0; // Header, Grove, USB/custom tty.
    int baud = 115200, bits = 8, parity = 0, stops = 1, flow = 0;
    int ending = 0, backspace = 1, font = 0;
    bool echo = false, rx_only = false, ansi = false, hex = false, log_view = false;
    uint32_t color = 0xffffff;
    void validate() const;
    static Settings load(const std::filesystem::path& path);
    void save(const std::filesystem::path& path) const;
};
std::filesystem::path config_path();
std::filesystem::path data_path();
std::vector<std::string> serial_devices();
std::string line_ending(int ending);
std::string parse_hex(std::string_view input);
std::string hex_dump(std::string_view bytes, uint64_t offset);
void set_baud(int fd, int baud);
int get_baud(int fd);

class LogDecoder {
    std::string pending_;
public:
    std::string feed(std::string_view bytes);
    void clear() { pending_.clear(); }
};

class Serial {
    int fd_ = -1;
    termios original_{};
    bool have_original_ = false, grove_changed_ = false, breaking_ = false;
    bool rx_only_ = false, lines_changed_ = false;
    int original_baud_ = 0, original_lines_ = -1;
    std::string grove_original_, pending_;
    uint64_t break_end_ = 0;
public:
    uint64_t received = 0, transmitted = 0;
    std::string cleanup_error;
    ~Serial();
    Serial() = default;
    Serial(const Serial&) = delete;
    Serial& operator=(const Serial&) = delete;
    void connect(const Settings& settings);
    void disconnect();
    bool connected() const { return fd_ >= 0; }
    void send(std::string_view bytes);
    void pump(const std::function<void(std::string_view)>& receive, uint64_t now_ms);
    void send_break(uint64_t now_ms);
    void change_baud(int baud);
    int modem_lines() const;
    void toggle_line(int bit);
};

class PowerRails {
    std::filesystem::path root_;
    std::array<bool,2> enabled_{};
    std::filesystem::path file(int rail) const;
public:
    // Header 5V OUT first, Grove 5V second. Neither changes UART's 3.3V logic.
    explicit PowerRails(std::filesystem::path root="/sys/class/leds") : root_(std::move(root)) {}
    PowerRails(const PowerRails&)=delete;
    PowerRails& operator=(const PowerRails&)=delete;
    ~PowerRails();
    bool on(int rail) const;
    bool enabled_here() const { return enabled_[0] || enabled_[1]; }
    void set(int rail, bool on);
    void shutdown();
};

class Capture {
    int fd_ = -1;
    uint64_t size_ = 0;
public:
    std::filesystem::path path;
    ~Capture();
    void start(const std::filesystem::path& directory);
    void stop();
    bool active() const { return fd_ >= 0; }
    void append(std::string_view bytes);
};
}
