#include "notch/notch_lyrics_inflate.h"

#include <algorithm>
#include <array>
#include <cstring>

namespace gili {

namespace {

struct BitReader {
    const uint8_t* data = nullptr;
    size_t size = 0;
    size_t byte_pos = 0;
    uint32_t bit_buf = 0;
    int bit_cnt = 0;

    bool read_bits(int n, uint32_t& out) {
        while (bit_cnt < n) {
            if (byte_pos >= size) return false;
            bit_buf |= static_cast<uint32_t>(data[byte_pos++]) << bit_cnt;
            bit_cnt += 8;
        }
        out = bit_buf & ((1u << n) - 1u);
        bit_buf >>= n;
        bit_cnt -= n;
        return true;
    }

    void align_byte() {
        int drop = bit_cnt & 7;
        bit_buf >>= drop;
        bit_cnt -= drop;
    }

    bool read_u16_aligned(uint16_t& out) {
        align_byte();
        uint32_t v = 0;
        if (!read_bits(16, v)) return false;
        out = static_cast<uint16_t>(v);
        return true;
    }
};

struct HuffTable {
    static constexpr int kMaxBits = 15;
    std::array<int, kMaxBits + 1> count{};
    std::vector<int> symbols;

    bool build(const uint8_t* lengths, int num_syms) {
        count.fill(0);
        for (int i = 0; i < num_syms; ++i) {
            if (lengths[i] > kMaxBits) return false;
            count[lengths[i]]++;
        }
        int left = 1;
        for (int len = 1; len <= kMaxBits; ++len) {
            left = (left << 1) - count[len];
            if (left < 0) return false;
        }
        std::array<int, kMaxBits + 1> offs{};
        int total = 0;
        for (int len = 1; len <= kMaxBits; ++len) {
            offs[len] = total;
            total += count[len];
        }
        symbols.assign(static_cast<size_t>(total), 0);
        for (int i = 0; i < num_syms; ++i) {
            int len = lengths[i];
            if (len > 0) {
                symbols[static_cast<size_t>(offs[len]++)] = i;
            }
        }
        return true;
    }

