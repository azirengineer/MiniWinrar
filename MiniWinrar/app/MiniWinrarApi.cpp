// MiniWinrarApi.cpp: definitions of MwrEncryptFile / MwrDecryptFile (see app/MiniWinrarApi.h).
// The keys come from app/DefaultKeys.h through an in-memory key provider (DefaultKeyProvider), so
// no key store folder is read or written; everything else is the normal MiniWinrar pipeline.
//
// C++11 syntax only: this file must also build with toolset v120 (Visual Studio 2013), which has no
// constexpr, no noexcept and no thread-safe initialization of function-local statics.
#include "app/MiniWinrarApi.h"

#include <cstdint>
#include <iterator>
#include <memory>
#include <new>
#include <string>
#include <unordered_map>
#include <vector>

#include "app/DefaultKeys.h"
#include "bricks/cng/CngAesCbc.h"
#include "bricks/cng/CngAesCbcHmac.h"
#include "bricks/cng/CngRandom.h"
#include "bricks/cng/CngRsa.h"
#include "bricks/store/StoreCodec.h"
#include "bricks/win32fs/Win32FileSystem.h"
#include "core/Components.h"
#include "core/Crypto.h"
#include "core/Decryptor.h"
#include "core/Encryptor.h"
#include "core/KeyId.h"
#include "core/KeyStore.h"

#include <windows.h>

// The build chooses the compression bricks (MwrCompression.props sets these macros).
// Without the macros (another build system) both bricks are built.
#ifndef MWR_WITH_ZLIB
#define MWR_WITH_ZLIB 1
#endif
#ifndef MWR_WITH_LZMA
#define MWR_WITH_LZMA 1
#endif

#if MWR_WITH_ZLIB
#include "bricks/zlib/DeflateCodec.h"
#endif
#if MWR_WITH_LZMA
#include "bricks/lzma/LzmaCodec.h"
#endif

// ----------------------------------------------------------------------------------- the bricks

/// @brief The bricks used by MwrEncryptFile / MwrDecryptFile. This file has its own set (it does
///        not use app/MwrApi); it is created once and never moved (the registry keeps pointers).
struct MiniWinrarBricks
{
    mwr::win32fs::Win32FileSystem fs;     ///< Files and folders (Win32 API).
    mwr::cng::CngRandom random;           ///< Random numbers (Windows CNG).
    mwr::cng::CngAesCbcHmacSuite aes;     ///< SymAlgo 2: AES-256-CBC + HMAC-SHA256 (default).
    mwr::cng::CngAesCbcSuite aes_no_mac;  ///< SymAlgo 3: AES-256-CBC only (no_mac = true).
    mwr::cng::CngRsaKeyFactory rsa;       ///< KeyWrapAlgo 1: RSA-OAEP-SHA256 keys; reads the PEM texts.
#if MWR_WITH_ZLIB
    mwr::zlib::DeflateCodec deflate;  ///< CompressionAlgo 2: raw DEFLATE (zlib).
#endif
#if MWR_WITH_LZMA
    mwr::lzma::LzmaCodec lzma;  ///< CompressionAlgo 3: LZMA2 (LZMA SDK).
#endif
    mwr::store::StoreCodec store;       ///< CompressionAlgo 0: no compression (decrypt only).
    mwr::AlgorithmRegistry algorithms;  ///< Header ID -> brick.
};

/// @brief Plugs the algorithm bricks into the registry.
static mwr::ErrorCode AssembleMiniWinrarBricks(MiniWinrarBricks& b)
{
    mwr::ErrorCode rc = mwr::ErrorCode::kOk;
#if MWR_WITH_ZLIB
    rc = b.algorithms.Add(b.deflate);
#endif
#if MWR_WITH_LZMA
    if (rc == mwr::ErrorCode::kOk)
    {
        rc = b.algorithms.Add(b.lzma);
    }
#endif
    if (rc == mwr::ErrorCode::kOk)
    {
        rc = b.algorithms.Add(b.store);
    }
    if (rc == mwr::ErrorCode::kOk)
    {
        rc = b.algorithms.Add(b.aes);
    }
    if (rc == mwr::ErrorCode::kOk)
    {
        rc = b.algorithms.Add(b.aes_no_mac);
    }
    if (rc == mwr::ErrorCode::kOk)
    {
        rc = b.algorithms.Add(b.rsa);
    }
    return rc;
}

/// One-time initialization state of the shared bricks. INIT_ONCE_STATIC_INIT is a constant, so
/// these three variables are ready before any code runs (no static initialization order problem).
static INIT_ONCE shared_bricks_once = INIT_ONCE_STATIC_INIT;
static MiniWinrarBricks* shared_bricks = nullptr;  ///< Created once, kept until the program exits.
static mwr::ErrorCode shared_bricks_status = mwr::ErrorCode::kOk;

