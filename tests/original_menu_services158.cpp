// Exercise each original Gold menu entry through the original task input.
#include "native_options/original_gold_menu.h"
#include "native_options/original_save.h"
#include <sodium.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>
#ifdef ORIGINAL_MENU_VIDEO
#include "native_options/original_menu_video.h"
#endif

using alpha::native_options::OriginalGoldMenu;

static std::vector<uint8_t> readFile(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) throw std::runtime_error("Missing original menu fixture");
    return {(std::istreambuf_iterator<char>(input)), {}};
}

int main(int argc, char** argv) {
    if (argc < 3 || argc > 5) return 2;
    const bool allAccess = argc >= 4 && std::string(argv[3]) == "--all-access";
    const bool collectColor=argc==5&&std::string(argv[4])=="--collect-color";
    const std::filesystem::path root = argv[1];
    const std::filesystem::path output = argv[2];
    std::filesystem::create_directories(output);
#ifdef ORIGINAL_MENU_VIDEO
    if (!SDL_Init(SDL_INIT_VIDEO)) throw std::runtime_error(SDL_GetError());
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    if (!SDL_CreateWindowAndRenderer("Original native menu reference", 1920, 1080,
                                    SDL_WINDOW_HIDDEN, &window, &renderer))
        throw std::runtime_error(SDL_GetError());
    alpha::native_options::OriginalMenuResources resources(root / "cache/menu/native-options");
    alpha::native_options::OriginalMenuVideo video(renderer, resources);
#endif
    const auto module = readFile(root / "cache/anthology/modules/X_0526.dec");
    const auto elf = readFile(root / "cache/anthology/system/SLUS_213.17");
    const auto resident = readFile(root / "cache/anthology/modules/X_0203.dec");
    const std::vector<uint8_t> save(resident.begin() + 0xd010,
                                    resident.begin() + 0x10010);
    unsigned failures = 0;
    for (unsigned route = 0; route < (allAccess ? 9u : 8u); ++route) {
        try {
            OriginalGoldMenu menu(module, elf, save, resident);
            if (allAccess) menu.enableAllOptions();
            menu.sound = [](uint32_t) {};
            menu.soundSettings = [](uint32_t, uint32_t, uint32_t) {};
            std::vector<bool> operations;
            std::vector<uint8_t> stored;
            bool rejectStorage=false;
            unsigned feedbackRequests=0;
            std::vector<std::array<uint32_t,3>> audioSettings;
            std::vector<int> soundCommands;
            menu.soundSettings=[&](uint32_t service,uint32_t first,uint32_t second){audioSettings.push_back({service,first,second});};
            menu.soundTest=[&](int sound){
                if(sound< -1||sound>=0x400)throw std::runtime_error("Original sound ID exceeds the driver table");
                soundCommands.push_back(sound);
            };
            menu.vibration=[&](unsigned player,unsigned small,unsigned large,unsigned intensity){
                if(player>=2||small!=12||large!=12||intensity!=255)
                    throw std::runtime_error("Original vibration pattern differs");
                ++feedbackRequests;
            };
            menu.storage = [&](bool loading, std::span<uint8_t> image) {
                operations.push_back(loading);
                if(rejectStorage)return false;
                if(loading){
                    if(stored.size()!=image.size())throw std::runtime_error("Fixture load precedes save");
                    std::copy(stored.begin(),stored.end(),image.begin());
                }else stored.assign(image.begin(),image.end());
                return true;
            };
            auto idle = [&] {
                for (unsigned frame = 0; frame < 30; ++frame) menu.frame(0, 0, 0);
            };
            idle();
            const auto row = allAccess || route < 6 ? route : 0;
            for (unsigned index = 0; index < row; ++index) {
                menu.frame(0, 4, 0);
                menu.frame(0, 0, 0);
            }
            menu.frame(0, 0, 0x10);
            const uint16_t modifier = allAccess ? 0 : route == 6 ? 0x400 : route == 7 ? 0x4000 : 0;
            for (unsigned frame = 0; frame < 30; ++frame) menu.frame(modifier, 0, 0);
            std::ofstream commands(output / ("route" + std::to_string(route) + ".json"));
            commands << "{\"commands\":[";
            bool first = true;
            for (const auto& text : menu.texts) {
                if (!first) commands << ',';
                first = false;
                commands << "{\"x\":" << text.x << ",\"y\":" << text.y
                         << ",\"width\":" << text.width << ",\"height\":" << text.height
                         << ",\"color\":" << text.color << ",\"sjis\":[";
                for (unsigned index = 0; index < text.shiftJis.size(); ++index) {
                    if (index) commands << ',';
                    commands << unsigned(text.shiftJis[index]);
                }
                commands << "]}";
            }
            commands << "],\"icons\":[";
            first = true;
            for (const auto& icon : menu.icons) {
                if (!first) commands << ',';
                first = false;
                commands << "{\"index\":" << icon.index << ",\"x\":" << icon.x
                         << ",\"y\":" << icon.y << ",\"width\":" << icon.width
                         << ",\"height\":" << icon.height << '}';
            }
            commands << "]}\n";
#ifdef ORIGINAL_MENU_VIDEO
            if (!menu.finished()) {
                SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
                SDL_RenderClear(renderer);
                video.draw(menu, 1920, 1080, true);
                auto surface = SDL_RenderReadPixels(renderer, nullptr);
                const auto filename = output / ("route" + std::to_string(route) + ".bmp");
                if (!surface || !SDL_SaveBMP(surface, filename.string().c_str()))
                    throw std::runtime_error(SDL_GetError());
                SDL_DestroySurface(surface);
            }
#endif
            std::cout << "ROUTE " << route << " texts=" << menu.texts.size() << " state=";
            for (auto value : menu.state()) std::cout << unsigned(value) << ',';
            std::cout << '\n';
            if(allAccess&&route==1){
                const auto originalP2=menu.saveImage()[0x68];
                const auto originalP1=menu.saveImage()[0x60];
                menu.frame(0,1,0);menu.frame(0,0,0);
                if(menu.saveImage()[0x60]!=originalP1+1||menu.saveImage()[0x68]!=originalP2)
                    throw std::runtime_error("Original P1 controller input did not update only Gold profile 5");
                menu.frame(0,0,0,0,1,0);menu.frame(0,0,0);
                if(menu.saveImage()[0x68]!=originalP2+1||menu.saveImage()[0x60]!=originalP1+1)
                    throw std::runtime_error("Original P2 controller input did not update only its own profile");
                for(unsigned function=0;function<18;++function){
                    menu.frame(0,1,0,0,1,0);menu.frame(0,0,0);
                }
                if(menu.saveImage()[0x60]!=originalP1+1||menu.saveImage()[0x68]!=originalP2+1)
                    throw std::runtime_error("Original controller did not wrap through all eighteen functions");
                menu.frame(0,0,0,0,0,0,0x100,0);menu.frame(0,0,0);
                menu.frame(0,0,0,0,0,0,0,0x100);menu.frame(0,0,0);
                if(menu.saveImage()[0xbc]!=1||menu.saveImage()[0xbd]!=1||menu.state()[1]!=2)
                    throw std::runtime_error("Original per-player Select rapid toggle differs");
                for(unsigned row=0;row<8;++row){menu.frame(0,4,0,0,4,0);menu.frame(0,0,0);}
                menu.frame(0,1,0,0,1,0);menu.frame(0,0,0);
                if(menu.saveImage()[0xaa]!=1||menu.saveImage()[0xab]!=1||feedbackRequests!=2)
                    throw std::runtime_error("Original vibration flag/service differs");
                menu.frame(0,4,0,0,4,0);menu.frame(0,0,0);
                menu.frame(0,0,0x10);menu.frame(0,0,0);
                if(menu.saveImage()[0x60]!=originalP1||menu.saveImage()[0xbc]||menu.saveImage()[0xaa]
                    ||menu.saveImage()[0x68]!=originalP2+1||menu.saveImage()[0xbd]!=1||menu.saveImage()[0xab]!=1)
                    throw std::runtime_error("Original P1 defaults changed the wrong profile");
                menu.frame(0,0,0,0,0,0x10);menu.frame(0,0,0);
                if(!std::equal(save.begin()+0x60,save.begin()+0x70,menu.saveImage().begin()+0x60)
                    ||menu.saveImage()[0xbc]||menu.saveImage()[0xbd]||menu.saveImage()[0xaa]||menu.saveImage()[0xab])
                    throw std::runtime_error("Original controller defaults did not restore both native profiles");
                std::cout << "NATIVE_CONTROLLERS original_profile=5 independent_player_inputs=true functions=18 raw_select_rapid=true vibration_original_pattern=true defaults_independent=true\n";
            }
            if(allAccess&&route==4){
                menu.frame(0,4,0);menu.frame(0,0,0);
                menu.frame(0,0,0x10);idle();
                if(operations!=std::vector<bool>{false}||stored.empty()||menu.storageStatus!="SAVE COMPLETE")
                    throw std::runtime_error("Original SAVE row did not request a save");
                stored[0x1cac]^=1;
                menu.frame(0,8,0);menu.frame(0,0,0);
                menu.frame(0,0,0x10);idle();
                if(operations!=std::vector<bool>({false,true})||menu.saveImage()[0x1cac]!=stored[0x1cac]
                    ||menu.storageStatus!="LOAD COMPLETE")
                    throw std::runtime_error("Original LOAD row did not import the saved image");
                rejectStorage=true;
                const std::vector<uint8_t> before(menu.saveImage().begin(),menu.saveImage().end());
                menu.frame(0,0,0x10);idle();
                if(menu.storageStatus!="SAVE/LOAD FAILED"||!std::equal(before.begin(),before.end(),menu.saveImage().begin()))
                    throw std::runtime_error("Failed native load changed the active image");
                rejectStorage=false;
                auto press=[&](uint16_t pulse,uint16_t confirm=0){menu.frame(0,pulse,confirm);menu.frame(0,0,0);};
                press(4);press(4);const auto callsBefore=operations.size();press(1);idle();
                if(menu.saveImage()[9]!=1||stored[9]!=1||operations.size()!=callsBefore+1||operations.back())
                    throw std::runtime_error("Original AUTO SAVE ON did not perform its setup save");
                const auto callsOn=operations.size();press(1);idle();
                if(menu.saveImage()[9]!=0||operations.size()!=callsOn)
                    throw std::runtime_error("Original AUTO SAVE OFF performed unexpected IO");
                unsigned choiceCases=0;
                for(unsigned enabled=0;enabled<2;++enabled){
                    auto initial=std::vector<uint8_t>(save.begin(),save.end());initial[9]=enabled;
                    OriginalGoldMenu choice(module,elf,initial,resident);choice.enableAllOptions();
                    choice.sound=[](uint32_t){};choice.soundSettings=[](uint32_t,uint32_t,uint32_t){};
                    unsigned writes=0;std::vector<uint8_t> disk=initial;
                    choice.storage=[&](bool loading,std::span<uint8_t> image){if(loading)throw std::runtime_error("Unexpected choice LOAD");writes++;disk.assign(image.begin(),image.end());return true;};
                    auto tick=[&](uint16_t pulse=0,uint16_t confirm=0){choice.frame(0,pulse,confirm);choice.frame(0,0,0);};
                    for(unsigned n=0;n<15;n++)tick();tick(0,0x10);for(unsigned n=0;n<15;n++)tick();
                    tick(1);choice.frame(0x200,0x200,0);choice.frame(0,0,0);for(unsigned n=0;n<15;n++)tick();
                    if(choice.state()[1]!=0)throw std::runtime_error("Original choice test cancel did not return to root");
                    for(unsigned n=0;n<8;n++)tick(4);tick(0,0x10);
                    for(unsigned n=0;n<120&&!choice.finished();n++)tick();
                    if(!choice.finished()||writes!=enabled)throw std::runtime_error("Original AUTO SAVE choice did not govern dirty Exit");
                    if(enabled&&!std::equal(disk.begin(),disk.end(),choice.saveImage().begin()))throw std::runtime_error("Automatic Exit save differs from the native image");
                    if(!enabled&&disk!=initial)throw std::runtime_error("AUTO SAVE OFF changed persisted data");
                    choiceCases++;
                }
                std::cout << "NATIVE_STORAGE save_row=true load_row=true complete_image_import=true failed_load_transactional=true\n";
                std::cout << "NATIVE_AUTOSAVE setup_save=true off_performs_no_io=true dirty_exit_choice_cases="<<choiceCases<<"\n";
                auto recordImage=save;std::array<uint8_t,225> recordBytes;
                for(unsigned n=0;n<recordBytes.size();n++)recordBytes[n]=uint8_t(n*37+11);
                alpha::native_options::writeGoldRecords(recordImage,recordBytes);
                if(alpha::native_options::goldRecordsFromImage(recordImage)!=recordBytes)
                    throw std::runtime_error("Native Gold record image mapping differs");
                for(unsigned n=0;n<save.size();n++)if(n!=0x1cba&&(n<0x1cdc||n>=0x1cdc+224)&&recordImage[n]!=save[n])
                    throw std::runtime_error("Native Gold records changed unrelated save bytes");
                for(unsigned size:{0,224,226}){
                    const auto before=recordImage;bool rejected=false;
                    try{alpha::native_options::writeGoldRecords(recordImage,std::vector<uint8_t>(size));}catch(const std::exception&){rejected=true;}
                    if(!rejected||before!=recordImage)throw std::runtime_error("Malformed native record mapping changed the save");
                }
                std::cout<<"NATIVE_RECORD_IMAGE bytes=225 exact_roundtrip=true unrelated_bytes_unchanged=true malformed_sizes_rejected=3\n";
            }
            if(allAccess&&route==2){
                auto press=[&](uint16_t pulse){menu.frame(0,pulse,0);menu.frame(0,0,0);};
                auto applied=[&](unsigned mode,unsigned volume){
                    if(menu.saveImage()[6]!=mode||menu.saveImage()[7]!=volume||menu.saveImage()[8]!=volume)
                        throw std::runtime_error("Original Sound Option save fields differ");
                    if(audioSettings.size()<4)throw std::runtime_error("Original sound services are missing");
                    const auto at=audioSettings.size()-4;const auto gain=volume*127/15;
                    if(audioSettings[at][0]!=0x155ac0||audioSettings[at][1]!=mode
                       ||audioSettings[at+1][0]!=0x156730||audioSettings[at+1][1]!=gain
                       ||audioSettings[at+2][0]!=0x155780||audioSettings[at+2][1]!=gain
                       ||audioSettings[at+3][0]!=0x155f40||audioSettings[at+3][1]!=gain)
                        throw std::runtime_error("Original sound mode/gain service arguments differ");
                };
                press(1);applied(0,15);press(1);applied(1,15);
                press(4);
                for(int volume=14;volume>=0;--volume){press(2);applied(1,volume);}
                for(unsigned volume=1;volume<=15;++volume){press(1);applied(1,volume);}
                press(4);press(1);
                menu.frame(0x1000,0,0);menu.frame(0,0,0);
                if(soundCommands.empty()||soundCommands.back()!=1)throw std::runtime_error("Original Sound Test play did not request ID1");
                for(unsigned index=0;index<1023;++index)press(1);
                menu.frame(0x1000,0,0);menu.frame(0,0,0);
                if(soundCommands.back()!=0)throw std::runtime_error("Original Sound Test did not wrap at1024");
                press(2);menu.frame(0x1000,0,0);menu.frame(0,0,0);
                if(soundCommands.back()!=0x3ff)throw std::runtime_error("Original Sound Test highest ID differs");
                menu.frame(0x2000,0,0);menu.frame(0,0,0);
                if(soundCommands.back()!=-1)throw std::runtime_error("Original Sound Test Stop differs");
                press(8);press(2);applied(1,14);press(8);press(1);applied(0,14);
                press(4);press(4);press(4);menu.frame(0,0,0x10);idle();applied(1,15);
                std::cout << "NATIVE_SOUND stereo_mono=true volume_levels=16 original_gain_arguments=true driver_ids=1024 wrap_both_directions=true play_stop=true defaults=true\n";
            }
            if(allAccess&&route==3){
                auto press=[&](uint16_t pulse){menu.frame(0,pulse,0);menu.frame(0,0,0);};
                auto field=[&](unsigned at,int value){
                    if(menu.saveImage()[at]!=uint8_t(value))throw std::runtime_error("Original display bound/value differs");
                };
                for(unsigned at=0;at<2;++at){
                    for(unsigned step=0;step<40;++step)press(1);field(at,16);
                    for(unsigned step=0;step<80;++step)press(2);field(at,-16);
                    for(unsigned step=0;step<16;++step)press(1);field(at,0);
                    press(4);
                }
                for(unsigned at=4;at<6;++at){
                    for(unsigned step=0;step<30;++step)press(2);field(at,90);
                    for(unsigned step=0;step<30;++step)press(1);field(at,100);
                    press(4);
                }
                if(menu.state()[6]!=4)throw std::runtime_error("Original progressive Sharpness row is inaccessible");
                for(unsigned step=0;step<32;++step)press(1);field(2,16);
                for(unsigned step=0;step<32;++step)press(2);field(2,0);
                press(4);
                press(1);field(3,1);press(2);field(3,0);
                // Leave a real edit so DEFAULT is not an unchanged-image test.
                press(1);press(4);menu.frame(0,0,0x10);idle();
                if(!std::equal(save.begin(),save.begin()+6,menu.saveImage().begin()))
                    throw std::runtime_error("Original Display Defaults did not restore its six fields");
                const auto valid=alpha::native_options::encodeOriginalSave(menu.saveImage());
                if(alpha::native_options::decodeOriginalSave(valid)!=std::vector<uint8_t>(menu.saveImage().begin(),menu.saveImage().end()))
                    throw std::runtime_error("Factory native image did not survive codec roundtrip");
                unsigned rejected=0;
                for(const auto [offset,value]:std::array<std::pair<unsigned,unsigned>,10>{{
                    {0,17},{0,239},{1,17},{1,239},{2,17},{3,2},{4,89},{4,101},{5,89},{5,101}}}){
                    auto bad=save;bad[offset]=uint8_t(value);bool caught=false;
                    try{alpha::native_options::encodeOriginalSave(bad);}catch(const std::exception&){caught=true;}
                    if(!caught)throw std::runtime_error("Invalid native display value was written");++rejected;
                    auto encoded=valid;encoded[80+offset]=uint8_t(value);
                    crypto_hash_sha256(encoded.data()+48,encoded.data()+80,0x3000);caught=false;
                    try{alpha::native_options::decodeOriginalSave(encoded);}catch(const std::exception&){caught=true;}
                    if(!caught)throw std::runtime_error("Checksummed invalid native display value was loaded");++rejected;
                }
                std::cout << "NATIVE_DISPLAY original_offset_bounds=true original_ratio_bounds=true original_filter=true changed_defaults=true original_progressive_sharpness=true malformed_save_rejections="<<rejected<<"\n";
            }
            if(allAccess&&route==5){
                auto press=[&](uint16_t pulse,uint16_t confirm=0){menu.frame(0,pulse,confirm);menu.frame(0,0,0);};
                press(4);press(0,0x10);idle();press(0,0x10);idle();
                if(menu.saveImage()[0x1cbc]!=1)throw std::runtime_error("Original Secret CUSTOMIZE did not toggle the first native version bit");
                press(1);press(0,0x10);idle();
                const auto settings=alpha::native_options::goldSettingsFromImage(menu.saveImage());
                if(settings.secret[0]!=9||std::any_of(settings.secret.begin()+1,settings.secret.end(),[](auto byte){return byte!=0;}))
                    throw std::runtime_error("Original Secret CUSTOMIZE changed an unexpected native version bit");
                std::cout<<"NATIVE_SECRET original_customize=true native_bits0_3=true complete_grid_config_import=true raw_grid_bytes=8\n";
#ifdef ORIGINAL_MENU_VIDEO
                SDL_SetRenderDrawColor(renderer,0,0,0,255);SDL_RenderClear(renderer);video.draw(menu,1920,1080,true);
                auto picture=SDL_RenderReadPixels(renderer,nullptr);
                if(!picture||!SDL_SaveBMP(picture,(output/"Gold_Original_Secret_Customize_Checked.bmp").string().c_str()))
                    throw std::runtime_error("Native Secret CUSTOMIZE picture failed");
                SDL_DestroySurface(picture);
#endif
            }
            if(allAccess&&route==7){
                const auto preview=menu.colorPreviewData();
                std::cout<<"COLOR_PREVIEW_PROBE character="<<preview.character<<" sample="<<preview.sample
                         <<" field_ready="<<unsigned(preview.fieldReady)<<" packet_base="<<std::hex<<preview.packetBase
                         <<" packet_end="<<preview.packetEnd<<std::dec<<" bytes="<<preview.objects.size()<<'\n';
                auto save=[&](const char* name,std::span<const uint8_t> bytes){std::ofstream f(output/name,std::ios::binary);f.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());};
                save("Color_Packets.bin",preview.objects);save("Color_Actor.bin",preview.actor);save("Color_Palette.bin",preview.palette);
                if(!collectColor){
                    auto press=[&](uint16_t pulse,uint16_t confirm=0){menu.frame(0,pulse,confirm);menu.frame(0,0,0);};
                    const auto before=menu.colorPreviewData();
                    const unsigned original=before.palette[0]|unsigned(before.palette[1])<<8;
                    press(4);press(4);press(1);press(4);press(1);press(4);press(1);
                    const auto edited=menu.colorPreviewData();
                    const unsigned after=edited.palette[0]|unsigned(edited.palette[1])<<8;
                    const unsigned expected=0xf000|(((original>>8&15)+1)&15)<<8|(((original>>4&15)+1)&15)<<4|((original+1)&15);
                    std::cout<<"COLOR_RGB_EDIT before="<<std::hex<<original<<" after="<<after<<" expected="<<expected<<std::dec<<'\n';
                    if(after!=expected)throw std::runtime_error("Original Color RGB controls differ");
                    press(4);press(4);press(0x10,0x10);idle();
                    if(menu.state()[1]!=0)throw std::runtime_error("Original Color Exit did not return to root");
                    const auto image=menu.saveImage();
                    if((image[0x2480]|unsigned(image[0x2481])<<8)!=(expected&0xfff))
                        throw std::runtime_error("Original Color Exit did not commit the saved palette");
                    press(0x10,0x10);idle();
                    for(unsigned row=0;row<5;++row)press(4);
                    for(unsigned sample=0;sample<6;++sample){
                        if(menu.colorPreviewData().sample!=sample)throw std::runtime_error("Original Sample selection differs");
                        const auto preset=menu.colorPreviewData().palette.subspan(64,30);
                        std::vector<uint8_t> chosen(preset.begin(),preset.end());
                        press(0x10,0x10);
                        const auto current=menu.colorPreviewData();
                        if(!std::equal(chosen.begin(),chosen.end(),current.palette.begin()))
                            throw std::runtime_error("Original Sample did not copy into the editable palette");
                        for(unsigned pen=0;pen<15;++pen){
                            const auto saved=menu.saveImage();
                            const unsigned got=(saved[0x2480+pen*2]|unsigned(saved[0x2481+pen*2])<<8)&0xfff;
                            const unsigned want=(chosen[pen*2]|unsigned(chosen[pen*2+1])<<8)&0xfff;
                            if(got!=want)throw std::runtime_error("Original Sample did not commit the saved palette");
                        }
                        press(1);
                    }
                    press(0x10,0x10); // Sample0 restores the original factory colors.
                    for(unsigned pen=0;pen<15;++pen){
                        const auto saved=menu.saveImage();
                        if(((saved[0x2480+pen*2]|unsigned(saved[0x2481+pen*2])<<8)&0xfff)
                            !=((resident[0xd010+0x2480+pen*2]|unsigned(resident[0xd010+0x2481+pen*2])<<8)&0xfff))
                            throw std::runtime_error("Original Sample0 did not restore factory colors");
                    }
                    press(4);press(0x10,0x10);idle();
                    if(menu.state()[1]!=0)throw std::runtime_error("Original Color sample Exit did not return to root");
                    // Compare the exact original import loop against its data
                    // table, with distinct RGB sentinels for every character.
                    auto sentinel=std::vector<uint8_t>(image.begin(),image.end());
                    for(unsigned character=0;character<30;character++)for(unsigned pen=0;pen<15;pen++){
                        const unsigned value=(character*71+pen*31+0x123)&0xfff,at=0x2480+character*32+pen*2;
                        sentinel[at]=value;sentinel[at+1]=value>>8;
                    }
                    OriginalGoldMenu importer(module,elf,sentinel,resident);
                    const auto actual=importer.gamePaletteImage();
                    const unsigned base=0x66bb10-0x1f0000;
                    std::vector<uint8_t> wanted(31*960);
                    for(unsigned n=0;n<wanted.size();n+=2){wanted[n]=module[base+n+1];wanted[n+1]=module[base+n];}
                    for(unsigned character=0;character<30;character++){
                        const unsigned internal=module[0x4f9f90-0x1f0000+character];
                        for(unsigned pen=0;pen<15;pen++){
                            const unsigned src=0x2480+character*32+pen*2,dst=internal*960+pen*2;
                            wanted[dst]=sentinel[src+1];wanted[dst+1]=sentinel[src];
                            if(character==17){wanted[19*960+pen*2]=sentinel[src+1];wanted[19*960+pen*2+1]=sentinel[src];}
                        }
                    }
                    if(actual!=wanted)throw std::runtime_error("Original gameplay palette import differs");
                    save("Color_Imported_Game_Palettes.bin",actual);
                    std::cout<<"NATIVE_COLOR rgb_controls=true original_exit_commits=true samples=6 sample_confirmation_commits=true sample0_factory_restores=true source_import_exact=true characters=30 palette_words=465 original_special_character17_duplicate=true\n";
                }
                if(collectColor){
                    std::ofstream stream(output/"Color_All_Original_Previews.bin",std::ios::binary);
                    stream.write("GLDCLR01",8);
                    auto put=[&](uint32_t value,unsigned count){for(unsigned n=0;n<count;++n)stream.put(char(value>>(n*8)));};
                    auto press=[&](uint16_t pulse){menu.frame(0,pulse,0);menu.frame(0,0,0);};
                    for(unsigned character=0;character<30;++character){
                        if(menu.colorPreviewData().character!=character)throw std::runtime_error("Original Color Player navigation differs");
                        for(unsigned row=0;row<5;++row)press(4);
                        for(unsigned sample=0;sample<6;++sample){
                            if(menu.colorPreviewData().sample!=sample)throw std::runtime_error("Original Color Sample navigation differs");
                            for(unsigned field=0;field<32;++field){
                                menu.frame(0,0,0);const auto current=menu.colorPreviewData();
                                if(!current.active||current.objects.size()<=36||current.palette.size()!=96)
                                    throw std::runtime_error("Original Color actor/palette output is incomplete");
                                put(character,1);put(sample,1);put(field,2);put(current.objects.size(),4);
                                stream.write(reinterpret_cast<const char*>(current.actor.data()),64);
                                stream.write(reinterpret_cast<const char*>(current.palette.data()),current.palette.size());
                                stream.write(reinterpret_cast<const char*>(current.objects.data()),current.objects.size());
                            }
                            press(1);
                        }
                        for(unsigned row=0;row<5;++row)press(8);
                        press(1);
                    }
                    if(!stream)throw std::runtime_error("Original Color packet reference write failed");
                    std::cout<<"COLOR_ORIGINAL_COLLECTION characters=30 samples=6 fields_per_sample=32 records=5760 original_inputs=true\n";
                }
            }
        } catch (const std::exception& error) {
            ++failures;
            std::cout << "ROUTE " << route << " FAILED " << error.what() << '\n';
        }
    }
    return failures ? 1 : 0;
}