    bool decode(BitReader& br, int& sym) const {
        int code = 0;
        int first = 0;
        int index = 0;
        for (int len = 1; len <= kMaxBits; ++len) {
            uint32_t bit = 0;
            if (!br.read_bits(1, bit)) return false;
            code = (code << 1) | static_cast<int>(bit);
            int cnt = count[len];
            if (code - cnt < first) {
                sym = symbols[static_cast<size_t>(index + (code - first))];
                return true;
            }
            index += cnt;
            first = (first + cnt) << 1;
        }
        return false;
    }
};

bool decode_huffman_block(
    BitReader& br,
    const HuffTable& litlen,
    const HuffTable& dist_tbl,
    std::vector<uint8_t>& out,
    size_t max_output_bytes
) {
    static constexpr uint16_t kLenBase[29] = {
        3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
        35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258
    };
    static constexpr uint8_t kLenExtra[29] = {
        0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
        3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0
    };
    static constexpr uint16_t kDistBase[30] = {
        1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
        257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577
    };
    static constexpr uint8_t kDistExtra[30] = {
        0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
        7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13
    };

    for (;;) {
        int sym = 0;
        if (!litlen.decode(br, sym)) return false;
        if (sym < 256) {
            if (out.size() >= max_output_bytes) return false;
            out.push_back(static_cast<uint8_t>(sym));
        } else if (sym == 256) {
            return true;
        } else {
            int lidx = sym - 257;
            if (lidx < 0 || lidx >= 29) return false;
            uint32_t lextra = 0;
            if (kLenExtra[lidx] > 0 && !br.read_bits(kLenExtra[lidx], lextra)) return false;
            size_t copy_len = static_cast<size_t>(kLenBase[lidx]) + lextra;

            int dsym = 0;
            if (!dist_tbl.decode(br, dsym) || dsym < 0 || dsym >= 30) return false;
            uint32_t dextra = 0;
            if (kDistExtra[dsym] > 0 && !br.read_bits(kDistExtra[dsym], dextra)) return false;
            size_t dist = static_cast<size_t>(kDistBase[dsym]) + dextra;

            if (dist == 0 || dist > out.size() || out.size() + copy_len > max_output_bytes) {
                return false;
            }
            for (size_t i = 0; i < copy_len; ++i) {
                out.push_back(out[out.size() - dist]);
            }
        }
    }
}

} // namespace

std::vector<uint8_t> decode_base64_bytes(const std::string& b64) {
    static constexpr int8_t kDec[128] = {
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,62,-1,-1,-1,63,
        52,53,54,55,56,57,58,59,60,61,-1,-1,-1,-1,-1,-1,
        -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9,10,11,12,13,14,
        15,16,17,18,19,20,21,22,23,24,25,-1,-1,-1,-1,-1,
        -1,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,
        41,42,43,44,45,46,47,48,49,50,51,-1,-1,-1,-1,-1
    };

    std::vector<uint8_t> out;
    out.reserve((b64.size() * 3) / 4);
    uint32_t val = 0;
    int valb = -8;
    for (unsigned char c : b64) {
        if (c == '=') break;
        if (c >= 128) continue;
        int8_t d = kDec[c];
        if (d < 0) continue;
        val = (val << 6) | static_cast<uint32_t>(d);
        valb += 6;
        if (valb >= 0) {
            out.push_back(static_cast<uint8_t>((val >> valb) & 0xFFu));
            valb -= 8;
        }
    }
    return out;
}

bool inflate_zlib_bytes(
    const uint8_t* data,
    size_t size,
    std::vector<uint8_t>& out,
    size_t max_output_bytes
) {
    out.clear();
    if (!data || size < 6) return false;
    uint8_t cmf = data[0];
    uint8_t flg = data[1];
    if ((cmf & 0x0Fu) != 8u) return false;
    if (((static_cast<uint32_t>(cmf) << 8) | flg) % 31u != 0u) return false;

    size_t start = 2;
    if (flg & 0x20u) {
        if (size < 10) return false;
        start += 4;
    }

    BitReader br{ data + start, size - start, 0, 0, 0 };
    uint32_t bfinal = 0;
    do {
        uint32_t btype = 0;
        if (!br.read_bits(1, bfinal) || !br.read_bits(2, btype)) return false;

        if (btype == 0) {
            uint16_t len = 0, nlen = 0;
            if (!br.read_u16_aligned(len) || !br.read_u16_aligned(nlen)) return false;
            if (static_cast<uint16_t>(len ^ 0xFFFFu) != nlen) return false;
            if (out.size() + len > max_output_bytes) return false;
            for (uint16_t i = 0; i < len; ++i) {
                uint32_t b = 0;
                if (!br.read_bits(8, b)) return false;
                out.push_back(static_cast<uint8_t>(b));
            }
        } else if (btype == 1) {
            uint8_t ll[288]{};
            for (int i = 0; i <= 143; ++i) ll[i] = 8;
            for (int i = 144; i <= 255; ++i) ll[i] = 9;
            for (int i = 256; i <= 279; ++i) ll[i] = 7;
            for (int i = 280; i <= 287; ++i) ll[i] = 8;
            uint8_t dl[32]{};
            for (int i = 0; i < 32; ++i) dl[i] = 5;

            HuffTable litlen, dist_tbl;
            if (!litlen.build(ll, 288) || !dist_tbl.build(dl, 32)) return false;
            if (!decode_huffman_block(br, litlen, dist_tbl, out, max_output_bytes)) return false;
        } else if (btype == 2) {
            uint32_t hlit = 0, hdist = 0, hclen = 0;
            if (!br.read_bits(5, hlit) || !br.read_bits(5, hdist) || !br.read_bits(4, hclen)) return false;
            int num_lit = static_cast<int>(hlit) + 257;
            int num_dist = static_cast<int>(hdist) + 1;
            int num_cl = static_cast<int>(hclen) + 4;
            if (num_lit > 286 || num_dist > 30) return false;

            static constexpr int kOrder[19] = {
                16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15
            };
            uint8_t cl_lens[19]{};
            for (int i = 0; i < num_cl; ++i) {
                uint32_t v = 0;
                if (!br.read_bits(3, v)) return false;
                cl_lens[kOrder[i]] = static_cast<uint8_t>(v);
            }
            HuffTable cl_tbl;
            if (!cl_tbl.build(cl_lens, 19)) return false;

            int total_codes = num_lit + num_dist;
            std::vector<uint8_t> lengths(static_cast<size_t>(total_codes), 0);
            int idx = 0;
            while (idx < total_codes) {
                int sym = 0;
                if (!cl_tbl.decode(br, sym)) return false;
                if (sym < 16) {
                    lengths[static_cast<size_t>(idx++)] = static_cast<uint8_t>(sym);
                } else {
                    uint8_t val = 0;
                    uint32_t rep = 0;
                    if (sym == 16) {
                        if (idx == 0 || !br.read_bits(2, rep)) return false;
                        val = lengths[static_cast<size_t>(idx - 1)];
                        rep += 3;
                    } else if (sym == 17) {
                        if (!br.read_bits(3, rep)) return false;
                        rep += 3;
                    } else if (sym == 18) {
                        if (!br.read_bits(7, rep)) return false;
                        rep += 11;
                    } else {
                        return false;
                    }
                    if (idx + static_cast<int>(rep) > total_codes) return false;
                    for (uint32_t r = 0; r < rep; ++r) {
                        lengths[static_cast<size_t>(idx++)] = val;
                    }
                }
            }

            HuffTable litlen, dist_tbl;
            if (!litlen.build(lengths.data(), num_lit) ||
                !dist_tbl.build(lengths.data() + num_lit, num_dist)) {
                return false;
            }
            if (!decode_huffman_block(br, litlen, dist_tbl, out, max_output_bytes)) return false;
        } else {
            return false;
        }
    } while (!bfinal);

    return true;
}

} // namespace gili
