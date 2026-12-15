// Private acceptance checks for the original e350 frontend. Included inside App.
    void checkOriginalUpperStorage182(const std::filesystem::path &output){
        auto need=[](bool value,const char* why){if(!value)throw std::runtime_error(why);};
        auto raw=[](const std::filesystem::path& path){std::ifstream f(path,std::ios::binary);return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)),{});};
        const auto core=game.save(),initial=readOriginalSave();
        auto legacy=originalGoldRecords();legacy.bytes[0]^=0x40;
        const auto legacyBytes=legacy.encode(assets->identity);
        auto legacyOptions=game.upperOptions();legacyOptions.values[0]^=1;
        saveBinary(gameFile("-records.dat"),legacyBytes);
        const auto text=legacyOptions.encode();saveBinary(gameFile("-options.ini"),{text.begin(),text.end()});
        auto preserved=originalSavePath();preserved+=".storage182-preserved";
        need(!std::filesystem::exists(preserved),"Storage diagnostic backup already exists");
        std::filesystem::rename(originalSavePath(),preserved);
        loadGamePreferences();
        need(records==legacy&&game.upperOptions()==legacyOptions&&!std::filesystem::exists(originalSavePath()),
             "Legacy Upper migration changed disk or lost options/records");
        // Prior source checkpoints used the12-field ALPHARULES1 file.
        // Recreate a fresh settings instance, then migrate that real old format.
        const auto oldFormat=game.options();const auto oldText=oldFormat.encode();
        game.upperOptions({});saveBinary(gameFile("-options.ini"),{oldText.begin(),oldText.end()});
        loadGamePreferences();alpha::UpperOptions oldExpected;
        std::copy_n(oldFormat.values.begin(),7,oldExpected.values.begin());
        std::copy_n(oldFormat.values.begin()+7,2,oldExpected.versus.begin());
        std::copy_n(oldFormat.values.begin()+9,3,oldExpected.extra.begin());
        need(records==legacy&&game.upperOptions()==oldExpected&&!std::filesystem::exists(originalSavePath())
             &&raw(gameFile("-options.ini"))==std::vector<uint8_t>(oldText.begin(),oldText.end()),
             "Legacy ALPHARULES1 migration lost fields, invented native flags or wrote disk");
        game.upperOptions({});const std::string invalid="ALPHARULES1\n255\n";
        saveBinary(gameFile("-options.ini"),{invalid.begin(),invalid.end()});loadGamePreferences();
        need(game.upperOptions()==alpha::UpperOptions{}&&records==legacy&&!std::filesystem::exists(originalSavePath())
             &&raw(gameFile("-options.ini"))==std::vector<uint8_t>(invalid.begin(),invalid.end()),
             "Invalid legacy Upper preferences did not preserve disk and use factory defaults");
        saveBinary(gameFile("-options.ini"),{text.begin(),text.end()});loadGamePreferences();
        need(game.upperOptions()==legacyOptions,"Native-format legacy recovery after migration differs");
        std::filesystem::rename(preserved,originalSavePath());loadGamePreferences();
        need(records==originalGoldRecords()&&records!=legacy&&game.upperOptions()==alpha::native_options::upperSettingsFromImage(initial),
             "Canonical native Upper image did not supersede legacy files");
        const auto canonical=raw(originalSavePath());auto corrupt=canonical;corrupt[48]^=1;
        saveBinary(originalSavePath(),corrupt);loadGamePreferences();
        need(records==legacy&&raw(originalSavePath())==corrupt,"Corrupt native startup changed disk or lost legacy fallback");
        saveBinary(originalSavePath(),canonical);loadGamePreferences();game.load(core);
        recordsInstalled=false;updateRecords();
        need(recordsInstalled&&alpha::GameRecords::capture(game.machine(),true,false,false)==originalGoldRecords(),
             "Canonical Upper records were not installed in native game memory");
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
        auto expected=current;alpha::native_options::writeUpperRecords(expected,on.bytes);
        need(readOriginalSave()==expected&&records==on,"AUTO SAVE ON changed unrelated disk bytes or lost native records");
        const auto oldBytes=raw(originalSavePath());std::filesystem::rename(originalSavePath(),preserved);
        std::filesystem::create_directory(originalSavePath());
        auto failed=on;failed.bytes[3]^=8;failed.restore(game.machine());
        bool rejected=false;try{updateRecords();}catch(const std::exception&){rejected=true;}
        need(rejected&&records==failed&&originalGoldRecords()==failed&&raw(preserved)==oldBytes,
             "Failed automatic Upper save lost working records or changed prior disk bytes");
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
        std::cout<<"UPPER_NATIVE_STORAGE legacy_migration=true old_ALPHARULES1_migration=true invalid_legacy_defaults_no_io=true canonical_priority=true corrupt_startup_preserved=true native_records_install=true auto_off_no_io=true auto_on_record_only=true local_state_no_io=true pending_initialization_state_exact=true failed_save_retains_ram_and_disk=true explicit_retry=true load_transactional=true legacy_files_unchanged=true cold_records_pending=true\n";
    }
    void checkOriginalUpperOptions182(const std::filesystem::path& output,bool coldRead=false){
        using namespace alpha::native_options;
        if(!assets->upper)throw std::runtime_error("Original Upper options check requires Upper");
        auto need=[](bool ok,const char* why){if(!ok)throw std::runtime_error(why);};
        auto read=[](const std::filesystem::path& p){std::ifstream f(p,std::ios::binary);if(!f)throw std::runtime_error("Missing Upper persisted fixture");return std::vector<uint8_t>{std::istreambuf_iterator<char>(f),{}};};
        std::filesystem::create_directories(output);
        auto tick=[&](uint64_t p1=0,uint64_t p2=0){need(advance({p1,p2},false),"Original Upper input stopped");};
        auto idle=[&](unsigned n=30){while(n--)tick();};
        auto press=[&](uint64_t p1,uint64_t p2=0){tick(p1,p2);tick();};
        auto snap=[&](const char* name){render();auto* surface=SDL_RenderReadPixels(renderer,nullptr);need(surface,"Upper native menu capture failed");const bool ok=SDL_SaveBMP(surface,(output/name).string().c_str());SDL_DestroySurface(surface);need(ok,"Upper native menu picture write failed");};
        if(coldRead){
            const auto expected=decodeOriginalSave(read(output/"Upper_Expected_Native_Save.dat"));
            need(!(expected[0xf71]&1)&&!(originalSaveImage[0xf71]&1)
                &&(readOriginalDocument().policyFlags&upperDefaultsApplied),"Upper explicit Arrow OFF was reset by a cold process");
            need(originalSaveImage==expected&&game.upperOptions()==upperSettingsFromImage(expected),"Upper complete native image/settings did not survive a separate process");
            OriginalGoldMenu colors(originalMenuResources->module,originalMenuResources->elf,expected,originalMenuResources->resident,&upperMenuDefinition(),originalMenuResources->externalData);
            const auto palettes=colors.gamePaletteImage();for(unsigned n=0;n<palettes.size();++n)need(game.machine().Read8(0x18ce70+n)==palettes[n],"Upper saved color did not survive a separate process");
            need(originalMono==(expected[6]==0)&&audio&&std::abs(SDL_GetAudioStreamGain(audio)-float(unsigned(expected[7])*127/15)/127)<0.000001f,"Upper sound mode/volume did not survive a separate process");
            const auto projection=nativeDisplay();
            need(projection.firstCircuitAlpha==(16-expected[2])*8&&projection.linear==bool(expected[3])&&projection.sceneWidth==640u*expected[4]/100&&projection.sceneHeight==448u*expected[5]/100,"Upper display renderer settings did not survive a separate process");
            launched=true;menu.close(true);game.machine().drawing=false;idle(610);
            need(recordsInstalled&&alpha::GameRecords::capture(game.machine(),true,false,false)==originalGoldRecords(),"Upper cold records were not installed in native RAM");
            for(unsigned i=0;i<8;++i)need(game.machine().Read8((0xff4372u+i)^1u)==game.upperOptions().secret[i],"Upper cold initialization lost native Secret grid");
            const auto disk=read(originalSavePath());saveBinary(gameFile(".state"),read(output/"Upper_Color_Menu_File.state"));loadState();
            need(bool(originalMenu)&&game.save()==read(output/"Upper_Color_Menu_Game.bin")&&originalFileState()==read(output/"Upper_Color_Menu_App.bin"),"Upper cold native-menu state differs");
            press(1);need(game.save()==read(output/"Upper_Color_Menu_After_Game.bin")&&originalFileState()==read(output/"Upper_Color_Menu_After_App.bin"),"Upper cold original-menu next input differs");
            need(read(originalSavePath())==disk,"Upper local menu load changed persisted preferences");snap("Upper_Original_Color_Cold_State.bmp");
            std::cout<<"UPPER_ORIGINAL_OPTIONS_COLD original_sound_display_exact=true complete_native_image_exact=true own_settings_records_secret_palette_exact=true native_menu_file_exact=true next_input_exact=true disk_unchanged=true separate_process=true explicit_Arrow_OFF_preserved=true\n";return;
        }
        need((game.upperOptions().secret[5]&1)!=0,"Fresh/unvisited Upper Arrow default was not ON");
        if(std::filesystem::exists(originalSavePath())){
            const auto disk=read(originalSavePath());auto doc=decodeOriginalSaveDocument(disk);
            if(!(doc.policyFlags&upperDefaultsApplied)){auto expected=doc.image;expected[0xf71]|=1;
                need(originalSaveImage==expected&&read(originalSavePath())==disk,"Legacy shared-save migration changed another byte or wrote startup preferences");
                std::cout<<"UPPER_ARROW_LEGACY_STARTUP only_F71_bit0_changed=true startup_disk_unchanged=true other_title_preferences_preserved=true\n";}
        }
        launched=true;menu.close(true);lastTickPads={};blockActionButtons=false;game.machine().drawing=false;
        auto titleOption=[&]{
            for(unsigned f=0;f<610;++f)tick(f>=360&&f<363?0x400:f>=410&&f<573&&(f-410)%40<3?1:0);
            need(game.machine().Read16(0xff8000)==4&&game.machine().Read8(assets->modeCursor())==5,"Upper original title controller navigation did not reach OPTION");
            press(0x10);for(unsigned n=0;n<120&&!originalMenu;++n)tick();
            need(bool(originalMenu)&&!menu.is_open(),"Upper title OPTION did not start its original native task");idle();
        };
        auto root=[&]{for(unsigned n=0;n<4&&originalMenu->state()[1]!=0;++n){press(0x100);idle();}need(originalMenu->state()[1]==0,"Upper original cancel did not return to root");};
        auto open=[&](unsigned route){root();for(unsigned n=0;n<10&&originalMenu->state()[4]!=route;++n)press(4);need(originalMenu->state()[4]==route,"Upper original root navigation failed");press(0x80);idle();std::cout<<"UPPER_FRONTEND_PAGE route="<<route<<" texts="<<(originalMenu?originalMenu->texts.size():0)<<" closed="<<!originalMenu<<std::endl;};
        unsigned files=0,rejectedFiles=0;
        auto fileState=[&](const char* page){
            const auto beforeGame=game.save(),beforeApp=originalFileState(),disk=std::filesystem::exists(originalSavePath())?read(originalSavePath()):std::vector<uint8_t>{};
            saveState();const auto file=read(gameFile(".state"));press(1);loadState();menu.close(true);
            need(game.save()==beforeGame&&originalFileState()==beforeApp,"Upper native menu file restoration differs");
            auto bad=file;bad.back()^=1;saveBinary(gameFile(".state"),bad);bool rejected=false;try{loadState();}catch(const std::exception&){rejected=true;}
            need(rejected&&game.save()==beforeGame&&originalFileState()==beforeApp,"Upper malformed native menu file changed active state");
            saveBinary(gameFile(".state"),file);if(!disk.empty())need(read(originalSavePath())==disk,"Upper local file restoration wrote preferences");
            ++files;++rejectedFiles;std::cout<<"UPPER_NATIVE_MENU_FILE page="<<page<<" exact_restore=true malformed_transactional=true\n";
        };
        titleOption();need(originalMenu->texts.size()==10,"Upper all-access root is incomplete");snap("Upper_Original_Options_Root.bmp");
        open(0);const auto oldDifficulty=upperSettingsFromImage(originalMenu->saveImage()).values[0];press(1);
        need(upperSettingsFromImage(originalMenu->saveImage()).values[0]==(oldDifficulty+1)%8,"Upper native difficulty changed the wrong field");snap("Upper_Original_Game_Options.bmp");fileState("Game");
        // The source Game Option has nine scalar rows, then a confirmed
        // SCORE RESET, DEFAULT and EXIT. Exercise its own confirmation flow.
        for(unsigned row=0;row<9;++row)press(4);
        const auto beforeScoreSettings=upperSettingsFromImage(originalMenu->saveImage());
        press(0x80);idle();snap("Upper_Original_Score_Reset_Confirm.bmp");
        press(0x80);idle();
        const auto& resident=originalMenuResources->resident;
        const std::span<const uint8_t> factory(resident.data()+0xd010,0x3000);
        need(upperRecordsFromImage(originalMenu->saveImage())==upperRecordsFromImage(factory),
             "Upper original SCORE RESET differs from its factory record image");
        need(upperSettingsFromImage(originalMenu->saveImage())==beforeScoreSettings,
             "Upper original SCORE RESET changed settings");
        fileState("ScoreReset");press(4);press(0x80);idle();
        need(upperSettingsFromImage(originalMenu->saveImage())==alpha::UpperOptions{},
             "Upper original DEFAULT did not restore its own game selectors");
        snap("Upper_Original_Default.bmp");press(8);for(unsigned row=0;row<9;++row)press(8);press(1);
        need(upperSettingsFromImage(originalMenu->saveImage()).values[0]==5,
             "Upper original Game Option navigation after DEFAULT differs");
        open(1);const auto p1=originalMenu->saveImage()[0x50],p2=originalMenu->saveImage()[0x58];
        for(unsigned n=0;n<(16+18-p1)%18;++n)press(1);for(unsigned n=0;n<(17+18-p2)%18;++n)press(0,1);
        press(0x800);press(0,0x800);
        need(originalMenu->saveImage()[0x50]==16&&originalMenu->saveImage()[0x58]==17&&originalMenu->saveImage()[0xba]==1&&originalMenu->saveImage()[0xbb]==1,"Upper native profile4 assignments/rapid differ");
        for(unsigned row=0;row<8;++row)press(4,4);press(1,1);
        need(originalMenu->saveImage()[0xa8]==1&&originalMenu->saveImage()[0xa9]==1&&originalControls->vibrationOffset()==0xa8,"Upper native profile4 vibration fields differ");
        snap("Upper_Original_Controllers.bmp");fileState("Controllers");
        open(2);if(!originalMenu->saveImage()[6])press(1);press(4);press(2);need(originalMenu->saveImage()[7]==14&&originalMenu->saveImage()[8]==14,"Upper original Volume control differs");
        press(4);press(1);
        std::vector<int16_t> samples;audioProbe=&samples;
        auto audioTick=[&](uint64_t pad=0){need(advance({pad,0},true),"Upper Native Sound Option playback stopped");};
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
        recordPcm("Upper_Native_Stereo");
        need(audible(),"Upper Original Sound Test did not produce native PCM");
        need(!originalMono&&stereoDifference(),"Original stereo playback has no independent channels");
        samples.clear();press(8);press(8);press(1);
        for(unsigned field=0;field<90;++field)audioTick();
        recordPcm("Upper_Native_Mono");
        need(originalMono&&audible()&&!stereoDifference(),"Original Mono did not fold actual output channels");
        press(4);for(unsigned level=0;level<15;++level)press(2);
        need(originalMenu->saveImage()[7]==0&&SDL_GetAudioStreamGain(audio)==0,"Native Volume zero did not mute the real stream");
        for(unsigned level=0;level<7;++level)press(1);
        need(originalMenu->saveImage()[7]==7&&std::abs(SDL_GetAudioStreamGain(audio)-float(7*127/15)/127)<0.000001f,"Native Volume gain differs from original service scale");
        press(4);audioTick(0x20);for(unsigned field=0;field<420;++field)audioTick();
        samples.clear();for(unsigned field=0;field<60;++field)audioTick();
        recordPcm("Upper_Native_Stop");
        std::vector<uint8_t> stoppedChip;cps2recomp::Archive stoppedState(stoppedChip,true);
        game.machine().qsound.Serialize(stoppedState);saveBinary(output/"Upper_Native_Stop_QSound.dat",stoppedChip);
        // The retained QSound fixed-point echo settles at a tiny constant DC
        // offset. Stop must silence all sixteen voices and leave no varying
        // signal; changing the accepted chip implementation to force zero is
        // outside this menu restoration.
        need(stoppedChip.size()>=4+16*16,"QSound diagnostic layout is incomplete");
        for(unsigned voice=0;voice<16;++voice)
            need(stoppedChip[4+voice*16+12]==0&&stoppedChip[4+voice*16+13]==0,
                 "Upper Original Sound Test Stop left a QSound voice active");
        need(!samples.empty(),"Upper Original Sound Test Stop produced no evidence");
        for(size_t at=0;at<samples.size();++at)
            need(samples[at]==samples[at%2]&&std::abs(int(samples[at]))<=4,
                 "Upper Original Sound Test Stop left a varying or excessive residual signal");
        audioProbe=nullptr;if(audio)SDL_ClearAudioStream(audio);
        snap("Upper_Original_Sound.bmp");fileState("Sound");
        open(3);
        for(unsigned step=0;step<3;++step)press(1);
        press(4);press(2);press(2);press(4);press(2);press(4);press(2);
        press(4);for(unsigned step=0;step<8;++step)press(1);press(4);press(1);
        const std::array<uint8_t,6> displayExpected{3,254,8,1,99,99};
        need(originalDisplayFields(originalMenu->saveImage())==displayExpected,"Upper original Display controls changed unexpected fields");
        const auto projection=nativeDisplay();
        need(projection.firstCircuitAlpha==64&&projection.linear&&projection.sceneWidth==633&&projection.sceneHeight==443
             &&std::abs(projection.offsetX-9.0/2560)<1e-12&&std::abs(projection.offsetY+2.0/448)<1e-12,"Upper Display controls did not reach renderer math");
        const auto beforeDisplay=game.save();snap("Upper_Original_Display.bmp");
        need(game.save()==beforeDisplay,"Upper Display rendering changed native simulation");fileState("Display");
        open(5);press(4);press(0x80);idle();press(0x80);idle();press(1);press(0x80);idle();
        unsigned secretBits=0;for(auto value:upperSettingsFromImage(originalMenu->saveImage()).secret)for(unsigned bit=0;bit<8;++bit)secretBits+=(value>>bit)&1;need(secretBits==3,"Upper original Secret CUSTOMIZE did not toggle two active switches");snap("Upper_Original_Secret_Customize.bmp");fileState("Secret");
        open(6);
        for(unsigned page=0;page<3;++page){
            need(originalMenu->state()[7]==page,"Upper original Extra page differs");
            const auto oldExtra=upperSettingsFromImage(originalMenu->saveImage()).extra[page];press(1);
            need(upperSettingsFromImage(originalMenu->saveImage()).extra[page]==(oldExtra^1),"Upper original Extra flag differs");
            const auto name="Upper_Original_Extra_"+std::to_string(page+1)+".bmp";snap(name.c_str());fileState("Extra");
            press(0x40);idle();
        }
        need(originalMenu->state()[7]==0,"Upper Extra next page did not wrap2to0");
        for(unsigned page:{2u,1u,0u}){press(0x1000);idle();need(originalMenu->state()[7]==page,"Upper Extra previous page differs");}
        open(7);need(originalMenu->colorPreviewData().active,"Upper original Color Edit task did not run");
        const auto before=originalMenu->colorPreviewData();const unsigned oldColor=before.palette[0]|unsigned(before.palette[1])<<8;
        press(4);press(4);press(1);const unsigned edited=originalMenu->colorPreviewData().palette[0]|unsigned(originalMenu->colorPreviewData().palette[1])<<8;
        need(edited!=oldColor,"Upper original Color Edit did not change RGB");snap("Upper_Original_Color_Edit.bmp");fileState("Color");root();
        need((originalMenu->saveImage()[0x2840]|unsigned(originalMenu->saveImage()[0x2841])<<8)==(edited&0xfff),"Upper Color Exit did not commit its own saved palette");
        open(4);press(4);press(0x80);idle();need(originalMenu->storageStatus=="SAVE COMPLETE","Upper original SAVE did not finish");
        press(4);press(1);idle();need(originalMenu->saveImage()[9]==1&&readOriginalSave()[9]==1,"Upper original AUTO SAVE ON setup failed");snap("Upper_Original_Save_Load.bmp");fileState("SaveLoad");
        root();const auto expected=upperSettingsFromImage(originalMenu->saveImage());open(8);for(unsigned n=0;n<180&&originalMenu;++n)tick();
        need(!originalMenu&&game.upperOptions()==expected,"Upper original Exit lost native settings");idle(30);
        for(unsigned i=0;i<8;++i)need(game.machine().Read8((0xff4372u+i)^1u)==expected.secret[i],"Upper original Exit lost native Secret RAM");
        need(game.machine().Read16(0xff8000)==4&&game.machine().Read8(assets->modeCursor())==5,"Upper original Exit did not return to the title menu");
        press(2);idle(2);need(game.machine().Read8(assets->modeCursor())==4,"Upper title Training navigation failed");
        for(unsigned n=0;n<120;++n)tick(n<3?0x10:0);
        need(game.machine().Read16(0xff8000)==2,"Upper fixed title confirmation did not enter the native game with a remapped punch");
        need(game.machine().Read8(alpha::UpperOptions::addresses[0])==expected.values[0],"Upper native Training initialization lost difficulty");
        for(unsigned i=0;i<8;++i)need(game.machine().Read8((0xff4372u+i)^1u)==expected.secret[i],"Upper mode initialization lost Secret grid");
        tick(0x10);const auto rapid1=game.machine().players[0];tick(0x10);const auto rapid2=game.machine().players[0];need((rapid1==0&&rapid2==0x120)||(rapid1==0x120&&rapid2==0),"Upper mapped rapid fields differ");
        auto changed=alpha::GameRecords::capture(game.machine(),true,false,false);changed.bytes[0]^=0x20;changed.restore(game.machine());updateRecords();need(originalGoldRecords()==changed&&upperRecordsFromImage(readOriginalSave())==upperRecordsFromImage(originalSaveImage),"Upper native AUTO SAVE lost its own records");
        checkOriginalUpperStorage182(output);
        // Turn the actual original row2/star7 OFF, SAVE, and preserve that
        // explicit choice through the separate cold process below.
        resetGame();launched=true;menu.close(true);lastTickPads={};blockActionButtons=false;game.machine().drawing=false;titleOption();open(5);
        press(4);press(0x80);idle();press(4);for(unsigned n=0;n<6;++n)press(1);
        const std::vector<uint8_t> beforeArrow(originalMenu->saveImage().begin(),originalMenu->saveImage().end());
        need(beforeArrow[0xf71]&1,"Upper Arrow was not ON before its actual original UI toggle");press(0x80);idle();
        auto arrowExpected=beforeArrow;arrowExpected[0xf71]^=1;
        need(std::equal(arrowExpected.begin(),arrowExpected.end(),originalMenu->saveImage().begin()),"Upper Arrow original UI changed another switch");
        snap("Upper_Original_Arrow_OFF.bmp");root();open(4);press(4);press(0x80);idle();
        need(originalMenu->storageStatus=="SAVE COMPLETE"&&!(readOriginalSave()[0xf71]&1)
            &&(readOriginalDocument().policyFlags&upperDefaultsApplied),"Upper explicit Arrow OFF did not commit atomically with its policy marker");
        root();open(8);for(unsigned n=0;n<180&&originalMenu;++n)tick();idle(30);
        need(!originalMenu&&!(game.upperOptions().secret[5]&1)&&!(game.machine().Read8(0xff4376)&1),"Upper explicit Arrow OFF did not reach the native game");
        std::cout<<"UPPER_ARROW_EXPLICIT_OFF original_UI_row2_star7=true only_F71_bit0_changed=true original_SAVE=true policy_marker_committed=true native_flag_OFF=true cold_pending=true\n";
        saveBinary(output/"Upper_Expected_Native_Save.dat",encodeOriginalSave(originalSaveImage));
        resetGame();launched=true;menu.close(true);lastTickPads={};blockActionButtons=false;game.machine().drawing=false;titleOption();open(7);
        saveState();saveBinary(output/"Upper_Color_Menu_File.state",read(gameFile(".state")));saveBinary(output/"Upper_Color_Menu_Game.bin",game.save());saveBinary(output/"Upper_Color_Menu_App.bin",originalFileState());
        press(1);saveBinary(output/"Upper_Color_Menu_After_Game.bin",game.save());saveBinary(output/"Upper_Color_Menu_After_App.bin",originalFileState());
        need(!game.machine().cpu.interpreted&&!game.machine().soundCpu.interpreted,"Upper native menu test interpreted code");
        std::cout<<"UPPER_ORIGINAL_OPTIONS_PASS native_sound_PCM_mono_stereo_gain_stop=true native_display_renderer_exact=true original_title_controller_route=true original_native_tasks=true all_access=true own_settings_secret_extra_controller_palette=true native_save_auto_records=true file_menu_pages="<<files<<" invalid_files_transactional="<<rejectedFiles<<" original_exit_training=true cold_process_pending=true interpreted=0/0 private_diagnostic=true windows_runtime_verified=false\n";
    }