/// @brief Runs exactly once (called by InitOnceExecuteOnce): creates and assembles the bricks.
static BOOL CALLBACK CreateSharedBricks(PINIT_ONCE, PVOID, PVOID*)
{
    shared_bricks = new (std::nothrow) MiniWinrarBricks();
    if (shared_bricks == nullptr)
    {
        shared_bricks_status = mwr::ErrorCode::kInternalError;
        return TRUE;
    }
    shared_bricks_status = AssembleMiniWinrarBricks(*shared_bricks);
    return TRUE;
}

/// @brief The bricks of this file: created and assembled once, on the first call, and kept until
///        the program exits.
///
/// Thread-safe one-time initialization (works with toolset v120, where a function-local static is
/// NOT initialized thread-safely): InitOnceExecuteOnce (Windows) runs CreateSharedBricks exactly
/// once; other threads that call at the same time wait until it has finished.
static mwr::ErrorCode GetMiniWinrarBricks(const MiniWinrarBricks*& out)
{
    out = nullptr;
    if (!InitOnceExecuteOnce(&shared_bricks_once, CreateSharedBricks, nullptr, nullptr))
    {
        return mwr::SetError(mwr::ErrorCode::kInternalError, "InitOnceExecuteOnce failed");
    }
    if (shared_bricks_status != mwr::ErrorCode::kOk)
    {
        return mwr::SetError(shared_bricks_status, "The algorithm bricks could not be assembled");
    }
    out = shared_bricks;
    return mwr::ErrorCode::kOk;
}

// --------------------------------------------------------------------------------- the keys

/// @brief Checks that a key parsed from DefaultKeys.h has the key ID it is listed under there
///        (catches a key ID that was copied wrongly into kPublicPemDefault / kPrivatePemDefault).
static mwr::ErrorCode CheckDefaultKeyId(const mwr::IPublicKey& key, const std::string& key_id_hex)
{
    if (mwr::ToHex(mwr::ByteView(key.key_id())) != key_id_hex)
    {
        return mwr::SetError(mwr::ErrorCode::kInternalError,
                             "Built-in key " + key_id_hex + " in DefaultKeys.h has a different key ID");
    }
    return mwr::ErrorCode::kOk;
}

/// @brief Key provider over the built-in keys of DefaultKeys.h: keys are parsed from the PEM text
///        in memory each time they are needed, never read from or written to disk.
///
/// The pipeline (EncryptToMwr, DecryptMwrToMemory) only needs an IKeyProvider, so this class can
/// replace the folder key store without any change to the pipeline (dependency injection).
class DefaultKeyProvider : public mwr::IKeyProvider
{
public:
    /// @param factory Reads the PEM texts (the RSA brick).
    explicit DefaultKeyProvider(const mwr::IKeyFactory& factory) : factory_(factory) {}

    /// @brief Parses the public key of the built-in key pair `key_id_hex`.
    mwr::ErrorCode LoadPublic(const std::string& key_id_hex, std::unique_ptr<mwr::IPublicKey>& out) const override
    {
        const std::unordered_map<std::string, DefaultPem>::const_iterator found = kPublicPemDefault.find(key_id_hex);
        if (found == kPublicPemDefault.end())
        {
            return mwr::SetError(mwr::ErrorCode::kNotFound, "No built-in key with key ID " + key_id_hex);
        }
        const DefaultPem& pem = found->second;
        const mwr::ErrorCode rc =
            factory_.PublicFromPem(std::string(reinterpret_cast<const char*>(pem.data), pem.size), out);
        if (rc != mwr::ErrorCode::kOk)
        {
            return rc;
        }
        return CheckDefaultKeyId(*out, key_id_hex);
    }

    /// @brief Parses the private key of the built-in key pair whose key ID is in the archive header.
    mwr::ErrorCode LoadPrivate(const mwr::KeyId& key_id, std::unique_ptr<mwr::IPrivateKey>& out) const override
    {
        const std::string key_id_hex = mwr::ToHex(mwr::ByteView(key_id));
        const std::unordered_map<std::string, DefaultPem>::const_iterator found = kPrivatePemDefault.find(key_id_hex);
        if (found == kPrivatePemDefault.end())
        {
            return mwr::SetError(mwr::ErrorCode::kNotFound,
                                 "The archive was encrypted for key " + key_id_hex + ", which is not a built-in key");
        }
        const DefaultPem& pem = found->second;
        const mwr::ErrorCode rc = factory_.PrivateFromPem(mwr::ByteView(pem.data, pem.size), out);
        if (rc != mwr::ErrorCode::kOk)
        {
            return rc;
        }
        return CheckDefaultKeyId(out->public_key(), key_id_hex);
    }

private:
    const mwr::IKeyFactory& factory_;
};

