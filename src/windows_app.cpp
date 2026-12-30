// Windows-targeted development frontend. The same code runs in the capture harness.
#define SDL_MAIN_HANDLED
#include "build_version.h"
#include "window_shortcut.h"
#include <string_view>
static_assert(std::string_view(ALPHA_COLLECTION_TITLE)==alpha::shell::title);
#include "native_game.h"
#include "native_options/original_menu_video.h"
#include "native_options/original_alpha.h"
#include "native_options/original_alpha3.h"
#include "native_options/original_upper.h"
#include "native_options/original_hyper.h"
#include "native_options/original_gemfighter.h"
#include "native_options/original_gemfighter_input184.h"
#include "native_options/original_alpha2.h"
#include "native_options/original_zero2alpha.h"
#include "native_options/original_menu_audio.h"
#include "native_options/original_save.h"
#include "native_options/original_app_state.h"
#include "native_options/original_controls.h"
#include "native_options/original_display_video.h"
#include "collection_controls.h"
#include "title_save_paths182.h"
#include "hyper_max_save_paths.h"
#include "hyper_max_title_badge.h"
#include "menu_brand.h"
#include "bezel_art.h"
#include "startup_sequence.h"
#include "collection_startup.h"
#include "filter_view.h"
#include "online_game.h"
#include "online_menu.h"
#include "scene_composition.h"
#include "mix_media.h"
#include "mix_training.h"
#include "sound_preview.h"
#include "state_with_frame.h"
#include "audio_output.h"
#include "../third_party/cps2recomp/runtime/state.h"
#include "presentation_options.h"
#include "video_viewport.h"
#include "anthology_carousel.h"
#include "exit_game_prompt.h"
#include "menu_music.h"
#include "game_records.h"
#include "controller_feedback.h"
#include "max_launcher.h"
#include "selector_return.h"
#include "saturn_launcher.h"
#include "naomi_launcher.h"
#include "dreamcast_launcher.h"
#include "publicity_launcher.h"
#include "publicity/options_page.h"
#include "native_language.h"
#include "native_launch_menu.h"
#include "handheld_launcher.h"
#include "crash_report.h"
#include <optional>
#include <chrono>
#include <ctime>
#include "control_catalog.h"
#include "../third_party/RecompHostKit/include/recomp_hostkit/clock.hpp"
#include "../third_party/RecompHostKit/include/recomp_hostkit/input.hpp"
#include "../third_party/RecompHostKit/include/recomp_hostkit/overlay_sdl.hpp"
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>
#include <deque>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "disc_bezel.h"
#endif

using namespace rhk::ui;
namespace {
constexpr rhk::TickRate gameClock{alpha::gameRateNumerator,alpha::gameRateDenominator};
static_assert(gameClock.time_ns(1)==alpha::gameTimeNs(1));
static_assert(gameClock.frame_at(1000000000000000ull)==alpha::gameRateNumerator);

#ifdef ALPHA_COLLECTION_HYPER_MAX
std::string_view missingHyperMaxFile(const std::filesystem::path& data){
    constexpr std::array files{
        "program.bin","program_extra.bin","graphics.bin","tables/carte.txt",
        "native-options/hyper.module","native-options/hyper-frames.bin","native-options/icons.rgba",
        "native-options/background.rgba","native-options/font.rgba","native-options/system.elf",
        "native-options/resident.module",
    };
    std::error_code error;
    for (const char* file:files)
        if(!std::filesystem::is_regular_file(data/file,error))return file;
    if(std::filesystem::is_directory(data/"audio",error)){
        constexpr std::array audioFiles{"audio/commands.bin","audio/shouts.bin","audio/Y_0586.aop",
                                       "audio/codecs/libopus-0.dll","audio/codecs/libssp-0.dll"};
        for(const char* file:audioFiles)
            if(!std::filesystem::is_regular_file(data/file,error))return file;
    }
    return {};
}

std::string hyperMaxMissingNotice(std::string_view missing){
    return "Missing data/hyper-max/" + std::string(missing);
}
#endif

Theme theme(){Theme t;t.brand_title=ALPHA_COLLECTION_TITLE;return t;}
double threadMilliseconds(){
#ifdef _WIN32
    FILETIME created,ended,kernel,user;
    if(!GetThreadTimes(GetCurrentThread(),&created,&ended,&kernel,&user))throw std::runtime_error("Thread timing unavailable");
    return (double((uint64_t(kernel.dwHighDateTime)<<32)|kernel.dwLowDateTime)+double((uint64_t(user.dwHighDateTime)<<32)|user.dwLowDateTime))/10000.0;
#else
    timespec t{};if(clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t))throw std::runtime_error("Thread timing unavailable");
    return double(t.tv_sec)*1000+double(t.tv_nsec)/1000000;
#endif
}
void saveBinary(const std::filesystem::path &path, const std::vector<uint8_t> &bytes) {
    std::filesystem::create_directories(path.parent_path()); auto temporary=path; temporary+=".tmp";
    {std::ofstream f(temporary,std::ios::binary|std::ios::trunc);f.write(reinterpret_cast<const char *>(bytes.data()),bytes.size());f.flush();if(!f)throw std::runtime_error("Save write failed");}
#ifdef _WIN32
    if(!MoveFileExW(temporary.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))throw std::runtime_error("Save replace failed");
#else
    std::filesystem::rename(temporary,path);
#endif
}
class App {
    SDL_Window *window; SDL_Renderer *renderer; SDL_AudioStream *audio=nullptr; SDL_Texture *texture=nullptr,*crtTexture=nullptr;
    std::shared_ptr<const alpha::Assets> assets;
    alpha::NativeGame game; alpha::WideScene wideScene; bool sceneReady=false;uint64_t sceneFrame=~uint64_t(0);
    alpha::MenuBrand brand;
    alpha::BezelArt bezelArt;
#ifdef _WIN32
    alpha::DiscBezel discBezel;
#endif
    SdlOverlay overlay; alpha::AnthologyCarousel carousel; InputMapper input{alpha::collectionControlActions()}; Menu menu;
    alpha::MenuMusic menuMusic;
    unsigned menuMusicVolume=70;
    bool exitApplication=false;
#ifdef _WIN32
    bool handheldExitHeld=false,handheldConfirming=false,handheldClosing=false;
#endif
    std::filesystem::path preferences;
    alpha::CollectionStartup startupOptions;
    alpha::DisplayPrefs videoPrefs,publicityVideo,portableVideo;
    alpha::FilterView filterView;
    std::optional<bool> savedTitleScreen;
    std::unique_ptr<alpha::OnlineMenu> online;
    bool lastOnlineMatch=false;
    bool running=true, launched=false, original=false, muted=false, mono=false, fullscreen=false,integerPixels=false,gameFaulted=false;
    alpha::VideoFilter filter=alpha::VideoFilter::Normal2x;
    unsigned scanlines=35,windowWidth=1920,windowHeight=1080,maskHeight=0,maskStrength=101;
    bool vsync=true,vsyncSupported=false,bezel=true;
    unsigned mixServiceFrames=0;
    struct MixPractice {
        rhk::net::Bytes arcade,round;
        std::vector<uint32_t> arcadeFrame,roundFrame;
        alpha::mix_training::Dummy dummy=alpha::mix_training::Dummy::Idle;
        bool active() const { return !arcade.empty(); }
    } mixPractice;
    unsigned volume=100,soundId=9;std::unique_ptr<alpha::SoundPreview> preview;uint64_t previewEpoch=0,previewTicks=0;
    std::optional<alpha::GameRecords> records,recordDefaults;
    std::unique_ptr<alpha::native_options::OriginalMenuResources> originalMenuResources;
    std::unique_ptr<alpha::native_options::OriginalMenuVideo> originalMenuVideo;
    std::unique_ptr<alpha::native_options::OriginalMenuAudio> originalMenuAudio;
    std::unique_ptr<alpha::native_options::OriginalGoldMenu> originalMenu;
    std::unique_ptr<alpha::native_options::OriginalGoldControls> originalControls;
    std::unique_ptr<alpha::native_options::OriginalDisplayVideo> originalDisplayVideo;
    std::array<uint8_t,6> originalDisplayKey{255,255,255,255,255,255};
    alpha::native_options::OriginalDisplayProjection originalProjection;
    std::vector<uint8_t> originalSaveImage;
    mutable uint32_t hyperMaxKnownSavePolicies = 0;
    mutable std::array<uint32_t,3> originalKnownSavePolicies{}; // Last validated disk metadata, never rolled back by local states.
    std::deque<std::array<uint8_t,16>> originalSoundRequests;
    std::array<uint16_t,2> originalHeld{};
    std::array<unsigned,2> originalRepeat{};
    unsigned originalMusicGain=127,originalEffectsGain=127;
    bool originalMono=false,originalExitQueued=false;
    bool recordsInstalled=false,recordsFileInvalid=false;
    alpha::ControllerFeedback feedback;std::array<bool,2> vibration{true,true};
    alpha::MaxLauncher maxLauncher;
    alpha::MaxLauncher::Edition activeMaxEdition=alpha::MaxLauncher::Edition::Alpha3;
    alpha::SelectorReturnInput maxReturnInput;
    alpha::SaturnLauncher saturnLauncher;
    alpha::NaomiLauncher naomiLauncher;
    alpha::DreamcastLauncher dreamcastLauncher;
    alpha::PublicityLauncher publicityLauncher;
    alpha::PresentationOptions publicitySettings;bool publicitySettingsLoaded=false;
    bool saturnEnglish=true;
    alpha::GameLanguage naomiLanguage=alpha::GameLanguage::English,dreamcastLanguage=alpha::GameLanguage::English;
    alpha::HandheldLauncher handheldLauncher;
    std::vector<std::string> maxLaunchArguments;
    std::vector<std::string> handheldLaunchArguments;
    unsigned remapPlayer=0; bool remapKeyboard=false,blockActionButtons=false; rhk::net::Pads lastTickPads;
    uint64_t epoch=0, ticks=0; int textureWidth=0,textureHeight=0;
    std::vector<uint32_t> pixels;
    std::vector<uint32_t> restoredFrame,restoredWideFrame;
    std::vector<uint32_t> filteredPixels;
    std::vector<int16_t>* audioProbe=nullptr; // Optional capture diagnostic; observes actual submitted samples.
    Row action(std::string id,std::string label,std::function<void()> fn) {
        Row r; r.id=std::move(id);r.label=std::move(label);
        r.activate=[this,fn]{try{fn();}catch(const std::exception &e){alpha::crash::report(e.what());menu.notice(e.what());}};return r;
    }
    std::filesystem::path gameFile(const char *suffix)const{
        if (assets->hyperMax) return alpha::hyperMaxSaveDirectory(preferences) / (std::string("game") + suffix);
        return alpha::titleGameSavePath(preferences,assets->key(),suffix);
    }
    std::filesystem::path legacyGameFile(const char*suffix)const{return preferences/(std::string(assets->key())+suffix);}
    std::filesystem::path gameFileForRead(const char*suffix)const{const auto own=gameFile(suffix);return assets->hyperMax||std::filesystem::exists(own)||!alpha::isolatedSaveTitle(assets->key())?own:legacyGameFile(suffix);}
    std::filesystem::path presentationSavePath()const{
        if (assets->hyperMax) return alpha::hyperMaxSaveDirectory(preferences) / "settings.ini";
        return alpha::titlePresentationSavePath(preferences,assets->key());
    }
    std::filesystem::path controllerSavePath()const{
        if (assets->hyperMax) return alpha::hyperMaxSaveDirectory(preferences) / "controllers.ini";
        return alpha::titleControllerSavePath(preferences,assets->key());
    }
    void loadTitlePresentation(bool keepSize=false,std::optional<bool> selectorScreen={}){
        if (assets->hyperMax) std::filesystem::create_directories(alpha::hyperMaxSaveDirectory(preferences));
        alpha::PresentationOptions p;
        auto path=presentationSavePath();if(!std::filesystem::exists(path)&&!assets->hyperMax&&!assets->mix&&alpha::isolatedSaveTitle(assets->key()))path=preferences/"settings.ini";
        std::ifstream f(path,std::ios::binary|std::ios::ate);
        if(f){try{auto count=f.tellg();if(count<0||count>4096)throw std::runtime_error("Invalid settings size");std::string text(size_t(count),'\0');f.seekg(0);f.read(text.data(),text.size());p=alpha::PresentationOptions::decode(text);}catch(const std::exception&){menu.notice("INVALID SAVED SETTINGS - DEFAULTS LOADED");}}
        original=p.original;integerPixels=p.integerPixels;muted=p.muted;mono=p.mono;volume=p.volume;fullscreen=p.fullscreen;vibration=p.vibration;filter=p.filter;scanlines=p.scanlines;vsync=p.vsync;windowWidth=p.windowWidth;windowHeight=p.windowHeight;
        videoPrefs.load(preferences,std::string(assets->key()),filter);
        if(videoPrefs.fill){original=true;integerPixels=false;}
        savedTitleScreen.reset();
        if(selectorScreen){
            savedTitleScreen=p.fullscreen;
            fullscreen=*selectorScreen;
        }
        if(!keepSize&&!SDL_SetWindowSize(window,windowWidth,windowHeight))throw std::runtime_error(SDL_GetError());
        bezel=p.bezel;
        vsyncSupported=SDL_SetRenderVSync(renderer,vsync);
        if(!SDL_SetWindowFullscreen(window,fullscreen)){fullscreen=false;menu.notice(SDL_GetError());}
    }
    void loadTitleControls(){
        input.reset();auto path=controllerSavePath();const bool legacy=!assets->hyperMax&&!assets->mix&&alpha::isolatedSaveTitle(assets->key())&&!std::filesystem::exists(path);
        if(legacy)path=preferences/"controllers.ini";std::string error;
        if(!alpha::loadCollectionControls(input,path,error,!legacy)&&std::filesystem::exists(path))menu.notice(error);
    }
    void restartClock(){ticks=0;epoch=SDL_GetTicksNS();if(audio)SDL_ClearAudioStream(audio);}
    const alpha::OnlineGame* networkGame()const{
        if(!online)return nullptr;auto* m=online->connection().machine();
        return m?dynamic_cast<const alpha::OnlineGame*>(m->game.get()):nullptr;
    }
    void openOnline(){
        if(!online->info().busy()){
            alpha::OnlineRules rules{game.options(),game.goldOptions(),!assets->mix&&!original};
            online->bind(alpha::onlineFactory(assets,rules),alpha::onlineIdentity(*assets,rules));
        }
        stopPreview();feedback.stop();menu.navigate("online");
    }
    alpha::DisplayMode displayMode()const{return !original?alpha::DisplayMode::Wide:integerPixels?alpha::DisplayMode::IntegerPixels:alpha::DisplayMode::Authentic;}
    void saveSettings(){alpha::PresentationOptions p{original,muted,mono,savedTitleScreen.value_or(fullscreen),volume,vibration,integerPixels,filter,scanlines,vsync,windowWidth,windowHeight,bezel};std::string error;if(!atomic_write(presentationSavePath(),p.encode(),error))throw std::runtime_error(error);}
    void adjustDisplay(int direction){int mode=(int(displayMode())+(direction<0?2:1))%3;displayMode(alpha::DisplayMode(mode));videoPrefs.clearFill();saveSettings();}
    alpha::shell::FullscreenShortcut fullscreenShortcut_;
    void toggleFullscreen(){bool next=!fullscreen;if(!SDL_SetWindowFullscreen(window,next))throw std::runtime_error(SDL_GetError());savedTitleScreen.reset();fullscreen=next;saveSettings();}
    void adjustFilter(int direction){filter=alpha::VideoFilter((unsigned(filter)+(direction<0?4:1))%5);saveSettings();}
    void adjustScanlines(int direction){scanlines=std::clamp(int(scanlines)+(direction<0?-5:5),0,100);saveSettings();}
    void toggleVsync(){if(!vsyncSupported)return;if(!SDL_SetRenderVSync(renderer,!vsync))throw std::runtime_error(SDL_GetError());vsync=!vsync;saveSettings();}
    void adjustWindowSize(int direction){
        static constexpr std::array<std::pair<unsigned,unsigned>,4> sizes{{{1280,720},{1920,1080},{2560,1440},{3840,2160}}};
        unsigned i=1;for(unsigned n=0;n<sizes.size();++n)if(sizes[n]==std::pair{windowWidth,windowHeight})i=n;
        auto next=sizes[(i+(direction<0?3:1))%sizes.size()];
        if(!SDL_SetWindowSize(window,next.first,next.second))throw std::runtime_error(SDL_GetError());
        windowWidth=next.first;windowHeight=next.second;saveSettings();
    }
    void resetVideo(){
        videoPrefs.set(false,alpha::DisplayPrefs::normal);
        savedTitleScreen.reset();
        if(fullscreen)toggleFullscreen();
        if(!SDL_SetWindowSize(window,1920,1080))throw std::runtime_error(SDL_GetError());
        windowWidth=1920;windowHeight=1080;displayMode(alpha::DisplayMode::Wide);filter=alpha::VideoFilter::Normal2x;scanlines=35;bezel=true;
        if(vsyncSupported&&!vsync)toggleVsync();saveSettings();
    }
    void submitAudio(std::vector<int16_t> pcm){if(!audio||muted||pcm.empty())return;alpha::ProcessAudioOutput(pcm,mono||originalMono,volume);if(audioProbe)audioProbe->insert(audioProbe->end(),pcm.begin(),pcm.end());if(!SDL_PutAudioStreamData(audio,pcm.data(),int(pcm.size()*sizeof(int16_t))))throw std::runtime_error(SDL_GetError());}
    alpha::native_options::OriginalSaveOwner originalSaveOwner()const{
        using Owner=alpha::native_options::OriginalSaveOwner;return assets->upper?Owner::Upper:assets->isAlpha3()?Owner::Alpha3:Owner::Shared;
    }
    std::filesystem::path originalSavePath()const{
        if (assets->hyperMax) return alpha::hyperMaxSaveDirectory(preferences) / "native-options.dat";
        return alpha::titleNativeSavePath(preferences,assets->key());
    }
    std::filesystem::path legacyOriginalSavePath()const{return preferences/"anthology-native-options.dat";}
    bool originalSaveAvailable()const{return std::filesystem::exists(originalSavePath())||(!assets->hyperMax&&alpha::isolatedSaveTitle(assets->key())&&std::filesystem::exists(legacyOriginalSavePath()));}
    alpha::native_options::OriginalSaveDocument readOriginalDocumentAt(const std::filesystem::path& path,alpha::native_options::OriginalSaveOwner owner)const{
        std::ifstream input(path,std::ios::binary|std::ios::ate);if(!input)throw std::runtime_error("Original native save file is missing or unreadable");
        const auto size=input.tellg();if(size!=80+0x3000&&size!=84+0x3000&&size!=88+0x3000)throw alpha::native_options::OriginalSaveFormatError("Original native save file has an invalid size");
        std::vector<uint8_t> bytes(static_cast<size_t>(size));input.seekg(0);input.read(reinterpret_cast<char*>(bytes.data()),bytes.size());if(!input)throw std::runtime_error("Original native save read failed");
        auto doc=alpha::native_options::decodeOriginalSaveDocument(bytes);alpha::native_options::requireOriginalSaveOwner(doc,owner);
        (assets->hyperMax ? hyperMaxKnownSavePolicies : originalKnownSavePolicies[unsigned(owner)])|=doc.policyFlags;return doc;
    }
    alpha::native_options::OriginalSaveDocument readOriginalDocument()const{return readOriginalDocumentAt(originalSavePath(),originalSaveOwner());}
    std::vector<uint8_t> readOriginalSave()const{
        auto doc=std::filesystem::exists(originalSavePath())?readOriginalDocument():
            !assets->hyperMax&&alpha::isolatedSaveTitle(assets->key())?readOriginalDocumentAt(legacyOriginalSavePath(),alpha::native_options::OriginalSaveOwner::Shared):readOriginalDocument();
        if(assets->gemfighter)alpha::native_options::gemfighterSettingsFromImage(doc.image);
        if(assets->hyper)alpha::native_options::hyperSettingsFromImage(doc.image);
        if(assets->upper)alpha::native_options::applyUpperDefaultPolicy(doc);return std::move(doc.image);
    }
    void writeOriginalSave(std::span<const uint8_t> image){
        if(assets->gemfighter)alpha::native_options::gemfighterSettingsFromImage(image);
        const auto owner=originalSaveOwner();uint32_t flags=(assets->hyperMax ? hyperMaxKnownSavePolicies : originalKnownSavePolicies[unsigned(owner)]);
        if(std::filesystem::exists(originalSavePath())){try{flags|=readOriginalDocument().policyFlags;}catch(const alpha::native_options::OriginalSaveFormatError&){/* Explicit SAVE may repair only this title's own file. */}}
        if(owner==alpha::native_options::OriginalSaveOwner::Alpha3)flags=0;
        if(assets->upper)flags|=alpha::native_options::upperDefaultsApplied;
        const auto bytes=alpha::native_options::encodeOriginalSaveDocument({{image.begin(),image.end()},flags,owner});std::string error;
        if(!atomic_write(originalSavePath(),{reinterpret_cast<const char*>(bytes.data()),bytes.size()},error))throw std::runtime_error(error);
        (assets->hyperMax ? hyperMaxKnownSavePolicies : originalKnownSavePolicies[unsigned(owner)])|=flags;
    }
    alpha::native_options::OriginalMenuTitle nativeMenuTitle()const{
        using Title=alpha::native_options::OriginalMenuTitle;
        return assets->gemfighter?Title::GemFighter:assets->hyper?Title::Hyper:assets->upper?Title::Upper:assets->isAlpha3()?Title::Alpha3:assets->alpha1?Title::Alpha:assets->zero2alpha?Title::Zero2Alpha:assets->alpha2?Title::Alpha2:Title::Gold;
    }
    const alpha::native_options::OriginalMenuDefinition* nativeMenuDefinition()const{
        if(assets->gemfighter)return &alpha::native_options::gemfighterMenuDefinition();
        if(assets->hyper)return &alpha::native_options::hyperMenuDefinition();
        if(assets->upper)return &alpha::native_options::upperMenuDefinition();
        if(assets->isAlpha3())return &alpha::native_options::alpha3MenuDefinition();
        if(assets->alpha1)return &alpha::native_options::alphaMenuDefinition();
        if(assets->zero2alpha)return &alpha::native_options::zero2alphaMenuDefinition();
        return assets->alpha2?&alpha::native_options::alpha2MenuDefinition():nullptr;
    }
    alpha::GameRecords originalGoldRecords()const{
        if(assets->gemfighter){const auto bytes=alpha::native_options::gemfighterRecordsFromImage(originalSaveImage);
            alpha::GameRecords result;result.gemfighter=true;result.bytes.assign(bytes.begin(),bytes.end());return result;}
        if(assets->upper){const auto bytes=alpha::native_options::upperRecordsFromImage(originalSaveImage);
            alpha::GameRecords result;result.upper=true;result.bytes.assign(bytes.begin(),bytes.end());return result;}
        if(assets->isAlpha3()){const auto bytes=alpha::native_options::alpha3RecordsFromImage(originalSaveImage);
            alpha::GameRecords result;result.bytes.assign(bytes.begin(),bytes.end());return result;}
        if(assets->alpha1){const auto bytes=alpha::native_options::alphaRecordsFromImage(originalSaveImage);
            alpha::GameRecords result;result.alpha1=true;result.bytes.assign(bytes.begin(),bytes.end());return result;}
        const auto bytes=assets->zero2alpha?alpha::native_options::zero2alphaRecordsFromImage(originalSaveImage):assets->alpha2?alpha::native_options::alpha2RecordsFromImage(originalSaveImage):alpha::native_options::goldRecordsFromImage(originalSaveImage);
        alpha::GameRecords result;result.gold=true;result.bytes.assign(bytes.begin(),bytes.end());return result;
    }
    void writeNativeRecords(std::span<uint8_t> image,std::span<const uint8_t> bytes)const{
        if(assets->gemfighter)alpha::native_options::writeGemFighterRecords(image,bytes);
        else if(assets->upper)alpha::native_options::writeUpperRecords(image,bytes);
        else if(assets->isAlpha3())alpha::native_options::writeAlpha3Records(image,bytes);
        else if(assets->alpha1)alpha::native_options::writeAlphaRecords(image,bytes);
        else if(assets->zero2alpha)alpha::native_options::writeZero2AlphaRecords(image,bytes);
        else if(assets->alpha2)alpha::native_options::writeAlpha2Records(image,bytes);
        else alpha::native_options::writeGoldRecords(image,bytes);
    }
    void writeNativeSettings(std::span<uint8_t> image)const{
        if(assets->gemfighter)alpha::native_options::writeGemFighterSettings(image,game.gemfighterOptions());
        else if(assets->hyper)alpha::native_options::writeHyperSettings(image,game.hyperOptions());
        else if(assets->upper)alpha::native_options::writeUpperSettings(image,game.upperOptions());
        else if(assets->isAlpha3())alpha::native_options::writeAlpha3Settings(image,game.alpha3Options());
        else if(assets->alpha1)alpha::native_options::writeAlphaSettings(image,game.alphaOptions());
        else if(assets->zero2alpha)alpha::native_options::writeZero2AlphaSettings(image,game.zero2alphaOptions());
        else if(assets->alpha2)alpha::native_options::writeAlpha2Settings(image,game.alpha2Options());
        else alpha::native_options::writeGoldSettings(image,game.goldOptions());
    }
    void importNativeSettings(std::span<const uint8_t> image,bool apply=false){
        if(assets->gemfighter){game.gemfighterOptions(alpha::native_options::gemfighterSettingsFromImage(image));
            if(apply){game.gemfighterOptions().apply(game.machine());game.gemfighterOptions().applyVersus(game.machine());}}
        else if(assets->hyper){game.hyperOptions(alpha::native_options::hyperSettingsFromImage(image));
            if(apply){game.hyperOptions().apply(game.machine());game.hyperOptions().applyVersus(game.machine());}}
        else if(assets->upper){game.upperOptions(alpha::native_options::upperSettingsFromImage(image));
            if(apply){game.upperOptions().apply(game.machine());game.upperOptions().applyVersus(game.machine());}}
        else if(assets->isAlpha3()){game.alpha3Options(alpha::native_options::alpha3SettingsFromImage(image));
            if(apply){game.alpha3Options().apply(game.machine());game.alpha3Options().applyVersus(game.machine());}}
        else if(assets->alpha1){game.alphaOptions(alpha::native_options::alphaSettingsFromImage(image));
            if(apply){game.alphaOptions().apply(game.machine());game.alphaOptions().applyVersus(game.machine());}}
        else if(assets->zero2alpha){game.zero2alphaOptions(alpha::native_options::zero2alphaSettingsFromImage(image));
            if(apply){game.zero2alphaOptions().apply(game.machine());game.zero2alphaOptions().applyVersus(game.machine());}}
        else if(assets->alpha2){game.alpha2Options(alpha::native_options::alpha2SettingsFromImage(image));
            if(apply){game.alpha2Options().apply(game.machine());game.alpha2Options().applyVersus(game.machine());}}
        else{game.goldOptions(alpha::native_options::goldSettingsFromImage(image));
            if(apply){game.goldOptions().apply(game.machine());game.goldOptions().applyVersus(game.machine());}}
    }
    void importNativePalettes(alpha::native_options::OriginalGoldMenu& menu){
        if (assets->hyperMax) return;
        const auto bytes=menu.gamePaletteImage();
        if(assets->gemfighter)game.gemfighterPalettes(bytes);else if(assets->hyper)game.hyperPalettes(bytes);else if(assets->upper)game.upperPalettes(bytes);else if(assets->isAlpha3())game.alpha3Palettes(bytes);else if(assets->alpha1)game.alphaPalettes(bytes);else if(assets->zero2alpha)game.zero2alphaPalettes(bytes);else if(assets->alpha2)game.alpha2Palettes(bytes);else game.goldPalettes(bytes);
    }
    std::vector<uint8_t> originalDiskBaseline()const{
        // Read the current validated disk image. A local game state must never
        // roll unrelated anthology preferences back when one record changes.
        // A corrupt existing save requires an explicit original-menu SAVE.
        return std::filesystem::exists(originalSavePath())?readOriginalSave():originalSaveImage;
    }
    void updateOriginalAudio(){
        const auto image=originalMenu?originalMenu->saveImage():std::span<const uint8_t>(originalSaveImage);
        originalMono=!image.empty()&&image[6]==0;
        originalMusicGain=image.empty()?127:unsigned(image[7])*127/15;
        originalEffectsGain=image.empty()?127:unsigned(image[8])*127/15;
        if(audio&&!SDL_SetAudioStreamGain(audio,float(originalMusicGain)/127))throw std::runtime_error(SDL_GetError());
    }
    const alpha::native_options::OriginalDisplayProjection& nativeDisplay(){
        const auto image=originalMenu?originalMenu->saveImage():std::span<const uint8_t>(originalSaveImage);
        const auto fields=alpha::native_options::originalDisplayFields(image);
        if(fields!=originalDisplayKey){originalProjection=alpha::native_options::originalDisplayProjection(image);originalDisplayKey=fields;}
        return originalProjection;
    }
    void loadOriginalPreferences(bool migrateGoldSettings,bool preserveLegacyUpperChoice=false){
        originalMenu.reset();originalSaveImage.clear();originalSoundRequests.clear();
        originalExitQueued=false;originalHeld={};originalRepeat={};
        if(assets->hasNativeOptions()){
            const auto dataDirectory = assets->tables.parent_path();
            const auto directory = assets->hyperMax ? dataDirectory/"native-options" :
                dataDirectory.parent_path()/"menu/native-options";
            if(!originalMenuResources||originalMenuResources->title!=nativeMenuTitle()||
                originalMenuResources->directory!=directory){
                originalMenuResources=std::make_unique<alpha::native_options::OriginalMenuResources>(directory,nativeMenuTitle());
                originalMenuVideo=std::make_unique<alpha::native_options::OriginalMenuVideo>(renderer,*originalMenuResources);
                originalMenuAudio=std::make_unique<alpha::native_options::OriginalMenuAudio>(originalMenuResources->sounds);
                originalControls=std::make_unique<alpha::native_options::OriginalGoldControls>(originalMenuResources->module,
                    assets->gemfighter?alpha::native_options::OriginalControlProfile::GemFighter:assets->hyper?alpha::native_options::OriginalControlProfile::Hyper:assets->upper?alpha::native_options::OriginalControlProfile::Upper:assets->isAlpha3()?alpha::native_options::OriginalControlProfile::Alpha3:assets->alpha1?alpha::native_options::OriginalControlProfile::Alpha:assets->zero2alpha?alpha::native_options::OriginalControlProfile::Zero2Alpha:assets->alpha2?alpha::native_options::OriginalControlProfile::Alpha2:alpha::native_options::OriginalControlProfile::Gold);
                originalDisplayVideo=std::make_unique<alpha::native_options::OriginalDisplayVideo>(renderer);
            }
            const auto& resident=originalMenuResources->resident;
            originalSaveImage.assign(resident.begin()+0xd010,resident.begin()+0x10010);
            if(migrateGoldSettings)writeNativeSettings(originalSaveImage);
            if(assets->upper){alpha::native_options::OriginalSaveDocument doc{originalSaveImage,preserveLegacyUpperChoice?alpha::native_options::upperDefaultsApplied:0};alpha::native_options::applyUpperDefaultPolicy(doc);originalSaveImage.swap(doc.image);}
            if(records&&assets->hasRecordOverlay())writeNativeRecords(originalSaveImage,records->bytes);
            if(originalSaveAvailable()){
                try{originalSaveImage=readOriginalSave();}
                catch(const std::exception& error){menu.notice(std::string(error.what())+" - CURRENT SETTINGS RETAINED");}
            }
            // The original complete image supersedes legacy per-title records.
            // Neither migration nor a cold load writes or removes legacy files.
            if(assets->hasRecordOverlay())records=originalGoldRecords();else records.reset();recordsFileInvalid=false;
            importNativeSettings(originalSaveImage);
            alpha::native_options::OriginalGoldMenu paletteImporter(originalMenuResources->module,
                originalMenuResources->elf,originalSaveImage,originalMenuResources->resident,
                nativeMenuDefinition(),originalMenuResources->externalData);
            importNativePalettes(paletteImporter);
            originalControls->reset();
        }
        updateOriginalAudio();
    }
    void requestOriginalSound(int sound){
        originalSoundRequests.clear();
        auto append=[&](unsigned id){std::array<uint8_t,16> request{};request[0]=id>>8;request[1]=id;request[2]=255;originalSoundRequests.push_back(request);};
        append(0xff00);
        if(sound>=0){
            const unsigned originalCount=assets->gemfighter?alpha::native_options::gemfighterOriginalMenuSoundCount:alpha::SoundPreview::count(*assets);
            if(unsigned(sound)>=originalCount)throw std::runtime_error("Original sound-test ID is invalid");
            append(0xff07);originalSoundRequests.back()[3]=originalSoundRequests.back()[4]=255;
            append(unsigned(sound));
        }
    }
    std::unique_ptr<alpha::native_options::OriginalGoldMenu> makeOriginalOptions(std::span<const uint8_t> image){
        if(!assets->hasNativeOptions()||!originalMenuResources)throw std::runtime_error("Original native menu resources are unavailable");
        auto result=std::make_unique<alpha::native_options::OriginalGoldMenu>(originalMenuResources->module,
            originalMenuResources->elf,image,originalMenuResources->resident,
            nativeMenuDefinition(),originalMenuResources->externalData,
            assets->gemfighter?game.machine().Read16(0xff8110):(assets->isAlpha3()||assets->upper||assets->hyper)?game.machine().Read16(0xff8090):2);
        result->enableAllOptions();
        result->sound=[this](uint32_t service){originalMenuAudio->trigger(service);};
        result->soundSettings=[this](uint32_t service,uint32_t,uint32_t){
            updateOriginalAudio();if(service==0x155a90)requestOriginalSound(-1);
        };
        result->soundTest=[this](int sound){requestOriginalSound(sound);};
        result->vibration=[this](unsigned player,unsigned smallFields,unsigned largeFields,unsigned intensity){
            if(!vibration.at(player))return;
            if(auto* device=input.device(player)){
                const auto fields=std::max(smallFields,largeFields);
                const auto milliseconds=Uint32((uint64_t(fields)*1000000000ull+59637404)/59637405);
                SDL_RumbleGamepad(device,largeFields?Uint16(intensity*257):0,smallFields?65535:0,milliseconds);
            }
        };
        result->storage=[this](bool loading,std::span<uint8_t> image){
            try{
                if(loading){
                    const auto saved=readOriginalSave();
                    std::copy(saved.begin(),saved.end(),image.begin());
                }else{
                    writeOriginalSave(image);
                }
                return true;
            }catch(const std::exception& error){
                alpha::crash::report(error.what());menu.notice(error.what());return false;
            }
        };
        return result;
    }
    void beginOriginalOptions(){
        writeNativeSettings(originalSaveImage);
        if(assets->hasRecordOverlay()){
            const auto current=alpha::GameRecords::capture(game.machine(),assets->upper,assets->compactRecords(),assets->alpha1,assets->gemfighter);
            writeNativeRecords(originalSaveImage,current.bytes);
        }
        originalMenu=makeOriginalOptions(originalSaveImage);
        originalHeld={};originalRepeat={};originalExitQueued=false;
        feedback.stop();stopPreview();if(audio)SDL_ClearAudioStream(audio);
    }
    bool advanceOriginalOptions(rhk::net::Pads pads,bool queueAudio){
        std::array<uint16_t,2> held{},pulse{};
        const std::array<uint64_t,2> players{pads.p1,pads.p2};
        for(unsigned player=0;player<2;++player){
            const auto controls=players[player];auto& h=held[player];
            if(assets->gemfighter)h=alpha::native_options::gemfighterNativeMenuHeld(controls);
            else{
                h=controls&15;
                if(controls&0x10)h|=0x1000;
                if(controls&0x20)h|=0x2000;
                if(controls&0x40)h|=0x100;
                if(controls&0x80)h|=0x10;
                if(controls&0x100)h|=0x200;
                if(controls&0x200)h|=0x400;
                if(controls&0x400)h|=0x10;
            }
            auto& p=pulse[player];p=h&~originalHeld[player];
            if((h&15)==(originalHeld[player]&15)&&(h&15)){
                if(++originalRepeat[player]>=30&&(originalRepeat[player]-30)%5==0)p|=h&15;
            }else originalRepeat[player]=0;
            originalHeld[player]=h;
        }
        const uint16_t heldMask=assets->gemfighter?0x7fff:0xffff;
        const auto confirm=[&](unsigned player){return assets->gemfighter?alpha::native_options::gemfighterNativeMenuConfirm(pulse[player]):uint16_t(pulse[player]&0x10);};
        originalMenu->frame(held[0]&heldMask,pulse[0]&heldMask,confirm(0),held[1]&heldMask,pulse[1]&heldMask,confirm(1),
            alpha::native_options::OriginalGoldControls::padWord(players[0]),
            alpha::native_options::OriginalGoldControls::padWord(players[1]));
        updateOriginalAudio();
        if(originalMenu->finished()&&!originalExitQueued){requestOriginalSound(-1);originalExitQueued=true;}
        if(!originalSoundRequests.empty()&&game.previewRequest(originalSoundRequests.front()))originalSoundRequests.pop_front();
        game.previewAudioFrame();
        auto pcm=std::move(game.machine().audio);game.machine().audio.clear();
        if(queueAudio){submitAudio(std::move(pcm));originalMenuAudio->tick(muted?0:volume,originalEffectsGain);}
        if(originalMenu->finished()&&originalSoundRequests.empty()){
            const auto image=originalMenu->saveImage();originalSaveImage.assign(image.begin(),image.end());
            importNativeSettings(originalSaveImage,true);
            importNativePalettes(*originalMenu);
            if(assets->hasRecordOverlay()){auto restored=originalGoldRecords();restored.restore(game.machine());records=restored;}
            const bool storageFailed=originalMenu->storageStatus=="SAVE/LOAD FAILED";
            originalMenu.reset();originalExitQueued=false;game.finishOriginalOptions();blockActionButtons=true;
            updateOriginalAudio();sceneReady=false;
            if(storageFailed){menu.open(true,"pause");menu.notice("NATIVE SAVE/LOAD FAILED - CURRENT SETTINGS RETAINED");restartClock();}
        }
        return true;
    }
    void playPreview(){if(!preview)preview=std::make_unique<alpha::SoundPreview>(assets);preview->play(soundId);previewEpoch=SDL_GetTicksNS();previewTicks=0;if(audio)SDL_ClearAudioStream(audio);}
    void stopPreview(){if(preview&&preview->playing()){preview->stop();if(audio)SDL_ClearAudioStream(audio);}}
    void updatePreview(uint64_t now){if(!preview||!preview->playing())return;if(!menu.is_open()||menu.page()!="sound"){stopPreview();return;}auto target=rhk::deadline(gameClock,now,previewEpoch,previewTicks).target;while(previewTicks<target){submitAudio(preview->step());++previewTicks;}}
    void adjustVolume(int direction){volume=std::clamp(int(volume)+(direction<0?-5:5),0,100);saveSettings();}
    void adjustMenuMusic(int direction){
        const unsigned next=std::clamp(int(menuMusicVolume)+(direction<0?-5:5),0,100);
        std::string error;
        if(!atomic_write(preferences/"menu-music-volume.ini",std::to_string(next)+"\n",error)){
            menu.notice(error);return;
        }
        menuMusicVolume=next;
    }
    Row menuMusicRow(){
        auto row=action("menu-music","MENU MUSIC VOLUME",[this]{adjustMenuMusic(1);});
        row.kind=Kind::Choice;
        row.adjust=[this](int direction){adjustMenuMusic(direction);};
        row.value=[this]{return std::to_string(menuMusicVolume)+"%";};
        return row;
    }
    unsigned soundCount()const{return alpha::SoundPreview::count(*assets);}
    std::string soundLabel()const{char number[8];std::snprintf(number,sizeof(number),"%03X",soundId);std::string label=number;if(assets->alpha1||assets->gemfighter)return label;if(soundId==(assets->hyper?0x41u:assets->alpha2Audio()?1u:9u))label+=" - RYU THEME";if(soundId==(assets->hyper?0x42u:assets->alpha2Audio()?2u:10u))label+=" - KEN THEME";if(soundId==(assets->hyper?0x45u:assets->alpha2Audio()?3u:13u))label+=" - CHUN-LI THEME";return label;}
    void storeGameOptions(const alpha::GameOptions &next){
        if(assets->hyper&&assets->hasNativeOptions()){
            if(!next.valid())throw std::runtime_error("Invalid Hyper game options");
            auto typed=game.hyperOptions();std::copy_n(next.values.begin(),5,typed.values.begin());
            std::copy_n(next.values.begin()+7,2,typed.versus.begin());
            for(unsigned i=0;i<3;++i)typed.extra[i]=(typed.extra[i]&~alpha::GameOptions::maximum[9+i])|next.values[9+i];
            if(originalSaveImage[9]){auto disk=originalDiskBaseline();alpha::native_options::writeHyperSettings(disk,typed);writeOriginalSave(disk);}
            alpha::native_options::writeHyperSettings(originalSaveImage,typed);game.hyperOptions(typed);return;
        }
        if(assets->upper&&assets->hasNativeOptions()){
            if(!next.valid())throw std::runtime_error("Invalid Upper game options");
            auto typed=game.upperOptions();std::copy_n(next.values.begin(),7,typed.values.begin());
            std::copy_n(next.values.begin()+7,2,typed.versus.begin());
            for(unsigned i=0;i<3;++i)typed.extra[i]=(typed.extra[i]&~alpha::GameOptions::maximum[9+i])|next.values[9+i];
            if(originalSaveImage[9]){auto disk=originalDiskBaseline();alpha::native_options::writeUpperSettings(disk,typed);writeOriginalSave(disk);}
            alpha::native_options::writeUpperSettings(originalSaveImage,typed);game.upperOptions(typed);return;
        }
        if(assets->isAlpha3()&&assets->hasNativeOptions()){
            if(!next.valid())throw std::runtime_error("Invalid Alpha3 game options");
            auto typed=game.alpha3Options();std::copy_n(next.values.begin(),7,typed.values.begin());
            std::copy_n(next.values.begin()+7,2,typed.versus.begin());
            for(unsigned i=0;i<3;++i)typed.extra[i]=(typed.extra[i]&~alpha::GameOptions::maximum[9+i])|next.values[9+i];
            if(originalSaveImage[9]){auto disk=originalDiskBaseline();alpha::native_options::writeAlpha3Settings(disk,typed);writeOriginalSave(disk);}
            alpha::native_options::writeAlpha3Settings(originalSaveImage,typed);game.alpha3Options(typed);return;
        }
        std::string error;if(!atomic_write(gameFile("-options.ini"),next.encode(),error))throw std::runtime_error(error);
        game.options(next);
    }
    void adjustGameOption(unsigned index,int delta){
        auto next=game.options();int count=alpha::GameOptions::maximum[index]+1;
        next.values[index]=(next.values[index]+(delta<0?count-1:1))%count;storeGameOptions(next);
    }
    void storeGoldOptions(const alpha::GoldOptions &next){
        if(!next.valid())throw std::runtime_error("Invalid Gold game options");
        // Keep the host overlay consistent with the original complete save.
        // AUTO SAVE OFF keeps this edit in memory until original-menu SAVE.
        if(originalSaveImage[9]){auto disk=originalDiskBaseline();alpha::native_options::writeGoldSettings(disk,next);writeOriginalSave(disk);}
        alpha::native_options::writeGoldSettings(originalSaveImage,next);
        game.goldOptions(next);
    }
    void adjustGoldOption(unsigned index,int delta){
        auto next=game.goldOptions();
        if(index<6){const int count=alpha::GoldOptions::maximum[index]+1;
            next.values[index]=(next.values[index]+(delta<0?count-1:1))%count;}
        else if(index<8)next.versus[index-6]^=1;
        else throw std::runtime_error("Invalid Gold option");
        storeGoldOptions(next);
    }
    void storeAlpha2Options(const alpha::Alpha2Options&next){
        if(originalSaveImage.empty())throw std::runtime_error("Original Alpha2 save image is unavailable");
        if(originalSaveImage[9]){auto disk=originalDiskBaseline();alpha::native_options::writeAlpha2Settings(disk,next);writeOriginalSave(disk);}
        alpha::native_options::writeAlpha2Settings(originalSaveImage,next);game.alpha2Options(next);
    }
    void adjustAlpha2Option(unsigned index,int delta){
        auto next=game.alpha2Options();if(index<6){const int n=alpha::Alpha2Options::maximum[index]+1;next.values[index]=(next.values[index]+(delta<0?n-1:1))%n;}
        else if(index<8)next.versus[index-6]^=1;else throw std::runtime_error("Invalid Alpha2 option");storeAlpha2Options(next);
    }
    std::vector<uint32_t> originalFrame()const{
        if(restoredFrame.size()==384*224)return restoredFrame;
        return alpha::ReadAuthenticFrame(game,sceneReady&&sceneFrame==game.machine().frame?&wideScene:nullptr);
    }
    std::vector<uint32_t> wideFrame()const{
        if(restoredWideFrame.size()==alpha::widePixels)return restoredWideFrame;
        if(sceneReady&&sceneFrame==game.machine().frame){auto out=wideScene.picture().pixels;for(auto& c:out)c|=0xFF000000;return out;}
        // A legacy save has no raster-time wide picture. Show its original
        // grid until the next simulation tick supplies the expanded scene.
        std::vector<uint32_t> out(alpha::widePixels,0xFF0F0D0A);auto source=originalFrame();
        for(unsigned y=0;y<224;++y)std::copy_n(source.data()+y*384,384,out.data()+y*alpha::wideWidth+alpha::wideSide);
        alpha::ExpandFlatBackdrop(out,alpha::wideWidth,alpha::wideHeight,alpha::wideSide,0,384,224);return out;
    }
    bool originalIntro()const{
        if(const auto* g=networkGame())return g->originalIntro();
        if(sceneReady&&sceneFrame==game.machine().frame)return wideScene.originalIntro();
        return alpha::UsesAuthenticIntro(game);
    }
    alpha::HyperMaxTitleBadge hyperMaxTitleBadge;
    std::vector<uint32_t> displayedFrame()const{
        const bool narrow=original||originalIntro();
        if(const auto* g=networkGame())return g->picture(narrow);
        if(assets->mix)return restoredFrame.size()==alpha::mixPicturePixels?restoredFrame:alpha::ReadMixFrame(game);
        return narrow?originalFrame():wideFrame();
    }
    std::vector<uint8_t> originalFileState()const{
        if(!assets->hasNativeOptions())return {};
        alpha::native_options::OriginalAppState state;state.saveImage=originalSaveImage;
        if(originalMenu)state.menu=originalMenu->snapshot();
        else writeNativeSettings(state.saveImage);
        state.held=originalHeld;state.repeat=originalRepeat;state.rapid=originalControls->phase();
        state.lastP1=lastTickPads.p1;state.lastP2=lastTickPads.p2;
        state.exitQueued=bool(originalMenu)&&originalExitQueued;state.blockActions=blockActionButtons;state.recordsInstalled=recordsInstalled;
        state.soundRequests.assign(originalSoundRequests.begin(),originalSoundRequests.end());state.audio=originalMenuAudio->state();
        return alpha::native_options::encodeOriginalAppState(state);
    }
    void saveState(){
        if(assets->mix){
            saveBinary(gameFile(".state"),alpha::EncodeStateWithFrame(game.save(),displayedFrame()));
            menu.notice("GAME STATE SAVED");
            return;
        }
        const auto state=game.save();const auto frame=originalFrame();const auto wide=wideFrame();const auto native=originalFileState();
        saveBinary(gameFile(".state"),alpha::EncodeStateWithFrame(state,frame,wide,native));menu.notice("GAME STATE SAVED");
    }
    void loadState(){
        std::ifstream f(gameFileForRead(".state"),std::ios::binary|std::ios::ate);
        if(!f||f.tellg()<80||f.tellg()>alpha::stateFileLimit)throw std::runtime_error("Save file is missing or invalid");
        std::vector<uint8_t> bytes(static_cast<size_t>(f.tellg()));f.seekg(0);f.read(reinterpret_cast<char*>(bytes.data()),bytes.size());
        if(!f)throw std::runtime_error("Save read failed");auto decoded=alpha::DecodeStateWithFrame(bytes);
        if(!decoded.frame.empty()&&(decoded.frame.size()==alpha::mixPicturePixels)!=assets->mix)
            throw std::runtime_error("Saved picture belongs to a different edition");
        std::optional<alpha::native_options::OriginalAppState> native;
        std::unique_ptr<alpha::native_options::OriginalGoldMenu> nextMenu;
        std::deque<std::array<uint8_t,16>> nextRequests;
        if(!decoded.nativeState.empty()){
            if(!assets->hasNativeOptions()||!originalMenuResources)throw std::runtime_error("Native menu state belongs to another title");
            native=alpha::native_options::decodeOriginalAppState(decoded.nativeState);
            if(assets->gemfighter)alpha::native_options::gemfighterSettingsFromImage(native->saveImage);
            if(assets->hyper){alpha::native_options::hyperSettingsFromImage(native->saveImage);if(native->recordsInstalled)throw std::runtime_error("Hyper has no native record service");}
            if(!originalMenuAudio->validState(native->audio))throw std::runtime_error("Invalid original menu audio cursor");
            if(!native->menu.empty()){
                nextMenu=makeOriginalOptions(native->saveImage);nextMenu->restoreSnapshot(native->menu);
                if(assets->gemfighter)alpha::native_options::gemfighterSettingsFromImage(nextMenu->saveImage());
                if(assets->hyper)alpha::native_options::hyperSettingsFromImage(nextMenu->saveImage());
            }
            nextRequests.assign(native->soundRequests.begin(),native->soundRequests.end());
        }
        // All menu/file validation precedes the transactional game decoder.
        game.load(decoded.state);originalMenu=std::move(nextMenu);originalSoundRequests=std::move(nextRequests);
        mixServiceFrames=0;
        if(native){
            originalSaveImage=std::move(native->saveImage);originalHeld=native->held;originalRepeat=native->repeat;
            originalControls->phase(native->rapid);originalExitQueued=native->exitQueued;blockActionButtons=native->blockActions;
            lastTickPads={native->lastP1,native->lastP2};recordsInstalled=native->recordsInstalled;originalMenuAudio->restoreState(native->audio);
        }else{
            originalHeld={};originalRepeat={};originalExitQueued=false;lastTickPads={};recordsInstalled=assets->hasRecordOverlay();
            if(originalControls)originalControls->reset();if(originalMenuAudio)originalMenuAudio->reset();
            if(assets->hasNativeOptions())writeNativeSettings(originalSaveImage);
        }
        if(assets->hasNativeOptions()&&assets->hasRecordOverlay()){
            if(recordsInstalled){
                records=alpha::GameRecords::capture(game.machine(),assets->upper,assets->compactRecords(),assets->alpha1,assets->gemfighter);
                writeNativeRecords(originalSaveImage,records->bytes);
            }else records=originalGoldRecords();
        }
        gameFaulted=false;restoredFrame=std::move(decoded.frame);restoredWideFrame=std::move(decoded.wideFrame);
        feedback.stop();stopPreview();if(audio)SDL_ClearAudioStream(audio);updateOriginalAudio();
        sceneReady=false;sceneFrame=~uint64_t(0);restartClock();menu.notice("GAME STATE LOADED");
    }
    void storeRecords(const alpha::GameRecords &next,bool explicitSave=false){
        if(!assets->hasNativeOptions()){saveBinary(gameFile("-records.dat"),next.encode(assets->identity));records=next;return;}
        if(!next.valid()||next.alpha1!=assets->alpha1||next.gold!=assets->compactRecords()||next.upper!=assets->upper||next.gemfighter!=assets->gemfighter)throw std::runtime_error("Invalid original game records");
        auto persist=[&]{auto disk=originalDiskBaseline();writeNativeRecords(disk,next.bytes);writeOriginalSave(disk);};
        if(explicitSave)persist(); // An explicit reset is transactional before changing RAM.
        writeNativeRecords(originalSaveImage,next.bytes);records=next;
        if(!explicitSave&&originalSaveImage[9])persist(); // Failed IO retains working records and the old disk image.
    }
    void updateRecords(){
        if(!assets->hasRecordOverlay())return; // Each game needs its verified record layout.
        if(!recordsInstalled){
            if(!game.recordsReady())return;
            recordDefaults=alpha::GameRecords::capture(game.machine(),assets->upper,assets->compactRecords(),assets->alpha1,assets->gemfighter);
            if(records)records->restore(game.machine());
            recordsInstalled=true;
        }
        if(recordsFileInvalid)return;
        auto next=alpha::GameRecords::capture(game.machine(),assets->upper,assets->compactRecords(),assets->alpha1,assets->gemfighter);if(!records||next!=*records)storeRecords(next);
    }
    void resetGame(){
        if(recordsInstalled&&!gameFaulted)updateRecords();feedback.stop();stopPreview();
        originalMenu.reset();originalSoundRequests.clear();originalHeld={};originalRepeat={};originalExitQueued=false;
        if(originalControls)originalControls->reset();if(originalMenuAudio)originalMenuAudio->reset();if(audio)SDL_ClearAudioStream(audio);
        const auto eeprom=game.machine().eeprom;
        game.reset(0);gameFaulted=false;restoredFrame.clear();restoredWideFrame.clear();recordsInstalled=false;
        if(assets->mix)std::copy(std::begin(eeprom.words),std::end(eeprom.words),std::begin(game.machine().eeprom.words));
        mixServiceFrames=0;
        sceneReady=false;sceneFrame=~uint64_t(0);lastTickPads={};blockActionButtons=true;updateOriginalAudio();restartClock();
    }
    void startMixTraining(){
        if(online->info().busy())throw std::runtime_error("Leave the online lobby before starting Training");
        if(!mixPractice.active()){
            MixPractice session;
            session.arcade=game.save();
            session.arcadeFrame=displayedFrame();
            resetGame();
            mixPractice=std::move(session);
        }else{
            resetGame();
            mixPractice.round.clear();
            mixPractice.roundFrame.clear();
        }
        launched=true;
        menu.close(true);
    }
    void restoreMixPracticeState(const rhk::net::Bytes &state,const std::vector<uint32_t> &frame){
        game.load(state);
        restoredFrame=frame;
        sceneReady=false;
        sceneFrame=~uint64_t(0);
        lastTickPads={};
        blockActionButtons=true;
        feedback.stop();
        restartClock();
    }
    void leaveMixTraining(){
        restoreMixPracticeState(mixPractice.arcade,mixPractice.arcadeFrame);
        mixPractice={};
        gameFaulted=false;
    }
    void requestExit(bool application=false){
        if(menu.is_open()&&menu.page()==alpha::exitGamePageId)return;
        exitApplication=application;
        feedback.stop();stopPreview();if(audio)SDL_ClearAudioStream(audio);
        alpha::requestGameExit(menu);
    }
    void closeGame(){
        try{
            if(mixPractice.active())leaveMixTraining();
            if(launched)resetGame();
        }
        catch(const std::exception &error){menu.notice(error.what());return;}
        if(online->info().busy())online->disconnect();
        launched=false;
        if(exitApplication){running=false;return;}
        menu.open(true,"root");menu.select(carousel.selectedCard());restartClock();
    }
    void resetRecords(){
        if(!recordDefaults){
            alpha::NativeGame fresh(assets);fresh.machine().drawing=false;
            for(unsigned n=0;n<121;++n)fresh.step({n>=90&&n<94?0x400u:0,0});
            if(!fresh.recordsReady())throw std::runtime_error("Original record initialization failed");
            recordDefaults=alpha::GameRecords::capture(fresh.machine(),assets->upper,assets->compactRecords(),assets->alpha1,assets->gemfighter);
        }
        storeRecords(*recordDefaults,true);recordsFileInvalid=false;
        if(recordsInstalled)recordDefaults->restore(game.machine());
        menu.back();menu.notice("ORIGINAL GAME RECORDS RESTORED");
    }
    void loadGamePreferences(){
        soundId=assets->hyper?0x41:assets->alpha2Audio()?1:9;
        records.reset();recordDefaults.reset();recordsInstalled=false;recordsFileInvalid=false;
        mixServiceFrames=0;
        if(assets->mix){
            auto &eeprom=game.machine().eeprom;
            std::array<unsigned char,sizeof(eeprom.words)> encoded{};
            std::ifstream file(gameFile("-board.dat"),std::ios::binary|std::ios::ate);
            if(file&&file.tellg()==encoded.size()){
                file.seekg(0);
                if(file.read(reinterpret_cast<char*>(encoded.data()),encoded.size()))
                    for(size_t word=0;word<encoded.size()/2;++word)
                        eeprom.words[word]=uint16_t(encoded[2*word]<<8)|encoded[2*word+1];
            }
        }
        std::ifstream rulesFile(gameFileForRead("-options.ini"),std::ios::binary);
        bool migrateGoldSettings=false,preserveLegacyUpperChoice=false;
        if(rulesFile&&(assets->hasOptionOverlay()||assets->hasNativeOptions())){
            std::string text((std::istreambuf_iterator<char>(rulesFile)),{});
            try{
                if(assets->gemfighter){game.gemfighterOptions(alpha::GemFighterOptions::decode(text));migrateGoldSettings=true;}
                else if(assets->hyper){
                    if(text.starts_with("HYPERNATIVE1"))game.hyperOptions(alpha::HyperOptions::decode(text));
                    else{const auto old=alpha::GameOptions::decode(text);game.options(old);auto typed=game.hyperOptions();typed.opaqueSelectors={old.values[5],old.values[6]};game.hyperOptions(typed);}
                    migrateGoldSettings=true;
                }else if(assets->upper){
                    if(text.starts_with("UPPERNATIVE1")){game.upperOptions(alpha::UpperOptions::decode(text));preserveLegacyUpperChoice=true;}
                    else game.options(alpha::GameOptions::decode(text));
                    migrateGoldSettings=true;
                }else if(assets->isAlpha3()){
                    if(text.starts_with("ALPHA3NATIVE1"))game.alpha3Options(alpha::Alpha3Options::decode(text));
                    else game.options(alpha::GameOptions::decode(text));
                    migrateGoldSettings=true;
                }else if(assets->alpha1){game.alphaOptions(alpha::AlphaOptions::decode(text));migrateGoldSettings=true;}
                else if(assets->zero2alpha){game.zero2alphaOptions(alpha::Zero2AlphaOptions::decode(text));migrateGoldSettings=true;}
                else if(assets->gold){game.goldOptions(alpha::GoldOptions::decode(text));migrateGoldSettings=true;}
                else if(assets->alpha2){game.alpha2Options(alpha::Alpha2Options::decode(text));migrateGoldSettings=true;}
                else game.options(alpha::GameOptions::decode(text));
            }catch(const std::exception&){menu.notice("INVALID SAVED GAME OPTIONS - DEFAULTS LOADED");}
        }
        std::ifstream recordFile(gameFileForRead("-records.dat"),std::ios::binary|std::ios::ate);
        if(recordFile&&assets->hasRecordOverlay()){try{if(recordFile.tellg()!=80+alpha::GameRecords::byteCount(assets->upper,assets->compactRecords(),assets->alpha1,assets->gemfighter))throw std::runtime_error("Invalid record file size");std::vector<uint8_t> bytes(80+alpha::GameRecords::byteCount(assets->upper,assets->compactRecords(),assets->alpha1,assets->gemfighter));recordFile.seekg(0);recordFile.read(reinterpret_cast<char*>(bytes.data()),bytes.size());if(!recordFile)throw std::runtime_error("Record read failed");records=alpha::GameRecords::decode(bytes,assets->identity,assets->upper,assets->compactRecords(),assets->alpha1,assets->gemfighter);}catch(const std::exception&){recordsFileInvalid=true;menu.notice("INVALID RECORD FILE - RESET RECORDS TO REPLACE");}}
        loadOriginalPreferences(migrateGoldSettings,preserveLegacyUpperChoice);
    }
    void configureAudio(){
        SDL_DestroyAudioStream(audio);audio=nullptr;
        SDL_AudioSpec spec{};spec.format=SDL_AUDIO_S16;spec.channels=2;spec.freq=assets->hyper?48000:cps2recomp::QSound::kSampleRate;
        audio=SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&spec,nullptr,nullptr);
        if(audio){SDL_SetAudioStreamFrequencyRatio(audio,float(alpha::gameRateHz/cps2recomp::Machine::kFramesPerSecond));SDL_ResumeAudioStreamDevice(audio);updateOriginalAudio();}
    }
    std::filesystem::path maxData()const{return assets->tables.parent_path().parent_path()/"max";}
    bool maxReady()const{return alpha::MaxLauncher::available(maxData());}
    std::filesystem::path hyperMaxData()const{return assets->tables.parent_path().parent_path()/"hyper-max";}
    bool hyperMaxReady()const{
#ifdef ALPHA_COLLECTION_HYPER_MAX
        return missingHyperMaxFile(hyperMaxData()).empty();
#else
        return false;
#endif
    }
    static bool nativeCollectionCard(std::string_view key){
        return key!="max"&&key!="publicity"&&key!="saturn-zero3"&&!alpha::handheldProfile(key);
    }
    std::filesystem::path saturnData()const{return assets->tables.parent_path().parent_path()/"saturn";}
    bool saturnReady()const{return alpha::SaturnLauncher::componentAvailable(saturnData());}
    std::filesystem::path naomiData()const{return assets->tables.parent_path().parent_path()/"naomi/upper";}
    bool naomiReady()const{return alpha::NaomiLauncher::componentAvailable();}
    std::filesystem::path dreamcastData()const{return assets->tables.parent_path().parent_path()/"dreamcast/zero3ms";}
    bool dreamcastReady()const{return alpha::DreamcastLauncher::componentAvailable();}
    std::filesystem::path handheldData()const{
#ifndef _WIN32
        if(const char *path=SDL_getenv("ALPHA_HANDHELD_QA_ROOT"))return std::filesystem::path(path);
#endif
        return assets->tables.parent_path().parent_path()/"handheld";
    }
    bool handheldReady(std::string_view key)const{
        const auto *p=alpha::handheldProfile(key);return p&&alpha::HandheldLauncher::available(handheldData(),*p);
    }
    bool cardReady(const alpha::CollectionCard &card)const{
        if(!card.playable)return false;
        if(std::string_view(card.id)=="max")return maxReady();
        if(std::string_view(card.id)=="hyper-max")return hyperMaxReady();
        if(std::string_view(card.id)=="saturn-zero3")return saturnReady();
        if(alpha::handheldProfile(card.id))return handheldReady(card.id);
        return true;
    }
    void launchHandheld(const alpha::HandheldProfile &p){
        if(online->info().busy())throw std::runtime_error("Leave the online lobby before changing games");
        feedback.stop();stopPreview();if(recordsInstalled)updateRecords();
        const auto *desktop=SDL_GetDesktopDisplayMode(SDL_GetDisplayForWindow(window));
        const int width=desktop?desktop->w:1920,height=desktop?desktop->h:1080;
        handheldLauncher.launch(handheldData(),p,preferences,width,height,muted,handheldLaunchArguments);
#ifdef _WIN32
        SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");
        handheldExitHeld=handheldConfirming=handheldClosing=false;
#endif
        if(audio){SDL_ClearAudioStream(audio);SDL_PauseAudioStreamDevice(audio);}
        if(fullscreen)SDL_SetWindowFullscreen(window,false);
        SDL_HideWindow(window);
    }
    std::optional<int> pollHandheld(){
        auto status=handheldLauncher.poll();if(!status)return {};
#ifdef _WIN32
        SDL_ResetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS);
        handheldExitHeld=handheldConfirming=handheldClosing=false;
