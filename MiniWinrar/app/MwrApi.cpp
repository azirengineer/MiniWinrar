// MwrApi.cpp: definitions of the direct-call API declared in app/MwrApi.h (see that file for the
// usage and the parameter docs). The same features as the MiniWinrar commands, but each value is
// passed as a function parameter instead of being parsed from the command line. Nothing here
// prints: every function returns an ErrorCode and hands its results back through out parameters.
#include "app/MwrApi.h"

#include <memory>
#include <string>
#include <vector>
#include <windows.h>

#include "bricks/folderkeystore/FolderKeyStore.h"

// ------------------------------------------------------------------------------------- the bricks

/// @brief Plugs the algorithm bricks into the registry.
mwr::ErrorCode Assemble(Bricks& b)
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

/// @brief The shared bricks: created and assembled once, on the first call (thread-safe).
mwr::ErrorCode GetBricks(const Bricks*& out)
{
    static Bricks bricks;  // static: lives until exit, never moves (the registry keeps pointers)
    static const mwr::ErrorCode assembled = Assemble(bricks);
    out = nullptr;
    if (assembled != mwr::ErrorCode::kOk)
    {
        return mwr::SetError(assembled, "The algorithm bricks could not be assembled");
    }
    out = &bricks;
    return mwr::ErrorCode::kOk;
}

/// @brief Reads an environment variable; empty if it is not set.
static std::wstring ReadEnvironmentVariable(const wchar_t* name)
{
    const DWORD needed = GetEnvironmentVariableW(name, nullptr, 0);
    if (needed == 0)
    {
        return {};
    }
    std::wstring value(needed, L'\0');
    const DWORD length = GetEnvironmentVariableW(name, &value[0], needed);
    if (length == 0 || length >= needed)
    {
        return {};
    }
    value.resize(length);
    return value;
}

// ------------------------------------------------------------------------ direct-call functions

/// @brief Opens the key store at `keystore`; an empty `keystore` means MWR_KEYSTORE, else
///        %APPDATA%\MiniWinrar\keystore (the same rule as the --keystore option).
static mwr::ErrorCode OpenKeyStoreAt(const Bricks& b, const std::wstring& keystore,
                                     std::unique_ptr<mwr::folderkeystore::FolderKeyStore>& out)
{
    std::wstring root = keystore;
    if (root.empty())
    {
        root = ReadEnvironmentVariable(L"MWR_KEYSTORE");
    }
    if (root.empty())
    {
        const std::wstring app_data = ReadEnvironmentVariable(L"APPDATA");
        if (app_data.empty())
        {
            return mwr::SetError(mwr::ErrorCode::kNotFound, "APPDATA is not set - pass a keystore folder");
        }
        root = b.fs.Join(b.fs.Join(app_data, L"MiniWinrar"), L"keystore");
    }
    return mwr::folderkeystore::FolderKeyStore::Open(root, b.fs, b.rsa, out);
}

/// @brief Generates a new RSA-3072 key pair (like `keygen --name <name>`).
/// @param keystore Key store folder; empty = default location.
/// @param name     Free-text label of the key (UTF-8), may be empty.
/// @param out      Receives the new key's ID (SHA-256 of the public key), algorithm and name.
mwr::ErrorCode MwrKeygen(const std::wstring& keystore, const std::string& name, mwr::KeyInfo& out)
{
    const Bricks* bricks = nullptr;
    const mwr::ErrorCode assembled = GetBricks(bricks);
    if (assembled != mwr::ErrorCode::kOk)
    {
        return assembled;
    }
    const Bricks& b = *bricks;
    std::unique_ptr<mwr::folderkeystore::FolderKeyStore> keys;
    const mwr::ErrorCode rc = OpenKeyStoreAt(b, keystore, keys);
    if (rc != mwr::ErrorCode::kOk)
    {
        return rc;
    }
    return keys->Generate(name, out);
}

/// @brief Lists the keys of the store (like `keys list`). `has_private` = the key can decrypt.
mwr::ErrorCode MwrListKeys(const std::wstring& keystore, std::vector<mwr::KeyInfo>& out)
{
    const Bricks* bricks = nullptr;
    const mwr::ErrorCode assembled = GetBricks(bricks);
    if (assembled != mwr::ErrorCode::kOk)
    {
        return assembled;
    }
    const Bricks& b = *bricks;
    std::unique_ptr<mwr::folderkeystore::FolderKeyStore> keys;
    const mwr::ErrorCode rc = OpenKeyStoreAt(b, keystore, keys);
    if (rc != mwr::ErrorCode::kOk)
    {
        return rc;
    }
    return keys->List(out);
}

