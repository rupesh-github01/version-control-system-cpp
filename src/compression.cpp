#include "compression.hpp"
#include "exception.hpp"
#include <zlib.h>
#include <cstring>

namespace cvcs::compression {

std::string compress(std::string_view data) {
    z_stream zs;
    std::memset(&zs, 0, sizeof(zs));

    if (deflateInit(&zs, Z_BEST_COMPRESSION) != Z_OK) {
        throw CompressionException("failed to initialize zlib deflate");
    }

    zs.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(data.data()));
    zs.avail_in = static_cast<uInt>(data.size());

    int ret;
    std::string out;
    char outbuffer[32768];

    // Retrieve the compressed bytes blockwise
    do {
        zs.next_out = reinterpret_cast<Bytef*>(outbuffer);
        zs.avail_out = sizeof(outbuffer);

        ret = deflate(&zs, Z_FINISH);

        size_t bytes_written = sizeof(outbuffer) - zs.avail_out;
        if (bytes_written > 0) {
            out.append(outbuffer, bytes_written);
        }
    } while (ret == Z_OK);

    deflateEnd(&zs);

    if (ret != Z_STREAM_END) {
        throw CompressionException("failed to deflate data: zlib error " + std::to_string(ret));
    }

    return out;
}

std::string decompress(std::string_view data) {
    z_stream zs;
    std::memset(&zs, 0, sizeof(zs));

    if (inflateInit(&zs) != Z_OK) {
        throw CompressionException("failed to initialize zlib inflate");
    }

    zs.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(data.data()));
    zs.avail_in = static_cast<uInt>(data.size());

    int ret;
    std::string out;
    char outbuffer[32768];

    // Retrieve the decompressed bytes blockwise
    do {
        zs.next_out = reinterpret_cast<Bytef*>(outbuffer);
        zs.avail_out = sizeof(outbuffer);

        ret = inflate(&zs, Z_NO_FLUSH);

        size_t bytes_written = sizeof(outbuffer) - zs.avail_out;
        if (bytes_written > 0) {
            out.append(outbuffer, bytes_written);
        }
    } while (ret == Z_OK);

    inflateEnd(&zs);

    if (ret != Z_STREAM_END) {
        throw CompressionException("failed to inflate data: zlib error " + std::to_string(ret));
    }

    return out;
}

} // namespace cvcs::compression
