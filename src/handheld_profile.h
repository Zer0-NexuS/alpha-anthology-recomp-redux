#pragma once
#include "retroarch_hotkeys.h"
#include <algorithm>
#include <filesystem>
#include <iomanip>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace alpha {
struct HandheldProfile {
    const char *key,*core,*extension,*sha,*bezel;
    int width,height,bezelWidth,bezelHeight,baseScale;
    size_t bytes;
    bool lcd=true,authentic4by3=false;
    int gameOffsetX=0,gameOffsetY=0;
};
inline constexpr HandheldProfile gbaAlpha3{
    "gba-alpha3","mgba","gba","9b2170fc6b440a7c7f5bf2ad4103e5f97ff5bd0b07a1b50fda09d268f2623cec",
    "gba.png",240,160,1920,1080,5,8388608,true,false,0,-70};
inline constexpr HandheldProfile gbcAlpha{
    "gbc-alpha","gambatte","gbc","5393db89f3763c973438d8a6abd4ff83c404fe6cd58a8041adf2cd6d85535835",
    "gbc.png",160,144,1920,1080,6,1048576,true,false,0,-43};
inline constexpr HandheldProfile snesAlpha2{
    "snes-alpha2","snes9x","sfc","910a29f834199c63c22beddc749baba746da9922196a553255deade59f4fc127",
    "snes.png",256,224,1920,1080,0,4194304,false,true};
