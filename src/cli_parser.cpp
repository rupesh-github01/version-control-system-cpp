#include "cli_parser.hpp"
#include <iostream>

namespace cvcs {

bool ParsedArgs::has_flag(const std::string& flag) const {
    return options.find(flag) != options.end();
}

std::string ParsedArgs::get_option(const std::string& option, const std::string& default_val) const {
    auto it = options.find(option);
    return it != options.end() ? it->second : default_val;
}

ParsedArgs CliParser::parse(int argc, char* argv[]) {
    ParsedArgs parsed;
    
    if (argc < 2) {
        parsed.type = CommandType::HELP;
        return parsed;
    }
    
    std::string cmd = argv[1];
    if (cmd == "init") {
        parsed.type = CommandType::INIT;
    } else if (cmd == "hash-object") {
        parsed.type = CommandType::HASH_OBJECT;
    } else if (cmd == "cat-file") {
        parsed.type = CommandType::CAT_FILE;
    } else if (cmd == "add") {
        parsed.type = CommandType::ADD;
    } else if (cmd == "commit") {
        parsed.type = CommandType::COMMIT;
    } else if (cmd == "log") {
        parsed.type = CommandType::LOG;
    } else if (cmd == "branch") {
        parsed.type = CommandType::BRANCH;
    } else if (cmd == "checkout") {
        parsed.type = CommandType::CHECKOUT;
    } else if (cmd == "diff") {
        parsed.type = CommandType::DIFF;
    } else if (cmd == "test") {
        parsed.type = CommandType::TEST;
    } else if (cmd == "help" || cmd == "-h" || cmd == "--help") {
        parsed.type = CommandType::HELP;
    } else {
        parsed.type = CommandType::UNKNOWN;
        parsed.positional.push_back(cmd);
        return parsed;
    }
    
    for (int i = 2; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg.rfind("-", 0) == 0) {
            // It is an option or flag
            if (arg == "-m" || arg == "--message") {
                if (i + 1 < argc) {
                    parsed.options[arg] = argv[++i];
                } else {
                    parsed.options[arg] = ""; // empty or missing value
                }
            } else {
                // Treats other hyphenated args as flags (e.g. -w, -p)
                parsed.options[arg] = "true";
            }
        } else {
            parsed.positional.push_back(arg);
        }
    }
    
    return parsed;
}

void CliParser::print_help() {
    std::cout << "cVCS - C++ Version Control System\n\n"
              << "Usage:\n"
              << "  cvcs <command> [<args>]\n\n"
              << "Available Commands:\n"
              << "  init                      Initialize a new cVCS repository\n"
              << "  hash-object [-w] <file>   Compute object ID and optionally create a blob from a file\n"
              << "  cat-file <hash>           Provide content for repository objects\n"
              << "  add <file>                Add file contents to the staging index\n"
              << "  commit -m <message>       Record changes to the repository\n"
              << "  log                       Show commit history log\n"
              << "  branch [<name>]           List or create branches\n"
              << "  checkout <branch/hash>    Switch branches or restore working tree files\n"
              << "  diff                      Show changes between commits, commit and working tree, etc.\n"
              << "  test                      Run internal unit and integration tests\n"
              << "  help                      Display this help information\n";
}

} // namespace cvcs