#endif
        if(fullscreen)SDL_SetWindowFullscreen(window,true);
        SDL_ShowWindow(window);SDL_RaiseWindow(window);
        if(audio)SDL_ResumeAudioStreamDevice(audio);
        menu.open(true,"root");for(unsigned i=0;i<alpha::collectionCards.size();++i)if(alpha::collectionCards[i].id==handheldLauncher.key())menu.select(i);
        if(*status)menu.notice("HANDHELD CLOSED WITH ERROR "+std::to_string(*status));
        blockActionButtons=true;restartClock();return status;
    }
#ifdef _WIN32
    void requestHandheldExit(){
        if(handheldConfirming||handheldClosing)return;
        handheldConfirming=true;
        menu.open(true,std::string(alpha::exitGamePageId));
        SDL_ShowWindow(window);SDL_RaiseWindow(window);
    }
    void handleHandheldExit(double dt){
        SDL_Event event;
        while(SDL_PollEvent(&event)){
            if(fullscreenShortcut_.handle(event,[this]{toggleFullscreen();}))continue;
            input.event(event);
            if(event.type==SDL_EVENT_QUIT)requestHandheldExit();
            else if(handheldConfirming)overlay.event(event,menu);
        }
        bool held=false;
        for(unsigned player=0;player<2;++player){
            if(auto *pad=input.device(player);pad&&SDL_GetGamepadButton(pad,SDL_GAMEPAD_BUTTON_START)&&
               SDL_GetGamepadButton(pad,SDL_GAMEPAD_BUTTON_BACK))held=true;
        }
        if(handheldLauncher.drivesForeground()&&held&&!handheldExitHeld)requestHandheldExit();
        handheldExitHeld=held;
        if(!handheldConfirming)return;
        if(!menu.is_open()){
            handheldConfirming=false;SDL_HideWindow(window);
            if(!handheldClosing)handheldLauncher.restoreFocus();
            return;
        }
        overlay.update(dt,menu);render();SDL_RenderPresent(renderer);
    }
