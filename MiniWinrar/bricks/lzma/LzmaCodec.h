#pragma once
/// @file LzmaCodec.h
/// @brief Brick "compression" CompressionAlgo 3: LZMA2 with the LZMA SDK (the 7-Zip library).
///
/// Terms:
/// - LZMA (Lempel-Ziv-Markov chain Algorithm): the compression algorithm of 7-Zip and .xz. Like
///   DEFLATE it replaces repeated byte sequences with references to earlier data, but it looks back
///   much further (the "dictionary", here 32 MiB instead of DEFLATE's 32 KiB window) and codes the
///   result with a range coder (an arithmetic coder), so it compresses noticeably better.
/// - LZMA2: a container around LZMA that splits the stream into packets and stores incompressible
///   data uncompressed, so random data grows by almost nothing.
/// - Dictionary size: how far back the compressor may look for a match. The decompressor must
///   allocate a buffer of this size, so the reader refuses more than 256 MiB.
///
/// Stream layout written by this brick (the bytes that go into the encrypted chunks):
/// @code
///   [1 byte LZMA2 property = dictionary size code][LZMA2 packets ...][0x00 end marker]
/// @endcode
///
/// Example:
/// @code
///   lzma::LzmaCodec codec;
///   algorithms.Add(codec);                // header byte CompressionAlgo = 3
///   EncryptSettings settings{codec, aes};
///
///   std::unique_ptr<ICompressor> compressor;
///   ErrorCode rc = codec.CreateCompressor(compressor);  // see core/Compression.h for the loop
/// @endcode
#include "core/Compression.h"

namespace mwr
{
namespace lzma
{

/// @brief ICompressionCodec brick for CompressionAlgo 3: LZMA2 through the LZMA SDK.
///
/// Compression settings: level 5 of 7-Zip ("Normal"), 32 MiB dictionary, one solid stream, the
/// match finder runs on 2 threads. Memory: about 400 MiB to compress, about 33 MiB to decompress.
class LzmaCodec final : public ICompressionCodec
{
public:
    static constexpr std::uint8_t kId = 3;  ///< CompressionAlgo byte.

    /// @name ICompressionCodec (documented in core/Compression.h)
    /// @{
    std::uint8_t id() const noexcept override
    {
        return kId;
    }
    std::string name() const override
    {
        return "lzma";
    }
    std::string description() const override;
    ErrorCode CreateCompressor(std::unique_ptr<ICompressor>& out) const override;
    ErrorCode CreateDecompressor(std::unique_ptr<IDecompressor>& out) const override;
    /// @}
};

}  // namespace lzma
}  // namespace mwr
