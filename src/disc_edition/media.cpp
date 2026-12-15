#include "media.h"
#include "../handheld_profile.h"
#include "../publicity/game_data.h"

#include <libchdr/chd.h>
#include <sodium.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>
#include <span>
#include <stdexcept>
#include <vector>

namespace alpha::discs {
namespace {
using Bytes = std::vector<unsigned char>;
constexpr uint64_t sector_bytes = 2048;
constexpr std::string_view ps2_bank_sha = "a13519d4b957460ecd0bb004ee7ff040c1c3901609fa82dc27d390245eda9a00";
constexpr std::string_view psp_iso_sha = "e962cca46c958535aab9cd5126070cab92bee1b79c83ed9eab98bc86bbcd919f";
constexpr std::string_view naomi_sha = "270668c7d28ab3cc0bbf04aa4b13a58313b8bda9f1bff960f65dd806877bd9a2";

void require(bool condition, std::string_view message) {
    if (!condition) throw std::runtime_error(std::string(message));
}

bool file_exists(const fs::path& path) {
    std::error_code error;
    return fs::is_regular_file(path, error);
}

void report(const Progress& progress, unsigned value, std::string_view message) {
    if (progress) progress(value, message);
}

std::string digest(crypto_hash_sha256_state& state) {
    std::array<unsigned char, crypto_hash_sha256_BYTES> hash{};
    std::array<char, 2 * crypto_hash_sha256_BYTES + 1> hex{};
    crypto_hash_sha256_final(&state, hash.data());
    sodium_bin2hex(hex.data(), hex.size(), hash.data(), hash.size());
    return hex.data();
}

bool same_size(const fs::path& file, uint64_t bytes) {
    std::error_code error;
    return fs::file_size(file, error) == bytes && !error;
}

int64_t time_key(fs::file_time_type time) {
    return std::chrono::duration_cast<std::chrono::microseconds>(time.time_since_epoch()).count();
}

struct FileCloser { void operator()(FILE* file) const { std::fclose(file); } };

class Image {
    std::ifstream plain_;
    std::unique_ptr<FILE, FileCloser> stream_;
    std::unique_ptr<chd_file, decltype(&chd_close)> chd_{nullptr, chd_close};
    uint64_t size_ = 0;
    Bytes hunk_;
    uint32_t hunk_index_ = UINT32_MAX;
public:
    explicit Image(const fs::path& path) {
        plain_.open(path, std::ios::binary | std::ios::ate);
        require(bool(plain_), "Could not open the selected game file.");
        size_ = static_cast<uint64_t>(plain_.tellg());
        if (size_ < 8) return;
        std::array<char, 8> magic{};
        plain_.seekg(0);
        plain_.read(magic.data(), magic.size());
        if (std::string_view(magic.data(), magic.size()) != "MComprHD") return;
        plain_.close();
#ifdef _WIN32
        stream_.reset(_wfopen(path.c_str(), L"rb"));
#else
        stream_.reset(std::fopen(path.c_str(), "rb"));
#endif
        require(bool(stream_), "Could not open the CHD.");
        chd_file* file = nullptr;
        const auto result = chd_open_file(stream_.get(), CHD_OPEN_READ, nullptr, &file);
        require(result == CHDERR_NONE, "The CHD is damaged or requires an unavailable parent image.");
        chd_.reset(file);
        const auto& header = *chd_get_header(file);
        require(header.hunkbytes > 0 && header.hunkbytes <= 16 * 1024 * 1024,
                "Unsupported CHD hunk size.");
        size_ = header.logicalbytes;
        hunk_.resize(header.hunkbytes);
    }
    uint64_t size() const { return size_; }
    unsigned unit() const { return chd_ ? chd_get_header(chd_.get())->unitbytes : sector_bytes; }
    bool compressed() const { return bool(chd_); }