#endif
    void launchMax(std::span<const std::string> extra={},
                   alpha::MaxLauncher::Edition edition=alpha::MaxLauncher::Edition::Alpha3){
        feedback.stop();stopPreview();if(recordsInstalled)updateRecords();
        maxLauncher.launch(edition==alpha::MaxLauncher::Edition::Hyper?hyperMaxData():maxData(),extra,edition);
        activeMaxEdition=edition;
        alpha::suspendSelectorForChild(menu,overlay);
        if(audio){SDL_ClearAudioStream(audio);SDL_PauseAudioStreamDevice(audio);}
        if(fullscreen)SDL_SetWindowFullscreen(window,false);
        SDL_HideWindow(window);
    }
    std::optional<int> pollMax(){
        auto status=maxLauncher.poll();if(!status)return {};
        if(fullscreen)SDL_SetWindowFullscreen(window,true);
        const std::string_view key=activeMaxEdition==alpha::MaxLauncher::Edition::Hyper?"hyper-max":"max";
        unsigned selected=0;for(unsigned i=0;i<alpha::collectionCards.size();++i)if(std::string_view(alpha::collectionCards[i].id)==key)selected=i;
        alpha::restoreSelectorFromChild(window,menu,overlay,selected,maxReturnInput);
        if(audio)SDL_ResumeAudioStreamDevice(audio);
        if(auto notice=alpha::maxExitNotice(*status);!notice.empty())menu.notice(notice);
        blockActionButtons=true;restartClock();return status;
    }
    void launchSaturn(){
        if(online->info().busy())throw std::runtime_error("Leave the online lobby before changing games");
        if(alpha::saturn::files::find(saturnData(),preferences).empty()){
            if(!alpha::SaturnLauncher::componentAvailable(saturnData()))throw std::runtime_error("Saturn component is missing. Re-extract the current update.");
            if(!alpha::saturn::files::choose(window,saturnData(),preferences)){menu.notice("SATURN GAME SELECTION CANCELLED");return;}
        }
        feedback.stop();stopPreview();if(recordsInstalled)updateRecords();
        std::array<std::string,2> language{"--language",saturnEnglish?"english":"japanese"};
        saturnLauncher.launch(saturnData(),preferences,language);
        if(audio){SDL_ClearAudioStream(audio);SDL_PauseAudioStreamDevice(audio);}
        if(fullscreen)SDL_SetWindowFullscreen(window,false);
        SDL_HideWindow(window);
    }
    std::optional<int> pollSaturn(){
        auto status=saturnLauncher.poll();if(!status)return {};
        if(fullscreen)SDL_SetWindowFullscreen(window,true);
        SDL_ShowWindow(window);SDL_RaiseWindow(window);if(audio)SDL_ResumeAudioStreamDevice(audio);
        menu.open(true,"root");for(unsigned i=0;i<alpha::collectionCards.size();++i)if(std::string_view(alpha::collectionCards[i].id)=="saturn-zero3")menu.select(i);
        if(*status)menu.notice("SATURN CLOSED WITH ERROR "+std::to_string(*status)+" - SEE logs/AlphaSaturn.log");
        blockActionButtons=true;restartClock();return status;
    }
    void launchNaomi(){
        if(online->info().busy())throw std::runtime_error("Leave the online lobby before changing games");
        if(!naomiReady()){menu.notice("NAOMI COMPONENT IS MISSING - RE-EXTRACT THE CURRENT BETA");return;}
        if(alpha::naomi::files::find(naomiData(),preferences).empty()&&
           !alpha::naomi::files::choose(window,naomiData(),preferences)){
            menu.notice("NAOMI GAME SELECTION CANCELLED");return;
        }
        feedback.stop();stopPreview();if(recordsInstalled)updateRecords();
        alpha::crash::select("naomi","launch native game");
        std::array<std::string,4> language{"--language",alpha::languageArgument(naomiLanguage),"--bezel-default",bezel?"on":"off"};
        naomiLauncher.launch(naomiData(),preferences,language);
        if(audio){SDL_ClearAudioStream(audio);SDL_PauseAudioStreamDevice(audio);}
        if(fullscreen)SDL_SetWindowFullscreen(window,false);
        SDL_HideWindow(window);
    }
    std::optional<int> pollNaomi(){
        auto status=naomiLauncher.poll();if(!status)return {};
#ifdef _WIN32
        discBezel.close();
#endif
        if(fullscreen)SDL_SetWindowFullscreen(window,true);
        SDL_ShowWindow(window);SDL_RaiseWindow(window);
        if(audio)SDL_ResumeAudioStreamDevice(audio);
        alpha::crash::select("collection","version selector");
        menu.open(true,"upper-versions");menu.select(1);
        if(*status)menu.notice("NAOMI CLOSED WITH ERROR "+std::to_string(*status)+" - SEE logs/AlphaNaomi.log");
        blockActionButtons=true;restartClock();return status;
    }
    void launchPublicity(bool japan){
        if(online->info().busy())throw std::runtime_error("Leave the online lobby before changing games");
        if(!alpha::PublicityLauncher::available())throw std::runtime_error("Capcom Power System Changer component is missing. Re-extract the current beta build.");
        auto root=assets->tables.parent_path().parent_path();auto gamePath=alpha::PublicityLauncher::find(root,preferences);
        if(gamePath.empty()){
            if(!alpha::PublicityLauncher::choose(window,root,preferences)){menu.notice("CAPCOM POWER SYSTEM CHANGER GAME SELECTION CANCELLED");return;}
            gamePath=alpha::PublicityLauncher::find(root,preferences);
        }
        feedback.stop();stopPreview();publicityLauncher.launch(gamePath,preferences,japan);
        alpha::suspendSelectorForChild(menu,overlay);
        if(audio){SDL_ClearAudioStream(audio);SDL_PauseAudioStreamDevice(audio);}
        if(fullscreen)SDL_SetWindowFullscreen(window,false);SDL_HideWindow(window);
    }
    std::optional<int> pollPublicity(){
        auto status=publicityLauncher.poll();if(!status)return{};publicitySettingsLoaded=false;
        if(fullscreen)SDL_SetWindowFullscreen(window,true);SDL_ShowWindow(window);SDL_RaiseWindow(window);
        if(audio)SDL_ResumeAudioStreamDevice(audio);
        unsigned selected=0;for(unsigned i=0;i<alpha::collectionCards.size();++i)if(std::string_view(alpha::collectionCards[i].id)=="publicity")selected=i;
        alpha::restoreSelectorFromChild(window,menu,overlay,selected,maxReturnInput);
        if(*status)menu.notice("CAPCOM POWER SYSTEM CHANGER CLOSED WITH ERROR "+std::to_string(*status)+" - SEE logs/AlphaPublicity.log");
        blockActionButtons=true;restartClock();return status;
    }
    void launchDreamcast(){
        if(online->info().busy())throw std::runtime_error("Leave the online lobby before changing games");
        if(!dreamcastReady()){menu.notice("DREAMCAST COMPONENT IS MISSING - RE-EXTRACT THE CURRENT BETA");return;}
        if(alpha::dreamcast::files::find(dreamcastData(),preferences).empty()&&
           !alpha::dreamcast::files::choose(window,dreamcastData(),preferences)){
            menu.notice("DREAMCAST GAME SELECTION CANCELLED");return;
        }
        feedback.stop();stopPreview();if(recordsInstalled)updateRecords();
        alpha::crash::select("dreamcast","launch native game");
        std::array<std::string,4> language{"--language",alpha::languageArgument(dreamcastLanguage),"--bezel-default",bezel?"on":"off"};
        dreamcastLauncher.launch(dreamcastData(),preferences,language);
        if(audio){SDL_ClearAudioStream(audio);SDL_PauseAudioStreamDevice(audio);}
        if(fullscreen)SDL_SetWindowFullscreen(window,false);
        SDL_HideWindow(window);
    }
    std::optional<int> pollDreamcast(){
        auto status=dreamcastLauncher.poll();if(!status)return {};
#ifdef _WIN32
        discBezel.close();
#endif
        if(fullscreen)SDL_SetWindowFullscreen(window,true);
        SDL_ShowWindow(window);SDL_RaiseWindow(window);
        if(audio)SDL_ResumeAudioStreamDevice(audio);
        alpha::crash::select("collection","version selector");
        menu.open(true,"upper-versions");menu.select(2);
        if(*status)menu.notice("DREAMCAST CLOSED WITH ERROR "+std::to_string(*status)+" - SEE logs/AlphaDreamcast.log");
        blockActionButtons=true;restartClock();return status;
    }
    void selectNativeCard(const alpha::CollectionCard &card){
        if(online->info().busy())throw std::runtime_error("Leave the online lobby before changing games");
        if(std::string_view(card.id)!=assets->key()){
            auto next=std::make_shared<alpha::Assets>(assets->tables.parent_path().parent_path()/card.id);
            if (next->hyperMax) std::filesystem::create_directories(alpha::hyperMaxSaveDirectory(preferences));
            if(recordsInstalled&&!gameFaulted)updateRecords();
            feedback.stop();stopPreview();preview.reset();
            game.select(next);assets=std::move(next);gameFaulted=false;
            loadTitlePresentation();loadTitleControls();
            restoredFrame.clear();restoredWideFrame.clear();
            wideScene=alpha::WideScene{};sceneReady=false;sceneFrame=~uint64_t(0);lastTickPads={};blockActionButtons=true;
            loadGamePreferences();
            configureAudio();
        }
    }
    void launchCard(const alpha::CollectionCard &card){
        if(online->info().busy())throw std::runtime_error("Leave the online lobby before changing games");
        alpha::crash::select(card.id,"launch card");
        if(std::string_view(card.id)=="publicity"){menu.navigate("publicity-versions");return;}
        if(std::string_view(card.id)=="max"){launchMax(maxLaunchArguments);return;}
        if(std::string_view(card.id)=="saturn-zero3"){menu.navigate("saturn-disc");return;}
        if(const auto *p=alpha::handheldProfile(card.id)){launchHandheld(*p);return;}
        if(mixPractice.active())leaveMixTraining();
        selectNativeCard(card);
        // Same-title launches skip loadTitlePresentation. Restore the game's
        // own choice when leaving the initial selector in that case as well.
        if(savedTitleScreen){
            if(fullscreen!=*savedTitleScreen && !SDL_SetWindowFullscreen(window,*savedTitleScreen))
                throw std::runtime_error(SDL_GetError());
            fullscreen=*savedTitleScreen;
            savedTitleScreen.reset();
        }
        if(gameFaulted){resetGame();gameFaulted=false;}
        if(assets->mix)menu.select(alpha::alpha3CardIndex);
        carousel.cancelMixTaps();
        launched=true;menuMusic.update(false,0);menu.close(true);restartClock();
    }
    Page page(std::string_view id) {
        if(id==alpha::exitGamePageId)return alpha::exitGamePage(menu,[this]{
#ifdef _WIN32
            if(handheldConfirming){
                if(!handheldLauncher.requestClose()){menu.notice("COULD NOT CLOSE THE HANDHELD GAME");return;}
                handheldClosing=true;menu.close(true);return;
            }
#endif
            closeGame();
        });
        if(online)if(auto p=online->page(id,menu))return *p;
        Page p;
        if(id=="filters")return videoPrefs.page(menu,[this]{displayMode(alpha::DisplayMode::Authentic);saveSettings();},!original);
        if(id=="portable-filters")return portableVideo.page(menu,{},false,true);
        if(id=="publicity-filters")return publicityVideo.page(menu,[this]{
            auto next=publicitySettings;next.original=true;next.integerPixels=false;
            std::string error;if(!atomic_write(preferences/"publicity-settings.ini",next.encode(),error))throw std::runtime_error(error);
            publicitySettings=next;
        },!publicitySettings.original);
        if(id=="publicity-options"||id=="publicity-video"||id=="publicity-audio"){
            if(!publicitySettingsLoaded){
                publicitySettings={};std::ifstream f(preferences/"publicity-settings.ini",std::ios::binary|std::ios::ate);
                if(f){auto bytes=f.tellg();if(bytes<0||bytes>4096)throw std::runtime_error("Invalid Capcom Power System Changer settings size");std::string text(size_t(bytes),'\0');f.seekg(0);f.read(text.data(),text.size());publicitySettings=alpha::PresentationOptions::decode(text);}publicityVideo.load(preferences,"publicity",publicitySettings.filter);publicitySettingsLoaded=true;
            }
            if(id!="publicity-options"){
                auto options=alpha::publicity::optionsPage(id=="publicity-video",publicitySettings,[this]{std::string error;if(!atomic_write(preferences/"publicity-settings.ini",publicitySettings.encode(),error))throw std::runtime_error(error);},[this](std::string text){menu.notice(std::move(text));},nullptr,&publicityVideo,&menu);
                if(id=="publicity-audio")options.rows.push_back(menuMusicRow());
                return options;
            }
            p.title="(Capcom Power System Changer)";
            p.rows={action("video","VIDEO OPTIONS",[this]{menu.navigate("publicity-video");}),action("audio","AUDIO OPTIONS",[this]{menu.navigate("publicity-audio");}),action("controls","CONTROLS",[this]{menu.navigate("controls");})};return p;
        }
        if(id=="publicity-versions"){
            return alpha::publicityVersionsPage([this](bool japan){try{launchPublicity(japan);}catch(const std::exception& e){alpha::crash::report(e.what());menu.notice(e.what());}});
        }
        if(id=="startup")return startupOptions.page(menu,preferences);
        if(id=="root") {
            p.title=ALPHA_COLLECTION_TITLE;p.cards=true;
            for(const auto &card:alpha::collectionCards){
                auto row=action(card.id,card.title,[this,card]{
                    if(std::string_view(card.id)=="alpha3"){
                        if(carousel.mixFlipping())return;
                        if(carousel.mixSelected()){launchCard(alpha::mixCard);return;}
                    }
                    if(std::string_view(card.id)=="upper"){menu.navigate("upper-versions");return;}
                    if(std::string_view(card.id)=="saturn-zero3"){menu.navigate("saturn-disc");return;}
#ifdef ALPHA_COLLECTION_HYPER_MAX
                    if(std::string_view(card.id)=="hyper-max"){
                        const auto missing=missingHyperMaxFile(hyperMaxData());
                        if(!missing.empty()){menu.notice(hyperMaxMissingNotice(missing));return;}
                        launchCard(card);
                        return;
                    }
#endif
                    if(!cardReady(card)){
                        menu.notice(std::string_view(card.id)=="hyper-max"?"HYPER MAX PLAYER AND GAME DATA REQUIRED":"THIS GAME IS NOT YET PLAYABLE");
                        return;
                    }
                    launchCard(card);
                });
                row.adjust=[this](int direction){int count=int(alpha::collectionCards.size());menu.select((menu.selection()+count+(direction<0?-1:1))%count);menu.clear_notice();};
                p.rows.push_back(std::move(row));
            }
            p.rows.push_back(action("options","OPTIONS",[this]{
                const auto slot=carousel.selectedCard();
                const auto& selected=alpha::collectionCards[slot];
                if(const auto* profile=alpha::handheldProfile(selected.id)){
                    portableVideo.load(preferences,profile->key,profile->lcd?alpha::VideoFilter::Nearest:alpha::VideoFilter::Normal2x);
                    menu.navigate("portable-filters");return;
                }
                if(slot==alpha::alpha3CardIndex){
                    if(carousel.mixFlipping())return;
                    if(carousel.mixSelected())selectNativeCard(alpha::mixCard);
                    else if(cardReady(selected))selectNativeCard(selected);
                }
                else if(nativeCollectionCard(selected.id)&&cardReady(selected))selectNativeCard(selected);
                menu.navigate(std::string_view(alpha::collectionCards[slot].id)=="publicity"?"publicity-options":"options");
            }));
            p.rows.push_back(action("quit","QUIT",[this]{requestExit(true);}));
            p.rows.push_back(action("training","TRAINING",[this]{
                if(carousel.selectedCard()==alpha::alpha3CardIndex&&carousel.mixSelected()){
                    launchCard(alpha::mixCard);
                    startMixTraining();
                }else menu.notice("TRAINING MODE IS NOT YET CONNECTED");
            }));
            p.rows.push_back(action("controllers","CONTROLLER SETTINGS",[this]{menu.navigate("controls");}));
            p.rows.push_back(action("start","START GAME",[this]{menu.select(carousel.selectedCard());menu.key(Key::Accept);}));
            p.rows.push_back(action("startup","STARTUP",[this]{menu.navigate("startup");}));
            for(unsigned i=alpha::collectionCards.size();i<p.rows.size();++i)p.rows[i].adjust=[this](int direction){
                auto at=std::find(alpha::menuActions.begin(),alpha::menuActions.end(),unsigned(menu.selection()));
                auto index=unsigned(at-alpha::menuActions.begin());menu.select(alpha::menuActions[(index+(direction<0?alpha::menuActions.size()-1:1))%alpha::menuActions.size()]);
            };
        } else if(id=="saturn-disc") {
            p.title="SEGA SATURN";
            p.rows.push_back(action("disc","START GAME",[this]{launchSaturn();}));
            auto language=action("language","LANGUAGE",[this]{saturnEnglish=!saturnEnglish;});language.kind=Kind::Choice;language.value=[this]{return saturnEnglish?"English":"Japanese";};language.adjust=[fn=language.activate](int){fn();};p.rows.push_back(std::move(language));
        } else if(id=="upper-versions") {
            p.title="ALPHA 3 UPPER - SELECT VERSION";
            p.rows.push_back(action("upper-ps2","PLAYSTATION 2 - ALPHA ANTHOLOGY",[this]{
                const auto card=std::find_if(alpha::collectionCards.begin(),alpha::collectionCards.end(),[](const auto &c){return std::string_view(c.id)=="upper";});
                launchCard(*card);
            }));
            p.rows.push_back(action("upper-naomi","NAOMI GD-ROM - ZERO 3 UPPER",[this]{menu.navigate("naomi-launch");}));
            p.rows.push_back(action("upper-dreamcast","DREAMCAST - FOR MATCHING SERVICE",[this]{menu.navigate("dreamcast-launch");}));
            for(auto &row:p.rows)row.adjust=[this](int direction){menu.select((menu.selection()+(direction<0?2:1))%3);menu.clear_notice();};
        } else if(id=="naomi-launch"||id=="dreamcast-launch") {
            const bool naomi=id=="naomi-launch";
            p.title=naomi?"NAOMI - ZERO 3 UPPER":"DREAMCAST - FOR MATCHING SERVICE";
            auto start=action("start","START GAME",[this,naomi]{if(naomi)launchNaomi();else launchDreamcast();});
            auto change=action("language","LANGUAGE",[this,naomi]{
                auto& value=naomi?naomiLanguage:dreamcastLanguage;
                const auto next=value==alpha::GameLanguage::English?alpha::GameLanguage::Japanese:alpha::GameLanguage::English;
                std::string error;if(!atomic_write(preferences/(naomi?"naomi-language.ini":"dreamcast-language.ini"),std::string(alpha::languageArgument(next))+"\n",error))throw std::runtime_error(error);
                value=next;
            });
            return alpha::nativeLaunchPage(p.title,[this,naomi]{return naomi?naomiLanguage:dreamcastLanguage;},start.activate,change.activate);
        } else if(id=="pause") {
            p.title=ALPHA_COLLECTION_TITLE;p.description=assets->title();p.root=true;
            p.rows={action("resume","RESUME",[this]{menu.close();restartClock();}),action("options","OPTIONS",[this]{menu.navigate("options");}),
                action("online","ONLINE PLAY",[this]{openOnline();}),
                action("save","SAVE GAME STATE",[this]{saveState();}),action("load","LOAD GAME STATE",[this]{loadState();}),
                action("reset","RESTART GAME",[this]{resetGame();}),action("games","GAME SELECT",[this]{requestExit();}),action("quit","QUIT",[this]{requestExit(true);})};
            if(assets->mix&&mixPractice.active()){
                p.description="STREET FIGHTER ZERO 3 MIX - TRAINING";
                p.rows.erase(p.rows.begin()+2,p.rows.begin()+6);
                p.rows.insert(p.rows.begin()+1,action("training","TRAINING SETTINGS",[this]{menu.navigate("mix-training");}));
            }else if(assets->mix){
                auto train=action("training","TRAINING",[this]{startMixTraining();});
                train.enabled=[this]{return !online->info().busy();};
                p.rows.insert(p.rows.begin()+2,std::move(train));
            }
            for(auto& row:p.rows)if(row.id=="save"||row.id=="load"||row.id=="reset"){
                row.enabled=[this]{return !online->info().busy();};row.help="LEAVE THE ONLINE LOBBY BEFORE CHANGING LOCAL GAME STATE";
            }
        } else if(id=="mix-training"&&assets->mix&&mixPractice.active()){
            p.title="MIX TRAINING";
            p.description="Hold P1 Start to select for P2. The timer stays at 99 and both fighters recover health.";
            Row dummy;
            dummy.id="dummy";
            dummy.label="P2 DUMMY";
            dummy.kind=Kind::Choice;
            dummy.value=[this]{return alpha::mix_training::dummyNames[unsigned(mixPractice.dummy)];};
            dummy.adjust=[this](int direction){
                const unsigned count=alpha::mix_training::dummyNames.size();
                mixPractice.dummy=alpha::mix_training::Dummy((unsigned(mixPractice.dummy)+(direction<0?count-1:1))%count);
            };
            dummy.activate=[adjust=dummy.adjust]{adjust(1);};
            p.rows.push_back(std::move(dummy));
            auto reset=action("round","RESET PRACTICE ROUND",[this]{
                restoreMixPracticeState(mixPractice.round,mixPractice.roundFrame);
                menu.close(true);
            });
            reset.enabled=[this]{return !mixPractice.round.empty();};
            p.rows.push_back(std::move(reset));
            p.rows.push_back(action("fighters","CHOOSE FIGHTERS",[this]{startMixTraining();}));
            p.rows.push_back(action("arcade","RETURN TO ARCADE",[this]{leaveMixTraining();menu.close(true);}));
        } else if(id=="options") {
            p.title="OPTIONS";
            p.rows.push_back(action("video","VIDEO OPTIONS",[this]{menu.navigate("video");}));
            p.rows.push_back(action("sound","SOUND OPTIONS",[this]{menu.navigate("sound");}));
            p.rows.push_back(action("rules","GAME OPTIONS",[this]{menu.navigate("rules");}));
            if(assets->mix){
                p.rows.back()=action("rules","ARCADE SETTINGS AND RECORDS",[this]{menu.navigate("mix-settings");});
                if(mixPractice.active())p.rows.pop_back();
                p.rows.push_back(action("help","MIX CONTROLS",[this]{menu.navigate("mix-controls");}));
            } else p.rows.push_back(action("extras","EXTRA OPTIONS",[this]{menu.navigate("extras");}));
            if(!assets->mix&&!assets->hasOptionOverlay())for(unsigned row:{2,3}){
                p.rows[row].enabled=[] {return false;};
                p.rows[row].help=std::string(assets->title())+" GAME OPTIONS ARE NOT YET CONNECTED";
            }
            p.rows.push_back(action("controls","CONTROLS",[this]{menu.navigate("controls");}));
            p.rows.push_back(action("online","ONLINE PLAY",[this]{openOnline();}));
            for(auto& row:p.rows)if(row.id=="rules"||row.id=="extras"){
                auto previous=row.enabled;row.enabled=[this,previous]{return !online->info().busy()&&(!previous||previous());};
                row.help="GAME RULES ARE LOCKED WHILE CONNECTED";
            }
            if(assets->hasRecordOverlay())p.rows.push_back(action("records","GAME RECORDS",[this]{menu.navigate("records");}));
            auto mute=action("mute","MUTE AUDIO",[this]{muted=!muted;if(audio)SDL_ClearAudioStream(audio);saveSettings();});mute.kind=Kind::Toggle;mute.adjust=[fn=mute.activate](int){fn();};mute.value=[this]{return muted?"ON":"OFF";};p.rows.push_back(mute);
        } else if(id=="mix-settings"&&assets->mix) {
            p.title="MIX ARCADE SETTINGS";
            p.description="The arcade test menu contains Configuration, Game Data and Sound & Voice. Use P1 Up / Down and Light Punch.";
            auto enter=action("board","RESTART INTO ARCADE SETTINGS",[this]{
                if(online->info().busy())throw std::runtime_error("Leave the online lobby before opening arcade settings");
                resetGame();
                mixServiceFrames=80;
                launched=true;
                menu.close(true);
            });
            p.rows.push_back(std::move(enter));
        } else if(id=="mix-controls"&&assets->mix) {
            p.title="MIX CONTROLS";
            p.description="MIX uses Start for game actions. Use Home, Guide or Esc to open the collection pause menu.";
            p.rows.push_back(action("map","CONTROLLER SETTINGS",[this]{menu.navigate("controls");}));
        } else if(id=="video") {
            p.title="VIDEO OPTIONS";p.description="59.637405 HZ GAME / 60 HZ PRESENTATION";
            auto aspect=action("aspect","DISPLAY MODE",[this]{adjustDisplay(1);});aspect.kind=Kind::Choice;aspect.value=[this]{return !original?"16:9":videoPrefs.fill?"FILL":integerPixels?"INTEGER PIXELS":assets->mix?"4:3 FIT":"AUTHENTIC 4:3";};aspect.adjust=[this](int d){try{adjustDisplay(d);}catch(const std::exception&e){menu.notice(e.what());}};p.rows.push_back(aspect);
            auto full=action("fullscreen","FULLSCREEN",[this]{toggleFullscreen();});full.kind=Kind::Toggle;full.value=[this]{return fullscreen?"ON":"OFF";};full.adjust=[fn=full.activate](int){fn();};p.rows.push_back(full);
            auto size=action("size","WINDOW SIZE",[this]{adjustWindowSize(1);});size.kind=Kind::Choice;size.value=[this]{return std::to_string(windowWidth)+" x "+std::to_string(windowHeight);};size.enabled=[this]{return !fullscreen;};size.help="FULLSCREEN USES YOUR MONITOR'S DESKTOP RESOLUTION";size.adjust=[this](int d){try{adjustWindowSize(d);}catch(const std::exception&e){menu.notice(e.what());}};p.rows.push_back(size);
            auto sync=action("vsync","VSYNC",[this]{toggleVsync();});sync.kind=Kind::Toggle;sync.enabled=[this]{return vsyncSupported;};sync.value=[this]{return vsyncSupported?(vsync?"ON":"OFF"):"UNAVAILABLE";};sync.help="PRESENTATION REMAINS CAPPED AT 60 HZ WHEN VSYNC IS OFF";sync.adjust=[fn=sync.activate](int){fn();};p.rows.push_back(sync);
            p.rows.push_back(alpha::DisplayPrefs::link(menu));
            auto lines=action("scanlines","CRT SCANLINES",[this]{adjustScanlines(1);});lines.kind=Kind::Choice;lines.enabled=[this]{return bool(videoPrefs.flags&alpha::DisplayPrefs::crt);};lines.value=[this]{return std::to_string(scanlines)+"%";};lines.help="SELECT THE CRT FILTER TO ADJUST ITS SCANLINE DARKNESS";lines.adjust=[this](int d){try{adjustScanlines(d);}catch(const std::exception&e){menu.notice(e.what());}};p.rows.push_back(lines);
            p.rows.push_back(action("defaults","RESTORE VIDEO DEFAULTS",[this]{resetVideo();}));
            auto art=action("bezel","BEZEL ART",[this]{bezel=!bezel;saveSettings();});
            art.kind=Kind::Toggle;art.value=[this]{return bezel?"ON":"OFF";};art.adjust=[fn=art.activate](int){fn();};alpha::DisplayPrefs::guard(art,videoPrefs.allowArt(!original));p.rows.push_back(art);
        } else if(id=="records") {
            p.title="GAME RECORDS";p.description=recordsFileInvalid?"SAVED FILE IS INVALID - RESET TO REPLACE IT":records?"GAME RECORDS SAVED AUTOMATICALLY":"AUTOMATIC SAVING STARTS WHEN THE GAME IS READY";
            p.rows.push_back(action("reset","RESTORE ORIGINAL RECORDS",[this]{menu.navigate("record-reset");}));
        } else if(id=="record-reset") {
            p.title="RESET ALL GAME RECORDS?";p.description="REPLACE YOUR RECORDS WITH THE ORIGINAL GAME DEFAULTS";
            p.rows.push_back(action("cancel","CANCEL",[this]{menu.back();}));
            p.rows.push_back(action("confirm","CONFIRM RESET",[this]{resetRecords();}));
        } else if(id=="sound") {
            p.title="SOUND OPTIONS";p.description=audio?"SOUND TEST PLAYS WHILE THE GAME IS PAUSED":"NO AUDIO OUTPUT DEVICE AVAILABLE";
            auto mode=action("mode","SOUND MODE",[this]{mono=!mono;saveSettings();});mode.kind=Kind::Choice;mode.value=[this]{return mono?"MONAURAL":"STEREO";};mode.adjust=[fn=mode.activate](int){fn();};p.rows.push_back(mode);
            auto level=action("volume","MASTER VOLUME",[this]{adjustVolume(1);});level.kind=Kind::Choice;level.value=[this]{return std::to_string(volume)+"%";};level.adjust=[this](int d){try{adjustVolume(d);}catch(const std::exception&e){menu.notice(e.what());}};p.rows.push_back(level);
            auto select=action("number","SOUND TEST",[this]{soundId=(soundId+1)%soundCount();});select.kind=Kind::Choice;select.value=[this]{return soundLabel();};select.adjust=[this](int d){soundId=(soundId+soundCount()+(d<0?-1:1))%soundCount();};p.rows.push_back(select);
            auto number=action("enter","ENTER SOUND NUMBER",[]{});number.kind=Kind::Text;number.max_length=assets->hyper?4:3;number.value=[this]{char out[8];std::snprintf(out,sizeof(out),"%03X",soundId);return std::string(out);};number.commit=[this](std::string_view text){try{size_t used;auto id=std::stoul(std::string(text),&used,16);if(used!=text.size()||id>=soundCount())return std::string(assets->hyper?"NUMBER MUST BE 000 - 11FF":assets->gemfighter?"NUMBER MUST BE 000 - 7EC":assets->alpha1?"NUMBER MUST BE 000 - 2FF":assets->alpha2Audio()?"NUMBER MUST BE 000 - 3FF":"NUMBER MUST BE 000 - ABF");soundId=id;return std::string();}catch(...){return std::string("ENTER A SOUND NUMBER IN HEX");}};p.rows.push_back(number);
            p.rows.push_back(action("play","PLAY SOUND",[this]{playPreview();}));p.rows.push_back(action("stop","STOP SOUND",[this]{stopPreview();}));
            p.rows.push_back(menuMusicRow());
        } else if(id=="rules") {
            if(assets->alpha2){
                p.title="STREET FIGHTER ALPHA 2 GAME OPTIONS";p.description="CHANGES APPLY WHEN STARTING A GAME";
                static const char*labels[]={"DIFFICULTY","DAMAGE LEVEL","TIMER SPEED","GAME SPEED","MAX ROUNDS","AUTO SELECT","VERSUS PLAYER 1","VERSUS PLAYER 2"};
                for(unsigned i=0;i<8;++i){auto r=action(std::to_string(i),labels[i],[this,i]{adjustAlpha2Option(i,1);});r.kind=Kind::Choice;
                    r.adjust=[this,i](int d){try{adjustAlpha2Option(i,d);}catch(const std::exception&e){menu.notice(e.what());}};
                    r.value=[this,i]{if(i>=6)return std::string(game.alpha2Options().versus[i-6]?"COM":"HUMAN");auto n=game.alpha2Options().values[i];
                        if(i==2&&n==4)return std::string("INFINITY");if(i==3){static const char*v[]={"NORMAL","TURBO 1","TURBO 2","FREE 1","FREE 2"};return std::string(v[n]);}
                        if(i==4)return std::to_string(1+2*n);if(i==5)return std::string(n?"ON":"OFF");return std::to_string(n+1);};p.rows.push_back(r);}
                p.rows.push_back(action("defaults","RESTORE GAME DEFAULTS",[this]{storeAlpha2Options({});}));return p;
            }
            if(assets->gold){
                p.title="ALPHA 2 GOLD GAME OPTIONS";p.description="CHANGES APPLY WHEN STARTING A GAME";
                static const char *labels[]={"DIFFICULTY","DAMAGE LEVEL","TIMER SPEED","GAME SPEED","MAX ROUNDS","AUTO SELECT","VERSUS PLAYER 1","VERSUS PLAYER 2"};
                for(unsigned i=0;i<8;++i){auto row=action(std::to_string(i),labels[i],[this,i]{adjustGoldOption(i,1);});row.kind=Kind::Choice;
                    row.adjust=[this,i](int d){try{adjustGoldOption(i,d);}catch(const std::exception &e){menu.notice(e.what());}};
                    row.value=[this,i]{if(i>=6)return std::string(game.goldOptions().versus[i-6]?"COM":"HUMAN");unsigned n=game.goldOptions().values[i];if(i==2&&n==4)return std::string("INFINITY");
                        if(i==3){static const char *v[]={"NORMAL","TURBO 1","TURBO 2","FREE 1","FREE 2"};return std::string(v[n]);}
                        if(i==4)return std::to_string(1+2*n);if(i==5)return std::string(n?"ON":"OFF");return std::to_string(n+1);};p.rows.push_back(row);}
                p.rows.push_back(action("defaults","RESTORE GAME DEFAULTS",[this]{storeGoldOptions({});}));return p;
            }
            p.title=std::string(assets->title())+" GAME OPTIONS";p.description="SAVED RULES APPLY AT THE NEXT GAME MODE MENU";
            static const char *labels[]={"DIFFICULTY","DAMAGE LEVEL","TIMER SPEED","GAME SPEED","MAX ROUNDS - 1P","MAX ROUNDS - VERSUS","JOIN IN","VERSUS PLAYER 1","VERSUS PLAYER 2"};
            for(unsigned i=0;i<9;++i){if(assets->hyper&&(i==5||i==6))continue;auto row=action(std::to_string(i),assets->hyper&&i==4?"MAX ROUNDS":labels[i],[this,i]{adjustGameOption(i,1);});row.kind=Kind::Choice;
                row.adjust=[this,i](int d){try{adjustGameOption(i,d);}catch(const std::exception &e){menu.notice(e.what());}};
                row.value=[this,i]{unsigned n=game.options().values[i];if(i==2&&n==4)return std::string("INFINITY");if(i==3){static const char *v[]={"NORMAL","TURBO 1","TURBO 2","FREE 1","FREE 2"};return std::string(v[n]);}if(i==4||i==5)return std::to_string(1+2*n);if(i==6)return std::string(n?"ON":"OFF");if(i==7||i==8)return std::string(n?"COM":"HUMAN");return std::to_string(n+1);};p.rows.push_back(row);}
            p.rows.push_back(action("defaults","RESTORE GAME DEFAULTS",[this]{storeGameOptions({});}));
        } else if(id=="extras") {
            if(assets->alpha2){
                p.title="STREET FIGHTER ALPHA 2 EXTRA OPTIONS";p.description="CHANGES APPLY WHEN STARTING A GAME";
                struct Extra{const char*label,*first,*second;};
                // Original e543 descriptors2FF010/2FF170 and choices2FFE80/300160.
                static const Extra choices[]={
                    {"VITALITY - P1","NORMAL","RECOVER"},{"VITALITY - P2","NORMAL","RECOVER"},
                    {"SP GAUGE - P1","NORMAL","RECOVER"},{"SP GAUGE - P2","NORMAL","RECOVER"},
                    {"GUARD DAMAGE","ON","OFF"},{"GROUND GUARD","ON","OFF"},{"MID-AIR GUARD","ON","OFF"},{"THROW","ON","OFF"},
                    {"THROW ESCAPE","ON","OFF"},{"DEFENSIVE ROLL","ON","OFF"},{"CUSTOM COMBO","ALPHA 2","ALPHA 2 GOLD"},
                    {"SUPER LEVEL","ALPHA 2","ALPHA 3"},{"COMMAND TIMER","ARCADE","LONG"},{"FRIENDSHIP","NORMAL","INFINITY"},{"ALPHA COUNTER","ON","OFF"}};
                for(unsigned i=0;i<std::size(choices);++i){auto toggle=[this,i]{auto next=game.alpha2Options();next.extra[i<8?0:1]^=1u<<(i<8?i:i-8);storeAlpha2Options(next);};
                    auto r=action(std::to_string(i),choices[i].label,toggle);r.kind=Kind::Choice;r.adjust=[toggle](int){toggle();};
                    r.value=[this,i]{return std::string((game.alpha2Options().extra[i<8?0:1]>>(i<8?i:i-8))&1?choices[i].second:choices[i].first);};p.rows.push_back(r);}return p;
            }
            if(assets->gold){
                p.title="ALPHA 2 GOLD EXTRA OPTIONS";p.description="CHANGES APPLY WHEN STARTING A GAME";
                struct Extra{const char *label,*first,*second;};
                // Original e526 lists 30A940/30AA80; choices 30B830/30BB30.
                static const Extra choices[]={
                    {"VITALITY - P1","NORMAL","RECOVER"},{"VITALITY - P2","NORMAL","RECOVER"},
                    {"SP GAUGE - P1","NORMAL","RECOVER"},{"SP GAUGE - P2","NORMAL","RECOVER"},
                    {"GUARD DAMAGE","ON","OFF"},{"GROUND GUARD","ON","OFF"},
                    {"MID-AIR GUARD","ON","OFF"},{"THROW","ON","OFF"},
                    {"THROW ESCAPE","ON","OFF"},{"DEFENSIVE ROLL","ON","OFF"},
                    {"SUPER LEVEL","ALPHA 2","ALPHA 3"},{"COMMAND TIMER","ARCADE","LONG"},
                    {"FRIENDSHIP","NORMAL","INFINITY"},{"ALPHA COUNTER","ON","OFF"}};
                for(unsigned i=0;i<std::size(choices);++i){auto toggle=[this,i]{auto next=game.goldOptions();next.extra[i<8?0:1]^=1u<<(i<8?i:i-8);storeGoldOptions(next);};
                    auto row=action(std::to_string(i),choices[i].label,toggle);row.kind=Kind::Choice;
                    row.adjust=[toggle](int){toggle();};row.value=[this,i]{return std::string((game.goldOptions().extra[i<8?0:1]>>(i<8?i:i-8))&1?choices[i].second:choices[i].first);};p.rows.push_back(row);}
                return p;
            }
            p.title=std::string(assets->title())+" EXTRA OPTIONS";p.description="SAVED RULES APPLY AT THE NEXT GAME MODE MENU";
            struct Extra{const char *label,*first,*second;unsigned group,bit;};
            static const Extra extra[]={
                {"VITALITY - P1","NORMAL","RECOVER",9,0},{"VITALITY - P2","NORMAL","RECOVER",9,1},
                {"SP GAUGE - P1","NORMAL","RECOVER",9,2},{"SP GAUGE - P2","NORMAL","RECOVER",9,3},
                {"SP GAUGE START","LEVEL 3","LEVEL 0",9,4},{"GUARD GAUGE","ON","OFF",9,5},
                {"GUARD DAMAGE","ON","OFF",10,0},{"COUNTER DAMAGE","ON","OFF",10,1},
                {"GROUND GUARD","ON","OFF",10,2},{"MID-AIR GUARD","ON","OFF",10,3},
                {"THROW","ON","OFF",10,4},{"THROW ESCAPE","ON","OFF",10,5},
                {"BREAK FALL","ON","OFF",11,0},{"DEFENSIVE ROLL","ON","OFF",11,1},
                {"COMMAND TIMER","ARCADE","LONG",11,2},{"FRIENDSHIP","NORMAL","INFINITY",11,3},
                {"ALPHA COUNTER","ON","OFF",11,4}};
            for(unsigned i=0;i<std::size(extra);++i){auto spec=extra[i];auto row=action(std::to_string(i),spec.label,[this,spec]{auto next=game.options();next.values[spec.group]^=1u<<spec.bit;storeGameOptions(next);});row.kind=Kind::Toggle;row.adjust=[fn=row.activate](int){fn();};row.value=[this,spec]{return std::string(game.options().values[spec.group]&(1u<<spec.bit)?spec.second:spec.first);};p.rows.push_back(row);}
        } else if(id=="controls") {
            p.title="CONTROLS";
            if(assets->gold)p.description="CHARACTER SELECT: START CYCLES FORMS; SELECT / BACK CHOOSES RANDOM";
            for(unsigned player=0;player<2;++player)for(bool keyboard:{false,true})p.rows.push_back(action("map"+std::to_string(player)+std::to_string(keyboard),"PLAYER "+std::to_string(player+1)+(keyboard?" KEYBOARD":" GAMEPAD"),[this,player,keyboard]{remapPlayer=player;remapKeyboard=keyboard;menu.navigate("remap");}));
            for(unsigned player=0;player<2;++player){auto row=action("vibration"+std::to_string(player),"PLAYER "+std::to_string(player+1)+" VIBRATION",[this,player]{vibration[player]=!vibration[player];feedback.stop();saveSettings();});row.kind=Kind::Toggle;row.value=[this,player]{return vibration[player]?"ON":"OFF";};row.adjust=[fn=row.activate](int){fn();};p.rows.push_back(row);}
        } else if(id=="remap") {
            p.title="PLAYER "+std::to_string(remapPlayer+1)+(remapKeyboard?" KEYBOARD":" GAMEPAD");p.description=input.device_name(remapPlayer);
            if(!remapKeyboard){auto device=action("device","CONTROLLER",[this]{auto devices=input.devices();if(devices.empty())return;auto current=input.device(remapPlayer);auto id=current?SDL_GetGamepadID(current):0;size_t selected=0;for(size_t i=0;i<devices.size();++i)if(devices[i].id==id)selected=(i+1)%devices.size();input.select_device(remapPlayer,devices[selected].id);});device.value=[this]{return input.device_name(remapPlayer);};p.rows.push_back(device);}
            for(unsigned i=0;i<input.count();++i){
                if(assets->gemfighter&&i>=7&&i<10)continue;
                const char *gemNames[]={"PUNCH","KICK","SPECIAL"};
                auto name=assets->gemfighter&&i>=4&&i<7?std::string(gemNames[i-4]):input.action(i).name;
                auto r=action(std::to_string(i),name,[this,i]{input.capture(remapKeyboard?Capture::Keyboard:Capture::Gamepad,remapPlayer,i);menu.notice("RELEASE, THEN PRESS AN INPUT; ESC CANCELS");});r.value=[this,i]{return remapKeyboard?std::string(SDL_GetScancodeName(input.key(remapPlayer,i))):input.label(input.binding(remapPlayer,i));};p.rows.push_back(r);
            }
        }
        return p;
    }
    bool advance(rhk::net::Pads pads,bool queueAudio=true) {
        if(originalMenu)return advanceOriginalOptions(pads,queueAudio);
        alpha::crash::step("native frame",game.machine().frame,game.machine().cpu.pc,uint32_t(pads.p1),uint32_t(pads.p2));
        if(blockActionButtons){if(!((pads.p1|pads.p2)&0x3FF0))blockActionButtons=false;else {pads.p1&=~0x3FF0ull;pads.p2&=~0x3FF0ull;}}
        auto pressed1=pads.p1&~lastTickPads.p1,pressed2=pads.p2&~lastTickPads.p2;auto pressed=pressed1|pressed2;lastTickPads=pads;
        const auto feedbackState=alpha::ReadFeedbackState(game.machine(),assets->alpha2Family(),assets->alpha1,assets->gemfighter);
        if(!assets->mix&&feedbackState.fighting&&((pressed1&0x400)||((pressed2&0x400)&&feedbackState.human[1]))){
            feedback.stop();menu.open(true,"pause");restartClock();return false;
        }
        if(assets->modeCursor()&&game.machine().Read16(0xFF8000)==4&&(pressed&0x7F0)){
            auto cursor=game.machine().Read8(assets->modeCursor());
            if(cursor==6){
                requestExit();restartClock();return false;
            }
        }
        // Preserve both paused views, and apply the selected arena rules at
        // the next simulation tick. Wide play uses the native 512-column
        // limits; authentic/integer modes use the original 384-column rules.
        // MAX has its own component; handheld cards never enter this path.
        game.wideGameplay(!assets->mix&&!original);
        game.machine().video.wide.side=0;
        auto gamePads=pads;
        // The original selector builds confirmation/cancel from fixed raw
        // edges. Fighter assignments belong to the game/actor input path.
        const bool titleControls=assets->hasNativeOptions()&&game.machine().Read16(0xff8000)==4;
        if(assets->hasNativeOptions()&&originalControls&&!titleControls){
            gamePads.p1=originalControls->map(originalSaveImage,0,pads.p1);
            gamePads.p2=originalControls->map(originalSaveImage,1,pads.p2);
        }
        if(assets->mix){
            game.machine().testSwitch=mixServiceFrames>0;
            if(mixPractice.active())gamePads=alpha::mix_training::prepare(game.machine(),gamePads,mixPractice.dummy);
        }
        auto out=wideScene.step(game,gamePads);restoredFrame.clear();restoredWideFrame.clear();sceneReady=true;sceneFrame=game.machine().frame;
        if(mixServiceFrames)--mixServiceFrames;
        if(mixPractice.active()&&mixPractice.round.empty()&&alpha::mix_training::fighting(game.machine())){
            mixPractice.round=game.save();
            mixPractice.roundFrame=alpha::ReadMixFrame(game);
        }
        if(assets->mix&&game.machine().eeprom.changed){
            auto &eeprom=game.machine().eeprom;
            std::vector<uint8_t> bytes;
            bytes.reserve(sizeof(eeprom.words));
            for(auto word:eeprom.words){
                bytes.push_back(static_cast<uint8_t>(word>>8));
                bytes.push_back(static_cast<uint8_t>(word));
            }
            if(!mixPractice.active())saveBinary(gameFile("-board.dat"),bytes);
            eeprom.changed=false;
        }
        if(game.takeOriginalOptionRequest())beginOriginalOptions();
        try{updateRecords();}catch(const std::exception &e){feedback.stop();menu.open(true,"pause");menu.notice(e.what());restartClock();return false;}
        auto nativeVibration=vibration;
        if(assets->hasNativeOptions()&&!originalSaveImage.empty())for(unsigned player=0;player<2;++player)
            nativeVibration[player]=nativeVibration[player]&&originalSaveImage[originalControls->vibrationOffset()+player]!=0;
        feedback.observe(alpha::ReadFeedbackState(game.machine(),assets->alpha2Family(),assets->alpha1,assets->gemfighter),{input.device(0),input.device(1)},nativeVibration,SDL_GetTicksNS());
        if(queueAudio)submitAudio(std::move(out.audio));
        if(queueAudio&&originalMenuAudio)originalMenuAudio->tick(muted?0:volume,originalEffectsGain);
        return true;
    }
    void recoverGameError(const std::exception &e){
        alpha::crash::report(e.what());feedback.stop();stopPreview();if(audio)SDL_ClearAudioStream(audio);
        gameFaulted=true;launched=false;menu.open(true,"root");
        for(unsigned n=0;n<alpha::collectionCards.size();++n)if(std::string_view(alpha::collectionCards[n].id)==assets->key())menu.select(n);
        menu.notice(std::string("GAME STOPPED: ")+e.what()+" - REPORT SAVED IN LOGS");restartClock();
    }
    void render() {
        int w,h;SDL_GetRenderOutputSize(renderer,&w,&h);SDL_SetRenderDrawColor(renderer,8,10,16,255);SDL_RenderClear(renderer);
        const auto sceneMode=originalIntro()?alpha::DisplayMode::Authentic:displayMode();
        std::optional<alpha::native_options::OriginalDisplayProjection> display;
        if(assets->hasNativeOptions()&&originalDisplayVideo&&(launched||networkGame())){
            display=nativeDisplay();display->integerPixels=sceneMode==alpha::DisplayMode::IntegerPixels;
        }
        const auto* calibration=display?&*display:nullptr;
        if(calibration)originalDisplayVideo->begin(w,h);
        if(launched||networkGame()){
            int nativeWidth=sceneMode==alpha::DisplayMode::Wide?alpha::wideWidth:alpha::sourceWidth,nativeHeight=224;pixels=displayedFrame();
            if(assets->mix){
                nativeWidth=cps2recomp::Video::kTurboWidth;
                nativeHeight=cps2recomp::Video::kTurboHeight;
            }
            const unsigned activeFilters=videoPrefs.flags|(!videoPrefs.configured&&calibration&&calibration->linear?alpha::DisplayPrefs::linear:0u);
            const auto textureFilter=(activeFilters&alpha::DisplayPrefs::normal)?alpha::VideoFilter::Normal2x:alpha::VideoFilter::Nearest;
            unsigned multiplier=alpha::FilterPixels(pixels,nativeWidth,nativeHeight,textureFilter,filteredPixels);
            int uploadWidth=nativeWidth*multiplier,uploadHeight=nativeHeight*multiplier;
            if(!texture||textureWidth!=uploadWidth||textureHeight!=uploadHeight){SDL_DestroyTexture(texture);texture=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ABGR8888,SDL_TEXTUREACCESS_STREAMING,uploadWidth,uploadHeight);if(!texture)throw std::runtime_error(SDL_GetError());textureWidth=uploadWidth;textureHeight=uploadHeight;SDL_SetTextureBlendMode(texture,SDL_BLENDMODE_NONE);}

            SDL_UpdateTexture(texture,nullptr,multiplier==1?pixels.data():filteredPixels.data(),uploadWidth*4);
            auto viewport=alpha::VideoViewport(w,h,nativeWidth,nativeHeight,sceneMode);
            if(calibration)viewport=calibration->scene(viewport);
            viewport=videoPrefs.view(viewport,w,h,!original);
            if(bezel&&!menu.active()&&videoPrefs.allowArt(!original))bezelArt.draw(renderer,w,h,viewport);
            if(assets->mix&&!videoPrefs.fill&&sceneMode==alpha::DisplayMode::Authentic){
                const double imageHeight=viewport.width*nativeHeight/nativeWidth;
                viewport.y+=(viewport.height-imageHeight)/2;
                viewport.height=imageHeight;
            }
            SDL_FRect dest{float(viewport.x),float(viewport.y),float(viewport.width),float(viewport.height)};filterView.draw(renderer,texture,uploadWidth,uploadHeight,dest,activeFilters);
            if (!networkGame() && assets->hyperMax) {
                hyperMaxTitleBadge.draw(renderer, assets->tables.parent_path(), dest, nativeWidth,
                                       game.machine().Read16(0xFF8000), game.machine().Read16(0xFF8008));
            }
            if(networkGame())overlay.spectators(online->info().spectators,dest);
            if(activeFilters&alpha::DisplayPrefs::crt){
                if(!crtTexture||maskHeight!=unsigned(nativeHeight)||maskStrength!=scanlines){
                    SDL_DestroyTexture(crtTexture);auto mask=alpha::CRTMask(nativeHeight,scanlines);
                    crtTexture=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ABGR8888,SDL_TEXTUREACCESS_STATIC,1,nativeHeight*4);
                    if(!crtTexture||!SDL_UpdateTexture(crtTexture,nullptr,mask.data(),4))throw std::runtime_error(SDL_GetError());
                    SDL_SetTextureBlendMode(crtTexture,SDL_BLENDMODE_BLEND);SDL_SetTextureScaleMode(crtTexture,SDL_SCALEMODE_NEAREST);maskHeight=nativeHeight;maskStrength=scanlines;
                }
                SDL_RenderTexture(renderer,crtTexture,nullptr,&dest);
            }
        }
        if(originalMenu&&originalMenuVideo)originalMenuVideo->draw(*originalMenu,w,h,!original,calibration);
        if(calibration)originalDisplayVideo->present(*calibration);
        if(menu.active()&&menu.page()=="root")carousel.draw(overlay,menu.selection(),menu.notice(),maxReady(),handheldReady("gba-alpha3"),handheldReady("gbc-alpha"),handheldReady("snes-alpha2"),saturnReady(),saturnEnglish,hyperMaxReady());
        else if(menu.active()&&menu.page()=="upper-versions")carousel.drawUpperVersions(overlay,menu.selection(),menu.notice(),naomiReady(),dreamcastReady());
        else if(menu.active()&&menu.page()=="saturn-disc")carousel.drawSaturnDisc(overlay,menu.selection(),menu.notice(),saturnEnglish);
        else overlay.draw(menu);
    }
    bool carouselEvent(const SDL_Event &event){
        if(menu.is_open()&&menu.page()=="saturn-disc"&&(event.type==SDL_EVENT_MOUSE_MOTION||event.type==SDL_EVENT_MOUSE_BUTTON_DOWN)){
            int w=0,h=0;SDL_GetWindowSize(window,&w,&h);
            float x=event.type==SDL_EVENT_MOUSE_MOTION?event.motion.x:event.button.x,y=event.type==SDL_EVENT_MOUSE_MOTION?event.motion.y:event.button.y;
            int hit=carousel.saturnDiscHit(x,y,float(w),float(h));
            if(hit>=0){menu.select(hit);menu.clear_notice();if(event.type==SDL_EVENT_MOUSE_BUTTON_DOWN&&event.button.button==SDL_BUTTON_LEFT)menu.key(Key::Accept);}
            return true;
        }
        if(menu.is_open()&&menu.page()=="upper-versions"&&(event.type==SDL_EVENT_MOUSE_MOTION||event.type==SDL_EVENT_MOUSE_BUTTON_DOWN)){
            int w=0,h=0;SDL_GetWindowSize(window,&w,&h);
            float x=event.type==SDL_EVENT_MOUSE_MOTION?event.motion.x:event.button.x,y=event.type==SDL_EVENT_MOUSE_MOTION?event.motion.y:event.button.y;
            int hit=carousel.upperVersionHit(x,y,float(w),float(h));
            if(hit>=0){menu.select(hit);menu.clear_notice();if(event.type==SDL_EVENT_MOUSE_BUTTON_DOWN&&event.button.button==SDL_BUTTON_LEFT)menu.key(Key::Accept);}
            return true;
        }
        if(!menu.is_open()||menu.page()!="root"){
            carousel.cancelMixTaps();
            return false;
        }
        if(menu.selection()!=int(alpha::alpha3CardIndex))carousel.cancelMixTaps();
        else if(carousel.mixAvailable()){
            if(event.type==SDL_EVENT_GAMEPAD_BUTTON_DOWN&&event.gbutton.button==SDL_GAMEPAD_BUTTON_START){
                carousel.mixStart(event.gbutton.which,event.gbutton.timestamp);
                return true;
            }
            if(event.type==SDL_EVENT_KEY_DOWN){
                const auto key=event.key.scancode;
                const auto mappedStart=input.key(0,10);
                const bool keyboardStart=key==SDL_SCANCODE_TAB ||
                    (key==SDL_SCANCODE_RETURN&&(event.key.mod&SDL_KMOD_SHIFT)) ||
                    (key==mappedStart&&key!=SDL_SCANCODE_RETURN&&key!=SDL_SCANCODE_KP_ENTER);
                if(keyboardStart){
                    if(!event.key.repeat)carousel.mixStart(0,event.key.timestamp);
                    return true;
                }
            }
        }
        bool up=false,down=false,back=false;
        if(event.type==SDL_EVENT_KEY_DOWN){up=event.key.scancode==SDL_SCANCODE_UP;down=event.key.scancode==SDL_SCANCODE_DOWN;back=event.key.scancode==SDL_SCANCODE_ESCAPE;}
        if(event.type==SDL_EVENT_GAMEPAD_BUTTON_DOWN){up=event.gbutton.button==SDL_GAMEPAD_BUTTON_DPAD_UP;down=event.gbutton.button==SDL_GAMEPAD_BUTTON_DPAD_DOWN;back=event.gbutton.button==SDL_GAMEPAD_BUTTON_EAST;}
        if(event.type==SDL_EVENT_KEY_DOWN||event.type==SDL_EVENT_GAMEPAD_BUTTON_DOWN||
           event.type==SDL_EVENT_MOUSE_WHEEL||event.type==SDL_EVENT_MOUSE_BUTTON_DOWN)
            carousel.cancelMixTaps();
        if(back){menu.navigate("options");return true;}
        if(up||down){bool card=menu.selection()<int(alpha::collectionCards.size());if(card)carousel.update(0.,menu.selection());menu.select(card?int(alpha::collectionCards.size()+(up?1:0)):int(carousel.selectedCard()));return true;}
        if(event.type==SDL_EVENT_MOUSE_WHEEL){int count=alpha::collectionCards.size();menu.select((int(carousel.selectedCard())+count+(event.wheel.y>0?-1:1))%count);menu.clear_notice();return true;}
        if(event.type==SDL_EVENT_MOUSE_BUTTON_DOWN||event.type==SDL_EVENT_MOUSE_MOTION){
            int w=0,h=0;SDL_GetWindowSize(window,&w,&h);
            float x=event.type==SDL_EVENT_MOUSE_MOTION?event.motion.x:event.button.x,y=event.type==SDL_EVENT_MOUSE_MOTION?event.motion.y:event.button.y;
            int hit=carousel.hit(x,y,float(w),float(h));
            if(event.type==SDL_EVENT_MOUSE_MOTION){
                if(carousel.overMixSlot(x,y,float(w),float(h))&&menu.selection()!=int(alpha::alpha3CardIndex)){
                    menu.select(alpha::alpha3CardIndex);
                    menu.clear_notice();
                }else if(hit>=0&&hit!=int(alpha::alpha3CardIndex))carousel.cancelMixTaps();
            }
            if(event.type==SDL_EVENT_MOUSE_BUTTON_DOWN&&event.button.button==SDL_BUTTON_LEFT&&hit>=0){bool activate=hit==int(carousel.selectedCard())||hit>=int(alpha::collectionCards.size());menu.select(hit);menu.clear_notice();if(activate)menu.key(Key::Accept);}
            return true;
        }
        return false;
    }
