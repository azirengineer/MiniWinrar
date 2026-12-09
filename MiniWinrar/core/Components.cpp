#include "core/Components.h"

#include <string>

namespace mwr
{

/// @brief Adds `brick` unless another brick of the same kind uses its ID or name.
template <typename Brick>
static ErrorCode AddUnique(std::vector<const Brick*>& list, const Brick& brick, const std::string& kind)
{
    for (const Brick* existing : list)
    {
        if (existing->id() == brick.id() || existing->name() == brick.name())
        {
            return SetError(ErrorCode::kInvalidArgument, std::string(kind) + " ID " + std::to_string(brick.id()) +
                                                             " / name '" + std::string(brick.name()) +
                                                             "' is registered twice");
        }
    }
    list.push_back(&brick);
    return ErrorCode::kOk;
}

template <typename Brick>
static const Brick* FindById(const std::vector<const Brick*>& list, std::uint8_t id) noexcept
{
    for (const Brick* brick : list)
    {
        if (brick->id() == id)
        {
            return brick;
        }
    }
    return nullptr;
}

ErrorCode AlgorithmRegistry::Add(const ICompressionCodec& codec)
{
    return AddUnique(compressions_, codec, "Compression");
}

ErrorCode AlgorithmRegistry::Add(const ICipherSuite& suite)
{
    return AddUnique(ciphers_, suite, "Cipher suite");
}

ErrorCode AlgorithmRegistry::Add(const IKeyFactory& factory)
{
    return AddUnique(key_wraps_, factory, "Key wrap");
}

const ICompressionCodec* AlgorithmRegistry::FindCompression(std::uint8_t id) const noexcept
{
    return FindById(compressions_, id);
}

const ICipherSuite* AlgorithmRegistry::FindCipher(std::uint8_t id) const noexcept
{
    return FindById(ciphers_, id);
}

const IKeyFactory* AlgorithmRegistry::FindKeyWrap(std::uint8_t id) const noexcept
{
    return FindById(key_wraps_, id);
}

const ICompressionCodec* AlgorithmRegistry::FindCompression(const std::string& name) const noexcept
{
    for (const ICompressionCodec* codec : compressions_)
    {
        if (codec->name() == name)
        {
            return codec;
        }
    }
    return nullptr;
}

}  // namespace mwr
