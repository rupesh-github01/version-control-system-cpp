#include "cli_parser.hpp"
#include "repository.hpp"
#include "test_runner.hpp"
#include "exception.hpp"
#include <iostream>

int main(int argc, char* argv[]) {
    try {
        cvcs::ParsedArgs args = cvcs::CliParser::parse(argc, argv);
        
        switch (args.type) {
            case cvcs::CommandType::INIT:
                cvcs::Repository::init();
                break;
            case cvcs::CommandType::HASH_OBJECT: {
                if (args.positional.empty()) {
                    throw cvcs::ParseException("file path is required for hash-object");
                }
                bool write = args.has_flag("-w");
                std::string hash = cvcs::Repository::hash_object(args.positional[0], write);
                std::cout << hash << "\n";
                break;
            }
            case cvcs::CommandType::CAT_FILE: {
                if (args.positional.empty()) {
                    throw cvcs::ParseException("object hash is required for cat-file");
                }
                cvcs::Repository::cat_file(args.positional[0]);
                break;
            }
            case cvcs::CommandType::ADD: {
                if (args.positional.empty()) {
                    throw cvcs::ParseException("nothing specified, nothing added");
                }
                for (const auto& path : args.positional) {
                    cvcs::Repository::add(path);
                }
                break;
            }
            case cvcs::CommandType::COMMIT: {
                std::string message = args.get_option("-m", args.get_option("--message"));
                if (message.empty()) {
                    throw cvcs::ParseException("commit message is required (use -m \"<message>\")");
                }
                cvcs::Repository::commit(message);
                break;
            }
            case cvcs::CommandType::LOG: {
                cvcs::Repository::log();
                break;
            }
            case cvcs::CommandType::BRANCH: {
                std::string branch_name = args.positional.empty() ? "" : args.positional[0];
                cvcs::Repository::branch(branch_name);
                break;
            }
            case cvcs::CommandType::CHECKOUT: {
                if (args.positional.empty()) {
                    throw cvcs::ParseException("branch name or commit hash is required for checkout");
                }
                cvcs::Repository::checkout(args.positional[0]);
                break;
            }
            case cvcs::CommandType::DIFF: {
                cvcs::Repository::diff();
                break;
            }
            case cvcs::CommandType::TEST:
                if (cvcs::run_tests()) {
                    return 0;
                } else {
                    return 1;
                }
            case cvcs::CommandType::HELP:
                cvcs::CliParser::print_help();
                break;
            case cvcs::CommandType::UNKNOWN:
                if (args.positional.empty()) {
                    std::cerr << "error: no command provided\n";
                } else {
                    std::cerr << "error: unknown command '" << args.positional[0] << "'\n";
                }
                cvcs::CliParser::print_help();
                return 1;
            default:
                std::cout << "Command not yet implemented in Phase 1.\n";
                break;
        }
    } catch (const cvcs::CvcsException& e) {
        std::cerr << "error: " << e.what() << "\n";
        return 1;
    } catch (const std::exception& e) {
        std::cerr << "fatal error: " << e.what() << "\n";
        return 1;
    }
    
    return 0;
}
