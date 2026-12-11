#include "core/sha256.hpp"

#include <array>
#include <cstdint>
#include <random>

namespace post::core {

namespace {

constexpr int kRounds = 10000;  // число повторных хеширований пароля

// Константы стандарта: дробные части кубических корней первых 64 простых чисел.
constexpr std::array<std::uint32_t, 64> kConstants = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};

std::uint32_t rotate(std::uint32_t value, int bits) {
    return (value >> bits) | (value << (32 - bits));
}

std::string toHex(std::uint32_t value, int digits) {
    const char* symbols = "0123456789abcdef";
    std::string result(static_cast<std::size_t>(digits), '0');
    for (int i = digits - 1; i >= 0; --i) {
        result[static_cast<std::size_t>(i)] = symbols[value & 0xF];
        value >>= 4;
    }
    return result;
}

}  // namespace

std::string sha256Hex(const std::string& data) {
    std::array<std::uint32_t, 8> hash = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                                         0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    // Дополнение: бит 1, нули и длина сообщения в битах до кратности 64 байтам.
    std::string message = data;
    std::uint64_t bits = static_cast<std::uint64_t>(data.size()) * 8;
    message += static_cast<char>(0x80);
    while (message.size() % 64 != 56) {
        message += '\0';
    }
    for (int shift = 56; shift >= 0; shift -= 8) {
        message += static_cast<char>((bits >> shift) & 0xFF);
    }

    for (std::size_t block = 0; block < message.size(); block += 64) {
        std::array<std::uint32_t, 64> w{};
        for (std::size_t i = 0; i < 16; ++i) {
            for (std::size_t b = 0; b < 4; ++b) {
                w[i] = (w[i] << 8) | static_cast<unsigned char>(message[block + i * 4 + b]);
            }
        }
        for (std::size_t i = 16; i < 64; ++i) {
            std::uint32_t s0 = rotate(w[i - 15], 7) ^ rotate(w[i - 15], 18) ^ (w[i - 15] >> 3);
            std::uint32_t s1 = rotate(w[i - 2], 17) ^ rotate(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }

        std::array<std::uint32_t, 8> v = hash;
        for (std::size_t i = 0; i < 64; ++i) {
            std::uint32_t s1 = rotate(v[4], 6) ^ rotate(v[4], 11) ^ rotate(v[4], 25);
            std::uint32_t choice = (v[4] & v[5]) ^ (~v[4] & v[6]);
            std::uint32_t t1 = v[7] + s1 + choice + kConstants[i] + w[i];
            std::uint32_t s0 = rotate(v[0], 2) ^ rotate(v[0], 13) ^ rotate(v[0], 22);
            std::uint32_t majority = (v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]);
            std::uint32_t t2 = s0 + majority;
            v = {t1 + t2, v[0], v[1], v[2], v[3] + t1, v[4], v[5], v[6]};
        }
        for (std::size_t i = 0; i < 8; ++i) {
            hash[i] += v[i];
        }
    }

    std::string result;
    for (std::uint32_t part : hash) {
        result += toHex(part, 8);
    }
    return result;
}

std::string makeSalt() {
    std::random_device device;
    std::string salt;
    for (int i = 0; i < 4; ++i) {
        salt += toHex(static_cast<std::uint32_t>(device()), 8);
    }
    return salt;
}

std::string hashPassword(const std::string& password, const std::string& salt) {
    std::string hash = sha256Hex(salt + password);
    for (int i = 1; i < kRounds; ++i) {
        hash = sha256Hex(hash + salt + password);
    }
    return hash;
}

}  // namespace post::core
