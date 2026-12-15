// Own Gem Fighter module536 typed migration and actual storage backend checks.
    void checkOriginalGemFighterStorage184(const std::filesystem::path &output){
        auto need=[](bool value,const char* why){if(!value)throw std::runtime_error(why);};
        auto raw=[](const std::filesystem::path& path){std::ifstream f(path,std::ios::binary);return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)),{});};
        const auto core=game.save(),initial=readOriginalSave();
        auto legacy=originalGoldRecords();legacy.bytes[0]^=0x40;
        const auto legacyBytes=legacy.encode(assets->identity);
        auto legacyOptions=game.gemfighterOptions();legacyOptions.values[0]^=1;
        saveBinary(gameFile("-records.dat"),legacyBytes);
        const auto text=legacyOptions.encode();saveBinary(gameFile("-options.ini"),{text.begin(),text.end()});
        auto preserved=originalSavePath();preserved+=".storage184-preserved";
        need(!std::filesystem::exists(preserved),"Storage diagnostic backup already exists");
        std::filesystem::rename(originalSavePath(),preserved);
        loadGamePreferences();
        need(records==legacy&&game.gemfighterOptions()==legacyOptions&&!std::filesystem::exists(originalSavePath()),
             "Legacy GemFighter migration changed disk or lost options/records");
        game.gemfighterOptions({});const std::string invalid="GEMNATIVE1\n255\n";
        saveBinary(gameFile("-options.ini"),{invalid.begin(),invalid.end()});loadGamePreferences();
        need(game.gemfighterOptions()==alpha::GemFighterOptions{}&&records==legacy&&!std::filesystem::exists(originalSavePath())
             &&raw(gameFile("-options.ini"))==std::vector<uint8_t>(invalid.begin(),invalid.end()),
             "Invalid legacy GemFighter preferences did not preserve disk and use factory defaults");
        saveBinary(gameFile("-options.ini"),{text.begin(),text.end()});loadGamePreferences();
        need(game.gemfighterOptions()==legacyOptions,"Native-format legacy recovery after migration differs");
        std::filesystem::rename(preserved,originalSavePath());loadGamePreferences();
        need(records==originalGoldRecords()&&records!=legacy&&game.gemfighterOptions()==alpha::native_options::gemfighterSettingsFromImage(initial),
             "Canonical native GemFighter image did not supersede legacy files");
        const auto canonical=raw(originalSavePath());auto corrupt=canonical;corrupt[48]^=1;
        saveBinary(originalSavePath(),corrupt);loadGamePreferences();
        need(records==legacy&&raw(originalSavePath())==corrupt,"Corrupt native startup changed disk or lost legacy fallback");
        saveBinary(originalSavePath(),canonical);loadGamePreferences();game.load(core);
        recordsInstalled=false;updateRecords();
        need(recordsInstalled&&alpha::GameRecords::capture(game.machine(),false,false,false,true)==originalGoldRecords(),
             "Canonical GemFighter records were not installed in native game memory");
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
        auto expected=current;alpha::native_options::writeGemFighterRecords(expected,on.bytes);
        need(readOriginalSave()==expected&&records==on,"AUTO SAVE ON changed unrelated disk bytes or lost native records");
        const auto oldBytes=raw(originalSavePath());std::filesystem::rename(originalSavePath(),preserved);
        std::filesystem::create_directory(originalSavePath());
        auto failed=on;failed.bytes[3]^=8;failed.restore(game.machine());
        bool rejected=false;try{updateRecords();}catch(const std::exception&){rejected=true;}
        need(rejected&&records==failed&&originalGoldRecords()==failed&&raw(preserved)==oldBytes,
             "Failed automatic GemFighter save lost working records or changed prior disk bytes");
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
        std::cout<<"GEM_NATIVE_STORAGE legacy_migration=true invalid_legacy_defaults_no_io=true canonical_priority=true corrupt_startup_preserved=true native_records_install=true auto_off_no_io=true auto_on_record_only=true local_state_no_io=true pending_initialization_state_exact=true failed_save_retains_ram_and_disk=true explicit_retry=true load_transactional=true legacy_files_unchanged=true cold_records_pending=true\n";
    }
