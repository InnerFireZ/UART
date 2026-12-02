#include "ui.hpp"
#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <exception>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <sys/ioctl.h>

LV_FONT_DECLARE(mono10);
LV_FONT_DECLARE(mono12);

namespace uart {
namespace {
constexpr uint32_t red=0xff2347, white=0xf1f3f7, muted=0xa1a6b3;
const char* names[] = {"Connection", "Serial device", "Baud rate", "Data bits", "Parity", "Stop bits",
    "Flow control", "Enter sends", "Backspace", "Local echo", "Receive only", "Terminal font",
    "Text color", "Target ANSI colors", "Receive view", "Capture RX", "Send BREAK 250ms", "Toggle DTR", "Toggle RTS"};
constexpr int setting_count=sizeof(names)/sizeof(names[0]);
const char* parity_names[]={"None","Even","Odd","Mark","Space"};
const char* route_names[]={"Top CAP: G14 / G15","Grove (shared UART)","USB / custom tty"};
const char* ending_names[]={"CR","LF","CR + LF","None"};
lv_obj_t* label(lv_obj_t* parent, int x, int y, const char* text, uint32_t color=white, const lv_font_t* font=&lv_font_montserrat_10) {
    auto* l=lv_label_create(parent);
    lv_obj_set_pos(l,x,y); lv_label_set_text(l,text);
    lv_obj_set_style_text_font(l,font,0); lv_obj_set_style_text_color(l,lv_color_hex(color),0);
    return l;
}
lv_obj_t* panel(lv_obj_t* parent,int x,int y,int w,int h,uint32_t bg=0x000000,uint32_t border=0x000000) {
    auto* p=lv_obj_create(parent); lv_obj_remove_style_all(p);
    lv_obj_set_pos(p,x,y); lv_obj_set_size(p,w,h);
    lv_obj_set_style_bg_color(p,lv_color_hex(bg),0); lv_obj_set_style_bg_opa(p,LV_OPA_COVER,0);
    if (border) { lv_obj_set_style_border_color(p,lv_color_hex(border),0); lv_obj_set_style_border_width(p,1,0); }
    lv_obj_remove_flag(p,LV_OBJ_FLAG_SCROLLABLE);
    return p;
}
std::string color_hex(uint32_t color) { char s[8]; snprintf(s,sizeof(s),"#%06X",color); return s; }
std::string utf8(uint32_t cp) {
    if (cp < 0x80) return {static_cast<char>(cp)};
    if (cp < 0x800) return {static_cast<char>(0xc0|(cp>>6)),static_cast<char>(0x80|(cp&63))};
    if (cp < 0x10000) return {static_cast<char>(0xe0|(cp>>12)),static_cast<char>(0x80|((cp>>6)&63)),static_cast<char>(0x80|(cp&63))};
    return "?";
}
VTermModifier modifier(const KeyEvent& e) {
    return static_cast<VTermModifier>((e.ctrl?VTERM_MOD_CTRL:0)|(e.alt?VTERM_MOD_ALT:0)|(e.shift?VTERM_MOD_SHIFT:0));
}
}
App::App(bool demo,std::filesystem::path power_root)
    : power_(std::move(power_root)),
      terminal_(8,51,[this](std::string_view b) { if (!settings_.rx_only && serial_.connected()) transmit(b); }),
      hex_terminal_(8,51,{}), log_terminal_(8,51,{}) {
    try {
        if (!demo) {
            settings_=Settings::load(config_path());
            // The CAP UART buffer shares its supply with header 5VOUT.
            if (settings_.route==0) power_.set(0,true);
        }
    }
    catch (const std::exception& e) { notice_=e.what(); }
    auto* root=lv_screen_active(); lv_obj_remove_style_all(root);
    lv_obj_set_style_bg_color(root,lv_color_hex(0),0); lv_obj_set_style_bg_opa(root,LV_OPA_COVER,0);
    label(root,7,5,"UART",red,&lv_font_montserrat_14);
    mode_=label(root,54,8,"CONTROLS / ENTER TYPE",muted,&lv_font_montserrat_10);
    state_=label(root,242,7,"OFFLINE",muted,&lv_font_montserrat_10);
    panel(root,6,26,308,1,red);
    subtitle_=label(root,7,30,"",muted);
    lv_obj_set_width(subtitle_,210); lv_label_set_long_mode(subtitle_,LV_LABEL_LONG_DOT);
    stats_=label(root,219,30,"",muted);
    lv_obj_set_width(stats_,95); lv_label_set_long_mode(stats_,LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_align(stats_,LV_TEXT_ALIGN_RIGHT,0);
    body_=panel(root,6,44,308,104);
    lv_obj_add_event_cb(body_,draw_terminal,LV_EVENT_DRAW_MAIN,this);
    footer_=panel(root,6,149,308,20);
    layout();
    if (demo) {
        live_=true;
        terminal_.feed("\x1b[1;37m[ 0.000] UART console ready\x1b[0m\r\n"
            "[ 0.128] Booting embedded Linux...\r\n"
            "[ 0.412] Serial: 115200 baud / 8N1\r\n"
            "[ 0.850] Network interface eth0: up\r\n"
            "\r\nroot@device:~# uname -m\r\naarch64\r\nroot@device:~# ");
        last_stats_rx_=246;
    }
    render();
    if (!notice_.empty()) message(notice_);
}
App::~App() {
    try { shutdown(); } catch (...) {}
    lv_obj_clean(lv_screen_active());
}
void App::layout() {
    int height=settings_.font ? mono12.line_height : mono10.line_height;
    terminal_.resize(104/height,settings_.font?43:51);
    hex_terminal_.resize(104/height,settings_.font?43:51);
    log_terminal_.resize(104/height,settings_.font?43:51);
    menu_dirty_=true;
}
Terminal& App::receive_terminal() {
    return settings_.log_view?log_terminal_:settings_.hex?hex_terminal_:terminal_;
}
void App::set_page(int page) {
    scroll_key_=0;
    page_=page; action_=4; typing_=false; menu_dirty_=true;
    lv_obj_clean(body_); lv_obj_invalidate(body_);
    render();
}
std::string App::setting_value(int n) const {
    switch(n) {
        case 0: return route_names[settings_.route];
        case 1: return settings_.device;
        case 2: return std::to_string(settings_.baud);
        case 3: return std::to_string(settings_.bits);
        case 4: return parity_names[settings_.parity];
        case 5: return std::to_string(settings_.stops);
        case 6: return std::array<const char*,3>{"None","RTS / CTS (USB)","XON / XOFF"}[settings_.flow];
        case 7: return ending_names[settings_.ending];
        case 8: return settings_.backspace?"DEL 0x7F":"BS 0x08";
        case 9: return settings_.echo?"On":"Off";
        case 10: return settings_.rx_only?"On / TX blocked":"Off / full duplex";
        case 11: return settings_.font?"12 px / 43 columns":"10 px / 51 columns";
        case 12: return color_hex(settings_.color);
        case 13: return settings_.ansi?"Honor target colors":"Use text color";
        case 14: return settings_.log_view?"LOG packets / text":settings_.hex?"HEX + ASCII":"VT100 / ANSI";
        case 15: return capture_.active()?"Recording / stop":"Start raw capture";
        case 17: case 18:
            if (settings_.route!=2) return "USB adapter only";
            if (!serial_.connected()) return "Connect USB first";
            try { return serial_.modem_lines() & (n==17?TIOCM_DTR:TIOCM_RTS) ? "HIGH / asserted" : "LOW / inactive"; }
            catch (...) { return "Not supported"; }
        default: return "Enter to send";
    }
}
void App::render_menu() {
    lv_obj_clean(body_);
    int first=selection_/5*5;
    for (int i=first; i<std::min(first+5,setting_count); ++i) {
        auto* row=panel(body_,0,(i-first)*20,308,20,i==selection_?0x2b0711:0,i==selection_?red:0);
        label(row,5,4,names[i],i==selection_?white:muted);
        auto* value=label(row,134,4,setting_value(i).c_str(),i==selection_?red:white);
        lv_obj_set_width(value,167); lv_label_set_long_mode(value,LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_align(value,LV_TEXT_ALIGN_RIGHT,0);
    }
}
void App::render_pins() {
    lv_obj_clean(body_);
    label(body_,1,0,"TOP CAP HEADER",red);
    label(body_,1,16,"G14  TX  ---> Target RX  (pin 14)",white,&mono10);
    label(body_,1,30,"G15  RX  <--- Target TX  (pin 12)",white,&mono10);
    label(body_,1,44,"GND      ---- Target GND (pin 4)",white,&mono10);
    label(body_,1,61,"3.3V TTL signals / shared with Grove",muted);
    label(body_,1,76,"CAP UART needs power / pin 6 has 5V.",red);
    label(body_,1,90,"5VIN (pin 2) is an input. Do not use it.",muted);
}
void App::render_help() {
    lv_obj_clean(body_);
    const char* lines[]={"4 Link / Unlink  5 Baud  6 Power", "7 Tools  8 Menu  / keys below the LCD",
        "Controls: F/X scroll   Hold: top / bottom", "Tap Esc: controls   Hold Esc: quit",
        "Typing: Fn+F/X/Z/C sends arrow keys", "Ctrl+[: send ESC   Tab/Ctrl keys: target",
        "Controls: V cycles text / hex / LOG"};
    for (int i=0;i<7;++i) label(body_,1,i*14,lines[i],i==5?red:white);
}
void App::render_actions() {
    lv_obj_clean(footer_);
    if (edit_) {
        lv_label_set_text(mode_,"EDITING");
        label(footer_,2,4,edit_>=4?"Enter Send   Esc Cancel   Ctrl+U Clear":"Enter Apply   Esc Cancel   Ctrl+U Clear");
        return;
    }
    if (overlay_) lv_label_set_text(mode_,confirm_power_>=0?"CONFIRM POWER":"NOTICE");
    if (page_==0 && typing_ && !overlay_) {
        label(footer_,2,4,"Esc Controls   Fn+F/X/Z/C Arrows",red); return;
    }
    std::array<const char*,5> actions={"","","","",""};
    if (confirm_power_>=0) actions={"Cancel","","Enable","","Cancel"};
    else if (overlay_) actions={"Close","Up","Down","","Close"};
    else switch (page_) {
        case 0: actions={serial_.connected()||live_?"Unlink":"Link","Baud",power_.enabled_here()?"5V ON":"Power","Tools","Menu"}; break;
        case 1: actions={"Back","Prev","Next","Edit","Done"}; break;
        case 2: actions={"Back","Baud","Power","Tools","Menu"}; break;
        case 3: actions={"Back","Baud","Power","Pins","Menu"}; break;
        case 4: actions={"Back","Slower","Faster","Custom","Menu"}; break;
        case 5: actions={"Header","Grove","Info","Back","Menu"}; break;
        case 6: actions={"Send","Hex",capture_.active()?"Stop log":"Log","Pins","Menu"}; break;
    }
    for (int i=0;i<5;++i) {
        bool focused=!overlay_ && (page_==2 || page_==3 || page_==5 || page_==6) && action_==i+4;
        auto* chip=panel(footer_,i*62,0,60,20,focused?0x440d1c:0x17060c,focused?red:*actions[i]?0x652134:0x201016);
        std::string number=std::to_string(i+4);
        label(chip,3,3,number.c_str(),*actions[i]?red:muted,&lv_font_montserrat_12);
        auto* text=label(chip,14,5,actions[i],*actions[i]?white:muted);
        lv_obj_set_width(text,43); lv_label_set_long_mode(text,LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_align(text,LV_TEXT_ALIGN_CENTER,0);
    }
}
void App::render_baud() {
    lv_obj_clean(body_);
    auto text=std::to_string(settings_.baud)+" baud";
    label(body_,2,10,text.c_str(),white,&lv_font_montserrat_14);
    label(body_,2,43,"X/Z slower   F/C faster",white);
    label(body_,2,64,"Enter: custom rate",muted);
    label(body_,2,86,live_?"Preview":serial_.connected()?"Applied to connected port":"Saved",muted);
}
void App::render_power() {
    lv_obj_clean(body_);
    label(body_,2,1,"UART signals: 3.3V TTL",muted);
    auto state=[this](int rail) {
        if (live_) return std::string("OFF / demo");
        try { return std::string(power_.on(rail)?"ON":"OFF"); }
        catch (...) { return std::string("Unavailable"); }
    };
    label(body_,2,22,("4  CAP I/O + 5VOUT: "+state(0)).c_str(),action_==4?red:white);
    label(body_,2,40,("5  Grove red-wire 5V: "+state(1)).c_str(),action_==5?red:white);
    label(body_,2,59,"CAP auto-on / leave pin 6 unused for RX.",muted);
    label(body_,2,78,"App-enabled 5V turns off on exit.",muted);
}
void App::render_tools() {
    lv_obj_clean(body_);
    const char* lines[]={"4  Send text / command", "5  Send exact hex bytes", "6  Start / stop raw RX capture",
        "7  Top CAP pin guide", "8  Port, format, font and color"};
    for (int i=0;i<5;++i) label(body_,2,i*20,lines[i],action_==i+4?red:white);
}
void App::render() {
    const char* state=serial_.connected()||live_ ? (settings_.rx_only?"RX ONLY":"ONLINE") : "OFFLINE";
    lv_label_set_text(state_,state);
    lv_obj_set_style_text_color(state_,lv_color_hex(serial_.connected()||live_?red:muted),0);
    lv_label_set_text(mode_,page_!=0?"F/X/Z/C + ENTER":typing_?"TYPING / ESC CONTROLS":settings_.rx_only?
        (settings_.log_view?"LOG MONITOR":"MONITOR"):(settings_.log_view?"LOG / ENTER TO TYPE":"ENTER TO TYPE"));
    if (page_==0 && !typing_ && receive_terminal().scroll)
        lv_label_set_text(mode_,settings_.log_view?"LOG / HISTORY":settings_.hex?"HEX / HISTORY":"TEXT / HISTORY");
    lv_obj_set_style_text_color(mode_,lv_color_hex(typing_?red:muted),0);
    char counts[80];
    snprintf(counts,sizeof(counts),"R%llu T%llu",static_cast<unsigned long long>(live_?last_stats_rx_:serial_.received),static_cast<unsigned long long>(serial_.transmitted));
    lv_label_set_text(stats_,page_==0?counts:"");
    if (page_==0) {
        char sub[120];
        snprintf(sub,sizeof(sub),"%d %d%c%d | %s %s%s",settings_.baud,settings_.bits,"NEOMS"[settings_.parity],settings_.stops,
            settings_.route==2?"USB":"G14 TX G15 RX",capture_.active()?"REC ":"",receive_terminal().scroll?"SCROLL":"");
        lv_label_set_text(subtitle_,sub);
        if (menu_dirty_) lv_obj_clean(body_);
        lv_obj_invalidate(body_);
    } else if (page_==1) {
        std::string sub="SETUP / "+std::to_string(selection_+1)+" OF "+std::to_string(setting_count);
        lv_label_set_text(subtitle_,sub.c_str());
        if (menu_dirty_) render_menu();
    } else if (page_==2) {
        lv_label_set_text(subtitle_,"WIRING / CROSS TX TO RX");
        if (menu_dirty_) render_pins();
    } else if (page_==3) {
        lv_label_set_text(subtitle_,"KEYBOARD / QUICK REFERENCE");
        if (menu_dirty_) render_help();
    } else if (page_==4) {
        lv_label_set_text(subtitle_,"BAUD / TARGET SPEED");
        if (menu_dirty_) render_baud();
    } else if (page_==5) {
        lv_label_set_text(subtitle_,"POWER / CAP INTERFACE + 5V");
        if (menu_dirty_) render_power();
    } else if (page_==6) {
        lv_label_set_text(subtitle_,"TOOLS / SEND, CAPTURE, WIRING");
        if (menu_dirty_) render_tools();
    }
    render_actions();
    menu_dirty_=false; terminal_.dirty=hex_terminal_.dirty=log_terminal_.dirty=false;
}
void App::draw_terminal(lv_event_t* e) {
    auto* app=static_cast<App*>(lv_event_get_user_data(e));
    if (app->page_!=0) return;
    auto& t=app->receive_terminal();
    auto* layer=lv_event_get_layer(e);
    lv_area_t bounds{}; lv_obj_get_coords(app->body_,&bounds);
    auto* font=app->settings_.font?&mono12:&mono10;
    int cw=app->settings_.font?7:6, ch=font->line_height;
    auto cursor=t.cursor();
    for (int row=0; row<t.rows; ++row) for (int col=0; col<t.cols; ++col) {
        auto c=t.cell(row,col);
        uint32_t fg=app->settings_.color,bg=0;
        if (app->settings_.ansi) {
            if (!VTERM_COLOR_IS_DEFAULT_FG(&c.fg)) { auto color=c.fg; t.rgb(color); fg=(color.rgb.red<<16)|(color.rgb.green<<8)|color.rgb.blue; }
            if (!VTERM_COLOR_IS_DEFAULT_BG(&c.bg)) { auto color=c.bg; t.rgb(color); bg=(color.rgb.red<<16)|(color.rgb.green<<8)|color.rgb.blue; }
        }
        if (c.attrs.reverse) std::swap(fg,bg);
        bool is_cursor=!app->settings_.hex && !app->settings_.log_view && !t.scroll && t.cursor_visible && row==cursor.row && col==cursor.col;
        if (is_cursor) { bg=red; fg=0; }
        lv_area_t area={bounds.x1+col*cw,bounds.y1+row*ch,bounds.x1+(col+1)*cw-1,bounds.y1+(row+1)*ch-1};
        if (bg) {
            lv_draw_rect_dsc_t d; lv_draw_rect_dsc_init(&d); d.bg_color=lv_color_hex(bg);
            lv_draw_rect(layer,&d,&area);
        }
        if (c.chars[0] && c.chars[0]!=static_cast<uint32_t>(-1)) {
            auto cp=c.chars[0];
            // shortcut: bundled font covers Latin-1 and box drawing, add a Unicode font for other scripts.
            if (!((cp>=32 && cp<=255)||(cp>=0x2500 && cp<=0x257f))) cp='?';
            auto text=utf8(cp);
            lv_draw_label_dsc_t d; lv_draw_label_dsc_init(&d);
            d.font=font; d.color=lv_color_hex(fg); d.text=text.c_str(); d.text_local=1;
            if (c.attrs.underline) d.decor=LV_TEXT_DECOR_UNDERLINE;
            lv_draw_label(layer,&d,&area);
        }
    }
}
void App::message(const std::string& text) {
    close_overlay(); edit_=0; notice_=text;
    overlay_=panel(lv_screen_active(),8,28,304,120,0x0e0508,red);
    label(overlay_,9,7,"NOTICE",red,&lv_font_montserrat_12);
    auto* scroll=panel(overlay_,9,27,286,65,0x0e0508);
    lv_obj_add_flag(scroll,LV_OBJ_FLAG_SCROLLABLE);
    overlay_text_=label(scroll,0,0,text.c_str(),white);
    lv_obj_set_width(overlay_text_,280);
    lv_label_set_long_mode(overlay_text_,LV_LABEL_LONG_WRAP);
    label(overlay_,9,101,"F/X Scroll   Esc Close",muted);
    render_actions();
}
void App::close_overlay() {
    if (overlay_) { lv_obj_delete(overlay_); overlay_=nullptr; overlay_text_=nullptr; editor_error_=nullptr; }
    edit_=0;
    confirm_power_=-1;
    menu_dirty_=true;
}
void App::open_editor(int kind,std::string value) {
    close_overlay(); edit_=kind; editor_=std::move(value);
    overlay_=panel(lv_screen_active(),8,28,304,120,0x0e0508,red);
    const char* title=kind==1?"DEVICE / /dev/...":kind==2?"BAUD / 50 TO 4000000":kind==3?"TEXT COLOR / RRGGBB":kind==4?"SEND TEXT":"SEND HEX";
    label(overlay_,9,7,title,red,&lv_font_montserrat_12);
    overlay_text_=lv_textarea_create(overlay_); lv_obj_remove_style_all(overlay_text_);
    lv_obj_set_pos(overlay_text_,9,29); lv_obj_set_size(overlay_text_,286,59);
    lv_obj_set_style_text_font(overlay_text_,&mono10,0);
    lv_obj_set_style_text_color(overlay_text_,lv_color_hex(white),0);
    lv_obj_set_style_pad_all(overlay_text_,3,0);
    lv_obj_set_style_border_width(overlay_text_,1,0);
    lv_obj_set_style_border_color(overlay_text_,lv_color_hex(0x652134),0);
    lv_obj_set_style_bg_color(overlay_text_,lv_color_hex(red),LV_PART_CURSOR);
    lv_obj_set_style_bg_opa(overlay_text_,LV_OPA_COVER,LV_PART_CURSOR);
    lv_obj_add_state(overlay_text_,LV_STATE_FOCUSED);
    lv_textarea_set_max_length(overlay_text_,2048);
    lv_textarea_set_text(overlay_text_,editor_.c_str());
    lv_textarea_set_cursor_pos(overlay_text_,LV_TEXTAREA_CURSOR_LAST);
    editor_error_=label(overlay_,9,92,"",red);
    lv_obj_set_size(editor_error_,286,23); lv_label_set_long_mode(editor_error_,LV_LABEL_LONG_WRAP);
    render_actions();
}
void App::commit_editor() {
    if (edit_==4 || edit_==5) {
        auto bytes=edit_==5?parse_hex(editor_):editor_+line_ending(settings_.ending);
        transmit(bytes); close_overlay(); return;
    }
    auto next=settings_;
    if (edit_==1) next.device=editor_;
    if (edit_==2) {
        if (editor_.empty() || editor_.size()>7 || !std::all_of(editor_.begin(),editor_.end(),[](unsigned char c){return c>='0' && c<='9';}))
            throw std::runtime_error("Enter 50 to 4000000 baud");
        int baud=std::stoi(editor_);
        if (baud<50 || baud>4000000) throw std::runtime_error("Enter 50 to 4000000 baud");
        apply_baud(baud); close_overlay(); return;
    }
    if (edit_==3) {
        std::string s=editor_; if (!s.empty() && s[0]=='#') s.erase(0,1);
        if (s.size()!=6 || !std::all_of(s.begin(),s.end(),[](unsigned char c){return std::isxdigit(c);}))
            throw std::runtime_error("Text color must have six hex digits, for example FFFFFF");
        uint32_t c=static_cast<uint32_t>(std::stoul(s,nullptr,16));
        auto max=std::max({(c>>16)&255,(c>>8)&255,c&255});
        if (max<48) throw std::runtime_error("Choose a brighter text color for the black terminal");
        next.color=c;
    }
    next.validate(); if (!live_) next.save(config_path()); settings_=next; close_overlay(); menu_dirty_=true;
}
void App::transmit(std::string_view bytes) {
    if (settings_.rx_only) throw std::runtime_error("Receive only is on; TX is blocked");
    serial_.send(bytes);
    if (settings_.echo) terminal_.feed(bytes,false);
}
void App::flush_hex() {
    if (hex_pending_.empty()) return;
    hex_terminal_.feed(hex_dump(hex_pending_,offset_)); offset_+=hex_pending_.size(); hex_pending_.clear();
}
void App::on_receive(std::string_view bytes) {
    try { capture_.append(bytes); }
    catch (const std::exception& e) { message(e.what()); }
    terminal_.feed(bytes,!settings_.log_view);
    log_terminal_.feed(log_decoder_.feed(bytes));
    hex_pending_.append(bytes); hex_updated_=now_;
    while (hex_pending_.size()>=8) {
        hex_terminal_.feed(hex_dump(std::string_view(hex_pending_).substr(0,8),offset_));
        hex_pending_.erase(0,8); offset_+=8;
    }
}
void App::connect_toggle() {
    if (live_) throw std::runtime_error("Demo mode uses sample data; restart without --demo to connect hardware");
    if (serial_.connected()) {
        serial_.disconnect(); flush_hex();
        typing_=false;
        if (!serial_.cleanup_error.empty()) message(serial_.cleanup_error);
    } else {
        settings_.validate();
        if (settings_.route==0) power_.set(0,true);
        serial_.connect(settings_); log_decoder_.clear();
        terminal_.scroll=hex_terminal_.scroll=log_terminal_.scroll=0;
    }
    menu_dirty_=true;
}
void App::log_toggle() {
    if (capture_.active()) { capture_.stop(); message("RX capture saved:\n"+capture_.path.string()); }
    else { capture_.start(data_path()/"captures"); message("Recording raw RX bytes to:\n"+capture_.path.string()+"\nCtrl+G stops and saves. Limit: 128 MiB."); }
    menu_dirty_=true;
}
void App::modify_setting(int d) {
    if (selection_<=6 && selection_!=2 && serial_.connected()) throw std::runtime_error("Use 4 Link / Ctrl+O to disconnect before changing port or format");
    if (selection_==10 && serial_.connected()) throw std::runtime_error("Disconnect before changing receive-only mode");
    auto cycle=[d](int& n,int count,int base=0) { n=base+(n-base+d+count)%count; };
    switch(selection_) {
        case 0: cycle(settings_.route,3); if (settings_.route!=2) { settings_.device="/dev/ttyS0"; if (settings_.flow==1) settings_.flow=0; } break;
        case 1: {
            auto devs=serial_devices();
            if (devs.empty()) throw std::runtime_error("No serial devices found. Enter a /dev/... path, or check device UART setup.");
            auto it=std::find(devs.begin(),devs.end(),settings_.device);
            int index=it==devs.end()?0:static_cast<int>(it-devs.begin());
            index=(index+d+static_cast<int>(devs.size()))%static_cast<int>(devs.size());
            settings_.device=devs[index];
            if (settings_.device.find("ttyUSB")!=std::string::npos || settings_.device.find("ttyACM")!=std::string::npos) settings_.route=2;
            break;
        }
        case 2: {
            const std::vector<int> speeds={50,300,600,1200,2400,4800,9600,19200,38400,57600,115200,230400,460800,921600,1000000,1500000,2000000,3000000,4000000};
            auto it=d>0?std::upper_bound(speeds.begin(),speeds.end(),settings_.baud):std::lower_bound(speeds.begin(),speeds.end(),settings_.baud);
            if (d>0 && it==speeds.end()) --it;
            if (d<0 && it!=speeds.begin()) --it;
            apply_baud(*it); return;
        }
        case 3: cycle(settings_.bits,4,5); break;
        case 4: cycle(settings_.parity,5); break;
        case 5: cycle(settings_.stops,2,1); break;
        case 6:
            do { cycle(settings_.flow,3); }
            while ((settings_.route!=2 && settings_.flow==1) || (settings_.rx_only && settings_.flow==2));
            break;
        case 7: cycle(settings_.ending,4); break;
        case 8: cycle(settings_.backspace,2); break;
        case 9: settings_.echo=!settings_.echo; break;
        case 10: settings_.rx_only=!settings_.rx_only; if (settings_.rx_only && settings_.flow==2) settings_.flow=0; break;
        case 11: cycle(settings_.font,2); layout(); break;
        case 12: {
            const std::array<uint32_t,6> colors={0xffffff,0x71ffa0,0x55eaff,0xffd166,0xff4265,0xc6a0ff};
            auto it=std::find(colors.begin(),colors.end(),settings_.color);
            int i=it==colors.end()?0:static_cast<int>(it-colors.begin());
            settings_.color=colors[(i+d+6)%6]; break;
        }
        case 13: settings_.ansi=!settings_.ansi; break;
        case 14: {
            int view=settings_.log_view?2:settings_.hex?1:0;
            cycle(view,3); settings_.hex=view==1; settings_.log_view=view==2; break;
        }
        case 15: log_toggle(); return;
        case 16: if (settings_.rx_only) throw std::runtime_error("RX-only blocks BREAK"); serial_.send_break(now_); return;
        case 17: case 18:
            if (settings_.route!=2) throw std::runtime_error("RTS/DTR are only available on suitable USB serial adapters");
            if (settings_.rx_only) throw std::runtime_error("RX-only blocks modem-line changes");
            serial_.toggle_line(selection_==17?TIOCM_DTR:TIOCM_RTS); menu_dirty_=true; return;
    }
    settings_.validate(); if (!live_) settings_.save(config_path()); menu_dirty_=true;
}
void App::activate_setting() {
    if (selection_==1 && serial_.connected()) throw std::runtime_error("Disconnect before editing the serial device");
    if (selection_==1) open_editor(1,settings_.device);
    else if (selection_==2) open_editor(2,std::to_string(settings_.baud));
    else if (selection_==12) open_editor(3,color_hex(settings_.color));
    else modify_setting(1);
}
void App::apply_baud(int baud) {
    auto next=settings_; next.baud=baud; next.validate();
    if (serial_.connected()) serial_.change_baud(baud);
    log_decoder_.clear();
    settings_=next; menu_dirty_=true;
    if (!live_) settings_.save(config_path());
}
void App::power_toggle(int rail) {
    if (live_) throw std::runtime_error("Demo mode does not change hardware power");
    if (power_.on(rail)) { power_.set(rail,false); menu_dirty_=true; return; }
    message(rail==0?"Enable CAP UART + 5VOUT?\nPin 6 will output 5V. Leave it unused for RX-only. Do not backfeed a powered target.\nG14/G15 signals remain 3.3V.":
        "Enable Grove red-wire 5V?\nTarget must accept 5V. Do not backfeed an already powered target.\nG14/G15 signals remain 3.3V.");
    confirm_power_=rail; render_actions();
}
void App::soft_key(int key) {
    if (overlay_) {
        if (confirm_power_>=0 && key==6) {
            power_.set(confirm_power_,true); close_overlay();
        } else if (key==4 || key==8) close_overlay();
        else if (confirm_power_<0 && (key==5 || key==6) && overlay_text_)
            lv_obj_scroll_by(lv_obj_get_parent(overlay_text_),0,key==5?20:-20,LV_ANIM_OFF);
        return;
    }
    if (key==8) { set_page(page_==1?0:1); return; }
    if (page_==0) {
        if (key==4) connect_toggle();
        if (key==5) set_page(4);
        if (key==6) set_page(5);
        if (key==7) set_page(6);
    } else if (page_==1) {
        if (key==4) set_page(0);
        if (key==5) { selection_=(selection_+setting_count-1)%setting_count; menu_dirty_=true; }
        if (key==6) { selection_=(selection_+1)%setting_count; menu_dirty_=true; }
        if (key==7) activate_setting();
    } else if (page_==4) {
        if (key==4) set_page(0);
        if (key==5 || key==6) { selection_=2; modify_setting(key==5?-1:1); }
        if (key==7) open_editor(2,std::to_string(settings_.baud));
    } else if (page_==5) {
        if (key==4 || key==5) power_toggle(key-4);
        if (key==6) message("Top CAP printed pads:\nG14 = TX to target RX (pin 14)\nG15 = RX from target TX (pin 12)\nGND = ground (pin 4)\nCAP power enables UART + 5VOUT (pin 6). Leave pin 6 unused for RX-only.\nUART signals stay 3.3V TTL.");
        if (key==7) set_page(0);
    } else if (page_==6) {
        if (key==4) open_editor(4,"");
        if (key==5) open_editor(5,"");
        if (key==6) log_toggle();
        if (key==7) set_page(2);
    } else {
        if (key==4) set_page(0);
        if (key==5) set_page(4);
        if (key==6) set_page(5);
        if (key==7) set_page(page_==3?2:6);
    }
}
void App::handle(const KeyEvent& event) {
    auto e=event;
    if (!edit_ && (page_!=0 || overlay_ || !typing_) && !e.ctrl && !e.alt) {
        switch (e.key) {
            case 'f': case 'F': e.key=Up; break;
            case 'x': case 'X': e.key=Down; break;
            case 'z': case 'Z': e.key=Left; break;
            case 'c': case 'C': e.key=Right; break;
            default: break;
        }
    }
    try {
    if (scroll_key_ && (!e.pressed || e.key!=scroll_key_)) scroll_key_=0;
    bool tap=escape_.update(e,now_);
    if (e.key==Escape) {
        if (!tap) return;
        if (overlay_) { close_overlay(); return; }
        if (page_!=0) { set_page(0); return; }
        typing_=false; menu_dirty_=true;
        return;
    }
    if (!e.pressed || (e.repeat && e.key==Enter)) return;
        if (!edit_ && (overlay_ || page_!=0 || !typing_) && !e.ctrl && !e.alt && !e.shift && e.key>='4' && e.key<='8') {
            if (!e.repeat) {
                if (!overlay_) { action_=static_cast<int>(e.key-'0'); menu_dirty_=true; }
                soft_key(static_cast<int>(e.key-'0'));
            }
            return;
        }
        if (overlay_) {
            if (!edit_) {
                if (e.key==Enter) close_overlay();
                else if ((e.key==Up||e.key==Down) && overlay_text_)
                    lv_obj_scroll_by(lv_obj_get_parent(overlay_text_),0,e.key==Up?20:-20,LV_ANIM_OFF);
                return;
            }
            if (e.key==Enter) {
                try { commit_editor(); }
                catch (const std::exception& error) { lv_label_set_text(editor_error_,error.what()); }
                return;
            }
            if (e.key==Backspace) lv_textarea_delete_char(overlay_text_);
            else if (e.ctrl && (e.key=='u'||e.key=='U')) lv_textarea_set_text(overlay_text_,"");
            else if (!e.ctrl && !e.alt) {
                if (e.key==Left) lv_textarea_cursor_left(overlay_text_);
                else if (e.key==Right) lv_textarea_cursor_right(overlay_text_);
                else if (e.key==Up) lv_textarea_cursor_up(overlay_text_);
                else if (e.key==Down) lv_textarea_cursor_down(overlay_text_);
                else if (e.key==Home) lv_textarea_set_cursor_pos(overlay_text_,0);
                else if (e.key==End) lv_textarea_set_cursor_pos(overlay_text_,LV_TEXTAREA_CURSOR_LAST);
                else if (e.key==Delete) lv_textarea_delete_char_forward(overlay_text_);
                else if (e.key>=32 && e.key<127) lv_textarea_add_char(overlay_text_,e.key);
            }
            editor_=lv_textarea_get_text(overlay_text_);
            lv_label_set_text(editor_error_,""); return;
        }
        if (!typing_ && e.ctrl && !e.alt) {
            uint32_t k=e.key;
            if (k>='A' && k<='Z') k+=32;
            if (e.repeat && std::string("]ophglxy").find(static_cast<char>(k))!=std::string::npos) return;
            switch(k) {
                case ']': set_page(page_==1?0:1); return;
                case 'o': connect_toggle(); return;
                case 'p': set_page(page_==2?0:2); return;
                case 'h': set_page(page_==3?0:3); return;
                case 'g': log_toggle(); return;
                case 'l': terminal_.clear(); hex_terminal_.clear(); log_terminal_.clear(); log_decoder_.clear(); hex_pending_.clear(); return;
                case 'x': open_editor(4,""); return;
                case 'y': open_editor(5,""); return;
                default: break;
            }
        }
        if (e.key==Help || (!typing_ && e.key==Function1)) { set_page(page_==3?0:3); return; }
        if (page_==1) {
            if (e.key==Up) { selection_=(selection_+setting_count-1)%setting_count; menu_dirty_=true; }
            if (e.key==Down) { selection_=(selection_+1)%setting_count; menu_dirty_=true; }
            if ((e.key==Left || e.key==Right) && selection_<15) modify_setting(e.key==Left?-1:1);
            if (e.key==Enter) activate_setting();
            return;
        }
        if (page_==4) {
            if (e.key==Left || e.key==Right || e.key==Up || e.key==Down) {
                selection_=2; modify_setting(e.key==Left || e.key==Down?-1:1);
            }
            if (e.key==Enter) open_editor(2,std::to_string(settings_.baud));
            return;
        }
        if (page_!=0) {
            if (!e.ctrl && !e.alt) {
                if (e.key==Up || e.key==Left) { action_=action_==4?8:action_-1; menu_dirty_=true; }
                if (e.key==Down || e.key==Right) { action_=action_==8?4:action_+1; menu_dirty_=true; }
                if (e.key==Enter) soft_key(action_);
            }
            return;
        }
        auto& term=receive_terminal();
        if (!typing_) {
            if (e.key==PageUp || e.key==PageDown || (e.alt && (e.key==Up || e.key==Down))) {
                term.page((e.key==Up || e.key==PageUp)?term.rows:-term.rows); return;
            }
            if (e.key==Home || e.key==End) { term.page(e.key==Home?10000:-10000); return; }
            if (!e.ctrl && !e.alt && (e.key=='v' || e.key=='V')) { selection_=14; modify_setting(1); return; }
            if (!e.ctrl && !e.alt && (e.key==Up || e.key==Down)) {
                if (e.repeat) return;
                scroll_key_=e.key; scroll_started_=now_;
                term.page(e.key==Up?1:-1); return;
            }
            if (e.key==Enter) {
                if (settings_.rx_only) { term.page(-10000); menu_dirty_=true; return; }
                if (!serial_.connected() && !live_) throw std::runtime_error("Press 4 Link first, then Enter to type to the target");
                typing_=true; term.page(-10000); menu_dirty_=true;
            }
            return;
        }
        if (!serial_.connected() || settings_.rx_only) return;
        switch(e.key) {
            case Enter: transmit(line_ending(settings_.ending)); break;
            case Backspace: transmit(settings_.backspace?"\x7f":"\x08"); break;
            case Tab: terminal_.key(VTERM_KEY_TAB,modifier(e)); break;
            case Up: terminal_.key(VTERM_KEY_UP,modifier(e)); break;
            case Down: terminal_.key(VTERM_KEY_DOWN,modifier(e)); break;
            case Left: terminal_.key(VTERM_KEY_LEFT,modifier(e)); break;
            case Right: terminal_.key(VTERM_KEY_RIGHT,modifier(e)); break;
            case Home: terminal_.key(VTERM_KEY_HOME,modifier(e)); break;
            case End: terminal_.key(VTERM_KEY_END,modifier(e)); break;
            case PageUp: terminal_.key(VTERM_KEY_PAGEUP,modifier(e)); break;
            case PageDown: terminal_.key(VTERM_KEY_PAGEDOWN,modifier(e)); break;
            case Insert: terminal_.key(VTERM_KEY_INS,modifier(e)); break;
            case Delete: terminal_.key(VTERM_KEY_DEL,modifier(e)); break;
            default:
                if (e.key>=Function1 && e.key<=Function12)
                    terminal_.key(static_cast<VTermKey>(VTERM_KEY_FUNCTION(e.key-Function1+1)),modifier(e));
                else if (e.key<=0x10ffff) terminal_.character(e.key,modifier(e));
                break;
        }
    } catch (const std::exception& error) { message(error.what()); }
}
void App::tick(uint64_t now) {
    now_=now;
    if (escape_.expired(now)) { quit_=true; return; }
    // The Cardputer keypad has no EV_REP; time holds independently of repeat events.
    if (scroll_key_ && now-scroll_started_>=700) {
        if (page_==0 && !typing_ && !overlay_) receive_terminal().page(scroll_key_==Up?10000:-10000);
        scroll_key_=0;
    }
    if (page_==5 && !overlay_ && now-power_refreshed_>=1000) { menu_dirty_=true; power_refreshed_=now; }
    try { serial_.pump([this](std::string_view b){ on_receive(b); },now); }
    catch (const std::exception& e) {
        serial_.disconnect(); typing_=false; flush_hex(); message(e.what()); menu_dirty_=true;
    }
    if (!hex_pending_.empty() && now-hex_updated_>=100) flush_hex();
    bool stats=last_stats_rx_!=serial_.received || last_stats_tx_!=serial_.transmitted;
    if ((menu_dirty_ || terminal_.dirty || hex_terminal_.dirty || log_terminal_.dirty || stats) && now-rendered_>=40) {
        if (!live_) last_stats_rx_=serial_.received;
        last_stats_tx_=serial_.transmitted; render(); rendered_=now;
    }
}
void App::shutdown() {
    serial_.disconnect();
    std::exception_ptr error;
    try { power_.shutdown(); } catch (...) { error=std::current_exception(); }
    try { capture_.stop(); } catch (...) { if (!error) error=std::current_exception(); }
    if (!serial_.cleanup_error.empty()) fprintf(stderr,"UART cleanup: %s\n",serial_.cleanup_error.c_str());
    if (error) std::rethrow_exception(error);
}
void App::preview(int page) { set_page(page); }
}