public:
    void checkHandheldLaunch(std::string_view key){
        const auto *profile=alpha::handheldProfile(key);
        if(!profile||!handheldReady(key))throw std::runtime_error("Requested handheld runtime is not installed");
        unsigned selected=0;for(unsigned i=0;i<alpha::collectionCards.size();++i)if(alpha::collectionCards[i].id==key)selected=i;
        const auto before=game.save();handheldLaunchArguments={"--max-frames","120"};
        menu.open(true,"root");menu.select(selected);menu.key(Key::Accept);
        if(!handheldLauncher.active()||!(SDL_GetWindowFlags(window)&SDL_WINDOW_HIDDEN))throw std::runtime_error("Handheld card did not hand off to its runtime");
        std::optional<int> status;const auto deadline=SDL_GetTicks()+120000;
        while(!status){
            if(SDL_GetTicks()>deadline){handheldLauncher.stop();throw std::runtime_error("Handheld launch check timed out");}
            SDL_PumpEvents();status=pollHandheld();SDL_Delay(10);
        }
        handheldLaunchArguments.clear();
        if(*status||game.save()!=before||menu.page()!="root"||menu.selection()!=int(selected)||(SDL_GetWindowFlags(window)&SDL_WINDOW_HIDDEN))throw std::runtime_error("Handheld return changed the collection state or lost its card");
        const auto user=preferences/"handheld"/profile->key;
        if(!std::filesystem::is_regular_file(user/"states/game.state.auto")||!std::filesystem::is_regular_file(user/"saves/game.srm"))throw std::runtime_error("Handheld did not persist its automatic state and save memory");
        std::cout<<"Portable handheld card: "<<key<<" launched actual RetroArch for 120 frames; automatic state and save memory written; child exited cleanly; collection snapshot unchanged and selected card restored.\n";
    }
    void checkMaxLaunch(const std::filesystem::path &script,const std::filesystem::path &capture){
        if(script.empty()||!std::filesystem::is_regular_file(script))throw std::runtime_error("MAX launch check requires its input script");
        if(!maxReady())throw std::runtime_error("MAX native component is not installed beside the collection frontend");
        auto text=[](const std::filesystem::path &p){auto s=std::filesystem::absolute(p).u8string();return std::string(reinterpret_cast<const char *>(s.data()),s.size());};
        const auto before=game.save();
        maxLaunchArguments={"--frames","4200","--script",text(script),"--capture",text(capture)};
        menu.open(true,"root");int selected=0;for(unsigned i=0;i<alpha::collectionCards.size();++i)if(std::string_view(alpha::collectionCards[i].id)=="max")selected=i;
        menu.select(selected);menu.key(Key::Accept);
        if(!maxLauncher.active()||!(SDL_GetWindowFlags(window)&SDL_WINDOW_HIDDEN))throw std::runtime_error("MAX carousel action did not launch and hand off its window");
        auto deadline=SDL_GetTicks()+300000;std::optional<int> status;
        while(maxLauncher.active()){
            if(SDL_GetTicks()>deadline){maxLauncher.stop();throw std::runtime_error("MAX carousel launch timed out");}
            status=pollMax();SDL_Delay(10);
        }
        maxLaunchArguments.clear();
        if(!status||*status!=0)throw std::runtime_error("MAX native game component failed");
        if(game.save()!=before||menu.page()!="root"||menu.selection()!=selected||(SDL_GetWindowFlags(window)&SDL_WINDOW_HIDDEN))throw std::runtime_error("MAX return changed collection state or lost the menu");
        SDL_Surface *picture=SDL_LoadBMP(text(capture).c_str());if(!picture)throw std::runtime_error("MAX gameplay capture is missing");
        const bool valid=picture->w==1920&&picture->h==1080;SDL_DestroySurface(picture);if(!valid)throw std::runtime_error("MAX native output dimensions differ");
        std::cout<<"MAX carousel integration: actual card action launched original native MAX to gameplay at 1920x1080; child exited cleanly; collection state preserved and MAX card restored.\n";
    }
    void checkHyperMaxLaunch(){
        const auto key=[](const auto &card){return std::string_view(card.id)=="hyper-max";};
        const auto selected=int(std::find_if(alpha::collectionCards.begin(),alpha::collectionCards.end(),key)-alpha::collectionCards.begin());
        if(selected==alpha::collectionCards.size())throw std::runtime_error("HYPER MAX card is missing");
        const auto before=game.save();
        menu.open(true,"root");menu.select(selected);
        const bool installed=hyperMaxReady();
        menu.key(Key::Accept);
        if(!installed){
            if(maxLauncher.active()||!menu.is_open()||menu.notice().empty()||game.save()!=before)
                throw std::runtime_error("Missing HYPER MAX player changed the current game");
            throw std::runtime_error("HYPER MAX launch check failed. " + menu.notice());
        }
        if (!assets->hyperMax || std::string_view(assets->key()) != "hyper-max" ||
            maxLauncher.active() || (SDL_GetWindowFlags(window) & SDL_WINDOW_HIDDEN))
            throw std::runtime_error("HYPER MAX card did not open its distinct native title");
        const auto own = alpha::hyperMaxSaveDirectory(preferences);
        for (const auto &path : {gameFile(".state"), presentationSavePath(), controllerSavePath(), originalSavePath()})
            if (path.parent_path() != own) throw std::runtime_error("HYPER MAX save path is outside its title folder");
        std::cout << "HYPER MAX native card and isolated save paths passed\n";
    }
    void checkCarouselControls(){
        const auto before=game.save();const bool oldLaunched=launched,oldRunning=running;
        const int count=int(alpha::collectionCards.size());int ready=alpha::alpha3CardIndex;unsigned checked=0,playable=0,nativePlayable=0;
        for(int n=0;n<count;++n){if(cardReady(alpha::collectionCards[n])){++playable;if(nativeCollectionCard(alpha::collectionCards[n].id))++nativePlayable;}if(std::string_view(alpha::collectionCards[n].id)==assets->key())ready=n;}
        const auto originalAssets=assets;
        auto need=[](bool value,const char *why){if(!value)throw std::runtime_error(why);};
        menu.open(true);menu.select(0);carousel.update(1.,0);
        for(int n=1;n<=count;++n){menu.key(Key::Right);need(menu.selection()==n%count,"Carousel right navigation failed");++checked;}
        for(int n=1;n<=count;++n){menu.key(Key::Left);need(menu.selection()==(count-n)%count,"Carousel left navigation failed");++checked;}
        for(int n=0;n<count;++n)if(!cardReady(alpha::collectionCards[n])){menu.select(n);menu.key(Key::Accept);need(menu.is_open()&&menu.page()=="root"&&launched==oldLaunched&&!menu.notice().empty()&&game.save()==before,"Unfinished game launched or changed active state");++checked;}
        menu.select(ready);carousel.update(1.,ready);SDL_Event e{};e.type=SDL_EVENT_KEY_DOWN;e.key.scancode=SDL_SCANCODE_DOWN;
        need(carouselEvent(e)&&menu.selection()==count,"Keyboard options focus failed");++checked;
        menu.key(Key::Accept);need(menu.page()=="options","Carousel options launch failed");menu.key(Key::Back);need(menu.page()=="root","Options return lost carousel");++checked;
        e.key.scancode=SDL_SCANCODE_UP;carouselEvent(e);need(menu.selection()==ready,"Keyboard return to cover failed");++checked;
        e={};e.type=SDL_EVENT_GAMEPAD_BUTTON_DOWN;e.gbutton.button=SDL_GAMEPAD_BUTTON_DPAD_RIGHT;overlay.event(e,menu);need(menu.selection()==ready+1,"Controller right navigation failed");++checked;
        e.gbutton.button=SDL_GAMEPAD_BUTTON_DPAD_UP;carouselEvent(e);need(menu.selection()==count+1,"Controller quit focus failed");++checked;
        e.gbutton.button=SDL_GAMEPAD_BUTTON_DPAD_DOWN;carouselEvent(e);need(menu.selection()==ready+1,"Controller cover focus failed");++checked;
        menu.select(ready);carousel.update(1.,ready);
        int w=0,h=0;SDL_GetWindowSize(window,&w,&h);float f=std::min(w/1920.f,h/1080.f);
        e={};e.type=SDL_EVENT_MOUSE_BUTTON_DOWN;e.button.button=SDL_BUTTON_LEFT;e.button.x=w/2.f-185*f;e.button.y=h/2.f+180*f;carouselEvent(e);
        need(menu.selection()==ready-1&&menu.is_open(),"Mouse side-cover selection failed");++checked;
        e.button.x=w/2.f+alpha::carouselFooter[1].center*f;e.button.y=h/2.f+455*f;carouselEvent(e);need(menu.page()=="options","Mouse options button failed");menu.key(Key::Back);++checked;
        menu.select(ready);carousel.update(1.,ready);
        e.button.x=w/2.f+alpha::carouselFooter[2].center*f;carouselEvent(e);need(menu.page()=="controls"&&game.save()==before,"Controller Settings button failed");menu.key(Key::Back);++checked;
        menu.select(alpha::menuTraining);menu.key(Key::Accept);need(menu.page()=="root"&&!menu.notice().empty()&&game.save()==before,"Unavailable training mode changed the game");++checked;
        menu.select(alpha::menuSettings);
        for(unsigned expected:{alpha::menuControllers,alpha::menuStartup,alpha::menuStart,alpha::menuQuit,alpha::menuTraining,alpha::menuSettings}){
            menu.key(Key::Right);need(unsigned(menu.selection())==expected,"Footer navigation order failed");++checked;
        }
        e.button.x=w/2.f+alpha::carouselFooter[3].center*f;carouselEvent(e);need(menu.page()=="startup"&&game.save()==before,"Startup settings failed");++checked;
        menu.key(Key::Back);menu.select(ready);carousel.update(1.,ready);
        e.button.x=w/2.f+alpha::carouselFooter[4].center*f;carouselEvent(e);need(launched&&!menu.is_open()&&game.save()==before,"Start Game button did not launch the selected game");++checked;
        menu.open(true);menu.select(ready);carousel.update(1.,ready);e={};e.type=SDL_EVENT_GAMEPAD_BUTTON_DOWN;e.gbutton.button=SDL_GAMEPAD_BUTTON_SOUTH;overlay.event(e,menu);
        if(menu.page()=="upper-versions")menu.key(Key::Accept);
        need(launched&&!menu.is_open()&&game.save()==before,"Ready game controller launch failed");++checked;
        for(int n=0;n<count;++n)if(cardReady(alpha::collectionCards[n])&&nativeCollectionCard(alpha::collectionCards[n].id)&&n!=ready){
            menu.open(true);menu.select(n);menu.key(Key::Accept);
            if(menu.page()=="upper-versions")menu.key(Key::Accept);
            need(!menu.is_open()&&std::string_view(assets->key())==alpha::collectionCards[n].id,"Native game switch launched wrong program");++checked;
            game.step({});
            menu.open(true);menu.select(ready);menu.key(Key::Accept);
            if(menu.page()=="upper-versions")menu.key(Key::Accept);
            need(!menu.is_open()&&assets->identity==originalAssets->identity,"Native return selected wrong assets");game.load(before);++checked;
        }
        // Version selection must preserve the paused game and cannot route an
        // unavailable NAOMI choice into the PS2 implementation.
        int upper=0;for(unsigned n=0;n<alpha::collectionCards.size();++n)if(std::string_view(alpha::collectionCards[n].id)=="upper")upper=n;
        unsigned versions=0;menu.open(true);menu.select(upper);menu.key(Key::Accept);
        need(!naomiReady(),"Version-picker isolation check requires the NAOMI component to be absent");
        need(menu.page()=="upper-versions"&&menu.selection()==0&&game.save()==before,"Upper card bypassed the version picker");++versions;
        e={};e.type=SDL_EVENT_KEY_DOWN;e.key.scancode=SDL_SCANCODE_RIGHT;overlay.event(e,menu);
        need(menu.selection()==1,"Upper keyboard version selection failed");++versions;
        menu.key(Key::Accept);need(menu.page()=="upper-versions"&&!menu.notice().empty()&&assets->identity==originalAssets->identity&&game.save()==before,"NAOMI choice launched a substitute");++versions;
        e={};e.type=SDL_EVENT_GAMEPAD_BUTTON_DOWN;e.gbutton.button=SDL_GAMEPAD_BUTTON_DPAD_LEFT;overlay.event(e,menu);
        need(menu.selection()==0,"Upper controller version selection failed");++versions;
        e={};e.type=SDL_EVENT_MOUSE_BUTTON_DOWN;e.button.button=SDL_BUTTON_LEFT;e.button.x=w/2.f;e.button.y=h/2.f-75*f;carouselEvent(e);
        need(menu.selection()==1&&menu.page()=="upper-versions"&&!menu.notice().empty()&&game.save()==before,"NAOMI mouse route changed active game");++versions;
        menu.key(Key::Back);need(menu.page()=="root"&&menu.selection()==upper&&game.save()==before,"Upper picker back lost carousel selection");++versions;
        menu.key(Key::Accept);menu.select(0);menu.key(Key::Accept);
        need(!menu.is_open()&&std::string_view(assets->key())=="upper","PS2 disc did not launch Anthology Upper");++versions;
        launchCard(alpha::collectionCards[ready]);game.load(before);
        need(assets->identity==originalAssets->identity&&game.save()==before,"Upper picker return failed");++versions;
        std::cout<<"Upper version picker: "<<versions<<"/8 routes; PS2 launches Anthology Upper; missing NAOMI component preserves active game; keyboard/controller/mouse/back verified.\n";
        launched=oldLaunched;running=oldRunning;menu.open(true);menu.select(ready);carousel.update(1.,ready);
        need(game.save()==before,"Carousel navigation changed game state");
        const unsigned expected=2*count+(count-playable)+16+2*(nativePlayable-1);
        std::cout<<"Anthology carousel: "<<checked<<"/"<<expected<<" navigation/launch cases; keyboard/controller/mouse routes, "<<count<<" direct cards, "<<(count-playable)<<" unfinished launch blocks, active state unchanged.\n";
        need(checked==expected,"Carousel test count differs");
    }
    static void requireMix(bool ok,const char *message){
        if(!ok)throw std::runtime_error(message);
    }
    void captureMix(const std::filesystem::path &path){
        render();
        std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> surface(
            SDL_RenderReadPixels(renderer,nullptr),SDL_DestroySurface);
        const auto filename=path.string();
        requireMix(surface&&(path.extension()==".png"?SDL_SavePNG(surface.get(),filename.c_str()):
                   SDL_SaveBMP(surface.get(),filename.c_str())),"MIX screenshot failed");
    }
    void checkMixStages(const std::filesystem::path &output){
        // The v0.32 two-player selector's stage table at 0x3B478C.
        constexpr std::array stages{0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,20,21,22,24,25,26,27,28,29};
        constexpr uint32_t stageDispatch=0x9270,stageId=0xff8100;
        constexpr uint32_t cameraX=0xff8290,leftLimit=0xff82c4,rightLimit=0xff82c6;
        constexpr std::array sampleFields{715u,1039u,1560u};
        constexpr std::array sampleNames{"Center","Left","Right"};
        std::filesystem::create_directories(output);
        resetGame();
        for(unsigned n=0;n<1900;++n){
            uint16_t p1=0,p2=0;
            for(unsigned start:{1340u,1380u}){
                if(n>=start&&n<start+4)p2=0x400;
            }
            if(n>=1340&&n<1344)p1=0x400;
            for(unsigned confirm:{1400u,1440u,1480u,1600u,1780u,1860u}){
                if(n>=confirm&&n<confirm+6)p1=p2=0x10;
            }
            if(n>=1720&&n<1752){p1=cps2recomp::kRight;p2=cps2recomp::kLeft;}
            if(n>=1800&&n<1824){p1=cps2recomp::kLeft;p2=cps2recomp::kRight;}
            game.machine().drawing=false;
            requireMix(advance({p1,p2},false),"MIX stage route opened a menu");
        }
        requireMix(alpha::mix_training::selecting(game.machine()),"MIX stage selector checkpoint differs");
        const auto selectState=game.save();
        std::vector<uint8_t> hooks(stageDispatch/2+1);
        hooks.back()=1;
        for(const int stage:stages){
            game.load(selectState);
            auto &board=game.machine();
            board.cpu.ownHooked=hooks.data();
            board.cpu.ownHookedSize=stageDispatch+2;
            board.cpu.ownContext=&stage;
            board.cpu.ownHook=[](cps2recomp::M68K &cpu,uint32_t){
                cpu.Write(stageId,1,*static_cast<const int*>(cpu.ownContext)*2);
                return false;
            };
            struct RemoveHook{
                cps2recomp::M68K &cpu;
                ~RemoveHook(){cpu.ownHooked=nullptr;cpu.ownHookedSize=0;cpu.ownContext=nullptr;cpu.ownHook=nullptr;}
            } removeHook{board.cpu};
            const auto folder=output/std::to_string(stage);
            std::filesystem::create_directories(folder);
            std::ofstream report(folder/"Camera.tsv"),clip(folder/"Motion.rgba",std::ios::binary);
            requireMix(bool(report)&&bool(clip),"Cannot open MIX stage evidence");
            report<<"field\tcamera_x\tleft_limit\tright_limit\tp1_x\tp2_x\tmotion_field\n";
            for(unsigned n=0;n<1640;++n){
                const uint16_t walking=n>=725&&n<1030?cps2recomp::kLeft:n>=1100&&n<1550?cps2recomp::kRight:0;
                uint16_t p1=walking;
                if(n==1050||n==1570)p1|=cps2recomp::kUp;
                if(n==1070||n==1180||n==1590)p1|=cps2recomp::kPunch3;
                if(n==1380)p1|=cps2recomp::kKick3;
                const bool motion=(n>=694&&n<725)||(n>=759&&n<799)||(n>=1039&&n<1091)||
                                  (n>=1160&&n<1200)||(n>=1560&&n<1612);
                board.drawing=motion;
                requireMix(advance({p1,walking},false),"MIX stage entered the pause menu");
                if(!motion)continue;
                requireMix(alpha::mix_training::fighting(board)&&board.Read16(stageId)==stage*2,"MIX stage did not reach its selected native fight");
                const unsigned x=board.Read16(cameraX),left=board.Read16(leftLimit),right=board.Read16(rightLimit);
                report<<n<<'\t'<<x<<'\t'<<left<<'\t'<<right<<'\t'<<board.Read16(0xff8410)<<'\t'<<board.Read16(0xff8810)<<'\t'<<motion<<'\n';
                const auto picture=alpha::ReadMixFrame(game);
                clip.write(reinterpret_cast<const char*>(picture.data()),picture.size()*sizeof(uint32_t));
                for(unsigned i=0;i<sampleFields.size();++i){
                    if(n!=sampleFields[i])continue;
                    requireMix(left<right&&(i==0?(x>left&&x<right):x==(i==1?left:right)),"MIX stage camera missed an endpoint");
                    displayMode(alpha::DisplayMode::Wide);
                    captureMix(folder/(std::string(sampleNames[i])+"-16x9.png"));
                    displayMode(alpha::DisplayMode::Authentic);
                    captureMix(folder/(std::string(sampleNames[i])+"-4x3.png"));
                }
            }
            requireMix(clip.good()&&report.good(),"Incomplete MIX stage evidence");
            requireMix(!board.cpu.interpreted&&!board.soundCpu.interpreted,"MIX stage used the interpreter");
            std::cout<<"MIX stage "<<stage<<" camera endpoints and 215 consecutive-window motion fields captured."<<std::endl;
        }
        std::cout<<"MIX stage audit: "<<stages.size()<<"/"<<stages.size()<<" stages in 4:3 fit and 16:9.\n";
    }
    void checkMix(const std::filesystem::path &output) {
        const auto require=requireMix;
        require(assets->isAlpha3()&&carousel.mixAvailable(),"Use the collection startup with verified MIX data and its logo");
        std::filesystem::create_directories(output);
        int width=0,height=0;
        require(SDL_GetRenderOutputSize(renderer,&width,&height),"Cannot read MIX capture resolution");
        std::cout<<"MIX capture renderer "<<SDL_GetRendererName(renderer)<<", "<<width<<"x"<<height<<std::endl;
        auto capture=[&](const char *name){captureMix(output/name);};
        menu.open(true,"root");
        menu.select(alpha::alpha3CardIndex);
        carousel.update(1.,menu.selection());
        const auto vanilla=game.save();
        capture("01-Alpha-3.bmp");
        auto start=[&](uint64_t when, SDL_JoystickID device=1){
            SDL_Event event{};
            event.type=SDL_EVENT_GAMEPAD_BUTTON_DOWN;
            event.gbutton.timestamp=when;
            event.gbutton.which=device;
            event.gbutton.button=SDL_GAMEPAD_BUTTON_START;
            require(carouselEvent(event),"Carousel ignored MIX Start");
        };
        start(100'000'000);
        start(200'000'000);
        require(!carousel.mixFlipping(),"Two Start presses revealed MIX");
        start(300'000'000,2);
        start(2'000'000'000);
        start(2'080'000'000);
        require(!carousel.mixFlipping(),"MIX taps crossed devices or the time limit");
        start(2'160'000'000);
        require(carousel.mixFlipping(),"Three Start presses failed to flip Alpha 3");
        menu.key(Key::Accept);
        require(game.save()==vanilla&&menu.is_open(),"The flip launched a game during animation");
        carousel.update(.14,menu.selection());
        capture("02-Alpha-3-Flipping.bmp");
        carousel.update(.12,menu.selection());
        capture("03-MIX-Flipping.bmp");
        carousel.update(.20,menu.selection());
        capture("04-MIX-Revealed.bmp");
        require(carousel.mixSelected(),"MIX remained unavailable after the flip");
        menu.key(Key::Accept);
        require(launched&&!menu.is_open()&&assets->mix,"MIX did not launch from the flipped card");

        displayMode(alpha::DisplayMode::Wide);
        const std::array<unsigned,7> punchFrames{1400,1440,1480,1600,1780,1860,2460};
        std::vector<int16_t> pcm;
        audioProbe=&pcm;
        for(unsigned frame=0;frame<2680;++frame){
            uint64_t p1=frame>=1340&&frame<1344?0x400:0;
            for(auto at:punchFrames)if(frame>=at&&frame<at+6)p1=0x10;
            if(frame>=1720&&frame<1752)p1=1;
            if(frame>=1800&&frame<1824)p1=2;
            require(advance({p1,0},true),"MIX unexpectedly opened a menu");
            if(frame==180)capture("00-MIX-Version.bmp");
            if(frame==1315)capture("05-MIX-Title.bmp");
            if(frame==1500)capture("06-MIX-Select.bmp");
            if(frame==2280)capture("07-MIX-Versus.bmp");
        }
        audioProbe=nullptr;
        require(!game.machine().cpu.interpreted&&!game.machine().soundCpu.interpreted,"MIX ran an interpreted instruction");
        require(game.machine().Read16(0xff8000)==2&&game.machine().Read16(0xff8004)==4,"MIX replay did not reach a fight");
        require(std::any_of(pcm.begin(),pcm.end(),[](int16_t sample){return sample!=0;}),"MIX replay produced no audio");
        std::ofstream sound(output/"MIX-Arcade.s16",std::ios::binary);
        sound.write(reinterpret_cast<const char*>(pcm.data()),pcm.size()*sizeof(int16_t));
        sound.close();
        require(sound.good(),"MIX audio capture failed");
        capture("08-MIX-Fight-16x9.bmp");
        const auto state=game.save();
        const auto picture=displayedFrame();
        displayMode(alpha::DisplayMode::Authentic);
        capture("09-MIX-Fight-4x3.bmp");
        displayMode(alpha::DisplayMode::IntegerPixels);
        capture("10-MIX-Fight-Integer.bmp");
        require(game.save()==state&&displayedFrame()==picture,"Display changes modified the MIX simulation");
        const auto saved=alpha::DecodeStateWithFrame(alpha::EncodeStateWithFrame(state,picture));
        game.step({});
        game.load(saved.state);
        restoredFrame=saved.frame;
        require(game.save()==state&&displayedFrame()==picture,"MIX save-state round trip differs");
        std::cout<<"MIX reveal, arcade launch, audio, three display modes and save round trip passed. "
                 <<game.machine().frame<<" native frames; zero interpreted 68000 or Z80 instructions.\n";

        menu.open(true,"pause");
        menu.select(2);
        menu.key(Key::Accept);
        require(mixPractice.active()&&!menu.is_open(),"MIX Training did not launch from Pause");
        displayMode(alpha::DisplayMode::Wide);
        for(unsigned n=0;n<3150&&mixPractice.round.empty();++n){
            uint64_t p1=0;
            if(n>=1720&&n<1752)p1=cps2recomp::kRight;
            if(n>=1752&&n<1776)p1=0x400|cps2recomp::kLeft;
            for(unsigned press:{1400u,1440u,1480u,1600u,1780u,1860u,1950u}){
                if(n>=press&&n<press+4)p1=0x10;
                if(n>=press+8&&n<press+12)p1=0x410;
            }
            require(advance({p1,0},false),"MIX Training opened a menu");
        }
        require(!mixPractice.round.empty(),"MIX Training solo controls did not start a practice round");
        capture("11-MIX-Training.bmp");
        for(unsigned n=0;n<128;++n)require(advance({},false),"MIX Training did not keep the practice fight");
        require(game.machine().Read8(alpha::mix_training::clock)==99&&alpha::mix_training::fighting(game.machine()),
                "MIX Training clock ran down or the round ended");
        require(!game.machine().cpu.interpreted&&!game.machine().soundCpu.interpreted,"MIX Training used the interpreter");
        menu.open(true,"pause");
        menu.select(1);
        menu.key(Key::Accept);
        require(menu.page()=="mix-training","MIX Training settings failed to open");
        capture("12-MIX-Training-Settings.bmp");
        menu.key(Key::Accept);
        require(mixPractice.dummy==alpha::mix_training::Dummy::Guard,"MIX Training dummy choice failed");
        menu.select(1);
        menu.key(Key::Accept);
        require(!menu.is_open()&&game.save()==mixPractice.round,"MIX Training reset did not restore the same round");
        menu.open(true,"pause");
        menu.select(1);
        menu.key(Key::Accept);
        menu.select(3);
        menu.key(Key::Accept);
        require(!menu.is_open()&&!mixPractice.active()&&game.save()==state&&displayedFrame()==picture,
                "MIX Training affected the previous Arcade session");
        std::cout<<"MIX Training: solo character select, frozen timer, dummy option, round reset and Arcade restoration passed.\n";
        checkMixStages(output/"Stages");
    }
    App(SDL_Window *w,SDL_Renderer *r,std::shared_ptr<const alpha::Assets> a,bool keepSize=false,const alpha::CollectionStartup* startupPrefs=nullptr,std::optional<bool> liveFullscreen=std::nullopt):window(w),renderer(r),assets(std::move(a)),game(assets),brand(r,assets->tables.parent_path().parent_path()/"menu"),overlay(r),carousel(r,assets->tables.parent_path().parent_path()/"menu",alpha::MixMediaPresent(assets->tables.parent_path().parent_path()/"sfz3mix")),menu([this](auto id){return page(id);},theme()),menuMusic(assets->tables.parent_path().parent_path()/"menu/menu-music.mp3") {
        overlay.set_brand(brand.texture());
        char *path=SDL_GetPrefPath("NativeRecomp","AlphaAnthology");if(!path)throw std::runtime_error(SDL_GetError());preferences=std::filesystem::path(reinterpret_cast<const char8_t *>(path));SDL_free(path);
        std::ifstream savedVolume(preferences/"menu-music-volume.ini");
        unsigned saved=0;char extra=0;
        if((savedVolume>>saved)&&saved<=100&&!(savedVolume>>extra))menuMusicVolume=saved;
        naomiLanguage=alpha::savedGameLanguage(preferences/"naomi-language.ini");
        dreamcastLanguage=alpha::savedGameLanguage(preferences/"dreamcast-language.ini");
        online=std::make_unique<alpha::OnlineMenu>(preferences);
        startupOptions=startupPrefs?*startupPrefs:alpha::CollectionStartup::read(preferences);
        loadTitleControls();loadTitlePresentation(keepSize,liveFullscreen?liveFullscreen:startupPrefs?startupOptions.fullscreen:std::nullopt);
        loadGamePreferences();
        configureAudio();
        menu.open(true);menu.select(alpha::alpha3CardIndex);restartClock();
    }
    ~App(){online.reset();feedback.stop();SDL_DestroyAudioStream(audio);SDL_DestroyTexture(texture);SDL_DestroyTexture(crtTexture);}
    void launchGame(std::string_view key){
        auto card=std::find_if(alpha::collectionCards.begin(),alpha::collectionCards.end(),[key](const auto &c){return key==c.id;});
        if(card==alpha::collectionCards.end()||!cardReady(*card))throw std::runtime_error("Requested game is not installed");
        launchCard(*card);
    }
    void checkGameRecovery(){
        if(!assets->hyper)throw std::runtime_error("Recovery check requires the isolated HYPER missing-music fixture");
        bool caught=false;std::string error;launched=true;menu.close(true);
        try{for(unsigned n=0;n<1200;++n){const uint32_t pad=n>=90&&n<94?0x400u:n>=180&&(n-180)%120<4?0x10u:0;advance({pad,pad},false);}}
        catch(const std::exception &e){error=e.what();recoverGameError(e);caught=true;}
        if(!caught||error.find("HYPER music")==std::string::npos||launched||!gameFaulted||!menu.is_open()||menu.page()!="root")
            throw std::runtime_error("Game failure did not return safely to the carousel");
        launchGame("alpha3");if(!launched||gameFaulted||menu.is_open()||std::string_view(assets->key())!="alpha3")
            throw std::runtime_error("Another native game did not launch after a HYPER failure");
        advance({},false);
        std::cout<<"HYPER missing-music recovery: exact error logged; returned to carousel; launched Alpha 3 and completed its next native frame without restarting the application.\n";
    }
    void videoFilter(alpha::VideoFilter value){filter=value;}
    void displayMode(alpha::DisplayMode mode){if(online&&online->info().busy()&&(mode==alpha::DisplayMode::Wide)==original)throw std::runtime_error("Leave the online lobby before changing 16:9 game rules");original=mode!=alpha::DisplayMode::Wide;integerPixels=mode==alpha::DisplayMode::IntegerPixels;}
    void checkVideoControls(){
        auto settings=[this]{return alpha::PresentationOptions{original,muted,mono,fullscreen,volume,vibration,integerPixels,filter,scanlines,vsync,windowWidth,windowHeight,bezel};};
        const auto savedSettings=settings();const auto before=game.save();const bool oldSceneReady=sceneReady;unsigned checked=0;
        auto need=[](bool ok,const char *why){if(!ok)throw std::runtime_error(why);};
        auto persisted=[&]{std::ifstream f(presentationSavePath(),std::ios::binary);std::string s((std::istreambuf_iterator<char>(f)),{});need(alpha::PresentationOptions::decode(s)==settings(),"Video preference file differs");};
        menu.open(true,"options");menu.select(0);menu.key(Key::Accept);need(menu.page()=="video","Video page route failed");
        auto savedVideo=videoPrefs;
        auto initialMode=displayMode();menu.select(0);
        for(unsigned n=1;n<=3;++n){menu.key(Key::Right);need(unsigned(displayMode())==(unsigned(initialMode)+n)%3,"Display choice failed");persisted();++checked;}
        menu.select(4);menu.key(Key::Accept);need(menu.page()=="filters","Filter menu failed");
        for(unsigned n=1;n<=5;++n){menu.select(n);unsigned old=videoPrefs.flags;menu.key(Key::Right);need(videoPrefs.flags!=old,"Filter switch failed");render();menu.key(Key::Left);need(videoPrefs.flags==old,"Filter restore failed");++checked;}
        menu.key(Key::Back);videoPrefs.flags=alpha::DisplayPrefs::nearest;
        filter=alpha::VideoFilter::Nearest;menu.select(5);auto oldLines=scanlines;menu.key(Key::Right);need(scanlines==oldLines,"Inactive CRT control changed setting");++checked;
        filter=alpha::VideoFilter::CRT;videoPrefs.flags=alpha::DisplayPrefs::crt;scanlines=35;menu.key(Key::Right);need(scanlines==40,"CRT strength increase failed");persisted();render();++checked;
        menu.key(Key::Left);need(scanlines==35,"CRT strength decrease failed");persisted();++checked;
        if(!fullscreen){auto oldW=windowWidth,oldH=windowHeight;menu.select(2);menu.key(Key::Right);int w=0,h=0;SDL_GetWindowSize(window,&w,&h);need(w==int(windowWidth)&&h==int(windowHeight)&&(windowWidth!=oldW||windowHeight!=oldH),"Window size did not apply");persisted();++checked;menu.key(Key::Left);need(windowWidth==oldW&&windowHeight==oldH,"Window size inverse failed");persisted();++checked;}
        auto oldFull=fullscreen;menu.select(1);menu.key(Key::Right);SDL_SyncWindow(window);need(fullscreen!=oldFull&&bool(SDL_GetWindowFlags(window)&SDL_WINDOW_FULLSCREEN)==fullscreen,"Fullscreen toggle failed");persisted();++checked;
        menu.key(Key::Left);SDL_SyncWindow(window);need(fullscreen==oldFull,"Fullscreen restore failed");persisted();++checked;
        menu.select(3);auto oldSync=vsync;menu.key(Key::Right);
        if(vsyncSupported){int actual=0;need(vsync!=oldSync&&SDL_GetRenderVSync(renderer,&actual)&&bool(actual)==vsync,"VSync did not apply");persisted();++checked;menu.key(Key::Left);need(vsync==oldSync,"VSync inverse failed");persisted();++checked;}
        else{need(vsync==oldSync,"Unavailable VSync control changed setting");++checked;}
        displayMode(alpha::DisplayMode::Wide);menu.select(7);auto blocked=bezel;menu.key(Key::Right);need(bezel==blocked,"Wide bezel lock failed");++checked;
        displayMode(alpha::DisplayMode::Authentic);menu.select(7);auto oldBezel=bezel;menu.key(Key::Right);need(bezel!=oldBezel,"Bezel toggle failed");persisted();++checked;
        menu.key(Key::Left);need(bezel==oldBezel,"Bezel inverse failed");persisted();++checked;
        menu.select(6);menu.key(Key::Accept);need(!original&&!integerPixels&&filter==alpha::VideoFilter::Normal2x&&scanlines==35&&!fullscreen&&windowWidth==1920&&windowHeight==1080&&bezel,"Video defaults failed");persisted();++checked;
        displayMode(!savedSettings.original?alpha::DisplayMode::Wide:savedSettings.integerPixels?alpha::DisplayMode::IntegerPixels:alpha::DisplayMode::Authentic);
        if(savedVideo.configured)savedVideo.set(savedVideo.fill,savedVideo.flags);
        else std::filesystem::remove(savedVideo.path);
        videoPrefs=savedVideo;
        filter=savedSettings.filter;scanlines=savedSettings.scanlines;windowWidth=savedSettings.windowWidth;windowHeight=savedSettings.windowHeight;bezel=savedSettings.bezel;
        SDL_SetWindowSize(window,windowWidth,windowHeight);if(fullscreen!=savedSettings.fullscreen)toggleFullscreen();
        if(vsyncSupported&&vsync!=savedSettings.vsync)toggleVsync();saveSettings();persisted();
        need(settings()==savedSettings&&game.save()==before&&sceneReady==oldSceneReady,"Video controls changed active game or failed restoration");++checked;
        const auto savedOriginalFrame=originalFrame(),savedWideFrame=wideFrame();
        const auto oldScene=wideScene;const auto oldSceneFrame=sceneFrame;
        const auto oldPads=lastTickPads;const auto oldBlock=blockActionButtons;
        auto restore=[&]{game.load(before);restoredFrame=savedOriginalFrame;restoredWideFrame=savedWideFrame;wideScene=oldScene;
            sceneReady=oldSceneReady;sceneFrame=oldSceneFrame;lastTickPads=oldPads;blockActionButtons=oldBlock;feedback.stop();};
        for(auto mode:{alpha::DisplayMode::Wide,alpha::DisplayMode::Authentic,alpha::DisplayMode::IntegerPixels}){
            restore();displayMode(mode);menu.close(true);lastTickPads={};blockActionButtons=false;
            const bool arenaWide=mode==alpha::DisplayMode::Wide;
            alpha::NativeGame expected(assets);expected.load(before);
            expected.wideGameplay(arenaWide&&!alpha::UsesAuthenticIntro(expected));
            expected.step({});expected.wideGameplay(arenaWide);
            need(advance({},false),"Display choice did not advance its native arena");
            need(game.wideGameplay()==arenaWide&&game.save()==expected.save(),"Display choice did not apply the selected native arena rules");++checked;
        }
        restore();displayMode(!savedSettings.original?alpha::DisplayMode::Wide:savedSettings.integerPixels?alpha::DisplayMode::IntegerPixels:alpha::DisplayMode::Authentic);
        need(settings()==savedSettings&&game.save()==before,"Native arena control check failed restoration");
        menu.open(true,"video");std::cout<<"Native video controls: "<<checked<<" verified cases; 3 display choices, 5 rendered filters, CRT strength, window/fullscreen/defaults and persisted restoration; game state unchanged. VSync driver support="<<vsyncSupported<<".\n";
        std::cout<<"Native arena controls: 3/3 display choices apply original/wide gameplay rules at the next tick and match an independently restored game; exact pre-check state/pictures restored.\n";
    }
    void checkOriginalGoldStorage168(const std::filesystem::path &output){
        auto need=[](bool value,const char* why){if(!value)throw std::runtime_error(why);};
        auto raw=[](const std::filesystem::path& path){std::ifstream f(path,std::ios::binary);return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)),{});};
        const auto core=game.save(),initial=readOriginalSave();
        auto legacy=originalGoldRecords();legacy.bytes[0]^=0x40;
        const auto legacyBytes=legacy.encode(assets->identity);
        auto legacyOptions=game.goldOptions();legacyOptions.values[0]^=1;
        saveBinary(gameFile("-records.dat"),legacyBytes);
        const auto text=legacyOptions.encode();saveBinary(gameFile("-options.ini"),{text.begin(),text.end()});
        auto preserved=originalSavePath();preserved+=".storage168-preserved";
        need(!std::filesystem::exists(preserved),"Storage diagnostic backup already exists");
        std::filesystem::rename(originalSavePath(),preserved);
        loadGamePreferences();
        need(records==legacy&&game.goldOptions()==legacyOptions&&!std::filesystem::exists(originalSavePath()),
             "Legacy Gold migration changed disk or lost options/records");
        std::filesystem::rename(preserved,originalSavePath());loadGamePreferences();
        need(records==originalGoldRecords()&&records!=legacy&&game.goldOptions()==alpha::native_options::goldSettingsFromImage(initial),
             "Canonical native Gold image did not supersede legacy files");
        const auto canonical=raw(originalSavePath());auto corrupt=canonical;corrupt[48]^=1;
        saveBinary(originalSavePath(),corrupt);loadGamePreferences();
        need(records==legacy&&raw(originalSavePath())==corrupt,"Corrupt native startup changed disk or lost legacy fallback");
        saveBinary(originalSavePath(),canonical);loadGamePreferences();game.load(core);
        recordsInstalled=false;updateRecords();
        need(recordsInstalled&&alpha::GameRecords::capture(game.machine(),false,true)==originalGoldRecords(),
             "Canonical Gold records were not installed in native game memory");
        originalSaveImage[9]=0;
        auto off=*records;off.bytes[1]^=0x20;off.restore(game.machine());updateRecords();
        need(records==off&&originalGoldRecords()==off&&raw(originalSavePath())==canonical,
             "AUTO SAVE OFF wrote disk or lost working records");
        saveState();auto changed=off;changed.bytes[2]^=0x10;changed.restore(game.machine());loadState();updateRecords();
        need(records==off&&raw(originalSavePath())==canonical,"Loading a local state triggered record IO");
        auto boot=alpha::native_options::decodeOriginalAppState(originalFileState());boot.recordsInstalled=false;
        saveBinary(gameFile(".state"),alpha::EncodeStateWithFrame(game.save(),originalFrame(),wideFrame(),alpha::native_options::encodeOriginalAppState(boot)));
        records=legacy;loadState();
        need(!recordsInstalled&&records==off,"Pre-initialization local state retained records from a later session");
        updateRecords();
        need(recordsInstalled&&records==off&&raw(originalSavePath())==canonical,"Restoring pending record initialization performed IO");
        // A record-only write after an older state must preserve current disk
        // display/audio/other-title data, even when its RAM image differs.
        auto current=initial;current[9]=1;current[0]=current[0]==16?15:current[0]+1;current[0x100]^=0x80;
        writeOriginalSave(current);originalSaveImage[9]=1;
        auto on=off;on.bytes[2]^=0x10;on.restore(game.machine());updateRecords();
        auto expected=current;alpha::native_options::writeGoldRecords(expected,on.bytes);
        need(readOriginalSave()==expected&&records==on,"AUTO SAVE ON changed unrelated disk bytes or lost native records");
        const auto oldBytes=raw(originalSavePath());std::filesystem::rename(originalSavePath(),preserved);
        std::filesystem::create_directory(originalSavePath());
        auto failed=on;failed.bytes[3]^=8;failed.restore(game.machine());
        bool rejected=false;try{updateRecords();}catch(const std::exception&){rejected=true;}
        need(rejected&&records==failed&&originalGoldRecords()==failed&&raw(preserved)==oldBytes,
             "Failed automatic Gold save lost working records or changed prior disk bytes");
        std::filesystem::remove(originalSavePath());std::filesystem::rename(preserved,originalSavePath());
        // Explicit original SAVE retries the full current runtime image.
        auto native=makeOriginalOptions(originalSaveImage);need(native->storage(false,originalSaveImage),"Explicit native retry was rejected");
        need(readOriginalSave()==originalSaveImage,"Explicit native retry failed to save working records");
        // Failed LOAD is transactional in the actual file backend.
        auto bad=raw(originalSavePath());bad[48]^=1;saveBinary(originalSavePath(),bad);
        auto candidate=originalSaveImage;
        need(!native->storage(true,candidate)&&candidate==originalSaveImage&&raw(originalSavePath())==bad,
             "Failed native LOAD changed active image or corrupt disk fixture");
        writeOriginalSave(originalSaveImage);
        candidate.assign(candidate.size(),0);
        need(native->storage(true,candidate)&&candidate==originalSaveImage,"Native LOAD did not import the complete image");
        need(raw(gameFile("-records.dat"))==legacyBytes&&raw(gameFile("-options.ini"))==std::vector<uint8_t>(text.begin(),text.end()),
             "Native persistence changed retained legacy recovery files");
        saveBinary(output/"Expected_Native_Records.dat",failed.encode(assets->identity));
        std::cout<<"GOLD_NATIVE_STORAGE legacy_migration=true canonical_priority=true corrupt_startup_preserved=true native_records_install=true auto_off_no_io=true auto_on_record_only=true local_state_no_io=true pending_initialization_state_exact=true failed_save_retains_ram_and_disk=true explicit_retry=true load_transactional=true legacy_files_unchanged=true cold_records_pending=true\n";
    }
    void checkOriginalAlpha2Storage176(const std::filesystem::path &output){
        auto need=[](bool value,const char* why){if(!value)throw std::runtime_error(why);};
        auto raw=[](const std::filesystem::path& path){std::ifstream f(path,std::ios::binary);return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)),{});};
        const auto core=game.save(),initial=readOriginalSave();
        auto legacy=originalGoldRecords();legacy.bytes[0]^=0x40;
        const auto legacyBytes=legacy.encode(assets->identity);
        auto legacyOptions=game.alpha2Options();legacyOptions.values[0]^=1;
        saveBinary(gameFile("-records.dat"),legacyBytes);
        const auto text=legacyOptions.encode();saveBinary(gameFile("-options.ini"),{text.begin(),text.end()});
        auto preserved=originalSavePath();preserved+=".storage176-preserved";
        need(!std::filesystem::exists(preserved),"Storage diagnostic backup already exists");
        std::filesystem::rename(originalSavePath(),preserved);
        loadGamePreferences();
        need(records==legacy&&game.alpha2Options()==legacyOptions&&!std::filesystem::exists(originalSavePath()),
             "Legacy Alpha2 migration changed disk or lost options/records");
        std::filesystem::rename(preserved,originalSavePath());loadGamePreferences();
        need(records==originalGoldRecords()&&records!=legacy&&game.alpha2Options()==alpha::native_options::alpha2SettingsFromImage(initial),
             "Canonical native Alpha2 image did not supersede legacy files");
        const auto canonical=raw(originalSavePath());auto corrupt=canonical;corrupt[48]^=1;
        saveBinary(originalSavePath(),corrupt);loadGamePreferences();
        need(records==legacy&&raw(originalSavePath())==corrupt,"Corrupt native startup changed disk or lost legacy fallback");
        saveBinary(originalSavePath(),canonical);loadGamePreferences();game.load(core);
        recordsInstalled=false;updateRecords();
        need(recordsInstalled&&alpha::GameRecords::capture(game.machine(),false,true)==originalGoldRecords(),
             "Canonical Alpha2 records were not installed in native game memory");
        originalSaveImage[9]=0;
        auto off=*records;off.bytes[1]^=0x20;off.restore(game.machine());updateRecords();
        need(records==off&&originalGoldRecords()==off&&raw(originalSavePath())==canonical,
             "AUTO SAVE OFF wrote disk or lost working records");
        saveState();auto changed=off;changed.bytes[2]^=0x10;changed.restore(game.machine());loadState();updateRecords();
        need(records==off&&raw(originalSavePath())==canonical,"Loading a local state triggered record IO");
        auto boot=alpha::native_options::decodeOriginalAppState(originalFileState());boot.recordsInstalled=false;
        saveBinary(gameFile(".state"),alpha::EncodeStateWithFrame(game.save(),originalFrame(),wideFrame(),alpha::native_options::encodeOriginalAppState(boot)));
        records=legacy;loadState();
        need(!recordsInstalled&&records==off,"Pre-initialization local state retained records from a later session");
        updateRecords();
        need(recordsInstalled&&records==off&&raw(originalSavePath())==canonical,"Restoring pending record initialization performed IO");
        // A record-only write after an older state must preserve current disk
        // display/audio/other-title data, even when its RAM image differs.
        auto current=initial;current[9]=1;current[0]=current[0]==16?15:current[0]+1;current[0x100]^=0x80;
        writeOriginalSave(current);originalSaveImage[9]=1;
        auto on=off;on.bytes[2]^=0x10;on.restore(game.machine());updateRecords();
        auto expected=current;alpha::native_options::writeAlpha2Records(expected,on.bytes);
        need(readOriginalSave()==expected&&records==on,"AUTO SAVE ON changed unrelated disk bytes or lost native records");
        const auto oldBytes=raw(originalSavePath());std::filesystem::rename(originalSavePath(),preserved);
        std::filesystem::create_directory(originalSavePath());
        auto failed=on;failed.bytes[3]^=8;failed.restore(game.machine());
        bool rejected=false;try{updateRecords();}catch(const std::exception&){rejected=true;}
        need(rejected&&records==failed&&originalGoldRecords()==failed&&raw(preserved)==oldBytes,
             "Failed automatic Alpha2 save lost working records or changed prior disk bytes");
        std::filesystem::remove(originalSavePath());std::filesystem::rename(preserved,originalSavePath());
        // Explicit original SAVE retries the full current runtime image.
        auto native=makeOriginalOptions(originalSaveImage);need(native->storage(false,originalSaveImage),"Explicit native retry was rejected");
        need(readOriginalSave()==originalSaveImage,"Explicit native retry failed to save working records");
        // Failed LOAD is transactional in the actual file backend.
        auto bad=raw(originalSavePath());bad[48]^=1;saveBinary(originalSavePath(),bad);
        auto candidate=originalSaveImage;
        need(!native->storage(true,candidate)&&candidate==originalSaveImage&&raw(originalSavePath())==bad,
             "Failed native LOAD changed active image or corrupt disk fixture");
        writeOriginalSave(originalSaveImage);
        candidate.assign(candidate.size(),0);
        need(native->storage(true,candidate)&&candidate==originalSaveImage,"Native LOAD did not import the complete image");
        need(raw(gameFile("-records.dat"))==legacyBytes&&raw(gameFile("-options.ini"))==std::vector<uint8_t>(text.begin(),text.end()),
             "Native persistence changed retained legacy recovery files");
        saveBinary(output/"Expected_Native_Records.dat",failed.encode(assets->identity));
        std::cout<<"ALPHA2_NATIVE_STORAGE legacy_migration=true canonical_priority=true corrupt_startup_preserved=true native_records_install=true auto_off_no_io=true auto_on_record_only=true local_state_no_io=true pending_initialization_state_exact=true failed_save_retains_ram_and_disk=true explicit_retry=true load_transactional=true legacy_files_unchanged=true cold_records_pending=true\n";
    }
    void checkOriginalGoldOptions158(const std::filesystem::path &output,bool coldRead=false){
        if(!assets->gold)throw std::runtime_error("Original Gold options check requires Gold");
        auto need=[](bool value,const char *why){if(!value)throw std::runtime_error(why);};
        std::filesystem::create_directories(output);
        if(coldRead){
            std::ifstream expectedFile(output/"Expected_Native_Save.dat",std::ios::binary);
            std::vector<uint8_t> expected((std::istreambuf_iterator<char>(expectedFile)),{});
            expected=alpha::native_options::decodeOriginalSave(expected);
            need(originalSaveImage==expected,"Original Gold save image did not survive a separate process");
            {std::ifstream f(output/"Expected_Native_Records.dat",std::ios::binary);std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)),{});
             const auto expectedRecords=alpha::GameRecords::decode(bytes,assets->identity,false,true);
             need(records==expectedRecords&&originalGoldRecords()==expectedRecords,"Native Gold records did not survive a separate process");}
            need(game.goldOptions()==alpha::native_options::goldSettingsFromImage(expected),"Original Gold options cold import differs");
            alpha::native_options::OriginalGoldMenu coldColors(originalMenuResources->module,
                originalMenuResources->elf,expected,originalMenuResources->resident);
            const auto expectedColors=coldColors.gamePaletteImage();
            for(unsigned n=0;n<expectedColors.size();++n)
                need(game.machine().Read8(0x2027d0+n)==expectedColors[n],"Original saved colors did not survive a separate process");
            need(originalMono==(expected[6]==0)&&audio
                &&std::abs(SDL_GetAudioStreamGain(audio)-float(unsigned(expected[7])*127/15)/127)<0.000001f,
                "Original sound mode/volume did not survive a separate process");
            const auto& projection=nativeDisplay();
            need(projection.firstCircuitAlpha==(16-expected[2])*8&&projection.linear==bool(expected[3])
                &&projection.sceneWidth==640u*expected[4]/100&&projection.sceneHeight==448u*expected[5]/100,
                "Native display renderer settings did not survive a separate process");
            launched=true;menu.close(true);game.machine().drawing=false;
            for(unsigned field=0;field<610;++field)need(advance({},false),"Native record cold boot stopped");
            need(recordsInstalled&&alpha::GameRecords::capture(game.machine(),false,true)==originalGoldRecords(),
                 "Cold native records were not installed in game memory");
            for(unsigned i=0;i<8;++i)need(game.machine().Read8((0xff5732u+i)^1u)==game.goldOptions().secret[i],
                 "Cold native Secret grid was not installed in game memory");
            auto read=[&](const char* name){std::ifstream f(output/name,std::ios::binary);need(bool(f),"Missing native menu cold state fixture");return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)),{});};
            const auto diskBefore=readOriginalSave();saveBinary(gameFile(".state"),read("Color_Menu_File.state"));
            launched=true;menu.close(true);loadState();
            need(bool(originalMenu)&&originalFileState()==read("Color_Menu_Application.bin")&&game.save()==read("Color_Menu_Game.bin"),
                 "Separate-process native menu file restore differs");
            need(readOriginalSave()==diskBefore,"Loading a local menu state changed saved native preferences");
            need(advance({1,0},false)&&advance({},false),"Cold native menu continuation stopped");
            need(originalFileState()==read("Color_Menu_After_Right_Application.bin")&&game.save()==read("Color_Menu_After_Right_Game.bin"),
                 "Separate-process native menu continuation differs");
            render();auto surface=SDL_RenderReadPixels(renderer,nullptr);need(surface,"Cold native menu capture failed");
            need(SDL_SaveBMP(surface,(output/"Gold_Original_Color_Cold_State.bmp").string().c_str()),"Cold native menu picture failed");SDL_DestroySurface(surface);
            std::cout<<"GOLD_ORIGINAL_OPTIONS_COLD complete_native_image_exact=true native_records_in_game_exact=true native_secret_grid_in_game_exact=true native_settings_exact=true native_game_palette_exact=true native_menu_file_exact=true next_inputs_exact=true preferences_file_unchanged=true separate_process=true\n";return;
        }
        launched=true;menu.close(true);lastTickPads={};blockActionButtons=false;game.machine().drawing=false;
        auto tick=[&](uint64_t pad=0){need(advance({pad,0},false),"Original Gold menu input stopped");};
        auto idle=[&](unsigned fields=30){for(unsigned i=0;i<fields;++i)tick();};
        auto press=[&](uint64_t pad){tick(pad);tick();};
        auto snap=[&](const char *name){
            render();auto surface=SDL_RenderReadPixels(renderer,nullptr);need(surface,"Original Gold capture failed");
            const bool ok=SDL_SaveBMP(surface,(output/name).string().c_str());SDL_DestroySurface(surface);
            need(ok,"Original Gold picture write failed");
        };
        unsigned menuFiles=0,invalidMenuFiles=0;
        auto fileState=[&](const char* page){
            need(bool(originalMenu),"Native menu file check has no active menu");
            const auto beforeGame=game.save(),beforeApp=originalFileState();saveState();
            std::vector<uint8_t> file;{std::ifstream f(gameFileForRead(".state"),std::ios::binary);file.assign(std::istreambuf_iterator<char>(f),{});}
            const auto decoded=alpha::DecodeStateWithFrame(file);
            need(decoded.state==beforeGame&&decoded.nativeState==beforeApp,"Native menu state file omitted game/application state");
            tick(1);tick();const auto rightGame=game.save(),rightApp=originalFileState();
            need(rightGame!=beforeGame,"Native menu state perturbation did not advance");
            tick(4);tick();loadState();
            need(game.save()==beforeGame&&originalFileState()==beforeApp,"Native menu local file restoration differs");
            if(std::string_view(page)=="Color"){
                saveBinary(output/"Color_Menu_File.state",file);saveBinary(output/"Color_Menu_Application.bin",beforeApp);saveBinary(output/"Color_Menu_Game.bin",beforeGame);
                saveBinary(output/"Color_Menu_After_Right_Application.bin",rightApp);saveBinary(output/"Color_Menu_After_Right_Game.bin",rightGame);
            }
            for(unsigned kind=0;kind<5;kind++){
                auto native=alpha::native_options::decodeOriginalAppState(beforeApp);auto brokenGame=beforeGame;std::vector<uint8_t> brokenApp;
                if(kind==0){brokenApp=beforeApp;brokenApp.back()^=1;}
                if(kind==1){native.audio.positions[0]=0xffffffff;brokenApp=alpha::native_options::encodeOriginalAppState(native);}
                if(kind==2){native.menu[16]^=1;brokenApp=alpha::native_options::encodeOriginalAppState(native);}
                if(kind==3){
                    for(unsigned n=0;n<4;n++)native.menu[80+672+n]=uint32_t(0xdeadbeec)>>(8*n);
                    crypto_hash_sha256(native.menu.data()+48,native.menu.data()+80,native.menu.size()-80);
                    brokenApp=alpha::native_options::encodeOriginalAppState(native);
                }
                if(kind==4){brokenGame.back()^=1;brokenApp=beforeApp;}
                saveBinary(gameFile(".state"),alpha::EncodeStateWithFrame(brokenGame,decoded.frame,decoded.wideFrame,brokenApp));
                bool rejected=false;try{loadState();}catch(const std::exception&){rejected=true;}
                need(rejected&&game.save()==beforeGame&&originalFileState()==beforeApp,"Invalid menu file changed active native state");invalidMenuFiles++;
            }
            saveBinary(gameFile(".state"),file);menuFiles++;
            std::cout<<"NATIVE_MENU_FILE page="<<page<<" exact_restore=true invalid_files_rejected=5 bytes="<<file.size()<<'\n';
        };
        for(unsigned f=0;f<610;++f){
            const uint64_t pad=f>=360&&f<363?0x400:f>=410&&f<573&&(f-410)%40<3?1:0;
            tick(pad);
        }
        need(game.machine().Read16(0xff8000)==4&&game.machine().Read8(assets->modeCursor())==5,"Original title controller navigation did not reach OPTION");
        press(0x10);
        for(unsigned i=0;i<120&&!originalMenu;++i)tick();
        need(bool(originalMenu)&&!menu.is_open(),"Original title OPTION did not start the original native menu");
        idle();snap("Gold_Original_Options_Root.bmp");
        need(originalMenu->texts.size()==10,"Original all-access root is incomplete");
        press(0x80);idle();
        need(originalMenu->state()[1]==1&&originalMenu->state()[2]==1,"Original GAME OPTION task was not reached");
        auto expected=alpha::native_options::goldSettingsFromImage(originalMenu->saveImage());
        expected.values[0]=(expected.values[0]+1)%8;
        press(1);
        need(alpha::native_options::goldSettingsFromImage(originalMenu->saveImage())==expected,"Original difficulty control changed the wrong setting");
        snap("Gold_Original_Game_Options.bmp");
        fileState("Game");
        press(0x100);idle();
        need(originalMenu->state()[1]==0,"Original GAME OPTION cancel did not return to root");
        press(4);press(0x80);idle();
        need(originalMenu->state()[1]==2,"Original Controller Settings route failed");
        const auto oldP1=originalMenu->saveImage()[0x60],oldP2=originalMenu->saveImage()[0x68];
        for(unsigned code=oldP1;code<16;++code)press(1);
        need(originalMenu->saveImage()[0x60]==16&&originalMenu->saveImage()[0x68]==oldP2,"Original P1 controller function16 differs");
        for(unsigned code=oldP2;code<17;++code)
            need(advance({0,1},false)&&advance({},false),"Original P2 controller input stopped");
        need(originalMenu->saveImage()[0x68]==17,"Original P2 controller function17 differs");
        press(0x800);
        need(advance({0,0x800},false)&&advance({},false),"Original P2 rapid input stopped");
        need(originalMenu->saveImage()[0xbc]==1&&originalMenu->saveImage()[0xbd]==1,"Native raw Select did not toggle both rapid flags");
        for(unsigned row=0;row<8;++row){press(4);need(advance({0,4},false)&&advance({},false),"Original vibration row navigation failed");}
        press(1);need(advance({0,1},false)&&advance({},false),"Original P2 vibration change stopped");
        need(originalMenu->saveImage()[0xaa]==1&&originalMenu->saveImage()[0xab]==1,"Original vibration flags differ");
        snap("Gold_Original_Controllers.bmp");
        fileState("Controllers");
        press(0x100);idle();
        need(originalMenu->state()[1]==0,"Original controller cancel did not return to root");
        press(4);press(0x80);idle();
        need(originalMenu->state()[1]==3,"Original Sound Option route failed");
        fileState("Sound");
        press(4);press(4);press(1);
        std::vector<int16_t> samples;audioProbe=&samples;
        auto audioTick=[&](uint64_t pad=0){need(advance({pad,0},true),"Native Sound Option playback stopped");};
        audioTick(0x10);for(unsigned field=0;field<180;++field)audioTick();
        auto audible=[&]{return std::any_of(samples.begin(),samples.end(),[](int16_t value){return value!=0;});};
        auto stereoDifference=[&]{for(size_t at=0;at+1<samples.size();at+=2)if(samples[at]!=samples[at+1])return true;return false;};
        auto recordPcm=[&](const char* name){
            std::ofstream raw(output/(std::string(name)+".pcm"),std::ios::binary);
            raw.write(reinterpret_cast<const char*>(samples.data()),samples.size()*sizeof(int16_t));
            need(bool(raw),"Original sound PCM evidence write failed");
            const auto bounds=std::minmax_element(samples.begin(),samples.end());
            std::cout<<"NATIVE_SOUND_PCM phase="<<name<<" samples="<<samples.size()
                     <<" minimum="<<(samples.empty()?0:*bounds.first)<<" maximum="<<(samples.empty()?0:*bounds.second)<<'\n'<<std::flush;
        };
        recordPcm("Gold_Native_Stereo");
        need(audible(),"Original Sound Test did not produce native PCM");
        need(!originalMono&&stereoDifference(),"Original stereo playback has no independent channels");
        samples.clear();press(8);press(8);press(1);
        for(unsigned field=0;field<90;++field)audioTick();
        recordPcm("Gold_Native_Mono");
        need(originalMono&&audible()&&!stereoDifference(),"Original Mono did not fold actual output channels");
        press(4);for(unsigned level=0;level<15;++level)press(2);
        need(originalMenu->saveImage()[7]==0&&SDL_GetAudioStreamGain(audio)==0,"Native Volume zero did not mute the real stream");
        for(unsigned level=0;level<7;++level)press(1);
        need(originalMenu->saveImage()[7]==7&&std::abs(SDL_GetAudioStreamGain(audio)-float(7*127/15)/127)<0.000001f,"Native Volume gain differs from original service scale");
        press(4);audioTick(0x20);for(unsigned field=0;field<120;++field)audioTick();
        samples.clear();for(unsigned field=0;field<60;++field)audioTick();
        recordPcm("Gold_Native_Stop");
        std::vector<uint8_t> stoppedChip;cps2recomp::Archive stoppedState(stoppedChip,true);
        game.machine().qsound.Serialize(stoppedState);saveBinary(output/"Gold_Native_Stop_QSound.dat",stoppedChip);
        // The retained QSound fixed-point echo settles at a tiny constant DC
        // offset. Stop must silence all sixteen voices and leave no varying
        // signal; changing the accepted chip implementation to force zero is
        // outside this menu restoration.
        need(stoppedChip.size()>=4+16*16,"QSound diagnostic layout is incomplete");
        for(unsigned voice=0;voice<16;++voice)
            need(stoppedChip[4+voice*16+12]==0&&stoppedChip[4+voice*16+13]==0,
                 "Original Sound Test Stop left a QSound voice active");
        need(!samples.empty(),"Original Sound Test Stop produced no evidence");
        for(size_t at=0;at<samples.size();++at)
            need(samples[at]==samples[at%2]&&std::abs(int(samples[at]))<=4,
                 "Original Sound Test Stop left a varying or excessive residual signal");
        audioProbe=nullptr;if(audio)SDL_ClearAudioStream(audio);
        snap("Gold_Original_Sound_Options.bmp");
        press(0x100);idle();
        need(originalMenu->state()[1]==0,"Original Sound Option cancel did not return to root");
        press(4);press(0x80);idle();
        need(originalMenu->state()[1]==4,"Original Display Adjust route failed");
        for(unsigned step=0;step<3;++step)press(1);
        press(4);press(2);press(2);
        press(4);press(2);press(4);press(2);
        press(4);for(unsigned step=0;step<8;++step)press(1);
        press(4);press(1);
        const std::array<uint8_t,6> displayExpected{3,254,8,1,99,99};
        need(alpha::native_options::originalDisplayFields(originalMenu->saveImage())==displayExpected,
             "Original Display Adjust controls changed unexpected fields");
        const auto& projection=nativeDisplay();
        need(projection.firstCircuitAlpha==64&&projection.linear&&projection.sceneWidth==633&&projection.sceneHeight==443
            &&std::abs(projection.offsetX-9.0/2560)<1e-12&&std::abs(projection.offsetY+2.0/448)<1e-12,
             "Original Display Adjust did not reach native rendering math");
        const auto unchanged=game.save();snap("Gold_Original_Display_Adjust.bmp");
        need(game.save()==unchanged,"Native display rendering changed simulation state");
        fileState("Display");
        press(0x100);idle();
        need(originalMenu->state()[1]==0,"Original Display Adjust cancel did not return to root");
        press(4);press(4);press(0x80);idle();
        need(originalMenu->state()[1]==1&&originalMenu->state()[2]==4,"Original Secret Option route failed");
        press(4);press(0x80);idle();press(0x80);idle();
        expected=alpha::native_options::goldSettingsFromImage(originalMenu->saveImage());
        need(expected.secret[0]==1,"Original Secret CUSTOMIZE did not edit its native saved grid");
        fileState("Secret");
        for(unsigned attempt=0;originalMenu->state()[1]!=0&&attempt<3;++attempt){press(0x100);idle();}
        need(originalMenu->state()[1]==0,"Original Secret CUSTOMIZE did not return to root");
        press(4);press(0x80);idle();
        need(originalMenu->state()[1]==1&&originalMenu->state()[2]==7,"Original Extra1 Option route failed");
        fileState("Extra1");press(0x100);idle();press(4);
        press(0x80);idle();
        need(originalMenu->colorPreviewData().active&&originalMenu->colorPreviewData().objects.size()>36,
             "Original Color Edit did not produce its native actor list");
        const auto colorBefore=originalMenu->colorPreviewData();
        const unsigned firstColor=colorBefore.palette[0]|unsigned(colorBefore.palette[1])<<8;
        press(4);press(4);press(1);press(4);press(1);press(4);press(1);
        const unsigned expectedColor=0xf000|(((firstColor>>8&15)+1)&15)<<8|(((firstColor>>4&15)+1)&15)<<4|((firstColor+1)&15);
        const auto colorAfter=originalMenu->colorPreviewData();
        need((colorAfter.palette[0]|unsigned(colorAfter.palette[1])<<8)==expectedColor,
             "Original Color Edit RGB controls did not reach the preview palette");
        const auto beforeColorRender=game.save();snap("Gold_Original_Color_Edit.bmp");
        need(game.save()==beforeColorRender,"Original Color Edit rendering changed simulation state");
        fileState("Color");
        press(4);press(4);press(0x80);idle();
        need(originalMenu->state()[1]==0,"Original Color Edit Exit did not return to root");
        need((originalMenu->saveImage()[0x2480]|unsigned(originalMenu->saveImage()[0x2481])<<8)==(expectedColor&0xfff),
             "Original Color Edit did not commit the saved RGB value");
        for(unsigned row=7;row>4;--row)press(8);
        press(0x80);idle();
        need(originalMenu->state()[1]==5,"Original SAVE/LOAD task was not reached");
        for(unsigned moves=0;originalMenu->state()[6]!=1&&moves<4;++moves)press(4);
        need(originalMenu->state()[6]==1,"Original SAVE row controller navigation failed");
        fileState("Save");
        press(0x80);idle(90);
        snap("Gold_Original_Save.bmp");
        need(std::filesystem::is_regular_file(originalSavePath()),"Original SAVE command did not write a native save");
        need(alpha::native_options::goldSettingsFromImage(readOriginalSave())==expected,"Original SAVE did not preserve the edited setting");
        press(0x100);idle();
        need(originalMenu->state()[1]==0,"Original SAVE/LOAD cancel did not return to root");
        for(unsigned row=4;row<8;++row)press(4);
        press(0x80);
        for(unsigned i=0;i<180&&originalMenu;++i)tick();
        need(!originalMenu,"Original EXIT did not finish and resume the game");
        const auto pendingExitGame=game.save(),pendingExitApp=originalFileState();saveState();tick();loadState();
        need(game.save()==pendingExitGame&&originalFileState()==pendingExitApp,"Pending original Exit did not survive a local file restore");
        idle(60);
        need(game.goldOptions()==expected,"Original menu settings were not applied on exit");
        for(unsigned i=0;i<8;++i)need(game.machine().Read8((0xff5732u+i)^1u)==expected.secret[i],"Original Secret grid did not reach running game on Exit");
        need(game.machine().Read8(0xff5756)==expected.nativeExtraTail,"Original third Extra byte did not reach running game on Exit");
        need(menuFiles==8&&invalidMenuFiles==40,"Original menu file route coverage is incomplete");
        const auto legacyGame=game.save();const auto legacyFrame=originalFrame(),legacyWide=wideFrame();
        saveBinary(gameFile(".state"),alpha::EncodeStateWithFrame(legacyGame,legacyFrame,legacyWide));
        originalMenu=makeOriginalOptions(originalSaveImage);loadState();
        need(!originalMenu&&game.save()==legacyGame,"Legacy file load retained a stale native menu");
        originalMenu=makeOriginalOptions(originalSaveImage);resetGame();
        need(!originalMenu&&originalSoundRequests.empty()&&!originalExitQueued,"Restart retained an active native menu");
        game.load(legacyGame);recordsInstalled=true;blockActionButtons=false;lastTickPads={};
        alpha::native_options::OriginalGoldMenu paletteOracle(originalMenuResources->module,
            originalMenuResources->elf,originalSaveImage,originalMenuResources->resident);
        const auto paletteExpected=paletteOracle.gamePaletteImage();
        for(unsigned n=0;n<paletteExpected.size();++n)
            need(game.machine().Read8(0x2027d0+n)==paletteExpected[n],"Original colors did not reach the recovered gameplay table");
        const auto colorSnapshot=game.save();auto differentColors=paletteExpected;differentColors[0]^=1;
        game.goldPalettes(differentColors);
        need(game.machine().Read8(0x2027d0)!=paletteExpected[0],"Palette state negative control did not differ");
        game.load(colorSnapshot);
        need(game.save()==colorSnapshot,"Native colors did not restore exactly with the game state");
        alpha::NativeGame resetColors(assets);resetColors.goldPalettes(paletteExpected);resetColors.reset(0);
        for(unsigned n=0;n<paletteExpected.size();++n)
            need(resetColors.machine().Read8(0x2027d0+n)==paletteExpected[n],"Reset lost the original saved-color table");
        press(2);idle(2);
        need(game.machine().Read8(assets->modeCursor())==4,"Original Gold training navigation failed");
        for(unsigned field=0;field<120;++field)tick(field<3?0x10:0);
        need(game.machine().Read16(0xff8000)==2,"Gold fixed title confirmation did not enter the native game with a remapped punch");
        need(game.machine().Read8(alpha::GoldOptions::addresses[0])==expected.values[0],"Saved native difficulty did not reach the game");
        for(unsigned i=0;i<8;++i)need(game.machine().Read8((0xff5732u+i)^1u)==expected.secret[i],"Native mode initialization lost the original Secret grid");
        tick(0x10);
        need(game.machine().players[0]==0x120,"Native P1 controller function16 did not reach the game");
        tick(0x10);need(game.machine().players[0]==0,"Native P1 rapid second field differs");
        tick(0x10);need(game.machine().players[0]==0x120,"Native P1 rapid third field differs");
        need(advance({0,0x10},false)&&game.machine().players[1]==0x240,"Native P2 controller function17 did not reach the game");
        need(advance({0,0x10},false)&&game.machine().players[1]==0,"Native P2 rapid second field differs");
        tick();tick(0x1000);need(game.machine().players[0]==0x70,"Original L1 role did not reach the game");
        need(advance({0,0x2000},false)&&game.machine().players[1]==0x380,"Original L2 role did not reach the game");
        tick();
        checkOriginalGoldStorage168(output);
        const auto encoded=alpha::native_options::encodeOriginalSave(readOriginalSave());
        std::ofstream saved(output/"Expected_Native_Save.dat",std::ios::binary);
        saved.write(reinterpret_cast<const char*>(encoded.data()),encoded.size());
        need(bool(saved),"Expected original save write failed");
        need(game.machine().cpu.interpreted==0&&game.machine().soundCpu.interpreted==0,"Original Gold route interpreted instructions");
        std::cout<<"GOLD_ORIGINAL_OPTIONS original_title_controller_route=true original_native_task=true all_access_root=true native_difficulty_edit=true original_secret_customize=true secret_grid_exit_and_mode_import=true original_save_command=true original_exit=true difficulty_game_import=true controller_functions16_17=true independent_controller_game_inputs=true rapid_ui_to_game=true original_extra_buttons=true native_sound_pcm=true stereo_mono_output=true native_stream_gain=true play_stop=true native_display_live_controls=true native_display_render_preserves_simulation=true native_color_rgb_edit=true native_color_preview=true native_game_palette_import=true palette_state_restore=true palette_reset_preserves=true separate_process_pending=true interpreted=0/0\n";
    }
    void checkHostGoldOptions155(const std::filesystem::path &output,bool coldRead=false){
        if(!assets->gold)throw std::runtime_error("Native Gold options check requires Gold");
        auto need=[](bool value,const char *why){if(!value)throw std::runtime_error(why);};
        auto stateHash=[&]{auto bytes=game.save();std::array<unsigned char,32> digest{};crypto_hash_sha256(digest.data(),bytes.data(),bytes.size());char hex[65];sodium_bin2hex(hex,sizeof(hex),digest.data(),digest.size());return std::string(hex);};
        if(coldRead){
            std::ifstream optionsFile(output/"Expected_Options.txt");std::string text((std::istreambuf_iterator<char>(optionsFile)),{});
            need(game.goldOptions()==alpha::GoldOptions::decode(text),"Gold options did not survive a cold frontend process");
            game.machine().drawing=false;
            for(unsigned f=0;f<610;++f)need(advance({f>=360&&f<363?0x400u:0,0},false),"Gold record cold boot failed");
            std::ifstream recordFile(output/"Expected_Records.dat",std::ios::binary);std::vector<uint8_t> recordBytes((std::istreambuf_iterator<char>(recordFile)),{});
            const auto expectedRecords=alpha::GameRecords::decode(recordBytes,assets->identity,false,true);
            need(recordsInstalled&&alpha::GameRecords::capture(game.machine(),false,true)==expectedRecords,"Gold automatic records did not survive a cold frontend process");
            std::ifstream hashFile(output/"Expected_State.sha256");std::string expected;hashFile>>expected;
            loadState();need(stateHash()==expected,"Gold state file did not survive a cold frontend process");
            std::cout<<"GOLD_NATIVE_OPTIONS_COLD options_exact=true records_exact=true complete_state_exact=true separate_process=true\n";return;
        }
        launched=true;menu.close(true);lastTickPads={};blockActionButtons=false;game.machine().drawing=false;
        for(unsigned f=0;f<610;++f){
            const uint64_t pad=f>=360&&f<363?0x400:f>=410&&f<573&&(f-410)%40<3?1:0;
            need(advance({pad,0},false),"Original controller route stopped before OPTION");
        }
        need(game.machine().Read16(0xff8000)==4&&game.machine().Read8(assets->modeCursor())==5,"Original title navigation did not reach OPTION");
        const auto title=game.save();const auto frame=game.machine().frame;
        need(!advance({0x10,0},false)&&menu.is_open()&&menu.page()=="options","Native OPTION did not open the options page");
        need(game.save()==title&&game.machine().frame==frame,"Opening OPTION advanced or changed the game");
        game.machine().drawing=true;
        auto snap=[&](const char *name){render();auto surface=SDL_RenderReadPixels(renderer,nullptr);if(!surface)throw std::runtime_error(SDL_GetError());auto path=output/name;bool ok=SDL_SaveBMP(surface,path.string().c_str());SDL_DestroySurface(surface);need(ok,"Native options picture failed");};
        std::filesystem::create_directories(output);snap("Gold_Native_Options.bmp");
        menu.select(2);menu.key(Key::Accept);need(menu.page()=="rules","Native OPTION game-rules route failed");
        auto changed=game.goldOptions();changed.values[0]=(changed.values[0]+1)%(alpha::GoldOptions::maximum[0]+1);
        menu.select(0);menu.key(Key::Right);need(game.goldOptions()==changed,"Native OPTION difficulty adjustment failed");
        snap("Gold_Native_Game_Options.bmp");
        // Native selection/import receives the saved values when a mode starts.
        menu.close(true);lastTickPads={};need(advance({},false),"Gold title resume failed");
        need(advance({2,0},false),"Gold previous-mode navigation failed");need(advance({},false),"Gold neutral failed");
        need(game.machine().Read8(assets->modeCursor())==4,"Gold TRAINING selection failed");
        for(unsigned f=0;f<120;++f)need(advance({f<3?0x10u:0,0},false),"Gold mode launch failed");
        need(game.machine().Read8(alpha::GoldOptions::addresses[0])==changed.values[0],"Gold native difficulty import differs");
        need(recordsInstalled&&records.has_value(),"Gold automatic record storage was not initialized");
        auto changedRecords=alpha::GameRecords::capture(game.machine(),false,true);changedRecords.bytes[0]^=0x10;
        changedRecords.restore(game.machine());updateRecords();
        {const auto bytes=changedRecords.encode(assets->identity);std::ofstream recordFile(output/"Expected_Records.dat",std::ios::binary);recordFile.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());}
        saveState();
        {std::ofstream optionsFile(output/"Expected_Options.txt");optionsFile<<changed.encode();std::ofstream hashFile(output/"Expected_State.sha256");hashFile<<stateHash()<<'\n';}
        need(game.machine().cpu.interpreted==0&&game.machine().soundCpu.interpreted==0,"Gold options check interpreted code");
        std::cout<<"GOLD_NATIVE_OPTIONS original_title_controller_route=true opening_preserves_state=true difficulty_file_written=true native_import_exact=true state_file_written=true cold_process_check_pending=true interpreted=0/0\n";
    }
    void checkNativeAlpha2Options(const std::filesystem::path &output,bool coldRead=false){
        if(!assets->alpha2)throw std::runtime_error("Native Alpha2 options check requires Alpha2");
        auto need=[](bool value,const char *why){if(!value)throw std::runtime_error(why);};
        auto stateHash=[&]{auto bytes=game.save();std::array<unsigned char,32> digest{};crypto_hash_sha256(digest.data(),bytes.data(),bytes.size());char hex[65];sodium_bin2hex(hex,sizeof(hex),digest.data(),digest.size());return std::string(hex);};
        if(coldRead){
            std::ifstream optionsFile(output/"Expected_Options.txt");std::string text((std::istreambuf_iterator<char>(optionsFile)),{});
            need(game.alpha2Options()==alpha::Alpha2Options::decode(text),"Alpha2 options did not survive a cold frontend process");
            game.machine().drawing=false;
            for(unsigned f=0;f<610;++f)need(advance({f>=360&&f<363?0x400u:0,0},false),"Alpha2 record cold boot failed");
            std::ifstream recordFile(output/"Expected_Records.dat",std::ios::binary);std::vector<uint8_t> recordBytes((std::istreambuf_iterator<char>(recordFile)),{});
            const auto expectedRecords=alpha::GameRecords::decode(recordBytes,assets->identity,false,true);
            need(recordsInstalled&&alpha::GameRecords::capture(game.machine(),false,true)==expectedRecords,"Alpha2 automatic records did not survive a cold frontend process");
            std::ifstream hashFile(output/"Expected_State.sha256");std::string expected;hashFile>>expected;
            loadState();need(stateHash()==expected,"Alpha2 state file did not survive a cold frontend process");
            std::cout<<"ALPHA2_NATIVE_OPTIONS_COLD options_exact=true records_exact=true complete_state_exact=true separate_process=true\n";return;
        }
        launched=true;menu.close(true);lastTickPads={};blockActionButtons=false;game.machine().drawing=false;
        for(unsigned f=0;f<610;++f){
            const uint64_t pad=f>=360&&f<363?0x400:f>=410&&f<573&&(f-410)%40<3?1:0;
            need(advance({pad,0},false),"Original controller route stopped before OPTION");
        }
        need(game.machine().Read16(0xff8000)==4&&game.machine().Read8(assets->modeCursor())==5,"Original title navigation did not reach OPTION");
        const auto title=game.save();const auto frame=game.machine().frame;
        need(!advance({0x10,0},false)&&menu.is_open()&&menu.page()=="options","Native OPTION did not open the options page");
        need(game.save()==title&&game.machine().frame==frame,"Opening OPTION advanced or changed the game");
        game.machine().drawing=true;
        auto snap=[&](const char *name){render();auto surface=SDL_RenderReadPixels(renderer,nullptr);if(!surface)throw std::runtime_error(SDL_GetError());auto path=output/name;bool ok=SDL_SaveBMP(surface,path.string().c_str());SDL_DestroySurface(surface);need(ok,"Native options picture failed");};
        std::filesystem::create_directories(output);snap("Alpha2_Native_Options.bmp");
        menu.select(2);menu.key(Key::Accept);need(menu.page()=="rules","Native OPTION game-rules route failed");
        const auto beforeOptions=game.alpha2Options();const auto beforeState=game.save();
        auto readOptions=[&]{std::ifstream file(gameFile("-options.ini"));std::string text((std::istreambuf_iterator<char>(file)),{});return alpha::Alpha2Options::decode(text);};
        for(unsigned i=0;i<8;++i){menu.open(true,"rules");menu.select(i);menu.key(Key::Right);need(readOptions()==game.alpha2Options(),"Alpha2 option file differs");menu.key(Key::Left);need(game.alpha2Options()==beforeOptions,"Alpha2 scalar inverse differs");}
        for(unsigned i=0;i<15;++i){menu.open(true,"extras");menu.select(i);menu.key(Key::Right);auto expected=beforeOptions;expected.extra[i<8?0:1]^=1u<<(i<8?i:i-8);need(game.alpha2Options()==expected&&readOptions()==expected,"Alpha2 extra option field differs");menu.key(Key::Accept);need(game.alpha2Options()==beforeOptions,"Alpha2 extra inverse differs");}
        need(game.save()==beforeState,"Alpha2 option reversal changed active state");menu.open(true,"extras");menu.select(14);menu.key(Key::Right);menu.open(true,"rules");
        auto changed=game.alpha2Options();changed.values[0]=(changed.values[0]+1)%(alpha::Alpha2Options::maximum[0]+1);
        menu.select(0);menu.key(Key::Right);need(game.alpha2Options()==changed,"Native OPTION difficulty adjustment failed");
        snap("Alpha2_Native_Game_Options.bmp");
        // Native selection/import receives the saved values when a mode starts.
        menu.close(true);lastTickPads={};need(advance({},false),"Alpha2 title resume failed");
        need(advance({2,0},false),"Alpha2 previous-mode navigation failed");need(advance({},false),"Alpha2 neutral failed");
        need(game.machine().Read8(assets->modeCursor())==4,"Alpha2 TRAINING selection failed");
        for(unsigned f=0;f<120;++f)need(advance({f<3?0x10u:0,0},false),"Alpha2 mode launch failed");
        need(game.machine().Read8(alpha::Alpha2Options::addresses[0])==changed.values[0],"Alpha2 native difficulty import differs");
        need(recordsInstalled&&records.has_value(),"Alpha2 automatic record storage was not initialized");
        auto changedRecords=alpha::GameRecords::capture(game.machine(),false,true);changedRecords.bytes[0]^=0x10;
        changedRecords.restore(game.machine());updateRecords();
        {const auto bytes=changedRecords.encode(assets->identity);std::ofstream recordFile(output/"Expected_Records.dat",std::ios::binary);recordFile.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());}
        need((game.machine().Read8(0xff5757)&0x40)!=0,"Alpha2 fifteenth extra did not reach native flags");
        saveState();
        {std::ofstream optionsFile(output/"Expected_Options.txt");optionsFile<<changed.encode();std::ofstream hashFile(output/"Expected_State.sha256");hashFile<<stateHash()<<'\n';}
        need(game.machine().cpu.interpreted==0&&game.machine().soundCpu.interpreted==0,"Alpha2 options check interpreted code");
        std::cout<<"ALPHA2_NATIVE_OPTIONS original_title_controller_route=true opening_preserves_state=true difficulty_file_written=true native_import_exact=true state_file_written=true cold_process_check_pending=true interpreted=0/0\n";
    }
    void checkOriginalAlpha2Options176(const std::filesystem::path& output,bool coldRead=false){
        using namespace alpha::native_options;
        if(!assets->alpha2)throw std::runtime_error("Original Alpha2 options check requires Alpha2");
        auto need=[](bool ok,const char* why){if(!ok)throw std::runtime_error(why);};
        auto read=[](const std::filesystem::path& p){std::ifstream f(p,std::ios::binary);if(!f)throw std::runtime_error("Missing Alpha2 persisted fixture");return std::vector<uint8_t>{std::istreambuf_iterator<char>(f),{}};};
        std::filesystem::create_directories(output);
        auto tick=[&](uint64_t p1=0,uint64_t p2=0){need(advance({p1,p2},false),"Original Alpha2 input stopped");};
        auto idle=[&](unsigned n=30){while(n--)tick();};
        auto press=[&](uint64_t p1,uint64_t p2=0){tick(p1,p2);tick();};
        auto snap=[&](const char* name){render();auto* surface=SDL_RenderReadPixels(renderer,nullptr);need(surface,"Alpha2 native menu capture failed");const bool ok=SDL_SaveBMP(surface,(output/name).string().c_str());SDL_DestroySurface(surface);need(ok,"Alpha2 native menu picture write failed");};
        if(coldRead){
            const auto expected=decodeOriginalSave(read(output/"Alpha2_Expected_Native_Save.dat"));
            need(originalSaveImage==expected&&game.alpha2Options()==alpha2SettingsFromImage(expected),"Alpha2 complete native image/settings did not survive a separate process");
            OriginalGoldMenu colors(originalMenuResources->module,originalMenuResources->elf,expected,originalMenuResources->resident,&alpha2MenuDefinition());
            const auto palettes=colors.gamePaletteImage();for(unsigned n=0;n<palettes.size();++n)need(game.machine().Read8(0x1ca740+n)==palettes[n],"Alpha2 saved color did not survive a separate process");
            need(originalMono==(expected[6]==0)&&audio&&std::abs(SDL_GetAudioStreamGain(audio)-float(unsigned(expected[7])*127/15)/127)<0.000001f,"Alpha2 sound mode/volume did not survive a separate process");
            const auto projection=nativeDisplay();
            need(projection.firstCircuitAlpha==(16-expected[2])*8&&projection.linear==bool(expected[3])&&projection.sceneWidth==640u*expected[4]/100&&projection.sceneHeight==448u*expected[5]/100,"Alpha2 display renderer settings did not survive a separate process");
            launched=true;menu.close(true);game.machine().drawing=false;idle(610);
            need(recordsInstalled&&alpha::GameRecords::capture(game.machine(),false,true)==originalGoldRecords(),"Alpha2 cold records were not installed in native RAM");
            for(unsigned i=0;i<8;++i)need(game.machine().Read8((0xff5732u+i)^1u)==game.alpha2Options().secret[i],"Alpha2 cold initialization lost native Secret grid");
            const auto disk=read(originalSavePath());saveBinary(gameFile(".state"),read(output/"Alpha2_Color_Menu_File.state"));loadState();
            need(bool(originalMenu)&&game.save()==read(output/"Alpha2_Color_Menu_Game.bin")&&originalFileState()==read(output/"Alpha2_Color_Menu_App.bin"),"Alpha2 cold native-menu state differs");
            press(1);need(game.save()==read(output/"Alpha2_Color_Menu_After_Game.bin")&&originalFileState()==read(output/"Alpha2_Color_Menu_After_App.bin"),"Alpha2 cold original-menu next input differs");
            need(read(originalSavePath())==disk,"Alpha2 local menu load changed persisted preferences");snap("Alpha2_Original_Color_Cold_State.bmp");
            std::cout<<"ALPHA2_ORIGINAL_OPTIONS_COLD original_sound_display_exact=true complete_native_image_exact=true own_settings_records_secret_palette_exact=true native_menu_file_exact=true next_input_exact=true disk_unchanged=true separate_process=true\n";return;
        }
        launched=true;menu.close(true);lastTickPads={};blockActionButtons=false;game.machine().drawing=false;
        auto titleOption=[&]{
            for(unsigned f=0;f<610;++f)tick(f>=360&&f<363?0x400:f>=410&&f<573&&(f-410)%40<3?1:0);
            need(game.machine().Read16(0xff8000)==4&&game.machine().Read8(assets->modeCursor())==5,"Alpha2 original title controller navigation did not reach OPTION");
            press(0x10);for(unsigned n=0;n<120&&!originalMenu;++n)tick();
            need(bool(originalMenu)&&!menu.is_open(),"Alpha2 title OPTION did not start its original native task");idle();
        };
        auto root=[&]{for(unsigned n=0;n<4&&originalMenu->state()[1]!=0;++n){press(0x100);idle();}need(originalMenu->state()[1]==0,"Alpha2 original cancel did not return to root");};
        auto open=[&](unsigned route){root();for(unsigned n=0;n<10&&originalMenu->state()[4]!=route;++n)press(4);need(originalMenu->state()[4]==route,"Alpha2 original root navigation failed");press(0x80);idle();};
        unsigned files=0,rejectedFiles=0;
        auto fileState=[&](const char* page){
            const auto beforeGame=game.save(),beforeApp=originalFileState(),disk=std::filesystem::exists(originalSavePath())?read(originalSavePath()):std::vector<uint8_t>{};
            saveState();const auto file=read(gameFile(".state"));press(1);loadState();menu.close(true);
            need(game.save()==beforeGame&&originalFileState()==beforeApp,"Alpha2 native menu file restoration differs");
            auto bad=file;bad.back()^=1;saveBinary(gameFile(".state"),bad);bool rejected=false;try{loadState();}catch(const std::exception&){rejected=true;}
            need(rejected&&game.save()==beforeGame&&originalFileState()==beforeApp,"Alpha2 malformed native menu file changed active state");
            saveBinary(gameFile(".state"),file);if(!disk.empty())need(read(originalSavePath())==disk,"Alpha2 local file restoration wrote preferences");
            ++files;++rejectedFiles;std::cout<<"ALPHA2_NATIVE_MENU_FILE page="<<page<<" exact_restore=true malformed_transactional=true\n";
        };
        titleOption();need(originalMenu->texts.size()==10,"Alpha2 all-access root is incomplete");snap("Alpha2_Original_Options_Root.bmp");
        open(0);const auto oldDifficulty=alpha2SettingsFromImage(originalMenu->saveImage()).values[0];press(1);
        need(alpha2SettingsFromImage(originalMenu->saveImage()).values[0]==(oldDifficulty+1)%8,"Alpha2 native difficulty changed the wrong field");snap("Alpha2_Original_Game_Options.bmp");fileState("Game");
        open(1);const auto p1=originalMenu->saveImage()[0x80],p2=originalMenu->saveImage()[0x88];
        for(unsigned n=0;n<(16+18-p1)%18;++n)press(1);for(unsigned n=0;n<(17+18-p2)%18;++n)press(0,1);
        press(0x800);press(0,0x800);
        need(originalMenu->saveImage()[0x80]==16&&originalMenu->saveImage()[0x88]==17&&originalMenu->saveImage()[0xc0]==1&&originalMenu->saveImage()[0xc1]==1,"Alpha2 native profile7 assignments/rapid differ");
        for(unsigned row=0;row<8;++row)press(4,4);press(1,1);
        need(originalMenu->saveImage()[0xae]==1&&originalMenu->saveImage()[0xaf]==1&&originalControls->vibrationOffset()==0xae,"Alpha2 native profile7 vibration fields differ");
        snap("Alpha2_Original_Controllers.bmp");fileState("Controllers");
        open(2);if(!originalMenu->saveImage()[6])press(1);press(4);press(2);need(originalMenu->saveImage()[7]==14&&originalMenu->saveImage()[8]==14,"Alpha2 original Volume control differs");
        press(4);press(1);
        std::vector<int16_t> samples;audioProbe=&samples;
        auto audioTick=[&](uint64_t pad=0){need(advance({pad,0},true),"Alpha2 Native Sound Option playback stopped");};
        audioTick(0x10);for(unsigned field=0;field<180;++field)audioTick();
        auto audible=[&]{return std::any_of(samples.begin(),samples.end(),[](int16_t value){return value!=0;});};
        auto stereoDifference=[&]{for(size_t at=0;at+1<samples.size();at+=2)if(samples[at]!=samples[at+1])return true;return false;};
        auto recordPcm=[&](const char* name){
            std::ofstream raw(output/(std::string(name)+".pcm"),std::ios::binary);
            raw.write(reinterpret_cast<const char*>(samples.data()),samples.size()*sizeof(int16_t));
            need(bool(raw),"Original sound PCM evidence write failed");
            const auto bounds=std::minmax_element(samples.begin(),samples.end());
            std::cout<<"NATIVE_SOUND_PCM phase="<<name<<" samples="<<samples.size()
                     <<" minimum="<<(samples.empty()?0:*bounds.first)<<" maximum="<<(samples.empty()?0:*bounds.second)<<'\n'<<std::flush;
        };
        recordPcm("Alpha2_Native_Stereo");
        need(audible(),"Alpha2 Original Sound Test did not produce native PCM");
        need(!originalMono&&stereoDifference(),"Original stereo playback has no independent channels");
        samples.clear();press(8);press(8);press(1);
        for(unsigned field=0;field<90;++field)audioTick();
        recordPcm("Alpha2_Native_Mono");
        need(originalMono&&audible()&&!stereoDifference(),"Original Mono did not fold actual output channels");
        press(4);for(unsigned level=0;level<15;++level)press(2);
        need(originalMenu->saveImage()[7]==0&&SDL_GetAudioStreamGain(audio)==0,"Native Volume zero did not mute the real stream");
        for(unsigned level=0;level<7;++level)press(1);
        need(originalMenu->saveImage()[7]==7&&std::abs(SDL_GetAudioStreamGain(audio)-float(7*127/15)/127)<0.000001f,"Native Volume gain differs from original service scale");
        press(4);audioTick(0x20);for(unsigned field=0;field<240;++field)audioTick();
        samples.clear();for(unsigned field=0;field<60;++field)audioTick();
        recordPcm("Alpha2_Native_Stop");
        std::vector<uint8_t> stoppedChip;cps2recomp::Archive stoppedState(stoppedChip,true);
        game.machine().qsound.Serialize(stoppedState);saveBinary(output/"Alpha2_Native_Stop_QSound.dat",stoppedChip);
        // The retained QSound fixed-point echo settles at a tiny constant DC
        // offset. Stop must silence all sixteen voices and leave no varying
        // signal; changing the accepted chip implementation to force zero is
        // outside this menu restoration.
        need(stoppedChip.size()>=4+16*16,"QSound diagnostic layout is incomplete");
        for(unsigned voice=0;voice<16;++voice)
            need(stoppedChip[4+voice*16+12]==0&&stoppedChip[4+voice*16+13]==0,
                 "Alpha2 Original Sound Test Stop left a QSound voice active");
        need(!samples.empty(),"Alpha2 Original Sound Test Stop produced no evidence");
        for(size_t at=0;at<samples.size();++at)
            need(samples[at]==samples[at%2]&&std::abs(int(samples[at]))<=4,
                 "Alpha2 Original Sound Test Stop left a varying or excessive residual signal");
        audioProbe=nullptr;if(audio)SDL_ClearAudioStream(audio);
        snap("Alpha2_Original_Sound.bmp");fileState("Sound");
        open(3);
        for(unsigned step=0;step<3;++step)press(1);
        press(4);press(2);press(2);press(4);press(2);press(4);press(2);
        press(4);for(unsigned step=0;step<8;++step)press(1);press(4);press(1);
        const std::array<uint8_t,6> displayExpected{3,254,8,1,99,99};
        need(originalDisplayFields(originalMenu->saveImage())==displayExpected,"Alpha2 original Display controls changed unexpected fields");
        const auto projection=nativeDisplay();
        need(projection.firstCircuitAlpha==64&&projection.linear&&projection.sceneWidth==633&&projection.sceneHeight==443
             &&std::abs(projection.offsetX-9.0/2560)<1e-12&&std::abs(projection.offsetY+2.0/448)<1e-12,"Alpha2 Display controls did not reach renderer math");
        const auto beforeDisplay=game.save();snap("Alpha2_Original_Display.bmp");
        need(game.save()==beforeDisplay,"Alpha2 Display rendering changed native simulation");fileState("Display");
        open(5);press(4);press(4);press(0x80);idle();press(0x80);idle();press(1);press(0x80);idle();
        need(alpha2SettingsFromImage(originalMenu->saveImage()).secret[0]==3,"Alpha2 original Secret CUSTOMIZE flags0/1 differ");snap("Alpha2_Original_Secret_Customize.bmp");fileState("Secret");
        open(6);const auto oldExtra=alpha2SettingsFromImage(originalMenu->saveImage()).extra[0];press(1);
        need(alpha2SettingsFromImage(originalMenu->saveImage()).extra[0]==(oldExtra^1),"Alpha2 original Extra flag differs");snap("Alpha2_Original_Extra.bmp");fileState("Extra");
        open(7);need(originalMenu->colorPreviewData().active,"Alpha2 original Color Edit task did not run");
        const auto before=originalMenu->colorPreviewData();const unsigned oldColor=before.palette[0]|unsigned(before.palette[1])<<8;
        press(4);press(4);press(1);const unsigned edited=originalMenu->colorPreviewData().palette[0]|unsigned(originalMenu->colorPreviewData().palette[1])<<8;
        need(edited!=oldColor,"Alpha2 original Color Edit did not change RGB");snap("Alpha2_Original_Color_Edit.bmp");fileState("Color");root();
        need((originalMenu->saveImage()[0x21a0]|unsigned(originalMenu->saveImage()[0x21a1])<<8)==(edited&0xfff),"Alpha2 Color Exit did not commit its own saved palette");
        open(4);press(4);press(0x80);idle();need(originalMenu->storageStatus=="SAVE COMPLETE","Alpha2 original SAVE did not finish");
        press(4);press(1);idle();need(originalMenu->saveImage()[9]==1&&readOriginalSave()[9]==1,"Alpha2 original AUTO SAVE ON setup failed");snap("Alpha2_Original_Save_Load.bmp");fileState("SaveLoad");
        root();const auto expected=alpha2SettingsFromImage(originalMenu->saveImage());open(8);for(unsigned n=0;n<180&&originalMenu;++n)tick();
        need(!originalMenu&&game.alpha2Options()==expected,"Alpha2 original Exit lost native settings");idle(30);
        for(unsigned i=0;i<8;++i)need(game.machine().Read8((0xff5732u+i)^1u)==expected.secret[i],"Alpha2 original Exit lost native Secret RAM");
        need(game.machine().Read16(0xff8000)==4&&game.machine().Read8(assets->modeCursor())==5,"Alpha2 original Exit did not return to the title menu");
        press(2);idle(2);need(game.machine().Read8(assets->modeCursor())==4,"Alpha2 title Training navigation failed");
        for(unsigned n=0;n<120;++n)tick(n<3?0x10:0);
        need(game.machine().Read16(0xff8000)==2,"Alpha2 fixed title confirmation did not enter the native game with a remapped punch");
        need(game.machine().Read8(alpha::Alpha2Options::addresses[0])==expected.values[0],"Alpha2 native Training initialization lost difficulty");
        for(unsigned i=0;i<8;++i)need(game.machine().Read8((0xff5732u+i)^1u)==expected.secret[i],"Alpha2 mode initialization lost Secret grid");
        tick(0x10);const auto rapid1=game.machine().players[0];tick(0x10);const auto rapid2=game.machine().players[0];need((rapid1==0&&rapid2==0x120)||(rapid1==0x120&&rapid2==0),"Alpha2 mapped rapid fields differ");
        auto changed=alpha::GameRecords::capture(game.machine(),false,true);changed.bytes[0]^=0x20;changed.restore(game.machine());updateRecords();need(originalGoldRecords()==changed&&alpha2RecordsFromImage(readOriginalSave())==alpha2RecordsFromImage(originalSaveImage),"Alpha2 native AUTO SAVE lost its own records");
        checkOriginalAlpha2Storage176(output);
        saveBinary(output/"Alpha2_Expected_Native_Save.dat",encodeOriginalSave(originalSaveImage));
        resetGame();launched=true;menu.close(true);lastTickPads={};blockActionButtons=false;game.machine().drawing=false;titleOption();open(7);
        saveState();saveBinary(output/"Alpha2_Color_Menu_File.state",read(gameFile(".state")));saveBinary(output/"Alpha2_Color_Menu_Game.bin",game.save());saveBinary(output/"Alpha2_Color_Menu_App.bin",originalFileState());
        press(1);saveBinary(output/"Alpha2_Color_Menu_After_Game.bin",game.save());saveBinary(output/"Alpha2_Color_Menu_After_App.bin",originalFileState());
        need(!game.machine().cpu.interpreted&&!game.machine().soundCpu.interpreted,"Alpha2 native menu test interpreted code");
        std::cout<<"ALPHA2_ORIGINAL_OPTIONS_PASS native_sound_PCM_mono_stereo_gain_stop=true native_display_renderer_exact=true original_title_controller_route=true original_native_tasks=true all_access=true own_settings_secret_extra_controller_palette=true native_save_auto_records=true file_menu_pages="<<files<<" invalid_files_transactional="<<rejectedFiles<<" original_exit_training=true cold_process_pending=true interpreted=0/0 private_diagnostic=true windows_runtime_verified=false\n";
    }
    void checkOriginalZero2AlphaStorage178(const std::filesystem::path &output){
        auto need=[](bool value,const char* why){if(!value)throw std::runtime_error(why);};
        auto raw=[](const std::filesystem::path& path){std::ifstream f(path,std::ios::binary);return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)),{});};
        const auto core=game.save(),initial=readOriginalSave();
        auto legacy=originalGoldRecords();legacy.bytes[0]^=0x40;
        const auto legacyBytes=legacy.encode(assets->identity);
        auto legacyOptions=game.zero2alphaOptions();legacyOptions.values[0]^=1;
        saveBinary(gameFile("-records.dat"),legacyBytes);
        const auto text=legacyOptions.encode();saveBinary(gameFile("-options.ini"),{text.begin(),text.end()});
        auto preserved=originalSavePath();preserved+=".storage178-preserved";
        need(!std::filesystem::exists(preserved),"Storage diagnostic backup already exists");
        std::filesystem::rename(originalSavePath(),preserved);
        loadGamePreferences();
        need(records==legacy&&game.zero2alphaOptions()==legacyOptions&&!std::filesystem::exists(originalSavePath()),
             "Legacy Zero2Alpha migration changed disk or lost options/records");
        std::filesystem::rename(preserved,originalSavePath());loadGamePreferences();
        need(records==originalGoldRecords()&&records!=legacy&&game.zero2alphaOptions()==alpha::native_options::zero2alphaSettingsFromImage(initial),
             "Canonical native Zero2Alpha image did not supersede legacy files");
        const auto canonical=raw(originalSavePath());auto corrupt=canonical;corrupt[48]^=1;
        saveBinary(originalSavePath(),corrupt);loadGamePreferences();
        need(records==legacy&&raw(originalSavePath())==corrupt,"Corrupt native startup changed disk or lost legacy fallback");
        saveBinary(originalSavePath(),canonical);loadGamePreferences();game.load(core);
        recordsInstalled=false;updateRecords();
        need(recordsInstalled&&alpha::GameRecords::capture(game.machine(),false,true)==originalGoldRecords(),
             "Canonical Zero2Alpha records were not installed in native game memory");
        originalSaveImage[9]=0;
        auto off=*records;off.bytes[1]^=0x20;off.restore(game.machine());updateRecords();
        need(records==off&&originalGoldRecords()==off&&raw(originalSavePath())==canonical,
             "AUTO SAVE OFF wrote disk or lost working records");
        saveState();auto changed=off;changed.bytes[2]^=0x10;changed.restore(game.machine());loadState();updateRecords();
        need(records==off&&raw(originalSavePath())==canonical,"Loading a local state triggered record IO");
        auto boot=alpha::native_options::decodeOriginalAppState(originalFileState());boot.recordsInstalled=false;
        saveBinary(gameFile(".state"),alpha::EncodeStateWithFrame(game.save(),originalFrame(),wideFrame(),alpha::native_options::encodeOriginalAppState(boot)));
        records=legacy;loadState();
        need(!recordsInstalled&&records==off,"Pre-initialization local state retained records from a later session");
        updateRecords();
        need(recordsInstalled&&records==off&&raw(originalSavePath())==canonical,"Restoring pending record initialization performed IO");
        // A record-only write after an older state must preserve current disk
        // display/audio/other-title data, even when its RAM image differs.
        auto current=initial;current[9]=1;current[0]=current[0]==16?15:current[0]+1;current[0x100]^=0x80;
        writeOriginalSave(current);originalSaveImage[9]=1;
        auto on=off;on.bytes[2]^=0x10;on.restore(game.machine());updateRecords();
        auto expected=current;alpha::native_options::writeZero2AlphaRecords(expected,on.bytes);
        need(readOriginalSave()==expected&&records==on,"AUTO SAVE ON changed unrelated disk bytes or lost native records");
        const auto oldBytes=raw(originalSavePath());std::filesystem::rename(originalSavePath(),preserved);
        std::filesystem::create_directory(originalSavePath());
        auto failed=on;failed.bytes[3]^=8;failed.restore(game.machine());
        bool rejected=false;try{updateRecords();}catch(const std::exception&){rejected=true;}
        need(rejected&&records==failed&&originalGoldRecords()==failed&&raw(preserved)==oldBytes,
             "Failed automatic Zero2Alpha save lost working records or changed prior disk bytes");
        std::filesystem::remove(originalSavePath());std::filesystem::rename(preserved,originalSavePath());
        // Explicit original SAVE retries the full current runtime image.
        auto native=makeOriginalOptions(originalSaveImage);need(native->storage(false,originalSaveImage),"Explicit native retry was rejected");
        need(readOriginalSave()==originalSaveImage,"Explicit native retry failed to save working records");
        // Failed LOAD is transactional in the actual file backend.
        auto bad=raw(originalSavePath());bad[48]^=1;saveBinary(originalSavePath(),bad);
        auto candidate=originalSaveImage;
        need(!native->storage(true,candidate)&&candidate==originalSaveImage&&raw(originalSavePath())==bad,
             "Failed native LOAD changed active image or corrupt disk fixture");
        writeOriginalSave(originalSaveImage);
        candidate.assign(candidate.size(),0);
        need(native->storage(true,candidate)&&candidate==originalSaveImage,"Native LOAD did not import the complete image");
        need(raw(gameFile("-records.dat"))==legacyBytes&&raw(gameFile("-options.ini"))==std::vector<uint8_t>(text.begin(),text.end()),
             "Native persistence changed retained legacy recovery files");
        saveBinary(output/"Expected_Native_Records.dat",failed.encode(assets->identity));
        std::cout<<"ZERO2ALPHA_NATIVE_STORAGE legacy_migration=true canonical_priority=true corrupt_startup_preserved=true native_records_install=true auto_off_no_io=true auto_on_record_only=true local_state_no_io=true pending_initialization_state_exact=true failed_save_retains_ram_and_disk=true explicit_retry=true load_transactional=true legacy_files_unchanged=true cold_records_pending=true\n";
    }
    void checkOriginalZero2AlphaOptions178(const std::filesystem::path& output,bool coldRead=false){
        using namespace alpha::native_options;
        if(!assets->zero2alpha)throw std::runtime_error("Original Zero2Alpha options check requires Zero2Alpha");
        auto need=[](bool ok,const char* why){if(!ok)throw std::runtime_error(why);};
        auto read=[](const std::filesystem::path& p){std::ifstream f(p,std::ios::binary);if(!f)throw std::runtime_error("Missing Zero2Alpha persisted fixture");return std::vector<uint8_t>{std::istreambuf_iterator<char>(f),{}};};
        std::filesystem::create_directories(output);
        auto tick=[&](uint64_t p1=0,uint64_t p2=0){need(advance({p1,p2},false),"Original Zero2Alpha input stopped");};
        auto idle=[&](unsigned n=30){while(n--)tick();};
        auto press=[&](uint64_t p1,uint64_t p2=0){tick(p1,p2);tick();};
        auto snap=[&](const char* name){render();auto* surface=SDL_RenderReadPixels(renderer,nullptr);need(surface,"Zero2Alpha native menu capture failed");const bool ok=SDL_SaveBMP(surface,(output/name).string().c_str());SDL_DestroySurface(surface);need(ok,"Zero2Alpha native menu picture write failed");};
        if(coldRead){
            const auto expected=decodeOriginalSave(read(output/"Zero2Alpha_Expected_Native_Save.dat"));
            need(originalSaveImage==expected&&game.zero2alphaOptions()==zero2alphaSettingsFromImage(expected),"Zero2Alpha complete native image/settings did not survive a separate process");
            OriginalGoldMenu colors(originalMenuResources->module,originalMenuResources->elf,expected,originalMenuResources->resident,&zero2alphaMenuDefinition());
            const auto palettes=colors.gamePaletteImage();for(unsigned n=0;n<palettes.size();++n)need(game.machine().Read8(0x1f6290+n)==palettes[n],"Zero2Alpha saved color did not survive a separate process");
            need(originalMono==(expected[6]==0)&&audio&&std::abs(SDL_GetAudioStreamGain(audio)-float(unsigned(expected[7])*127/15)/127)<0.000001f,"Zero2Alpha sound mode/volume did not survive a separate process");
            const auto projection=nativeDisplay();
            need(projection.firstCircuitAlpha==(16-expected[2])*8&&projection.linear==bool(expected[3])&&projection.sceneWidth==640u*expected[4]/100&&projection.sceneHeight==448u*expected[5]/100,"Zero2Alpha display renderer settings did not survive a separate process");
            launched=true;menu.close(true);game.machine().drawing=false;idle(610);
            need(recordsInstalled&&alpha::GameRecords::capture(game.machine(),false,true)==originalGoldRecords(),"Zero2Alpha cold records were not installed in native RAM");
            for(unsigned i=0;i<8;++i)need(game.machine().Read8((0xff5732u+i)^1u)==game.zero2alphaOptions().secret[i],"Zero2Alpha cold initialization lost native Secret grid");
            const auto disk=read(originalSavePath());saveBinary(gameFile(".state"),read(output/"Zero2Alpha_Color_Menu_File.state"));loadState();
            need(bool(originalMenu)&&game.save()==read(output/"Zero2Alpha_Color_Menu_Game.bin")&&originalFileState()==read(output/"Zero2Alpha_Color_Menu_App.bin"),"Zero2Alpha cold native-menu state differs");
            press(1);need(game.save()==read(output/"Zero2Alpha_Color_Menu_After_Game.bin")&&originalFileState()==read(output/"Zero2Alpha_Color_Menu_After_App.bin"),"Zero2Alpha cold original-menu next input differs");
            need(read(originalSavePath())==disk,"Zero2Alpha local menu load changed persisted preferences");snap("Zero2Alpha_Original_Color_Cold_State.bmp");
            std::cout<<"ZERO2ALPHA_ORIGINAL_OPTIONS_COLD original_sound_display_exact=true complete_native_image_exact=true own_settings_records_secret_palette_exact=true native_menu_file_exact=true next_input_exact=true disk_unchanged=true separate_process=true\n";return;
        }
        launched=true;menu.close(true);lastTickPads={};blockActionButtons=false;game.machine().drawing=false;
        auto titleOption=[&]{
            for(unsigned f=0;f<610;++f)tick(f>=360&&f<363?0x400:f>=410&&f<573&&(f-410)%40<3?1:0);
            need(game.machine().Read16(0xff8000)==4&&game.machine().Read8(assets->modeCursor())==5,"Zero2Alpha original title controller navigation did not reach OPTION");
            press(0x10);for(unsigned n=0;n<120&&!originalMenu;++n)tick();
            need(bool(originalMenu)&&!menu.is_open(),"Zero2Alpha title OPTION did not start its original native task");idle();
        };
        auto root=[&]{for(unsigned n=0;n<4&&originalMenu->state()[1]!=0;++n){press(0x100);idle();}need(originalMenu->state()[1]==0,"Zero2Alpha original cancel did not return to root");};
        auto open=[&](unsigned route){root();for(unsigned n=0;n<10&&originalMenu->state()[4]!=route;++n)press(4);need(originalMenu->state()[4]==route,"Zero2Alpha original root navigation failed");press(0x80);idle();};
        unsigned files=0,rejectedFiles=0;
        auto fileState=[&](const char* page){
            const auto beforeGame=game.save(),beforeApp=originalFileState(),disk=std::filesystem::exists(originalSavePath())?read(originalSavePath()):std::vector<uint8_t>{};
            saveState();const auto file=read(gameFile(".state"));press(1);loadState();menu.close(true);
            need(game.save()==beforeGame&&originalFileState()==beforeApp,"Zero2Alpha native menu file restoration differs");
            auto bad=file;bad.back()^=1;saveBinary(gameFile(".state"),bad);bool rejected=false;try{loadState();}catch(const std::exception&){rejected=true;}
            need(rejected&&game.save()==beforeGame&&originalFileState()==beforeApp,"Zero2Alpha malformed native menu file changed active state");
            saveBinary(gameFile(".state"),file);if(!disk.empty())need(read(originalSavePath())==disk,"Zero2Alpha local file restoration wrote preferences");
            ++files;++rejectedFiles;std::cout<<"ZERO2ALPHA_NATIVE_MENU_FILE page="<<page<<" exact_restore=true malformed_transactional=true\n";
        };
        titleOption();need(originalMenu->texts.size()==10,"Zero2Alpha all-access root is incomplete");snap("Zero2Alpha_Original_Options_Root.bmp");
        open(0);const auto oldDifficulty=zero2alphaSettingsFromImage(originalMenu->saveImage()).values[0];press(1);
        need(zero2alphaSettingsFromImage(originalMenu->saveImage()).values[0]==(oldDifficulty+1)%8,"Zero2Alpha native difficulty changed the wrong field");snap("Zero2Alpha_Original_Game_Options.bmp");fileState("Game");
        open(1);const auto p1=originalMenu->saveImage()[0x40],p2=originalMenu->saveImage()[0x48];
        for(unsigned n=0;n<(16+18-p1)%18;++n)press(1);for(unsigned n=0;n<(17+18-p2)%18;++n)press(0,1);
        press(0x800);press(0,0x800);
        need(originalMenu->saveImage()[0x40]==16&&originalMenu->saveImage()[0x48]==17&&originalMenu->saveImage()[0xb8]==1&&originalMenu->saveImage()[0xb9]==1,"Zero2Alpha native profile3 assignments/rapid differ");
        for(unsigned row=0;row<8;++row)press(4,4);press(1,1);
        need(originalMenu->saveImage()[0xa6]==1&&originalMenu->saveImage()[0xa7]==1&&originalControls->vibrationOffset()==0xa6,"Zero2Alpha native profile3 vibration fields differ");
        snap("Zero2Alpha_Original_Controllers.bmp");fileState("Controllers");
        open(2);if(!originalMenu->saveImage()[6])press(1);press(4);press(2);need(originalMenu->saveImage()[7]==14&&originalMenu->saveImage()[8]==14,"Zero2Alpha original Volume control differs");
        press(4);press(1);
        std::vector<int16_t> samples;audioProbe=&samples;
        auto audioTick=[&](uint64_t pad=0){need(advance({pad,0},true),"Zero2Alpha Native Sound Option playback stopped");};
        audioTick(0x10);for(unsigned field=0;field<180;++field)audioTick();
        auto audible=[&]{return std::any_of(samples.begin(),samples.end(),[](int16_t value){return value!=0;});};
        auto stereoDifference=[&]{for(size_t at=0;at+1<samples.size();at+=2)if(samples[at]!=samples[at+1])return true;return false;};
        auto recordPcm=[&](const char* name){
            std::ofstream raw(output/(std::string(name)+".pcm"),std::ios::binary);
            raw.write(reinterpret_cast<const char*>(samples.data()),samples.size()*sizeof(int16_t));
            need(bool(raw),"Original sound PCM evidence write failed");
            const auto bounds=std::minmax_element(samples.begin(),samples.end());
            std::cout<<"NATIVE_SOUND_PCM phase="<<name<<" samples="<<samples.size()
                     <<" minimum="<<(samples.empty()?0:*bounds.first)<<" maximum="<<(samples.empty()?0:*bounds.second)<<'\n'<<std::flush;
        };
        recordPcm("Zero2Alpha_Native_Stereo");
        need(audible(),"Zero2Alpha Original Sound Test did not produce native PCM");
        need(!originalMono&&stereoDifference(),"Original stereo playback has no independent channels");
        samples.clear();press(8);press(8);press(1);
        for(unsigned field=0;field<90;++field)audioTick();
        recordPcm("Zero2Alpha_Native_Mono");
        need(originalMono&&audible()&&!stereoDifference(),"Original Mono did not fold actual output channels");
        press(4);for(unsigned level=0;level<15;++level)press(2);
        need(originalMenu->saveImage()[7]==0&&SDL_GetAudioStreamGain(audio)==0,"Native Volume zero did not mute the real stream");
        for(unsigned level=0;level<7;++level)press(1);
        need(originalMenu->saveImage()[7]==7&&std::abs(SDL_GetAudioStreamGain(audio)-float(7*127/15)/127)<0.000001f,"Native Volume gain differs from original service scale");
        press(4);audioTick(0x20);for(unsigned field=0;field<240;++field)audioTick();
        samples.clear();for(unsigned field=0;field<60;++field)audioTick();
        recordPcm("Zero2Alpha_Native_Stop");
        std::vector<uint8_t> stoppedChip;cps2recomp::Archive stoppedState(stoppedChip,true);
        game.machine().qsound.Serialize(stoppedState);saveBinary(output/"Zero2Alpha_Native_Stop_QSound.dat",stoppedChip);
        // The retained QSound fixed-point echo settles at a tiny constant DC
        // offset. Stop must silence all sixteen voices and leave no varying
        // signal; changing the accepted chip implementation to force zero is
        // outside this menu restoration.
        need(stoppedChip.size()>=4+16*16,"QSound diagnostic layout is incomplete");
        for(unsigned voice=0;voice<16;++voice)
            need(stoppedChip[4+voice*16+12]==0&&stoppedChip[4+voice*16+13]==0,
                 "Zero2Alpha Original Sound Test Stop left a QSound voice active");
        need(!samples.empty(),"Zero2Alpha Original Sound Test Stop produced no evidence");
        for(size_t at=0;at<samples.size();++at)
            need(samples[at]==samples[at%2]&&std::abs(int(samples[at]))<=4,
                 "Zero2Alpha Original Sound Test Stop left a varying or excessive residual signal");
        audioProbe=nullptr;if(audio)SDL_ClearAudioStream(audio);
        snap("Zero2Alpha_Original_Sound.bmp");fileState("Sound");
        open(3);
        for(unsigned step=0;step<3;++step)press(1);
        press(4);press(2);press(2);press(4);press(2);press(4);press(2);
        press(4);for(unsigned step=0;step<8;++step)press(1);press(4);press(1);
        const std::array<uint8_t,6> displayExpected{3,254,8,1,99,99};
        need(originalDisplayFields(originalMenu->saveImage())==displayExpected,"Zero2Alpha original Display controls changed unexpected fields");
        const auto projection=nativeDisplay();
        need(projection.firstCircuitAlpha==64&&projection.linear&&projection.sceneWidth==633&&projection.sceneHeight==443
             &&std::abs(projection.offsetX-9.0/2560)<1e-12&&std::abs(projection.offsetY+2.0/448)<1e-12,"Zero2Alpha Display controls did not reach renderer math");
        const auto beforeDisplay=game.save();snap("Zero2Alpha_Original_Display.bmp");
        need(game.save()==beforeDisplay,"Zero2Alpha Display rendering changed native simulation");fileState("Display");
        open(5);press(4);press(0x80);idle();press(0x80);idle();press(1);press(0x80);idle();
        need(zero2alphaSettingsFromImage(originalMenu->saveImage()).secret[0]==9,"Zero2Alpha original Secret CUSTOMIZE flags0/3 differ");snap("Zero2Alpha_Original_Secret_Customize.bmp");fileState("Secret");
        open(6);const auto oldExtra=zero2alphaSettingsFromImage(originalMenu->saveImage()).extra[0];press(1);
        need(zero2alphaSettingsFromImage(originalMenu->saveImage()).extra[0]==(oldExtra^1),"Zero2Alpha original Extra flag differs");snap("Zero2Alpha_Original_Extra.bmp");fileState("Extra");
        open(7);need(originalMenu->colorPreviewData().active,"Zero2Alpha original Color Edit task did not run");
        const auto before=originalMenu->colorPreviewData();const unsigned oldColor=before.palette[0]|unsigned(before.palette[1])<<8;
        press(4);press(4);press(1);const unsigned edited=originalMenu->colorPreviewData().palette[0]|unsigned(originalMenu->colorPreviewData().palette[1])<<8;
        need(edited!=oldColor,"Zero2Alpha original Color Edit did not change RGB");snap("Zero2Alpha_Original_Color_Edit.bmp");fileState("Color");root();
        need((originalMenu->saveImage()[0x2480]|unsigned(originalMenu->saveImage()[0x2481])<<8)==(edited&0xfff),"Zero2Alpha Color Exit did not commit its own saved palette");
        open(4);press(4);press(0x80);idle();need(originalMenu->storageStatus=="SAVE COMPLETE","Zero2Alpha original SAVE did not finish");
        press(4);press(1);idle();need(originalMenu->saveImage()[9]==1&&readOriginalSave()[9]==1,"Zero2Alpha original AUTO SAVE ON setup failed");snap("Zero2Alpha_Original_Save_Load.bmp");fileState("SaveLoad");
        root();const auto expected=zero2alphaSettingsFromImage(originalMenu->saveImage());open(8);for(unsigned n=0;n<180&&originalMenu;++n)tick();
        need(!originalMenu&&game.zero2alphaOptions()==expected,"Zero2Alpha original Exit lost native settings");idle(30);
        for(unsigned i=0;i<8;++i)need(game.machine().Read8((0xff5732u+i)^1u)==expected.secret[i],"Zero2Alpha original Exit lost native Secret RAM");
        need(game.machine().Read16(0xff8000)==4&&game.machine().Read8(assets->modeCursor())==5,"Zero2Alpha original Exit did not return to the title menu");
        press(2);idle(2);need(game.machine().Read8(assets->modeCursor())==4,"Zero2Alpha title Training navigation failed");
        for(unsigned n=0;n<120;++n)tick(n<3?0x10:0);
        need(game.machine().Read16(0xff8000)==2,"Zero2Alpha fixed title confirmation did not enter the native game with a remapped punch");
        need(game.machine().Read8(alpha::Zero2AlphaOptions::addresses[0])==expected.values[0],"Zero2Alpha native Training initialization lost difficulty");
        for(unsigned i=0;i<8;++i)need(game.machine().Read8((0xff5732u+i)^1u)==expected.secret[i],"Zero2Alpha mode initialization lost Secret grid");
        tick(0x10);const auto rapid1=game.machine().players[0];tick(0x10);const auto rapid2=game.machine().players[0];need((rapid1==0&&rapid2==0x120)||(rapid1==0x120&&rapid2==0),"Zero2Alpha mapped rapid fields differ");
        auto changed=alpha::GameRecords::capture(game.machine(),false,true);changed.bytes[0]^=0x20;changed.restore(game.machine());updateRecords();need(originalGoldRecords()==changed&&zero2alphaRecordsFromImage(readOriginalSave())==zero2alphaRecordsFromImage(originalSaveImage),"Zero2Alpha native AUTO SAVE lost its own records");
        checkOriginalZero2AlphaStorage178(output);
        saveBinary(output/"Zero2Alpha_Expected_Native_Save.dat",encodeOriginalSave(originalSaveImage));
        resetGame();launched=true;menu.close(true);lastTickPads={};blockActionButtons=false;game.machine().drawing=false;titleOption();open(7);
        saveState();saveBinary(output/"Zero2Alpha_Color_Menu_File.state",read(gameFile(".state")));saveBinary(output/"Zero2Alpha_Color_Menu_Game.bin",game.save());saveBinary(output/"Zero2Alpha_Color_Menu_App.bin",originalFileState());
        press(1);saveBinary(output/"Zero2Alpha_Color_Menu_After_Game.bin",game.save());saveBinary(output/"Zero2Alpha_Color_Menu_After_App.bin",originalFileState());
        need(!game.machine().cpu.interpreted&&!game.machine().soundCpu.interpreted,"Zero2Alpha native menu test interpreted code");
        std::cout<<"ZERO2ALPHA_ORIGINAL_OPTIONS_PASS native_sound_PCM_mono_stereo_gain_stop=true native_display_renderer_exact=true original_title_controller_route=true original_native_tasks=true all_access=true own_settings_secret_extra_controller_palette=true native_save_auto_records=true file_menu_pages="<<files<<" invalid_files_transactional="<<rejectedFiles<<" original_exit_training=true cold_process_pending=true interpreted=0/0 private_diagnostic=true windows_runtime_verified=false\n";
    }
    void checkOriginalAlphaStorage180(const std::filesystem::path &output){
        auto need=[](bool value,const char* why){if(!value)throw std::runtime_error(why);};
        auto raw=[](const std::filesystem::path& path){std::ifstream f(path,std::ios::binary);return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)),{});};
        const auto core=game.save(),initial=readOriginalSave();
        auto legacy=originalGoldRecords();legacy.bytes[0]^=0x40;
        const auto legacyBytes=legacy.encode(assets->identity);
        auto legacyOptions=game.alphaOptions();legacyOptions.values[0]^=1;
        saveBinary(gameFile("-records.dat"),legacyBytes);
        const auto text=legacyOptions.encode();saveBinary(gameFile("-options.ini"),{text.begin(),text.end()});
        auto preserved=originalSavePath();preserved+=".storage180-preserved";
        need(!std::filesystem::exists(preserved),"Storage diagnostic backup already exists");
        std::filesystem::rename(originalSavePath(),preserved);
        loadGamePreferences();
        need(records==legacy&&game.alphaOptions()==legacyOptions&&!std::filesystem::exists(originalSavePath()),
             "Legacy Alpha migration changed disk or lost options/records");
        std::filesystem::rename(preserved,originalSavePath());loadGamePreferences();
        need(records==originalGoldRecords()&&records!=legacy&&game.alphaOptions()==alpha::native_options::alphaSettingsFromImage(initial),
             "Canonical native Alpha image did not supersede legacy files");
        const auto canonical=raw(originalSavePath());auto corrupt=canonical;corrupt[48]^=1;
        saveBinary(originalSavePath(),corrupt);loadGamePreferences();
        need(records==legacy&&raw(originalSavePath())==corrupt,"Corrupt native startup changed disk or lost legacy fallback");
        saveBinary(originalSavePath(),canonical);loadGamePreferences();game.load(core);
        recordsInstalled=false;updateRecords();
        need(recordsInstalled&&alpha::GameRecords::capture(game.machine(),false,false,true)==originalGoldRecords(),
             "Canonical Alpha records were not installed in native game memory");
        originalSaveImage[9]=0;
        auto off=*records;off.bytes[1]^=0x20;off.restore(game.machine());updateRecords();
        need(records==off&&originalGoldRecords()==off&&raw(originalSavePath())==canonical,
             "AUTO SAVE OFF wrote disk or lost working records");
        saveState();auto changed=off;changed.bytes[2]^=0x10;changed.restore(game.machine());loadState();updateRecords();
        need(records==off&&raw(originalSavePath())==canonical,"Loading a local state triggered record IO");
        auto boot=alpha::native_options::decodeOriginalAppState(originalFileState());boot.recordsInstalled=false;
        saveBinary(gameFile(".state"),alpha::EncodeStateWithFrame(game.save(),originalFrame(),wideFrame(),alpha::native_options::encodeOriginalAppState(boot)));
        records=legacy;loadState();
        need(!recordsInstalled&&records==off,"Pre-initialization local state retained records from a later session");
        updateRecords();
        need(recordsInstalled&&records==off&&raw(originalSavePath())==canonical,"Restoring pending record initialization performed IO");
        // A record-only write after an older state must preserve current disk
        // display/audio/other-title data, even when its RAM image differs.
        auto current=initial;current[9]=1;current[0]=current[0]==16?15:current[0]+1;current[0x100]^=0x80;
        writeOriginalSave(current);originalSaveImage[9]=1;
        auto on=off;on.bytes[2]^=0x10;on.restore(game.machine());updateRecords();
        auto expected=current;alpha::native_options::writeAlphaRecords(expected,on.bytes);
        need(readOriginalSave()==expected&&records==on,"AUTO SAVE ON changed unrelated disk bytes or lost native records");
        const auto oldBytes=raw(originalSavePath());std::filesystem::rename(originalSavePath(),preserved);
        std::filesystem::create_directory(originalSavePath());
        auto failed=on;failed.bytes[3]^=8;failed.restore(game.machine());
        bool rejected=false;try{updateRecords();}catch(const std::exception&){rejected=true;}
        need(rejected&&records==failed&&originalGoldRecords()==failed&&raw(preserved)==oldBytes,
             "Failed automatic Alpha save lost working records or changed prior disk bytes");
        std::filesystem::remove(originalSavePath());std::filesystem::rename(preserved,originalSavePath());
        // Explicit original SAVE retries the full current runtime image.
        auto native=makeOriginalOptions(originalSaveImage);need(native->storage(false,originalSaveImage),"Explicit native retry was rejected");
        need(readOriginalSave()==originalSaveImage,"Explicit native retry failed to save working records");
        // Failed LOAD is transactional in the actual file backend.
        auto bad=raw(originalSavePath());bad[48]^=1;saveBinary(originalSavePath(),bad);
        auto candidate=originalSaveImage;
        need(!native->storage(true,candidate)&&candidate==originalSaveImage&&raw(originalSavePath())==bad,
             "Failed native LOAD changed active image or corrupt disk fixture");
        writeOriginalSave(originalSaveImage);
        candidate.assign(candidate.size(),0);
        need(native->storage(true,candidate)&&candidate==originalSaveImage,"Native LOAD did not import the complete image");
        need(raw(gameFile("-records.dat"))==legacyBytes&&raw(gameFile("-options.ini"))==std::vector<uint8_t>(text.begin(),text.end()),
             "Native persistence changed retained legacy recovery files");
        saveBinary(output/"Expected_Native_Records.dat",failed.encode(assets->identity));
        std::cout<<"ALPHA_NATIVE_STORAGE legacy_migration=true canonical_priority=true corrupt_startup_preserved=true native_records_install=true auto_off_no_io=true auto_on_record_only=true local_state_no_io=true pending_initialization_state_exact=true failed_save_retains_ram_and_disk=true explicit_retry=true load_transactional=true legacy_files_unchanged=true cold_records_pending=true\n";
    }
    void checkOriginalAlphaOptions180(const std::filesystem::path& output,bool coldRead=false){
        using namespace alpha::native_options;
        if(!assets->alpha1)throw std::runtime_error("Original Alpha options check requires Alpha");
        auto need=[](bool ok,const char* why){if(!ok)throw std::runtime_error(why);};
        auto read=[](const std::filesystem::path& p){std::ifstream f(p,std::ios::binary);if(!f)throw std::runtime_error("Missing Alpha persisted fixture");return std::vector<uint8_t>{std::istreambuf_iterator<char>(f),{}};};
        std::filesystem::create_directories(output);
        auto tick=[&](uint64_t p1=0,uint64_t p2=0){need(advance({p1,p2},false),"Original Alpha input stopped");};
        auto idle=[&](unsigned n=30){while(n--)tick();};
        auto press=[&](uint64_t p1,uint64_t p2=0){tick(p1,p2);tick();};
        auto snap=[&](const char* name){render();auto* surface=SDL_RenderReadPixels(renderer,nullptr);need(surface,"Alpha native menu capture failed");const bool ok=SDL_SaveBMP(surface,(output/name).string().c_str());SDL_DestroySurface(surface);need(ok,"Alpha native menu picture write failed");};
        if(coldRead){
            const auto expected=decodeOriginalSave(read(output/"Alpha_Expected_Native_Save.dat"));
            need(originalSaveImage==expected&&game.alphaOptions()==alphaSettingsFromImage(expected),"Alpha complete native image/settings did not survive a separate process");
            OriginalGoldMenu colors(originalMenuResources->module,originalMenuResources->elf,expected,originalMenuResources->resident,&alphaMenuDefinition());
            const auto palettes=colors.gamePaletteImage();for(unsigned n=0;n<palettes.size();++n)need(game.machine().Read8(0xfcd10+n)==palettes[n],"Alpha saved color did not survive a separate process");
            need(originalMono==(expected[6]==0)&&audio&&std::abs(SDL_GetAudioStreamGain(audio)-float(unsigned(expected[7])*127/15)/127)<0.000001f,"Alpha sound mode/volume did not survive a separate process");
            const auto projection=nativeDisplay();
            need(projection.firstCircuitAlpha==(16-expected[2])*8&&projection.linear==bool(expected[3])&&projection.sceneWidth==640u*expected[4]/100&&projection.sceneHeight==448u*expected[5]/100,"Alpha display renderer settings did not survive a separate process");
            launched=true;menu.close(true);game.machine().drawing=false;idle(610);
            need(recordsInstalled&&alpha::GameRecords::capture(game.machine(),false,false,true)==originalGoldRecords(),"Alpha cold records were not installed in native RAM");
            for(unsigned i=0;i<8;++i)need(game.machine().Read8((0xff4932u+i)^1u)==game.alphaOptions().secret[i],"Alpha cold initialization lost native Secret grid");
            const auto disk=read(originalSavePath());saveBinary(gameFile(".state"),read(output/"Alpha_Color_Menu_File.state"));loadState();
            need(bool(originalMenu)&&game.save()==read(output/"Alpha_Color_Menu_Game.bin")&&originalFileState()==read(output/"Alpha_Color_Menu_App.bin"),"Alpha cold native-menu state differs");
            press(1);need(game.save()==read(output/"Alpha_Color_Menu_After_Game.bin")&&originalFileState()==read(output/"Alpha_Color_Menu_After_App.bin"),"Alpha cold original-menu next input differs");
            need(read(originalSavePath())==disk,"Alpha local menu load changed persisted preferences");snap("Alpha_Original_Color_Cold_State.bmp");
            std::cout<<"ALPHA_ORIGINAL_OPTIONS_COLD original_sound_display_exact=true complete_native_image_exact=true own_settings_records_secret_palette_exact=true native_menu_file_exact=true next_input_exact=true disk_unchanged=true separate_process=true\n";return;
        }
        launched=true;menu.close(true);lastTickPads={};blockActionButtons=false;game.machine().drawing=false;
        auto titleOption=[&]{
            for(unsigned f=0;f<610;++f)tick(f>=360&&f<363?0x400:f>=410&&f<573&&(f-410)%40<3?1:0);
            need(game.machine().Read16(0xff8000)==4&&game.machine().Read8(assets->modeCursor())==5,"Alpha original title controller navigation did not reach OPTION");
            press(0x10);for(unsigned n=0;n<120&&!originalMenu;++n)tick();
            need(bool(originalMenu)&&!menu.is_open(),"Alpha title OPTION did not start its original native task");idle();
        };
        auto root=[&]{for(unsigned n=0;n<4&&originalMenu->state()[1]!=0;++n){press(0x100);idle();}need(originalMenu->state()[1]==0,"Alpha original cancel did not return to root");};
        auto open=[&](unsigned route){root();for(unsigned n=0;n<10&&originalMenu->state()[4]!=route;++n)press(4);need(originalMenu->state()[4]==route,"Alpha original root navigation failed");press(0x80);idle();std::cout<<"ALPHA_FRONTEND_PAGE route="<<route<<" texts="<<(originalMenu?originalMenu->texts.size():0)<<" closed="<<!originalMenu<<std::endl;};
        unsigned files=0,rejectedFiles=0;
        auto fileState=[&](const char* page){
            const auto beforeGame=game.save(),beforeApp=originalFileState(),disk=std::filesystem::exists(originalSavePath())?read(originalSavePath()):std::vector<uint8_t>{};
            saveState();const auto file=read(gameFile(".state"));press(1);loadState();menu.close(true);
            need(game.save()==beforeGame&&originalFileState()==beforeApp,"Alpha native menu file restoration differs");
            auto bad=file;bad.back()^=1;saveBinary(gameFile(".state"),bad);bool rejected=false;try{loadState();}catch(const std::exception&){rejected=true;}
            need(rejected&&game.save()==beforeGame&&originalFileState()==beforeApp,"Alpha malformed native menu file changed active state");
            saveBinary(gameFile(".state"),file);if(!disk.empty())need(read(originalSavePath())==disk,"Alpha local file restoration wrote preferences");
            ++files;++rejectedFiles;std::cout<<"ALPHA_NATIVE_MENU_FILE page="<<page<<" exact_restore=true malformed_transactional=true\n";
        };
        titleOption();need(originalMenu->texts.size()==10,"Alpha all-access root is incomplete");snap("Alpha_Original_Options_Root.bmp");
        open(0);const auto oldDifficulty=alphaSettingsFromImage(originalMenu->saveImage()).values[0];press(1);
        need(alphaSettingsFromImage(originalMenu->saveImage()).values[0]==(oldDifficulty+1)%8,"Alpha native difficulty changed the wrong field");snap("Alpha_Original_Game_Options.bmp");fileState("Game");
        open(1);const auto p1=originalMenu->saveImage()[0x10],p2=originalMenu->saveImage()[0x18];
        for(unsigned n=0;n<(16+18-p1)%18;++n)press(1);for(unsigned n=0;n<(17+18-p2)%18;++n)press(0,1);
        press(0x800);press(0,0x800);
        need(originalMenu->saveImage()[0x10]==16&&originalMenu->saveImage()[0x18]==17&&originalMenu->saveImage()[0xb2]==1&&originalMenu->saveImage()[0xb3]==1,"Alpha native profile0 assignments/rapid differ");
        for(unsigned row=0;row<8;++row)press(4,4);press(1,1);
        need(originalMenu->saveImage()[0xa0]==1&&originalMenu->saveImage()[0xa1]==1&&originalControls->vibrationOffset()==0xa0,"Alpha native profile0 vibration fields differ");
        snap("Alpha_Original_Controllers.bmp");fileState("Controllers");
        open(2);if(!originalMenu->saveImage()[6])press(1);press(4);press(2);need(originalMenu->saveImage()[7]==14&&originalMenu->saveImage()[8]==14,"Alpha original Volume control differs");
        press(4);press(1);
        std::vector<int16_t> samples;audioProbe=&samples;
        auto audioTick=[&](uint64_t pad=0){need(advance({pad,0},true),"Alpha Native Sound Option playback stopped");};
        audioTick(0x10);for(unsigned field=0;field<180;++field)audioTick();
        auto audible=[&]{return std::any_of(samples.begin(),samples.end(),[](int16_t value){return value!=0;});};
        auto stereoDifference=[&]{for(size_t at=0;at+1<samples.size();at+=2)if(samples[at]!=samples[at+1])return true;return false;};
        auto recordPcm=[&](const char* name){
            std::ofstream raw(output/(std::string(name)+".pcm"),std::ios::binary);
            raw.write(reinterpret_cast<const char*>(samples.data()),samples.size()*sizeof(int16_t));
            need(bool(raw),"Original sound PCM evidence write failed");
            const auto bounds=std::minmax_element(samples.begin(),samples.end());
            std::cout<<"NATIVE_SOUND_PCM phase="<<name<<" samples="<<samples.size()
                     <<" minimum="<<(samples.empty()?0:*bounds.first)<<" maximum="<<(samples.empty()?0:*bounds.second)<<'\n'<<std::flush;
        };
        recordPcm("Alpha_Native_Stereo");
        need(audible(),"Alpha Original Sound Test did not produce native PCM");
        need(!originalMono&&stereoDifference(),"Original stereo playback has no independent channels");
        samples.clear();press(8);press(8);press(1);
        for(unsigned field=0;field<90;++field)audioTick();
        recordPcm("Alpha_Native_Mono");
        need(originalMono&&audible()&&!stereoDifference(),"Original Mono did not fold actual output channels");
        press(4);for(unsigned level=0;level<15;++level)press(2);
        need(originalMenu->saveImage()[7]==0&&SDL_GetAudioStreamGain(audio)==0,"Native Volume zero did not mute the real stream");
        for(unsigned level=0;level<7;++level)press(1);
        need(originalMenu->saveImage()[7]==7&&std::abs(SDL_GetAudioStreamGain(audio)-float(7*127/15)/127)<0.000001f,"Native Volume gain differs from original service scale");
        press(4);audioTick(0x20);for(unsigned field=0;field<240;++field)audioTick();
        samples.clear();for(unsigned field=0;field<60;++field)audioTick();
        recordPcm("Alpha_Native_Stop");
        std::vector<uint8_t> stoppedChip;cps2recomp::Archive stoppedState(stoppedChip,true);
        game.machine().qsound.Serialize(stoppedState);saveBinary(output/"Alpha_Native_Stop_QSound.dat",stoppedChip);
        // The retained QSound fixed-point echo settles at a tiny constant DC
        // offset. Stop must silence all sixteen voices and leave no varying
        // signal; changing the accepted chip implementation to force zero is
        // outside this menu restoration.
        need(stoppedChip.size()>=4+16*16,"QSound diagnostic layout is incomplete");
        for(unsigned voice=0;voice<16;++voice)
            need(stoppedChip[4+voice*16+12]==0&&stoppedChip[4+voice*16+13]==0,
                 "Alpha Original Sound Test Stop left a QSound voice active");
        need(!samples.empty(),"Alpha Original Sound Test Stop produced no evidence");
        for(size_t at=0;at<samples.size();++at)
            need(samples[at]==samples[at%2]&&std::abs(int(samples[at]))<=4,
                 "Alpha Original Sound Test Stop left a varying or excessive residual signal");
        audioProbe=nullptr;if(audio)SDL_ClearAudioStream(audio);
        snap("Alpha_Original_Sound.bmp");fileState("Sound");
        press(4);press(1);
        need(alphaSettingsFromImage(originalMenu->saveImage()).bgmVersion==1,"Alpha original BGM selector did not choose CPS1");
        snap("Alpha_Original_Sound_CPS1.bmp");fileState("SoundBGM");
        open(3);
        for(unsigned step=0;step<3;++step)press(1);
        press(4);press(2);press(2);press(4);press(2);press(4);press(2);
        press(4);for(unsigned step=0;step<8;++step)press(1);press(4);press(1);
        const std::array<uint8_t,6> displayExpected{3,254,8,1,99,99};
        need(originalDisplayFields(originalMenu->saveImage())==displayExpected,"Alpha original Display controls changed unexpected fields");
        const auto projection=nativeDisplay();
        need(projection.firstCircuitAlpha==64&&projection.linear&&projection.sceneWidth==633&&projection.sceneHeight==443
             &&std::abs(projection.offsetX-9.0/2560)<1e-12&&std::abs(projection.offsetY+2.0/448)<1e-12,"Alpha Display controls did not reach renderer math");
        const auto beforeDisplay=game.save();snap("Alpha_Original_Display.bmp");
        need(game.save()==beforeDisplay,"Alpha Display rendering changed native simulation");fileState("Display");
        open(5);press(4);press(4);press(4);press(0x80);idle();press(0x80);idle();press(1);press(0x80);idle();
        need(alphaSettingsFromImage(originalMenu->saveImage()).secret[0]==3,"Alpha original Secret CUSTOMIZE flags0/1 differ");snap("Alpha_Original_Secret_Customize.bmp");fileState("Secret");
        open(6);
        for(unsigned page=0;page<3;++page){
            need(originalMenu->state()[7]==page,"Alpha original Extra page differs");
            const auto oldExtra=alphaSettingsFromImage(originalMenu->saveImage()).extra[page];press(1);
            need(alphaSettingsFromImage(originalMenu->saveImage()).extra[page]==(oldExtra^1),"Alpha original Extra flag differs");
            const auto name="Alpha_Original_Extra_"+std::to_string(page+1)+".bmp";snap(name.c_str());fileState("Extra");
            press(0x40);idle();
        }
        need(originalMenu->state()[7]==0,"Alpha Extra next page did not wrap2to0");
        for(unsigned page:{2u,1u,0u}){press(0x1000);idle();need(originalMenu->state()[7]==page,"Alpha Extra previous page differs");}
        open(7);need(originalMenu->colorPreviewData().active,"Alpha original Color Edit task did not run");
        const auto before=originalMenu->colorPreviewData();const unsigned oldColor=before.palette[0]|unsigned(before.palette[1])<<8;
        press(4);press(4);press(1);const unsigned edited=originalMenu->colorPreviewData().palette[0]|unsigned(originalMenu->colorPreviewData().palette[1])<<8;
        need(edited!=oldColor,"Alpha original Color Edit did not change RGB");snap("Alpha_Original_Color_Edit.bmp");fileState("Color");root();
        need((originalMenu->saveImage()[0x2000]|unsigned(originalMenu->saveImage()[0x2001])<<8)==(edited&0xfff),"Alpha Color Exit did not commit its own saved palette");
        open(4);press(4);press(0x80);idle();need(originalMenu->storageStatus=="SAVE COMPLETE","Alpha original SAVE did not finish");
        press(4);press(1);idle();need(originalMenu->saveImage()[9]==1&&readOriginalSave()[9]==1,"Alpha original AUTO SAVE ON setup failed");snap("Alpha_Original_Save_Load.bmp");fileState("SaveLoad");
        root();const auto expected=alphaSettingsFromImage(originalMenu->saveImage());open(8);for(unsigned n=0;n<180&&originalMenu;++n)tick();
        need(!originalMenu&&game.alphaOptions()==expected,"Alpha original Exit lost native settings");idle(30);
        for(unsigned i=0;i<8;++i)need(game.machine().Read8((0xff4932u+i)^1u)==expected.secret[i],"Alpha original Exit lost native Secret RAM");
        need(game.machine().Read16(0xff8000)==4&&game.machine().Read8(assets->modeCursor())==5,"Alpha original Exit did not return to the title menu");
        press(2);idle(2);need(game.machine().Read8(assets->modeCursor())==4,"Alpha title Training navigation failed");
        for(unsigned n=0;n<120;++n)tick(n<3?0x10:0);
        need(game.machine().Read16(0xff8000)==2,"Alpha fixed title confirmation did not enter the native game with a remapped punch");
        need(game.machine().Read8(alpha::AlphaOptions::addresses[0])==expected.values[0],"Alpha native Training initialization lost difficulty");
        for(unsigned i=0;i<8;++i)need(game.machine().Read8((0xff4932u+i)^1u)==expected.secret[i],"Alpha mode initialization lost Secret grid");
        tick(0x10);const auto rapid1=game.machine().players[0];tick(0x10);const auto rapid2=game.machine().players[0];need((rapid1==0&&rapid2==0x120)||(rapid1==0x120&&rapid2==0),"Alpha mapped rapid fields differ");
        auto changed=alpha::GameRecords::capture(game.machine(),false,false,true);changed.bytes[0]^=0x20;changed.restore(game.machine());updateRecords();need(originalGoldRecords()==changed&&alphaRecordsFromImage(readOriginalSave())==alphaRecordsFromImage(originalSaveImage),"Alpha native AUTO SAVE lost its own records");
        checkOriginalAlphaStorage180(output);
        saveBinary(output/"Alpha_Expected_Native_Save.dat",encodeOriginalSave(originalSaveImage));
        resetGame();launched=true;menu.close(true);lastTickPads={};blockActionButtons=false;game.machine().drawing=false;titleOption();open(7);
        saveState();saveBinary(output/"Alpha_Color_Menu_File.state",read(gameFile(".state")));saveBinary(output/"Alpha_Color_Menu_Game.bin",game.save());saveBinary(output/"Alpha_Color_Menu_App.bin",originalFileState());
        press(1);saveBinary(output/"Alpha_Color_Menu_After_Game.bin",game.save());saveBinary(output/"Alpha_Color_Menu_After_App.bin",originalFileState());
        need(!game.machine().cpu.interpreted&&!game.machine().soundCpu.interpreted,"Alpha native menu test interpreted code");
        std::cout<<"ALPHA_ORIGINAL_OPTIONS_PASS native_sound_PCM_mono_stereo_gain_stop=true native_display_renderer_exact=true original_title_controller_route=true original_native_tasks=true all_access=true own_settings_secret_extra_controller_palette=true native_save_auto_records=true file_menu_pages="<<files<<" invalid_files_transactional="<<rejectedFiles<<" original_exit_training=true cold_process_pending=true interpreted=0/0 private_diagnostic=true windows_runtime_verified=false\n";
    }
