// Private production-path save isolation checks, included inside App.
    void checkAlpha3UpperSaveIsolation182(const std::filesystem::path& output,bool cold=false){
        using namespace alpha::native_options;
        auto need=[](bool b,const char*s){if(!b)throw std::runtime_error(s);};
        need(assets->isAlpha3()||assets->upper,"Isolation check requires Alpha3 or Upper");std::filesystem::create_directories(output);
        auto read=[&](const std::filesystem::path&p){std::ifstream f(p,std::ios::binary);need(bool(f),"Missing isolation fixture");return std::vector<uint8_t>{std::istreambuf_iterator<char>(f),{}};};
        using Tree=std::map<std::string,std::array<uint8_t,32>>;
        auto tree=[&](const std::filesystem::path&base){Tree result;if(std::filesystem::exists(base))for(const auto&it:std::filesystem::recursive_directory_iterator(base))if(it.is_regular_file()){const auto data=read(it.path());std::array<uint8_t,32> hash;crypto_hash_sha256(hash.data(),data.data(),data.size());result[it.path().lexically_relative(base).generic_string()]=hash;}return result;};
        auto legacy=[&]{Tree result;for(const auto&it:std::filesystem::directory_iterator(preferences))if(it.is_regular_file()){const auto data=read(it.path());std::array<uint8_t,32> hash;crypto_hash_sha256(hash.data(),data.data(),data.size());result[it.path().filename().generic_string()]=hash;}return result;};
        const auto legacyBefore=legacy();const auto a3dir=alpha::titleSaveDirectory(preferences,"alpha3"),upperdir=alpha::titleSaveDirectory(preferences,"upper");need(a3dir!=upperdir,"Isolated title directories alias");
        auto check=[&]{const bool u=assets->upper;const auto doc=readOriginalDocument();need(doc.owner==(u?OriginalSaveOwner::Upper:OriginalSaveOwner::Alpha3),"Wrong native document owner");
            need((u?game.upperOptions().values[0]:game.alpha3Options().values[0])==(u?2:6),"Title loaded another title's difficulty");
            need((originalSaveImage[0x2840]|unsigned(originalSaveImage[0x2841])<<8)==(u?0xabc:0x123),"Title loaded another title's saved color");
            need(originalGoldRecords().bytes[0]==(u?0x22:0x11),"Title loaded another title's records");
            need(volume==(u?37u:61u)&&filter==(u?alpha::VideoFilter::Nearest:alpha::VideoFilter::Normal2x),"Title inherited another title's presentation settings");
            need(input.key(0,4)==(u?SDL_SCANCODE_E:SDL_SCANCODE_Q),"Title inherited another title's controller binding");
            OriginalGoldMenu importer(originalMenuResources->module,originalMenuResources->elf,originalSaveImage,originalMenuResources->resident,nativeMenuDefinition(),originalMenuResources->externalData);
            const auto colors=importer.gamePaletteImage();for(unsigned n=0;n<colors.size();++n)need(game.machine().Read8((u?0x18ce70:0x1515f0)+n)==colors[n],"Title loaded another title's native palette");
        };
        auto persist=[&]{writeNativeSettings(originalSaveImage);writeOriginalSave(originalSaveImage);saveSettings();std::string error;need(input.save(controllerSavePath(),error),"Isolated controller save failed");saveState();};
        auto configure=[&]{const bool u=assets->upper;
            if(u){auto value=game.upperOptions();value.values[0]=2;game.upperOptions(value);}else{auto value=game.alpha3Options();value.values[0]=6;game.alpha3Options(value);}
            writeNativeSettings(originalSaveImage);const unsigned color=u?0xabc:0x123;originalSaveImage[0x2840]=color;originalSaveImage[0x2841]=color>>8;
            auto records=originalGoldRecords();records.bytes[0]=u?0x22:0x11;writeNativeRecords(originalSaveImage,records.bytes);this->records=records;recordsInstalled=false;
            OriginalGoldMenu importer(originalMenuResources->module,originalMenuResources->elf,originalSaveImage,originalMenuResources->resident,nativeMenuDefinition(),originalMenuResources->externalData);importNativePalettes(importer);
            volume=u?37:61;filter=u?alpha::VideoFilter::Nearest:alpha::VideoFilter::Normal2x;input.reset();std::string error;need(input.assign_key(0,4,u?SDL_SCANCODE_E:SDL_SCANCODE_Q,error),"Isolated test binding failed");persist();check();
        };
        auto crossReject=[&]{const bool u=assets->upper;const std::string other=u?"alpha3":"upper";const auto ownNative=read(originalSavePath()),ownState=read(gameFile(".state"));const auto ownCore=game.save(),ownApp=originalFileState();const auto otherBefore=tree(alpha::titleSaveDirectory(preferences,other));
            const auto foreignNative=read(alpha::titleNativeSavePath(preferences,other));saveBinary(originalSavePath(),foreignNative);bool rejected=false;try{readOriginalSave();}catch(const OriginalSaveFormatError&){rejected=true;}saveBinary(originalSavePath(),ownNative);need(rejected&&game.save()==ownCore&&originalFileState()==ownApp,"Foreign native save was accepted or changed active data");
            const auto foreignState=read(alpha::titleGameSavePath(preferences,other,".state"));saveBinary(gameFile(".state"),foreignState);rejected=false;try{loadState();}catch(const std::exception&){rejected=true;}saveBinary(gameFile(".state"),ownState);need(rejected&&game.save()==ownCore&&originalFileState()==ownApp,"Foreign state was accepted or damaged active data");
            need(tree(alpha::titleSaveDirectory(preferences,other))==otherBefore,"Foreign save rejection changed the other title's files");
        };
        if(cold){check();const auto a=tree(a3dir),u=tree(upperdir);loadState();check();need(tree(a3dir)==a&&tree(upperdir)==u&&legacy()==legacyBefore,"Cold state load wrote or changed another title's saves");
            std::cout<<"ALPHA3_UPPER_SAVE_ISOLATION_COLD title="<<assets->key()<<" own_settings_records_colors_controls_presentation=true owned_document=true own_state_exact=true both_title_file_trees_unchanged=true legacy_unchanged=true separate_process=true\n";return;
        }
        if(!assets->isAlpha3())launchGame("alpha3");configure();const auto a3first=tree(a3dir);need(a3first.size()>=4,"Alpha3 isolated files incomplete");
        launchGame("upper");need(volume!=61&&input.key(0,4)!=SDL_SCANCODE_Q,"Upper inherited active Alpha3 settings before its first save");configure();const auto upperFirst=tree(upperdir);need(upperFirst.size()>=4&&tree(a3dir)==a3first,"Saving Upper changed Alpha3 files");crossReject();
        launchGame("alpha3");check();crossReject();persist();need(tree(upperdir)==upperFirst,"Saving Alpha3 changed Upper files");const auto a3final=tree(a3dir);
        launchGame("upper");check();loadState();check();persist();need(tree(a3dir)==a3final,"Upper state/save operation changed Alpha3 files");
        need(legacy()==legacyBefore,"Isolation modified a legacy shared input");
        std::ofstream report(output/"Isolation_50_Verification.txt");report<<"Alpha3="<<a3dir<<"\nUpper="<<upperdir<<"\nAlpha3Files="<<a3final.size()<<"\nUpperFiles="<<tree(upperdir).size()<<"\nLegacyFilesUnchanged="<<legacyBefore.size()<<"\n";
        std::cout<<"ALPHA3_UPPER_SAVE_ISOLATION_PASS separate_title_directories=true document_owner_binding=true cross_document_rejected_both_directions=true cross_state_rejected_both_directions=true settings_records_colors_controls_presentation_distinct=true save_load_both_directions_other_tree_byte_identical=true legacy_inputs_unchanged=true cold_pending=true Windows_runtime=false\n";
    }
