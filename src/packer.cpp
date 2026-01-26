/**
 * [INPUT]: Source file path, password, validity days, target search path
 * [OUTPUT]: Packed .ssa file and decode key string
 * [POS]: File packing implementation - creates encrypted self-extracting archives
 * [DEPS]: crypto.cpp, common.h, fstream, filesystem
 * [PROTOCOL]: Update when modifying SSA file format
 */

#include "packer.h"
#include "crypto.h"
#include <fstream>
#include <filesystem>
#include <ctime>
#include <cstring>
#include <iostream>

namespace fs = std::filesystem;

namespace ssa {
namespace packer {

std::string get_filename(const std::string& filepath) {
    fs::path p(filepath);
    return p.filename().string();
}

Result<std::vector<uint8_t>> read_file(const std::string& filepath) {
    std::ifstream file(filepath, std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        return Result<std::vector<uint8_t>>::error(
            ErrorCode::FILE_NOT_FOUND, 
            "Cannot open file: " + filepath);
    }
    
    auto size = file.tellg();
    file.seekg(0, std::ios::beg);
    
    std::vector<uint8_t> buffer(size);
    if (!file.read(reinterpret_cast<char*>(buffer.data()), size)) {
        return Result<std::vector<uint8_t>>::error(
            ErrorCode::FILE_READ_ERROR,
            "Failed to read file: " + filepath);
    }
    
    return Result<std::vector<uint8_t>>::success(std::move(buffer));
}

VoidResult write_file(const std::string& filepath, const std::vector<uint8_t>& data) {
    std::ofstream file(filepath, std::ios::binary);
    if (!file.is_open()) {
        return VoidResult::error(
            ErrorCode::FILE_WRITE_ERROR,
            "Cannot create file: " + filepath);
    }
    
    if (!file.write(reinterpret_cast<const char*>(data.data()), data.size())) {
        return VoidResult::error(
            ErrorCode::FILE_WRITE_ERROR,
            "Failed to write file: " + filepath);
    }
    
    return VoidResult::success(true);
}

VoidResult validate_options(const PackOptions& options) {
    // Check source file exists
    if (!fs::exists(options.source_file)) {
        return VoidResult::error(
            ErrorCode::FILE_NOT_FOUND,
            "Source file does not exist: " + options.source_file);
    }
    
    // Check password is not empty
    if (options.password.empty()) {
        return VoidResult::error(
            ErrorCode::INVALID_KEY,
            "Password cannot be empty");
    }
    
    // Check validity days is positive
    if (options.validity_days <= 0) {
        return VoidResult::error(
            ErrorCode::UNKNOWN_ERROR,
            "Validity days must be positive");
    }
    
    // Check target path is not empty
    if (options.target_search_path.empty()) {
        return VoidResult::error(
            ErrorCode::UNKNOWN_ERROR,
            "Target search path cannot be empty");
    }
    
    return VoidResult::success(true);
}

Result<PackResult> pack(const PackOptions& options) {
    // Validate options
    auto validation = validate_options(options);
    if (!validation.ok()) {
        return Result<PackResult>::error(validation.code, validation.message);
    }
    
    // Read source file
    auto file_result = read_file(options.source_file);
    if (!file_result.ok()) {
        return Result<PackResult>::error(file_result.code, file_result.message);
    }
    const auto& plaintext = file_result.value;
    
    // Generate salt and IV
    auto salt = crypto::generate_random_bytes(SALT_SIZE);
    auto iv = crypto::generate_random_bytes(AES_IV_SIZE);
    
    // Derive encryption key
    auto key = crypto::derive_key(options.password, salt);
    
    // Encrypt file content
    auto encrypt_result = crypto::aes_encrypt(plaintext, key, iv);
    if (!encrypt_result.ok()) {
        return Result<PackResult>::error(encrypt_result.code, encrypt_result.message);
    }
    const auto& ciphertext = encrypt_result.value;
    
    // Calculate expiration timestamp
    int64_t expire_timestamp = std::time(nullptr) + 
                                static_cast<int64_t>(options.validity_days) * SECONDS_PER_DAY;
    
    // Get original filename
    std::string filename = get_filename(options.source_file);
    
    // Prepare data for HMAC (everything except the HMAC field itself)
    std::vector<uint8_t> hmac_data;
    
    // Add header fields to HMAC data
    hmac_data.insert(hmac_data.end(), MAGIC, MAGIC + MAGIC_SIZE);
    
    // Version (little-endian)
    uint32_t version = VERSION;
    hmac_data.push_back(version & 0xFF);
    hmac_data.push_back((version >> 8) & 0xFF);
    hmac_data.push_back((version >> 16) & 0xFF);
    hmac_data.push_back((version >> 24) & 0xFF);
    
    // Expire timestamp (little-endian)
    for (int i = 0; i < 8; ++i) {
        hmac_data.push_back((expire_timestamp >> (i * 8)) & 0xFF);
    }
    
    // Target path
    uint32_t target_len = static_cast<uint32_t>(options.target_search_path.length());
    hmac_data.push_back(target_len & 0xFF);
    hmac_data.push_back((target_len >> 8) & 0xFF);
    hmac_data.push_back((target_len >> 16) & 0xFF);
    hmac_data.push_back((target_len >> 24) & 0xFF);
    hmac_data.insert(hmac_data.end(), 
                     options.target_search_path.begin(), 
                     options.target_search_path.end());
    
    // Filename
    uint32_t filename_len = static_cast<uint32_t>(filename.length());
    hmac_data.push_back(filename_len & 0xFF);
    hmac_data.push_back((filename_len >> 8) & 0xFF);
    hmac_data.push_back((filename_len >> 16) & 0xFF);
    hmac_data.push_back((filename_len >> 24) & 0xFF);
    hmac_data.insert(hmac_data.end(), filename.begin(), filename.end());
    
    // Salt and IV
    hmac_data.insert(hmac_data.end(), salt.begin(), salt.end());
    hmac_data.insert(hmac_data.end(), iv.begin(), iv.end());
    
    // Encrypted data length
    uint64_t data_len = ciphertext.size();
    for (int i = 0; i < 8; ++i) {
        hmac_data.push_back((data_len >> (i * 8)) & 0xFF);
    }
    
    // Encrypted data
    hmac_data.insert(hmac_data.end(), ciphertext.begin(), ciphertext.end());
    
    // Compute HMAC
    auto hmac = crypto::compute_hmac(hmac_data, key);
    
    // Build final output file
    std::vector<uint8_t> output;
    output.reserve(hmac_data.size() + HMAC_SIZE);
    output.insert(output.end(), hmac_data.begin(), hmac_data.end());
    output.insert(output.end(), hmac.begin(), hmac.end());
    
    // Determine output path
    std::string output_path = options.output_file;
    if (output_path.empty()) {
        output_path = options.source_file + SSA_EXTENSION;
    }
    
    // Write output file
    auto write_result = write_file(output_path, output);
    if (!write_result.ok()) {
        return Result<PackResult>::error(write_result.code, write_result.message);
    }
    
    // Generate decode key
    std::string decode_key = crypto::generate_decode_key(
        options.password, expire_timestamp, salt);
    
    // Build result
    PackResult result;
    result.ssa_file_path = output_path;
    result.decode_key = decode_key;
    result.expire_timestamp = expire_timestamp;
    
    return Result<PackResult>::success(std::move(result));
}

} // namespace packer
} // namespace ssa