#include "alpha3_native_frontend181.inl"
#include "upper_native_frontend182.inl"
#include "hyper_native_frontend183.inl"
#include "gemfighter_native_frontend184.inl"
#include "alpha3_upper_save_isolation182.inl"
    void checkNativeOptions(const std::filesystem::path&output,bool coldRead=false){if(assets->gemfighter)checkOriginalGemFighterOptions184(output,coldRead);else if(assets->hyper)checkOriginalHyperOptions183(output,coldRead);else if(assets->upper)checkOriginalUpperOptions182(output,coldRead);else if(assets->isAlpha3())checkOriginalAlpha3Options181(output,coldRead);else if(assets->alpha1)checkOriginalAlphaOptions180(output,coldRead);else if(assets->zero2alpha)checkOriginalZero2AlphaOptions178(output,coldRead);else if(assets->alpha2)checkOriginalAlpha2Options176(output,coldRead);else checkOriginalGoldOptions158(output,coldRead);}
    void checkOptionControls(){
        if(assets->gold){
            const auto before=game.save();const auto original=game.goldOptions();
            auto saved=[this]{std::ifstream f(gameFile("-options.ini"),std::ios::binary);std::string text((std::istreambuf_iterator<char>(f)),{});
                if(alpha::GoldOptions::decode(text)!=game.goldOptions())throw std::runtime_error("Gold option file differs");};
            for(unsigned i=0;i<8;++i){menu.open(true,"rules");menu.select(i);menu.key(Key::Right);auto expected=original;
                if(i<6)expected.values[i]=(expected.values[i]+1)%(alpha::GoldOptions::maximum[i]+1);else expected.versus[i-6]^=1;
                if(game.goldOptions()!=expected)throw std::runtime_error("Gold option row affects wrong field");saved();menu.key(Key::Left);
                if(game.goldOptions()!=original)throw std::runtime_error("Gold option inverse failed");saved();}
            for(unsigned i=0;i<14;++i){menu.open(true,"extras");menu.select(i);menu.key(Key::Right);auto expected=original;
                expected.extra[i<8?0:1]^=1u<<(i<8?i:i-8);if(game.goldOptions()!=expected)throw std::runtime_error("Gold extra row affects wrong flag");saved();
                menu.key(Key::Accept);if(game.goldOptions()!=original)throw std::runtime_error("Gold extra inverse failed");saved();}
            if(game.save()!=before)throw std::runtime_error("Gold option control restoration changed state");
            std::cout<<"Gold option controls: 22/22 choices (8 basic/versus, 14 original extras); 44 persisted changes read back; active state unchanged.\n";
            menu.open(true,"rules");return;
        }
        const auto before=game.save();const auto originalRules=game.options();unsigned checked=0;
        auto fileMatches=[this]{std::ifstream f(gameFile("-options.ini"),std::ios::binary);std::string text((std::istreambuf_iterator<char>(f)),{});if(alpha::GameOptions::decode(text)!=game.options())throw std::runtime_error("Menu option file differs");};
        unsigned rowIndex=0;
        for(unsigned i=0;i<9;++i){if(assets->hyper&&(i==5||i==6))continue;menu.open(true,"rules");menu.select(rowIndex++);menu.key(Key::Right);auto expected=originalRules;expected.values[i]=(expected.values[i]+1)%(alpha::GameOptions::maximum[i]+1);if(game.options()!=expected)throw std::runtime_error("Game option row affects wrong field");fileMatches();menu.key(Key::Left);if(game.options()!=originalRules)throw std::runtime_error("Game option inverse failed");fileMatches();++checked;}
        for(unsigned i=0;i<17;++i){unsigned group=i<6?9:i<12?10:11,bit=i<6?i:i<12?i-6:i-12;menu.open(true,"extras");menu.select(i);menu.key(Key::Right);auto expected=originalRules;expected.values[group]^=1u<<bit;if(game.options()!=expected)throw std::runtime_error("Secret option row affects wrong flag");fileMatches();menu.key(Key::Accept);if(game.options()!=originalRules)throw std::runtime_error("Secret option restore failed");fileMatches();++checked;}
        if(game.save()!=before)throw std::runtime_error("Restored option menu changed game state");
        menu.open(true,"options");std::cout<<"Native option controls: "<<checked<<"/"<<(assets->hyper?24:26)<<" rows; "<<checked*2<<" persisted changes read back, exact state after restoration.\n";
    }
    void checkAudioControls(){
        const auto before=game.save();bool oldMono=mono;unsigned oldVolume=volume,oldSound=soundId;
        auto saved=[this]{std::ifstream f(presentationSavePath(),std::ios::binary);std::string text((std::istreambuf_iterator<char>(f)),{});auto p=alpha::PresentationOptions::decode(text);if(p.original!=original||p.muted!=muted||p.mono!=mono||p.fullscreen!=fullscreen||p.volume!=volume)throw std::runtime_error("Sound settings file differs");};
        menu.open(true,"sound");menu.select(0);menu.key(Key::Right);if(mono==oldMono)throw std::runtime_error("Sound mode control failed");saved();menu.key(Key::Left);if(mono!=oldMono)throw std::runtime_error("Sound mode inverse failed");saved();
        menu.select(1);int direction=volume<5?1:-1;menu.key(direction>0?Key::Right:Key::Left);if(volume==oldVolume)throw std::runtime_error("Volume control failed");saved();menu.key(direction>0?Key::Left:Key::Right);if(volume!=oldVolume)throw std::runtime_error("Volume inverse failed");saved();
        menu.select(2);menu.key(Key::Right);if(soundId!=(oldSound+1)%soundCount())throw std::runtime_error("Sound selector failed");menu.key(Key::Left);
        if(assets->hyper){
            menu.select(3);menu.key(Key::Accept);menu.input("11FF");menu.key(Key::Accept);
            if(menu.editing()||soundId!=0x11FF)throw std::runtime_error("HYPER four-digit sound ID failed");
            menu.key(Key::Accept);menu.input("1200");menu.key(Key::Accept);
            if(!menu.editing()||soundId!=0x11FF)throw std::runtime_error("HYPER out-of-range sound ID accepted");
            menu.key(Key::Back);std::cout<<"HYPER sound IDs: 11FF accepted; 1200 rejected without changing selection.\n";
        }
        menu.select(3);menu.key(Key::Accept);menu.input("00D");menu.key(Key::Accept);if(menu.editing()||soundId!=13)throw std::runtime_error("Sound number entry failed");
        menu.select(4);menu.key(Key::Accept);if(!preview||!preview->playing())throw std::runtime_error("Sound play control failed");
        for(unsigned n=1;n<=120;++n)updatePreview(previewEpoch+gameClock.time_ns(n)+1);
        if(previewTicks!=120||preview->interpreted())throw std::runtime_error("Sound preview clock/native check failed");
        menu.select(5);menu.key(Key::Accept);if(preview->playing())throw std::runtime_error("Sound stop control failed");
        soundId=oldSound;if(game.save()!=before)throw std::runtime_error("Sound menu changed active game");
        std::cout<<"Native sound menu: 6/6 controls; settings read back; 120 preview ticks with native sound; active game unchanged.\n";
    }
    void checkRecordControls(){
        if(!recordsInstalled||!records)throw std::runtime_error("Records must be initialized before menu check");
        const auto before=game.save();const auto original=alpha::GameRecords::capture(game.machine(),assets->upper,assets->compactRecords(),assets->alpha1,assets->gemfighter);
        auto changed=original;changed.bytes[0]^=0x10;changed.restore(game.machine());updateRecords();
        auto saved=[this]{std::ifstream f(gameFile("-records.dat"),std::ios::binary);std::vector<uint8_t> data((std::istreambuf_iterator<char>(f)),{});return alpha::GameRecords::decode(data,assets->identity,assets->upper,assets->compactRecords(),assets->alpha1,assets->gemfighter);};
        if(saved()!=changed)throw std::runtime_error("Automatic record write failed");
        {App cold(window,renderer,assets);cold.original=true;cold.game.machine().drawing=false;
         for(unsigned n=0;n<121;++n)if(!cold.advance({n>=90&&n<94?0x400u:0,0},false))throw std::runtime_error("Cold frontend record boot failed");
         if(alpha::GameRecords::capture(cold.game.machine(),assets->upper,assets->compactRecords(),assets->alpha1,assets->gemfighter)!=changed)throw std::runtime_error("Cold frontend record restore failed");}
        const auto changedState=game.save();menu.open(true,"options");const auto optionRows=page("options").rows;
        auto recordRow=std::find_if(optionRows.begin(),optionRows.end(),[](const auto& row){return row.id=="records";});
        if(recordRow==optionRows.end())throw std::runtime_error("Records option is missing");
        menu.select(unsigned(recordRow-optionRows.begin()));menu.key(Key::Accept);if(menu.page()!="records")throw std::runtime_error("Records option route failed");
        menu.select(0);menu.key(Key::Accept);if(menu.page()!="record-reset")throw std::runtime_error("Record reset page failed");
        menu.select(0);menu.key(Key::Accept);if(menu.page()!="records"||game.save()!=changedState||saved()!=changed)throw std::runtime_error("Cancel changed records");
        menu.select(0);menu.key(Key::Accept);menu.select(1);menu.key(Key::Accept);
        if(!recordDefaults||saved()!=*recordDefaults||alpha::GameRecords::capture(game.machine(),assets->upper,assets->compactRecords(),assets->alpha1,assets->gemfighter)!=*recordDefaults)throw std::runtime_error("Confirmed record reset failed");
        menu.back();if(menu.page()!="options")throw std::runtime_error("Record confirmation left duplicate menu levels");
        game.load(before);recordsInstalled=true;updateRecords();
        if(game.save()!=before||saved()!=original)throw std::runtime_error("Record check restoration failed");
        menu.open(true,"records");std::cout<<"Native game records: automatic file save, cold frontend restore; cancel/confirm controls 2/2; original defaults and exact active-state restoration passed.\n";
    }
    void checkFeedbackControls(){
        const auto before=game.save();const auto old=vibration;
        auto saved=[this]{std::ifstream f(presentationSavePath(),std::ios::binary);std::string text((std::istreambuf_iterator<char>(f)),{});if(alpha::PresentationOptions::decode(text).vibration!=vibration)throw std::runtime_error("Vibration setting did not persist");};
        menu.open(true,"options");menu.select(4);menu.key(Key::Accept);if(menu.page()!="controls")throw std::runtime_error("Controls option route failed");
        for(unsigned player=0;player<2;++player){menu.select(4+player);menu.key(Key::Right);if(vibration[player]==old[player]||vibration[1-player]!=old[1-player])throw std::runtime_error("Vibration row affects wrong player");saved();menu.key(Key::Left);if(vibration!=old)throw std::runtime_error("Vibration inverse failed");saved();}
        if(game.save()!=before)throw std::runtime_error("Vibration controls changed game state");
        std::cout<<"Native vibration controls: 2/2 player toggles, 4 persisted changes read back; active game unchanged.\n";
    }
    void checkPauseControls(){
        if(!alpha::ReadFeedbackState(game.machine(),assets->alpha2Family(),assets->alpha1,assets->gemfighter).fighting)throw std::runtime_error("Pause check requires combat");
        const auto before=game.save();const auto beforeFrame=originalFrame(),beforeWide=wideFrame();const bool oldOriginal=original,oldSceneReady=sceneReady;original=true;
        const auto player2Computer=assets->gemfighter?0xFF8B9Fu:assets->alpha1?0xFF88C4u:assets->alpha2Family()?0xFF88A4u:0xFF8924u;
        auto restore=[&]{game.load(before);restoredFrame=beforeFrame;restoredWideFrame=beforeWide;lastTickPads={};blockActionButtons=false;menu.close(true);feedback.stop();sceneReady=oldSceneReady;};
        restore();if(advance({0x400,0},false)||menu.page()!="pause"||game.save()!=before)throw std::runtime_error("P1 Start did not pause without advancing game state");
        restore();game.machine().Write8(player2Computer,0);auto human=game.save();if(advance({0,0x400},false)||menu.page()!="pause"||game.save()!=human)throw std::runtime_error("Human P2 Start pause failed");
        restore();game.machine().Write8(player2Computer,1);const auto tick=game.machine().frame;if(!advance({0,0x400},false)||menu.is_open()||game.machine().frame!=tick+1)throw std::runtime_error("CPU P2 Start was consumed instead of forwarded for joining");
        restore();blockActionButtons=true;if(!advance({0x400,0},false)||menu.is_open())throw std::runtime_error("Held Start after resume caused immediate re-pause");
        restore();original=oldOriginal;sceneReady=oldSceneReady;if(game.save()!=before)throw std::runtime_error("Pause check restoration changed game state");
        std::cout<<"Native pause controls: 4/4 P1 pause, human P2 pause, CPU P2 join forwarding and held-resume cases; active snapshot restored exactly.\n";
    }
    void capture(unsigned frames,const std::filesystem::path &script,const std::filesystem::path &output,bool showMenu=false,std::string_view menuPage={},bool exerciseOptions=false,bool exerciseAudio=false,bool exerciseRecords=false,bool exerciseFeedback=false,bool exercisePause=false,int menuSelection=-1,bool exerciseVideo=false) {
        // The interactive loop pumps window events before rendering. Captures
        // must do the same after constructor-time size/fullscreen changes.
        SDL_PumpEvents();
        std::map<unsigned,rhk::net::Pads> inputs;std::ifstream f(script);std::string line;
        while(std::getline(f,line)){if(line.empty()||line[0]=='#')continue;std::istringstream row(line);unsigned n;uint64_t p1,p2;if(row>>n>>std::hex>>p1>>p2)inputs[n]={p1,p2};}
        launched=true;menu.close(true);rhk::net::Pads pads;std::vector<double> combatTimes,cpuTimes;
        auto timingPath=output;timingPath.replace_extension(".timing.csv");std::ofstream timing(timingPath);timing<<"tick,wall_ms,thread_cpu_ms\n";
        // Developer capture plan using the same viewport and renderer as
        // the normal frontend. Write named frames without restarting the game.
        std::map<unsigned,std::string> capturePlan;
        if(const char *plan=std::getenv("ALPHA_SCREEN_CAP_LIST")){
            std::ifstream file(plan);
            unsigned field;
            std::string label;
            while(file>>field>>label)capturePlan.emplace(field,label);
            if(capturePlan.empty())throw std::runtime_error("Missing opening capture plan");
        }
        std::ofstream videoDump;
        if(const char *stream=std::getenv("ALPHA_SCREEN_CAP_RGB")){
            videoDump.open(stream,std::ios::binary);
            if(!videoDump)throw std::runtime_error("Could not open the capture stream");
        }
        const auto checkpointPicture=[&](unsigned field){
            const auto found=capturePlan.find(field);
            const bool video=videoDump.is_open()&&field%2==0;
            if(found==capturePlan.end()&&!video)return;
            render();
            using Surface=std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)>;
            Surface surface(SDL_RenderReadPixels(renderer,nullptr),SDL_DestroySurface);
            if(!surface)throw std::runtime_error(SDL_GetError());
            if(video){
                Surface rgb(SDL_ConvertSurface(surface.get(),SDL_PIXELFORMAT_RGB24),SDL_DestroySurface);
                if(!rgb)throw std::runtime_error(SDL_GetError());
                const auto *pixels=static_cast<const char*>(rgb->pixels);
                for(int y=0;y<rgb->h;++y)videoDump.write(pixels+y*rgb->pitch,rgb->w*3);
                if(!videoDump)throw std::runtime_error("Could not write the capture stream");
            }
            if(found==capturePlan.end())return;
            const auto path=output.parent_path()/(std::to_string(field)+"-"+found->second+".png");
            const bool written=SDL_SavePNG(surface.get(),path.string().c_str());
            if(!written)throw std::runtime_error(SDL_GetError());
            std::cout<<"Opening screenshot "<<field<<" "<<found->second
                     <<" main="<<game.machine().Read16(0xff8000)
                     <<" step="<<game.machine().Read16(0xff8004)
                     <<" part="<<game.machine().Read16(0xff8008)
                     <<" original="<<(original||originalIntro())
                     <<" stage_word="<<game.machine().Read16(assets->alpha1?0xffae00:0xff8100)
                     <<" camera="<<game.machine().Read16(0xff82a2)
                     <<" left_limit="<<game.machine().Read16(0xff82c4)
                     <<" right_limit="<<game.machine().Read16(0xff82c6)
                     <<" renderer="<<SDL_GetRendererName(renderer)
                     <<" window_title="<<SDL_GetWindowTitle(window)<<"\n";
        };
        unsigned completed=0;for(unsigned n=0;n<frames;++n){if(auto i=inputs.find(n);i!=inputs.end())pads=i->second;auto start=std::chrono::steady_clock::now();auto cpuStart=threadMilliseconds();if(!advance(pads,false))break;++completed;auto cpuEnd=threadMilliseconds();auto end=std::chrono::steady_clock::now();
            checkpointPicture(n);
            if(alpha::ReadFeedbackState(game.machine(),assets->alpha2Family(),assets->alpha1,assets->gemfighter).fighting){auto wall=std::chrono::duration<double,std::milli>(end-start).count();combatTimes.push_back(wall);cpuTimes.push_back(cpuEnd-cpuStart);timing<<n<<","<<wall<<","<<cpuEnd-cpuStart<<"\n";}}
        if(!combatTimes.empty()){std::sort(combatTimes.begin(),combatTimes.end());std::cout<<"Combat simulation/composition milliseconds: samples="<<combatTimes.size()<<" p50="<<combatTimes[combatTimes.size()/2]<<" p99="<<combatTimes[(combatTimes.size()-1)*99/100]<<" max="<<combatTimes.back()<<"; timing excludes presentation.\n";}
        if(!cpuTimes.empty()){std::sort(cpuTimes.begin(),cpuTimes.end());std::cout<<"Combat thread CPU milliseconds: samples="<<cpuTimes.size()<<" p50="<<cpuTimes[cpuTimes.size()/2]<<" p99="<<cpuTimes[(cpuTimes.size()-1)*99/100]<<" max="<<cpuTimes.back()<<"; CPU cost only, not presentation.\n";}
        if(exerciseOptions)checkOptionControls();
        if(exerciseAudio)checkAudioControls();
        if(exerciseRecords)checkRecordControls();
        if(exerciseFeedback)checkFeedbackControls();
        if(exercisePause)checkPauseControls();
        if(exerciseVideo)checkVideoControls();
        if(showMenu||!menuPage.empty())menu.open(true,menuPage.empty()?"root":std::string(menuPage));else menu.close(true);
        if(menuSelection>=0)menu.select(menuSelection);carousel.update(1.,menu.selection());render();
        auto surface=SDL_RenderReadPixels(renderer,nullptr);if(!surface)throw std::runtime_error(SDL_GetError());
        const bool saved=output.extension()==".png"?SDL_SavePNG(surface,output.string().c_str()):SDL_SaveBMP(surface,output.string().c_str());
        if(!saved){SDL_DestroySurface(surface);throw std::runtime_error(SDL_GetError());}SDL_DestroySurface(surface);
        auto bytes=game.save();const auto savedFrame=displayedFrame(),savedOriginal=originalFrame(),savedWide=wideFrame();saveState();game.step({});loadState();
        if(game.save()!=bytes||displayedFrame()!=savedFrame)throw std::runtime_error("Frontend state/picture file round trip differs");
        alpha::NativeGame cold(assets);cold.load(bytes);if(cold.save()!=bytes)throw std::runtime_error("Cold save restore differs");
        std::ifstream visualFile(gameFile(".state"),std::ios::binary);std::vector<uint8_t> visualBytes((std::istreambuf_iterator<char>(visualFile)),{});
        visualFile.close(); // release Windows' file handle before atomic replacement tests
        const auto decoded=alpha::DecodeStateWithFrame(visualBytes);
        if(decoded.state!=bytes||decoded.frame!=savedOriginal||decoded.wideFrame!=savedWide)throw std::runtime_error("Cold paused-picture file decode differs");
        for(auto mode:{alpha::DisplayMode::Wide,alpha::DisplayMode::Authentic,alpha::DisplayMode::IntegerPixels}){
            const auto previous=displayMode();displayMode(mode);
            if(displayedFrame()!=(mode==alpha::DisplayMode::Wide&&!originalIntro()?savedWide:savedOriginal)||game.save()!=bytes)throw std::runtime_error("Loaded display choice lost its native picture or changed the game");
            displayMode(previous);
        }
        unsigned visualRejected=0;
        for(unsigned n=0;n<4;++n){auto bad=visualBytes;if(n==0)bad.resize(40);if(n==1)bad[12]^=1;if(n==2)bad[48]^=1;if(n==3)bad.back()^=1;
            saveBinary(gameFile(".state"),bad);try{loadState();}catch(const std::exception&){++visualRejected;}
            if(game.save()!=bytes||displayedFrame()!=savedFrame)throw std::runtime_error("Invalid file changed active state or paused picture");}
        saveBinary(gameFile(".state"),visualBytes);
        if(visualRejected!=4)throw std::runtime_error("Invalid paused-picture file accepted");
        unsigned rejected=0;
        for(unsigned n=0;n<4;++n){auto bad=bytes;if(n==0)bad.resize(40);if(n==1)bad[8]^=1;if(n==2)bad[16]^=1;if(n==3)bad.back()^=1;try{game.load(bad);}catch(const std::exception&){++rejected;}if(game.save()!=bytes)throw std::runtime_error("Rejected save changed game state");}
        if(rejected!=4)throw std::runtime_error("Invalid save was accepted");
        std::cout<<"Frontend capture "<<completed<<" ticks; file save/load and cold restore matched; 4/4 invalid saves rejected without changing state; main interpreted="<<game.machine().cpu.interpreted<<" sound interpreted="<<game.machine().soundCpu.interpreted<<"\n";
        std::cout<<"Paused pictures: exact 384x224 original and 512x224 presentation buffer restored from file; 3/3 loaded display choices preserve paused picture/state; 4/4 corrupt presentation files rejected transactionally; schema 6 preserves active arena rules.\n";
    }
    void run(alpha::StartupSequence* startup=nullptr) {
        if(startup)startup->timeline().beginSelector();
        auto previous=SDL_GetTicksNS();constexpr rhk::TickRate display{60,1};uint64_t presentEpoch=previous,presentations=0;
        while(running){auto now=SDL_GetTicksNS();double dt=std::min((now-previous)/1e9,.1);previous=now;bool wasOpen=menu.is_open();SDL_Event event;
            if(publicityLauncher.active()||maxLauncher.active()||handheldLauncher.active()||saturnLauncher.active()||naomiLauncher.active()||dreamcastLauncher.active()){
                menuMusic.update(false,0);
#ifdef _WIN32
                // Both disc players now own their side art and pause menus.
                if(handheldLauncher.active())handleHandheldExit(dt);else
#endif
                while(SDL_PollEvent(&event)){}
                const auto status=publicityLauncher.active()?pollPublicity():maxLauncher.active()?pollMax():saturnLauncher.active()?pollSaturn():naomiLauncher.active()?pollNaomi():dreamcastLauncher.active()?pollDreamcast():pollHandheld();
                if(status){presentEpoch=SDL_GetTicksNS();presentations=0;previous=presentEpoch;}
                SDL_Delay(10);continue;
            }
            while(!(publicityLauncher.active()||maxLauncher.active()||handheldLauncher.active()||saturnLauncher.active()||naomiLauncher.active()||dreamcastLauncher.active())&&SDL_PollEvent(&event)){
                if(fullscreenShortcut_.handle(event,[this]{toggleFullscreen();}))continue;
                if(event.type==SDL_EVENT_QUIT){requestExit(!launched&&!online->info().in_match());continue;}
                if(maxReturnInput.consume(event))continue;
                if(event.type==SDL_EVENT_WINDOW_RESIZED&&!fullscreen){int w=0,h=0;SDL_GetWindowSize(window,&w,&h);if(w>=640&&w<=8192&&h>=360&&h<=8192){windowWidth=w;windowHeight=h;saveSettings();}}
                if(event.type==SDL_EVENT_WINDOW_FOCUS_LOST){carousel.cancelMixTaps();feedback.stop();if(!menu.is_open()&&(launched||online->info().in_match()))menu.open(false,"pause");continue;}
                if(startup&&startup->selectorEvent(event))continue;
                auto mapped=input.event(event);
                if(mapped==InputEvent::Changed){std::string error;menu.notice(input.save(controllerSavePath(),error)?"BINDING SAVED":error);continue;}
                if(mapped==InputEvent::Capturing||mapped==InputEvent::Cancelled)continue;
                if(carouselEvent(event))continue;
                if(!menu.is_open()&&event.type==SDL_EVENT_KEY_DOWN&&event.key.scancode==SDL_SCANCODE_ESCAPE){menu.open(false,"pause");continue;}
                overlay.event(event,menu);
                // A launch owns the rest of this event batch. Queued Accept
                // events must not launch the child again while the UI hides.
                if(publicityLauncher.active()||maxLauncher.active()||handheldLauncher.active()||saturnLauncher.active()||naomiLauncher.active()||dreamcastLauncher.active())break;
                if((launched||online->info().in_match())&&menu.is_open()&&!wasOpen&&menu.page()=="root")menu.open(false,"pause");
            }
            if(publicityLauncher.active()||maxLauncher.active()||handheldLauncher.active()||saturnLauncher.active()||naomiLauncher.active()||dreamcastLauncher.active())continue;
            if(maxReturnInput.blocked()){
                int count=0;const bool* keys=SDL_GetKeyboardState(&count);
                bool neutral=SDL_GetMouseState(nullptr,nullptr)==0&&!input.sample(0)&&!input.sample(1);
                for(int i=0;i<count&&neutral;++i)neutral=!keys[i];
                maxReturnInput.afterPump(neutral);
            }
            online->connection().poll(now/1000000);
            const bool match=online->info().in_match();
            menuMusic.update(!launched&&!match,muted?0:menuMusicVolume);
            if(match!=lastOnlineMatch){lastOnlineMatch=match;restartClock();if(match)menu.close();else if(online->info().busy())menu.open(true,"room");}
            if(!launched&&!match&&!menu.is_open()){menu.open();menu.select(carousel.selectedCard());}
            overlay.update(dt,menu);if(wasOpen&&!menu.is_open()){restartClock();blockActionButtons=true;}
            if(menu.is_open()&&menu.page()=="root")carousel.update(dt,menu.selection());
            if(match){
                auto& connection=online->connection();const auto target=rhk::deadline(gameClock,now,epoch,ticks).target;
                for(unsigned budget=0;ticks<target&&budget<8;++budget){
                    if(online->info().role==rhk::net::Role::Spectator){connection.catch_up();++ticks;}
                    else {auto pad=input.sample(0);if(blockActionButtons){if(!pad)blockActionButtons=false;pad=0;}if(connection.tick(menu.is_open()?0:pad))++ticks;else break;}
                }
                connection.catch_up();submitAudio(connection.take_audio());(void)connection.take_effects();
            }else if(menu.is_open()||!launched||online->info().busy()){feedback.stop();epoch=now-gameClock.time_ns(ticks);}
            else {auto target=rhk::deadline(gameClock,now,epoch,ticks).target;while(ticks<target){
                try{if(!advance({input.sample(0),input.sample(1)}))break;++ticks;}
                catch(const std::exception &e){
                    recoverGameError(e);break;
                }
            }}
            updatePreview(SDL_GetTicksNS());
            if(startup)startup->timeline().advance(std::uint64_t(dt*1000000000));
            if(now>=presentEpoch+display.time_ns(presentations)){render();if(startup)startup->drawSelectorFade();SDL_RenderPresent(renderer);++presentations;}
            SDL_Delay(1);
        }
    }
};
}
int main(int argc,char **argv) try {
    alpha::crash::initialize(argc?argv[0]:"AlphaAnthology","AlphaAnthology");
    const char *base=SDL_GetBasePath();
    if(!base)throw std::runtime_error("Cannot locate the application folder");
    const auto defaultData=std::filesystem::path(reinterpret_cast<const char8_t*>(base))/"data";
    std::filesystem::path data=defaultData/"alpha3",script,output,verifyMix;std::string menuPage;unsigned frames=0;bool menu=false,original=false,forceAspect=false,exerciseOptions=false,exerciseAudio=false,exerciseRecords=false,exerciseFeedback=false,exercisePause=false,exerciseCarousel=false,exerciseVideo=false,forceSize=false,forceFilter=false;int menuSelection=-1,width=1920,height=1080;alpha::DisplayMode requestedMode=alpha::DisplayMode::Wide;alpha::VideoFilter requestedFilter=alpha::VideoFilter::Normal2x;
    bool exerciseSaveIsolation=false,exerciseSaveIsolationCold=false;
    bool exerciseNativeGoldOptions=false,exerciseNativeGoldCold=false;bool exerciseMax=false,exerciseHyperMax=false,exerciseRecovery=false;std::string exerciseHandheld,launchKey;
    for(int i=1;i<argc;++i){std::string a=argv[i];if(a=="--verify-mix"&&i+1<argc){verifyMix=argv[++i];continue;}if(a=="--check-alpha3-upper-save-isolation"||a=="--check-alpha3-upper-save-isolation-cold"){exerciseSaveIsolation=true;exerciseSaveIsolationCold=a.ends_with("-cold");continue;}if((a=="--check-native-alpha-options-cold"||a=="--check-native-gold-options-cold"||a=="--check-native-alpha2-options-cold"||a=="--check-native-zero2alpha-options-cold"||a=="--check-native-alpha3-options-cold"||a=="--check-native-upper-options-cold"||a=="--check-native-hyper-options-cold"||a=="--check-native-gemfighter-options-cold")){exerciseNativeGoldOptions=true;exerciseNativeGoldCold=true;continue;}if((a=="--check-native-alpha-options"||a=="--check-native-gold-options"||a=="--check-native-alpha2-options"||a=="--check-native-zero2alpha-options"||a=="--check-native-alpha3-options"||a=="--check-native-upper-options"||a=="--check-native-hyper-options"||a=="--check-native-gemfighter-options")){exerciseNativeGoldOptions=true;continue;}if(a=="--check-game-recovery"){exerciseRecovery=true;continue;}if(a=="--launch-game"&&i+1<argc){launchKey=argv[++i];continue;}if(a=="--check-handheld-launch"&&i+1<argc){exerciseHandheld=argv[++i];continue;}if(a=="--check-max-launch"){exerciseMax=true;continue;}if(a=="--check-hyper-max-launch"){exerciseHyperMax=true;continue;}if(a=="--data"&&i+1<argc)data=argv[++i];else if(a=="--capture"&&i+1<argc)output=argv[++i];else if(a=="--frames"&&i+1<argc)frames=std::stoul(argv[++i]);else if(a=="--script"&&i+1<argc)script=argv[++i];else if(a=="--menu")menu=true;else if(a=="--check-video-controls")exerciseVideo=true;else if(a=="--filter"&&i+1<argc){std::string name=argv[++i];constexpr std::array names{"nearest","normal2x","bilinear","sharp","crt"};auto at=std::find(names.begin(),names.end(),name);if(at==names.end())throw std::runtime_error("Unknown video filter");requestedFilter=alpha::VideoFilter(at-names.begin());forceFilter=true;}else if(a=="--check-carousel-controls")exerciseCarousel=true;else if(a=="--check-option-controls")exerciseOptions=true;else if(a=="--check-audio-controls")exerciseAudio=true;else if(a=="--check-record-controls")exerciseRecords=true;else if(a=="--check-feedback-controls")exerciseFeedback=true;else if(a=="--check-pause-controls")exercisePause=true;else if(a=="--menu-select"&&i+1<argc)menuSelection=std::stoi(argv[++i]);else if(a=="--menu-page"&&i+1<argc)menuPage=argv[++i];else if(a=="--size"&&i+2<argc){forceSize=true;width=std::stoi(argv[++i]);height=std::stoi(argv[++i]);if(width<640||height<360||width>8192||height>8192)throw std::runtime_error("Invalid output size");}else if(a=="--original"||a=="--wide"||a=="--integer"){requestedMode=a=="--wide"?alpha::DisplayMode::Wide:a=="--integer"?alpha::DisplayMode::IntegerPixels:alpha::DisplayMode::Authentic;forceAspect=true;}else throw std::runtime_error("Invalid command-line option");}
#ifdef ALPHA_COLLECTION_HYPER_MAX
    const auto portableMax=defaultData/"hyper-max";
    std::error_code dataError;
    if(data==defaultData/"alpha3"&&(launchKey=="hyper-max"||
       (launchKey.empty()&&!std::filesystem::is_regular_file(data/"program.bin",dataError)&&
        std::filesystem::is_directory(portableMax,dataError)))){
        const auto missing=missingHyperMaxFile(portableMax);
        if(!missing.empty())throw std::runtime_error(hyperMaxMissingNotice(missing));
        data=portableMax;
        if(launchKey.empty())launchKey="hyper-max";
    }
#endif
    alpha::crash::select(data.filename().string().c_str(),"load game data");
    SDL_SetMainReady();
    if(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO|SDL_INIT_GAMEPAD))throw std::runtime_error(SDL_GetError());
    const bool normalStartup=verifyMix.empty()&&!exerciseSaveIsolation&&!exerciseNativeGoldOptions&&output.empty()&&launchKey.empty()&&!exerciseRecovery&&!exerciseMax&&!exerciseHyperMax&&exerciseHandheld.empty()&&!exerciseCarousel&&!exerciseVideo;
    alpha::CollectionStartup startupOptions;
    if(normalStartup){
        auto path=SDL_GetPrefPath("NativeRecomp","AlphaAnthology");
        if(!path)throw std::runtime_error(SDL_GetError());
        const auto dir=std::filesystem::path(reinterpret_cast<const char8_t*>(path));
        SDL_free(path);
        startupOptions=alpha::CollectionStartup::read(dir);
    }
    auto window=SDL_CreateWindow(ALPHA_COLLECTION_TITLE,width,height,startupOptions.flags(normalStartup&&!forceSize));
    if(!window&&startupOptions.fullscreen.value_or(false)){
        window=SDL_CreateWindow(ALPHA_COLLECTION_TITLE,width,height,SDL_WINDOW_RESIZABLE);
    }
    if(!window)throw std::runtime_error(SDL_GetError());SDL_SetWindowMinimumSize(window,640,360);
    const char* rendererName=output.empty()&&verifyMix.empty()?nullptr:"software";
