#pragma once
/// @file StoreCodec.h
/// @brief Brick "compression" CompressionAlgo 0: store the data unchanged (no compression).
///
/// Useful for data that is already compressed (JPEG, MP4, ZIP), and as the simplest example of a
/// brick: it needs nothing but the core.
///
/// Example:
/// @code
///   store::StoreCodec codec;
///   algorithms.Add(codec);              // header byte CompressionAlgo = 0
///   EncryptSettings settings{codec, aes};  // encrypt without compressing
/// @endcode
#include "core/Compression.h"

namespace mwr
{
namespace store
{

/// @brief ICompressionCodec brick for CompressionAlgo 0: copies bytes unchanged.
class StoreCodec final : public ICompressionCodec
{
public:
    static constexpr std::uint8_t kId = 0;  ///< CompressionAlgo byte.

    /// @name ICompressionCodec (documented in core/Compression.h)
    /// @{
    std::uint8_t id() const noexcept override
    {
        return kId;
    }
    std::string name() const override
    {
        return "none";
    }
    std::string description() const override
    {
        return "none (data stored as is)";
    }
    ErrorCode CreateCompressor(std::unique_ptr<ICompressor>& out) const override;
    ErrorCode CreateDecompressor(std::unique_ptr<IDecompressor>& out) const override;
    /// @}
};

}  // namespace store
}  // namespace mwr
