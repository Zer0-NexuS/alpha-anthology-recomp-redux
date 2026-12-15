// Private actual original Hyper frontend checks, included inside App.
    void checkOriginalHyperOptions183(const std::filesystem::path& output,bool coldRead=false){
        using namespace alpha::native_options;
        auto need=[](bool b,const char*s){if(!b)throw std::runtime_error(s);};
        auto read=[](const std::filesystem::path&p){std::ifstream f(p,std::ios::binary);if(!f)throw std::runtime_error("Missing Hyper persisted fixture");return std::vector<uint8_t>{std::istreambuf_iterator<char>(f),{}};};
        need(assets->hyper&&assets->hasNativeOptions()&&!assets->hasRecordOverlay(),"Hyper original menu capability differs");
        std::filesystem::create_directories(output);
        auto tick=[&](uint64_t p1=0,uint64_t p2=0){need(advance({p1,p2},false),"Hyper original input stopped");};
        auto idle=[&](unsigned n=30){while(n--)tick();};auto press=[&](uint64_t p1,uint64_t p2=0){tick(p1,p2);tick();};
        auto snap=[&](const char*name){render();auto*s=SDL_RenderReadPixels(renderer,nullptr);need(s,"Hyper original menu capture failed");const bool ok=SDL_SaveBMP(s,(output/name).string().c_str());SDL_DestroySurface(s);need(ok,"Hyper original picture write failed");};
        if(assets->hyperMax){
            need(originalSavePath().parent_path()==alpha::hyperMaxSaveDirectory(preferences),
                 "HYPER MAX Options save is outside its own folder");
            need(originalMenuResources->directory==assets->tables.parent_path()/"native-options",
                 "HYPER MAX Options loaded resources outside its own data folder");
            if(coldRead){
                const auto expected=decodeOriginalSave(read(output/"Hyper_MAX_Options_Save.dat"));
                need(originalSaveImage==expected&&game.hyperOptions()==hyperSettingsFromImage(expected),
                     "HYPER MAX Options did not reload its own save");
                std::cout<<"HYPER_MAX_OPTIONS_COLD own_settings_reloaded=true\n";
                return;
            }
            launched=true;menu.close(true);
            idle(90);press(0x400);idle(38);press(4);idle(33);press(4);idle(43);
            need(game.machine().Read8(assets->modeCursor())==5,"HYPER MAX could not select Option");
            press(0x10);
            for(unsigned n=0;n<120&&!originalMenu;++n)tick();
            need(originalMenu&&!menu.is_open(),"HYPER MAX Option did not start");
            idle();
            snap("Hyper_MAX_Options.bmp");
            auto root=[&]{
                for(unsigned n=0;n<4&&originalMenu->state()[1]!=0;++n){press(0x100);idle();}
                need(originalMenu->state()[1]==0,"HYPER MAX could not return to Options root");
            };
            auto open=[&](unsigned route){
                root();
                for(unsigned n=0;n<10&&originalMenu->state()[4]!=route;++n)press(4);
                need(originalMenu->state()[4]==route,"HYPER MAX could not select Options page");
                press(0x80);idle();
            };
            open(0);
            const auto oldDifficulty=hyperSettingsFromImage(originalMenu->saveImage()).values[0];
            press(1);
            need(hyperSettingsFromImage(originalMenu->saveImage()).values[0]==(oldDifficulty+1)%8,
                 "HYPER MAX could not change difficulty");
            open(4);press(4);press(0x80);idle();
            need(originalMenu->storageStatus=="SAVE COMPLETE","HYPER MAX Options Save failed");
            saveBinary(output/"Hyper_MAX_Options_Save.dat",read(originalSavePath()));
            const auto expected=hyperSettingsFromImage(originalMenu->saveImage());
            open(7);
            for(unsigned n=0;n<180&&originalMenu;++n)tick();
            idle(30);
            need(!originalMenu&&game.hyperOptions()==expected&&game.machine().Read16(0xff8000)==4,
                 "HYPER MAX Options Exit did not return to title with the new settings");
            need(!game.machine().cpu.interpreted,"HYPER MAX Options used interpreted code");
            std::cout<<"HYPER_MAX_OPTIONS_PASS entered=true difficulty_changed=true own_save=true exited=true interpreted=0\n";
            return;
        }
        if(coldRead){
            const auto expected=decodeOriginalSave(read(output/"Hyper_Expected_Native_Save.dat"));
            need(originalSaveImage==expected&&game.hyperOptions()==hyperSettingsFromImage(expected),"Hyper complete native image/settings did not survive separate process");
            OriginalGoldMenu importer(originalMenuResources->module,originalMenuResources->elf,expected,originalMenuResources->resident,&hyperMenuDefinition(),originalMenuResources->externalData);
            const auto colors=importer.gamePaletteImage();for(unsigned n=0;n<colors.size();n++)need(game.machine().Read8(0x12b3a0+n)==colors[n],"Hyper conditional palette cold import differs");
            need(originalMono==(expected[6]==0)&&audio&&std::abs(SDL_GetAudioStreamGain(audio)-float(unsigned(expected[7])*127/15)/127)<0.000001f,"Hyper sound preferences did not survive separate process");
            const auto projection=nativeDisplay();need(projection.firstCircuitAlpha==(16-expected[2])*8&&projection.linear==bool(expected[3])&&projection.sceneWidth==640u*expected[4]/100&&projection.sceneHeight==448u*expected[5]/100,"Hyper display preferences did not survive separate process");
            launched=true;menu.close(true);game.machine().drawing=false;idle(610);need(!records&&!recordsInstalled,"Hyper installed another title's record service");
            for(unsigned n=0;n<32;n++)need(game.machine().Read8((0xff437cu+n)^1u)==game.hyperOptions().playerSecret[n],"Hyper cold initialization lost extended Secret bytes");
            need(game.machine().Read16(0xff43b0)==game.hyperOptions().playerMasks[0]&&game.machine().Read16(0xff43b2)==game.hyperOptions().playerMasks[1]&&game.machine().Read8(0xff43b5)==game.hyperOptions().secretMode,"Hyper cold masks/mode differ");
            const auto disk=read(originalSavePath());saveBinary(gameFile(".state"),read(output/"Hyper_Extra_Menu_File.state"));loadState();
            need(originalMenu&&game.save()==read(output/"Hyper_Extra_Menu_Game.bin")&&originalFileState()==read(output/"Hyper_Extra_Menu_App.bin"),"Hyper cold native menu state differs");
            press(1);need(game.save()==read(output/"Hyper_Extra_Menu_After_Game.bin")&&originalFileState()==read(output/"Hyper_Extra_Menu_After_App.bin"),"Hyper cold menu next input differs");
            need(read(originalSavePath())==disk,"Hyper local menu state load changed disk");snap("Hyper_Original_Extra_Cold_State.bmp");
            std::cout<<"HYPER_ORIGINAL_OPTIONS_COLD complete_native_image_exact=true extended_settings_masks_mode_exact=true conditional_palette_exact=true original_sound_display_exact=true native_menu_file_and_next_input_exact=true no_foreign_record_service=true disk_unchanged=true separate_process=true\n";return;
        }
        // The shared codec deliberately permits inactive title fields. Hyper's
        // active backend must reject a checksum-valid invalid own mode before
        // copying any bytes into the current menu, while preserving the file.
        {
            const bool existed=std::filesystem::exists(originalSavePath());const auto disk=existed?read(originalSavePath()):std::vector<uint8_t>{};
            const auto core=game.save(),app=originalFileState();writeOriginalSave(originalSaveImage);
            auto bad=decodeOriginalSaveDocument(read(originalSavePath()));bad.image[0x1fab]=2;const auto bytes=encodeOriginalSaveDocument(bad);saveBinary(originalSavePath(),bytes);
            bool caught=false;try{readOriginalSave();}catch(const std::exception&){caught=true;}
            auto backend=makeOriginalOptions(originalSaveImage);auto candidate=originalSaveImage;
            need(caught&&!backend->storage(true,candidate)&&candidate==originalSaveImage&&read(originalSavePath())==bytes&&game.save()==core&&originalFileState()==app,"Hyper active invalid native mode was accepted or changed current data");
            if(existed)saveBinary(originalSavePath(),disk);else std::filesystem::remove(originalSavePath());
            std::cout<<"HYPER_ACTIVE_SAVE_VALIDATION checksum_valid_bad_mode_rejected=true native_LOAD_transactional=true disk_preserved=true inactive_title_codec_unchanged=true\n";
        }
        launched=true;menu.close(true);game.machine().drawing=false;
        auto titleOption=[&]{
            for(unsigned f=0;f<610;f++)tick(f>=360&&f<363?0x400:f>=410&&f<453&&(f-410)%40<3?1:0);
            need(game.machine().Read16(0xff8000)==4&&game.machine().Read8(assets->modeCursor())==5,"Hyper original title controller navigation did not reach OPTION");
            press(0x10);for(unsigned n=0;n<120&&!originalMenu;n++)tick();need(originalMenu&&!menu.is_open(),"Hyper title OPTION did not start original native task");idle();
        };
        auto root=[&]{for(unsigned n=0;n<4&&originalMenu->state()[1]!=0;n++){press(0x100);idle();}need(originalMenu->state()[1]==0,"Hyper cancel did not reach original root");};
        auto open=[&](unsigned route){root();for(unsigned n=0;n<10&&originalMenu->state()[4]!=route;n++)press(4);need(originalMenu->state()[4]==route,"Hyper original root navigation failed");press(0x80);idle();};
        unsigned files=0;
        auto fileState=[&](const char*page){
            const auto beforeGame=game.save(),beforeApp=originalFileState(),disk=std::filesystem::exists(originalSavePath())?read(originalSavePath()):std::vector<uint8_t>{};
            saveState();const auto file=read(gameFile(".state"));press(1);loadState();menu.close(true);need(game.save()==beforeGame&&originalFileState()==beforeApp,"Hyper original menu file restoration differs");
            auto bad=file;bad.back()^=1;saveBinary(gameFile(".state"),bad);bool caught=false;try{loadState();}catch(const std::exception&){caught=true;}need(caught&&game.save()==beforeGame&&originalFileState()==beforeApp,"Hyper malformed local file changed active menu");
            if(files==0){
                auto decoded=alpha::DecodeStateWithFrame(file);auto own=decodeOriginalAppState(decoded.nativeState);auto& snapshot=own.menu;
                auto get=[&](size_t at){return unsigned(snapshot.at(at))|unsigned(snapshot.at(at+1))<<8|unsigned(snapshot.at(at+2))<<16|unsigned(snapshot.at(at+3))<<24;};
                constexpr size_t countAt=80+676+11+0x4000;bool changed=false;
                for(unsigned n=0;n<get(countAt);n++){const size_t at=countAt+4+n*4100;if(get(at)==0x19d2000/4096){snapshot.at(at+4+0xfab)=2;changed=true;break;}}
                need(changed,"Hyper semantic snapshot control lacks saved-image page");crypto_hash_sha256(snapshot.data()+48,snapshot.data()+80,snapshot.size()-80);
                const auto semantic=alpha::EncodeStateWithFrame(decoded.state,decoded.frame,decoded.wideFrame,encodeOriginalAppState(own));saveBinary(gameFile(".state"),semantic);caught=false;try{loadState();}catch(const std::exception&){caught=true;}
                need(caught&&game.save()==beforeGame&&originalFileState()==beforeApp,"Checksum-valid invalid Hyper inner menu changed active state");
                std::cout<<"HYPER_INNER_MENU_VALIDATION checksum_valid_bad_mode_rejected=true original_app_image_still_valid=true core_and_menu_transactional=true\n";
            }
            saveBinary(gameFile(".state"),file);if(!disk.empty())need(read(originalSavePath())==disk,"Hyper local state restoration wrote preferences");files++;std::cout<<"HYPER_NATIVE_MENU_FILE page="<<page<<" exact_restore=true malformed_transactional=true\n";
        };
        titleOption();need(originalMenu->texts.size()==9&&!originalMenu->colorPreviewData().active,"Hyper eight-route original root differs");snap("Hyper_Original_Options_Root.bmp");fileState("Root");
        open(0);const auto oldDifficulty=hyperSettingsFromImage(originalMenu->saveImage()).values[0];press(1);need(hyperSettingsFromImage(originalMenu->saveImage()).values[0]==(oldDifficulty+1)%8,"Hyper Game Option changed wrong scalar");snap("Hyper_Original_Game_Options.bmp");fileState("Game");
        for(unsigned n=0;n<7;n++)press(4);press(0x80);idle();need(hyperSettingsFromImage(originalMenu->saveImage()).values==alpha::HyperOptions{}.values,"Hyper original DEFAULT failed");press(8);for(unsigned n=0;n<6;n++)press(8);press(1);
        open(1);const unsigned p1=originalMenu->saveImage()[0x90],p2=originalMenu->saveImage()[0x98];for(unsigned n=0;n<(16+18-p1)%18;n++)press(1);for(unsigned n=0;n<(17+18-p2)%18;n++)press(0,1);press(0x800);press(0,0x800);
        need(originalMenu->saveImage()[0x90]==16&&originalMenu->saveImage()[0x98]==17&&originalMenu->saveImage()[0xc2]==1&&originalMenu->saveImage()[0xc3]==1,"Hyper profile8 assignments/rapid differ");for(unsigned n=0;n<8;n++)press(4,4);press(1,1);
        need(originalMenu->saveImage()[0xb0]==1&&originalMenu->saveImage()[0xb1]==1&&originalControls->vibrationOffset()==0xb0,"Hyper own vibration flags differ");snap("Hyper_Original_Controllers.bmp");fileState("Controllers");
        open(2);if(!originalMenu->saveImage()[6])press(1);press(4);press(2);need(originalMenu->saveImage()[7]==14&&originalMenu->saveImage()[8]==14,"Hyper original Volume differs");press(4);for(unsigned n=0;n<0x41;n++)press(1);
        std::vector<int16_t> samples;audioProbe=&samples;auto audioTick=[&](uint64_t pad=0){need(advance({pad,0},true),"Hyper native Sound Option playback stopped");};audioTick(0x10);for(unsigned n=0;n<180;n++)audioTick();
        auto audible=[&]{return std::any_of(samples.begin(),samples.end(),[](int16_t v){return v!=0;});};auto stereo=[&]{for(size_t n=0;n+1<samples.size();n+=2)if(samples[n]!=samples[n+1])return true;return false;};
        auto pcm=[&](const char*name){std::ofstream f(output/(std::string(name)+".pcm"),std::ios::binary);f.write(reinterpret_cast<const char*>(samples.data()),samples.size()*sizeof(int16_t));need(bool(f),"Hyper PCM evidence write failed");};
        pcm("Hyper_Native_Stereo");need(audible()&&!originalMono&&stereo(),"Hyper original Sound Test stereo PCM failed");samples.clear();press(8);press(8);press(1);for(unsigned n=0;n<90;n++)audioTick();pcm("Hyper_Native_Mono");need(originalMono&&audible()&&!stereo(),"Hyper Mono did not fold actual PCM");
        press(4);for(unsigned n=0;n<15;n++)press(2);need(originalMenu->saveImage()[7]==0&&SDL_GetAudioStreamGain(audio)==0,"Hyper native zero volume failed");for(unsigned n=0;n<7;n++)press(1);need(originalMenu->saveImage()[7]==7&&std::abs(SDL_GetAudioStreamGain(audio)-float(7*127/15)/127)<0.000001f,"Hyper actual stream gain differs");
        press(4);audioTick(0x20);for(unsigned n=0;n<180;n++)audioTick();samples.clear();for(unsigned n=0;n<60;n++)audioTick();pcm("Hyper_Native_Stop");need(!samples.empty()&&!audible(),"Hyper original Stop left audible PCM");audioProbe=nullptr;if(audio)SDL_ClearAudioStream(audio);snap("Hyper_Original_Sound.bmp");fileState("Sound");
        open(3);for(unsigned n=0;n<3;n++)press(1);press(4);press(2);press(2);press(4);press(2);press(4);press(2);press(4);for(unsigned n=0;n<8;n++)press(1);press(4);press(1);
        const std::array<uint8_t,6> displayExpected{3,254,8,1,99,99};need(originalDisplayFields(originalMenu->saveImage())==displayExpected,"Hyper original Display changed unexpected fields");const auto projection=nativeDisplay();need(projection.firstCircuitAlpha==64&&projection.linear&&projection.sceneWidth==633&&projection.sceneHeight==443&&std::abs(projection.offsetX-9.0/2560)<1e-12&&std::abs(projection.offsetY+2.0/448)<1e-12,"Hyper Display did not reach actual renderer math");
        const auto beforeDraw=game.save();snap("Hyper_Original_Display.bmp");need(game.save()==beforeDraw,"Hyper Display rendering changed native simulation");fileState("Display");
        open(5);press(4);press(0x80);idle();press(0x80);idle();press(1);press(0x80);idle();need(hyperSettingsFromImage(originalMenu->saveImage()).secret[0]==24,"Hyper original Secret CUSTOMIZE did not toggle original slots3/4");snap("Hyper_Original_Secret_Customize.bmp");fileState("Secret");
        open(6);for(unsigned page=0;page<3;page++){need(originalMenu->state()[7]==page,"Hyper Extra original page differs");const auto old=hyperSettingsFromImage(originalMenu->saveImage()).extra[page];press(1);need(hyperSettingsFromImage(originalMenu->saveImage()).extra[page]==(old^1),"Hyper Extra changed wrong native flag");fileState("Extra");press(0x40);idle();}need(originalMenu->state()[7]==0,"Hyper original Extra shoulder did not wrap2to0");snap("Hyper_Original_Extra.bmp");
        open(4);press(4);press(0x80);idle();need(originalMenu->storageStatus=="SAVE COMPLETE","Hyper original SAVE failed");press(4);press(1);idle();need(originalMenu->saveImage()[9]==1&&readOriginalSave()[9]==1,"Hyper native AUTO SAVE setup failed");snap("Hyper_Original_Save_Load.bmp");fileState("SaveLoad");
        root();const auto expected=hyperSettingsFromImage(originalMenu->saveImage());open(7);for(unsigned n=0;n<180&&originalMenu;n++)tick();need(!originalMenu&&game.hyperOptions()==expected,"Hyper original Exit lost own settings");idle(30);need(game.machine().Read16(0xff8000)==4&&game.machine().Read8(assets->modeCursor())==5,"Hyper original Exit did not return to title menu");
        need(!records&&!recordsInstalled,"Hyper original menu installed foreign records");saveBinary(output/"Hyper_Expected_Native_Save.dat",encodeOriginalSave(originalSaveImage));
        resetGame();launched=true;menu.close(true);lastTickPads={};blockActionButtons=false;game.machine().drawing=false;titleOption();open(6);saveState();saveBinary(output/"Hyper_Extra_Menu_File.state",read(gameFile(".state")));saveBinary(output/"Hyper_Extra_Menu_Game.bin",game.save());saveBinary(output/"Hyper_Extra_Menu_App.bin",originalFileState());press(1);saveBinary(output/"Hyper_Extra_Menu_After_Game.bin",game.save());saveBinary(output/"Hyper_Extra_Menu_After_App.bin",originalFileState());
        need(!game.machine().cpu.interpreted&&!game.machine().soundCpu.interpreted,"Hyper native frontend interpreted code");std::cout<<"HYPER_ORIGINAL_OPTIONS_PASS original_title_controller_route=true original_native_tasks=true original_routes=8 all_access=true own_profile8_controls_rapid_vibration=true actual_native_sound_PCM_stereo_mono_gain_stop=true original_display_renderer_exact=true own_secret_extra3pages=true native_SAVE_AUTO=true menu_file_pages="<<files<<" malformed_transactional=true no_foreign_record_service=true original_exit=true cold_process_pending=true interpreted=0/0 private_diagnostic=true Windows_runtime=false\n";
    }