/// @brief Exports a public key as `<keyid>.pub.pem` into `out_dir` (like `keys export`).
/// @param out_path Receives the full path of the written PEM file.
mwr::ErrorCode MwrExportKey(const std::wstring& keystore, const std::string& key_id, const std::wstring& out_dir,
                            std::wstring& out_path)
{
    const Bricks* bricks = nullptr;
    const mwr::ErrorCode assembled = GetBricks(bricks);
    if (assembled != mwr::ErrorCode::kOk)
    {
        return assembled;
    }
    const Bricks& b = *bricks;
    if (key_id.empty() || out_dir.empty())
    {
        return mwr::SetError(mwr::ErrorCode::kInvalidArgument, "MwrExportKey needs a key ID and an output folder");
    }
    std::unique_ptr<mwr::folderkeystore::FolderKeyStore> keys;
    const mwr::ErrorCode rc = OpenKeyStoreAt(b, keystore, keys);
    if (rc != mwr::ErrorCode::kOk)
    {
        return rc;
    }
    return keys->ExportPublic(key_id, out_dir, out_path);
}

/// @brief Adds someone else's public key from a PEM file (like `keys import`); encrypt only.
mwr::ErrorCode MwrImportKey(const std::wstring& keystore, const std::wstring& pem_file, const std::string& name,
                            mwr::KeyInfo& out)
{
    const Bricks* bricks = nullptr;
    const mwr::ErrorCode assembled = GetBricks(bricks);
    if (assembled != mwr::ErrorCode::kOk)
    {
        return assembled;
    }
    const Bricks& b = *bricks;
    if (pem_file.empty())
    {
        return mwr::SetError(mwr::ErrorCode::kInvalidArgument, "MwrImportKey needs a .pub.pem file");
    }
    std::unique_ptr<mwr::folderkeystore::FolderKeyStore> keys;
    const mwr::ErrorCode rc = OpenKeyStoreAt(b, keystore, keys);
    if (rc != mwr::ErrorCode::kOk)
    {
        return rc;
    }
    return keys->ImportPublic(pem_file, name, out);
}

/// @brief Deletes a key without asking (like `keys delete <keyid> --yes`).
mwr::ErrorCode MwrDeleteKey(const std::wstring& keystore, const std::string& key_id)
{
    const Bricks* bricks = nullptr;
    const mwr::ErrorCode assembled = GetBricks(bricks);
    if (assembled != mwr::ErrorCode::kOk)
    {
        return assembled;
    }
    const Bricks& b = *bricks;
    if (key_id.empty())
    {
        return mwr::SetError(mwr::ErrorCode::kInvalidArgument, "MwrDeleteKey needs a key ID");
    }
    std::unique_ptr<mwr::folderkeystore::FolderKeyStore> keys;
    const mwr::ErrorCode rc = OpenKeyStoreAt(b, keystore, keys);
    if (rc != mwr::ErrorCode::kOk)
    {
        return rc;
    }
    return keys->Delete(key_id);
}

