// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of cps2recomp.
//
// Match replays (match_replay.h): the files, keeping a match as it is played, and the viewer that plays one back.
#include "match_replay.h"

#include "game_info.h"
#include "i18n.h"
#include "port.h"
#include "soundtrack.h" // (TextPath, PathText)
#include "../fight/battle.h"
#include "../fight/fight.h"
#include "../recomp-common/text.h"
#include "../runtime/game.h"

#include <SDL3/SDL.h>
#include <zlib.h>

#include <algorithm>
#include <chrono>
#include <cstring>
#include <ctime>

using namespace cps2recomp;

namespace port {

namespace {
    constexpr char kMagic[4] = {'C', '2', 'R', 'P'};
    constexpr uint32_t kFormat = 1;
    constexpr const char *kExtension = ".c2r";

    struct Out {
        std::vector<uint8_t> bytes;
        void Raw(const void *p, size_t size) {
            const uint8_t *b = static_cast<const uint8_t *>(p);
            bytes.insert(bytes.end(), b, b + size);
        }
        void U32(uint32_t v) {
            const uint8_t b[4] = {static_cast<uint8_t>(v), static_cast<uint8_t>(v >> 8), static_cast<uint8_t>(v >> 16), static_cast<uint8_t>(v >> 24)};
            Raw(b, 4);
        }
        void U16(uint16_t v) {
            const uint8_t b[2] = {static_cast<uint8_t>(v), static_cast<uint8_t>(v >> 8)};
            Raw(b, 2);
        }
        void Text(const std::string &text) {
            U32(static_cast<uint32_t>(text.size()));
            Raw(text.data(), text.size());
        }
    };
    struct In {
        const std::vector<uint8_t> &bytes;
        size_t at = 0;
        bool ok = true;
        bool Raw(void *p, size_t size) {
            if (!ok || size > bytes.size() - at) {
                ok = false;
                return false;
            }
            memcpy(p, bytes.data() + at, size);
            at += size;
            return true;
        }
        uint32_t U32() {
            uint8_t b[4] = {};
            Raw(b, 4);
            return b[0] | (b[1] << 8) | (b[2] << 16) | (static_cast<uint32_t>(b[3]) << 24);
        }
        uint16_t U16() {
            uint8_t b[2] = {};
            Raw(b, 2);
            return static_cast<uint16_t>(b[0] | (b[1] << 8));
        }
        std::string Text() {
            const uint32_t size = U32();
            if (!ok || size > bytes.size() - at) {
                ok = false;
                return {};
            }
            std::string text(reinterpret_cast<const char *>(bytes.data() + at), size);
            at += size;
            return text;
        }
    };

