#include "core.hpp"
#include "input.hpp"
#include "terminal.hpp"
#include <cassert>
#include <cerrno>
#include <fstream>
#include <fcntl.h>
#include <iostream>
#include <linux/input.h>
#include <pty.h>
#include <sys/stat.h>
#include <unistd.h>

using namespace uart;
template<class F> void rejects(F f) { bool threw=false; try { f(); } catch (...) { threw=true; } assert(threw); }
int main() {
    char dir[]="/tmp/uart-test-XXXXXX"; assert(mkdtemp(dir));
    std::filesystem::path root=dir;
    Settings s; s.device="/dev/pts/1"; s.route=2; s.baud=123456; s.color=0x55eaff;
    s.save(root/"settings"); auto copy=Settings::load(root/"settings");
    assert(copy.device==s.device && copy.baud==123456 && copy.color==0x55eaff);
    struct stat st{}; assert(stat((root/"settings").c_str(),&st)==0 && (st.st_mode&0777)==0600);
    { std::ofstream f(root/"bad"); f<<"baud nonsense"; } rejects([&]{Settings::load(root/"bad");});
    { auto bad=s; bad.baud=0; rejects([&]{bad.validate();}); }
    { auto bad=s; bad.route=0; bad.flow=1; rejects([&]{bad.validate();}); }
    { auto bad=s; bad.rx_only=true; bad.flow=2; rejects([&]{bad.validate();}); }
    { auto bad=s; bad.device="/tmp/not-a-tty"; rejects([&]{bad.validate();}); }
    { auto log_settings=s; log_settings.log_view=true; log_settings.save(root/"log-settings");
      assert(Settings::load(root/"log-settings").log_view);
      log_settings.hex=true; rejects([&]{log_settings.validate();}); }
    { std::ofstream(root/"legacy")<<"hex 1\n"; auto legacy=Settings::load(root/"legacy");
      assert(legacy.hex && !legacy.log_view); }
    assert(parse_hex("00 ff 41\n7f")==std::string("\0\xff\x41\x7f",4));
    rejects([]{parse_hex("A");}); rejects([]{parse_hex("ZZ");});
    assert(line_ending(0)=="\r" && line_ending(1)=="\n" && line_ending(2)=="\r\n" && line_ending(3).empty());
    auto dump=hex_dump(std::string("\0A\xff",3),16);
    assert(dump.find("00000010")!=std::string::npos && dump.find("00 41 ff")!=std::string::npos && dump.find(".A.")!=std::string::npos);

    // LOG uses an eight-byte header, byte-count length and XOR header check.
    auto packet=[](std::string_view payload) {
        std::string bytes(8,'\0'); bytes[0]=0x7e; bytes[1]=static_cast<char>(8+payload.size());
        bytes[2]=0x21; bytes[3]=bytes[0]^bytes[1]^bytes[2]; bytes.append(payload); return bytes;
    };
    const auto binary=packet(std::string("\0\x80\xff~",4));
    const auto text=packet("LOG ready");
    const auto stream=std::string("noise\x7e\x07\0\0",9)+packet("")+binary+text+packet("next message");
    for (size_t chunk=1;chunk<=stream.size();++chunk) {
        LogDecoder decoder; std::string decoded;
        for (size_t pos=0;pos<stream.size();pos+=chunk) decoded+=decoder.feed(std::string_view(stream).substr(pos,chunk));
        assert(decoded=="LOG ready\r\nnext message\r\n");
    }
    LogDecoder decoder;
    auto broken=text; broken[3]^=1;
    assert(decoder.feed(broken+packet("bad\x1b[5n")+text)=="LOG ready\r\n");
    assert(decoder.feed(text.substr(0,7)).empty()); decoder.clear();
    assert(decoder.feed(text)=="LOG ready\r\n");
    assert(decoder.feed(packet(std::string(247,'A')))==std::string(247,'A')+"\r\n");
    assert(decoder.feed(std::string(100000,'x')+text)=="LOG ready\r\n");

    std::string output;
    Terminal terminal(4,20,[&](std::string_view b){output.append(b);});
    terminal.feed("hello\r\nworld"); assert(terminal.cell(0,0).chars[0]=='h' && terminal.cell(1,0).chars[0]=='w');
    terminal.feed("\x1b[1;1H\x1b[31mX"); assert(terminal.cell(0,0).chars[0]=='X');
    auto color=terminal.cell(0,0).fg; terminal.rgb(color); assert(color.rgb.red>color.rgb.green);
    terminal.feed("\x1b[2J\x1b[H"); assert(!terminal.cell(0,0).chars[0]);
    output.clear(); terminal.key(VTERM_KEY_UP); assert(output=="\x1b[A");
    output.clear(); terminal.character('c',VTERM_MOD_CTRL); assert(output=="\x03");
    output.clear(); terminal.character('[',VTERM_MOD_CTRL); assert(output=="\x1b");
    output.clear(); terminal.character('i',VTERM_MOD_CTRL); assert(output=="\t");
    output.clear(); terminal.character('m',VTERM_MOD_CTRL); assert(output=="\r");
    output.clear(); terminal.character('C',static_cast<VTermModifier>(VTERM_MOD_CTRL|VTERM_MOD_SHIFT)); assert(output=="\x03");
    terminal.feed("\x1b[?1h"); output.clear(); terminal.key(VTERM_KEY_UP); assert(output=="\x1bOA");
    for (int i=0;i<1200;++i) terminal.feed("line\r\n");
    assert(terminal.history_size()==1000); terminal.page(50); assert(terminal.scroll==50);
    terminal.feed("another\r\n"); assert(terminal.scroll==51);
    terminal.page(-10000); assert(!terminal.scroll);
    terminal.feed("\x1b[3J"); assert(!terminal.history_size());
    terminal.resize(6,30); assert(terminal.rows==6 && terminal.cols==30);
    terminal.clear(); assert(!terminal.history_size());
    terminal.feed("main\x1b[?1049hALT\x1b[?1049l"); assert(terminal.cell(0,0).chars[0]=='m');

    KeyTranslator keys;
    assert(keys.translate(KEY_A,1).key=='a'); keys.translate(KEY_LEFTSHIFT,1);
    assert(keys.translate(KEY_A,1).key=='A' && keys.translate(KEY_2,1).key=='@');
    keys.translate(KEY_LEFTSHIFT,0); keys.translate(KEY_LEFTCTRL,1);
    assert(keys.translate(KEY_C,1).ctrl); keys.reset(); assert(!keys.translate(KEY_C,1).ctrl);
    assert(keys.translate(KEY_ESC,1).key==Escape);
    assert(keys.translate(KEY_LEFTBRACE,1).key=='[' && !keys.translate(KEY_F13,1).key);
    KeyTranslator cardputer(true);
    assert(cardputer.translate(KEY_F,1).key=='f');
    assert(cardputer.translate(KEY_UP,1).key==Up && cardputer.translate(KEY_DOWN,1).key==Down);
    assert(cardputer.translate(KEY_LEFT,1).key==Left && cardputer.translate(KEY_RIGHT,1).key==Right);
    assert(cardputer.translate(KEY_F1,1).key==Function1 && cardputer.translate(KEY_F12,1).key==Function12);
    assert(cardputer.translate(KEY_INSERT,1).key==Insert && cardputer.translate(KEY_DELETE,1).key==Delete);
    assert(cardputer.translate(KEY_LEFTBRACE,1).key=='!' && cardputer.translate(KEY_F13,1).key=='!');
    cardputer.translate(KEY_LEFTCTRL,1);
    auto bracket=cardputer.translate(KEY_KPMINUS,1);
    assert(bracket.key=='[' && bracket.ctrl);
    cardputer.reset();
    assert(cardputer.translate(KEY_HENKAN,1).key=='/' && !cardputer.translate(KEY_C,1).ctrl);
    HoldEscape hold; KeyEvent esc{Escape,true};
    assert(!hold.update(esc,100)); assert(!hold.expired(799)); assert(hold.expired(800));
    esc.pressed=false; assert(!hold.update(esc,850));
    esc.pressed=true; hold.update(esc,1000); esc.pressed=false; assert(hold.update(esc,1100));

    int master,slave; char name[128]; assert(openpty(&master,&slave,name,nullptr,nullptr)==0);
    close(slave); fcntl(master,F_SETFL,O_NONBLOCK);
    s.device=name; s.route=2; s.baud=115200; s.color=0xffffff;
    Serial serial; serial.connect(s); assert(serial.connected());
    int second=open(name,O_RDWR|O_NOCTTY|O_NONBLOCK); assert(second<0 && errno==EBUSY);
    std::string rx; serial.send(std::string("hi\0!",4));
    serial.pump([&](std::string_view b){rx.append(b);},100);
    char buf[128]{}; ssize_t n=read(master,buf,sizeof(buf)); assert(n==4 && std::string(buf,4)==std::string("hi\0!",4));
    assert(write(master,"OK\r\n",4)==4); serial.pump([&](std::string_view b){rx.append(b);},110);
    assert(rx=="OK\r\n" && serial.received==4 && serial.transmitted==4);
    serial.change_baud(57600); assert(get_baud(master)==57600);
    serial.change_baud(123456); assert(get_baud(master)==123456);
    rejects([&]{serial.change_baud(0);}); assert(get_baud(master)==123456);
    serial.send("queued"); rejects([&]{serial.change_baud(9600);});
    serial.pump([](std::string_view){},120); assert(read(master,buf,sizeof(buf))==6);
    rejects([&]{ serial.send(std::string(65537,'x')); });
    serial.disconnect(); assert(!serial.connected()); rejects([&]{serial.send("x");});
    second=open(name,O_RDWR|O_NOCTTY|O_NONBLOCK); assert(second>=0);
    assert(get_baud(second)==38400); close(second); // PTY's original speed was restored.
    s.baud=123456; serial.connect(s); serial.disconnect();
    s.rx_only=true; serial.connect(s);
    rejects([&]{serial.send("blocked");}); rejects([&]{serial.send_break(200);});
    rejects([&]{serial.toggle_line(0);});
    assert(write(master,"RX",2)==2); rx.clear(); serial.pump([&](std::string_view b){rx.append(b);},200); assert(rx=="RX");
    serial.disconnect(); s.rx_only=false; serial.connect(s);
    close(master); rejects([&]{serial.pump([](std::string_view){},300);}); serial.disconnect();

    Capture log; log.start(root/"captures"); assert(log.active());
    log.append(std::string("\0hello\xff",7)); auto path=log.path; log.stop(); assert(!log.active());
    std::ifstream file(path,std::ios::binary); std::string bytes((std::istreambuf_iterator<char>(file)),{});
    assert(bytes==std::string("\0hello\xff",7)); assert(stat(path.c_str(),&st)==0 && (st.st_mode&0777)==0600);
    log.start(root/"captures"); assert(log.path!=path); log.stop();

    auto rails=root/"leds";
    auto header=rails/"ext_5v_out/brightness", grove=rails/"grove_5v_out/brightness";
    std::filesystem::create_directories(header.parent_path());
    std::filesystem::create_directories(grove.parent_path());
    auto write_state=[](const auto& p,const char* value) { std::ofstream(p)<<value; };
    write_state(header,"0\n"); write_state(grove,"0\n");
    {
        PowerRails power(rails); assert(!power.on(0) && !power.on(1));
        power.set(0,true); power.set(1,true); assert(power.on(0) && power.on(1));
        power.shutdown(); assert(!power.on(0) && !power.on(1));
        power.set(0,true); // Destructor must switch off power enabled by this app.
    }
    { PowerRails power(rails); assert(!power.on(0)); }
    write_state(header,"255\n");
    { PowerRails power(rails); assert(power.on(0)); } // Existing power stays as it was.
    { PowerRails power(rails); assert(power.on(0)); power.set(0,false); }
    { PowerRails power(rails); assert(!power.on(0)); } // Never re-enable on exit.
    {
        PowerRails power(rails); power.set(0,true); power.set(1,true);
        std::filesystem::remove(header); rejects([&]{power.shutdown();});
        assert(!power.on(1)); // One cleanup failure must not leave the other output on.
        write_state(header,"0\n"); power.shutdown();
        write_state(header,"broken\n"); rejects([&]{power.on(0);}); rejects([&]{power.set(0,true);});
        rejects([&]{power.on(2);});
    }
    std::filesystem::remove_all(root);
    std::cout<<"UART core checks passed: settings, hex, VT100, keys, PTY I/O, live baud changes, captures and 5V power cleanup\n";
}
