#include "ui.hpp"
#include <cassert>
#include <fcntl.h>
#include <iostream>
#include <fstream>
#include <pty.h>
#include <unistd.h>

using namespace uart;
uint32_t ui_clock=0;
lv_obj_t* find_label(lv_obj_t* root,const std::string& text) {
    if (lv_obj_check_type(root,&lv_label_class) && text==lv_label_get_text(root)) return root;
    for (uint32_t i=0;i<lv_obj_get_child_count(root);++i)
        if (auto* found=find_label(lv_obj_get_child(root,i),text)) return found;
    return nullptr;
}
lv_obj_t* find_editor(lv_obj_t* root) {
    if (lv_obj_check_type(root,&lv_textarea_class)) return root;
    for (uint32_t i=0;i<lv_obj_get_child_count(root);++i)
        if (auto* found=find_editor(lv_obj_get_child(root,i))) return found;
    return nullptr;
}
int main() {
    char dir[]="/tmp/uart-ui-test-XXXXXX"; assert(mkdtemp(dir));
    setenv("XDG_CONFIG_HOME",dir,1); setenv("XDG_DATA_HOME",dir,1);
    int master,slave; char name[128]; assert(openpty(&master,&slave,name,nullptr,nullptr)==0);
    close(slave); fcntl(master,F_SETFL,O_NONBLOCK);
    Settings settings; settings.route=2; settings.device=name; settings.save(config_path());
    auto rails=std::filesystem::path(dir)/"leds";
    std::filesystem::create_directories(rails/"ext_5v_out");
    std::filesystem::create_directories(rails/"grove_5v_out");
    std::ofstream(rails/"ext_5v_out/brightness")<<"0\n";
    std::ofstream(rails/"grove_5v_out/brightness")<<"0\n";
    PowerRails rail_status(rails);
    lv_init(); assert(lv_sdl_window_create(320,170));
    lv_tick_set_cb([](){return ui_clock;});
    uint64_t now=10000;
    auto press=[](App& app,uint32_t k,bool ctrl=false,bool alt=false) { app.handle({k,true,false,ctrl,alt,false}); };
    auto esc=[&](App& app) { press(app,Escape); app.tick(now+=100); app.handle({Escape,false}); };
    {
        App app(false,rails); app.tick(now);
        assert(!rail_status.on(0)); // USB/custom must not enable the CAP supply.
        press(app,'4'); // The below-display Link button opens the port.
        assert(write(master,"target ready\r\n",14)==14); app.tick(now+=50);
        char byte;
        press(app,'a'); press(app,'0'); app.tick(now+=50);
        assert(read(master,&byte,1)<0); // Controls mode must never type to the target.
        press(app,'5'); press(app,'5'); // Baud page / slower, while still connected.
        assert(Settings::load(config_path()).baud==57600 && get_baud(master)==57600);
        press(app,'6'); assert(Settings::load(config_path()).baud==115200 && get_baud(master)==115200);
        press(app,'7'); press(app,'u',true);
        for (char c:std::string("123456")) press(app,c);
        press(app,Enter);
        assert(Settings::load(config_path()).baud==123456 && get_baud(master)==123456);
        esc(app); // Controls.
        press(app,Enter); // Typing mode.
        app.handle({Enter,true,true}); app.tick(now+=50);
        assert(read(master,&byte,1)<0); // Holding the entry key must not send a newline.
        for (char c:std::string("45678vV")) press(app,c);
        app.tick(now+=50);
        char digits[16]; assert(read(master,digits,sizeof(digits))==7 && std::string(digits,7)=="45678vV");
        press(app,Up); press(app,Down);
        app.handle({Up,true,true});
        for (char c:std::string("fFxX")) press(app,c);
        app.tick(now+=50);
        char arrows[16]; assert(read(master,arrows,sizeof(arrows))==13 && std::string(arrows,13)=="\x1b[A\x1b[B\x1b[AfFxX");
        press(app,'c',true); app.tick(now+=50);
        assert(read(master,&byte,1)==1 && byte=='\x03');
        press(app,'[',true); app.tick(now+=50); assert(read(master,&byte,1)==1 && byte=='\x1b');
        press(app,Tab); app.tick(now+=50);
        auto tab_bytes=read(master,&byte,1);
        if (tab_bytes!=1 || byte!='\t') std::cerr<<"Tab TX: count="<<tab_bytes<<" byte="<<static_cast<int>(static_cast<unsigned char>(byte))<<"\n";
        assert(tab_bytes==1 && byte=='\t');
        esc(app); app.tick(now+=50); assert(read(master,&byte,1)<0); // Esc returns to controls without TX.
        press(app,'8'); press(app,Up); press(app,Up); // Menu, from baud row back to Connection.
        press(app,Right); esc(app); // Serial format stays locked while connected.
        assert(Settings::load(config_path()).route==2);
        press(app,'o',true); // Disconnect.
        press(app,'6'); press(app,'6'); press(app,'7'); // Below-display Next / Edit.
        press(app,'u',true); press(app,'0'); press(app,Enter); // Invalid, preserve saved settings.
        assert(Settings::load(config_path()).baud==123456); esc(app);
        press(app,Enter); press(app,'u',true); for (char c:std::string("57600")) press(app,c); press(app,Enter);
        assert(Settings::load(config_path()).baud==57600);
        for (int i=0;i<10;++i) press(app,'6'); // Text color.
        press(app,Right); assert(Settings::load(config_path()).color==0x71ffa0);
        press(app,Enter); press(app,'u',true); for (char c:std::string("55EAFF")) press(app,c); press(app,Enter);
        assert(Settings::load(config_path()).color==0x55eaff);
        press(app,Up); press(app,Right); // Larger terminal font.
        assert(Settings::load(config_path()).font==1);
        for (int page=0;page<7;++page) {
            app.preview(page); app.tick(now+=50); lv_timer_handler();
            auto* shot=lv_snapshot_take(lv_screen_active(),LV_COLOR_FORMAT_RGB888);
            assert(shot && shot->header.w==320 && shot->header.h==170); lv_draw_buf_destroy(shot);
        }
        app.preview(0); press(app,'4'); // Reconnect.
        press(app,'7'); press(app,'5'); // Tools / Send hex.
        for (char c:std::string("00 FF 41")) press(app,c);
        press(app,Enter); app.tick(now+=50);
        char bytes[8]; assert(read(master,bytes,8)==3 && bytes[0]==0 && static_cast<unsigned char>(bytes[1])==255 && bytes[2]=='A');
        press(app,'6'); esc(app); // Tools / Log, close its notice.
        assert(write(master,"LOG",3)==3); app.tick(now+=50);
        esc(app); press(app,'6'); // Controls / Power.
        press(app,'4'); assert(!rail_status.on(0)); // Confirmation must precede an ON write.
        app.handle({'6',true,true}); assert(!rail_status.on(0)); // No repeat-to-confirm.
        esc(app); assert(!rail_status.on(0)); // Cancel power.
        press(app,'4'); press(app,'6'); assert(rail_status.on(0));
        press(app,'4'); assert(!rail_status.on(0)); // OFF is immediate.
        press(app,'5'); press(app,'6'); assert(rail_status.on(1));
        press(app,Escape); app.tick(now+=699); assert(!app.quit());
        app.tick(++now); assert(app.quit());
        app.shutdown();
        assert(!rail_status.on(0) && !rail_status.on(1));
        int reopened=open(name,O_RDWR|O_NOCTTY|O_NONBLOCK); assert(reopened>=0); close(reopened);
        assert(std::filesystem::directory_iterator(data_path()/"captures")!=std::filesystem::directory_iterator());
    }
    // Printed F/X/Z/C arrows navigate menus, but remain text in typing/editors.
    {
        App app(false,rails); app.tick(now+=1000);
        press(app,'8'); // Menu starts on Connection.
        press(app,'x'); press(app,'X'); // Down to Baud.
        press(app,'z'); assert(Settings::load(config_path()).baud==38400);
        press(app,'c'); assert(Settings::load(config_path()).baud==57600);
        press(app,'F'); press(app,'f'); // Up to Connection.
        press(app,'X'); press(app,'x'); // Down to Baud again.
        press(app,'Z'); assert(Settings::load(config_path()).baud==38400);
        press(app,'C'); assert(Settings::load(config_path()).baud==57600);
        press(app,'z',true); press(app,'c',false,true);
        assert(Settings::load(config_path()).baud==57600); // Modified letters are not menu arrows.
        esc(app); press(app,'5'); // Dedicated baud page uses the same left/right mapping.
        press(app,'z'); assert(Settings::load(config_path()).baud==38400);
        press(app,'C'); assert(Settings::load(config_path()).baud==57600);
        esc(app); press(app,'4'); press(app,Enter);
        for (char c:std::string("fzxcFZXC")) press(app,c);
        app.tick(now+=50);
        char bytes[32]; auto n=read(master,bytes,sizeof(bytes));
        assert(n==8 && std::string(bytes,8)=="fzxcFZXC");
        esc(app); press(app,'x',true); // Controls mode owns the text editor shortcut.
        for (char c:std::string("fzxcFZXC")) press(app,c);
        press(app,Enter); app.tick(now+=50); n=read(master,bytes,sizeof(bytes));
        assert(n==9 && std::string(bytes,9)=="fzxcFZXC\r");
        esc(app); press(app,'6'); press(app,'4'); // Power confirmation is not a navigation action.
        press(app,'c'); press(app,'x'); press(app,'f');
        assert(!rail_status.on(0)); esc(app);
    }
    // Every quick page responds to arrows; moving focus never switches a rail.
    {
        App app(false,rails); app.tick(now+=1000);
        press(app,'5'); // Baud: up/right faster, down/left slower.
        press(app,'f'); assert(Settings::load(config_path()).baud==115200);
        press(app,'X'); assert(Settings::load(config_path()).baud==57600);
        press(app,Up); assert(Settings::load(config_path()).baud==115200);
        press(app,Down); assert(Settings::load(config_path()).baud==57600);
        esc(app); press(app,'6'); // Power defaults to Header; down selects Grove.
        press(app,'x'); press(app,'c'); press(app,'z');
        assert(!rail_status.on(0) && !rail_status.on(1));
        press(app,Enter); // Grove confirmation; Enter alone still cannot enable.
        press(app,Enter); assert(!rail_status.on(0) && !rail_status.on(1));
        press(app,Enter); press(app,'6'); assert(!rail_status.on(0) && rail_status.on(1));
        app.handle({Enter,true,true}); assert(rail_status.on(1)); // No repeated activation.
        press(app,Enter); assert(!rail_status.on(1));
        press(app,'F'); press(app,Enter); press(app,'6'); assert(rail_status.on(0));
        press(app,Enter); assert(!rail_status.on(0));
        // Left wraps Header -> Menu, right wraps Menu -> Header.
        press(app,'z'); press(app,'C'); press(app,Enter); esc(app);
        esc(app); press(app,'4'); // Connect only to the test PTY.
        press(app,'7'); press(app,'c'); press(app,Enter); // Tools: Hex editor.
        for (char c:std::string("46 58 5A 43")) press(app,c);
        press(app,Enter); app.tick(now+=50);
        char bytes[8]; auto n=read(master,bytes,sizeof(bytes));
        assert(n==4 && std::string(bytes,4)=="FXZC");
        press(app,'z'); press(app,Enter); // Tools: Text editor.
        for (char c:std::string("fzxc")) press(app,c);
        press(app,Enter); app.tick(now+=50); n=read(master,bytes,sizeof(bytes));
        assert(n==5 && std::string(bytes,5)=="fzxc\r");
        press(app,'x'); press(app,'X'); press(app,'c'); press(app,'Z'); // Focus Log, no activation.
        press(app,'x'); press(app,Enter); // Pins.
        press(app,Right); press(app,Enter); // Pins: Baud.
        press(app,'f'); assert(Settings::load(config_path()).baud==115200);
        esc(app); press(app,Help); press(app,'c'); press(app,Enter); // Help: Baud.
        press(app,'x'); assert(Settings::load(config_path()).baud==57600);
    }
    // QA regressions: power hints, recoverable input, visible editor tail, unplug.
    {
        App app(false,rails); app.tick(now+=1000);
        press(app,'6'); press(app,'4');
        assert(!find_label(lv_screen_active(),"F/X or 5/6 Scroll   4 Close"));
        assert(find_label(lv_screen_active(),"F/X Scroll   Esc Close"));
        esc(app); esc(app); press(app,'5'); press(app,'7');
        for (const std::string bad:{"invalid","999999999999999999999999","49","4000001","115200x"}) {
            press(app,'u',true); for(char c:bad) press(app,c); press(app,Enter);
            assert(Settings::load(config_path()).baud==57600);
            auto* editor=find_editor(lv_screen_active()); assert(editor);
            assert(bad==lv_textarea_get_text(editor));
            assert(find_label(lv_screen_active(),"Enter 50 to 4000000 baud"));
        }
        press(app,'u',true); for(char c:std::string("57600")) press(app,c); press(app,Enter);
        assert(!find_editor(lv_screen_active()));
        for (const std::string rate:{"50","100"}) {
            press(app,'7'); press(app,'u',true); for(char c:rate) press(app,c); press(app,Enter);
            press(app,'z'); assert(Settings::load(config_path()).baud==50);
        }
        press(app,'7'); press(app,'u',true); for(char c:std::string("57600")) press(app,c); press(app,Enter);
        esc(app); press(app,'4'); press(app,'x',true);
        assert(find_label(lv_screen_active(),"EDITING"));
        assert(find_label(lv_screen_active(),"Enter Send   Esc Cancel   Ctrl+U Clear"));
        std::string long_command(270,'A'); long_command+="END_MARKER";
        for(char c:long_command) press(app,c);
        auto* editor=find_editor(lv_screen_active()); assert(editor);
        lv_obj_update_layout(lv_screen_active());
        assert(long_command==lv_textarea_get_text(editor));
        assert(lv_textarea_get_cursor_pos(editor)==long_command.size());
        ui_clock+=500; lv_anim_refr_now();
        assert(lv_obj_get_scroll_y(editor)>0);
        press(app,Home); press(app,'B'); long_command.insert(0,"B");
        press(app,End); press(app,Left); press(app,Delete); long_command.pop_back();
        press(app,Enter); app.tick(now+=50);
        char bytes[512]; auto n=read(master,bytes,sizeof(bytes));
        assert(n==static_cast<ssize_t>(long_command.size()+1));
        assert(std::string(bytes,n)==long_command+"\r");
    }
    {
        int unplug_master,unplug_slave; char unplug_name[128];
        assert(openpty(&unplug_master,&unplug_slave,unplug_name,nullptr,nullptr)==0); close(unplug_slave);
        auto saved=Settings::load(config_path()); auto temporary=saved; temporary.device=unplug_name; temporary.save(config_path());
        App app(false,rails); app.tick(now+=1000);
        press(app,'4'); press(app,Enter); app.tick(now+=50);
        assert(find_label(lv_screen_active(),"TYPING / ESC CONTROLS"));
        close(unplug_master); app.tick(now+=50);
        assert(find_label(lv_screen_active(),"OFFLINE"));
        assert(find_label(lv_screen_active(),"NOTICE"));
        esc(app); app.tick(now+=50);
        assert(find_label(lv_screen_active(),"ENTER TO TYPE"));
        saved.save(config_path());
    }
    // RX-only is a terminal monitor, including before data and after Enter.
    {
        auto saved=Settings::load(config_path()); auto rx=saved;
        rx.route=0; rx.device="/dev/ttyS0"; rx.rx_only=true; rx.save(config_path());
        {
            App app(false,rails); app.tick(now+=1000);
            assert(rail_status.on(0) && !rail_status.on(1)); // CAP UART buffer needs header power.
            assert(!find_label(lv_screen_active(),"TOP CAP HEADER"));
            assert(find_label(lv_screen_active(),"MONITOR"));
            press(app,Enter); app.tick(now+=50);
            assert(!find_label(lv_screen_active(),"NOTICE"));
            press(app,Escape); app.tick(now+=700); assert(app.quit());
            app.shutdown(); // The main loop runs this after quit().
            assert(!rail_status.on(0)); // Hold-Esc releases power enabled at startup.
        }
        assert(!rail_status.on(0));
        std::ofstream(rails/"ext_5v_out/brightness")<<"1\n";
        { App app(false,rails); assert(rail_status.on(0)); }
        assert(rail_status.on(0)); // Preserve a supply already enabled before launch.
        std::ofstream(rails/"ext_5v_out/brightness")<<"0\n";
        { App app(true,rails); assert(!rail_status.on(0)); }
        { App app(false,rails/"missing"); assert(find_label(lv_screen_active(),"NOTICE")); }
        rx.route=1; rx.save(config_path());
        { App app(false,rails); assert(!rail_status.on(0) && !rail_status.on(1)); }
        rx.route=2; rx.device=name;
        auto terminal_pixels=[]() {
            auto* shot=lv_snapshot_take(lv_screen_active(),LV_COLOR_FORMAT_RGB888); assert(shot);
            unsigned count=0;
            for (unsigned y=44;y<148;++y) for (unsigned x=6;x<314;++x) {
                auto* pixel=shot->data+y*shot->header.stride+x*3;
                if (unsigned(pixel[0])+pixel[1]+pixel[2]>250) ++count;
            }
            lv_draw_buf_destroy(shot); return count;
        };
        auto terminal_body=[]() {
            auto* shot=lv_snapshot_take(lv_screen_active(),LV_COLOR_FORMAT_RGB888); assert(shot);
            std::string pixels;
            for (unsigned y=44;y<148;++y)
                pixels.append(reinterpret_cast<const char*>(shot->data+y*shot->header.stride+6*3),308*3);
            lv_draw_buf_destroy(shot); return pixels;
        };
        auto log_packet=[](const std::string& text) {
            std::string header(8,'\0'); header[0]=0x7e; header[1]=static_cast<char>(8+text.size());
            header[2]=1; header[3]=header[0]^header[1]^header[2]; return header+text;
        };
        for (int view=0;view<3;++view) {
            rx.hex=view==1; rx.log_view=view==2; rx.save(config_path());
            App app(false,rails); app.tick(now+=1000); press(app,'4'); app.tick(now+=50);
            assert(find_label(lv_screen_active(),"RX ONLY"));
            unsigned before=terminal_pixels();
            press(app,Enter); app.tick(now+=50);
            assert(find_label(lv_screen_active(),view==2?"LOG MONITOR":"MONITOR"));
            assert(!find_label(lv_screen_active(),"NOTICE"));
            std::string input="RX_MONITOR_OK\r\n\x1b[5n";
            if (view==2) {
                input=log_packet("RX_MONITOR_OK!");
                press(app,'g',true); esc(app); // LOG display must still capture exact raw packets.
            }
            for (int i=0;i<30;++i) {
                auto text="HISTORY_LINE_"+std::to_string(i);
                input+=view==2?log_packet(text):text+"\r\n";
            }
            assert(write(master,input.data(),input.size())==static_cast<ssize_t>(input.size()));
            app.tick(now+=150); app.tick(now+=150); // Flush the final partial hex line too.
            assert(terminal_pixels()>before+100); // Received bytes actually render in the terminal body.
            auto live=terminal_body();
            for (auto keys:{std::pair<uint32_t,uint32_t>{'f','x'},{'F','X'},{Up,Down}}) {
                press(app,keys.first); app.tick(now+=50);
                assert(terminal_body()!=live); // The active view really moves into history.
                assert(find_label(lv_screen_active(),view==2?"LOG / HISTORY":view==1?"HEX / HISTORY":"TEXT / HISTORY"));
                press(app,keys.second); app.tick(now+=50);
                assert(terminal_body()==live);
            }
            press(app,'f'); app.tick(now+=50); auto history=terminal_body();
            auto incoming=view==2?log_packet("RECEPTION_CONTINUES"):std::string("RECEPTION_CONTINUES\r\n");
            assert(write(master,incoming.data(),incoming.size())==static_cast<ssize_t>(incoming.size()));
            input+=incoming; app.tick(now+=150); app.tick(now+=150);
            assert(terminal_body()==history); // Incoming data must not move what the operator is reading.
            press(app,Enter); app.tick(now+=50); live=terminal_body();
            assert(live!=history); // RX-only Enter returns to live output.
            for (auto keys:{std::pair<uint32_t,uint32_t>{'f','x'},{'F','X'},{Up,Down}}) {
                press(app,keys.first); app.tick(now+=50); auto line=terminal_body();
                app.handle({keys.first,true,true}); app.tick(now+=100); assert(terminal_body()==line);
                app.tick(now+=549); assert(terminal_body()==line);
                app.tick(now+=1); auto top=terminal_body(); assert(top!=line && top!=live);
                app.handle({keys.first,false});
                press(app,keys.first); app.tick(now+=50); assert(terminal_body()==top); // Top clamps safely.
                app.handle({keys.first,false});
                press(app,keys.second); app.tick(now+=699); assert(terminal_body()!=live);
                app.tick(now+=1); assert(terminal_body()==live); app.handle({keys.second,false});
                press(app,keys.first); app.tick(now+=50); line=terminal_body();
                app.handle({keys.first,false}); app.tick(now+=800); assert(terminal_body()==line); // Released taps never jump.
                press(app,keys.second); app.tick(now+=50); assert(terminal_body()==live); app.handle({keys.second,false});
            }
            for(char c:std::string("fzxcABC")) press(app,c);
            press(app,'c',true); press(app,Tab); press(app,Enter); app.tick(now+=50);
            char tx[32]; assert(read(master,tx,sizeof(tx))<0); // No keys or ANSI replies escape RX-only.
            press(app,'8'); esc(app); app.tick(now+=50);
            assert(find_label(lv_screen_active(),view==2?"LOG MONITOR":"MONITOR"));
            assert(!find_label(lv_screen_active(),"TOP CAP HEADER"));
            if (view==2) {
                press(app,'g',true); esc(app);
                auto directory=data_path()/"captures";
                bool found=false;
                for (const auto& file:std::filesystem::directory_iterator(directory)) {
                    std::ifstream f(file.path(),std::ios::binary);
                    std::string raw((std::istreambuf_iterator<char>(f)),{});
                    found|=raw==input;
                }
                assert(found);
            }
            press(app,'v'); app.tick(now+=50);
            auto next=Settings::load(config_path());
            assert(next.hex==((view+1)%3==1) && next.log_view==((view+1)%3==2));
            press(app,'8'); press(app,'z'); esc(app); // Setup arrows cycle the view back.
            auto previous=Settings::load(config_path());
            assert(previous.hex==(view==1) && previous.log_view==(view==2));
            press(app,Escape); app.tick(now+=700); assert(app.quit());
        }
        rx.rx_only=false;
        for (int view=0; view<3; ++view) {
            rx.hex=view==1; rx.log_view=view==2; rx.save(config_path());
            App app(false,rails); app.tick(now+=1000); press(app,'4');
            press(app,Enter);
            if (rx.log_view) {
                assert(write(master,"\x1b[5n",4)==4); app.tick(now+=50);
                char reply[16]; assert(read(master,reply,sizeof(reply))<0);
            }
            for (char c:std::string("fxzcV45678")) press(app,c);
            for (char c:std::string("ophglxy]")) press(app,c,true);
            press(app,Left); press(app,Right); press(app,Up,false,true);
            press(app,PageUp); press(app,Insert); press(app,Function1); press(app,Function12);
            press(app,Enter); app.tick(now+=50);
            const std::string expected="fxzcV45678\x0f\x10\x08\x07\x0c\x18\x19\x1d"
                "\x1b[D\x1b[C\x1b[1;3A\x1b[5~\x1b[2~\x1bOP\x1b[24~\r";
            char tx[128]; auto n=read(master,tx,sizeof(tx));
            assert(n==static_cast<ssize_t>(expected.size()) && std::string(tx,n)==expected);
        }
        saved.save(config_path());
    }
    // Hold-Esc works on each page and while a notice/editor is open.
    for (int page=0;page<11;++page) {
        App app(false,rails); app.tick(now+=1000);
        if (page<7) app.preview(page);
        else if (page==7) app.message("Test notice");
        else if (page==8) press(app,'y',true);
        else if (page==9) { app.preview(5); press(app,'4'); }
        else { press(app,'4'); press(app,Enter); }
        press(app,Escape); app.tick(now+=700); assert(app.quit());
    }
    close(master); std::filesystem::remove_all(dir);
    std::cout<<"UART UI checks passed: 4-8 actions, live baud, typing digits, Ctrl+C/ESC/Tab, settings, colors, hex TX, power confirmation/cleanup and hold-Esc on every page\n";
}
