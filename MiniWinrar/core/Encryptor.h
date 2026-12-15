#pragma once
/// @file Encryptor.h
/// @brief The encryption pipeline (the steps data flows through):
///        entries (metadata + data) -> compression brick -> chunks -> cipher brick -> .mwr
///
/// It only uses interfaces (Components): which file system, compression, cipher and key store is
/// used is decided by the application.
///
/// Terms:
/// - Pipeline: a chain of processing stages where the output of one is the input of the next.
/// - Chunk: a fixed-size piece of the stream (1 MiB by default) that is encrypted and
///   authenticated on its own, so memory use stays small and corruption is detected early.
/// - Pre-order traversal: visit a folder before its content (folder entry first, then children).
///
/// Example:
/// @code
///   Components parts{fs, random, keys, algorithms};
///   EncryptSettings settings{deflate, aes};  // chunk size = kDefaultChunkSize
///   EncryptResult result;
///   ErrorCode rc = EncryptToMwr(parts, settings, L"C:\\docs", L"C:\\docs.mwr", key_id_hex, result);
///   if (rc != ErrorCode::kOk)
///   {
///       std::cerr << LastErrorMessage() << "\n";  // nothing was left behind
///       return rc;
///   }
///   // result.file_count, result.original_size, result.output_size ...
/// @endcode
#include <cstdint>
#include <string>
#include <vector>

#include "core/Components.h"
#include "core/FileFormat.h"
#include "core/Error.h"

namespace mwr
{

/// @brief Which bricks encrypt the data (the key-wrap brick comes from the recipient's key).
///
/// It has a constructor (rather than being an aggregate) so it can also be built in C++11, where a
/// struct with a default member value such as `chunk_size = ...` cannot use `{a, b}` aggregate
/// initialization. `EncryptSettings settings{deflate, aes};` works the same in C++11 and C++14.
struct EncryptSettings
{
    /// @param compression_brick Compresses the entry stream before encryption.
    /// @param cipher_suite      Encrypts and authenticates each chunk.
    /// @param chunk_bytes       Plaintext bytes per chunk (kDefaultChunkSize = 1 MiB).
    EncryptSettings(const ICompressionCodec& compression_brick, const ICipherSuite& cipher_suite,
                    std::uint32_t chunk_bytes = kDefaultChunkSize)
        : compression(compression_brick), cipher(cipher_suite), chunk_size(chunk_bytes)
    {}

    const ICompressionCodec& compression;
    const ICipherSuite& cipher;
    std::uint32_t chunk_size;
};

/// @brief Summary returned to the command line.
struct EncryptResult
{
    std::uint64_t original_size = 0;
    std::uint64_t output_size = 0;
    std::uint64_t chunk_count = 0;
    std::uint32_t file_count = 0;
    std::uint32_t directory_count = 0;
    std::vector<std::string> skipped;  ///< Links / reparse points that were not followed.
    std::string key_id_hex;
};

/// @brief Encrypts a file or a folder into a .mwr file.
///
/// Steps: load the public key -> scan entries -> create a random session key -> wrap it into the
/// header with the public key -> write the header -> compress + encrypt all entries chunk by
/// chunk -> rename.
/// @param[in] parts      File system, random generator, key provider, registry.
/// @param[in] settings   Compression and cipher bricks, chunk size.
/// @param[in] input      File or folder to encrypt.
/// @param[in] output     Path of the .mwr file to create.
/// @param[in] key_id_hex Key ID of a public key in the key store (32 hex characters).
/// @param[out] result    Summary for the command line.
/// @return kOk, or an error. On error nothing is left behind: output is first written to
///         <output>.tmp and only renamed at the end (atomic replace).
/// @note Not named EncryptFile: that name is a windows.h macro (it becomes EncryptFileW).
ErrorCode EncryptToMwr(const Components& parts, const EncryptSettings& settings, const std::wstring& input,
                       const std::wstring& output, const std::string& key_id_hex, EncryptResult& result);

}  // namespace mwr