    void read(uint64_t offset, std::span<unsigned char> destination) {
        require(offset <= size_ && destination.size() <= size_ - offset, "Read exceeds the image size.");
        if (!chd_) {
            plain_.clear();
            plain_.seekg(static_cast<std::streamoff>(offset));
            plain_.read(reinterpret_cast<char*>(destination.data()), destination.size());
            require(bool(plain_), "Disc file read failed.");
            return;
        }
        while (!destination.empty()) {
            const auto index = static_cast<uint32_t>(offset / hunk_.size());
            if (index != hunk_index_) {
                require(chd_read(chd_.get(), index, hunk_.data()) == CHDERR_NONE, "CHD sector read failed.");
                hunk_index_ = index;
            }
            const auto local = static_cast<size_t>(offset % hunk_.size());
            const auto count = std::min(destination.size(), hunk_.size() - local);
            std::memcpy(destination.data(), hunk_.data() + local, count);
            destination = destination.subspan(count);
            offset += count;
        }
    }

    std::string track(unsigned index, bool gdrom = false) const {
        if (!chd_) return {};
        std::array<char, 512> text{};
        const auto read_metadata = [&](uint32_t tag) {
            text.fill(0);
            return chd_get_metadata(chd_.get(), tag, index, text.data(), text.size() - 1,
                                    nullptr, nullptr, nullptr) == CHDERR_NONE;
        };
        if (gdrom && (read_metadata(GDROM_TRACK_METADATA_TAG) || read_metadata(GDROM_OLD_METADATA_TAG)))
            return text.data();
        if (read_metadata(CDROM_TRACK_METADATA2_TAG) || read_metadata(CDROM_TRACK_METADATA_TAG))
            return text.data();
        return {};
    }
};

struct FileEntry {
    std::string path;
    uint64_t lba, length;
};

unsigned u32(const unsigned char* p) {
    return unsigned(p[0]) | unsigned(p[1]) << 8 | unsigned(p[2]) << 16 | unsigned(p[3]) << 24;
}

class Volume {
    Image& image_;
    unsigned payload_ = 0;
    uint64_t length_;
    std::vector<FileEntry> files_;
    unsigned directory_count_ = 0;

