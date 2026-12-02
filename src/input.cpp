#include "input.hpp"
#include <cerrno>
#include <cstring>
#include <filesystem>
#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <unistd.h>

namespace uart {
void KeyTranslator::reset() { *this = KeyTranslator(cardputer_); }
KeyEvent KeyTranslator::translate(uint16_t code, int v) {
    bool down = v != 0;
    if (code == KEY_LEFTSHIFT) shift_l_ = down;
    if (code == KEY_RIGHTSHIFT) shift_r_ = down;
    if (code == KEY_LEFTCTRL) ctrl_l_ = down;
    if (code == KEY_RIGHTCTRL) ctrl_r_ = down;
    if (code == KEY_LEFTALT) alt_l_ = down;
    if (code == KEY_RIGHTALT) alt_r_ = down;
    if (code == KEY_CAPSLOCK && v == 1) caps_ = !caps_;
    bool shift = shift_l_ || shift_r_;
    KeyEvent e{0,down,v==2,ctrl_l_||ctrl_r_,alt_l_||alt_r_,shift};
    if (cardputer_) {
        // M5Stack's keypad map lists both the current codes and the older codes.
        static constexpr struct { uint16_t code, legacy; char symbol; } symbols[] = {
            {26,183,'!'},{27,184,'@'},{39,185,'#'},{40,186,'$'},{41,187,'%'},
            {43,188,'^'},{51,189,'&'},{52,190,'*'},{53,191,'('},{94,192,')'},
            {55,193,'~'},{69,194,'`'},{70,212,'_'},{71,196,'-'},{72,195,'+'},
            {73,209,'='},{74,201,'['},{75,202,']'},{76,199,'{'},{77,200,'}'},
            {79,211,';'},{80,210,':'},{81,216,'\''},{82,217,'"'},
            {83,214,'<'},{85,215,'>'},{86,198,'\\'},{89,233,'|'},
            {90,231,','},{91,232,'.'},{92,197,'/'},{93,213,'?'}
        };
        for (auto s : symbols) if (code == s.code || code == s.legacy) {
            e.key=s.symbol; e.shift=false; return e;
        }
    }
    if (code >= KEY_F1 && code <= KEY_F10) { e.key=Function1+code-KEY_F1; return e; }
    if (code == KEY_F11 || code == KEY_F12) { e.key=Function12+code-KEY_F12; return e; }
    static const std::pair<uint16_t,char> letters[] = {
        {KEY_A,'a'},{KEY_B,'b'},{KEY_C,'c'},{KEY_D,'d'},{KEY_E,'e'},{KEY_F,'f'},
        {KEY_G,'g'},{KEY_H,'h'},{KEY_I,'i'},{KEY_J,'j'},{KEY_K,'k'},{KEY_L,'l'},
        {KEY_M,'m'},{KEY_N,'n'},{KEY_O,'o'},{KEY_P,'p'},{KEY_Q,'q'},{KEY_R,'r'},
        {KEY_S,'s'},{KEY_T,'t'},{KEY_U,'u'},{KEY_V,'v'},{KEY_W,'w'},{KEY_X,'x'},
        {KEY_Y,'y'},{KEY_Z,'z'}
    };
    for (auto [key,c] : letters) if (code == key) { e.key = (shift != caps_) ? c-32 : c; return e; }
    const struct { uint16_t key; char normal, shifted; } chars[] = {
        {KEY_1,'1','!'},{KEY_2,'2','@'},{KEY_3,'3','#'},{KEY_4,'4','$'},
        {KEY_5,'5','%'},{KEY_6,'6','^'},{KEY_7,'7','&'},{KEY_8,'8','*'},
        {KEY_9,'9','('},{KEY_0,'0',')'},{KEY_MINUS,'-','_'},{KEY_EQUAL,'=','+'},
        {KEY_LEFTBRACE,'[','{'},{KEY_RIGHTBRACE,']','}'},{KEY_BACKSLASH,'\\','|'},
        {KEY_SEMICOLON,';',':'},{KEY_APOSTROPHE,'\'','"'},{KEY_GRAVE,'`','~'},
        {KEY_COMMA,',','<'},{KEY_DOT,'.','>'},{KEY_SLASH,'/','?'},{KEY_SPACE,' ',' '}
    };
    for (auto c : chars) if (code == c.key) { e.key = shift ? c.shifted : c.normal; return e; }
    switch (code) {
        case KEY_ESC: e.key=Escape; break;
        case KEY_ENTER: case KEY_KPENTER: e.key=Enter; break;
        case KEY_BACKSPACE: e.key=Backspace; break;
        case KEY_TAB: e.key=Tab; break;
        case KEY_UP: e.key=Up; break; case KEY_DOWN: e.key=Down; break;
        case KEY_LEFT: e.key=Left; break; case KEY_RIGHT: e.key=Right; break;
        case KEY_HOME: e.key=Home; break; case KEY_END: e.key=End; break;
        case KEY_PAGEUP: e.key=PageUp; break; case KEY_PAGEDOWN: e.key=PageDown; break;
        case KEY_INSERT: e.key=Insert; break; case KEY_DELETE: e.key=Delete; break;
        case KEY_HELP: e.key=Help; break;
        default: break;
    }
    return e;
}
bool HoldEscape::update(const KeyEvent& e, uint64_t now) {
    if (e.key != Escape) return false;
    if (e.pressed && !down_) { down_=true; started_=now; }
    if (!e.pressed && down_) {
        bool tap = now-started_ < 700;
        down_=false; return tap;
    }
    return false;
}
Keyboard::Keyboard(std::string path) : explicit_path_(std::move(path)) { open_device(); }
Keyboard::~Keyboard() { if (fd_ >= 0) close(fd_); }
void Keyboard::open_device() {
    std::vector<std::string> paths;
    if (!explicit_path_.empty()) paths.push_back(explicit_path_);
    else {
        paths.push_back("/dev/input/by-path/platform-3f804000.i2c-event");
        std::error_code ec;
        for (auto& p : std::filesystem::directory_iterator("/dev/input",ec))
            if (p.path().filename().string().rfind("event",0) == 0) paths.push_back(p.path());
    }
    for (auto& path : paths) {
        int fd = open(path.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0) continue;
        unsigned long bits[KEY_MAX/(8*sizeof(long))+1]{};
        auto has = [&](int key) { return bits[key/(8*sizeof(long))] & (1UL << (key%(8*sizeof(long)))); };
        if (ioctl(fd,EVIOCGBIT(EV_KEY,sizeof(bits)),bits) >= 0 && has(KEY_A) && has(KEY_ENTER) && has(KEY_ESC)) {
            char name[128]{};
            translator_ = KeyTranslator(ioctl(fd,EVIOCGNAME(sizeof(name)-1),name) >= 0 && std::strcmp(name,"tca8418c") == 0);
            fd_=fd; error.clear(); return;
        }
        close(fd);
    }
    error = "No keyboard access; check input group / INPUT_DEV";
}
void Keyboard::pump(const std::function<void(const KeyEvent&)>& handle) {
    if (fd_ < 0) return;
    input_event e{};
    for (int i=0; i<256; ++i) {
        ssize_t n=read(fd_,&e,sizeof(e));
        if (n < 0 && (errno==EAGAIN || errno==EINTR)) break;
        if (n != sizeof(e)) {
            error="Keyboard disconnected; restart UART"; close(fd_); fd_=-1; break;
        }
        if (e.type==EV_SYN && e.code==SYN_DROPPED) {
            // Resync modifiers after an evdev overrun; never leave Ctrl/Shift stuck.
            translator_.reset();
            unsigned long held[KEY_MAX/(8*sizeof(long))+1]{};
            if (ioctl(fd_,EVIOCGKEY(sizeof(held)),held) >= 0)
                for (int key : {KEY_LEFTSHIFT,KEY_RIGHTSHIFT,KEY_LEFTCTRL,KEY_RIGHTCTRL,KEY_LEFTALT,KEY_RIGHTALT})
                    if (held[key/(8*sizeof(long))] & (1UL << (key%(8*sizeof(long))))) translator_.translate(key,1);
        }
        if (e.type==EV_KEY) {
            auto translated=translator_.translate(e.code,e.value);
            if (translated.key) handle(translated);
        }
    }
}
}
