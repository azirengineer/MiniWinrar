#pragma once
/// @file DeflateCodec.h
/// @brief Brick "compression" CompressionAlgo 2: raw DEFLATE with zlib.
///
/// Terms:
/// - DEFLATE (RFC 1951): the compression algorithm used by ZIP, gzip and PNG.
/// - Raw DEFLATE: the compressed bytes only, without the zlib header/Adler-32 checksum or the gzip
///   header (zlib windowBits = -15). Any DEFLATE decoder (.NET DeflateStream, Python zlib) reads it.
///
/// Example:
/// @code
///   zlib::DeflateCodec codec;
///   algorithms.Add(codec);                // header byte CompressionAlgo = 2
///   EncryptSettings settings{codec, aes};
///
///   std::unique_ptr<ICompressor> compressor;
///   ErrorCode rc = codec.CreateCompressor(compressor);  // see core/Compression.h for the loop
/// @endcode
#include "core/Compression.h"

namespace mwr
{
namespace zlib
{

/// @brief ICompressionCodec brick for CompressionAlgo 2: raw DEFLATE through zlib.
class DeflateCodec final : public ICompressionCodec
{
public:
    static constexpr std::uint8_t kId = 2;  ///< CompressionAlgo byte.

    /// @name ICompressionCodec (documented in core/Compression.h)
    /// @{
    std::uint8_t id() const noexcept override
    {
        return kId;
    }
    std::string name() const override
    {
        return "deflate";
    }
    std::string description() const override;
    ErrorCode CreateCompressor(std::unique_ptr<ICompressor>& out) const override;
    ErrorCode CreateDecompressor(std::unique_ptr<IDecompressor>& out) const override;
    /// @}
};

}  // namespace zlib
}  // namespace mwr
