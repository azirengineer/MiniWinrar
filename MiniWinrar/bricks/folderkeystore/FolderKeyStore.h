#pragma once
/// @file FolderKeyStore.h
/// @brief Brick "key store": one folder per key, holding key pairs (own keys) and public keys of
///        other people (imported, encrypt-only).
///
/// Layout:  <root>\<keyid>\public.pem    PEM public key  (always present)
///          <root>\<keyid>\private.pem   PEM private key (only for own key pairs)
///          <root>\<keyid>\key.info      text "key=value" lines (id, name, algorithm, created, kind)
///
/// Depends only on core: files go through IFileSystem, keys are read and created by IKeyFactory.
/// So the same brick works with another file system or another key algorithm.
///
/// Example:
/// @code
///   win32fs::Win32FileSystem fs;
///   cng::CngRsaKeyFactory rsa;
///   std::unique_ptr<folderkeystore::FolderKeyStore> store;
///   ErrorCode rc = folderkeystore::FolderKeyStore::Open(L"C:\\Users\\me\\.mwr\\keys", fs, rsa, store);
///
///   KeyInfo info;
///   rc = store->Generate("alice", info);                          // creates <root>\<keyid>\...
///   rc = store->ImportPublic(L"C:\\bob.pub.pem", "bob", info);    // encrypt-only key
///
///   Components parts{fs, random, *store, algorithms};  // the store is the IKeyProvider
/// @endcode
#include <memory>

#include "core/FileSystem.h"
#include "core/KeyStore.h"

namespace mwr
{
namespace folderkeystore
{

/// @brief IKeyStore brick: keys kept as PEM files, one folder per key ID.
class FolderKeyStore final : public IKeyStore
{
public:
    /// @brief Opens a key store; the directory is created only when a key is written.
    /// @param[in] root    Key store directory (made absolute with fs.FullPath).
    /// @param[in] fs      File system brick (must outlive the store).
    /// @param[in] factory Key algorithm brick (must outlive the store).
    /// @param[out] out    The opened store.
    static ErrorCode Open(const std::wstring& root, const IFileSystem& fs, const IKeyFactory& factory,
                          std::unique_ptr<FolderKeyStore>& out);

    /// @name IKeyStore (documented in core/KeyStore.h)
    /// @{
    std::wstring location() const override
    {
        return root_;
    }
    ErrorCode LoadPublic(const std::string& key_id_hex, std::unique_ptr<IPublicKey>& out) const override;
    /// @return kOk, kNotFound if there is no private key for that ID, or kInvalidData if the
    ///         stored key does not belong to that ID.
    ErrorCode LoadPrivate(const KeyId& key_id, std::unique_ptr<IPrivateKey>& out) const override;
    ErrorCode Generate(const std::string& name, KeyInfo& out) const override;
    /// @return kOk, or an error for private keys, keys the factory rejects (CheckImport) or a key
    ///         that is already in the store.
    ErrorCode ImportPublic(const std::wstring& pem_file, const std::string& name, KeyInfo& out) const override;
    ErrorCode ExportPublic(const std::string& key_id_hex, const std::wstring& out_dir,
                           std::wstring& written_path) const override;
    ErrorCode Delete(const std::string& key_id_hex) const override;
    /// @brief All keys, sorted by ID. Fails if a public.pem does not match its folder name.
    ErrorCode List(std::vector<KeyInfo>& out) const override;
    /// @}

private:
    FolderKeyStore(std::wstring root, const IFileSystem& fs, const IKeyFactory& factory)
        : root_(std::move(root)), fs_(&fs), factory_(&factory)
    {}

    /// @brief Folder of an existing key: validates the ID, checks the folder exists.
    ErrorCode KeyDir(const std::string& key_id_hex, std::wstring& out) const;
    /// @brief Writes the files of a new key folder; on any failure the folder is removed again.
    ErrorCode WriteKeyFolder(const std::wstring& dir, const std::string& public_pem, const SecretBytes* private_pem,
                             const std::string& info) const;
    /// @brief Reads a small text file (PEM, key.info).
    ErrorCode ReadText(const std::wstring& path, std::string& out) const;

    std::wstring root_;
    const IFileSystem* fs_;  ///< Not owned; must outlive the store.
    const IKeyFactory* factory_;
};

}  // namespace folderkeystore
}  // namespace mwr