/// @brief Compresses + encrypts a file or folder into a .mwr archive (like `encrypt`).
/// @param input       File or folder to archive.
/// @param key_id      Recipient key ID (hex); only its public key is needed.
/// @param output      Archive path; empty = `<input>.mwr`.
/// @param compression "deflate", "lzma" or "none"; empty = the build's default.
/// @param no_mac      true = AES-256-CBC only, without HMAC: changes are NOT detected (not recommended).
/// @param out         Receives sizes, counts and skipped links.
mwr::ErrorCode MwrEncrypt(const std::wstring& keystore, const std::wstring& input, const std::string& key_id,
                          const std::wstring& output, const std::string& compression, bool no_mac,
                          mwr::EncryptResult& out)
{
    const Bricks* bricks = nullptr;
    const mwr::ErrorCode assembled = GetBricks(bricks);
    if (assembled != mwr::ErrorCode::kOk)
    {
        return assembled;
    }
    const Bricks& b = *bricks;
    if (input.empty() || key_id.empty())
    {
        return mwr::SetError(mwr::ErrorCode::kInvalidArgument, "MwrEncrypt needs an input path and a key ID");
    }
    const std::string compression_name = compression.empty() ? std::string(kDefaultCompression) : compression;
    const mwr::ICompressionCodec* codec = b.algorithms.FindCompression(compression_name);
    if (codec == nullptr)
    {
        return mwr::SetError(mwr::ErrorCode::kInvalidArgument, "Unknown compression: " + compression_name);
    }
    std::wstring source = input;
    while (source.size() > 1 && (source.back() == L'\\' || source.back() == L'/'))
    {
        source.pop_back();
    }
    const std::wstring target = output.empty() ? source + L".mwr" : output;

    std::unique_ptr<mwr::folderkeystore::FolderKeyStore> keys;
    const mwr::ErrorCode rc = OpenKeyStoreAt(b, keystore, keys);
    if (rc != mwr::ErrorCode::kOk)
    {
        return rc;
    }
    const mwr::Components parts{b.fs, b.random, *keys, b.algorithms};
    const mwr::ICipherSuite& cipher =
        no_mac ? static_cast<const mwr::ICipherSuite&>(b.aes_no_mac) : static_cast<const mwr::ICipherSuite&>(b.aes);
    const mwr::EncryptSettings settings{*codec, cipher};
    return mwr::EncryptToMwr(parts, settings, source, target, key_id, out);
}

/// @brief Decrypts + extracts a .mwr archive and restores metadata (like `decrypt`).
/// @param file      The .mwr archive.
/// @param out_dir   Destination folder; empty = the archive's folder.
/// @param overwrite true = replace an existing output.
/// @param out       Receives the output path, counts and warnings.
mwr::ErrorCode MwrDecrypt(const std::wstring& keystore, const std::wstring& file, const std::wstring& out_dir,
                          bool overwrite, mwr::ExtractResult& out)
{
    const Bricks* bricks = nullptr;
    const mwr::ErrorCode assembled = GetBricks(bricks);
    if (assembled != mwr::ErrorCode::kOk)
    {
        return assembled;
    }
    const Bricks& b = *bricks;
    if (file.empty())
    {
        return mwr::SetError(mwr::ErrorCode::kInvalidArgument, "MwrDecrypt needs a .mwr file");
    }
    std::wstring destination = out_dir;
    if (destination.empty())
    {
        std::wstring full;
        const mwr::ErrorCode rc = b.fs.FullPath(file, full);
        if (rc != mwr::ErrorCode::kOk)
        {
            return rc;
        }
        destination = b.fs.ParentDirectory(full);
    }
    std::unique_ptr<mwr::folderkeystore::FolderKeyStore> keys;
    const mwr::ErrorCode rc = OpenKeyStoreAt(b, keystore, keys);
    if (rc != mwr::ErrorCode::kOk)
    {
        return rc;
    }
    const mwr::Components parts{b.fs, b.random, *keys, b.algorithms};
    return mwr::DecryptMwr(parts, file, destination, overwrite, out);
}

/// @brief Reads the header of a .mwr archive, and its entry list if the private key is present
///        (like `info`). If only the entries cannot be read, `out.entries_error` says why.
mwr::ErrorCode MwrInfo(const std::wstring& keystore, const std::wstring& file, mwr::ArchiveInfo& out)
{
    const Bricks* bricks = nullptr;
    const mwr::ErrorCode assembled = GetBricks(bricks);
    if (assembled != mwr::ErrorCode::kOk)
    {
        return assembled;
    }
    const Bricks& b = *bricks;
    if (file.empty())
    {
        return mwr::SetError(mwr::ErrorCode::kInvalidArgument, "MwrInfo needs a .mwr file");
    }
    std::unique_ptr<mwr::folderkeystore::FolderKeyStore> keys;
    const mwr::ErrorCode rc = OpenKeyStoreAt(b, keystore, keys);
    if (rc != mwr::ErrorCode::kOk)
    {
        return rc;
    }
    const mwr::Components parts{b.fs, b.random, *keys, b.algorithms};
    return mwr::ReadArchiveInfo(parts, file, out);
}
