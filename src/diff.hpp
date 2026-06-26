#pragma once

#include <string>
#include <vector>

namespace cvcs {

enum class DiffType {
    KEEP,
    DELETE,
    INSERT
};

struct DiffElement {
    DiffType type;
    std::string line;
};

// Compute the line-by-line Myers Diff between two file contents.
// Returns a vector of DiffElements representing the shortest edit script.
std::vector<DiffElement> compute_diff(const std::string& content_a, const std::string& content_b);

} // namespace cvcs
