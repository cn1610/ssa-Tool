/**
 * [INPUT]: None
 * [OUTPUT]: Common definitions and constants for the SSA tool
 * [POS]: Core header file defining shared constants, structures and utilities
 * [DEPS]: Standard C++ libraries, OpenSSL
 * [PROTOCOL]: Update this header when adding new shared definitions
 */

#ifndef SSA_COMMON_H
#define SSA_COMMON_H

#include <cstdint>
#include <string>
#include <vector>
#include <ctime>

namespace ssa {

// Version info
constexpr uint32_t VERSION_MAJOR = 1;
constexpr uint32_t VERSION_MINOR = 0;
constexpr uint32_t VERSION_PATCH = 0;
constexpr uint32_t VERSION = (VERSION_MAJOR << 16) | (VERSION_MINOR << 8) | VERSION_PATCH;

// Magic number for SSA file format
constexpr char MAGIC[4] = {'S', 'S', 'A', '\0'};
constexpr size_t MAGIC_SIZE = 4;

// Crypto constants
constexpr size_t AES_KEY_SIZE = 32;      // AES-256
constexpr size_t AES_IV_SIZE = 16;       // AES block size
constexpr size_t HMAC_SIZE = 32;         // SHA-256 HMAC
constexpr size_t SALT_SIZE = 16;

// Time constants
constexpr int64_t SECONDS_PER_DAY = 86400;

// File extensions
constexpr const char* SSA_EXTENSION = ".ssa";
constexpr const char* BACKUP_EXTENSION = ".ssa_backup";
constexpr const char* DAEMON_PID_FILE = "/tmp/ssa_daemon.pid";
constexpr const char* DAEMON_STATE_DIR = "/tmp/ssa_state/";

/**
 * SSA file header structure
 * Stored at the beginning of each .ssa file
 */
struct SSAHeader {
    char magic[4];              // "SSA\0"
    uint32_t version;           // File format version
    int64_t expire_timestamp;   // Unix timestamp when the file expires
    uint32_t target_path_len;   // Length of target search path
    uint32_t filename_len;      // Length of original filename
    uint8_t salt[SALT_SIZE];    // Salt for key derivation
    uint8_t iv[AES_IV_SIZE];    // IV for AES encryption
    uint64_t data_len;          // Length of encrypted data
    uint8_t hmac[HMAC_SIZE];    // HMAC for integrity verification
};

/**
 * Decode key structure
 * Contains expire time and derived key
 */
struct DecodeKey {
    int64_t expire_timestamp;
    std::vector<uint8_t> key_data;
    
    bool is_valid() const {
        return !key_data.empty() && expire_timestamp > 0;
    }
    
    bool is_expired() const {
        return std::time(nullptr) > expire_timestamp;
    }
};

/**
 * State info for daemon to track replaced files
 */
struct ReplacementState {
    std::string original_path;      // Path to the replaced file
    std::string backup_path;        // Path to the backup
    int64_t expire_timestamp;       // When to restore
    std::string ssa_filename;       // Original SSA filename for reference
};

/**
 * Error codes
 */
enum class ErrorCode {
    SUCCESS = 0,
    FILE_NOT_FOUND,
    FILE_READ_ERROR,
    FILE_WRITE_ERROR,
    INVALID_MAGIC,
    VERSION_MISMATCH,
    CRYPTO_ERROR,
    KEY_DERIVATION_ERROR,
    HMAC_MISMATCH,
    EXPIRED,
    INVALID_KEY,
    PERMISSION_DENIED,
    DAEMON_ERROR,
    TARGET_NOT_FOUND,
    BACKUP_FAILED,
    UNKNOWN_ERROR
};

/**
 * Convert error code to human-readable string
 */
inline const char* error_to_string(ErrorCode code) {
    switch (code) {
        case ErrorCode::SUCCESS: return "Success";
        case ErrorCode::FILE_NOT_FOUND: return "File not found";
        case ErrorCode::FILE_READ_ERROR: return "Failed to read file";
        case ErrorCode::FILE_WRITE_ERROR: return "Failed to write file";
        case ErrorCode::INVALID_MAGIC: return "Invalid SSA file format";
        case ErrorCode::VERSION_MISMATCH: return "Version mismatch";
        case ErrorCode::CRYPTO_ERROR: return "Cryptographic operation failed";
        case ErrorCode::KEY_DERIVATION_ERROR: return "Key derivation failed";
        case ErrorCode::HMAC_MISMATCH: return "File integrity check failed";
        case ErrorCode::EXPIRED: return "License has expired";
        case ErrorCode::INVALID_KEY: return "Invalid decode key";
        case ErrorCode::PERMISSION_DENIED: return "Permission denied";
        case ErrorCode::DAEMON_ERROR: return "Daemon operation failed";
        case ErrorCode::TARGET_NOT_FOUND: return "Target file not found in search path";
        case ErrorCode::BACKUP_FAILED: return "Backup operation failed";
        default: return "Unknown error";
    }
}

/**
 * Result wrapper template
 */
template<typename T>
struct Result {
    ErrorCode code;
    T value;
    std::string message;
    
    bool ok() const { return code == ErrorCode::SUCCESS; }
    
    static Result success(T val) {
        return {ErrorCode::SUCCESS, std::move(val), ""};
    }
    
    static Result error(ErrorCode c, const std::string& msg = "") {
        return {c, T{}, msg.empty() ? error_to_string(c) : msg};
    }
};

// Specialization for void-like results
using VoidResult = Result<bool>;

} // namespace ssa

#endif // SSA_COMMON_H
