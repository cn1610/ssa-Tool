/**
 * [INPUT]: Password/key strings, raw data buffers
 * [OUTPUT]: Encrypted/decrypted data, derived keys, HMAC values
 * [POS]: Cryptographic operations module - handles all encryption, key derivation and integrity checks
 * [DEPS]: OpenSSL (libcrypto)
 * [PROTOCOL]: Update this header when modifying crypto algorithms
 */

#ifndef SSA_CRYPTO_H
#define SSA_CRYPTO_H

#include "common.h"
#include <string>
#include <vector>

namespace ssa {
namespace crypto {

/**
 * Initialize OpenSSL library
 * Call once at program start
 */
void initialize();

/**
 * Cleanup OpenSSL resources
 * Call once at program exit
 */
void cleanup();

/**
 * Generate cryptographically secure random bytes
 * @param length Number of bytes to generate
 * @return Vector of random bytes
 */
std::vector<uint8_t> generate_random_bytes(size_t length);

/**
 * Derive AES-256 key from password using PBKDF2
 * @param password User-provided password
 * @param salt Random salt (should be stored with encrypted data)
 * @param iterations PBKDF2 iteration count (default 100000)
 * @return 32-byte derived key
 */
std::vector<uint8_t> derive_key(
    const std::string& password,
    const std::vector<uint8_t>& salt,
    int iterations = 100000
);

/**
 * Encrypt data using AES-256-CBC
 * @param plaintext Data to encrypt
 * @param key 32-byte encryption key
 * @param iv 16-byte initialization vector
 * @return Encrypted data or empty vector on error
 */
Result<std::vector<uint8_t>> aes_encrypt(
    const std::vector<uint8_t>& plaintext,
    const std::vector<uint8_t>& key,
    const std::vector<uint8_t>& iv
);

/**
 * Decrypt data using AES-256-CBC
 * @param ciphertext Data to decrypt
 * @param key 32-byte encryption key
 * @param iv 16-byte initialization vector
 * @return Decrypted data or empty vector on error
 */
Result<std::vector<uint8_t>> aes_decrypt(
    const std::vector<uint8_t>& ciphertext,
    const std::vector<uint8_t>& key,
    const std::vector<uint8_t>& iv
);

/**
 * Compute HMAC-SHA256 for data integrity
 * @param data Data to authenticate
 * @param key HMAC key
 * @return 32-byte HMAC value
 */
std::vector<uint8_t> compute_hmac(
    const std::vector<uint8_t>& data,
    const std::vector<uint8_t>& key
);

/**
 * Verify HMAC-SHA256
 * @param data Original data
 * @param key HMAC key
 * @param expected_hmac Expected HMAC value
 * @return true if HMAC matches
 */
bool verify_hmac(
    const std::vector<uint8_t>& data,
    const std::vector<uint8_t>& key,
    const std::vector<uint8_t>& expected_hmac
);

/**
 * Generate decode key from password and expiration time
 * Format: Base64(expire_timestamp || HMAC(password, expire_timestamp) || salt)
 * @param password Original encryption password
 * @param expire_timestamp Unix timestamp when key expires
 * @param salt Salt used in encryption
 * @return Base64-encoded decode key string
 */
std::string generate_decode_key(
    const std::string& password,
    int64_t expire_timestamp,
    const std::vector<uint8_t>& salt
);

/**
 * Parse and validate decode key
 * @param decode_key Base64-encoded decode key
 * @param password Original password for verification
 * @return DecodeKey structure with parsed information
 */
Result<DecodeKey> parse_decode_key(
    const std::string& decode_key,
    const std::string& password
);

/**
 * Extract expire timestamp and salt from decode key without password verification
 * @param decode_key Base64-encoded decode key
 * @return Tuple of (expire_timestamp, salt) or error
 */
Result<std::pair<int64_t, std::vector<uint8_t>>> extract_key_metadata(
    const std::string& decode_key
);

/**
 * Extract the AES key directly from decode key
 * This allows decryption with only the decode_key (no password needed)
 * @param decode_key Base64-encoded decode key
 * @return 32-byte AES key
 */
Result<std::vector<uint8_t>> extract_aes_key(const std::string& decode_key);

/**
 * Base64 encode
 */
std::string base64_encode(const std::vector<uint8_t>& data);

/**
 * Base64 decode
 */
std::vector<uint8_t> base64_decode(const std::string& encoded);

} // namespace crypto
} // namespace ssa

#endif // SSA_CRYPTO_H
