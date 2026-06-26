#include "crypto.hpp"
#include <iomanip>
#include <sstream>
#include <vector>
#include <cstdint>

namespace cvcs::crypto {

namespace {

inline uint32_t left_rotate(uint32_t value, size_t count) {
    return (value << count) | (value >> (32 - count));
}

} // namespace

std::string sha1(std::string_view data) {
    // Initial hash values (FIPS 180-1 constants)
    uint32_t h0 = 0x67452301;
    uint32_t h1 = 0xEFCDAB89;
    uint32_t h2 = 0x98BADCFE;
    uint32_t h3 = 0x10325476;
    uint32_t h4 = 0xC3D2E1F0;

    // Pad the data
    uint64_t bit_len = data.size() * 8;
    std::vector<uint8_t> padded(data.begin(), data.end());
    
    // Append 0x80 byte (1 followed by seven 0 bits)
    padded.push_back(0x80);
    
    // Append 0x00 bytes until length is 56 bytes mod 64 (i.e. 448 bits mod 512)
    while ((padded.size() % 64) != 56) {
        padded.push_back(0x00);
    }
    
    // Append length of data in bits as a 64-bit big-endian integer
    for (int i = 7; i >= 0; --i) {
        padded.push_back(static_cast<uint8_t>((bit_len >> (i * 8)) & 0xFF));
    }

    // Process the message in successive 512-bit (64-byte) chunks
    for (size_t chunk = 0; chunk < padded.size(); chunk += 64) {
        uint32_t w[80] = {0};
        
        // Break chunk into sixteen 32-bit big-endian words
        for (size_t i = 0; i < 16; ++i) {
            w[i] = (static_cast<uint32_t>(padded[chunk + i * 4]) << 24) |
                   (static_cast<uint32_t>(padded[chunk + i * 4 + 1]) << 16) |
                   (static_cast<uint32_t>(padded[chunk + i * 4 + 2]) << 8) |
                   (static_cast<uint32_t>(padded[chunk + i * 4 + 3]));
        }
        
        // Extend the sixteen 32-bit words into eighty 32-bit words
        for (size_t i = 16; i < 80; ++i) {
            w[i] = left_rotate(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
        }
        
        // Initialize hash value for this chunk
        uint32_t a = h0;
        uint32_t b = h1;
        uint32_t c = h2;
        uint32_t d = h3;
        uint32_t e = h4;
        
        // Main loop of 80 steps
        for (size_t i = 0; i < 80; ++i) {
            uint32_t f = 0;
            uint32_t k = 0;
            
            if (i < 20) {
                f = (b & c) | (~b & d);
                k = 0x5A827999;
            } else if (i < 40) {
                f = b ^ c ^ d;
                k = 0x6ED9EBA1;
            } else if (i < 60) {
                f = (b & c) | (b & d) | (c & d);
                k = 0x8F1BBCDC;
            } else {
                f = b ^ c ^ d;
                k = 0xCA62C1D6;
            }
            
            uint32_t temp = left_rotate(a, 5) + f + e + k + w[i];
            e = d;
            d = c;
            c = left_rotate(b, 30);
            b = a;
            a = temp;
        }
        
        // Add this chunk's hash to the cumulative hash values
        h0 += a;
        h1 += b;
        h2 += c;
        h3 += d;
        h4 += e;
    }

    // Produce the final 40-character hex string
    std::ostringstream oss;
    oss << std::hex << std::setfill('0')
        << std::setw(8) << h0
        << std::setw(8) << h1
        << std::setw(8) << h2
        << std::setw(8) << h3
        << std::setw(8) << h4;
        
    return oss.str();
}

} // namespace cvcs::crypto