/// @brief A uniformly random number in [0, count) from the CSPRNG (count > 0).
///
/// Rejection sampling: `value % count` alone would make small results slightly more likely when
/// 2^32 is not a multiple of `count`, so values from the incomplete last block are drawn again.
static mwr::ErrorCode RandomIndex(const mwr::IRandom& random, std::uint32_t count, std::uint32_t& out)
{
    const std::uint32_t limit = 0xFFFFFFFFu - (0xFFFFFFFFu % count);  // a multiple of count
    std::uint32_t value = 0;
    do
    {
        std::uint8_t bytes[4] = {};
        const mwr::ErrorCode rc = random.Fill(mwr::MutableByteView(bytes));
        if (rc != mwr::ErrorCode::kOk)
        {
            return rc;
        }
        value = static_cast<std::uint32_t>(bytes[0]) | (static_cast<std::uint32_t>(bytes[1]) << 8) |
                (static_cast<std::uint32_t>(bytes[2]) << 16) | (static_cast<std::uint32_t>(bytes[3]) << 24);
    }
    while (value >= limit);
    out = value % count;
    return mwr::ErrorCode::kOk;
}

/// @brief Picks a random compression brick that really compresses (not "none", CompressionAlgo 0).
static mwr::ErrorCode PickCompression(const MiniWinrarBricks& b, const mwr::ICompressionCodec*& out)
{
    std::vector<const mwr::ICompressionCodec*> candidates;
    for (const mwr::ICompressionCodec* codec : b.algorithms.compressions())
    {
        if (codec->id() != mwr::store::StoreCodec::kId)
        {
            candidates.push_back(codec);
        }
    }
    if (candidates.empty())
    {
        return mwr::SetError(mwr::ErrorCode::kInternalError, "No compression brick is built in");
    }
    std::uint32_t index = 0;
    const mwr::ErrorCode rc = RandomIndex(b.random, static_cast<std::uint32_t>(candidates.size()), index);
    if (rc != mwr::ErrorCode::kOk)
    {
        return rc;
    }
    out = candidates[index];
    return mwr::ErrorCode::kOk;
}

mwr::ErrorCode MwrEncryptFile(const std::wstring& input, const std::wstring& output, bool no_mac)
{
    if (input.empty())
    {
        return mwr::SetError(mwr::ErrorCode::kInvalidArgument, "MwrEncryptFile needs an input file");
    }
    const MiniWinrarBricks* bricks = nullptr;
    mwr::ErrorCode rc = GetMiniWinrarBricks(bricks);
    if (rc != mwr::ErrorCode::kOk)
    {
        return rc;
    }
    const MiniWinrarBricks& b = *bricks;

    // A folder would make an archive that MwrDecryptFile cannot return as one byte vector.
    mwr::FileMetadata meta;
    rc = b.fs.Stat(input, meta);
    if (rc != mwr::ErrorCode::kOk)
    {
        return rc;
    }
    if (meta.file_type != mwr::FileType::kRegular)
    {
        return mwr::SetError(mwr::ErrorCode::kInvalidArgument,
                             "MwrEncryptFile encrypts one regular file, not a folder or a link");
    }
    const std::wstring target = output.empty() ? input + L".mwr" : output;

    // Random key pair (any entry of kPublicPemDefault) and random compression.
    if (kPublicPemDefault.empty())
    {
        return mwr::SetError(mwr::ErrorCode::kInternalError, "DefaultKeys.h has no public key");
    }
    std::uint32_t key_index = 0;
    rc = RandomIndex(b.random, static_cast<std::uint32_t>(kPublicPemDefault.size()), key_index);
    if (rc != mwr::ErrorCode::kOk)
    {
        return rc;
    }
    const std::string& key_id = std::next(kPublicPemDefault.begin(), key_index)->first;
    const mwr::ICompressionCodec* codec = nullptr;
    rc = PickCompression(b, codec);
    if (rc != mwr::ErrorCode::kOk)
    {
        return rc;
    }

    const DefaultKeyProvider keys(b.rsa);
    const mwr::Components parts{b.fs, b.random, keys, b.algorithms};
    const mwr::ICipherSuite& cipher =
        no_mac ? static_cast<const mwr::ICipherSuite&>(b.aes_no_mac) : static_cast<const mwr::ICipherSuite&>(b.aes);
    const mwr::EncryptSettings settings{*codec, cipher};
    mwr::EncryptResult result;
    return mwr::EncryptToMwr(parts, settings, input, target, key_id, result);
}

mwr::ErrorCode MwrDecryptFile(const std::wstring& mwr_file, std::vector<unsigned char>& content)
{
    content.clear();
    if (mwr_file.empty())
    {
        return mwr::SetError(mwr::ErrorCode::kInvalidArgument, "MwrDecryptFile needs a .mwr file");
    }
    const MiniWinrarBricks* bricks = nullptr;
    const mwr::ErrorCode rc = GetMiniWinrarBricks(bricks);
    if (rc != mwr::ErrorCode::kOk)
    {
        return rc;
    }
    const MiniWinrarBricks& b = *bricks;

    const DefaultKeyProvider keys(b.rsa);
    const mwr::Components parts{b.fs, b.random, keys, b.algorithms};
    mwr::HeaderInfo header;
    return mwr::DecryptMwrToMemory(parts, mwr_file, content, header);
}
