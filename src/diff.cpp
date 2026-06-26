#include "diff.hpp"
#include <vector>
#include <sstream>
#include <algorithm>

namespace cvcs {

namespace {

// Split a string into lines, preserving empty lines
std::vector<std::string> split_lines(const std::string& str) {
    std::vector<std::string> lines;
    std::string line;
    std::istringstream iss(str);
    while (std::getline(iss, line)) {
        lines.push_back(line);
    }
    // Handle case where string is empty
    if (lines.empty() && !str.empty()) {
        lines.push_back("");
    }
    return lines;
}

} // namespace

std::vector<DiffElement> compute_diff(const std::string& content_a, const std::string& content_b) {
    std::vector<std::string> a = split_lines(content_a);
    std::vector<std::string> b = split_lines(content_b);

    int n = static_cast<int>(a.size());
    int m = static_cast<int>(b.size());

    // If both are empty
    if (n == 0 && m == 0) {
        return {};
    }

    // Myers Greedy Diff Algorithm
    int max_d = n + m;
    std::vector<int> v(2 * max_d + 1, 0);
    std::vector<std::vector<int>> history;

    int path_d = -1;
    for (int d = 0; d <= max_d; ++d) {
        history.push_back(v); // Save V state before this step
        for (int k = -d; k <= d; k += 2) {
            int ki = k + max_d;
            int x;
            if (k == -d || (k != d && v[ki - 1] < v[ki + 1])) {
                // Move down (from diagonal k+1) - insertion in B (y increases)
                x = v[ki + 1];
            } else {
                // Move right (from diagonal k-1) - deletion in A (x increases)
                x = v[ki - 1] + 1;
            }
            int y = x - k;

            // Follow diagonal matches
            while (x < n && y < m && a[x] == b[y]) {
                x++;
                y++;
            }

            v[ki] = x;

            if (x >= n && y >= m) {
                path_d = d;
                break;
            }
        }
        if (path_d != -1) {
            break;
        }
    }

    // Reconstruct the path via Traceback from (n, m) to (0, 0)
    struct PathPoint {
        int x, y;
    };
    std::vector<PathPoint> path;
    int x = n;
    int y = m;
    path.push_back({x, y});

    int k = n - y;
    for (int d = path_d; d > 0; --d) {
        const auto& prev_v = history[d];
        int ki = k + max_d;

        int prev_k;
        if (k == -d || (k != d && prev_v[ki - 1] < prev_v[ki + 1])) {
            // Came from k + 1
            prev_k = k + 1;
        } else {
            // Came from k - 1
            prev_k = k - 1;
        }

        int prev_x = prev_v[prev_k + max_d];
        int prev_y = prev_x - prev_k;

        // While diagonal matches, walk back
        while (x > prev_x && y > prev_y) {
            x--;
            y--;
            path.push_back({x, y});
        }

        x = prev_x;
        y = prev_y;
        path.push_back({x, y});
        k = prev_k;
    }

    // Complete the path to (0, 0)
    while (x > 0 && y > 0) {
        x--;
        y--;
        path.push_back({x, y});
    }

    std::reverse(path.begin(), path.end());

    // Generate edit script
    std::vector<DiffElement> result;
    int curr_x = 0;
    int curr_y = 0;

    for (size_t i = 1; i < path.size(); ++i) {
        int next_x = path[i].x;
        int next_y = path[i].y;

        if (next_x == curr_x + 1 && next_y == curr_y + 1) {
            result.push_back({DiffType::KEEP, a[curr_x]});
            curr_x++;
            curr_y++;
        } else if (next_x == curr_x + 1 && next_y == curr_y) {
            result.push_back({DiffType::DELETE, a[curr_x]});
            curr_x++;
        } else if (next_x == curr_x && next_y == curr_y + 1) {
            result.push_back({DiffType::INSERT, b[curr_y]});
            curr_y++;
        }
    }

    return result;
}

} // namespace cvcs
