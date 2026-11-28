#pragma once
#include "core.hpp"
#include "input.hpp"
#include "terminal.hpp"
#include <lvgl.h>
#include <memory>

namespace uart {
class App {
    Settings settings_;
    Serial serial_;
    Capture capture_;
    PowerRails power_;
    Terminal terminal_;
    Terminal hex_terminal_;
    Terminal log_terminal_;
    LogDecoder log_decoder_;
    HoldEscape escape_;
    lv_obj_t *subtitle_, *state_, *mode_, *stats_, *body_, *footer_, *overlay_=nullptr;
    lv_obj_t *overlay_text_=nullptr;
    lv_obj_t *editor_error_=nullptr;
    int page_=0, selection_=0, edit_=0, action_=4;
    int confirm_power_=-1;
    std::string editor_, notice_;
    bool menu_dirty_=true, live_=false;
    bool typing_=false;
    uint64_t now_=0, rendered_=0, offset_=0;
    uint32_t scroll_key_=0;
    uint64_t scroll_started_=0;
    uint64_t power_refreshed_=0;
    uint64_t last_stats_rx_=0, last_stats_tx_=0;
    std::string hex_pending_;
    uint64_t hex_updated_=0;
    bool quit_=false;
    void layout();
    Terminal& receive_terminal();
    void render();
    void render_menu();
    void render_pins();
    void render_help();
    void render_actions();
    void render_baud();
    void render_power();
    void render_tools();
    void set_page(int page);
    void modify_setting(int direction);
    void activate_setting();
    void apply_baud(int baud);
    void power_toggle(int rail);
    void soft_key(int key);
    std::string setting_value(int index) const;
    void transmit(std::string_view bytes);
    void on_receive(std::string_view bytes);
    void flush_hex();
    void connect_toggle();
    void log_toggle();
    void open_editor(int kind, std::string value);
    void commit_editor();
    void close_overlay();
    static void draw_terminal(lv_event_t* event);
public:
    explicit App(bool demo=false, std::filesystem::path power_root="/sys/class/leds");
    ~App();
    bool quit() const { return quit_; }
    void tick(uint64_t now_ms);
    void handle(const KeyEvent& event);
    void message(const std::string& text);
    void shutdown();
    void preview(int page);
};
}