    void directory(uint64_t lba, uint64_t length, const std::string& prefix, unsigned depth) {
        require(depth <= 12 && ++directory_count_ <= 512 && length <= 2 * 1024 * 1024,
                "ISO directory limits exceeded.");
        require(lba <= length_ / sector_bytes && length <= length_ - lba * sector_bytes,
                "ISO directory is outside the volume.");
        Bytes records(static_cast<size_t>(length));
        read(lba * sector_bytes, records);
        size_t offset = 0;
        while (offset < records.size()) {
            const unsigned size = records[offset];
            if (!size) {
                offset = (offset / sector_bytes + 1) * sector_bytes;
                continue;
            }
            require(size >= 34 && size <= records.size() - offset, "Damaged ISO directory record.");
            const auto* record = records.data() + offset;
            offset += size;
            const unsigned name_size = record[32];
            require(name_size > 0 && name_size <= size - 33, "Invalid ISO name.");
            if (name_size == 1 && record[33] <= 1) continue;
            std::string name(reinterpret_cast<const char*>(record + 33), name_size);
            if (const auto separator = name.find(';'); separator != name.npos) name.resize(separator);
            require(!name.empty() && name != "." && name != ".." &&
                    name.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_.-") == name.npos &&
                    !(record[25] & 0x80), "Unsupported ISO filename or multi-extent file.");
            const auto start = uint64_t(u32(record + 2));
            const auto bytes = uint64_t(u32(record + 10));
            require(start <= length_ / sector_bytes && bytes <= length_ - start * sector_bytes,
                    "ISO file is outside the volume.");
            const auto path = prefix + name;
            if (record[25] & 2) directory(start, bytes, path + "/", depth + 1);
            else {
                require(files_.size() < 8192, "ISO file limit exceeded.");
                files_.push_back({path, start, bytes});
            }
        }
    }
public:
    explicit Volume(Image& image) : image_(image), length_(image.size() / image.unit() * sector_bytes) {
        const auto track = image_.track(0);
        require(image_.unit() == 2048 ||
                (image_.unit() == 2448 && track.find("TYPE:MODE1") != track.npos && image_.track(1).empty()),
                "Select a 2048-byte ISO or a single-track Mode 1 CHD of the disc.");
        if (image_.unit() == 2448) {
            std::array<unsigned char, 12> sync{};
            image_.read(0, sync);
            if (!sync.front() && !sync.back() && std::all_of(sync.begin() + 1, sync.end() - 1,
                                                               [](auto v) { return v == 0xff; })) payload_ = 16;
        }
        std::array<unsigned char, sector_bytes> descriptor{};
        read(16 * sector_bytes, descriptor);
        require(!std::memcmp(descriptor.data(), "\1CD001\1", 7), "ISO9660 data could not be read.");
        const uint64_t volume = uint64_t(u32(descriptor.data() + 80)) * sector_bytes;
        require(volume > 16 * sector_bytes && volume <= length_, "Invalid ISO volume size.");
        length_ = volume;
        directory(u32(descriptor.data() + 158), u32(descriptor.data() + 166), "", 0);
    }
    void read(uint64_t from, std::span<unsigned char> bytes) {
        require(from <= length_ && bytes.size() <= length_ - from, "Read exceeds the ISO volume.");
        if (image_.unit() == sector_bytes) {
            image_.read(from, bytes);
            return;
        }
        while (!bytes.empty()) {
            const auto inside = from % sector_bytes;
            const auto count = std::min<uint64_t>(sector_bytes - inside, bytes.size());
            image_.read(from / sector_bytes * image_.unit() + payload_ + inside, bytes.first(count));
            bytes = bytes.subspan(count);
            from += count;
        }
    }
    const FileEntry& entry(std::string_view wanted) const {
        const auto found = std::find_if(files_.begin(), files_.end(),
                                       [&](const auto& file) { return file.path == wanted; });
        require(found != files_.end(), "Missing disc file " + std::string(wanted) + ".");
        return *found;
    }
    const std::vector<FileEntry>& files() const { return files_; }
};

template<typename Reader>
std::string transfer(Reader& reader, uint64_t first, uint64_t size, const fs::path& destination,
                     const Progress& progress, unsigned begin, unsigned end, std::string_view description) {
    std::ofstream output;
    if (!destination.empty()) {
        fs::create_directories(destination.parent_path());
        output.open(destination, std::ios::binary);
        require(bool(output), "Could not create the extracted file. Use a writable installation folder.");
    }
    crypto_hash_sha256_state state;
    crypto_hash_sha256_init(&state);
    Bytes buffer(1024 * 1024);
    unsigned shown = 100;
    for (uint64_t done = 0; done < size;) {
        const auto count = std::min<uint64_t>(buffer.size(), size - done);
        reader.read(first + done, std::span(buffer).first(count));
        crypto_hash_sha256_update(&state, buffer.data(), count);
        if (!destination.empty()) {
            output.write(reinterpret_cast<const char*>(buffer.data()), count);
            require(bool(output), "Extraction could not write the complete file. Check free space.");
        }
        done += count;
        const unsigned value = begin + unsigned((end - begin) * done / size);
        if (value != shown) {
            report(progress, value, description);
            shown = value;
        }
    }
    if (output.is_open()) {
        output.close();
        require(bool(output), "Extraction could not finalize the file.");
    }
    return digest(state);
}

class StagedFolder {
    fs::path target_, temporary_;
public:
    explicit StagedFolder(fs::path target) : target_(std::move(target)) {
        fs::create_directories(target_.parent_path());
        temporary_ = target_.parent_path() / (target_.filename().string() + ".import-" +
                     std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        require(fs::create_directory(temporary_), "Could not start extraction.");
    }
    ~StagedFolder() { std::error_code error; fs::remove_all(temporary_, error); }
    const fs::path& path() const { return temporary_; }
    void commit() {
        require(!fs::exists(target_), "The build-input folder already exists. Choose a fresh installation folder.");
        fs::rename(temporary_, target_);
    }
};

// These are the verified MWo3 entries consumed by the PS2 recovery tools.
// This is an index of identities. The caller's X_DATA.BIN supplies every byte.
struct Module { unsigned index, bytes; std::string_view sha; };
constexpr std::array ps2_modules{
    Module{203,81536,"3e050e285e0be320cd0c28a9ba997a7e9f643ab155744641ab21ae6297c6e016"},
    Module{206,3267072,"6049bda3a1196e0cc09d4a35ed1cd74259685c96bc7d38f75c1d4b29bd2be84d"},
    Module{253,6932224,"73eb766c1107d2d830829cda2c2464cd767d3df25ccd5c9d219872a986c9cb7c"},
    Module{348,5820032,"7eeac4c77041f3498b0ab7aecef841978d3687cf1880456e5a95a3ce93121e54"},
    Module{350,8061312,"da459df4a2fe73b4ad12253938ba10b0b1c4e8710a167566cb78423833491c8d"},
    Module{526,5843840,"38946309c1a01b3ea0c63465c12e21fdec6a178dcd67e3a12e789f26b59c20c5"},
    Module{536,4570880,"4948432b449ebc01244a59a5ff3f443577426577a5f4baacd4cc86ba8f90b984"},
    Module{543,5786880,"e89c078ac6da0f7483ef4928573996a51fc0f08be140bd802b4542590dc798aa"},
    Module{544,9925120,"4ae0a7353287d5bdc3cbf915b6ef50765a66dcdeb18dce4ef0582dbc58ef9f43"},
};

// The same word stream as audit_anthology.py::mwo3_decode. Outputs are
// bounded to the pinned module size before appending literals or references.
Bytes decode_module(std::span<const unsigned char> input, size_t size) {
    Bytes result;
    result.reserve(size);
    size_t next = 0;
    auto word = [&]() {
        require(next + 2 <= input.size(), "Truncated PS2 module.");
        const unsigned value = input[next] | (unsigned(input[next + 1]) << 8);
        next += 2;
        return value;
    };
    for (;;) {
        const auto control = word();
        for (unsigned mask = 0x8000; mask; mask >>= 1) {
            const auto token = word();
            if (!(control & mask)) {
                require(result.size() + 2 <= size, "PS2 module exceeds its expected size.");
                result.push_back(static_cast<unsigned char>(token));
                result.push_back(static_cast<unsigned char>(token >> 8));
                continue;
            }
            const bool short_ = (token >> 11) != 0;
            const unsigned distance = 2 * (short_ ? (token & 0x7ff) : token);
            const unsigned count = 2 * (short_ ? token >> 11 : word());
            if (!distance && !count) {
                require(result.size() == size, "PS2 module decoded to the wrong length.");
                return result;
            }
            require(distance <= result.size() && count <= size - result.size(), "Invalid PS2 module reference.");
            if (!distance) result.resize(result.size() + count, 0);
            else for (unsigned n = 0; n < count; ++n) result.push_back(result[result.size() - distance]);
        }
    }
}

void ps2_module_inputs(const fs::path& source, const Progress& progress) {
    Image bank(source / "X_DATA.BIN");
    std::array<unsigned char, 8> header{};
    bank.read(0, header);
    const auto count = u32(header.data() + 4);
    require(!std::memcmp(header.data(), "AFS\0", 4) && count > ps2_modules.back().index && count < 4096,
            "Invalid PS2 bank directory.");
    const auto target = source / "modules";
    if (fs::exists(target)) {
        for (const auto& module : ps2_modules) {
            const auto name = target / ("X_0" + std::to_string(module.index) + ".dec");
            Image cached(name);
            require(cached.size() == module.bytes && transfer(cached, 0, cached.size(), {}, {}, 0, 0, {}) == module.sha,
                    "An existing PS2 module differs from the supported release.");
        }
        return;
    }
    StagedFolder staged(target);
    for (const auto& module : ps2_modules) {
        bank.read(8 + 8 * module.index, header);
        const auto start = u32(header.data());
        const auto bytes = u32(header.data() + 4);
        require(bytes <= 16 * 1024 * 1024 && bytes >= 6, "Invalid PS2 module extent.");
        Bytes compressed(bytes);
        bank.read(start, compressed);
        require(std::memcmp(compressed.data() + 2, "MWo3", 4) == 0, "Unexpected PS2 module format.");
        const auto data = decode_module(compressed, module.bytes);
        crypto_hash_sha256_state state;
        crypto_hash_sha256_init(&state);
        crypto_hash_sha256_update(&state, data.data(), data.size());
        require(digest(state) == module.sha, "PS2 module checksum did not match.");
        std::ofstream output(staged.path() / ("X_0" + std::to_string(module.index) + ".dec"), std::ios::binary);
        output.write(reinterpret_cast<const char*>(data.data()), data.size());
        output.close();
        require(bool(output), "Could not save the decoded PS2 module.");
    }
    staged.commit();
    report(progress, 98, "Verified the decoded PS2 build inputs");
}

void ps2_assets(Image& image, const fs::path& target, const Progress& progress) {
    Volume iso(image);
    const auto& entry = iso.entry("SYSTEM.CNF");
    require(entry.length <= 4096, "Invalid PS2 boot configuration.");
    Bytes system(static_cast<size_t>(entry.length));
    iso.read(entry.lba * sector_bytes, system);
    require(std::string_view(reinterpret_cast<const char*>(system.data()), system.size()).find("SLUS_213.17") != std::string_view::npos,
            "Select the USA PlayStation 2 Anthology disc, SLUS-21317.");
    const auto& bank = iso.entry("X_DATA.BIN");
    require(bank.length == 200214528 && iso.entry("SLUS_213.17").length == 572352,
            "The PS2 source bank belongs to a different revision.");
    if (fs::exists(target)) {
        Image existing(target / "X_DATA.BIN");
        require(existing.size() == bank.length &&
                transfer(existing, 0, existing.size(), {}, progress, 10, 80, "Checking the existing PS2 bank") == ps2_bank_sha &&
                same_size(target / "SLUS_213.17", 572352) && same_size(target / "SYSTEM.CNF", entry.length),
                "The existing PS2 asset folder differs from this disc. Choose a fresh installation folder.");
        require(transfer(iso, bank.lba * sector_bytes, bank.length, {}, progress, 80, 95, "Checking the selected PS2 disc") == ps2_bank_sha,
                "The PS2 source bank checksum does not match the supported disc.");
        ps2_module_inputs(target, progress);
        return;
    }
    StagedFolder folder(target);
    require(transfer(iso, bank.lba * sector_bytes, bank.length, folder.path() / bank.path,
                     progress, 10, 90, "Extracting the PS2 X_DATA.BIN bank") == ps2_bank_sha,
            "The PS2 source bank checksum does not match the supported disc.");
    for (const auto name : {"SYSTEM.CNF", "SLUS_213.17"}) {
        const auto& file = iso.entry(name);
        transfer(iso, file.lba * sector_bytes, file.length, folder.path() / name, {}, 0, 0, {});
    }
    ps2_module_inputs(folder.path(), progress);
    folder.commit();
}

void psp_assets(Image& image, const fs::path& target, const Progress& progress) {
    require(!image.compressed() && image.size() == 246808576,
            "Select the uncompressed USA Alpha 3 MAX PSP ISO, ULUS-10062 v1.00.");
    require(transfer(image, 0, image.size(), {}, progress, 5, 45, "Checking the PSP disc") == psp_iso_sha,
            "The PSP ISO checksum does not match the supported release.");
    Volume iso(image);
    if (fs::exists(target)) {
        for (const auto& file : iso.files()) {
            require(same_size(target / file.path, file.length), "The existing PSP asset folder differs from the verified disc.");
            Image installed(target / file.path);
            require(transfer(installed, 0, file.length, {}, {}, 0, 0, {}) ==
                    transfer(iso, file.lba * sector_bytes, file.length, {}, {}, 0, 0, {}),
                    "The existing PSP asset bytes differ from the verified disc.");
        }
        return;
    }
    StagedFolder folder(target);
    size_t position = 0;
    for (const auto& file : iso.files()) {
        transfer(iso, file.lba * sector_bytes, file.length, folder.path() / file.path, {}, 0, 0, {});
        report(progress, 45 + unsigned(50 * ++position / iso.files().size()), "Extracting the PSP disc files");
    }
    folder.commit();
}

void validate_saturn(Image& image) {
    const auto track = image.track(0);
    require(image.unit() == 2448 && track.find("TYPE:MODE1_RAW") != track.npos && !image.track(1).empty(),
            "Select a multi-track Saturn CHD with the original audio tracks.");
    std::array<unsigned char, 256> boot{};
    image.read(16, boot);
    std::string_view header(reinterpret_cast<const char*>(boot.data()), boot.size());
    require(header.starts_with("SEGA SEGASATURN ") && header.substr(0x20, 10).starts_with("T-1246G") &&
            header.substr(0x2a, 6) == "V1.002", "Select Street Fighter Zero 3 Japan, T-1246G V1.002.");
}

void validate_dreamcast(Image& image) {
    require(image.compressed() && image.unit() == 2448, "Select the Matching Service Dreamcast GD-ROM CHD.");
    uint64_t position = 0;
    for (unsigned index = 0; index < 99; ++index) {
        const auto text = image.track(index, true);
        if (text.empty()) break;
        unsigned number = 0, frames = 0, pregap = 0;
        char type[32]{}, subtype[32]{};
        require(std::sscanf(text.c_str(), "TRACK:%u TYPE:%31s SUBTYPE:%31s FRAMES:%u",
                            &number, type, subtype, &frames) == 4 && frames && frames <= 750000 &&
                position + frames <= image.size() / image.unit(), "Invalid Dreamcast CHD track.");
        if (const auto field = text.find(" PREGAP:"); field != std::string::npos)
            require(std::sscanf(text.c_str()+field, " PREGAP:%u", &pregap) == 1, "Invalid Dreamcast CHD pregap.");
        const std::string_view layout(type);
        if (layout == "MODE1" || layout == "MODE1_RAW" || layout == "MODE1/2352") {
            for (unsigned offset : {0u, pregap}) {
                if (offset >= frames) continue;
                std::array<unsigned char, 128> sector{};
                image.read((position + offset) * image.unit() + (layout == "MODE1" ? 0 : 16), sector);
                const std::string_view header(reinterpret_cast<const char*>(sector.data()), sector.size());
                if (header.starts_with("SEGA SEGAKATANA ") && header.substr(0x40, 10).starts_with("T1230M") &&
                    header.substr(0x4a, 6) == "V1.002") return;
            }
        }
        position += (frames + 3u) / 4u * 4u;
    }
    throw std::runtime_error("The CHD has no matching Dreamcast boot header. Use a CHD made from the complete Japanese Zero 3 for Matching Service GD-ROM, T1230M V1.002.");
}

const HandheldProfile& handheld(Media media) {
    if (media == Media::GBA) return gbaAlpha3;
    if (media == Media::GBC) return gbcAlpha;
    return snesAlpha2;
}

fs::path receipt(const fs::path& root, Media media) { return root / "imports" / (std::string(profile(media).key) + ".path"); }

fs::path asset_path(const fs::path& root, Media media) {
    if (media == Media::PS2) return root / "cache/anthology";
    if (media == Media::PSP) return root / "data/max/files/disc";
    return {};
}
}

std::string utf8(const fs::path& path) {
    const auto text = path.u8string();
    return std::string(text.begin(), text.end());
}

fs::path named_image(const fs::path& root, Media media) {
    if (cartridge(media)) {
        const auto& game = handheld(media);
        const auto path = root / "data" / game.key / (std::string("game.") + game.extension);
        if (file_exists(path)) return path;
    }
    for (const auto name : {profile(media).filename, profile(media).alternate}) {
        if (!name.empty() && file_exists(root / "media" / name)) return root / "media" / name;
    }
    return {};
}

bool ps2_player_data_ready(const fs::path& data, std::string_view key) {
    const auto board = data/key;
    if (!file_exists(board/"program.bin") || !file_exists(board/"graphics.bin") ||
        !file_exists(board/"tables/carte.txt") || !file_exists(data/"menu/anthology-logo.rgba"))
        return false;
    if (key == "hyper-max") {
        const auto options = board/"native-options";
        return file_exists(board/"program_extra.bin") && file_exists(options/"hyper.module") &&
               file_exists(options/"resident.module");
    }
    return key == "hyper" || file_exists(board/"sound_program.bin");
}

Imported imported(const fs::path& root, Media media) {
    std::ifstream input(receipt(root, media), std::ios::binary);
    std::string name;
    if (!std::getline(input, name) || name.empty() || name.size() > 65535) return {};
    std::error_code error;
    const auto image = fs::canonical(root / fs::path(std::u8string(name.begin(), name.end())), error);
    if (error) return {};
    uint64_t bytes = 0;
    int64_t modified = 0;
    if (!(input >> bytes >> modified) || !same_size(image, bytes) ||
        time_key(fs::last_write_time(image, error)) != modified || error) return {};
    std::string region;
    if (media == Media::Changer && (!(input >> region) || (region != "japan" && region != "usa"))) return {};
    const auto assets = asset_path(root, media);
    if (!file_exists(image) || (media == Media::PS2 && !file_exists(assets / "X_DATA.BIN")) ||
        (media == Media::PSP && !file_exists(assets / "PSP_GAME/PARAM.SFO"))) return {};
    return {image, assets, region};
}

Imported import_image(const fs::path& root, Media media, const fs::path& path, const Progress& progress) {
    require(sodium_init() >= 0, "Could not initialize checksum verification.");
    const auto image_path = fs::canonical(path);
    const auto bytes = fs::file_size(image_path);
    const auto modified = fs::last_write_time(image_path);
    report(progress, 2, "Checking the selected game file");
    const auto assets = asset_path(root, media);
    std::string region;
    if (media == Media::Changer) {
        try {
            (void)alpha::publicity::load(image_path, true);
            region = "japan";
        } catch (const std::runtime_error&) {
            (void)alpha::publicity::load(image_path, false);
            region = "usa";
        }
    } else {
        Image image(image_path);
        switch (media) {
        case Media::PS2: ps2_assets(image, assets, progress); break;
        case Media::PSP: psp_assets(image, assets, progress); break;
        case Media::Saturn: validate_saturn(image); break;
        case Media::Dreamcast: validate_dreamcast(image); break;
        case Media::Naomi: {
            require(!image.compressed() && image.size() == 180355072,
                    "Select the extracted 180,355,072-byte sfz3ugd.bin game image. The selected file contains " +
                    std::to_string(bytes) + " bytes.");
            const auto actual = transfer(image, 0, image.size(), {}, progress, 10, 95, "Checking the NAOMI game image");
            require(actual == naomi_sha, "This NAOMI image has a different SHA-256.\n\nExpected: " +
                    std::string(naomi_sha) + "\nReceived: " + actual);
            break;
        }
        case Media::GBC: case Media::GBA: case Media::SNES: {
            const auto& game = handheld(media);
            require(!image.compressed() && image.size() == game.bytes &&
                    transfer(image, 0, image.size(), {}, progress, 10, 95, "Checking the cartridge dump") == game.sha,
                    "The cartridge dump does not match the supported release.");
            break;
        }
        case Media::Changer: break;
        }
    }
    require(same_size(image_path, bytes) && fs::last_write_time(image_path) == modified,
            "The selected game file changed during import.");
    const auto record = receipt(root, media);
    fs::create_directories(record.parent_path());
    std::error_code error;
    const auto relative = fs::relative(image_path, root, error);
    const auto stored = !error && !relative.empty() && *relative.begin() != ".." ? relative : image_path;
    auto temporary = record;
    temporary += ".tmp-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    std::ofstream output(temporary, std::ios::binary);
    output << utf8(stored) << '\n' << bytes << '\n' << time_key(modified) << '\n' << region << '\n';
    output.close();
    require(bool(output), "The import could not save its game-file location.");
    fs::rename(temporary, record);
    report(progress, 100, "Import complete");
    return {image_path, assets, region};
}
}