    bool Pack(const std::vector<uint8_t> &raw, std::vector<uint8_t> &packed, int level) {
        uLongf size = compressBound(static_cast<uLong>(raw.size()));
        packed.resize(size);
        if (compress2(packed.data(), &size, raw.data(), static_cast<uLong>(raw.size()), level) != Z_OK) {
            return false;
        }
        packed.resize(size);
        return true;
    }
    bool Unpack(const uint8_t *packed, size_t packedSize, size_t rawSize, std::vector<uint8_t> &raw) {
        raw.resize(rawSize);
        uLongf size = static_cast<uLongf>(rawSize);
        return uncompress(raw.data(), &size, packed, static_cast<uLong>(packedSize)) == Z_OK && size == rawSize;
    }
    bool ReadAll(const std::string &path, std::vector<uint8_t> &data, size_t most = SIZE_MAX) {
        std::error_code error;
        const auto size = std::filesystem::file_size(TextPath(path), error);
        if (error) {
            return false;
        }
        FILE *f = nullptr;
#ifdef _WIN32
        f = _wfopen(TextPath(path).wstring().c_str(), L"rb");
#else
        f = fopen(path.c_str(), "rb");
#endif
        if (!f) {
            return false;
        }
        data.resize(std::min(static_cast<size_t>(size), most));
        const bool ok = fread(data.data(), 1, data.size(), f) == data.size();
        fclose(f);
        return ok;
    }
    FILE *WriteOpen(const std::string &path) {
#ifdef _WIN32
        return _wfopen(TextPath(path).wstring().c_str(), L"wb");
#else
        return fopen(path.c_str(), "wb");
#endif
    }
    // A feature of the match's that the replay is played with (what changes play); the rest are the player's own now
    bool Shared(const Feature &feature) {
        const std::string category = feature.category, name = feature.name;
        if (feature.flags & (kFeatureTraining | kFeatureSession)) {
            return false;
        }
        if (category == "Online" || category == "Replays" || category == kReplayViewer || category == "Sound" || category == "Arcade monitor" ||
            (category == "Display" && name.rfind("widescreen", 0) != 0)) {
            return false;
        }
        static const char *const kOwn[] = {"run_ahead", "early_frame", "rewind", "practice_point", "rapid_fire", "socd", "keyboard_only",
                                           "custom_soundtrack", "match_replays"};
        return std::none_of(std::begin(kOwn), std::end(kOwn), [&name](const char *own) { return name == own; });
    }
    std::string Upper(std::string text) {
        for (char &c : text) {
            c = static_cast<char>(toupper(static_cast<unsigned char>(c)));
        }
        return text;
    }
    double MsSince(std::chrono::steady_clock::time_point from) {
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count();
    }
} // namespace

// The training readouts that only show things, which the Replay viewer page has a switch of its own for
const char *const kReplayShown[] = {"hit_boxes", "input_display", "frame_data", "frame_meter", "damage_readout",
                                    "stun_readout", "custom_combo_readout", "throw_range", "attack_readout"};

std::string MatchReplay::Length(uint32_t frames) {
    const uint32_t seconds = frames / 60;
    char text[24];
    snprintf(text, sizeof(text), "%u:%02u", seconds / 60, seconds % 60);
    return text;
}

bool MatchReplay::Write(const std::string &path, const Data &data) {
    Out head;
    head.Raw(kMagic, 4);
    head.U32(kFormat);
    head.Text(data.game);
    head.Text(data.version);
    head.U32(data.stateVersion);
    head.U32(static_cast<uint32_t>(data.when));
    head.U32(static_cast<uint32_t>(static_cast<uint64_t>(data.when) >> 32));
    head.U32(data.frames);
    head.U32(data.fought);
    head.U32(data.online ? 1 : 0);
    head.Text(data.label);
    head.U32(static_cast<uint32_t>(data.rounds.size()));
    for (const uint32_t round : data.rounds) {
        head.U32(round);
    }
    head.U32(static_cast<uint32_t>(data.features.size()));
    for (const auto &[name, value] : data.features) {
        head.Text(name);
        head.U32(static_cast<uint32_t>(value));
    }
    Out body;
    body.U32(static_cast<uint32_t>(data.state.size()));
    body.Raw(data.state.data(), data.state.size());
    body.U32(static_cast<uint32_t>(data.changes.size()));
    for (const auto &[frame, pads] : data.changes) {
        body.U32(frame);
        for (const uint16_t pad : pads) {
            body.U16(pad);
        }
    }
    body.U32(static_cast<uint32_t>(data.hashes.size()));
    for (const auto &[frame, hash] : data.hashes) {
        body.U32(frame);
        body.U32(hash);
    }
    std::vector<uint8_t> packed;
    if (!Pack(body.bytes, packed, 6)) {
        return false;
    }
    head.U32(static_cast<uint32_t>(body.bytes.size()));
    head.U32(static_cast<uint32_t>(packed.size()));
    FILE *f = WriteOpen(path);
    if (!f) {
        return false;
    }
    const bool ok = fwrite(head.bytes.data(), 1, head.bytes.size(), f) == head.bytes.size() && fwrite(packed.data(), 1, packed.size(), f) == packed.size();
    fclose(f);
    return ok;
}

bool MatchReplay::Read(const std::string &path, Data &data, bool headOnly, std::string &error) {
    std::vector<uint8_t> bytes;
    if (!ReadAll(path, bytes, headOnly ? 65536 : SIZE_MAX)) {
        error = "Can't read " + path;
        return false;
    }
    In in{bytes};
    char magic[4] = {};
    in.Raw(magic, 4);
    if (!in.ok || memcmp(magic, kMagic, 4) != 0 || in.U32() != kFormat) {
        error = "Not a replay this version reads.";
        return false;
    }
    data = {};
    data.game = in.Text();
    data.version = in.Text();
    data.stateVersion = in.U32();
    const uint64_t low = in.U32(), high = in.U32();
    data.when = static_cast<int64_t>(low | (high << 32));
    data.frames = in.U32();
    data.fought = in.U32();
    data.online = in.U32() != 0;
    data.label = in.Text();
    const uint32_t rounds = in.U32();
    for (uint32_t n = 0; n < rounds && in.ok && n < 1000; n++) {
        data.rounds.insert(in.U32());
    }
    const uint32_t features = in.U32();
    for (uint32_t n = 0; n < features && in.ok; n++) {
        std::string name = in.Text();
        data.features.push_back({std::move(name), static_cast<int>(in.U32())});
    }
    const uint32_t rawSize = in.U32(), packedSize = in.U32();
    if (!in.ok) {
        error = "The replay's file is cut short.";
        return false;
    }
    if (headOnly) {
        return true;
    }
    std::vector<uint8_t> raw;
    if (packedSize > bytes.size() - in.at || !Unpack(bytes.data() + in.at, packedSize, rawSize, raw)) {
        error = "The replay's file is cut short.";
        return false;
    }
    In body{raw};
    data.state.resize(body.U32());
    body.Raw(data.state.data(), data.state.size());
    const uint32_t changes = body.U32();
    for (uint32_t n = 0; n < changes && body.ok; n++) {
        const uint32_t frame = body.U32();
        Pads pads{};
        for (uint16_t &pad : pads) {
            pad = body.U16();
        }
        data.changes[frame] = pads;
    }
    const uint32_t hashes = body.U32();
    for (uint32_t n = 0; n < hashes && body.ok; n++) {
        const uint32_t frame = body.U32();
        data.hashes[frame] = body.U32();
    }
    if (!body.ok) {
        error = "The replay's file is cut short.";
        return false;
    }
    return true;
}

std::vector<MatchReplay::Entry> MatchReplay::List(const std::string &folder) {
    struct Found {
        int64_t when;
        Entry entry;
    };
    std::vector<Found> found;
    std::error_code ignored;
    if (folder.empty()) {
        return {};
    }
    for (const auto &file : std::filesystem::directory_iterator(TextPath(folder), ignored)) {
        if (file.path().extension() != kExtension) {
            continue;
        }
        Data data;
        std::string error;
        const std::string path = PathText(file.path());
        if (!Read(path, data, true, error)) {
            continue;
        }
        char stamp[32] = "";
        const std::time_t when = static_cast<std::time_t>(data.when);
        if (const std::tm *local = std::localtime(&when)) {
            std::strftime(stamp, sizeof(stamp), "%b %d %H:%M", local);
        }
        Entry entry;
        entry.path = path;
        const size_t rounds = data.rounds.size();
        entry.title = std::string(stamp) + "  " + Length(data.frames) + (data.label.empty() ? "" : "  " + data.label) +
                      (rounds ? "  " + std::to_string(rounds) + (rounds == 1 ? " round" : " rounds") : "");
        entry.playable = data.game == GAME_ID && data.version == BuildVersion() && data.stateVersion == Port::StateVersion();
        if (!entry.playable) {
            entry.detail = "Kept by version " + data.version + ": only the version that kept a match can play it again.";
        } else {
            entry.detail = "Watch it, step through it and play on from it. The bar at the bottom shows the controls.";
        }
        found.push_back({data.when, std::move(entry)});
    }
    std::sort(found.begin(), found.end(), [](const Found &a, const Found &b) { return a.when > b.when; });
    std::vector<Entry> list;
    for (Found &one : found) {
        list.push_back(std::move(one.entry));
    }
    return list;
}

// ---------------------------------------------------------------------------------------------------------------
// The port's part: keeping a match

uint32_t Port::GameHash() {
    // (the game alone: not its picture, which the viewer's switches draw over, nor the sound side, which a custom
    // soundtrack changes)
    const bool picture = opt.hashPicture, noPicture = opt.hashNoPicture, noSound = opt.hashNoSound;
    opt.hashPicture = false;
    opt.hashNoPicture = true;
    opt.hashNoSound = true;
    const uint32_t hash = StateHash();
    opt.hashPicture = picture;
    opt.hashNoPicture = noPicture;
    opt.hashNoSound = noSound;
    return hash;
}

void Port::MatchBegin(bool online) {
    MatchReplay &r = matches;
    if (getenv("CPS2RECOMP_REPLAY_DEBUG")) {
        fprintf(stderr, "replay: a match begins (%s)\n", online ? "online" : "offline");
    }
    r.made = {};
    r.made.game = GAME_ID;
    r.made.version = BuildVersion();
    r.made.stateVersion = StateVersion();
    r.made.when = static_cast<int64_t>(std::time(nullptr));
    r.made.online = online;
    r.made.label = online ? "Online" : "";
    for (const Feature &feature : TheGame().features) {
        r.made.features.push_back({feature.name, FeatureSetting(feature.name)});
    }
    KeepState(r.made.state);
    if (getenv("CPS2RECOMP_REPLAY_DEBUG")) {
        fprintf(stderr, "replay: begins at hash %08x\n", GameHash());
    }
    r.lastFought = 0;
    r.lastHeld = {};
    r.madeFighting = false;
    r.recording = true;
}

void Port::MatchEnd(bool keep) {
    MatchReplay &r = matches;
    if (!r.recording) {
        return;
    }
    r.recording = false;
    MatchReplay::Data &made = r.made;
    if (!made.online) {
        // (the match, and a moment after its last round)
        const uint32_t frames = std::min(made.frames, r.lastFought + MatchReplay::kTail);
        made.frames = frames;
        made.changes.erase(made.changes.lower_bound(frames), made.changes.end());
        made.hashes.erase(made.hashes.upper_bound(frames), made.hashes.end());
    }
    const std::string folder = matches.folder;
    // (a match somebody played: the attract mode's fights have next to no input)
    if (!keep || folder.empty() || made.fought < MatchReplay::kLeast || made.changes.size() < 20) {
        if (getenv("CPS2RECOMP_REPLAY_DEBUG")) {
            fprintf(stderr, "replay: not kept (keep %d, folder '%s', %u frames fought, %zu changes)\n", keep, folder.c_str(), made.fought,
                    made.changes.size());
        }
        made = {};
        return;
    }
    std::error_code ignored;
    std::filesystem::create_directories(TextPath(folder), ignored);
    char stamp[32] = "";
    const std::time_t when = static_cast<std::time_t>(made.when);
    if (const std::tm *local = std::localtime(&when)) {
        std::strftime(stamp, sizeof(stamp), "%Y%m%d-%H%M%S", local);
    }
    const std::string path = folder + stamp + kExtension;
    if (MatchReplay::Write(path, made)) {
        fprintf(stderr, "replay: kept %s (%s, %zu rounds, %zu changes of the controls)\n", path.c_str(), MatchReplay::Length(made.frames).c_str(),
                made.rounds.size(), made.changes.size());
        Said("MATCH REPLAY SAVED");
    } else {
        fprintf(stderr, "replay: cannot write %s\n", path.c_str());
    }
    made = {};
    // (the oldest go)
    std::vector<std::string> files;
    for (const auto &file : std::filesystem::directory_iterator(TextPath(folder), ignored)) {
        if (file.path().extension() == kExtension) {
            files.push_back(PathText(file.path()));
        }
    }
    std::sort(files.begin(), files.end()); // (named by their time)
    for (size_t n = 0; n + MatchReplay::kMost < files.size(); n++) {
        std::filesystem::remove(TextPath(files[n]), ignored);
    }
}

void Port::MatchConfirmed(uint64_t at, const uint16_t *pads, uint32_t hash) {
    MatchReplay &r = matches;
    if (!r.recording || !r.made.online) {
        return;
    }
    MatchReplay::Pads held{};
    std::copy(pads, pads + held.size(), held.begin());
    if (at == 0 || held != r.lastHeld) {
        r.made.changes[static_cast<uint32_t>(at)] = held;
        r.lastHeld = held;
    }
    r.made.frames = r.made.fought = static_cast<uint32_t>(at + 1);
    if (r.made.frames % MatchReplay::kHashEvery == 0) {
        r.made.hashes[r.made.frames] = hash; // (the match's own: the game without its picture or sound, as GameHash)
    }
    if (r.made.frames >= MatchReplay::kLongest) {
        MatchEnd();
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Each frame

void Port::MatchBefore(uint16_t *pressed) {
    MatchReplay &r = matches;
    if (r.playing) {
        const uint32_t sparse = MatchReplay::kKeepEvery;
        if (!r.anyTaken()) {
            // A state now and then, to go back to from anywhere (packed on another thread: a state is a few hundred KB)
            if (r.at > 0 && r.at % sparse == 0 && !r.kept.count(r.at)) {
                auto raw = std::make_shared<std::vector<uint8_t>>();
                KeepState(*raw);
                const MatchReplay::Pads now = r.now;
                r.kept[r.at] = std::async(std::launch::async, [raw, now] {
                                   MatchReplay::Kept kept;
                                   kept.size = raw->size();
                                   kept.now = now;
                                   Pack(*raw, kept.packed, 1);
                                   return kept;
                               }).share();
            }
        }
        const auto change = r.play.changes.find(r.at);
        if (change != r.play.changes.end()) {
            r.now = change->second;
        }
        uint16_t own[Machine::kMaxPlayers];
        memcpy(own, pressed, sizeof(own));
        for (size_t p = 0; p < r.now.size(); p++) {
            pressed[p] = r.at < r.play.frames ? r.now[p] : 0;
        }

        for (int side = 0; side < 2; side++) {
            if (!r.Taken(side)) {
                continue;
            }
            // (the side is the player's, from the controls that took it: all but the button that took it, until let go)
            uint16_t held = own[r.takenBy[side]];
            if (r.startHeld[side]) {
                if (held & (kStart | kCoin)) {
                    held &= static_cast<uint16_t>(~(kStart | kCoin));
                } else {
                    r.startHeld[side] = false;
                }
            }
            pressed[side] = held;
            // (a match against the computer: its side reads no controls until it is a person's)
            if (!battle::GiveToPerson(side)) {
                r.note = "WAITING FOR THE CPU'S MOVE TO END";
                r.noteUntil = tick + 2;
            }
        }
        // (and every frame's state lately, for a frame back and rewind: not on the long way to a far place)
        if (!r.anyTaken() && r.skip < static_cast<int64_t>(MatchReplay::kRingMost)) {
            StateRing::Input input;
            memcpy(input.players, pressed, sizeof(input.players));
            std::vector<uint8_t> state;
            KeepState(state);
            r.ring.Push(r.at, input, std::move(state), MatchReplay::kRingMost, MatchReplay::kRingMostBytes);
        }
        return;
    }
    const Game &game = TheGame();
    const bool on = FeatureOn("match_replays") && game.fighting && !(game.inTraining && game.inTraining()) && !FastForward();
    const bool fighting = on && game.fighting();
    if (!r.recording && fighting && !r.wasFighting) {
        MatchBegin(false);
    }
    r.wasFighting = fighting;
    if (!r.recording || r.made.online) {
        return;
    }
    if (fighting && !r.madeFighting) {
        r.made.rounds.insert(r.made.frames);
    }
    r.madeFighting = fighting;
    MatchReplay::Pads held{};
    std::copy(pressed, pressed + held.size(), held.begin());
    if (r.made.frames == 0 || held != r.lastHeld) {
        r.made.changes[r.made.frames] = held;
        r.lastHeld = held;
    }
    if (fighting) {
        r.lastFought = r.made.frames;
        r.made.fought++;
    }
}

void Port::MatchAfter() {
    MatchReplay &r = matches;
    const Game &game = TheGame();
    if (r.playing) {
        r.at++;
        const bool fighting = game.fighting && game.fighting();
        if (!r.anyTaken()) {
            if (fighting && !r.fightingNow) {
                r.play.rounds.insert(r.at - 1); // (online matches' rounds are found as they play)
                if (r.toRound && r.at - 1 > r.toRoundFrom) {
                    r.toRound = false;
                    r.skip = 0;
                }
            }
            const auto hash = r.play.hashes.find(r.at);
            if (hash != r.play.hashes.end() && hash->second != GameHash()) {
                if (!r.outOfStep) {
                    fprintf(stderr, "replay: out of step at frame %u\n", r.at);
                }
                r.outOfStep = true;
            }
            if (r.loopTo > r.loopFrom && r.at >= static_cast<uint32_t>(r.loopTo)) {
                r.pendingSeek = r.loopFrom; // (the loop: back to its start, at the next tick)
            } else if (r.at == r.play.frames && !r.over) {
                // (its last frame: stopped there, to go back or to play on from)
                r.over = true;
                r.skip = 0;
                r.toRound = false;
                r.fastHeld = false;
                paused = !opt.headless; // (a test's run goes on, with nothing held)
                steps = 0;
                fprintf(stderr, "replay: over after %u frames%s\n", r.at, r.outOfStep ? ", out of step" : ", in step");
            }
        }
        r.fightingNow = fighting;
        return;
    }
    if (!r.recording || r.made.online) {
        return;
    }
    r.made.frames++;
    if (r.made.frames % MatchReplay::kHashEvery == 0) {
        r.made.hashes[r.made.frames] = GameHash();
    }
    const bool on = FeatureOn("match_replays") && !(game.inTraining && game.inTraining());
    if (!on || r.made.frames - r.lastFought > MatchReplay::kQuiet || r.made.frames >= MatchReplay::kLongest) {
        MatchEnd();
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Playing one

bool Port::MatchPlay(const std::string &path, std::string &error) {
    MatchReplay &r = matches;
    if (net || waitingHost) {
        error = "Not while a match is hosted or played online.";
        return false;
    }
    MatchReplay::Data data;
    if (!MatchReplay::Read(path, data, false, error)) {
        return false;
    }
    if (data.game != GAME_ID || data.version != BuildVersion() || data.stateVersion != StateVersion()) {
        error = "Kept by version " + data.version + ": only the version that kept a match can play it again.";
        return false;
    }
    MatchEnd();
    if (r.playing) {
        // (another one: the player's own game and features stay the ones kept)
        for (const auto &[name, value] : r.ownFeatures) {
            SetFeatureForNow(name.c_str(), value);
        }
    } else {
        // (the features a replay is played with, as they were: the rest, the viewer's switches among them, are the
        // player's own all along)
        KeepState(r.ownState);
        r.ownFeatures.clear();
        for (const Feature &feature : TheGame().features) {
            if (Shared(feature)) {
                r.ownFeatures[feature.name] = FeatureSetting(feature.name);
            }
        }
    }
    r.play = std::move(data);
    r.path = path;
    for (const auto &[name, value] : r.play.features) {
        for (const Feature &feature : TheGame().features) {
            if (name == feature.name && Shared(feature)) {
                SetFeatureForNow(feature.name, value);
            }
        }
    }
    r.playing = true;
    r.kept.clear();
    r.ring.Clear();
    r.slow = 1;
    r.loopFrom = r.loopTo = -1;
    r.fastHeld = r.rewindHeld = false;
    r.pendingSeek = -1;
    SetWatching(true);
    rewind.ring.Clear();
    practice = {};
    MatchSeek(0, true);
    paused = false;
    steps = 0;
    r.barUntil = tick + MatchReplay::kBarTicks * 2;
    r.lastPads[0] = r.lastPads[1] = 0xFFFF; // (what is held now is not a press)
    fprintf(stderr, "replay: playing %s (%s, %zu rounds)\n", path.c_str(), MatchReplay::Length(r.play.frames).c_str(), r.play.rounds.size());
    return true;
}

void Port::MatchStop(bool putBack) {
    MatchReplay &r = matches;
    if (!r.playing) {
        return;
    }
    r.playing = false;
    SetWatching(false);
    for (const auto &[name, value] : r.ownFeatures) {
        SetFeatureForNow(name.c_str(), value);
    }
    if (putBack && !r.ownState.empty()) {
        PutBackState(r.ownState);
    }
    machine->audio.clear();
    r.ownState.clear();
    r.ownFeatures.clear();
    r.kept.clear();
    r.ring.Clear();
    r.play = {};
    r.takenState.clear();
    r.takenBy[0] = r.takenBy[1] = -1;
    r.skip = 0;
    r.toRound = false;
    r.wasFighting = true; // (the player's own game, back in the middle of whatever it was: not a match's beginning)
    paused = false;
    steps = 0;
    rewind.ring.Clear();
}

void Port::MatchSeek(int64_t to, bool afresh) {
    MatchReplay &r = matches;
    const uint32_t target = static_cast<uint32_t>(std::clamp<int64_t>(to, 0, r.play.frames));
    r.takenBy[0] = r.takenBy[1] = -1;
    r.startHeld[0] = r.startHeld[1] = false;
    r.takenState.clear();
    r.over = false;
    r.toRound = false;
    r.pendingSeek = -1;
    // (on from here, when there is no kept state between: the frames from here run)
    auto it = r.kept.upper_bound(target);
    const uint32_t nearest = it == r.kept.begin() ? 0 : std::prev(it)->first;
    if (!afresh && target >= r.at && nearest <= r.at) {
        r.skip = target - r.at;
        return;
    }
    // (else the nearest state kept at or before it; the match's own beginning if none)
    uint32_t from = 0;
    MatchReplay::Pads now{};
    const std::vector<uint8_t> *state = &r.play.state;
    std::vector<uint8_t> raw;
    if (it != r.kept.begin()) {
        --it;
        const MatchReplay::Kept &kept = it->second.get();
        if (Unpack(kept.packed.data(), kept.packed.size(), kept.size, raw)) {
            from = it->first;
            now = kept.now;
            state = &raw;
        }
    }
    PutBackState(*state);
    if (getenv("CPS2RECOMP_REPLAY_DEBUG")) {
        fprintf(stderr, "replay: put back at %u, hash %08x\n", from, GameHash());
    }
    machine->audio.clear();
    r.ring.Clear();
    r.at = from;
    r.now = now;
    r.fightingNow = from > 0 && TheGame().fighting && TheGame().fighting();
    r.skip = static_cast<int64_t>(target - from);
    if (target < from + 1) {
        r.outOfStep = false;
    }
    // (the instant replay's states and controls are of another time now)
    replay.kept.clear();
    replay.inputs.clear();
}

// A frame back (or `frames`): the state before the frame before it put back from the ring and that frame run again,
// drawn and unheard, so that the picture is of the frame it is now at; from further than the ring goes, a seek
bool Port::MatchBack(int frames) {
    MatchReplay &r = matches;
    if (r.at <= 1) {
        if (r.at == 0) {
            return false;
        }
        MatchSeek(0);
        return true;
    }
    const uint32_t target = r.at > static_cast<uint32_t>(frames) ? r.at - static_cast<uint32_t>(frames) : 1;
    if (r.ring.Empty() || r.ring.OldestFrame() > target - 1) {
        MatchSeek(target);
        return true;
    }
    r.ring.DropFrom(target);
    StateRing::Kept kept;
    if (!r.ring.Pop(kept) || kept.frame != target - 1) {
        MatchSeek(target);
        return true;
    }
    PutBackState(kept.state);
    const size_t sound = machine->audio.size();
    Step(kept.input.players);
    machine->audio.resize(sound);
    r.at = target;
    std::copy(std::begin(kept.input.players), std::end(kept.input.players), r.now.begin());
    // (`now` is what was held at the frame before: the change at `at`, if any, comes next)
    r.over = false;
    r.fightingNow = TheGame().fighting && TheGame().fighting();
    replay.kept.clear();
    replay.inputs.clear();
    return true;
}

bool Port::MatchRetry() {
    MatchReplay &r = matches;
    if (!r.playing || r.takenState.empty()) {
        return false;
    }
    PutBackState(r.takenState);
    machine->audio.clear();
    r.at = r.takenAt;
    r.now = r.takenNow;
    r.skip = 0;
    r.retries++;
    for (int side = 0; side < 2; side++) {
        r.startHeld[side] = r.Taken(side) && (pad[r.takenBy[side]] & (kStart | kCoin));
    }
    r.note = "RESET TO " + MatchReplay::Length(r.takenAt);
    r.noteUntil = tick + 120;
    paused = false;
    return true;
}

bool Port::MatchWatch() {
    MatchReplay &r = matches;
    if (!r.playing || !r.anyTaken()) {
        return false;
    }
    const uint32_t at = r.takenAt;
    PutBackState(r.takenState);
    machine->audio.clear();
    r.at = at;
    r.now = r.takenNow;
    r.takenBy[0] = r.takenBy[1] = -1;
    r.takenState.clear();
    r.ring.DropFrom(at);
    r.skip = 0;
    r.retries = 0;
    paused = true; // (stopped where it was taken, to look at it)
    steps = 0;
    r.note = "WATCHING";
    r.noteUntil = tick + 120;
    r.barUntil = tick + MatchReplay::kBarTicks;
    r.lastPads[0] = r.lastPads[1] = 0xFFFF;
    return true;
}

void Port::MatchTake(int side, int by, uint16_t button) {
    MatchReplay &r = matches;
    if (r.Taken(side)) {
        return;
    }
    if (!r.anyTaken()) {
        KeepState(r.takenState);
        r.takenAt = r.at;
        r.takenNow = r.now;
        r.retries = 0;
    }
    r.takenBy[side] = by;
    r.startHeld[side] = (button & (kStart | kCoin)) != 0;
    r.over = false;
    r.fastHeld = r.rewindHeld = false;
    r.skip = 0;
    r.toRound = false;
    r.slow = 1;
    paused = false;
    steps = 0;
    r.note = side == 0 ? "PLAYING AS P1" : "PLAYING AS P2";
    r.noteUntil = tick + 150;
}

namespace {
    // The Replay viewer page's switch for a training readout (none: the game has no such readout)
    std::string ViewerName(const char *shown) {
        return std::string("replay_") + shown;
    }
    bool HasFeature(const std::string &name) {
        return std::any_of(TheGame().features.begin(), TheGame().features.end(), [&name](const Feature &f) { return name == f.name; });
    }
} // namespace

void Port::MatchSwitch(std::initializer_list<const char *> shown, const char *what) {
    MatchReplay &r = matches;
    bool any = false, on = false;
    for (const char *name : shown) {
        if (HasFeature(ViewerName(name))) {
            on = on || FeatureSetting(ViewerName(name).c_str()) == 0; // (any off: all on; else all off)
            any = true;
        }
    }
    if (!any) {
        r.note = std::string("NO ") + what + " IN THIS GAME";
    } else {
        for (const char *name : shown) {
            if (HasFeature(ViewerName(name))) {
                SetFeatureValue(ViewerName(name).c_str(), on ? 1 : 0);
            }
        }
        r.note = std::string(what) + (on ? " ON" : " OFF");
    }
    r.noteUntil = tick + 120;
    if (paused && r.at >= 2) {
        // (stopped: the frame drawn again with them, from two before: hit boxes are drawn a frame after they are found)
        MatchBack(2);
        r.pendingRun += 2;
    }
}

void Port::MatchControls() {
    MatchReplay &r = matches;
    const uint16_t held[2] = {pad[0], pad[1]};
    const uint16_t pressed[2] = {static_cast<uint16_t>(held[0] & ~r.lastPads[0]), static_cast<uint16_t>(held[1] & ~r.lastPads[1])};
    r.lastPads[0] = held[0];
    r.lastPads[1] = held[1];
    if (!r.playing || menu.IsOpen()) {
        return;
    }
    // Taking a side over: Start for that pad's own side, Coin for the other; either again, from the pad playing,
    // gives it back (watching again from where it was taken)
    for (int p = 0; p < 2; p++) {
        const uint16_t button = (pressed[p] & kStart) ? kStart : (pressed[p] & kCoin) ? kCoin : 0;
        if (!button) {
            continue;
        }
        if (r.takenBy[0] == p || r.takenBy[1] == p) {
            MatchWatch();
            return;
        }
        const int side = button == kStart ? p : 1 - p;
        if (!r.Taken(side)) {
            MatchTake(side, p, button);
        }
    }
    if (r.anyTaken()) {
        r.fastHeld = r.rewindHeld = false;
        return; // (the controls are the game's now)
    }
    const uint16_t any = pressed[0] | pressed[1], all = held[0] | held[1];
    if (any || (all & (kLeft | kRight))) {
        r.barUntil = tick + MatchReplay::kBarTicks;
    }
    if (any & kDown) {
        if (r.over) {
            MatchSeek(0); // (at its end: from the beginning again)
            paused = false;
        } else {
            paused = !paused;
        }
        steps = 0;
    }
    if (any & kUp) {
        r.slow = r.slow == 1 ? 2 : r.slow == 2 ? 4 : 1;
        r.note = r.slow == 1 ? "FULL SPEED" : r.slow == 2 ? "SLOW MOTION 1/2" : "SLOW MOTION 1/4";
        r.noteUntil = tick + 120;
    }
    // Left and right: stopped, a frame back and on (held, frame after frame); playing, rewind and fast forward held
    for (int way = 0; way < 2; way++) {
        const uint16_t button = way == 0 ? kLeft : kRight;
        r.heldTicks[way] = (all & button) ? r.heldTicks[way] + 1 : 0;
    }
    if (paused) {
        r.fastHeld = r.rewindHeld = false;
        for (int way = 0; way < 2; way++) {
            const int ticks = r.heldTicks[way];
            if (ticks == 1 || (ticks > MatchReplay::kHoldTicks && ticks % 2 == 0)) {
                if (way == 0) {
                    r.pendingBack++;
                } else {
                    r.pendingRun++;
                }
            }
        }
    } else {
        r.rewindHeld = (all & kLeft) && !(all & kRight);
        r.fastHeld = (all & kRight) && !(all & kLeft) && !r.over;
    }
    // The punches: the round before (or the start of this one) and the next; the loop's marks
    if (any & kPunch1) {
        // (the latest round beginning before now, by more than a second: pressed early in a round, the round before)
        uint32_t to = 0;
        for (const uint32_t round : r.play.rounds) {
            if (round + 60 < r.at) {
                to = round;
            }
        }
        MatchSeek(to);
        r.note = to == 0 ? "FROM THE BEGINNING" : "ROUND START";
        r.noteUntil = tick + 90;
    }
    if (any & kPunch2) {
        const auto next = r.play.rounds.upper_bound(r.at + 1);
        if (next != r.play.rounds.end()) {
            MatchSeek(*next);
        } else if (r.at < r.play.frames) {
            // (no later round known yet, as for an online match's: on until one begins, or to the end)
            r.skip = r.play.frames - r.at;
            r.toRound = true;
            r.toRoundFrom = r.at;
        }
        r.note = "NEXT ROUND";
        r.noteUntil = tick + 90;
    }
    if (any & kPunch3) {
        if (r.loopFrom < 0) {
            r.loopFrom = r.at;
            r.note = "LOOP FROM HERE: HP AGAIN ENDS IT";
        } else if (r.loopTo < 0 && r.at > static_cast<uint32_t>(r.loopFrom) + 10) {
            r.loopTo = r.at;
            r.note = "LOOPING " + MatchReplay::Length(static_cast<uint32_t>(r.loopFrom)) + " TO " + MatchReplay::Length(r.at);
            MatchSeek(r.loopFrom);
        } else {
            r.loopFrom = r.loopTo = -1;
            r.note = "LOOP OFF";
        }
        r.noteUntil = tick + 150;
    }
    // The kicks: the readouts on and off
    if (any & kKick1) {
        MatchSwitch({"hit_boxes", "throw_range"}, "HIT BOXES");
    }
    if (any & kKick2) {
        MatchSwitch({"input_display"}, "INPUT DISPLAY");
    }
    if (any & kKick3) {
        MatchSwitch({"frame_meter", "frame_data", "damage_readout", "stun_readout", "custom_combo_readout", "attack_readout"}, "FRAME DATA");
    }
}

// A tick of a replay being played (while no side is taken): -1 the port's own tick goes on (Tick), else whether the
// game ran
int Port::MatchTick() {
    MatchReplay &r = matches;
    r.playTicks++;
    MatchControls();
    if (!r.playing || r.anyTaken()) {
        return -1;
    }
    if (r.pendingSeek >= 0) {
        const int64_t to = r.pendingSeek;
        MatchSeek(to);
    }
    if (r.skip > 0) {
        // (on the way to a place: unheard, as many frames as a tick has time for)
        const auto began = std::chrono::steady_clock::now();
        while (r.skip > 0 && r.playing && !r.anyTaken() && (MsSince(began) < MatchReplay::kSeekMs || r.skip == 1)) {
            r.skip--;
            RunFrame();
            machine->audio.clear();
        }
        if (r.skip == 0) {
            r.toRound = false;
        }
        return 1;
    }
    if (r.pendingBack > 0) {
        r.pendingBack--;
        return MatchBack(1) ? 1 : 0;
    }
    if (r.rewindHeld) {
        if (!MatchBack(MatchReplay::kRewindFrames)) {
            r.note = "THE BEGINNING";
            r.noteUntil = tick + 60;
        }
        return 1;
    }
    if (paused) {
        if (r.pendingRun > 0 || steps > 0) {
            if (r.pendingRun > 0) {
                r.pendingRun--;
            } else {
                steps--;
            }
            if (r.at < r.play.frames) {
                RunFrame();
                return 1;
            }
        }
        return 0;
    }
    if (r.fastHeld) {
        for (int n = 0; n < MatchReplay::kFastForward && !r.over && r.playing; n++) {
            RunFrame();
            machine->audio.clear();
        }
        return 1;
    }
    if (r.slow > 1 && r.playTicks % static_cast<uint64_t>(r.slow) != 0) {
        return 0;
    }
    RunFrame();
    return 1;
}

// ---------------------------------------------------------------------------------------------------------------
// The bar at the bottom: where it is in the match, and the controls

namespace {
    using recomp::text::Canvas;
    using recomp::text::Color;

    // The transport's little pictures, 7 dots tall, `w` wide, drawn from (x, y)
    enum class Icon { Start, Back, Rewind, Play, Pause, Forward, Step, Next, Slow, Loop, Take };
    float DrawIcon(const Canvas &c, float x, float y, Icon icon, Color ink) {
        auto tri = [&](float x0, bool right, int h) { // (a triangle h dots tall, pointing right or left)
            for (int row = 0; row < h; row++) {
                const int half = h / 2, from = row <= half ? row : h - 1 - row;
                const float len = static_cast<float>(from + 1);
                c.Fill(right ? x0 : x0 + (half + 1) - len, y + row, len, 1, ink);
            }
            return static_cast<float>(h / 2 + 1);
        };
        switch (icon) {
        case Icon::Start: c.Fill(x, y, 1, 7, ink); tri(x + 1, false, 7); tri(x + 4, false, 7); return 9;
        case Icon::Back: c.Fill(x + 5, y, 1, 7, ink); tri(x, false, 7); return 6;
        case Icon::Rewind: tri(x, false, 7); tri(x + 4, false, 7); return 8;
        case Icon::Play: tri(x, true, 7); return 4;
        case Icon::Pause: c.Fill(x, y, 2, 7, ink); c.Fill(x + 3, y, 2, 7, ink); return 5;
        case Icon::Forward: tri(x, true, 7); tri(x + 4, true, 7); return 8;
        case Icon::Step: tri(x, true, 7); c.Fill(x + 4, y, 1, 7, ink); return 5;
        case Icon::Next: tri(x, true, 7); tri(x + 4, true, 7); c.Fill(x + 8, y, 1, 7, ink); return 9;
        case Icon::Slow: // (a snail's pace: a play triangle, then a half)
            tri(x, true, 7);
            c.Fill(x + 6, y + 1, 1, 2, ink); c.Fill(x + 7, y + 3, 1, 1, ink); c.Fill(x + 8, y + 4, 1, 2, ink);
            c.Fill(x + 6, y + 6, 3, 1, ink);
            return 9;
        case Icon::Loop:
            c.Fill(x, y + 1, 7, 1, ink); c.Fill(x, y + 5, 7, 1, ink); c.Fill(x, y + 1, 1, 5, ink); c.Fill(x + 6, y + 1, 1, 5, ink);
            c.Fill(x + 4, y, 1, 3, ink);
            return 7;
        case Icon::Take: // (a little player: head and body)
            c.Fill(x + 2, y, 3, 3, ink); c.Fill(x + 1, y + 4, 5, 3, ink);
            return 7;
        }
        return 0;
    }
    // "KEY: what it does" in the small letters, the key in a colour of its own; returns its width (draw false: only that)
    float KeyHint(const Canvas &c, float x, float y, const std::string &key, const std::string &what, Color keyInk, Color ink, bool draw = true) {
        const std::string rest = ": " + what;
        const float kw = recomp::text::SmallTextWidth(key.c_str(), 1);
        if (draw) {
            c.SmallText(x, y, 1, keyInk, key.c_str());
            c.SmallText(x + kw, y, 1, ink, rest.c_str());
        }
        return kw + recomp::text::SmallTextWidth(rest.c_str(), 1);
    }
    // A row of them, centred on the width W, `gap` apart
    void KeyHints(const Canvas &c, float W, float y, const std::vector<std::array<std::string, 2>> &hints, const std::vector<bool> &lit,
                  Color keyInk, Color ink, Color litInk, float gap = 14) {
        float total = 0;
        for (const auto &h : hints) {
            total += KeyHint(c, 0, 0, h[0], h[1], keyInk, ink, false) + gap;
        }
        float x = std::max(2.0f, (W - total + gap) / 2);
        for (size_t i = 0; i < hints.size(); i++) {
            const bool on = i < lit.size() && lit[i];
            x += KeyHint(c, x, y, hints[i][0], hints[i][1], keyInk, on ? litInk : ink) + gap;
        }
    }
    float IconWidth(Icon icon) {
        switch (icon) {
        case Icon::Start: case Icon::Next: case Icon::Slow: return 9;
        case Icon::Rewind: case Icon::Forward: return 8;
        case Icon::Loop: case Icon::Take: return 7;
        case Icon::Back: return 6;
        default: return 5;
        }
    }
} // namespace

void Port::MatchBar(uint32_t *px, int W, int H) const {
    const MatchReplay &r = matches;
    if (!r.playing) {
        return;
    }
    const Canvas c{px, W, H};
    const Color white{255, 255, 255, 255}, dim{150, 156, 170, 255}, lit{255, 214, 64, 255}, red{235, 64, 64, 255}, panel{12, 14, 22, 200};
    const int barChoice = FeatureValue("replay_bar"); // (0 shows itself as it is used, 1 always, 2 never)
    const bool noted = tick < r.noteUntil && !r.note.empty();
    // (the frame data and its meter are along the bottom: the bar then goes up, under the life bars, out of their way)
    const bool high = FeatureValue("frame_meter") || FeatureValue("frame_data");
    const float noteY = high ? 86 : 28;
    const Color keyInk{110, 200, 255, 255}; // (the buttons' names, apart from what they do)
    if (r.anyTaken()) {
        // Playing on from the replay: who, and how to stop
        std::string line = r.Taken(0) && r.Taken(1) ? "PLAYING BOTH SIDES" : r.Taken(0) ? "PLAYING AS P1" : "PLAYING AS P2";
        line += "   FROM " + MatchReplay::Length(r.takenAt);
        if (r.retries) {
            line += "   RESETS " + std::to_string(r.retries);
        }
        // (the button that stops it: Start for the pad's own side, Coin for the other)
        const int side = r.Taken(0) ? 0 : 1;
        const std::string stop = r.takenBy[side] == side ? "START" : "COIN";
        const std::vector<std::array<std::string, 2>> keys = {{stop, "STOP PLAYING"}, {"BACKSPACE / L1", "RESET"}, {"ESC", "MENU"}};
        const float w1 = recomp::text::TextWidth(line.c_str(), 1);
        const float y = high ? 45.0f : static_cast<float>(H - 24);
        c.Fill(0, y - 3, static_cast<float>(W), 24, panel);
        c.Fill((W - w1) / 2 - 10, y, 7, 7, red);
        c.Text((W - w1) / 2, y, 1, 0, white, line.c_str());
        KeyHints(c, static_cast<float>(W), y + 12, keys, {}, keyInk, dim, lit, 18);
        if (noted) {
            const float wn = recomp::text::TextWidth(r.note.c_str(), 1);
            c.Fill((W - wn) / 2 - 3, noteY, wn + 6, 12, panel);
            c.Text((W - wn) / 2, noteY + 2, 1, 0, lit, r.note.c_str());
        }
        return;
    }
    const bool shown = barChoice == 1 || (barChoice == 0 && (paused || tick < r.barUntil || r.skip > 0 || r.over));
    if (noted) {
        const float wn = recomp::text::TextWidth(r.note.c_str(), 1);
        c.Fill((W - wn) / 2 - 3, noteY, wn + 6, 12, panel);
        c.Text((W - wn) / 2, noteY + 2, 1, 0, lit, r.note.c_str());
    }
    if (!shown) {
        // (out of the way: a thin line of where it is, at the very bottom)
        if (barChoice != 2 && r.play.frames) {
            const float y = high ? 40.0f : static_cast<float>(H - 2);
            c.Fill(0, y, static_cast<float>(W), 2, Color{0, 0, 0, 120});
            c.Fill(0, y, static_cast<float>(W) * r.at / r.play.frames, 2, Color{235, 64, 64, 200});
        }
        return;
    }
    const float top = high ? 42.0f : static_cast<float>(H - 38);
    c.Fill(0, top, static_cast<float>(W), 38, panel);
    // The timeline: the rounds' beginnings marked, the loop shaded, where it is now
    const float left = 8, width = static_cast<float>(W) - 16, lineY = top + 5;
    const auto xOf = [&](uint32_t at) { return left + width * (r.play.frames ? static_cast<float>(at) / r.play.frames : 0); };
    c.Fill(left, lineY, width, 3, Color{70, 74, 88, 255});
    if (r.loopFrom >= 0) {
        const float from = xOf(static_cast<uint32_t>(r.loopFrom));
        const float to = r.loopTo >= 0 ? xOf(static_cast<uint32_t>(r.loopTo)) : xOf(r.at);
        c.Fill(from, lineY - 2, std::max(1.0f, to - from), 7, Color{80, 150, 255, 140});
    }
    c.Fill(left, lineY, xOf(r.at) - left, 3, red);
    int number = 0;
    for (const uint32_t round : r.play.rounds) {
        const float x = xOf(round);
        c.Fill(x, lineY - 2, 1, 7, white);
        const std::string label = "R" + std::to_string(++number);
        c.SmallText(x + 2, lineY - 7, 1, dim, label.c_str());
    }
    c.Fill(xOf(r.at) - 1, lineY - 3, 3, 9, white);
    // The line under it: where it is, how it plays, the transport's pictures (lit: what is going on)
    const float rowY = top + 12;
    std::string where = MatchReplay::Length(r.at) + " / " + MatchReplay::Length(r.play.frames);
    c.Text(left, rowY, 1, 0, white, where.c_str());
    char frameText[32];
    snprintf(frameText, sizeof(frameText), "FRAME %u", r.at);
    c.SmallText(left, rowY + 10, 1, dim, frameText);
    std::string state = r.skip > 0 ? "SEEKING" : r.over ? "END" : paused ? "STOPPED" : r.rewindHeld ? "REWIND" : r.fastHeld ? "FAST x4" : "PLAYING";
    if (r.slow > 1 && !paused && !r.over) {
        state += r.slow == 2 ? " 1/2" : " 1/4";
    }
    if (r.outOfStep) {
        state += "  OUT OF STEP";
    }
    const float stateW = recomp::text::TextWidth(state.c_str(), 1);
    c.Text(static_cast<float>(W) - left - stateW, rowY, 1, 0, r.over ? lit : white, state.c_str());
    if (!r.play.label.empty()) {
        const std::string label = Upper(r.play.label);
        const float w = recomp::text::SmallTextWidth(label.c_str(), 1);
        c.SmallText(static_cast<float>(W) - left - w, rowY + 10, 1, dim, label.c_str());
    }
    // (the transport, in the middle: each picture, or a word where no picture says it, and the control under it; lit,
    // what is going on)
    struct Button {
        Icon icon;
        const char *word; // (nullptr: the picture)
        std::string key;
        bool lit;
    };
    const bool stopped = paused || r.over;
    const Button buttons[] = {
        {Icon::Start, nullptr, fight::ButtonName(0), false},
        {stopped ? Icon::Back : Icon::Rewind, nullptr, "<", r.rewindHeld},
        {stopped ? Icon::Play : Icon::Pause, nullptr, "v", stopped},
        {stopped ? Icon::Step : Icon::Forward, nullptr, ">", r.fastHeld},
        {Icon::Next, nullptr, fight::ButtonName(1), r.toRound},
        {Icon::Slow, r.slow == 2 ? "1/2" : r.slow == 4 ? "1/4" : "SLOW", "^", r.slow > 1},
        {Icon::Loop, "LOOP", fight::ButtonName(2), r.loopFrom >= 0},
    };
    const auto cellOf = [](const Button &b) {
        return b.word ? std::max(24.0f, recomp::text::SmallTextWidth(b.word, 1) + 10) : 24.0f;
    };
    float cells = 0;
    for (const Button &b : buttons) {
        cells += cellOf(b);
    }
    float x = (W - cells) / 2;
    for (const Button &b : buttons) {
        const float cell = cellOf(b);
        const Color ink = b.lit ? lit : white;
        if (b.word) {
            const float ww = recomp::text::SmallTextWidth(b.word, 1);
            c.SmallText(x + (cell - ww) / 2, rowY + 1, 1, ink, b.word);
        } else {
            DrawIcon(c, x + (cell - IconWidth(b.icon)) / 2, rowY, b.icon, ink);
        }
        const float kw = recomp::text::SmallTextWidth(b.key.c_str(), 1);
        c.SmallText(x + (cell - kw) / 2, rowY + 10, 1, b.lit ? lit : keyInk, b.key.c_str());
        x += cell;
    }
    // The readouts' switches and taking over, small, along the bottom
    const auto on = [](const char *name) { return FeatureSetting((std::string("replay_") + name).c_str()) != 0; };
    KeyHints(c, static_cast<float>(W), top + 31,
             {{fight::ButtonName(3), "HIT BOXES"}, {fight::ButtonName(4), "INPUTS"}, {fight::ButtonName(5), "FRAME DATA"},
              {"START", "PLAY AS P1"}, {"COIN", "PLAY AS P2"}},
             {on("hit_boxes"), on("input_display"), on("frame_meter") || on("frame_data")}, keyInk, dim, lit, 12);
}

// ---------------------------------------------------------------------------------------------------------------
// The menu's Replays tab

namespace {
    // A row's code: a kept match's place in the list and what to do with it (kNothing: the row that says none are kept)
    enum MenuDo { kPlay, kRestart, kStop, kBack, kDoes };
    constexpr int kNothing = -1;
    int Code(size_t match, MenuDo what) {
        return static_cast<int>(match) * kDoes + what;
    }
} // namespace

void Port::MatchMenuRows() {
    MatchReplay &r = matches;
    matchList = MatchReplay::List(r.folder);
    menu.replays.clear();
    menu.replayPages.clear();
    std::set<std::string> names;
    for (size_t n = 0; n < matchList.size(); n++) {
        const MatchReplay::Entry &entry = matchList[n];
        const bool now = r.playing && entry.path == r.path;
        // (each its own page: its name the title, kept apart from another of the same)
        std::string name = (now ? "> " : "") + entry.title;
        for (int more = 2; names.count(name); more++) {
            name = (now ? "> " : "") + entry.title + " (" + std::to_string(more) + ")";
        }
        names.insert(name);
        menu.replayPages.push_back({name, now ? "Playing now. " + entry.detail : entry.detail});
        const auto add = [&](const std::string &title, const std::string &detail, MenuDo what) {
            menu.replays.push_back({title, detail, name, Code(n, what)});
        };
        if (!entry.playable) {
            add("Can't be played", entry.detail, kBack);
            continue;
        }
        add("Play", now ? "Go on watching from where it is." : "Watch this match from its first frame.", kPlay);
        add("Restart", "Watch it again from its first frame.", kRestart);
        if (now) {
            add("Stop", "Stop watching: back to your own game, as it was before the replay.", kStop);
        }
        add("Back", "Back to the saved matches.", kBack);
    }
    if (matchList.empty()) {
        menu.replays.push_back({r.folder.empty() ? "No folder to keep matches in" : "No matches kept yet",
                                FeatureSetting("match_replays") ? "Play a match (not in training): when it's over it is kept here." :
                                                                  "Turn on Keep my matches, then play a match: when it's over it is kept here.",
                                "", kNothing});
    }
}

int Port::MatchMenuAct(int code, std::string &error) {
    MatchReplay &r = matches;
    if (code < 0 || static_cast<size_t>(code / kDoes) >= matchList.size()) {
        return 0;
    }
    const MatchReplay::Entry &entry = matchList[static_cast<size_t>(code / kDoes)];
    const bool now = r.playing && entry.path == r.path;
    switch (static_cast<MenuDo>(code % kDoes)) {
    case kBack: return 2;
    case kStop:
        MatchStop(true);
        return 1;
    case kPlay:
        if (now) {
            if (r.anyTaken()) {
                MatchWatch();
            }
            paused = r.over;
            return 1;
        }
        break;
    case kRestart:
        if (now) {
            if (r.anyTaken()) {
                MatchWatch();
            }
            MatchSeek(0);
            paused = false;
            return 1;
        }
        break;
    default: return 0;
    }
    if (!entry.playable) {
        error = entry.detail;
        return 0;
    }
    return MatchPlay(entry.path, error) ? 1 : 0;
}

} // namespace port
