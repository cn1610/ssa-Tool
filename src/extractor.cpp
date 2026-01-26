/**
 * [INPUT]: .ssa file path, decode key
 * [OUTPUT]: Extracted file, backup path, daemon registration
 * [POS]: File extraction implementation - decrypts and replaces target files
 * [DEPS]: crypto.cpp, daemon.cpp, packer.cpp (for file I/O), filesystem
 * [PROTOCOL]: Update when modifying extraction or replacement logic
 */

#include "extractor.h"
#include "crypto.h"
#include "packer.h"
#include "daemon.h"
#include <fstream>
#include <filesystem>
#include <cstring>
#include <ctime>
#include <iostream>

namespace fs = std::filesystem;

namespace ssa {
namespace extractor {

Result<SSAHeader> parse_header(const std::string& ssa_file) {
    std::ifstream file(ssa_file, std::ios::binary);
    if (!file.is_open()) {
        return Result<SSAHeader>::error(
            ErrorCode::FILE_NOT_FOUND,
            "Cannot open SSA file: " + ssa_file);
    }
    
    SSAHeader header{};
    
    // Read magic
    file.read(header.magic, MAGIC_SIZE);
    if (std::memcmp(header.magic, MAGIC, MAGIC_SIZE) != 0) {
        return Result<SSAHeader>::error(
            ErrorCode::INVALID_MAGIC,
            "Invalid SSA file format");
    }
    
    // Read version
    file.read(reinterpret_cast<char*>(&header.version), sizeof(header.version));
    if ((header.version >> 16) > VERSION_MAJOR) {
        return Result<SSAHeader>::error(
            ErrorCode::VERSION_MISMATCH,
            "SSA file version is newer than this tool");
    }
    
    // Read expire timestamp
    file.read(reinterpret_cast<char*>(&header.expire_timestamp), 
              sizeof(header.expire_timestamp));
    
    // Read target path length
    file.read(reinterpret_cast<char*>(&header.target_path_len), 
              sizeof(header.target_path_len));
    
    // Store position for filename length
    // We'll read the variable-length fields later
    
    return Result<SSAHeader>::success(std::move(header));
}

Result<std::string> find_target_file(
    const std::string& search_path,
    const std::string& filename
) {
    if (!fs::exists(search_path)) {
        return Result<std::string>::error(
            ErrorCode::TARGET_NOT_FOUND,
            "Search path does not exist: " + search_path);
    }
    
    try {
        for (const auto& entry : fs::recursive_directory_iterator(search_path)) {
            if (entry.is_regular_file() && 
                entry.path().filename().string() == filename) {
                return Result<std::string>::success(entry.path().string());
            }
        }
    } catch (const fs::filesystem_error& e) {
        return Result<std::string>::error(
            ErrorCode::PERMISSION_DENIED,
            std::string("Filesystem error: ") + e.what());
    }
    
    return Result<std::string>::error(
        ErrorCode::TARGET_NOT_FOUND,
        "Target file not found: " + filename + " in " + search_path);
}

Result<std::string> create_backup(const std::string& original_path) {
    std::string backup_path = original_path + BACKUP_EXTENSION;
    
    try {
        // If backup already exists, generate unique name
        int counter = 0;
        while (fs::exists(backup_path)) {
            backup_path = original_path + BACKUP_EXTENSION + "." + std::to_string(counter++);
        }
        
        fs::copy_file(original_path, backup_path);
    } catch (const fs::filesystem_error& e) {
        return Result<std::string>::error(
            ErrorCode::BACKUP_FAILED,
            std::string("Failed to create backup: ") + e.what());
    }
    
    return Result<std::string>::success(std::move(backup_path));
}

VoidResult replace_file(
    const std::string& target_path,
    const std::vector<uint8_t>& new_content
) {
    // Preserve original file permissions
    fs::perms original_perms = fs::perms::none;
    try {
        original_perms = fs::status(target_path).permissions();
    } catch (...) {
        // Use default permissions if we can't read
        original_perms = fs::perms::owner_read | fs::perms::owner_write | 
                         fs::perms::group_read | fs::perms::others_read;
    }
    
    // Write new content
    auto result = packer::write_file(target_path, new_content);
    if (!result.ok()) {
        return result;
    }
    
    // Restore permissions
    try {
        fs::permissions(target_path, original_perms);
    } catch (...) {
        // Ignore permission restoration errors
    }
    
    return VoidResult::success(true);
}

VoidResult validate_decode_key(const std::string& decode_key) {
    auto metadata = crypto::extract_key_metadata(decode_key);
    if (!metadata.ok()) {
        return VoidResult::error(metadata.code, metadata.message);
    }
    
    // Check if expired
    if (std::time(nullptr) > metadata.value.first) {
        return VoidResult::error(
            ErrorCode::EXPIRED,
            "The decode key has expired");
    }
    
    return VoidResult::success(true);
}

Result<SSAHeader> get_info(const std::string& ssa_file) {
    return parse_header(ssa_file);
}

Result<ExtractResult> extract(const ExtractOptions& options) {
    // Read entire SSA file
    auto file_result = packer::read_file(options.ssa_file);
    if (!file_result.ok()) {
        return Result<ExtractResult>::error(file_result.code, file_result.message);
    }
    const auto& file_data = file_result.value;
    
    // Parse structure
    size_t pos = 0;
    
    // Magic (4 bytes)
    if (file_data.size() < MAGIC_SIZE || 
        std::memcmp(file_data.data(), MAGIC, MAGIC_SIZE) != 0) {
        return Result<ExtractResult>::error(
            ErrorCode::INVALID_MAGIC,
            "Invalid SSA file format");
    }
    pos += MAGIC_SIZE;
    
    // Version (4 bytes)
    if (file_data.size() < pos + 4) {
        return Result<ExtractResult>::error(ErrorCode::INVALID_MAGIC);
    }
    uint32_t version = 0;
    std::memcpy(&version, &file_data[pos], 4);
    pos += 4;
    
    // Expire timestamp (8 bytes)
    if (file_data.size() < pos + 8) {
        return Result<ExtractResult>::error(ErrorCode::INVALID_MAGIC);
    }
    int64_t file_expire = 0;
    std::memcpy(&file_expire, &file_data[pos], 8);
    pos += 8;
    
    // Target path length (4 bytes)
    if (file_data.size() < pos + 4) {
        return Result<ExtractResult>::error(ErrorCode::INVALID_MAGIC);
    }
    uint32_t target_len = 0;
    std::memcpy(&target_len, &file_data[pos], 4);
    pos += 4;
    
    // Target path
    if (file_data.size() < pos + target_len) {
        return Result<ExtractResult>::error(ErrorCode::INVALID_MAGIC);
    }
    std::string target_path(file_data.begin() + pos, file_data.begin() + pos + target_len);
    pos += target_len;
    
    // Filename length (4 bytes)
    if (file_data.size() < pos + 4) {
        return Result<ExtractResult>::error(ErrorCode::INVALID_MAGIC);
    }
    uint32_t filename_len = 0;
    std::memcpy(&filename_len, &file_data[pos], 4);
    pos += 4;
    
    // Filename
    if (file_data.size() < pos + filename_len) {
        return Result<ExtractResult>::error(ErrorCode::INVALID_MAGIC);
    }
    std::string filename(file_data.begin() + pos, file_data.begin() + pos + filename_len);
    pos += filename_len;
    
    // Salt (16 bytes)
    if (file_data.size() < pos + SALT_SIZE) {
        return Result<ExtractResult>::error(ErrorCode::INVALID_MAGIC);
    }
    std::vector<uint8_t> salt(file_data.begin() + pos, file_data.begin() + pos + SALT_SIZE);
    pos += SALT_SIZE;
    
    // IV (16 bytes)
    if (file_data.size() < pos + AES_IV_SIZE) {
        return Result<ExtractResult>::error(ErrorCode::INVALID_MAGIC);
    }
    std::vector<uint8_t> iv(file_data.begin() + pos, file_data.begin() + pos + AES_IV_SIZE);
    pos += AES_IV_SIZE;
    
    // Encrypted data length (8 bytes)
    if (file_data.size() < pos + 8) {
        return Result<ExtractResult>::error(ErrorCode::INVALID_MAGIC);
    }
    uint64_t data_len = 0;
    std::memcpy(&data_len, &file_data[pos], 8);
    pos += 8;
    
    // Encrypted data
    if (file_data.size() < pos + data_len) {
        return Result<ExtractResult>::error(ErrorCode::INVALID_MAGIC);
    }
    std::vector<uint8_t> ciphertext(file_data.begin() + pos, 
                                     file_data.begin() + pos + data_len);
    pos += data_len;
    
    // HMAC (32 bytes)
    if (file_data.size() < pos + HMAC_SIZE) {
        return Result<ExtractResult>::error(ErrorCode::INVALID_MAGIC);
    }
    std::vector<uint8_t> stored_hmac(file_data.begin() + pos, 
                                      file_data.begin() + pos + HMAC_SIZE);
    
    // Extract key metadata and verify expiration
    auto key_metadata = crypto::extract_key_metadata(options.decode_key);
    if (!key_metadata.ok()) {
        return Result<ExtractResult>::error(key_metadata.code, key_metadata.message);
    }
    
    int64_t key_expire = key_metadata.value.first;
    const auto& key_salt = key_metadata.value.second;
    
    // Verify salt matches (ensures this key was generated for this file)
    if (key_salt != salt) {
        return Result<ExtractResult>::error(
            ErrorCode::INVALID_KEY,
            "Decode key does not match this SSA file");
    }
    
    // Check expiration
    if (std::time(nullptr) > key_expire) {
        return Result<ExtractResult>::error(
            ErrorCode::EXPIRED,
            "The decode key has expired");
    }
    
    // Extract AES key directly from decode_key
    // The decode_key contains the pre-derived AES key, allowing decryption
    // without the original password
    auto aes_key_result = crypto::extract_aes_key(options.decode_key);
    if (!aes_key_result.ok()) {
        return Result<ExtractResult>::error(aes_key_result.code, aes_key_result.message);
    }
    const auto& decryption_key = aes_key_result.value;
    
    // Verify HMAC
    std::vector<uint8_t> hmac_data(file_data.begin(), file_data.begin() + pos);
    if (!crypto::verify_hmac(hmac_data, decryption_key, stored_hmac)) {
        return Result<ExtractResult>::error(
            ErrorCode::HMAC_MISMATCH,
            "File integrity check failed - wrong key or corrupted file");
    }
    
    // Decrypt
    auto decrypt_result = crypto::aes_decrypt(ciphertext, decryption_key, iv);
    if (!decrypt_result.ok()) {
        return Result<ExtractResult>::error(decrypt_result.code, decrypt_result.message);
    }
    const auto& plaintext = decrypt_result.value;
    
    if (options.dry_run) {
        // Just validate, don't actually extract
        ExtractResult result;
        result.original_filename = filename;
        result.expire_timestamp = key_expire;
        return Result<ExtractResult>::success(std::move(result));
    }
    
    // Find target file
    auto find_result = find_target_file(target_path, filename);
    if (!find_result.ok()) {
        return Result<ExtractResult>::error(find_result.code, find_result.message);
    }
    const std::string& target_file = find_result.value;
    
    // Create backup
    auto backup_result = create_backup(target_file);
    if (!backup_result.ok()) {
        return Result<ExtractResult>::error(backup_result.code, backup_result.message);
    }
    const std::string& backup_path = backup_result.value;
    
    // Replace file
    auto replace_result = replace_file(target_file, plaintext);
    if (!replace_result.ok()) {
        // Try to restore backup on failure
        try {
            fs::copy_file(backup_path, target_file, fs::copy_options::overwrite_existing);
        } catch (...) {}
        return Result<ExtractResult>::error(replace_result.code, replace_result.message);
    }
    
    // Register with daemon for automatic restoration
    if (!options.no_daemon) {
        ReplacementState state;
        state.original_path = target_file;
        state.backup_path = backup_path;
        state.expire_timestamp = key_expire;
        state.ssa_filename = packer::get_filename(options.ssa_file);
        
        auto daemon_result = daemon::register_replacement(state);
        if (!daemon_result.ok()) {
            std::cerr << "Warning: Failed to register with daemon: " 
                      << daemon_result.message << std::endl;
            std::cerr << "File will not be automatically restored on expiration." 
                      << std::endl;
        }
    }
    
    ExtractResult result;
    result.extracted_file = target_file;
    result.backup_file = backup_path;
    result.expire_timestamp = key_expire;
    result.original_filename = filename;
    
    return Result<ExtractResult>::success(std::move(result));
}

} // namespace extractor
} // namespace ssa