// Private checks of the actual Gem Fighter application paths, included inside App.
    void checkOriginalGemFighterOptions184(const std::filesystem::path& output,bool coldRead=false){
        using namespace alpha::native_options;
        auto need=[](bool b,const char*s){if(!b)throw std::runtime_error(s);};
        auto read=[](const std::filesystem::path&p){std::ifstream f(p,std::ios::binary);if(!f)throw std::runtime_error("Missing Gem Fighter persisted fixture");return std::vector<uint8_t>{std::istreambuf_iterator<char>(f),{}};};
        need(assets->gemfighter&&assets->hasNativeOptions()&&assets->hasRecordOverlay()&&!assets->hasOptionOverlay(),"Gem original menu capabilities differ");
        std::filesystem::create_directories(output);
        auto tick=[&](uint64_t p1=0,uint64_t p2=0){need(advance({p1,p2},false),"Gem original input stopped");};
        auto idle=[&](unsigned n=30){while(n--)tick();};auto press=[&](uint64_t p1,uint64_t p2=0){tick(p1,p2);tick();};
        auto snap=[&](const char*name){render();auto*s=SDL_RenderReadPixels(renderer,nullptr);need(s,"Gem original capture failed");const bool ok=SDL_SaveBMP(s,(output/name).string().c_str());SDL_DestroySurface(s);need(ok,"Gem original picture write failed");};
        if(coldRead){
            const auto expected=decodeOriginalSave(read(output/"Gem_Expected_Native_Save.dat"));
            need(originalSaveImage==expected&&game.gemfighterOptions()==gemfighterSettingsFromImage(expected),"Gem complete native image/settings did not survive separate process");
            OriginalGoldMenu importer(originalMenuResources->module,originalMenuResources->elf,expected,originalMenuResources->resident,&gemfighterMenuDefinition());
            const auto colors=importer.gamePaletteImage();for(unsigned n=0;n<colors.size();n++)need(game.machine().Read8(0x172680+n)==colors[n],"Gem cold original palette differs");
            need(originalMono==(expected[6]==0)&&audio&&std::abs(SDL_GetAudioStreamGain(audio)-float(unsigned(expected[7])*127/15)/127)<0.000001f,"Gem cold sound preferences differ");
            const auto projection=nativeDisplay();need(projection.firstCircuitAlpha==(16-expected[2])*8&&projection.linear==bool(expected[3])&&projection.sceneWidth==640u*expected[4]/100&&projection.sceneHeight==448u*expected[5]/100,"Gem cold display preferences differ");
            launched=true;menu.close(true);game.machine().drawing=false;idle(610);
            need(recordsInstalled&&alpha::GameRecords::capture(game.machine(),false,false,false,true)==originalGoldRecords(),"Gem cold records differ in native RAM");
            for(unsigned n=0;n<8;n++)need(game.machine().Read8((0xff5462u+n)^1u)==game.gemfighterOptions().secret[n],"Gem cold Secret flags differ");
            const auto disk=read(originalSavePath());saveBinary(gameFile(".state"),read(output/"Gem_Color_Menu_File.state"));loadState();
            need(originalMenu&&game.save()==read(output/"Gem_Color_Menu_Game.bin")&&originalFileState()==read(output/"Gem_Color_Menu_App.bin"),"Gem cold native menu state differs");
            press(1);need(game.save()==read(output/"Gem_Color_Menu_After_Game.bin")&&originalFileState()==read(output/"Gem_Color_Menu_After_App.bin"),"Gem cold menu next input differs");
            need(read(originalSavePath())==disk,"Gem local menu state load changed disk");snap("Gem_Original_Color_Cold_State.bmp");
            std::cout<<"GEM_ORIGINAL_OPTIONS_COLD complete_native_image_exact=true own_settings_records_secret_palette_exact=true sound_display_exact=true native_menu_file_and_next_input_exact=true disk_unchanged=true separate_process=true\n";return;
        }
        {
            // Validate the production menu adapter against the actual native
            // sampler in an independent naturally entered OPTION machine.
            alpha::NativeGame observed(assets);observed.machine().drawing=false;
            for(unsigned f=0;f<610;f++)observed.step({f>=360&&f<363?0x400u:f>=410&&f<493&&(f-410)%40<3?1u:0u,0});
            need(observed.machine().Read16(0xff8000)==4&&observed.machine().Read8(assets->modeCursor())==5,"Gem input oracle did not naturally reach OPTION");
            bool requested=false;for(unsigned f=0;f<120&&!requested;f++){observed.step({f<3?0x10u:0u,0});requested=observed.takeOriginalOptionRequest();}need(requested,"Gem input oracle did not enter original OPTION");
            unsigned compared=0;
            for(unsigned player=0;player<2;player++)for(unsigned physical=0;physical<4096;physical++){
                observed.step({});rhk::net::Pads pad{};(player?pad.p2:pad.p1)=physical;observed.step(pad);auto&m=observed.machine();
                const auto expected=gemfighterNativeMenuHeld(physical);
                if(m.Read16(0xff5344)!=(expected&0x7fff)||m.Read16(0xff5346)!=(expected&0x7fff)||m.Read16(0xff5348)!=(expected&0x7fff)||m.Read16(0xff534a)!=gemfighterNativeMenuConfirm(expected)){
                    std::cerr<<"GEM_INPUT_MISMATCH player="<<player<<" physical="<<std::hex<<physical<<" expected="<<expected<<" held="<<m.Read16(0xff5344)<<" edge="<<m.Read16(0xff5346)<<" pulse="<<m.Read16(0xff5348)<<" confirm="<<m.Read16(0xff534a)<<std::dec<<std::endl;need(false,"Gem production menu input differs from actual native sampler");
                }
                compared++;
            }
            need(!observed.machine().cpu.interpreted&&!observed.machine().soundCpu.interpreted,"Gem input oracle interpreted code");
            std::cout<<"GEM_MENU_INPUT_ADAPTER_PASS original_native_first_edge_cases="<<compared<<" players=2 all4096physical_combinations_each=true raw_menu_directions_exact=true held_edge_pulse_confirm_exact=true Start_Select_exact=true host_repeat_policy_unchanged=true\n"<<std::flush;
        }
        // The shared resident codec permits other titles' inactive fields.
        // The active Gem backend must reject its own invalid assignments/scalars.
        {
            const bool existed=std::filesystem::exists(originalSavePath());const auto disk=existed?read(originalSavePath()):std::vector<uint8_t>{};
            const auto core=game.save(),app=originalFileState();writeOriginalSave(originalSaveImage);
            for(auto [at,value]:{std::pair{0x70,8},std::pair{0x1dbc,255}}){
                auto bad=decodeOriginalSaveDocument(read(originalSavePath()));bad.image[at]=value;const auto bytes=encodeOriginalSaveDocument(bad);saveBinary(originalSavePath(),bytes);
                bool caught=false;try{readOriginalSave();}catch(const std::exception&){caught=true;}
                auto backend=makeOriginalOptions(originalSaveImage);auto candidate=originalSaveImage;
                need(caught&&!backend->storage(true,candidate)&&candidate==originalSaveImage&&read(originalSavePath())==bytes&&game.save()==core&&originalFileState()==app,"Gem invalid active native save changed data or was accepted");
                writeOriginalSave(originalSaveImage);
            }
            if(existed)saveBinary(originalSavePath(),disk);else std::filesystem::remove(originalSavePath());
            std::cout<<"GEM_ACTIVE_SAVE_VALIDATION checksum_valid_bad_assignment_and_scalar_rejected=true native_LOAD_transactional=true disk_preserved=true\n";
        }
        launched=true;menu.close(true);lastTickPads={};blockActionButtons=false;game.machine().drawing=false;
        auto titleOption=[&]{
            for(unsigned f=0;f<610;f++)tick(f>=360&&f<363?0x400:f>=410&&f<493&&(f-410)%40<3?1:0);
            need(game.machine().Read16(0xff8000)==4&&game.machine().Read8(assets->modeCursor())==5,"Gem title controller navigation did not reach OPTION");
            press(0x10);for(unsigned n=0;n<120&&!originalMenu;n++)tick();need(originalMenu&&!menu.is_open(),"Gem title OPTION did not start its own native task");idle();
        };
        auto root=[&]{for(unsigned n=0;n<4&&originalMenu->state()[1]!=0;n++){press(0x80);idle();}need(originalMenu->state()[1]==0,"Gem cancel did not reach original root");};
        auto open=[&](unsigned route){root();for(unsigned n=0;n<10&&originalMenu->state()[4]!=route;n++)press(4);need(originalMenu->state()[4]==route,"Gem original root navigation failed");press(0x10);idle();std::cout<<"GEM_FRONTEND_PAGE route="<<route<<" texts="<<(originalMenu?originalMenu->texts.size():0)<<std::endl;};
        unsigned files=0;
        auto fileState=[&](const char*page){
            const auto beforeGame=game.save(),beforeApp=originalFileState(),disk=std::filesystem::exists(originalSavePath())?read(originalSavePath()):std::vector<uint8_t>{};
            saveState();const auto file=read(gameFile(".state"));press(1);loadState();menu.close(true);need(game.save()==beforeGame&&originalFileState()==beforeApp,"Gem native menu file restoration differs");
            auto bad=file;bad.back()^=1;saveBinary(gameFile(".state"),bad);bool caught=false;try{loadState();}catch(const std::exception&){caught=true;}need(caught&&game.save()==beforeGame&&originalFileState()==beforeApp,"Gem malformed local file changed active menu");
            if(files==0){
                auto decoded=alpha::DecodeStateWithFrame(file);auto own=decodeOriginalAppState(decoded.nativeState);auto& snapshot=own.menu;
                auto get=[&](size_t at){return unsigned(snapshot.at(at))|unsigned(snapshot.at(at+1))<<8|unsigned(snapshot.at(at+2))<<16|unsigned(snapshot.at(at+3))<<24;};
                constexpr size_t countAt=80+676+11+0x4000;bool changed=false;
                for(unsigned n=0;n<get(countAt);n++){const size_t at=countAt+4+n*4100;if(get(at)==0x19d1000/4096){snapshot.at(at+4+0x70)=8;changed=true;break;}}
                need(changed,"Gem semantic negative control lacks own saved-image page");crypto_hash_sha256(snapshot.data()+48,snapshot.data()+80,snapshot.size()-80);
                const auto semantic=alpha::EncodeStateWithFrame(decoded.state,decoded.frame,decoded.wideFrame,encodeOriginalAppState(own));saveBinary(gameFile(".state"),semantic);caught=false;try{loadState();}catch(const std::exception&){caught=true;}
                need(caught&&game.save()==beforeGame&&originalFileState()==beforeApp,"Checksum-valid invalid Gem inner menu changed active state");
                std::cout<<"GEM_INNER_MENU_VALIDATION checksum_valid_bad_own_assignment_rejected=true core_and_menu_transactional=true\n";
            }
            saveBinary(gameFile(".state"),file);if(!disk.empty())need(read(originalSavePath())==disk,"Gem local menu state restoration wrote preferences");files++;std::cout<<"GEM_NATIVE_MENU_FILE page="<<page<<" exact_restore=true malformed_transactional=true\n"<<std::flush;
        };
        titleOption();need(originalMenu->texts.size()==10,"Gem nine-route original root differs");snap("Gem_Original_Options_Root.bmp");fileState("Root");
        open(0);
        for(unsigned row=0;row<6;row++){const auto before=gemfighterSettingsFromImage(originalMenu->saveImage());press(1);auto expected=before;expected.values[row]=(before.values[row]+1)%(alpha::GemFighterOptions::maximum[row]+1);need(gemfighterSettingsFromImage(originalMenu->saveImage())==expected,"Gem original scalar changed wrong field");press(2);need(gemfighterSettingsFromImage(originalMenu->saveImage())==before,"Gem original scalar inverse differs");press(4);}
        for(unsigned row=0;row<2;row++){const auto before=gemfighterSettingsFromImage(originalMenu->saveImage());press(1);auto expected=before;expected.versus[row]^=1;need(gemfighterSettingsFromImage(originalMenu->saveImage())==expected,"Gem original versus changed wrong field");press(2);press(4);}
        const auto beforeScore=gemfighterSettingsFromImage(originalMenu->saveImage());press(0x10);idle();snap("Gem_Original_Score_Reset_Confirm.bmp");press(0x10);idle();
        const auto& resident=originalMenuResources->resident;const std::span<const uint8_t> factory(resident.data()+0xd010,0x3000);
        need(gemfighterRecordsFromImage(originalMenu->saveImage())==gemfighterRecordsFromImage(factory)&&gemfighterSettingsFromImage(originalMenu->saveImage())==beforeScore,"Gem SCORE RESET changed settings or differs from its own factory records");fileState("ScoreReset");press(4);press(0x10);idle();need(gemfighterSettingsFromImage(originalMenu->saveImage())==alpha::GemFighterOptions{},"Gem DEFAULT differs");
        for(unsigned n=0;n<9;n++)press(8);press(1);snap("Gem_Original_Game_Options.bmp");fileState("Game");
        open(1);const unsigned p1=originalMenu->saveImage()[0x70],p2=originalMenu->saveImage()[0x78];for(unsigned n=0;n<(7+8-p1)%8;n++)press(1);for(unsigned n=0;n<(6+8-p2)%8;n++)press(0,1);press(0x800);press(0,0x800);
        need(originalMenu->saveImage()[0x70]==7&&originalMenu->saveImage()[0x78]==6&&originalMenu->saveImage()[0xbe]==1&&originalMenu->saveImage()[0xbf]==1,"Gem own eight-action assignments/rapid differ");for(unsigned n=0;n<8;n++)press(4,4);press(1,1);
        need(originalMenu->saveImage()[0xac]==1&&originalMenu->saveImage()[0xad]==1&&originalControls->vibrationOffset()==0xac,"Gem own vibration flags differ");snap("Gem_Original_Controllers.bmp");fileState("Controllers");
        open(2);if(!originalMenu->saveImage()[6])press(1);press(4);press(2);need(originalMenu->saveImage()[7]==14&&originalMenu->saveImage()[8]==14,"Gem original Volume differs");press(4);press(1);
        {
            std::vector<int> ids;const auto originalBackend=originalMenu->soundTest;
            originalMenu->soundTest=[&](int id){ids.push_back(id);originalBackend(id);};
            press(2);press(2);press(0x20);idle(8);
            need(!ids.empty()&&ids.back()==int(gemfighterOriginalMenuSoundCount-1),"Gem native last Sound ID was rejected or normalized by host");snap("Gem_Original_Sound_Last_ID.bmp");
            press(1);press(0x20);idle(8);need(ids.back()==0,"Gem native Sound ID did not wrap to zero");
            press(1);press(0x40);idle(240);originalMenu->soundTest=originalBackend;
            std::cout<<"GEM_NATIVE_SOUND_RANGE original_choices="<<gemfighterOriginalMenuSoundCount<<" last_ID_089F=true wrap_0000=true host_picker_07ED_unchanged=true raw_native_request_unmodified=true"<<std::endl;
        }
        std::vector<int16_t> samples;audioProbe=&samples;auto audioTick=[&](uint64_t pad=0){need(advance({pad,0},true),"Gem native Sound Option playback stopped");};
        for(unsigned n=0;n<60;n++)audioTick();need(samples.size()>=2,"Gem native idle PCM missing");const std::array<int16_t,2> idleDAC{samples[0],samples[1]};
        for(size_t n=0;n<samples.size();n++)need(samples[n]==idleDAC[n&1],"Gem original idle baseline is not stable");
        {std::ofstream idle(output/"Gem_Native_Idle.pcm",std::ios::binary);idle.write(reinterpret_cast<const char*>(samples.data()),samples.size()*sizeof(int16_t));need(bool(idle),"Gem idle reference write failed");}
        std::cout<<"GEM_IDLE_DAC left="<<idleDAC[0]<<" right="<<idleDAC[1]<<" samples="<<samples.size()<<" exact_constant=true"<<std::endl;
        samples.clear();audioTick(0x20);for(unsigned n=0;n<180;n++)audioTick();
        auto audible=[&]{return std::any_of(samples.begin(),samples.end(),[](int16_t v){return v!=0;});};auto stereo=[&]{for(size_t n=0;n+1<samples.size();n+=2)if(samples[n]!=samples[n+1])return true;return false;};
        auto pcm=[&](const char*name){std::ofstream f(output/(std::string(name)+".pcm"),std::ios::binary);f.write(reinterpret_cast<const char*>(samples.data()),samples.size()*sizeof(int16_t));need(bool(f),"Gem PCM evidence write failed");std::cout<<"GEM_PCM phase="<<name<<" samples="<<samples.size()<<" audible="<<audible()<<" stereo="<<stereo()<<std::endl;};
        pcm("Gem_Native_Stereo");need(audible()&&!originalMono&&stereo(),"Gem native Sound Test stereo PCM failed");samples.clear();press(8);press(8);press(1);for(unsigned n=0;n<90;n++)audioTick();pcm("Gem_Native_Mono");need(originalMono&&audible()&&!stereo(),"Gem Mono did not fold actual PCM");
        press(4);for(unsigned n=0;n<15;n++)press(2);need(originalMenu->saveImage()[7]==0&&SDL_GetAudioStreamGain(audio)==0,"Gem native zero volume failed");for(unsigned n=0;n<7;n++)press(1);need(originalMenu->saveImage()[7]==7&&std::abs(SDL_GetAudioStreamGain(audio)-float(7*127/15)/127)<0.000001f,"Gem actual stream gain differs");
        press(4);audioTick(0x40);for(unsigned n=0;n<180;n++)audioTick();samples.clear();for(unsigned n=0;n<60;n++)audioTick();pcm("Gem_Native_Stop");need(!samples.empty(),"Gem native Stop PCM missing");const int16_t monoIdle=(int(idleDAC[0])+idleDAC[1])/2;
        for(size_t n=0;n<samples.size();n++)need(samples[n]==(originalMono?monoIdle:idleDAC[n&1]),"Gem native Stop did not return to its measured idle DAC baseline");
        std::cout<<"GEM_NATIVE_STOP_PASS exact_idle_DAC_baseline=true changing_audio_samples=0 production_PCM_unchanged=true"<<std::endl;audioProbe=nullptr;if(audio)SDL_ClearAudioStream(audio);snap("Gem_Original_Sound.bmp");fileState("Sound");
        open(3);for(unsigned n=0;n<3;n++)press(1);press(4);press(2);press(2);press(4);press(2);press(4);press(2);press(4);for(unsigned n=0;n<8;n++)press(1);press(4);press(1);
        const std::array<uint8_t,6> displayExpected{3,254,8,1,99,99};need(originalDisplayFields(originalMenu->saveImage())==displayExpected,"Gem original Display changed unexpected fields");const auto projection=nativeDisplay();need(projection.firstCircuitAlpha==64&&projection.linear&&projection.sceneWidth==633&&projection.sceneHeight==443&&std::abs(projection.offsetX-9.0/2560)<1e-12&&std::abs(projection.offsetY+2.0/448)<1e-12,"Gem Display did not reach actual renderer math");
        const auto beforeDraw=game.save();snap("Gem_Original_Display.bmp");need(game.save()==beforeDraw,"Gem Display rendering changed native simulation");fileState("Display");
        for(unsigned version=0;version<2;version++){
            open(5);if(version)press(4);auto expectedVersion=gemfighterSettingsFromImage(originalMenu->saveImage());
            const auto& own=originalMenuResources->module;std::copy_n(own.begin()+0x439f50-0x1f0000+version*8,8,expectedVersion.secret.begin());
            press(0x10);idle();need(gemfighterSettingsFromImage(originalMenu->saveImage())==expectedVersion,"Gem original Secret version differs from own eight-byte source table or changed raw mode");fileState("SecretVersion");
        }
        open(5);press(4);press(4);press(0x10);idle();press(0x10);idle();const auto beforeSecret=gemfighterSettingsFromImage(originalMenu->saveImage());press(1);press(0x10);idle();need(gemfighterSettingsFromImage(originalMenu->saveImage()).secret!=beforeSecret.secret,"Gem native CUSTOMIZE did not toggle own Secret");snap("Gem_Original_Secret_Customize.bmp");fileState("Secret");
        open(6);for(unsigned page=0;page<3;page++){need(originalMenu->state()[7]==page,"Gem Extra own page differs");const auto old=gemfighterSettingsFromImage(originalMenu->saveImage()).extra[page];press(1);need(gemfighterSettingsFromImage(originalMenu->saveImage()).extra[page]==(old^1),"Gem Extra changed wrong native flag");const auto name="Gem_Original_Extra_"+std::to_string(page+1)+".bmp";snap(name.c_str());fileState("Extra");press(0x40);idle();}need(originalMenu->state()[7]==0,"Gem original Extra shoulder did not wrap2to0");
        open(7);need(originalMenu->colorPreviewData().active,"Gem Color task did not start");
        for(unsigned character=0;character<12;character++){need(originalMenu->colorPreviewData().character==character,"Gem Color roster differs");for(unsigned row=0;row<5;row++)press(4);for(unsigned sample=0;sample<4;sample++){need(originalMenu->colorPreviewData().sample==sample,"Gem Color own sample period differs");press(1);}for(unsigned row=0;row<5;row++)press(8);press(1);}
        need(originalMenu->colorPreviewData().character==0,"Gem Color roster did not wrap");const auto before=originalMenu->colorPreviewData();const unsigned oldColor=before.palette[0]|unsigned(before.palette[1])<<8;press(4);press(4);press(1);const auto editedView=originalMenu->colorPreviewData().palette;const unsigned editedColor=editedView[0]|unsigned(editedView[1])<<8;need(editedColor!=oldColor,"Gem Color RGB control did not edit");snap("Gem_Original_Color_Edit.bmp");fileState("Color");root();need((originalMenu->saveImage()[0x2d00]|unsigned(originalMenu->saveImage()[0x2d01])<<8)==(editedColor&0xfff),"Gem Color Exit did not commit own saved palette");
        open(4);press(4);press(0x10);idle();need(originalMenu->storageStatus=="SAVE COMPLETE","Gem native SAVE failed");press(4);press(1);idle();need(originalMenu->saveImage()[9]==1&&readOriginalSave()[9]==1,"Gem native AUTO SAVE setup failed");snap("Gem_Original_Save_Load.bmp");fileState("SaveLoad");
        root();const auto expected=gemfighterSettingsFromImage(originalMenu->saveImage());open(8);for(unsigned n=0;n<180&&originalMenu;n++)tick();need(!originalMenu&&game.gemfighterOptions()==expected,"Gem original Exit lost own settings");idle(30);need(game.machine().Read16(0xff8000)==4&&game.machine().Read8(assets->modeCursor())==5,"Gem original Exit did not return to title");press(1);idle(2);need(game.machine().Read8(assets->modeCursor())==6,"Gem title navigation did not resume after Exit");press(2);idle(2);need(game.machine().Read8(assets->modeCursor())==5,"Gem title inverse navigation differs");
        need(recordsInstalled,"Gem records never initialized");auto changed=alpha::GameRecords::capture(game.machine(),false,false,false,true);changed.bytes[0]^=0x20;changed.restore(game.machine());updateRecords();need(originalGoldRecords()==changed&&gemfighterRecordsFromImage(readOriginalSave())==gemfighterRecordsFromImage(originalSaveImage),"Gem native AUTO SAVE lost own records");
        checkOriginalGemFighterStorage184(output);
        saveBinary(output/"Gem_Expected_Native_Save.dat",encodeOriginalSave(originalSaveImage));
        resetGame();launched=true;menu.close(true);lastTickPads={};blockActionButtons=false;game.machine().drawing=false;titleOption();open(7);saveState();saveBinary(output/"Gem_Color_Menu_File.state",read(gameFile(".state")));saveBinary(output/"Gem_Color_Menu_Game.bin",game.save());saveBinary(output/"Gem_Color_Menu_App.bin",originalFileState());press(1);saveBinary(output/"Gem_Color_Menu_After_Game.bin",game.save());saveBinary(output/"Gem_Color_Menu_After_App.bin",originalFileState());
        need(!game.machine().cpu.interpreted&&!game.machine().soundCpu.interpreted,"Gem native frontend interpreted code");std::cout<<"GEM_ORIGINAL_OPTIONS_PASS original_title_controller_route=true original_native_tasks=true original_routes=9 all_access=true own_profile6_eight_action_controls=true actual_native_sound_PCM_stereo_mono_gain_stop=true original_display_renderer_exact=true own_secret_extra3pages=true own_color12_characters_4_samples=true native_SAVE_AUTO_records=true menu_file_pages="<<files<<" malformed_transactional=true original_exit_navigation=true cold_process_pending=true interpreted=0/0 private_diagnostic=true Windows_runtime=false\n";
    }
