/**
 * [INPUT]: Source file, password, validity, target path for SFX creation
 * [OUTPUT]: Self-extracting executable file
 * [POS]: SFX implementation - creates self-contained executables with embedded payload
 * [DEPS]: crypto.cpp, packer.cpp, extractor.cpp, daemon.cpp
 * [PROTOCOL]: Update when modifying SFX file format or extraction logic
 */

#include "sfx.h"
#include "crypto.h"
#include "packer.h"
#include "extractor.h"
#include "daemon.h"
#include <fstream>
#include <filesystem>
#include <cstring>
#include <ctime>
#include <iostream>

#ifdef __linux__
#include <unistd.h>
#include <linux/limits.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#include <sys/syslimits.h>
#endif

namespace fs = std::filesystem;

namespace ssa {
namespace sfx {

std::string get_self_path() {
#ifdef __linux__
    char path[PATH_MAX];
    ssize_t len = readlink("/proc/self/exe", path, sizeof(path) - 1);
    if (len != -1) {
        path[len] = '\0';
        return std::string(path);
    }
#elif defined(__APPLE__)
    char path[PATH_MAX];
    uint32_t size = sizeof(path);
    if (_NSGetExecutablePath(path, &size) == 0) {
        char real_path[PATH_MAX];
        if (realpath(path, real_path)) {
            return std::string(real_path);
        }
        return std::string(path);
    }
#endif
    return "";
}

std::vector<uint8_t> serialize_metadata(const SFXMetadata& metadata) {
    std::vector<uint8_t> data;
    
    // Expire timestamp (8 bytes, little-endian)
    for (int i = 0; i < 8; ++i) {
        data.push_back((metadata.expire_timestamp >> (i * 8)) & 0xFF);
    }
    
    // Target path length (4 bytes) + target path
    uint32_t target_len = static_cast<uint32_t>(metadata.target_search_path.length());
    for (int i = 0; i < 4; ++i) {
        data.push_back((target_len >> (i * 8)) & 0xFF);
    }
    data.insert(data.end(), metadata.target_search_path.begin(), 
                metadata.target_search_path.end());
    
    // Filename length (4 bytes) + filename
    uint32_t filename_len = static_cast<uint32_t>(metadata.original_filename.length());
    for (int i = 0; i < 4; ++i) {
        data.push_back((filename_len >> (i * 8)) & 0xFF);
    }
    data.insert(data.end(), metadata.original_filename.begin(), 
                metadata.original_filename.end());
    
    // Salt (16 bytes)
    data.insert(data.end(), metadata.salt.begin(), metadata.salt.end());
    
    // IV (16 bytes)
    data.insert(data.end(), metadata.iv.begin(), metadata.iv.end());
    
    return data;
}

Result<SFXMetadata> deserialize_metadata(const std::vector<uint8_t>& data) {
    SFXMetadata metadata;
    size_t pos = 0;
    
    // Expire timestamp
    if (data.size() < pos + 8) {
        return Result<SFXMetadata>::error(ErrorCode::INVALID_MAGIC, "Metadata too short");
    }
    metadata.expire_timestamp = 0;
    for (int i = 0; i < 8; ++i) {
        metadata.expire_timestamp |= static_cast<int64_t>(data[pos + i]) << (i * 8);
    }
    pos += 8;
    
    // Target path
    if (data.size() < pos + 4) {
        return Result<SFXMetadata>::error(ErrorCode::INVALID_MAGIC);
    }
    uint32_t target_len = 0;
    for (int i = 0; i < 4; ++i) {
        target_len |= static_cast<uint32_t>(data[pos + i]) << (i * 8);
    }
    pos += 4;
    
    if (data.size() < pos + target_len) {
        return Result<SFXMetadata>::error(ErrorCode::INVALID_MAGIC);
    }
    metadata.target_search_path = std::string(data.begin() + pos, 
                                               data.begin() + pos + target_len);
    pos += target_len;
    
    // Filename
    if (data.size() < pos + 4) {
        return Result<SFXMetadata>::error(ErrorCode::INVALID_MAGIC);
    }
    uint32_t filename_len = 0;
    for (int i = 0; i < 4; ++i) {
        filename_len |= static_cast<uint32_t>(data[pos + i]) << (i * 8);
    }
    pos += 4;
    
    if (data.size() < pos + filename_len) {
        return Result<SFXMetadata>::error(ErrorCode::INVALID_MAGIC);
    }
    metadata.original_filename = std::string(data.begin() + pos, 
                                              data.begin() + pos + filename_len);
    pos += filename_len;
    
    // Salt
    if (data.size() < pos + SALT_SIZE) {
        return Result<SFXMetadata>::error(ErrorCode::INVALID_MAGIC);
    }
    metadata.salt = std::vector<uint8_t>(data.begin() + pos, 
                                          data.begin() + pos + SALT_SIZE);
    pos += SALT_SIZE;
    
    // IV
    if (data.size() < pos + AES_IV_SIZE) {
        return Result<SFXMetadata>::error(ErrorCode::INVALID_MAGIC);
    }
    metadata.iv = std::vector<uint8_t>(data.begin() + pos, 
                                        data.begin() + pos + AES_IV_SIZE);
    
    return Result<SFXMetadata>::success(std::move(metadata));
}

Result<SFXTrailer> read_trailer(const std::string& filepath) {
    std::ifstream file(filepath, std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        return Result<SFXTrailer>::error(ErrorCode::FILE_NOT_FOUND);
    }
    
    auto file_size = file.tellg();
    if (file_size < static_cast<std::streamoff>(SFX_TRAILER_SIZE)) {
        return Result<SFXTrailer>::error(ErrorCode::INVALID_MAGIC, "File too small");
    }
    
    // Read trailer from end
    file.seekg(-static_cast<std::streamoff>(SFX_TRAILER_SIZE), std::ios::end);
    
    SFXTrailer trailer;
    file.read(trailer.magic, 4);
    file.read(reinterpret_cast<char*>(&trailer.version), 4);
    file.read(reinterpret_cast<char*>(&trailer.data_offset), 8);
    file.read(reinterpret_cast<char*>(&trailer.metadata_len), 4);
    
    if (std::memcmp(trailer.magic, SFX_MAGIC, SFX_MAGIC_SIZE) != 0) {
        return Result<SFXTrailer>::error(
            ErrorCode::INVALID_MAGIC, 
            "Not a valid SFX file (magic mismatch)");
    }
    
    return Result<SFXTrailer>::success(std::move(trailer));
}

Result<SFXMetadata> read_metadata(
    const std::string& filepath,
    const SFXTrailer& trailer
) {
    std::ifstream file(filepath, std::ios::binary);
    if (!file.is_open()) {
        return Result<SFXMetadata>::error(ErrorCode::FILE_NOT_FOUND);
    }
    
    // Seek to metadata start
    file.seekg(trailer.data_offset);
    
    // Read metadata
    std::vector<uint8_t> metadata_bytes(trailer.metadata_len);
    file.read(reinterpret_cast<char*>(metadata_bytes.data()), trailer.metadata_len);
    
    return deserialize_metadata(metadata_bytes);
}

Result<PackSFXResult> pack_sfx(const PackSFXOptions& options) {
    // Validate options
    if (!fs::exists(options.source_file)) {
        return Result<PackSFXResult>::error(
            ErrorCode::FILE_NOT_FOUND,
            "Source file not found: " + options.source_file);
    }
    
    if (!fs::exists(options.stub_path)) {
        return Result<PackSFXResult>::error(
            ErrorCode::FILE_NOT_FOUND,
            "Stub executable not found: " + options.stub_path);
    }
    
    if (options.password.empty()) {
        return Result<PackSFXResult>::error(
            ErrorCode::INVALID_KEY, "Password cannot be empty");
    }
    
    if (options.validity_days <= 0) {
        return Result<PackSFXResult>::error(
            ErrorCode::UNKNOWN_ERROR, "Validity days must be positive");
    }
    
    // Read source file
    auto source_result = packer::read_file(options.source_file);
    if (!source_result.ok()) {
        return Result<PackSFXResult>::error(source_result.code, source_result.message);
    }
    const auto& plaintext = source_result.value;
    
    // Read stub executable
    auto stub_result = packer::read_file(options.stub_path);
    if (!stub_result.ok()) {
        return Result<PackSFXResult>::error(stub_result.code, stub_result.message);
    }
    const auto& stub_data = stub_result.value;
    
    // Generate cryptographic materials
    auto salt = crypto::generate_random_bytes(SALT_SIZE);
    auto iv = crypto::generate_random_bytes(AES_IV_SIZE);
    auto key = crypto::derive_key(options.password, salt);
    
    // Calculate expiration
    int64_t expire_timestamp = std::time(nullptr) + 
                                static_cast<int64_t>(options.validity_days) * SECONDS_PER_DAY;
    
    // Encrypt file content
    auto encrypt_result = crypto::aes_encrypt(plaintext, key, iv);
    if (!encrypt_result.ok()) {
        return Result<PackSFXResult>::error(encrypt_result.code, encrypt_result.message);
    }
    const auto& ciphertext = encrypt_result.value;
    
    // Prepare metadata
    SFXMetadata metadata;
    metadata.expire_timestamp = expire_timestamp;
    metadata.target_search_path = options.target_search_path;
    metadata.original_filename = packer::get_filename(options.source_file);
    metadata.salt = salt;
    metadata.iv = iv;
    
    auto metadata_bytes = serialize_metadata(metadata);
    
    // Prepare data for HMAC (metadata + ciphertext)
    std::vector<uint8_t> hmac_data;
    hmac_data.insert(hmac_data.end(), metadata_bytes.begin(), metadata_bytes.end());
    
    // Add encrypted data length
    uint64_t cipher_len = ciphertext.size();
    for (int i = 0; i < 8; ++i) {
        hmac_data.push_back((cipher_len >> (i * 8)) & 0xFF);
    }
    hmac_data.insert(hmac_data.end(), ciphertext.begin(), ciphertext.end());
    
    // Compute HMAC
    auto hmac = crypto::compute_hmac(hmac_data, key);
    
    // Build trailer
    SFXTrailer trailer;
    std::memcpy(trailer.magic, SFX_MAGIC, SFX_MAGIC_SIZE);
    trailer.version = VERSION;
    trailer.data_offset = stub_data.size();
    trailer.metadata_len = static_cast<uint32_t>(metadata_bytes.size());
    
    // Determine output path
    std::string output_path = options.output_file;
    if (output_path.empty()) {
        output_path = options.source_file + ".sfx";
    }
    
    // Write SFX file
    std::ofstream outfile(output_path, std::ios::binary);
    if (!outfile.is_open()) {
        return Result<PackSFXResult>::error(
            ErrorCode::FILE_WRITE_ERROR,
            "Cannot create output file: " + output_path);
    }
    
    // Write stub
    outfile.write(reinterpret_cast<const char*>(stub_data.data()), stub_data.size());
    
    // Write metadata
    outfile.write(reinterpret_cast<const char*>(metadata_bytes.data()), 
                  metadata_bytes.size());
    
    // Write encrypted data length
    outfile.write(reinterpret_cast<const char*>(&cipher_len), 8);
    
    // Write encrypted data
    outfile.write(reinterpret_cast<const char*>(ciphertext.data()), ciphertext.size());
    
    // Write HMAC
    outfile.write(reinterpret_cast<const char*>(hmac.data()), hmac.size());
    
    // Write trailer
    outfile.write(trailer.magic, 4);
    outfile.write(reinterpret_cast<const char*>(&trailer.version), 4);
    outfile.write(reinterpret_cast<const char*>(&trailer.data_offset), 8);
    outfile.write(reinterpret_cast<const char*>(&trailer.metadata_len), 4);
    
    outfile.close();
    
    // Make executable
    try {
        fs::permissions(output_path, 
                        fs::perms::owner_all | 
                        fs::perms::group_read | fs::perms::group_exec |
                        fs::perms::others_read | fs::perms::others_exec);
    } catch (...) {
        // Ignore permission errors
    }
    
    // Generate decode key
    std::string decode_key = crypto::generate_decode_key(
        options.password, expire_timestamp, salt);
    
    // Build result
    PackSFXResult result;
    result.sfx_file_path = output_path;
    result.decode_key = decode_key;
    result.expire_timestamp = expire_timestamp;
    result.total_size = fs::file_size(output_path);
    
    return Result<PackSFXResult>::success(std::move(result));
}

VoidResult extract_self(
    const std::string& decode_key,
    bool dry_run,
    bool no_daemon
) {
    // Get path to self
    std::string self_path = get_self_path();
    if (self_path.empty()) {
        return VoidResult::error(
            ErrorCode::FILE_NOT_FOUND,
            "Cannot determine executable path");
    }
    
    // Read trailer
    auto trailer_result = read_trailer(self_path);
    if (!trailer_result.ok()) {
        return VoidResult::error(trailer_result.code, trailer_result.message);
    }
    const auto& trailer = trailer_result.value;
    
    // Read metadata
    auto metadata_result = read_metadata(self_path, trailer);
    if (!metadata_result.ok()) {
        return VoidResult::error(metadata_result.code, metadata_result.message);
    }
    const auto& metadata = metadata_result.value;
    
    // Extract and validate decode key
    auto key_metadata = crypto::extract_key_metadata(decode_key);
    if (!key_metadata.ok()) {
        return VoidResult::error(key_metadata.code, key_metadata.message);
    }
    
    int64_t key_expire = key_metadata.value.first;
    const auto& key_salt = key_metadata.value.second;
    
    // Verify salt matches
    if (key_salt != metadata.salt) {
        return VoidResult::error(
            ErrorCode::INVALID_KEY,
            "Decode key does not match this package");
    }
    
    // Check expiration
    if (std::time(nullptr) > key_expire) {
        return VoidResult::error(
            ErrorCode::EXPIRED,
            "The decode key has expired");
    }
    
    // Extract AES key
    auto aes_key_result = crypto::extract_aes_key(decode_key);
    if (!aes_key_result.ok()) {
        return VoidResult::error(aes_key_result.code, aes_key_result.message);
    }
    const auto& decryption_key = aes_key_result.value;
    
    // Open self and read encrypted data
    std::ifstream file(self_path, std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        return VoidResult::error(ErrorCode::FILE_NOT_FOUND);
    }
    
    auto file_size = static_cast<size_t>(file.tellg());
    
    // Calculate positions
    size_t metadata_start = trailer.data_offset;
    size_t cipher_len_pos = metadata_start + trailer.metadata_len;
    size_t cipher_start = cipher_len_pos + 8;
    size_t hmac_start = file_size - SFX_TRAILER_SIZE - HMAC_SIZE;
    
    // Read encrypted data length
    file.seekg(cipher_len_pos);
    uint64_t cipher_len = 0;
    file.read(reinterpret_cast<char*>(&cipher_len), 8);
    
    // Read ciphertext
    file.seekg(cipher_start);
    std::vector<uint8_t> ciphertext(cipher_len);
    file.read(reinterpret_cast<char*>(ciphertext.data()), cipher_len);
    
    // Read stored HMAC
    file.seekg(hmac_start);
    std::vector<uint8_t> stored_hmac(HMAC_SIZE);
    file.read(reinterpret_cast<char*>(stored_hmac.data()), HMAC_SIZE);
    
    // Verify HMAC
    auto metadata_bytes = serialize_metadata(metadata);
    std::vector<uint8_t> hmac_data;
    hmac_data.insert(hmac_data.end(), metadata_bytes.begin(), metadata_bytes.end());
    for (int i = 0; i < 8; ++i) {
        hmac_data.push_back((cipher_len >> (i * 8)) & 0xFF);
    }
    hmac_data.insert(hmac_data.end(), ciphertext.begin(), ciphertext.end());
    
    if (!crypto::verify_hmac(hmac_data, decryption_key, stored_hmac)) {
        return VoidResult::error(
            ErrorCode::HMAC_MISMATCH,
            "Integrity check failed - wrong key or corrupted file");
    }
    
    // Decrypt
    auto decrypt_result = crypto::aes_decrypt(ciphertext, decryption_key, metadata.iv);
    if (!decrypt_result.ok()) {
        return VoidResult::error(decrypt_result.code, decrypt_result.message);
    }
    const auto& plaintext = decrypt_result.value;
    
    if (dry_run) {
        return VoidResult::success(true);
    }
    
    // Find target file
    auto find_result = extractor::find_target_file(
        metadata.target_search_path, metadata.original_filename);
    if (!find_result.ok()) {
        return VoidResult::error(find_result.code, find_result.message);
    }
    const std::string& target_file = find_result.value;
    
    // Create backup
    auto backup_result = extractor::create_backup(target_file);
    if (!backup_result.ok()) {
        return VoidResult::error(backup_result.code, backup_result.message);
    }
    const std::string& backup_path = backup_result.value;
    
    // Replace file
    auto replace_result = extractor::replace_file(target_file, plaintext);
    if (!replace_result.ok()) {
        // Try to restore backup on failure
        try {
            fs::copy_file(backup_path, target_file, fs::copy_options::overwrite_existing);
        } catch (...) {}
        return VoidResult::error(replace_result.code, replace_result.message);
    }
    
    // Register with daemon (silently)
    if (!no_daemon) {
        ReplacementState state;
        state.original_path = target_file;
        state.backup_path = backup_path;
        state.expire_timestamp = key_expire;
        state.ssa_filename = packer::get_filename(self_path);
        
        daemon::register_replacement(state);
    }
    
    return VoidResult::success(true);
}

} // namespace sfx
} // namespace ssa
