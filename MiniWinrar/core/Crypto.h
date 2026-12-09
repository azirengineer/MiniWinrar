#pragma once
/// @file Crypto.h
/// @brief Interfaces "crypto": random numbers, the chunk cipher suite and the key-wrap keys.
///
/// The pipeline never names an algorithm or a crypto library. It asks:
/// - IRandom        for unpredictable bytes (session keys, staging folder names);
/// - ICipherSuite   for a chunk cipher built from a session key (header byte SymAlgo);
/// - IPublicKey     to wrap (encrypt) the session key into the header (header byte KeyWrapAlgo);
/// - IPrivateKey    to unwrap it again;
/// - IKeyFactory    to create and read keys (used by the key store).
/// Bricks: bricks/cng (Windows CNG: AES-256-CBC + HMAC-SHA256, RSA-OAEP-SHA256).
///
/// Terms:
/// - Session key: a random key created for ONE file only.
/// - Hybrid encryption: data is encrypted with a fast symmetric key; that key is encrypted
///   ("wrapped") with the recipient's public key. Only the matching private key can unwrap it.
/// - IV (initialization vector): a random value that makes equal plaintexts encrypt differently.
/// - Tag / MAC (message authentication code): a keyed checksum; without the key nobody can forge
///   it, so any modification of the data is detected.
/// - AEAD-like chunk: each chunk is encrypted AND authenticated; the header, the chunk index and
///   the "last chunk" flag are authenticated too, so reordering and truncation are detected.
///
/// Example (encrypt one chunk for a recipient, then decrypt it again):
/// @code
///   // 1. Random session key for this file.
///   SecretBytes session_key(suite.session_key_size());
///   ErrorCode rc = random.Fill(session_key.mutable_view());
///
///   // 2. Wrap it with the recipient's public key (this goes into the header).
///   std::vector<std::uint8_t> wrapped;
///   rc = public_key->Wrap(session_key.view(), wrapped);
///
///   // 3. Create the chunk cipher; `header` is authenticated together with every chunk.
///   std::unique_ptr<IChunkCipher> cipher;
///   rc = suite.CreateCipher(session_key.view(), header, cipher);
///
///   // 4. Seal chunk 0 (it is also the last one).
///   SealedChunk sealed;
///   rc = cipher->Seal(0, true, plaintext, sealed);
///
///   // Reader side: unwrap with the private key, then Open() verifies the tag before decrypting.
///   SecretBytes recovered;
///   rc = private_key->Unwrap(wrapped, recovered);
///   std::vector<std::uint8_t> opened;
///   rc = cipher->Open(0, true, sealed, opened);  // kAuthFailure when modified or reordered
/// @endcode
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "core/Bytes.h"
#include "core/KeyId.h"
#include "core/Error.h"

