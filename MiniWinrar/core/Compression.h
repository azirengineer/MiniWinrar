#pragma once
/// @file Compression.h
/// @brief Interface "compression": a codec brick compresses the entry stream before encryption
///        and decompresses it after decryption.
///
/// Each codec has the ID stored in the header's CompressionAlgo byte, so the reader picks the
/// matching brick from the AlgorithmRegistry. Bricks: bricks/zlib (DeflateCodec, ID 2),
/// bricks/lzma (LzmaCodec, ID 3) and bricks/store (StoreCodec, ID 0 = no compression).
///
/// Terms:
/// - Codec (coder/decoder): a pair "compress + decompress" for one algorithm.
/// - Streaming: data is processed piece by piece, so files of any size need little memory.
///
/// Example:
/// @code
///   // Compress: Feed() any number of times, then Finish() once.
///   std::unique_ptr<ICompressor> compressor;
///   ErrorCode rc = codec.CreateCompressor(compressor);
///   std::vector<std::uint8_t> packed;
///   rc = compressor->Feed(part1, packed);  // appends to `packed` (maybe nothing yet)
///   rc = compressor->Feed(part2, packed);
///   rc = compressor->Finish(packed);
///
///   // Decompress: loop until all input is consumed and the stream has ended.
///   std::unique_ptr<IDecompressor> decompressor;
///   rc = codec.CreateDecompressor(decompressor);
///   ByteView input(packed);
///   std::uint8_t buffer[4096];
///   while (!input.empty())
///   {
///       std::size_t produced = 0;
///       rc = decompressor->Decompress(input, MutableByteView(buffer), produced);  // input shrinks
///       if (rc != ErrorCode::kOk)
///       {
///           return rc;
///       }
///       // use buffer[0 .. produced)
///   }
///   rc = decompressor->Finish();  // kInvalidData if the stream was truncated
/// @endcode
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "core/Bytes.h"
#include "core/Error.h"

namespace mwr
{

/// @brief Incremental compressor: Feed() any number of times, then Finish() once.
class ICompressor
{
public:
    virtual ~ICompressor() = default;
    /// @brief Compresses more input; produced bytes are APPENDED to `output` (may be none).
    virtual ErrorCode Feed(ByteView input, std::vector<std::uint8_t>& output) = 0;
    /// @brief Flushes everything and ends the stream; Feed() must not be called afterwards.
    virtual ErrorCode Finish(std::vector<std::uint8_t>& output) = 0;
};

/// @brief Incremental decompressor.
class IDecompressor
{
public:
    virtual ~IDecompressor() = default;
    /// @brief Decompresses as much of `input` as fits into `output`.
    /// @param[in,out] input    Compressed bytes; on return it views the bytes NOT consumed yet.
    /// @param[out]    output   Buffer for decompressed bytes.
    /// @param[out]    produced Bytes written to `output` (0 = needs more input, or the stream has ended).
    /// @return kOk, or kInvalidData for corrupt data.
    virtual ErrorCode Decompress(ByteView& input, MutableByteView output, std::size_t& produced) = 0;
    /// @return true once the stream's own end marker was decoded (codecs without one: never).
    virtual bool finished() const noexcept = 0;
    /// @brief Called when no input is left: OK if the stream may end here, else kInvalidData
    ///        ("compressed data is truncated").
    virtual ErrorCode Finish() = 0;
};

/// @brief One compression algorithm (a brick).
class ICompressionCodec
{
public:
    virtual ~ICompressionCodec() = default;
    /// @return Value of the header's CompressionAlgo byte.
    virtual std::uint8_t id() const noexcept = 0;
    /// @return Short name for the command line, e.g. "deflate".
    virtual std::string name() const = 0;
    /// @return Human-readable description, e.g. "raw DEFLATE (zlib 1.3.1)".
    virtual std::string description() const = 0;
    /// @brief Starts compressing a new stream.
    virtual ErrorCode CreateCompressor(std::unique_ptr<ICompressor>& out) const = 0;
    /// @brief Starts decompressing a new stream.
    virtual ErrorCode CreateDecompressor(std::unique_ptr<IDecompressor>& out) const = 0;
};

}  // namespace mwr
