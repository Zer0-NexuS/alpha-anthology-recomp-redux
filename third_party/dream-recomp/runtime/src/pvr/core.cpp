#include "dream/runtime/pvr/core.h"

#include <cstring>

namespace dream::pvr {

// ---- Ta ----------------------------------------------------------------------------------------

namespace {
inline unsigned para_type(std::uint32_t pcw) {
    return (pcw >> 29) & 7u;
}
inline unsigned list_type(std::uint32_t pcw) {
    return (pcw >> 24) & 7u;
}
inline bool pcw_texture(std::uint32_t pcw) {
    return (pcw >> 3) & 1u;
}
inline bool pcw_offset(std::uint32_t pcw) {
    return (pcw >> 2) & 1u;
}
inline unsigned pcw_col_type(std::uint32_t pcw) {
    return (pcw >> 4) & 3u;
}
inline bool pcw_volume(std::uint32_t pcw) {
    return (pcw >> 6) & 1u;
}
inline bool is_modvol_list(unsigned list) {
    return (list & 1u) != 0;
}
}  // namespace

bool Ta::header_is_64(std::uint32_t pcw) noexcept {
    const unsigned col = pcw_col_type(pcw);
    if (!pcw_volume(pcw))
        return col == 2 && pcw_texture(pcw) && pcw_offset(pcw);  // polygon type 2
    return col == 2;                                             // polygon type 4
}

bool Ta::vertex_is_64(std::uint32_t pcw) noexcept {
    if (!pcw_texture(pcw))
        return false;
    return pcw_col_type(pcw) == 1 || pcw_volume(pcw);  // vertex types 5, 6, 11..14
}

void Ta::reset() noexcept {
    reset_parser();
    lists = {};
    stream.clear();
    previous_stream_.clear();
}

void Ta::restart_capture() {
    // ClearPartial in the reference rewinds the writer, but End keeps the old
    // parameters until the first replacement chunk arrives.
    previous_stream_ = std::move(stream);
    stream.clear();
    lists = {};
    reset_parser();
}

void Ta::reset_parser(bool clear_list) noexcept {
    state_ = kNs;
    if (clear_list) current_list = 7;
    pending_v64_ = false;
}

void Ta::feed(const std::uint32_t words[8]) {
    ++chunks;
    stream.insert(stream.end(), words, words + 8);
    // Second halves of 64-byte parameters carry no control word.
    switch (state_) {
        case kPlhv32:
            state_ = kPlv32;
            return;
        case kPlhv64:
            state_ = kPlv64;
            return;
        case kPlv64H:
            state_ = kPlv64;
            return;
        case kMlv64H:
            state_ = kMlv64;
            return;
        default:
            break;
    }
    const std::uint32_t pcw = words[0];
    const unsigned type = para_type(pcw);
    switch (type) {
        case kEndOfList: {
            const unsigned list = current_list == 7 ? list_type(pcw) : current_list;
            if (list < 5) {
                ++lists[list].ends;
                if (on_list_end)
                    on_list_end(list);
            }
            current_list = 7;
            state_ = kNs;
            return;
        }
        case kUserTileClip:
        case kObjectListSet:
            if (current_list < 5)
                ++lists[current_list].chunks;
            return;  // 32 bytes, no state change
        case kPolygonOrModVol: {
            if (current_list == 7)
                current_list = list_type(pcw);
            if (current_list < 5)
                ++lists[current_list].chunks;
            if (is_modvol_list(current_list)) {
                if (current_list < 5)
                    ++lists[current_list].modvols;
                state_ = kMlv64;
                return;
            }
            if (current_list < 5)
                ++lists[current_list].polygons;
            const bool v64 = vertex_is_64(pcw);
            if (header_is_64(pcw))
                state_ = v64 ? kPlhv64 : kPlhv32;
            else
                state_ = v64 ? kPlv64 : kPlv32;
            return;
        }
        case kSprite:
            if (current_list == 7)
                current_list = list_type(pcw);
            if (current_list < 5) {
                ++lists[current_list].sprites;
                ++lists[current_list].chunks;
            }
            state_ = kPlv64;  // sprite vertices are 64 bytes
            return;
        case kVertex:
            if (current_list < 5) {
                ++lists[current_list].vertices;
                ++lists[current_list].chunks;
            }
            switch (state_) {
                case kPlv32:
                    return;
                case kPlv64:
                    state_ = kPlv64H;
                    return;
                case kMlv64:
                    state_ = kMlv64H;
                    return;
                default:
                    ++invalid;
                    return;  // vertex outside a list
            }
        default:
            ++invalid;
            return;
    }
}

// ---- Core --------------------------------------------------------------------------------------

Core::Core(sched::Scheduler& sched, holly::Intc& holly, Spg& spg, mem::DcMemory& memory)
    : sched_(sched), holly_(holly), spg_(spg), memory_(memory) {
    render_event_ = sched_.add("pvr-render", [this](std::uint64_t, std::uint64_t) {
        ++renders_done;
        holly_.raise(holly::Irq::RenderDone);
        holly_.raise(holly::Irq::RenderDoneIsp);
        holly_.raise(holly::Irq::RenderDoneVideo);
    });
    ta.on_list_end = [this](unsigned list) {
        static const holly::Irq irqs[5] = {holly::Irq::OpaqueDone, holly::Irq::OpaqueModDone,
                                           holly::Irq::TransDone, holly::Irq::TransModDone,
                                           holly::Irq::PunchThruDone};
        holly_.raise(irqs[list]);
    };
    reset();
}

void Core::reset() {
    regs_.fill(0);
    regs_[kId >> 2] = 0x17FD11DBu;
    regs_[kRevision >> 2] = 0x00000011u;
    regs_[kSoftReset >> 2] = 0x00000007u;
    ta.reset();
    fifo_fill_ = 0;
    seen_ta_data_ = false;
    ta_contexts_.clear();
    has_ta_context_ = false;
    ta_render_pass_ = 0;
}

std::uint32_t Core::read_parameter(std::uint32_t address) const {
    return memory_.read32(0x05000000u | (address & (memory_.vram_size() - 4u)));
}

std::pair<std::uint32_t, unsigned> Core::first_region() const {
    auto address = reg(kRegionBase);
    unsigned size = (reg(0x7C) & (1u << 21)) ? 24u : 20u; // FPU_PARAM_CFG
    bool empty = true;
    for (unsigned off = 4; off < size; off += 4)
        empty &= (read_parameter(address + off) & 0x80000000u) != 0;
    if (empty) address += size;
    if (read_parameter(address) & (1u << 29)) size = 24;
    return {address, size};
}

void Core::mark_object_blocks() {
    const auto [region, size] = first_region();
    const bool empty_opaque = (read_parameter(region + size * ta_render_pass_ + 4) >> 31) != 0;
    const auto clip = reg(kTaGlobTileClip);
    const auto tiles = ((clip & 63u) + 1) * (((clip >> 16) & 15u) + 1);
    const auto alloc = reg(kTaAllocCtrl);
    const auto block_size = [alloc](unsigned shift) {
        const auto n = (alloc >> shift) & 3u;
        return n ? 16u << n : 0u;
    };
    auto address = reg(kTaOlBase);
    auto block = block_size(0);
    if (empty_opaque) address += block * tiles;
    if (!block || empty_opaque) {
        address += block_size(4) * tiles;
        block = block_size(8);
        if (!block) {
            address += block_size(12) * tiles;
            block = block_size(16);
        }
    }
    if (!block) return;
    for (unsigned i = 0; i < tiles; ++i, address += block)
        memory_.write32(0x05000000u | (address & (memory_.vram_size() - 4u)), reg(kTaOlBase));
}

void Core::select_ta_context(bool continuation) {
    ta_render_pass_ = continuation ? ta_render_pass_ + 1 : 0;
    const auto selected = reg(kTaOlBase);
    if (!has_ta_context_ || selected != current_ta_context_) {
        if (has_ta_context_) ta_contexts_[current_ta_context_] = ta.take_capture();
        ta.reset();
        auto found = ta_contexts_.find(selected);
        if (found != ta_contexts_.end()) {
            ta.stream = std::move(found->second);
            ta_contexts_.erase(found);
        }
        current_ta_context_ = selected;
        has_ta_context_ = true;
    }
    ta.restart_capture();
    mark_object_blocks();
}

void Core::start_render() {
    ++renders;
    std::vector<std::uint32_t> stream;
    if (!has_ta_context_) {
        stream = ta.stream; // standalone FIFO diagnostics without a guest LIST_INIT
    } else {
        auto [address, size] = first_region();
        const auto xy = read_parameter(address) & 0x3FFCu;
        for (unsigned pass = 0; pass < 10; ++pass, address += size) {
            const auto tile = read_parameter(address);
            if ((tile & 0x3FFCu) != xy) break;
            auto opb = read_parameter(address + 4);
            if (opb >> 31) opb = read_parameter(address + 12);
            if ((opb >> 31) && size == 24) opb = read_parameter(address + 20);
            if (opb >> 31) break;
            const auto selected = read_parameter(opb);
            last_render_context = selected;
            std::vector<std::uint32_t> captured;
            if (selected == current_ta_context_) {
                captured = ta.take_capture();
            } else if (auto found = ta_contexts_.find(selected); found != ta_contexts_.end()) {
                captured = std::move(found->second);
                ta_contexts_.erase(found);
            } else {
                ++missing_render_contexts;
            }
            if (stream.empty()) stream = std::move(captured);
            else stream.insert(stream.end(), captured.begin(), captured.end());
            if (tile >> 31) break;
        }
    }
    rendered_words += stream.size();
    if (on_render)
        on_render(stream);
    const std::uint64_t cycles = render_base_cycles + render_cycles_per_word * stream.size();
    sched_.request(render_event_, cycles);
}

std::uint32_t Core::read(std::uint32_t addr, unsigned) {
    if (addr >= kRegBase && addr < kRegEnd) {
        const std::uint32_t off = addr - kRegBase;
        if (off >= Spg::kRegLo - kRegBase && off < Spg::kRegHi - kRegBase)
            return spg_.read(addr, 4);
        if (addr == Spg::kStatus)
            return spg_.read(addr, 4);
        return regs_[off >> 2];
    }
    return 0;  // the FIFO paths are write-only
}

void Core::fifo_word(std::uint32_t addr, std::uint32_t value) {
    // Individual 32-bit writes assemble a 32-byte chunk in address order.
    fifo_buf_[(addr >> 2) & 7u] = value;
    if (((addr >> 2) & 7u) == 7u) {
        if (!seen_ta_data_) {
            seen_ta_data_ = true;
            if (on_first_ta_data)
                on_first_ta_data();
        }
        ta.feed(fifo_buf_);
        regs_[kTaItpCurrent >> 2] += 32;
    }
}

void Core::write_burst(std::uint32_t addr, const std::uint32_t* words) {
    if (addr >= kFifoBase && addr < kYuvBase) {
        if (!seen_ta_data_) {
            seen_ta_data_ = true;
            if (on_first_ta_data)
                on_first_ta_data();
        }
        ta.feed(words);
        regs_[kTaItpCurrent >> 2] += 32;
        return;
    }
    for (unsigned i = 0; i < 8; ++i) write(addr + 4 * i, words[i], 4);
}

// The converter takes 4:2:0 macroblocks as a byte stream: 64 bytes of U (8x8), then 64 of V, then
// 256 of Y as four 8x8 blocks in the order top-left, top-right, bottom-left, bottom-right. Each
// macroblock covers 16x16 pixels and becomes 4:2:2 texels, two pixels to a 32-bit word, written at
// TA_YUV_TEX_BASE into the 64-bit view of texture memory as the texture path above does.
void Core::yuv_word(std::uint32_t value) {
    ++yuv_words;
    for (unsigned b = 0; b < 4; ++b) {
        if (yuv_fill_ >= yuv_mb_.size())
            break;
        yuv_mb_[yuv_fill_++] = static_cast<std::uint8_t>(value >> (8 * b));
    }
    if (yuv_fill_ < yuv_mb_.size())
        return;
    yuv_fill_ = 0;
    yuv_macroblock();
}

void Core::yuv_macroblock() {
    const std::uint32_t ctrl = regs_[kTaYuvTexCtrl >> 2];
    const std::uint32_t mbs_x = (ctrl & 0x3Fu) + 1;  // texture width in macroblocks
    const std::uint32_t mbs_y = ((ctrl >> 8) & 0x3Fu) + 1;
    const std::uint32_t base = regs_[kTaYuvTexBase >> 2] & 0x00FFFFF8u;
    const std::uint32_t pitch = mbs_x * 16 * 2;  // bytes per output row
    const std::uint32_t mbx = yuv_index_ % mbs_x;
    const std::uint32_t mby = (yuv_index_ / mbs_x) % mbs_y;

    const std::uint8_t* u = yuv_mb_.data();
    const std::uint8_t* v = u + 64;
    const std::uint8_t* y = v + 64;
    // Y sample at (x, row) within the macroblock, picking the right 8x8 block.
    const auto luma = [y](unsigned x, unsigned row) -> std::uint32_t {
        const unsigned block = (row >= 8 ? 2u : 0u) + (x >= 8 ? 1u : 0u);
        return y[block * 64 + (row & 7u) * 8 + (x & 7u)];
    };

    for (unsigned row = 0; row < 16; ++row) {
        for (unsigned x = 0; x < 16; x += 2) {
            const unsigned c = (row >> 1) * 8 + (x >> 1);  // chroma is half resolution both ways
            const std::uint32_t word = static_cast<std::uint32_t>(u[c]) | (luma(x, row) << 8) |
                                       (static_cast<std::uint32_t>(v[c]) << 16) |
                                       (luma(x + 1, row) << 24);
            const std::uint32_t off = base + (mby * 16 + row) * pitch + (mbx * 16 + x) * 2;
            memory_.write32(0x04000000u | (off & 0x00FFFFFCu), word);
            ++texture_words;
        }
    }

    if (++yuv_index_ >= mbs_x * mbs_y)
        yuv_index_ = 0;  // the guest reprograms base/ctrl per frame; wrap rather than run off
    regs_[kTaYuvTexCnt >> 2] = yuv_index_;
}

void Core::write(std::uint32_t addr, std::uint32_t value, unsigned size) {
    if (addr >= kFifoBase && addr < kYuvBase) {
        fifo_word(addr, value);
        return;
    }
    if (addr >= kYuvBase && addr < kTexBase) {  // YUV converter input
        yuv_word(value);
        return;
    }
    if (addr >= kTexBase && addr < kFifoEnd) {  // texture path: lands in the 64-bit VRAM view
        ++texture_words;
        memory_.write32(0x04000000u | (addr & 0x00FFFFFCu), value);
        return;
    }
    if (addr < kRegBase || addr >= kRegEnd)
        return;
    const std::uint32_t off = addr - kRegBase;
    if ((off >= Spg::kRegLo - kRegBase && off < Spg::kRegHi - kRegBase) || addr == Spg::kStatus) {
        spg_.write(addr, value, size);
        return;
    }
    switch (off) {
        case kId:
        case kRevision:
        case kTaYuvTexCnt:
            return;  // read-only
        case kTaYuvTexBase:
        case kTaYuvTexCtrl:
            // A new destination or geometry starts a new texture: drop any partial macroblock and
            // begin again at the top left, as the hardware does when the guest reprograms these.
            regs_[off >> 2] = value;
            yuv_fill_ = 0;
            yuv_index_ = 0;
            regs_[kTaYuvTexCnt >> 2] = 0;
            return;
        case kStartRender:
            start_render();
            return;
        case kTaListInit:
            if (value >> 31) {
                ++list_inits;
                select_ta_context(false);
                regs_[kTaNextOpb >> 2] = regs_[kTaNextOpbInit >> 2];
                regs_[kTaItpCurrent >> 2] = regs_[kTaIspBase >> 2];
            }
            return;
        case kTaListCont:
            select_ta_context(true);
            return;
        case kSoftReset:
            regs_[off >> 2] = value;
            if (value & 1u)
                ta.reset_parser(false);
            return;
        case kFbRCtrl: {
            const bool changed = ((regs_[off >> 2] ^ value) >> 23) & 1u;
            regs_[off >> 2] = value;
            if (changed)
                spg_.set_vclk_div((value >> 23) & 1u);
            return;
        }
        case kFbRSof1:
            regs_[off >> 2] = value & 0x00FFFFFCu;
            ++frame_swaps;
            return;
        case kFbRSof2:
            regs_[off >> 2] = value & 0x00FFFFFCu;
            return;
        case kFbWSof1:
        case kFbWSof2:
            regs_[off >> 2] = value & 0x01FFFFFCu;
            return;
        default:
            regs_[off >> 2] = value;
            return;
    }
}

}  // namespace dream::pvr
