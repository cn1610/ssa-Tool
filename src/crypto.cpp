/**
 * [INPUT]: Password strings, raw data buffers for encryption/decryption
 * [OUTPUT]: Encrypted/decrypted data, derived keys, HMAC values, decode keys
 * [POS]: Core cryptographic operations implementation using OpenSSL
 * [DEPS]: OpenSSL libcrypto (EVP, HMAC, RAND, Base64)
 * [PROTOCOL]: Update when modifying crypto algorithms or key formats
 */

#include "crypto.h"
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <openssl/hmac.h>
#include <openssl/err.h>
#include <openssl/bio.h>
#include <openssl/buffer.h>
#include <cstring>
#include <stdexcept>

namespace ssa {
namespace crypto {

// Initialize OpenSSL (modern versions auto-initialize, but good practice)
void initialize() {
    OpenSSL_add_all_algorithms();
    ERR_load_crypto_strings();
}

void cleanup() {
    EVP_cleanup();
    ERR_free_strings();
}

std::vector<uint8_t> generate_random_bytes(size_t length) {
    std::vector<uint8_t> buffer(length);
    if (RAND_bytes(buffer.data(), static_cast<int>(length)) != 1) {
        throw std::runtime_error("Failed to generate random bytes");
    }
    return buffer;
}

std::vector<uint8_t> derive_key(
    const std::string& password,
    const std::vector<uint8_t>& salt,
    int iterations
) {
    std::vector<uint8_t> key(AES_KEY_SIZE);
    
    if (PKCS5_PBKDF2_HMAC(
            password.c_str(),
            static_cast<int>(password.length()),
            salt.data(),
            static_cast<int>(salt.size()),
            iterations,
            EVP_sha256(),
            AES_KEY_SIZE,
            key.data()) != 1) {
        throw std::runtime_error("PBKDF2 key derivation failed");
    }
    
    return key;
}

Result<std::vector<uint8_t>> aes_encrypt(
    const std::vector<uint8_t>& plaintext,
    const std::vector<uint8_t>& key,
    const std::vector<uint8_t>& iv
) {
    if (key.size() != AES_KEY_SIZE || iv.size() != AES_IV_SIZE) {
        return Result<std::vector<uint8_t>>::error(
            ErrorCode::CRYPTO_ERROR, "Invalid key or IV size");
    }
    
    EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
    if (!ctx) {
        return Result<std::vector<uint8_t>>::error(
            ErrorCode::CRYPTO_ERROR, "Failed to create cipher context");
    }
    
    // Output buffer: plaintext + one block for padding
    std::vector<uint8_t> ciphertext(plaintext.size() + AES_IV_SIZE);
    int len = 0;
    int ciphertext_len = 0;
    
    bool success = true;
    
    if (EVP_EncryptInit_ex(ctx, EVP_aes_256_cbc(), nullptr, 
                           key.data(), iv.data()) != 1) {
        success = false;
    }
    
    if (success && EVP_EncryptUpdate(ctx, ciphertext.data(), &len,
                                      plaintext.data(), 
                                      static_cast<int>(plaintext.size())) != 1) {
        success = false;
    }
    ciphertext_len = len;
    
    if (success && EVP_EncryptFinal_ex(ctx, ciphertext.data() + len, &len) != 1) {
        success = false;
    }
    ciphertext_len += len;
    
    EVP_CIPHER_CTX_free(ctx);
    
    if (!success) {
        return Result<std::vector<uint8_t>>::error(
            ErrorCode::CRYPTO_ERROR, "AES encryption failed");
    }
    
    ciphertext.resize(ciphertext_len);
    return Result<std::vector<uint8_t>>::success(std::move(ciphertext));
}

Result<std::vector<uint8_t>> aes_decrypt(
    const std::vector<uint8_t>& ciphertext,
    const std::vector<uint8_t>& key,
    const std::vector<uint8_t>& iv
) {
    if (key.size() != AES_KEY_SIZE || iv.size() != AES_IV_SIZE) {
        return Result<std::vector<uint8_t>>::error(
            ErrorCode::CRYPTO_ERROR, "Invalid key or IV size");
    }
    
    EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
    if (!ctx) {
        return Result<std::vector<uint8_t>>::error(
            ErrorCode::CRYPTO_ERROR, "Failed to create cipher context");
    }
    
    std::vector<uint8_t> plaintext(ciphertext.size());
    int len = 0;
    int plaintext_len = 0;
    
    bool success = true;
    
    if (EVP_DecryptInit_ex(ctx, EVP_aes_256_cbc(), nullptr,
                           key.data(), iv.data()) != 1) {
        success = false;
    }
    
    if (success && EVP_DecryptUpdate(ctx, plaintext.data(), &len,
                                      ciphertext.data(),
                                      static_cast<int>(ciphertext.size())) != 1) {
        success = false;
    }
    plaintext_len = len;
    
    if (success && EVP_DecryptFinal_ex(ctx, plaintext.data() + len, &len) != 1) {
        success = false;
    }
    plaintext_len += len;
    
    EVP_CIPHER_CTX_free(ctx);
    
    if (!success) {
        return Result<std::vector<uint8_t>>::error(
            ErrorCode::CRYPTO_ERROR, "AES decryption failed");
    }
    
    plaintext.resize(plaintext_len);
    return Result<std::vector<uint8_t>>::success(std::move(plaintext));
}

std::vector<uint8_t> compute_hmac(
    const std::vector<uint8_t>& data,
    const std::vector<uint8_t>& key
) {
    std::vector<uint8_t> hmac(HMAC_SIZE);
    unsigned int hmac_len = 0;
    
    HMAC(EVP_sha256(),
         key.data(), static_cast<int>(key.size()),
         data.data(), data.size(),
         hmac.data(), &hmac_len);
    
    hmac.resize(hmac_len);
    return hmac;
}

bool verify_hmac(
    const std::vector<uint8_t>& data,
    const std::vector<uint8_t>& key,
    const std::vector<uint8_t>& expected_hmac
) {
    auto computed = compute_hmac(data, key);
    if (computed.size() != expected_hmac.size()) {
        return false;
    }
    
    // Constant-time comparison to prevent timing attacks
    int diff = 0;
    for (size_t i = 0; i < computed.size(); ++i) {
        diff |= computed[i] ^ expected_hmac[i];
    }
    return diff == 0;
}

std::string base64_encode(const std::vector<uint8_t>& data) {
    BIO* bio = BIO_new(BIO_s_mem());
    BIO* b64 = BIO_new(BIO_f_base64());
    bio = BIO_push(b64, bio);
    
    // Disable newlines
    BIO_set_flags(bio, BIO_FLAGS_BASE64_NO_NL);
    
    BIO_write(bio, data.data(), static_cast<int>(data.size()));
    BIO_flush(bio);
    
    BUF_MEM* buffer;
    BIO_get_mem_ptr(bio, &buffer);
    
    std::string result(buffer->data, buffer->length);
    BIO_free_all(bio);
    
    return result;
}

std::vector<uint8_t> base64_decode(const std::string& encoded) {
    // Calculate max decoded size
    size_t max_decoded_size = (encoded.size() * 3) / 4 + 1;
    std::vector<uint8_t> decoded(max_decoded_size);
    
    BIO* bio = BIO_new_mem_buf(encoded.c_str(), static_cast<int>(encoded.size()));
    BIO* b64 = BIO_new(BIO_f_base64());
    bio = BIO_push(b64, bio);
    
    BIO_set_flags(bio, BIO_FLAGS_BASE64_NO_NL);
    
    int decoded_len = BIO_read(bio, decoded.data(), static_cast<int>(max_decoded_size));
    BIO_free_all(bio);
    
    if (decoded_len < 0) {
        return {};
    }
    
    decoded.resize(decoded_len);
    return decoded;
}

std::string generate_decode_key(
    const std::string& password,
    int64_t expire_timestamp,
    const std::vector<uint8_t>& salt
) {
    // Decode key format (self-contained, no password needed for decryption):
    // [8 bytes: expire_timestamp] [32 bytes: AES key] [16 bytes: salt]
    // Total: 56 bytes, then Base64 encoded
    //
    // This design allows decryption with only the decode_key,
    // as required by the specification.
    
    // Convert timestamp to bytes (big-endian)
    std::vector<uint8_t> timestamp_bytes(8);
    int64_t ts = expire_timestamp;
    for (int i = 7; i >= 0; --i) {
        timestamp_bytes[i] = static_cast<uint8_t>(ts & 0xFF);
        ts >>= 8;
    }
    
    // Derive the AES encryption key from password and salt
    auto aes_key = derive_key(password, salt);
    
    // Combine: timestamp + aes_key + salt
    std::vector<uint8_t> key_data;
    key_data.insert(key_data.end(), timestamp_bytes.begin(), timestamp_bytes.end());
    key_data.insert(key_data.end(), aes_key.begin(), aes_key.end());
    key_data.insert(key_data.end(), salt.begin(), salt.end());
    
    return base64_encode(key_data);
}

Result<std::pair<int64_t, std::vector<uint8_t>>> extract_key_metadata(
    const std::string& decode_key
) {
    auto decoded = base64_decode(decode_key);
    
    // Expected size: 8 (timestamp) + 32 (aes_key) + 16 (salt) = 56 bytes
    if (decoded.size() != 56) {
        return Result<std::pair<int64_t, std::vector<uint8_t>>>::error(
            ErrorCode::INVALID_KEY, "Invalid decode key format");
    }
    
    // Extract timestamp (big-endian)
    int64_t timestamp = 0;
    for (int i = 0; i < 8; ++i) {
        timestamp = (timestamp << 8) | decoded[i];
    }
    
    // Extract salt (last 16 bytes)
    std::vector<uint8_t> salt(decoded.begin() + 40, decoded.end());
    
    return Result<std::pair<int64_t, std::vector<uint8_t>>>::success(
        std::make_pair(timestamp, salt));
}

/**
 * Extract the AES key directly from decode_key
 * This allows decryption with only the decode_key (no password needed)
 */
Result<std::vector<uint8_t>> extract_aes_key(const std::string& decode_key) {
    auto decoded = base64_decode(decode_key);
    
    if (decoded.size() != 56) {
        return Result<std::vector<uint8_t>>::error(
            ErrorCode::INVALID_KEY, "Invalid decode key format");
    }
    
    // AES key is at bytes 8-40
    std::vector<uint8_t> aes_key(decoded.begin() + 8, decoded.begin() + 40);
    
    return Result<std::vector<uint8_t>>::success(std::move(aes_key));
}

Result<DecodeKey> parse_decode_key(
    const std::string& decode_key,
    const std::string& password
) {
    (void)password; // Password not needed with new format
    
    auto decoded = base64_decode(decode_key);
    
    // Expected size: 8 (timestamp) + 32 (aes_key) + 16 (salt) = 56 bytes
    if (decoded.size() != 56) {
        return Result<DecodeKey>::error(
            ErrorCode::INVALID_KEY, "Invalid decode key format");
    }
    
    // Extract timestamp (big-endian)
    int64_t timestamp = 0;
    for (int i = 0; i < 8; ++i) {
        timestamp = (timestamp << 8) | decoded[i];
    }
    
    // Extract AES key directly (bytes 8-40)
    std::vector<uint8_t> aes_key(decoded.begin() + 8, decoded.begin() + 40);
    
    DecodeKey result;
    result.expire_timestamp = timestamp;
    result.key_data = std::move(aes_key);
    
    return Result<DecodeKey>::success(std::move(result));
}

} // namespace crypto
} // namespace ssa