inline const HandheldProfile *handheldProfile(std::string_view key){
    if(key==gbaAlpha3.key)return &gbaAlpha3;
    if(key==gbcAlpha.key)return &gbcAlpha;
    if(key==snesAlpha2.key)return &snesAlpha2;
    return nullptr;
}
struct HandheldRect {int x,y,w,h;};
struct HandheldLayout {int width,height,scale;HandheldRect game,bezel;};
inline HandheldLayout handheldLayout(const HandheldProfile &p,int width,int height){
    if(p.authentic4by3){
        const int bezelUnit=std::min(width/16,height/9),gameUnit=335*bezelUnit/120;
        if(gameUnit<1)throw std::runtime_error("Display is too small for the console bezel");
        return {width,height,0,{(width-4*gameUnit)/2,(height-3*gameUnit)/2,4*gameUnit,3*gameUnit},
            {(width-16*bezelUnit)/2,(height-9*bezelUnit)/2,16*bezelUnit,9*bezelUnit}};
    }
    const int scale=std::min(width*p.baseScale/p.bezelWidth,height*p.baseScale/p.bezelHeight);
    if(scale<1)throw std::runtime_error("Display is too small for the handheld bezel");
    const int bw=p.bezelWidth*scale/p.baseScale,bh=p.bezelHeight*scale/p.baseScale;
    const int gw=p.width*scale,gh=p.height*scale;
    return {width,height,scale,{(width-gw)/2+p.gameOffsetX*scale/p.baseScale,(height-gh)/2+p.gameOffsetY*scale/p.baseScale,gw,gh},{(width-bw)/2,(height-bh)/2,bw,bh}};
}
inline std::string handheldPath(const std::filesystem::path &p){
    auto s=std::filesystem::absolute(p).generic_u8string();
    std::string text(reinterpret_cast<const char*>(s.data()),s.size());
    if(text.find_first_of("\"\r\n")!=std::string::npos)throw std::runtime_error("Unsupported character in handheld path");
    return text;
}
inline std::string handheldOverlayConfig(const HandheldProfile &p,const HandheldLayout &l,const std::filesystem::path &runtime){
    std::ostringstream s;s.imbue(std::locale::classic());s<<std::fixed<<std::setprecision(9);
    s<<"overlays = 1\noverlay0_overlay = \""<<handheldPath(runtime/"overlays"/p.bezel)<<"\"\n"
     <<"overlay0_full_screen = true\noverlay0_descs = 0\noverlay0_normalized = true\n"
     <<"overlay0_rect = \""<<double(l.bezel.x)/l.width<<","<<double(l.bezel.y)/l.height<<","<<double(l.bezel.w)/l.width<<","<<double(l.bezel.h)/l.height<<"\"\n";
    return s.str();
}
inline std::string handheldConfig(const HandheldProfile &p,const HandheldLayout &l,const std::filesystem::path &runtime,const std::filesystem::path &preferences,bool muted=false){
    std::ostringstream s;s.imbue(std::locale::classic());
    auto path=[&](const char *key,const std::filesystem::path &p){s<<key<<" = \""<<handheldPath(p)<<"\"\n";};
    s<<"config_save_on_exit = false\nmenu_driver = \"null\"\ndesktop_menu_enable = false\nui_companion_enable = false\n"
     <<"video_driver = \"gl\"\ninput_driver = \"sdl2\"\nvideo_fullscreen = true\nvideo_windowed_fullscreen = true\n"
     <<"video_fullscreen_x = "<<l.width<<"\nvideo_fullscreen_y = "<<l.height<<"\n"
     <<"video_scale_integer = "<<(p.authentic4by3?"false":"true")<<"\nvideo_smooth = false\nvideo_vsync = true\nvideo_threaded = false\n"
     <<"run_ahead_enabled = true\nrun_ahead_frames = 1\nrun_ahead_secondary_instance = false\nrun_ahead_hide_warnings = false\n"
     <<"aspect_ratio_index = 23\nvideo_viewport_bias_x = 0.0\nvideo_viewport_bias_y = 0.0\ncustom_viewport_x = "<<l.game.x<<"\ncustom_viewport_y = "<<l.game.y
     <<"\ncustom_viewport_width = "<<l.game.w<<"\ncustom_viewport_height = "<<l.game.h<<"\n"
     <<"input_overlay_enable = true\ninput_overlay_auto_scale = false\ninput_overlay_opacity = 1.0\n"
     <<"input_overlay_hide_in_menu = false\ninput_overlay_hide_when_gamepad_connected = false\n"
     <<"input_overlay_scale_landscape = 1.0\ninput_overlay_aspect_adjust_landscape = 0.0\n"
     <<"video_shader_enable = "<<(p.lcd?"true":"false")<<"\nvideo_font_enable = false\n"
     <<"savestate_auto_save = true\nsavestate_auto_load = true\nsavestate_auto_index = false\n"
     <<"autosave_interval = 10\nsort_savefiles_enable = false\nsort_savestates_enable = false\n"
     <<"input_player1_joypad_index = 0\ninput_player2_joypad_index = 1\ninput_player1_analog_dpad_mode = 1\ninput_player2_analog_dpad_mode = 1\ninput_autodetect_enable = true\ninput_joypad_driver = \"sdl2\"\n"
     <<"input_menu_toggle_gamepad_combo = 0\ninput_quit_gamepad_combo = "
#ifdef _WIN32
       "0\npause_nonactive = true\n"
#else
       "4\n"
#endif
       "quit_press_twice = false\nkeyboard_gamepad_enable = false\n"
     <<"audio_mute_enable = "<<(muted?"true":"false")<<"\n"
     <<"content_history_size = 0\nmenu_show_load_core = false\nmenu_show_online_updater = false\n";
#ifdef _WIN32
    s<<"audio_driver = \"wasapi\"\n";
#endif
    for(auto key:retroarchHotkeys)for(const char *suffix:{"","_btn","_axis"})s<<"input_"<<key<<suffix<<" = \"nul\"\n";
    for(unsigned player:{1,2})for(const char *key:{"a","b","x","y","start","select","up","down","left","right","l","r","l2","r2","l3","r3"})s<<"input_player"<<player<<"_"<<key<<" = \"nul\"\n";
    path("video_shader_dir",runtime/"shaders");
    path("video_filter_dir",runtime/"filters/video");
    if(!p.lcd)path("video_filter",runtime/"filters/video/Normal2x.filt");
    path("input_overlay",preferences/"overlay.cfg");
    path("joypad_autoconfig_dir",runtime/"autoconfig");
    path("system_directory",preferences/"system");
    path("savefile_directory",preferences/"saves");
    path("savestate_directory",preferences/"states");
    path("screenshot_directory",preferences/"screenshots");
    path("core_options_path",preferences/"core-options.cfg");
    return s.str();
}
}
