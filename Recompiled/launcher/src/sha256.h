#pragma once

// SHA-256 (FIPS 180-4). Names the version of USM.exe and says whether a file has to be compiled again.

#include <array>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>

class sha256 {
public:
    sha256 &add(std::string_view data)
    {
        this->m_size += data.size();
        while (!data.empty()) {
            const auto n = std::min(data.size(), size_t{64} - this->m_used);
            std::memcpy(this->m_block.data() + this->m_used, data.data(), n);
            this->m_used += n;
            data.remove_prefix(n);
            if (this->m_used == 64) {
                this->turn();
                this->m_used = 0;
            }
        }
        return *this;
    }

    // Lower case letters. The object cannot be used afterwards
    std::string hex()
    {
        const uint64_t bits = this->m_size * 8;
        this->add(std::string_view{"\x80", 1});
        while (this->m_used != 56) {
            this->add(std::string_view{"\0", 1});
        }
        for (int i = 7; i >= 0; --i) {
            this->m_block[this->m_used++] = static_cast<uint8_t>(bits >> (i * 8));
        }
        this->turn();
        std::string out;
        for (const uint32_t v : this->m_state) {
            for (int i = 28; i >= 0; i -= 4) {
                out += "0123456789abcdef"[v >> i & 15];
            }
        }
        return out;
    }

    static std::string of(std::string_view data) { return sha256{}.add(data).hex(); }

private:
    void turn()
    {
        static constexpr uint32_t K[64] = {
            0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74,
            0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d,
            0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e,
            0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5,
            0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
        const auto r = [](uint32_t v, int n) { return v >> n | v << (32 - n); };
        uint32_t w[64];
        for (size_t i = 0; i < 16; ++i) {
            w[i] = static_cast<uint32_t>(this->m_block[i * 4] << 24 | this->m_block[i * 4 + 1] << 16 | this->m_block[i * 4 + 2] << 8 | this->m_block[i * 4 + 3]);
        }
        for (size_t i = 16; i < 64; ++i) {
            w[i] = w[i - 16] + (r(w[i - 15], 7) ^ r(w[i - 15], 18) ^ w[i - 15] >> 3) + w[i - 7] + (r(w[i - 2], 17) ^ r(w[i - 2], 19) ^ w[i - 2] >> 10);
        }
        auto s = this->m_state;
        for (size_t i = 0; i < 64; ++i) {
            const uint32_t a = s[7] + (r(s[4], 6) ^ r(s[4], 11) ^ r(s[4], 25)) + ((s[4] & s[5]) ^ (~s[4] & s[6])) + K[i] + w[i];
            const uint32_t b = (r(s[0], 2) ^ r(s[0], 13) ^ r(s[0], 22)) + ((s[0] & s[1]) ^ (s[0] & s[2]) ^ (s[1] & s[2]));
            s = {a + b, s[0], s[1], s[2], s[3] + a, s[4], s[5], s[6]};
        }
        for (size_t i = 0; i < 8; ++i) {
            this->m_state[i] += s[i];
        }
    }

    std::array<uint32_t, 8> m_state{0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    std::array<uint8_t, 64> m_block{};
    size_t m_used = 0;
    uint64_t m_size = 0;
};