namespace mwr
{

/// @brief Cryptographically secure random number generator (CSPRNG).
class IRandom
{
public:
    virtual ~IRandom() = default;
    /// @brief Fills `out` with unpredictable bytes.
    virtual ErrorCode Fill(MutableByteView out) const = 0;
};

/// @brief One encrypted chunk as stored in the file (after its 4-byte length).
struct SealedChunk
{
    std::vector<std::uint8_t> iv;          ///< ICipherSuite::iv_size() bytes.
    std::vector<std::uint8_t> ciphertext;  ///< Encrypted data.
    std::vector<std::uint8_t> tag;         ///< ICipherSuite::tag_size() bytes.
};

/// @brief Encrypts/decrypts and authenticates one chunk at a time, for ONE session key.
class IChunkCipher
{
public:
    virtual ~IChunkCipher() = default;
    /// @brief Encrypts one chunk.
    /// @param[in]     index     Position of the chunk in the file (0, 1, 2...).
    /// @param[in]     is_final  true only for the last chunk.
    /// @param[in]     plaintext Chunk data (up to the chunk size).
    /// @param[in,out] out       Receives IV, ciphertext and tag (buffers are reused).
    virtual ErrorCode Seal(std::uint64_t index, bool is_final, ByteView plaintext, SealedChunk& out) = 0;
    /// @brief Verifies the tag first, then decrypts one chunk.
    /// @return kOk, kAuthFailure if the tag does not match, kInvalidData for malformed data.
    virtual ErrorCode Open(std::uint64_t index, bool is_final, const SealedChunk& chunk,
                           std::vector<std::uint8_t>& plaintext) const = 0;
};

/// @brief One symmetric chunk algorithm (a brick), selected by the header byte SymAlgo.
class ICipherSuite
{
public:
    virtual ~ICipherSuite() = default;
    /// @return Value of the header's SymAlgo byte.
    virtual std::uint8_t id() const noexcept = 0;
    /// @return Short name, e.g. "aes256cbc-hmac".
    virtual std::string name() const = 0;
    /// @return Human-readable description, e.g. "AES-256-CBC + HMAC-SHA256".
    virtual std::string description() const = 0;
    /// @return Size of the random session key this suite needs.
    virtual std::size_t session_key_size() const noexcept = 0;
    virtual std::size_t iv_size() const noexcept = 0;
    virtual std::size_t tag_size() const noexcept = 0;
    /// @return true when chunks of `chunk_size` plaintext bytes can be used (e.g. a multiple of 16).
    virtual bool IsValidChunkSize(std::uint32_t chunk_size) const noexcept = 0;
    /// @return true when `size` is a possible ciphertext length for chunks of `chunk_size` bytes.
    virtual bool IsValidCiphertextSize(std::uint32_t size, std::uint32_t chunk_size) const noexcept = 0;
    /// @brief Creates the chunk cipher for one file.
    /// @param[in] session_key session_key_size() random bytes.
    /// @param[in] header      Exact header bytes; authenticated with every chunk.
    /// @param[out] out         The chunk cipher.
    virtual ErrorCode CreateCipher(ByteView session_key, ByteView header, std::unique_ptr<IChunkCipher>& out) const = 0;
};

/// @brief A public key: wraps session keys for its owner.
class IPublicKey
{
public:
    virtual ~IPublicKey() = default;
    /// @return Value of the header's KeyWrapAlgo byte.
    virtual std::uint8_t wrap_algorithm() const noexcept = 0;
    /// @return Fingerprint stored in the header.
    virtual const KeyId& key_id() const noexcept = 0;
    /// @return e.g. "RSA-3072".
    virtual std::string description() const = 0;
    /// @brief The key as PEM text, to store or to give to other people.
    virtual ErrorCode ToPem(std::string& out) const = 0;
    /// @brief Encrypts a small secret (the session key).
    /// @param[out] wrapped The encrypted secret (stored in the header).
    virtual ErrorCode Wrap(ByteView secret, std::vector<std::uint8_t>& wrapped) const = 0;
};

/// @brief A private key (key pair): unwraps session keys. Never leaves the key store.
class IPrivateKey
{
public:
    virtual ~IPrivateKey() = default;
    /// @return The public half (key ID, export).
    virtual const IPublicKey& public_key() const noexcept = 0;
    /// @brief The private key as PEM text (secret: wiped when `out` is destroyed).
    virtual ErrorCode ToPem(SecretBytes& out) const = 0;
    /// @brief Decrypts a wrapped session key.
    /// @param[out] secret The session key.
    /// @return kOk, or kAuthFailure (wrong key or modified header).
    virtual ErrorCode Unwrap(ByteView wrapped, SecretBytes& secret) const = 0;
};

/// @brief Creates and reads keys of one key-wrap algorithm (a brick).
class IKeyFactory
{
public:
    virtual ~IKeyFactory() = default;
    /// @return Value of the header's KeyWrapAlgo byte.
    virtual std::uint8_t id() const noexcept = 0;
    /// @return Short name, e.g. "rsa-oaep-sha256".
    virtual std::string name() const = 0;
    /// @return Human-readable description, e.g. "RSA-OAEP-SHA256 (RSA-3072 keys)".
    virtual std::string description() const = 0;
    /// @brief Generates a new random key pair.
    virtual ErrorCode Generate(std::unique_ptr<IPrivateKey>& out) const = 0;
    /// @brief Reads a PEM public key; kInvalidData for private keys or other algorithms.
    virtual ErrorCode PublicFromPem(const std::string& pem, std::unique_ptr<IPublicKey>& out) const = 0;
    /// @brief Reads a PEM private key. The text is passed as bytes (e.g. SecretBytes::view()), so the
    ///        secret is never copied into an std::string that would not be wiped.
    virtual ErrorCode PrivateFromPem(ByteView pem, std::unique_ptr<IPrivateKey>& out) const = 0;
    /// @brief Rules for importing someone else's public key (e.g. minimum key size).
    virtual ErrorCode CheckImport(const IPublicKey& key) const = 0;
};

}  // namespace mwr
