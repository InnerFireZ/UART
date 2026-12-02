#pragma once
#include <vterm.h>
#include <deque>
#include <functional>
#include <string_view>
#include <vector>

namespace uart {
class Terminal {
    VTerm* vt_;
    VTermScreen* screen_;
    std::deque<std::vector<VTermScreenCell>> history_;
    std::function<void(std::string_view)> output_;
    bool suppress_replies_ = false;
    static int pushline(int cols, const VTermScreenCell* cells, void* user);
    static int popline(int cols, VTermScreenCell* cells, void* user);
public:
    int rows, cols, scroll = 0;
    bool cursor_visible = true;
    bool dirty = true;
    Terminal(int rows, int cols, std::function<void(std::string_view)> output);
    ~Terminal();
    Terminal(const Terminal&) = delete;
    void feed(std::string_view bytes, bool reply = true);
    void clear();
    void resize(int rows, int cols);
    void page(int delta);
    size_t history_size() const { return history_.size(); }
    VTermScreenCell cell(int row, int col) const;
    VTermPos cursor() const;
    void key(VTermKey key, VTermModifier mod = VTERM_MOD_NONE);
    void character(uint32_t code, VTermModifier mod = VTERM_MOD_NONE);
    void rgb(VTermColor& color) const;
};
}
