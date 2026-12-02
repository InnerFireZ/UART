#include "terminal.hpp"
#include <algorithm>
#include <cstring>
#include <new>

namespace uart {
Terminal::Terminal(int nr, int nc, std::function<void(std::string_view)> output)
    : vt_(vterm_new(nr,nc)), output_(std::move(output)), rows(nr), cols(nc) {
    if (!vt_) throw std::bad_alloc();
    vterm_set_utf8(vt_, 1);
    screen_ = vterm_obtain_screen(vt_);
    vterm_screen_enable_altscreen(screen_, 1);
    static const VTermScreenCallbacks callbacks = {
        [](VTermRect, void* u) { static_cast<Terminal*>(u)->dirty = true; return 1; },
        nullptr,
        [](VTermPos, VTermPos, int visible, void* u) {
            auto* t = static_cast<Terminal*>(u);
            t->cursor_visible = visible; t->dirty = true; return 1;
        },
        [](VTermProp prop, VTermValue* value, void* u) {
            auto* t = static_cast<Terminal*>(u);
            if (prop == VTERM_PROP_CURSORVISIBLE) t->cursor_visible = value->boolean;
            t->dirty = true; return 1;
        },
        nullptr, nullptr, pushline, popline,
        [](void* u) {
            auto* t = static_cast<Terminal*>(u);
            t->history_.clear(); t->scroll = 0; t->dirty = true; return 1;
        }
    };
    vterm_screen_set_callbacks(screen_, &callbacks, this);
    vterm_output_set_callback(vt_, [](const char* bytes, size_t len, void* u) {
        auto* t = static_cast<Terminal*>(u);
        if (t->output_ && !t->suppress_replies_) t->output_({bytes,len});
    }, this);
    vterm_screen_reset(screen_, 1);
}
Terminal::~Terminal() { vterm_free(vt_); }
int Terminal::pushline(int cols, const VTermScreenCell* cells, void* u) {
    auto* t = static_cast<Terminal*>(u);
    t->history_.emplace_back(cells, cells+cols);
    // shortcut: keep 1000 scrollback lines in RAM, raw captures preserve longer sessions.
    if (t->history_.size() > 1000) t->history_.pop_front();
    if (t->scroll) t->scroll = std::min(t->scroll+1, static_cast<int>(t->history_.size()));
    return 1;
}
int Terminal::popline(int cols, VTermScreenCell* cells, void* u) {
    auto* t = static_cast<Terminal*>(u);
    if (t->history_.empty()) return 0;
    std::fill(cells, cells+cols, VTermScreenCell{});
    auto& line = t->history_.back();
    std::copy_n(line.data(), std::min(cols,static_cast<int>(line.size())), cells);
    t->history_.pop_back();
    t->scroll = std::min(t->scroll, static_cast<int>(t->history_.size()));
    return 1;
}
void Terminal::feed(std::string_view bytes, bool reply) {
    struct RestoreReplies {
        bool& flag;
        bool previous;
        ~RestoreReplies() { flag=previous; }
    } restore{suppress_replies_,suppress_replies_};
    suppress_replies_ |= !reply;
    vterm_input_write(vt_,bytes.data(),bytes.size());
    vterm_screen_flush_damage(screen_); dirty = true;
}
void Terminal::clear() {
    history_.clear(); scroll = 0;
    vterm_screen_reset(screen_,1); dirty = true;
}
void Terminal::resize(int nr, int nc) {
    rows = nr; cols = nc;
    vterm_set_size(vt_,nr,nc); scroll = 0; dirty = true;
}
void Terminal::page(int delta) {
    scroll = std::clamp(scroll+delta,0,static_cast<int>(history_.size())); dirty = true;
}
VTermScreenCell Terminal::cell(int row, int col) const {
    VTermScreenCell c{};
    int relative = row-scroll;
    if (relative < 0) {
        int index = static_cast<int>(history_.size())+relative;
        if (index >= 0 && col < static_cast<int>(history_[index].size())) return history_[index][col];
    } else vterm_screen_get_cell(screen_, {relative,col}, &c);
    return c;
}
VTermPos Terminal::cursor() const {
    VTermPos pos{}; vterm_state_get_cursorpos(vterm_obtain_state(vt_), &pos); return pos;
}
void Terminal::key(VTermKey key, VTermModifier mod) { vterm_keyboard_key(vt_,key,mod); }
void Terminal::character(uint32_t c, VTermModifier mod) {
    // Serial shells expect legacy control bytes, not extended CSI-u keyboard sequences.
    if ((mod&VTERM_MOD_CTRL) && ((c>='@' && c<='_') || (c>='a' && c<='z') || c==' ' || c=='?')) {
        if (!output_) return;
        if (mod&VTERM_MOD_ALT) output_("\x1b");
        char byte=c=='?'?'\x7f':static_cast<char>(c&31);
        output_({&byte,1});
    } else vterm_keyboard_unichar(vt_,c,mod);
}
void Terminal::rgb(VTermColor& c) const { vterm_screen_convert_color_to_rgb(screen_,&c); }
}
