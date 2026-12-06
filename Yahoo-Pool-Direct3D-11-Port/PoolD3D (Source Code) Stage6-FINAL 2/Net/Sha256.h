// =============================================================================
//  Sha256.h - SHA-256 and HMAC-SHA256 (replaces the Windows CNG/BCrypt calls)
//  Portable, dependency free; verified against the FIPS 180-4 and RFC 4231 test vectors.
//  Wire-compatible with the original: HMAC-SHA256(key = UTF-8 password, message = 32-byte nonce).
// =============================================================================
#pragma once
#include <cstddef>
#include <cstdint>

namespace net {
void Sha256(const uint8_t* data, size_t len, uint8_t out[32]);
void HmacSha256(const uint8_t* key, size_t keyLen, const uint8_t* data, size_t dataLen, uint8_t out[32]);
bool ConstantTimeEqual(const uint8_t* a, const uint8_t* b, size_t n);     // for comparing MACs
} // namespace net
