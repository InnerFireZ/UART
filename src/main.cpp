#include "ui.hpp"
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <stdexcept>
#include <thread>
#if UART_DESKTOP
#include <SDL2/SDL.h>
#include <deque>
#include <mutex>
#endif

namespace {
volatile std::sig_atomic_t stop_requested=0;
void stop(int) { stop_requested=1; }
uint64_t milliseconds() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
void snapshot(const std::string& path) {
    lv_obj_update_layout(lv_screen_active());
    auto* image=lv_snapshot_take(lv_screen_active(),LV_COLOR_FORMAT_RGB888);
    if (!image) throw std::runtime_error("Could not capture UI");
    std::ofstream file(path,std::ios::binary);
    file << "P6\n" << image->header.w << ' ' << image->header.h << "\n255\n";
    for (uint32_t y=0;y<image->header.h;++y) {
        auto* row=image->data+y*image->header.stride;
        for (uint32_t x=0;x<image->header.w;++x) {
            const char rgb[]={static_cast<char>(row[x*3+2]),static_cast<char>(row[x*3+1]),static_cast<char>(row[x*3])};
            file.write(rgb,3);
        }
    }
    lv_draw_buf_destroy(image);
    if (!file) throw std::runtime_error("Cannot save screenshot: "+path);
}
#if UART_DESKTOP
std::deque<uart::KeyEvent> events;
std::mutex event_mutex;
int event_filter(void*,SDL_Event* event) {
    std::lock_guard<std::mutex> lock(event_mutex);
    if (event->type==SDL_QUIT || (event->type==SDL_WINDOWEVENT && event->window.event==SDL_WINDOWEVENT_CLOSE)) {
        stop_requested=1; return 0;
    }
    if (event->type==SDL_KEYDOWN || event->type==SDL_KEYUP) {
        auto& k=event->key;
        uart::KeyEvent e{0,event->type==SDL_KEYDOWN,k.repeat!=0,
            bool(k.keysym.mod&KMOD_CTRL),bool(k.keysym.mod&KMOD_ALT),bool(k.keysym.mod&KMOD_SHIFT)};
        switch(k.keysym.sym) {
            case SDLK_ESCAPE: e.key=uart::Escape; break;
            case SDLK_RETURN: case SDLK_KP_ENTER: e.key=uart::Enter; break;
            case SDLK_BACKSPACE: e.key=uart::Backspace; break;
            case SDLK_TAB: e.key=uart::Tab; break;
            case SDLK_UP: e.key=uart::Up; break; case SDLK_DOWN: e.key=uart::Down; break;
            case SDLK_LEFT: e.key=uart::Left; break; case SDLK_RIGHT: e.key=uart::Right; break;
            case SDLK_HOME: e.key=uart::Home; break; case SDLK_END: e.key=uart::End; break;
            case SDLK_PAGEUP: e.key=uart::PageUp; break; case SDLK_PAGEDOWN: e.key=uart::PageDown; break;
            case SDLK_INSERT: e.key=uart::Insert; break; case SDLK_DELETE: e.key=uart::Delete; break;
            case SDLK_HELP: e.key=uart::Help; break;
            default:
                if (k.keysym.sym>=SDLK_F1 && k.keysym.sym<=SDLK_F12) e.key=uart::Function1+k.keysym.sym-SDLK_F1;
                else if ((e.ctrl||e.alt) && k.keysym.sym>=32 && k.keysym.sym<=126) e.key=k.keysym.sym;
                break;
        }
        if (e.key) events.push_back(e);
    }
    if (event->type==SDL_TEXTINPUT) {
        const auto* s=reinterpret_cast<const unsigned char*>(event->text.text);
        while (*s) {
            uint32_t cp=*s++;
            if (cp>=0xc0 && cp<0xe0 && *s) { cp=(cp&31)<<6; cp|=*s++&63; }
            else if (cp>=0xe0 && cp<0xf0 && s[0] && s[1]) { cp=(cp&15)<<12; cp|=(s[0]&63)<<6; cp|=s[1]&63; s+=2; }
            else if (cp>=0xf0 && s[0] && s[1] && s[2]) { cp=(cp&7)<<18; cp|=(s[0]&63)<<12; cp|=(s[1]&63)<<6; cp|=s[2]&63; s+=3; }
            events.push_back({cp,true,false,false,false,false});
        }
    }
    return 1;
}
#endif
}
int main(int argc,char** argv) {
    try {
        bool demo=false; int page=0; std::string shot;
        for (int i=1;i<argc;++i) {
            std::string a=argv[i];
            if (a=="--demo") demo=true;
            else if (a=="--screenshot" && i+1<argc) shot=argv[++i];
            else if (a=="--page" && i+1<argc) {
                std::string p=argv[++i];
                if (p=="setup") page=1; else if (p=="pins") page=2; else if (p=="help") page=3;
                else if (p=="baud") page=4; else if (p=="power") page=5; else if (p=="tools") page=6;
                else if (p!="terminal") throw std::runtime_error("Page must be terminal, setup, pins, help, baud, power or tools");
            } else if (a=="--help") {
                puts("UART " UART_VERSION " / Cardputer Zero\nUsage: cardputer-uart [--demo] [--page terminal|setup|pins|help|baud|power|tools] [--screenshot image.ppm]\n4 Link, 5 Baud, 6 Power, 7 Tools, 8 Menu. Menus: F up, X down, Z left, C right.\nEnter types; Esc returns to controls. Hold Esc 700ms exits.\nINPUT_DEV and FBDEV override device paths. Demo never changes serial ports or power outputs.");
                return 0;
            } else throw std::runtime_error("Unknown option: "+a);
        }
        signal(SIGINT,stop); signal(SIGTERM,stop);
        lv_init(); lv_tick_set_cb([](){return static_cast<uint32_t>(milliseconds());});
#if UART_DESKTOP
        auto* display=lv_sdl_window_create(320,170);
        if (!display) throw std::runtime_error("Cannot create SDL display");
        lv_sdl_window_set_title(display,"UART / Cardputer Zero");
        lv_sdl_window_set_zoom(display,3);
        SDL_SetEventFilter(event_filter,nullptr); SDL_StartTextInput();
#else
        const char* fb=getenv("FBDEV"); if (!fb || !*fb) fb="/dev/fb0";
        std::ifstream check_fb(fb);
        if (!check_fb) throw std::runtime_error(std::string("Cannot access framebuffer: ")+fb);
        auto* display=lv_linux_fbdev_create();
        if (!display) throw std::runtime_error("Cannot create framebuffer display");
        lv_linux_fbdev_set_file(display,fb);
        if (lv_display_get_horizontal_resolution(display)!=320 || lv_display_get_vertical_resolution(display)!=170)
            throw std::runtime_error("UART needs the built-in 320x170 framebuffer; check FBDEV");
        const char* path=getenv("INPUT_DEV");
        uart::Keyboard keyboard(path?path:"");
#endif
        uart::App app(demo); app.preview(page);
#if !UART_DESKTOP
        if (!keyboard.error.empty()) throw std::runtime_error(keyboard.error);
#endif
        while (!stop_requested && !app.quit()) {
            app.tick(milliseconds());
            lv_timer_handler();
#if UART_DESKTOP
            std::deque<uart::KeyEvent> pending;
            { std::lock_guard<std::mutex> lock(event_mutex); pending.swap(events); }
            for (auto& e:pending) app.handle(e);
#else
            keyboard.pump([&app](const uart::KeyEvent& e){ app.handle(e); });
            if (!keyboard.error.empty()) throw std::runtime_error(keyboard.error);
#endif
            if (!shot.empty()) { snapshot(shot); break; }
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        app.shutdown();
#if UART_DESKTOP
        SDL_SetEventFilter(nullptr,nullptr);
#endif
        return 0;
    } catch (const std::exception& e) { fprintf(stderr,"UART: %s\n",e.what()); return 1; }
}
