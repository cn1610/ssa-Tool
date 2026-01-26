/**
 * [INPUT]: .ssa file path, decode key
 * [OUTPUT]: Extracted file, backup of original, daemon registration
 * [POS]: File extraction module - decrypts and replaces target files
 * [DEPS]: crypto.h, daemon.h, common.h, filesystem operations
 * [PROTOCOL]: Update this header when modifying extraction logic
 */

#ifndef SSA_EXTRACTOR_H
#define SSA_EXTRACTOR_H

#include "common.h"
#include <string>

namespace ssa {
namespace extractor {

/**
 * Extract configuration options
 */
struct ExtractOptions {
    std::string ssa_file;       // Path to .ssa file
    std::string decode_key;     // Base64-encoded decode key
    bool dry_run;               // If true, only validate without actual extraction
    bool no_daemon;             // If true, skip daemon registration (for testing)
};

/**
 * Extract result information
 */
struct ExtractResult {
    std::string extracted_file;     // Path to extracted (replaced) file
    std::string backup_file;        // Path to backup of original
    int64_t expire_timestamp;       // When the file will be restored
    std::string original_filename;  // Original filename from package
};

/**
 * Extract and deploy a .ssa package
 * 
 * Process:
 * 1. Parse and validate decode key
 * 2. Check expiration
 * 3. Read and parse .ssa file header
 * 4. Verify HMAC
 * 5. Decrypt file content
 * 6. Search for target file in specified path
 * 7. Backup original file
 * 8. Replace with extracted file
 * 9. Register with daemon for expiration handling
 * 
 * @param options Extract configuration
 * @return ExtractResult with paths and info, or error
 */
Result<ExtractResult> extract(const ExtractOptions& options);

/**
 * Parse .ssa file header
 * @param ssa_file Path to .ssa file
 * @return Parsed header or error
 */
Result<SSAHeader> parse_header(const std::string& ssa_file);

/**
 * Search for file with given name in directory (recursive)
 * @param search_path Directory to search
 * @param filename File name to find
 * @return Full path to found file, or empty if not found
 */
Result<std::string> find_target_file(
    const std::string& search_path,
    const std::string& filename
);

/**
 * Create backup of a file
 * @param original_path Path to file to backup
 * @return Path to backup file
 */
Result<std::string> create_backup(const std::string& original_path);

/**
 * Replace target file with new content
 * @param target_path Path to file to replace
 * @param new_content New file content
 * @return Success or error
 */
VoidResult replace_file(
    const std::string& target_path,
    const std::vector<uint8_t>& new_content
);

/**
 * Validate decode key format and expiration
 * @param decode_key Base64-encoded decode key
 * @return Success if valid and not expired
 */
VoidResult validate_decode_key(const std::string& decode_key);

/**
 * Get information from .ssa file without extracting
 * @param ssa_file Path to .ssa file
 * @return Header information including target path and expiration
 */
Result<SSAHeader> get_info(const std::string& ssa_file);

} // namespace extractor
} // namespace ssa

#endif // SSA_EXTRACTOR_H
