#pragma once
/// @file Components.h
/// @brief The "baseplate" the bricks are plugged into: the algorithm registry and the set of
///        components handed to the pipeline.
///
/// Only the application (app/main.cpp) knows the concrete bricks. It creates them, registers the
/// algorithms and passes everything to the pipeline as interfaces:
/// @code
///   Win32FileSystem fs;  CngRandom random;  DeflateCodec deflate;  ...
///   AlgorithmRegistry algorithms;
///   algorithms.Add(deflate);  algorithms.Add(aes);  algorithms.Add(rsa);
///   Components parts{fs, random, keys, algorithms};
///   EncryptToMwr(parts, settings, input, output, key_id);
/// @endcode
///
/// Looking up a brick by the ID read from a header (Decryptor does this):
/// @code
///   const ICipherSuite* suite = algorithms.FindCipher(header.sym_algo);
///   if (suite == nullptr)
///   {
///       return SetError(ErrorCode::kInvalidData, "Unsupported cipher suite");
///   }
///   const ICompressionCodec* codec = algorithms.FindCompression("deflate");  // by CLI name
/// @endcode
///
/// Terms:
/// - Dependency injection: a function receives the objects it works with (here: as interfaces)
///   instead of creating them itself, so they can be replaced without changing the function.
/// - Composition root: the one place where concrete classes are chosen and connected (main).
/// - Registry: a lookup table "algorithm ID -> brick", filled at start-up.
#include <cstdint>
#include <vector>

#include "core/Compression.h"
#include "core/Crypto.h"
#include "core/FileSystem.h"
#include "core/KeyStore.h"
#include "core/Error.h"

namespace mwr
{

/// @brief Algorithm bricks by their header ID (and by name for the command line).
///
/// The registry only stores pointers: the bricks are owned by the application and must outlive it.
class AlgorithmRegistry
{
public:
    /// @brief Registers a brick. @return kInvalidArgument if its ID or name is already taken.
    ErrorCode Add(const ICompressionCodec& codec);
    ErrorCode Add(const ICipherSuite& suite);
    ErrorCode Add(const IKeyFactory& factory);

    /// @return The brick with this header ID, or nullptr when none is registered.
    const ICompressionCodec* FindCompression(std::uint8_t id) const noexcept;
    const ICipherSuite* FindCipher(std::uint8_t id) const noexcept;
    const IKeyFactory* FindKeyWrap(std::uint8_t id) const noexcept;

    /// @return The compression brick with this command-line name, or nullptr.
    const ICompressionCodec* FindCompression(const std::string& name) const noexcept;

    /// @return Every registered brick of one kind, in registration order (for `MiniWinrar version`).
    const std::vector<const ICompressionCodec*>& compressions() const noexcept
    {
        return compressions_;
    }
    const std::vector<const ICipherSuite*>& ciphers() const noexcept
    {
        return ciphers_;
    }
    const std::vector<const IKeyFactory*>& key_wraps() const noexcept
    {
        return key_wraps_;
    }

private:
    std::vector<const ICompressionCodec*> compressions_;
    std::vector<const ICipherSuite*> ciphers_;
    std::vector<const IKeyFactory*> key_wraps_;
};

/// @brief Everything the pipeline works with, as interfaces (references: owned by the caller).
struct Components
{
    const IFileSystem& fs;
    const IRandom& random;
    const IKeyProvider& keys;
    const AlgorithmRegistry& algorithms;
};

}  // namespace mwr
