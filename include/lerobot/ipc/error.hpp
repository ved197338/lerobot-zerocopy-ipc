#pragma once

#include <stdexcept>
#include <string>
#include <cerrno>
#include <cstring>

namespace lerobot::ipc {

enum class ErrorCode {
    SUCCESS = 0,
    SHM_OPEN_FAILED,
    FTRUNCATE_FAILED,
    MMAP_FAILED,
    MUNMAP_FAILED,
    SHM_UNLINK_FAILED,
    INVALID_MAGIC,
    VERSION_MISMATCH,
    BUFFER_FULL,
    BUFFER_EMPTY,
    TIMEOUT,
    SLOT_LOCKED,
    ROBUST_MUTEX_INCONSISTENT,
    ALREADY_INITIALIZED,
    NOT_INITIALIZED,
    INVALID_ARGUMENT
};

class IPCException : public std::runtime_error {
public:
    IPCException(ErrorCode code, const std::string& message)
        : std::runtime_error(format_message(code, message)), code_(code) {}

    IPCException(ErrorCode code, const std::string& message, int sys_errno)
        : std::runtime_error(format_message(code, message + " (errno " + std::to_string(sys_errno) + ": " + std::strerror(sys_errno) + ")")), code_(code), sys_errno_(sys_errno) {}

    ErrorCode code() const noexcept { return code_; }
    int sys_errno() const noexcept { return sys_errno_; }

private:
    ErrorCode code_;
    int sys_errno_{0};

    static std::string format_message(ErrorCode code, const std::string& message) {
        return "[LeRobot IPC Error " + std::to_string(static_cast<int>(code)) + "] " + message;
    }
};

class SharedMemoryException : public IPCException {
public:
    using IPCException::IPCException;
};

class LockFreeBufferException : public IPCException {
public:
    using IPCException::IPCException;
};

class TimeoutException : public IPCException {
public:
    TimeoutException(const std::string& msg)
        : IPCException(ErrorCode::TIMEOUT, msg) {}
};

} // namespace lerobot::ipc
