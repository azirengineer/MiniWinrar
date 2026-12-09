#include "bricks/store/StoreCodec.h"

#include <algorithm>

namespace mwr
{
namespace store
{

/// @brief Copies its input to the output.
class StoreCompressor final : public ICompressor
{
public:
    ErrorCode Feed(ByteView input, std::vector<std::uint8_t>& output) override
    {
        output.insert(output.end(), input.begin(), input.end());
        return ErrorCode::kOk;
    }
    ErrorCode Finish(std::vector<std::uint8_t>&) override
    {
        return ErrorCode::kOk;
    }
};

/// @brief Copies as much input as fits into the output.
class StoreDecompressor final : public IDecompressor
{
public:
    ErrorCode Decompress(ByteView& input, MutableByteView output, std::size_t& produced) override
    {
        const std::size_t n = std::min(input.size(), output.size());
        std::copy_n(input.begin(), n, output.begin());
        input = input.subspan(n);
        produced = n;
        return ErrorCode::kOk;
    }
    /// @return Always false: stored data has no end marker.
    bool finished() const noexcept override
    {
        return false;
    }
    /// @brief Stored data may end anywhere (the entry records say how much is expected).
    ErrorCode Finish() override
    {
        return ErrorCode::kOk;
    }
};

ErrorCode StoreCodec::CreateCompressor(std::unique_ptr<ICompressor>& out) const
{
    out.reset(new StoreCompressor());
    return ErrorCode::kOk;
}

ErrorCode StoreCodec::CreateDecompressor(std::unique_ptr<IDecompressor>& out) const
{
    out.reset(new StoreDecompressor());
    return ErrorCode::kOk;
}

}  // namespace store
}  // namespace mwr
