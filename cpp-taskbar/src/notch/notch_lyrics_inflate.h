#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace gili {

// Decodes standard Base64 (ignoring whitespace) into raw bytes.
std::vector<uint8_t> decode_base64_bytes(const std::string& b64);

// Decompresses an RFC 1950 zlib-wrapped RFC 1951 deflate stream (used by KuGou KRC).
// Returns false on malformed input or if output exceeds max_output_bytes.
bool inflate_zlib_bytes(
    const uint8_t* data,
    size_t size,
    std::vector<uint8_t>& out,
    size_t max_output_bytes = 2 * 1024 * 1024
);

} // namespace gili
