#pragma once
#include <cstdint>
#include <cstring>
#include <string>
#include <cstdio>

namespace cs2log {

// RFC 3174 SHA-1 (exact match for C# ComputeMatchUid compatibility)
inline std::string ComputeSha1Hex(const std::string& input) {
    uint32_t h0 = 0x67452301u;
    uint32_t h1 = 0xEFCDAB89u;
    uint32_t h2 = 0x98BADCFEu;
    uint32_t h3 = 0x10325476u;
    uint32_t h4 = 0xC3D2E1F0u;

    uint64_t bitLen = (uint64_t)input.size() * 8ULL;
    size_t padLen = input.size() + 1;
    while ((padLen % 64) != 56) padLen++;
    std::string msg;
    msg.resize(padLen + 8, '\0');
    if (!input.empty()) std::memcpy(&msg[0], input.data(), input.size());
    msg[input.size()] = (char)0x80;
    for (int i = 0; i < 8; i++) {
        msg[padLen + i] = (char)((bitLen >> ((7 - i) * 8)) & 0xFFu);
    }

    auto rol = [](uint32_t v, unsigned int n) -> uint32_t {
        return (v << n) | (v >> (32u - n));
    };

    for (size_t off = 0; off < msg.size(); off += 64) {
        uint32_t w[80];
        const unsigned char* p = reinterpret_cast<const unsigned char*>(msg.data() + off);
        for (int i = 0; i < 16; i++) {
            w[i] = ((uint32_t)p[i * 4] << 24) | ((uint32_t)p[i * 4 + 1] << 16) |
                   ((uint32_t)p[i * 4 + 2] << 8) | (uint32_t)p[i * 4 + 3];
        }
        for (int i = 16; i < 80; i++) {
            w[i] = rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
        }

        uint32_t a = h0, b = h1, c = h2, d = h3, e = h4;
        for (int i = 0; i < 80; i++) {
            uint32_t f, k;
            if (i < 20) { f = (b & c) | ((~b) & d); k = 0x5A827999u; }
            else if (i < 40) { f = b ^ c ^ d; k = 0x6ED9EBA1u; }
            else if (i < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8F1BBCDCu; }
            else { f = b ^ c ^ d; k = 0xCA62C1D6u; }
            uint32_t temp = rol(a, 5) + f + e + k + w[i];
            e = d; d = c; c = rol(b, 30); b = a; a = temp;
        }
        h0 += a; h1 += b; h2 += c; h3 += d; h4 += e;
    }

    char out[41];
    std::snprintf(out, sizeof(out), "%08x%08x%08x%08x%08x", h0, h1, h2, h3, h4);
    return std::string(out, 40);
}

} // namespace cs2log
