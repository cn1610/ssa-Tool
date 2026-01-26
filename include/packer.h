/**
 * [INPUT]: Source file path, password, validity days, target search path
 * [OUTPUT]: Packed .ssa file and decode key
 * [POS]: File packing module - creates encrypted self-extracting archives
 * [DEPS]: crypto.h, common.h, filesystem operations
 * [PROTOCOL]: Update this header when modifying pack file format
 */

#ifndef SSA_PACKER_H
#define SSA_PACKER_H

#include "common.h"
#include <string>

namespace ssa {
namespace packer {

/**
 * Pack configuration options
 */
struct PackOptions {
    std::string source_file;        // Path to file to pack
    std::string password;           // Encryption password
    int validity_days;              // Number of days until expiration
    std::string target_search_path; // Path where to search for replacement target
    std::string output_file;        // Optional: custom output path (default: source.ssa)
};

/**
 * Pack result containing output file and decode key
 */
struct PackResult {
    std::string ssa_file_path;      // Path to generated .ssa file
    std::string decode_key;         // Base64-encoded decode key for recipient
    int64_t expire_timestamp;       // Unix timestamp of expiration
};

/**
 * Create an encrypted .ssa package
 * 
 * Process:
 * 1. Read source file
 * 2. Generate salt and IV
 * 3. Derive encryption key from password
 * 4. Encrypt file content with AES-256-CBC
 * 5. Compute HMAC for integrity
 * 6. Generate decode key with embedded expiration
 * 7. Write .ssa file
 * 
 * @param options Pack configuration
 * @return PackResult with file path and decode key, or error
 */
Result<PackResult> pack(const PackOptions& options);

/**
 * Validate pack options before processing
 * @param options Options to validate
 * @return Error code and message if invalid
 */
VoidResult validate_options(const PackOptions& options);

/**
 * Read file contents into memory
 * @param filepath Path to file
 * @return File contents as byte vector
 */
Result<std::vector<uint8_t>> read_file(const std::string& filepath);

/**
 * Write byte data to file
 * @param filepath Path to file
 * @param data Data to write
 * @return Success or error
 */
VoidResult write_file(const std::string& filepath, const std::vector<uint8_t>& data);

/**
 * Get filename from full path
 * @param filepath Full file path
 * @return Filename component
 */
std::string get_filename(const std::string& filepath);

} // namespace packer
} // namespace ssa

#endif // SSA_PACKER_H
