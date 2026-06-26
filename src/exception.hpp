#pragma once

#include <exception>
#include <string>

namespace cvcs {

class CvcsException : public std::exception {
public:
    explicit CvcsException(std::string message) : message_(std::move(message)) {}
    
    [[nodiscard]] const char* what() const noexcept override {
        return message_.c_str();
    }

private:
    std::string message_;
};

class RepositoryException : public CvcsException {
public:
    using CvcsException::CvcsException;
};

class CryptoException : public CvcsException {
public:
    using CvcsException::CvcsException;
};

class CompressionException : public CvcsException {
public:
    using CvcsException::CvcsException;
};

class ParseException : public CvcsException {
public:
    using CvcsException::CvcsException;
};

} // namespace cvcs
