#pragma once

#include <string>
#include <vector>
#include <map>

namespace cvcs {

enum class CommandType {
    INIT,
    HASH_OBJECT,
    CAT_FILE,
    ADD,
    COMMIT,
    LOG,
    BRANCH,
    CHECKOUT,
    DIFF,
    TEST,
    HELP,
    UNKNOWN
};

struct ParsedArgs {
    CommandType type = CommandType::UNKNOWN;
    std::vector<std::string> positional;
    std::map<std::string, std::string> options;
    
    [[nodiscard]] bool has_flag(const std::string& flag) const;
    [[nodiscard]] std::string get_option(const std::string& option, const std::string& default_val = "") const;
};

class CliParser {
public:
    static ParsedArgs parse(int argc, char* argv[]);
    static void print_help();
};

} // namespace cvcs
