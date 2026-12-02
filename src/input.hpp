#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace uart {
enum Key : uint32_t {
    Escape=0x110000, Enter, Backspace, Tab, Up, Down, Left, Right,
    Home, End, PageUp, PageDown, Insert, Delete, Help, Function1,
    Function12=Function1+11
};
struct KeyEvent {
    uint32_t key = 0;
    bool pressed = false, repeat = false, ctrl = false, alt = false, shift = false;
};
// The kernel emits standard Fn keycodes and Cardputer-specific Sym codes.
class KeyTranslator {
    bool cardputer_;
    bool shift_l_=false, shift_r_=false, ctrl_l_=false, ctrl_r_=false;
    bool alt_l_=false, alt_r_=false, caps_=false;
public:
    explicit KeyTranslator(bool cardputer = false) : cardputer_(cardputer) {}
    KeyEvent translate(uint16_t code, int value);
    void reset();
};
class HoldEscape {
    bool down_ = false;
    uint64_t started_ = 0;
public:
    bool update(const KeyEvent& event, uint64_t now);
    bool expired(uint64_t now) const { return down_ && now-started_ >= 700; }
    bool down() const { return down_; }
};
class Keyboard {
    int fd_ = -1;
    KeyTranslator translator_;
    std::string explicit_path_;
    void open_device();
public:
    std::string error;
    explicit Keyboard(std::string path = {});
    ~Keyboard();
    void pump(const std::function<void(const KeyEvent&)>& handle);
};
}