#ifdef _WIN32
    rendererName="direct3d11";
#endif
    auto renderer=SDL_CreateRenderer(window,rendererName);if(!renderer)throw std::runtime_error(SDL_GetError());SDL_SetRenderVSync(renderer,1);
    std::unique_ptr<alpha::StartupSequence> startup;
    bool continueStartup=true;
    if(normalStartup){startup=std::make_unique<alpha::StartupSequence>(renderer,data.parent_path()/"menu",startupOptions.intro);continueStartup=startup->run();}
    if(continueStartup){App app(window,renderer,std::make_shared<alpha::Assets>(data),forceSize,normalStartup&&!forceSize?&startupOptions:nullptr,startup?startup->liveFullscreen():std::nullopt);if(!launchKey.empty())app.launchGame(launchKey);if(exerciseNativeGoldOptions)app.checkNativeOptions(output,exerciseNativeGoldCold);if(exerciseSaveIsolation)app.checkAlpha3UpperSaveIsolation182(output,exerciseSaveIsolationCold);if(exerciseRecovery)app.checkGameRecovery();if(forceAspect)app.displayMode(requestedMode);if(forceFilter)app.videoFilter(requestedFilter);if(exerciseMax){app.checkMaxLaunch(script,output.empty()?std::filesystem::path("MAX_Desktop_Integrated.bmp"):output.parent_path()/"MAX_Desktop_Integrated.bmp");script.clear();}if(!exerciseHandheld.empty())app.checkHandheldLaunch(exerciseHandheld);if(exerciseCarousel)app.checkCarouselControls();if(exerciseHyperMax)app.checkHyperMaxLaunch();if(exerciseVideo&&output.empty())app.checkVideoControls();if(!verifyMix.empty())app.checkMix(verifyMix);else if(exerciseNativeGoldOptions||exerciseSaveIsolation||(exerciseHyperMax&&output.empty())){}else if(output.empty())app.run(startup.get());else app.capture(frames,script,output,menu,menuPage,exerciseOptions,exerciseAudio,exerciseRecords,exerciseFeedback,exercisePause,menuSelection,exerciseVideo);}
    startup.reset();
    SDL_DestroyRenderer(renderer);SDL_DestroyWindow(window);SDL_Quit();alpha::crash::finish();return 0;
} catch(const std::exception &e){alpha::crash::report(e.what());std::cerr<<e.what()<<"\n";
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,ALPHA_COLLECTION_TITLE,e.what(),nullptr);
    return 2;}
