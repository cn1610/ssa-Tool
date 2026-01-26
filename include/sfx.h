/**
 * [INPUT]: Self-executable file path, decode key
 * [OUTPUT]: Extracted and deployed file with daemon registration
 * [POS]: Self-extracting archive module - creates and runs self-contained executables
 * [DEPS]: common.h, crypto.h, extractor.h, daemon.h
 * [PROTOCOL]: Update when modifying SFX file format
 */

#ifndef SSA_SFX_H
#define SSA_SFX_H

#include "common.h"
#include <string>
#include <vector>

namespace ssa {
namespace sfx {

// SFX file format magic (different from SSA)
constexpr char SFX_MAGIC[4] = {'S', 'F', 'X', '\0'};
constexpr size_t SFX_MAGIC_SIZE = 4;

// Trailer size: magic(4) + version(4) + data_offset(8) + metadata_len(4) = 20 bytes
constexpr size_t SFX_TRAILER_SIZE = 20;

/**
 * SFX Trailer structure (at the end of executable)
 * This allows the stub to find the embedded data
 */
struct SFXTrailer {
    char magic[4];          // "SFX\0"
    uint32_t version;       // SFX format version
    uint64_t data_offset;   // Offset from file start to payload
    uint32_t metadata_len;  // Length of metadata section
};

/**
 * SFX Metadata (stored after stub, before encrypted data)
 */
struct SFXMetadata {
    int64_t expire_timestamp;       // Expiration time
    std::string target_search_path; // Where to search for target file
    std::string original_filename;  // Original filename
    std::vector<uint8_t> salt;      // Encryption salt
    std::vector<uint8_t> iv;        // Encryption IV
};

/**
 * Options for creating SFX package
 */
struct PackSFXOptions {
    std::string source_file;        // File to pack
    std::string password;           // Encryption password
    int validity_days;              // Validity period
    std::string target_search_path; // Target search path
    std::string output_file;        // Output SFX file path
    std::string stub_path;          // Path to stub executable
};

/**
 * Result of SFX packing
 */
struct PackSFXResult {
    std::string sfx_file_path;      // Path to generated SFX file
    std::string decode_key;         // Decode key for extraction
    int64_t expire_timestamp;       // Expiration timestamp
    size_t total_size;              // Total file size
};

/**
 * Create a self-extracting executable
 * 
 * File structure:
 * [Stub executable] [Metadata] [Encrypted data] [HMAC] [Trailer]
 * 
 * @param options Pack configuration
 * @return PackSFXResult with file path and decode key
 */
Result<PackSFXResult> pack_sfx(const PackSFXOptions& options);

/**
 * Extract payload from self (called by stub)
 * Reads embedded data from the running executable
 * 
 * @param decode_key Decode key for decryption
 * @param dry_run If true, only validate
 * @param no_daemon If true, skip daemon registration
 * @return Success or error
 */
VoidResult extract_self(
    const std::string& decode_key,
    bool dry_run = false,
    bool no_daemon = false
);

/**
 * Get the path to the currently running executable
 * @return Executable path
 */
std::string get_self_path();

/**
 * Read SFX trailer from file
 * @param filepath Path to SFX file
 * @return Trailer data or error
 */
Result<SFXTrailer> read_trailer(const std::string& filepath);

/**
 * Read SFX metadata from file
 * @param filepath Path to SFX file
 * @param trailer Previously read trailer
 * @return Metadata or error
 */
Result<SFXMetadata> read_metadata(
    const std::string& filepath,
    const SFXTrailer& trailer
);

/**
 * Serialize metadata to bytes
 */
std::vector<uint8_t> serialize_metadata(const SFXMetadata& metadata);

/**
 * Deserialize metadata from bytes
 */
Result<SFXMetadata> deserialize_metadata(const std::vector<uint8_t>& data);

} // namespace sfx
} // namespace ssa

#endif // SSA_SFX_H
