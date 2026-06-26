#include "test_runner.hpp"
#include "crypto.hpp"
#include "compression.hpp"
#include "utils.hpp"
#include "exception.hpp"
#include "object.hpp"
#include "index.hpp"
#include "repository.hpp"
#include "diff.hpp"
#include <iostream>
#include <functional>
#include <filesystem>

namespace cvcs {

namespace {
// ANSI escape codes for colored output
const char* RED = "\033[31m";
const char* GREEN = "\033[32m";
const char* RESET = "\033[0m";
const char* BOLD = "\033[1m";

void run_test_case(const std::string& name, const std::function<void()>& test_func, int& passed, int& total) {
    total++;
    std::cout << "Running test: " << name << "... ";
    try {
        test_func();
        std::cout << GREEN << "PASSED" << RESET << "\n";
        passed++;
    } catch (const std::exception& e) {
        std::cout << RED << "FAILED (" << e.what() << ")" << RESET << "\n";
    } catch (...) {
        std::cout << RED << "FAILED (unknown exception)" << RESET << "\n";
    }
}
} // namespace

bool run_tests() {
    int passed = 0;
    int total = 0;
    
    std::cout << BOLD << "--- Running cVCS Self-Tests ---\n" << RESET;
    
    // 1. SHA-1 Tests
    run_test_case("SHA-1 Empty String", []() {
        std::string res = crypto::sha1("");
        if (res != "da39a3ee5e6b4b0d3255bfef95601890afd80709") {
            throw std::runtime_error("expected da39a3ee5e6b4b0d3255bfef95601890afd80709, got " + res);
        }
    }, passed, total);
    
    run_test_case("SHA-1 Standard Sentence", []() {
        std::string res = crypto::sha1("The quick brown fox jumps over the lazy dog");
        if (res != "2fd4e1c67a2d28fced849ee1bb76e7391b93eb12") {
            throw std::runtime_error("expected 2fd4e1c67a2d28fced849ee1bb76e7391b93eb12, got " + res);
        }
    }, passed, total);
    
    run_test_case("SHA-1 Avalanche Effect Check", []() {
        std::string res1 = crypto::sha1("The quick brown fox jumps over the lazy dog");
        std::string res2 = crypto::sha1("The quick brown fox jumps over the lazy cog");
        if (res1 == res2) {
            throw std::runtime_error("hash collision on single character change");
        }
        if (res2 != "de9f2c7fd25e1b3afad3e85a0bd17d9b100db4b3") {
            throw std::runtime_error("expected de9f2c7fd25e1b3afad3e85a0bd17d9b100db4b3, got " + res2);
        }
    }, passed, total);
    
    // 2. Compression Tests
    run_test_case("Zlib Compression Empty String", []() {
        std::string original = "";
        std::string compressed = compression::compress(original);
        std::string decompressed = compression::decompress(compressed);
        if (decompressed != original) {
            throw std::runtime_error("decompression mismatch on empty string");
        }
    }, passed, total);
    
    run_test_case("Zlib Compression Roundtrip", []() {
        std::string original = "cVCS is a high-performance version control system written in C++17.";
        std::string compressed = compression::compress(original);
        std::string decompressed = compression::decompress(compressed);
        if (decompressed != original) {
            throw std::runtime_error("decompression mismatch: " + decompressed);
        }
    }, passed, total);

    run_test_case("Zlib Compression Large Repeating Data", []() {
        std::string original;
        original.reserve(37000);
        for (int i = 0; i < 1000; ++i) {
            original += "abcdefghijklmnopqrstuvwxyz1234567890\n";
        }
        std::string compressed = compression::compress(original);
        std::string decompressed = compression::decompress(compressed);
        if (decompressed != original) {
            throw std::runtime_error("decompression mismatch on large text");
        }
        if (compressed.size() >= original.size()) {
            throw std::runtime_error("compression failed to reduce size of highly redundant data");
        }
    }, passed, total);
    
    // 3. Utils File I/O Tests
    run_test_case("Utils Read/Write Roundtrip", []() {
        std::filesystem::path temp_file = std::filesystem::temp_directory_path() / "cvcs_temp_test.txt";
        std::string test_data = "Temporary test data for cVCS utilities.";
        utils::write_file(temp_file, test_data);
        std::string read_data = utils::read_file(temp_file);
        std::filesystem::remove(temp_file);
        if (read_data != test_data) {
            throw std::runtime_error("read/write utility mismatch");
        }
    }, passed, total);

    // 4. Object Serialization & DB Tests
    run_test_case("Object Blob Serialization & DB Roundtrip", []() {
        std::filesystem::path repo_root = utils::find_repository_root();
        
        std::string text = "Blob content test data for database storage.";
        Blob original_blob(text);
        std::string hash = original_blob.compute_hash();
        
        original_blob.write_to_db(repo_root);
        
        std::unique_ptr<Object> retrieved = Object::read_from_db(repo_root, hash);
        if (retrieved->type() != "blob") {
            throw std::runtime_error("expected object type 'blob', got " + retrieved->type());
        }
        
        Blob* retrieved_blob = dynamic_cast<Blob*>(retrieved.get());
        if (!retrieved_blob || retrieved_blob->content() != text) {
            throw std::runtime_error("retrieved blob content mismatch");
        }
    }, passed, total);

    run_test_case("Object Tree Serialization & DB Roundtrip", []() {
        std::filesystem::path repo_root = utils::find_repository_root();
        
        std::vector<TreeEntry> entries = {
            {"100644", "blob", "2fd4e1c67a2d28fced849ee1bb76e7391b93eb12", "main.cpp"},
            {"040000", "tree", "da39a3ee5e6b4b0d3255bfef95601890afd80709", "src"}
        };
        
        Tree original_tree(entries);
        std::string hash = original_tree.compute_hash();
        
        original_tree.write_to_db(repo_root);
        
        std::unique_ptr<Object> retrieved = Object::read_from_db(repo_root, hash);
        if (retrieved->type() != "tree") {
            throw std::runtime_error("expected object type 'tree', got " + retrieved->type());
        }
        
        Tree* retrieved_tree = dynamic_cast<Tree*>(retrieved.get());
        if (!retrieved_tree) {
            throw std::runtime_error("failed to cast retrieved object to Tree");
        }
        
        const auto& ret_entries = retrieved_tree->entries();
        if (ret_entries.size() != 2) {
            throw std::runtime_error("expected 2 tree entries, got " + std::to_string(ret_entries.size()));
        }
        
        for (size_t i = 0; i < 2; ++i) {
            if (ret_entries[i].mode != entries[i].mode ||
                ret_entries[i].type != entries[i].type ||
                ret_entries[i].hash != entries[i].hash ||
                ret_entries[i].name != entries[i].name) {
                throw std::runtime_error("tree entry " + std::to_string(i) + " mismatch");
            }
        }
    }, passed, total);

    run_test_case("Object Commit Serialization & DB Roundtrip", []() {
        std::filesystem::path repo_root = utils::find_repository_root();
        
        std::string tree_hash = "2fd4e1c67a2d28fced849ee1bb76e7391b93eb12";
        std::string parent_hash = "de9f2c7fd25e1b3afad3e85a0bd17d9b100db4b3";
        std::string author = "John Doe <john@example.com>";
        std::string committer = "John Doe <john@example.com>";
        auto timestamp = std::chrono::system_clock::from_time_t(1624634042);
        std::string message = "Initial Commit\n\nThis is a multi-line commit message\nthat contains details.";
        
        Commit original_commit(tree_hash, parent_hash, author, committer, timestamp, message);
        std::string hash = original_commit.compute_hash();
        
        original_commit.write_to_db(repo_root);
        
        std::unique_ptr<Object> retrieved = Object::read_from_db(repo_root, hash);
        if (retrieved->type() != "commit") {
            throw std::runtime_error("expected object type 'commit', got " + retrieved->type());
        }
        
        Commit* retrieved_commit = dynamic_cast<Commit*>(retrieved.get());
        if (!retrieved_commit) {
            throw std::runtime_error("failed to cast retrieved object to Commit");
        }
        
        if (retrieved_commit->tree_hash() != tree_hash) {
            throw std::runtime_error("tree hash mismatch: " + retrieved_commit->tree_hash());
        }
        if (retrieved_commit->parent_hash() != parent_hash) {
            throw std::runtime_error("parent hash mismatch: " + retrieved_commit->parent_hash());
        }
        if (retrieved_commit->author() != author) {
            throw std::runtime_error("author mismatch: " + retrieved_commit->author());
        }
        if (retrieved_commit->committer() != committer) {
            throw std::runtime_error("committer mismatch: " + retrieved_commit->committer());
        }
        if (std::chrono::system_clock::to_time_t(retrieved_commit->timestamp()) != 1624634042) {
            throw std::runtime_error("timestamp mismatch");
        }
        if (retrieved_commit->message() != message) {
            throw std::runtime_error("message mismatch: " + retrieved_commit->message());
        }
    }, passed, total);

    // 5. Staging Area (Index) Tests
    run_test_case("Index Load, Add & Save Roundtrip", []() {
        std::filesystem::path temp_dir = std::filesystem::temp_directory_path() / "cvcs_index_test_repo";
        std::filesystem::create_directories(temp_dir / ".cvcs");
        
        Index index;
        index.add_entry("src/main.cpp", "2fd4e1c67a2d28fced849ee1bb76e7391b93eb12");
        index.add_entry("README.md", "da39a3ee5e6b4b0d3255bfef95601890afd80709");
        index.save(temp_dir);
        
        Index loaded;
        loaded.load(temp_dir);
        
        std::filesystem::remove_all(temp_dir);
        
        const auto& entries = loaded.entries();
        if (entries.size() != 2) {
            throw std::runtime_error("expected 2 index entries, got " + std::to_string(entries.size()));
        }
        
        auto it = entries.begin();
        if (it->first != "README.md" || it->second != "da39a3ee5e6b4b0d3255bfef95601890afd80709") {
            throw std::runtime_error("first entry mismatch (sorting check failed)");
        }
        
        ++it;
        if (it->first != "src/main.cpp" || it->second != "2fd4e1c67a2d28fced849ee1bb76e7391b93eb12") {
            throw std::runtime_error("second entry mismatch");
        }
    }, passed, total);

    run_test_case("Repository Add & Recursive Staging Integration", []() {
        std::filesystem::path repo_root = utils::find_repository_root();
        
        // Create nested temp files in workspace
        std::filesystem::path test_dir = repo_root / "test_stage_dir";
        std::filesystem::create_directories(test_dir / "sub");
        
        utils::write_file(test_dir / "file1.txt", "Content of file 1");
        utils::write_file(test_dir / "sub" / "file2.txt", "Content of file 2");
        
        // Execute add on the directory
        Repository::add(test_dir);
        
        // Load index to verify
        Index index;
        index.load(repo_root);
        
        // Clean up immediately to keep repo clean
        std::filesystem::remove_all(test_dir);
        
        const auto& entries = index.entries();
        
        std::string p1 = "test_stage_dir/file1.txt";
        std::string p2 = "test_stage_dir/sub/file2.txt";
        
        if (entries.find(p1) == entries.end()) {
            throw std::runtime_error("file1.txt not staged");
        }
        if (entries.find(p2) == entries.end()) {
            throw std::runtime_error("file2.txt not staged");
        }
        
        std::string s1 = "blob 17";
        s1.push_back('\0');
        s1 += "Content of file 1";
        std::string hash1 = crypto::sha1(s1);

        std::string s2 = "blob 17";
        s2.push_back('\0');
        s2 += "Content of file 2";
        std::string hash2 = crypto::sha1(s2);
        
        if (entries.at(p1) != hash1) {
            throw std::runtime_error("file1.txt hash mismatch");
        }
        if (entries.at(p2) != hash2) {
            throw std::runtime_error("file2.txt hash mismatch");
        }
        
        // Verify deletion staging:
        Repository::add(repo_root / p1);
        
        Index index_after_del;
        index_after_del.load(repo_root);
        
        // Clean up other staged entry so index is clean
        Repository::add(repo_root / p2);
        
        const auto& entries_final = index_after_del.entries();
        if (entries_final.find(p1) != entries_final.end()) {
            throw std::runtime_error("file1.txt was not removed from index upon staging deletion");
        }
    }, passed, total);

    // 6. Committing History (Commit & Log) Tests
    run_test_case("Repository Commit & DAG History Sandbox Integration", []() {
        auto original_cwd = std::filesystem::current_path();
        auto temp_dir = std::filesystem::temp_directory_path() / "cvcs_commit_integration_test";
        
        if (std::filesystem::exists(temp_dir)) {
            std::filesystem::remove_all(temp_dir);
        }
        std::filesystem::create_directories(temp_dir);
        
        // Enter Sandbox CWD
        std::filesystem::current_path(temp_dir);
        
        try {
            // 1. Init
            Repository::init();
            
            // 2. Stage Files
            utils::write_file("file1.txt", "Hello Sandbox");
            std::filesystem::create_directories("src");
            utils::write_file("src/file2.txt", "Nested Sandbox");
            
            Repository::add("file1.txt");
            Repository::add("src/file2.txt");
            
            // 3. First Commit
            std::string commit1_hash = Repository::commit("Initial sandbox commit");
            if (commit1_hash.size() != 40) {
                throw std::runtime_error("invalid first commit hash: " + commit1_hash);
            }
            
            // Verify HEAD and Ref
            std::string head_commit = Repository::get_head_commit(temp_dir);
            if (head_commit != commit1_hash) {
                throw std::runtime_error("HEAD does not match first commit");
            }
            
            // Verify Commit object
            std::unique_ptr<Object> obj1 = Object::read_from_db(temp_dir, commit1_hash);
            Commit* c1 = dynamic_cast<Commit*>(obj1.get());
            if (!c1) {
                throw std::runtime_error("first commit object corrupted");
            }
            if (!c1->parent_hash().empty()) {
                throw std::runtime_error("first commit should not have a parent");
            }
            if (c1->message() != "Initial sandbox commit") {
                throw std::runtime_error("first commit message mismatch");
            }
            
            // 4. Modify and make Second Commit
            utils::write_file("file1.txt", "Hello Sandbox Modified");
            utils::write_file("file3.txt", "Third File");
            
            Repository::add("file1.txt");
            Repository::add("file3.txt");
            
            std::string commit2_hash = Repository::commit("Second sandbox commit");
            if (commit2_hash.size() != 40) {
                throw std::runtime_error("invalid second commit hash: " + commit2_hash);
            }
            
            // Verify HEAD and Ref updated
            std::string head_commit2 = Repository::get_head_commit(temp_dir);
            if (head_commit2 != commit2_hash) {
                throw std::runtime_error("HEAD does not match second commit");
            }
            
            // Verify Parent Linkage
            std::unique_ptr<Object> obj2 = Object::read_from_db(temp_dir, commit2_hash);
            Commit* c2 = dynamic_cast<Commit*>(obj2.get());
            if (!c2) {
                throw std::runtime_error("second commit object corrupted");
            }
            if (c2->parent_hash() != commit1_hash) {
                throw std::runtime_error("second commit parent is incorrect; expected " + commit1_hash + ", got " + c2->parent_hash());
            }
            if (c2->message() != "Second sandbox commit") {
                throw std::runtime_error("second commit message mismatch");
            }
            
        } catch (...) {
            // Restore CWD and clean up in case of failure
            std::filesystem::current_path(original_cwd);
            std::filesystem::remove_all(temp_dir);
            throw;
        }
        
        // Restore CWD and clean up on success
        std::filesystem::current_path(original_cwd);
        std::filesystem::remove_all(temp_dir);
    }, passed, total);

    // 7. Advanced Features (Diff, Branch, Checkout) Tests
    run_test_case("Myers Diff Algorithmic Correctness", []() {
        std::string content_a = "line1\nline2\nline3";
        std::string content_b = "line1\nline2 modified\nline3\nline4";
        
        std::vector<DiffElement> diffs = compute_diff(content_a, content_b);
        
        if (diffs.size() != 5) {
            throw std::runtime_error("expected 5 diff elements, got " + std::to_string(diffs.size()));
        }
        
        if (diffs[0].type != DiffType::KEEP || diffs[0].line != "line1") {
            throw std::runtime_error("diff index 0 mismatch");
        }
        if (diffs[1].type != DiffType::DELETE || diffs[1].line != "line2") {
            throw std::runtime_error("diff index 1 mismatch");
        }
        if (diffs[2].type != DiffType::INSERT || diffs[2].line != "line2 modified") {
            throw std::runtime_error("diff index 2 mismatch");
        }
        if (diffs[3].type != DiffType::KEEP || diffs[3].line != "line3") {
            throw std::runtime_error("diff index 3 mismatch");
        }
        if (diffs[4].type != DiffType::INSERT || diffs[4].line != "line4") {
            throw std::runtime_error("diff index 4 mismatch");
        }
    }, passed, total);

    run_test_case("Repository Branching & Checkout Sandbox Integration", []() {
        auto original_cwd = std::filesystem::current_path();
        auto temp_dir = std::filesystem::temp_directory_path() / "cvcs_branch_checkout_test";
        
        if (std::filesystem::exists(temp_dir)) {
            std::filesystem::remove_all(temp_dir);
        }
        std::filesystem::create_directories(temp_dir);
        
        // Enter Sandbox CWD
        std::filesystem::current_path(temp_dir);
        
        try {
            // 1. Init
            Repository::init();
            
            // 2. Commit 1 on main
            utils::write_file("file1.txt", "version 1");
            Repository::add("file1.txt");
            std::string commit1 = Repository::commit("C1 on main");
            
            // 3. Create branch 'feature'
            Repository::branch("feature");
            
            // 4. Commit 2 on main
            utils::write_file("file1.txt", "version 2");
            Repository::add("file1.txt");
            std::string commit2 = Repository::commit("C2 on main");
            
            // Verify working copy has version 2
            if (utils::read_file("file1.txt") != "version 2") {
                throw std::runtime_error("file1.txt should have version 2");
            }
            
            // 5. Checkout branch 'feature'
            Repository::checkout("feature");
            
            // Verify file1.txt restored to version 1
            if (utils::read_file("file1.txt") != "version 1") {
                throw std::runtime_error("checkout failed: file1.txt content not restored to version 1");
            }
            
            // 6. Commit 3 on branch 'feature'
            utils::write_file("file2.txt", "feature file");
            Repository::add("file2.txt");
            std::string commit3 = Repository::commit("C3 on feature");
            
            // Verify file2.txt exists
            if (!std::filesystem::exists("file2.txt")) {
                throw std::runtime_error("file2.txt should exist on feature branch");
            }
            
            // 7. Checkout branch 'main'
            Repository::checkout("main");
            
            // Verify file1.txt restored to version 2
            if (utils::read_file("file1.txt") != "version 2") {
                throw std::runtime_error("checkout main failed: file1.txt content not restored to version 2");
            }
            // Verify file2.txt DELETED (untracked on main)
            if (std::filesystem::exists("file2.txt")) {
                throw std::runtime_error("checkout main failed: file2.txt (from feature) was not deleted");
            }
            
            // 8. Checkout branch 'feature' again
            Repository::checkout("feature");
            
            // Verify file2.txt restored
            if (utils::read_file("file2.txt") != "feature file") {
                throw std::runtime_error("checkout feature failed: file2.txt was not restored");
            }
            
        } catch (...) {
            std::filesystem::current_path(original_cwd);
            std::filesystem::remove_all(temp_dir);
            throw;
        }
        
        std::filesystem::current_path(original_cwd);
        std::filesystem::remove_all(temp_dir);
    }, passed, total);

    std::cout << BOLD << "\n--- Test Summary ---\n" << RESET;
    if (passed == total) {
        std::cout << GREEN << "All " << total << " tests passed." << RESET << "\n";
        return true;
    } else {
        std::cout << RED << passed << "/" << total << " tests passed. " 
                  << (total - passed) << " FAILED." << RESET << "\n";
        return false;
    }
}

} // namespace cvcs
