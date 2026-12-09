#pragma once
/// @file KeyStore.h
/// @brief Interfaces "key store": where keys come from.
///
/// - IKeyProvider: the only thing the pipeline needs (load a public key to encrypt, a private
///   key to decrypt).
/// - IKeyStore: the full key management used by the application (generate, import, export,
///   delete, list).
/// Brick: bricks/folderkeystore (one folder per key, PEM files).
///
/// Terms:
/// - Key pair: a public key (shared, used to encrypt) and a private key (secret, used to decrypt).
/// - Interface segregation: a user depends only on the smallest interface it needs, so the
///   pipeline cannot (and does not need to) delete keys.
///
/// Example:
/// @code
///   // Application: manage keys through IKeyStore.
///   KeyInfo info;
///   ErrorCode rc = store.Generate("alice", info);  // new key pair
///   std::wstring written;
///   rc = store.ExportPublic(info.id, L"C:\\out", written);  // give the .pub.pem to a sender
///
///   std::vector<KeyInfo> keys;
///   rc = store.List(keys);
///
///   // Pipeline: only needs IKeyProvider.
///   std::unique_ptr<IPublicKey> pub;
///   rc = provider.LoadPublic(info.id, pub);  // kNotFound for an unknown ID
/// @endcode
#include <memory>
#include <string>
#include <vector>

#include "core/Crypto.h"
#include "core/KeyId.h"
#include "core/Error.h"

namespace mwr
{

/// @brief One key of the store as shown by `MiniWinrar keys list`.
struct KeyInfo
{
    std::string id;            ///< 32 lowercase hex characters.
    std::string name;          ///< Free-text label.
    std::string algorithm;     ///< e.g. "RSA-3072".
    std::string created;       ///< UTC time, "YYYY-MM-DD HH:MM:SSZ".
    bool has_private = false;  ///< true for an own key pair (can decrypt), false for public-only.
};

/// @brief Key lookup for the pipeline.
class IKeyProvider
{
public:
    virtual ~IKeyProvider() = default;
    /// @brief Loads the public key used to encrypt for `key_id_hex`.
    /// @return kOk, kInvalidArgument for a malformed ID, kNotFound for an unknown one.
    virtual ErrorCode LoadPublic(const std::string& key_id_hex, std::unique_ptr<IPublicKey>& out) const = 0;
    /// @brief Loads the private key whose key ID matches (needed to decrypt).
    /// @return kOk, or kNotFound if the store has no private key for that ID.
    virtual ErrorCode LoadPrivate(const KeyId& key_id, std::unique_ptr<IPrivateKey>& out) const = 0;
};

/// @brief Key management for the application.
class IKeyStore : public IKeyProvider
{
public:
    /// @return Where the keys are kept (shown to the user).
    virtual std::wstring location() const = 0;
    /// @brief Generates a new key pair and stores it.
    virtual ErrorCode Generate(const std::string& name, KeyInfo& out) const = 0;
    /// @brief Adds someone else's public key from a PEM file (encrypt only).
    virtual ErrorCode ImportPublic(const std::wstring& pem_file, const std::string& name, KeyInfo& out) const = 0;
    /// @brief Writes <out_dir>\<keyid>.pub.pem to give to other people.
    /// @param[out] written_path Path of the written file.
    virtual ErrorCode ExportPublic(const std::string& key_id_hex, const std::wstring& out_dir,
                                   std::wstring& written_path) const = 0;
    /// @brief Deletes a key permanently.
    virtual ErrorCode Delete(const std::string& key_id_hex) const = 0;
    /// @brief All keys, sorted by ID.
    virtual ErrorCode List(std::vector<KeyInfo>& out) const = 0;
};

}  // namespace mwr
