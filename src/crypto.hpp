#pragma once

#include <string>
#include <string_view>

namespace cvcs::crypto {

// Compute the SHA-1 hash of the given data and return it as a 40-character hexadecimal string.
std::string sha1(std::string_view data);

} // namespace cvcs::crypto
