#pragma once
#include <stdexcept>
#include <string>

class CafeError : public std::runtime_error {
public:
    explicit CafeError(const std::string& message) : std::runtime_error(message) {}
};

class ValidationError : public CafeError {
public:
    explicit ValidationError(const std::string& message) : CafeError(message) {}
};

class NotFoundError : public CafeError {
public:
    explicit NotFoundError(const std::string& message) : CafeError(message) {}
};

class DuplicateError : public CafeError {
public:
    explicit DuplicateError(const std::string& message) : CafeError(message) {}
};

class RuleViolationError : public CafeError {
public:
    explicit RuleViolationError(const std::string& message) : CafeError(message) {}
};

class AccessDeniedError : public CafeError {
public:
    explicit AccessDeniedError(const std::string& message) : CafeError(message) {}
};

class FileError : public CafeError {
public:
    explicit FileError(const std::string& message) : CafeError(message) {}
};

class IndexError : public CafeError {
public:
    explicit IndexError(const std::string& message) : CafeError(message) {}
};