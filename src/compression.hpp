#pragma once

#include <string>
#include <string_view>

namespace cvcs::compression {

// Compress data using zlib deflate.
// Throws CompressionException on failure.
std::string compress(std::string_view data);

// Decompress data using zlib inflate.
// Throws CompressionException on failure.
std::string decompress(std::string_view data);

} // namespace cvcs::compression
