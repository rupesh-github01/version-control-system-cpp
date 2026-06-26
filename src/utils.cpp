#include "utils.hpp"
#include "exception.hpp"
#include <fstream>
#include <sstream>
#include <iomanip>
#include <ctime>

namespace cvcs::utils {

std::filesystem::path find_repository_root(const std::filesystem::path& start_path) {
    std::filesystem::path current = std::filesystem::absolute(start_path);
    while (true) {
        if (is_repository_initialized(current)) {
            return current;
        }
        std::filesystem::path parent = current.parent_path();
        if (parent == current) {
            throw RepositoryException("not a cvcs repository (or any of the parent directories): .cvcs");
        }
        current = parent;
    }
}

bool is_repository_initialized(const std::filesystem::path& root_path) {
    return std::filesystem::exists(root_path / ".cvcs") && 
           std::filesystem::is_directory(root_path / ".cvcs");
}

std::string read_file(const std::filesystem::path& path) {
    if (!std::filesystem::exists(path)) {
        throw RepositoryException("file does not exist: " + path.string());
    }
    
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        throw RepositoryException("failed to open file: " + path.string());
    }
    
    std::streamsize size = file.tellg();
    file.seekg(0, std::ios::beg);
    
    std::string buffer(size, '\0');
    if (!file.read(&buffer[0], size)) {
        throw RepositoryException("failed to read file: " + path.string());
    }
    
    return buffer;
}

void write_file(const std::filesystem::path& path, const std::string& content) {
    std::filesystem::path parent = path.parent_path();
    if (!parent.empty() && !std::filesystem::exists(parent)) {
        std::filesystem::create_directories(parent);
    }
    
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    if (!file.is_open()) {
        throw RepositoryException("failed to write file: " + path.string());
    }
    
    file.write(content.data(), content.size());
}

std::string format_timestamp(std::chrono::system_clock::time_point tp) {
    std::time_t time = std::chrono::system_clock::to_time_t(tp);
    std::tm tm_buf{};
#ifdef _WIN32
    localtime_s(&tm_buf, &time);
#else
    localtime_r(&time, &tm_buf);
#endif
    std::ostringstream oss;
    oss << std::put_time(&tm_buf, "%Y-%m-%d %H:%M:%S %z");
    return oss.str();
}

std::chrono::system_clock::time_point current_time() {
    return std::chrono::system_clock::now();
}

} // namespace cvcs::utils
