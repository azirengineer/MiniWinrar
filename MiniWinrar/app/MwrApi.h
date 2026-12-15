// MwrApi.h: the MiniWinrar features as plain functions, for code that calls them directly instead of
// going through the command line.
//
// Usage (no setup: the bricks are created and assembled on the first call, see GetBricks()):
//   mwr::KeyInfo key;
//   MwrKeygen(L"D:\\keys", "alice", key);
//   mwr::EncryptResult er;
//   MwrEncrypt(L"D:\\keys", L"D:\\data", key.id, L"", "lzma", false, er);   // -> D:\data.mwr
//   mwr::ExtractResult xr;
//   MwrDecrypt(L"D:\\keys", L"D:\\data.mwr", L"D:\\restored", true, xr);
//
// Every function returns an mwr::ErrorCode (kOk = success; mwr::LastErrorMessage() explains a
// failure), hands its results back through out parameters and prints nothing. An empty `keystore`
// means MWR_KEYSTORE, else %APPDATA%\MiniWinrar\keystore. The definitions are in app/MwrApi.cpp.
#pragma once

#include <string>
#include <vector>

#include "bricks/cng/CngAesCbc.h"
#include "bricks/cng/CngAesCbcHmac.h"
#include "bricks/cng/CngRandom.h"
#include "bricks/cng/CngRsa.h"
#include "bricks/store/StoreCodec.h"
#include "bricks/win32fs/Win32FileSystem.h"
#include "core/Components.h"
#include "core/Decryptor.h"
#include "core/Encryptor.h"
#include "core/KeyStore.h"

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

/// @brief Value of --compression when the option is not given: deflate if zlib is built in.
#if MWR_WITH_ZLIB
static const char kDefaultCompression[] = "deflate";
#else
static const char kDefaultCompression[] = "lzma";
#endif

/// @brief Every brick of this program. Create it once and never move it (the registry and
///        the key store keep pointers to them).
struct Bricks
{
    mwr::win32fs::Win32FileSystem fs;     ///< Files and folders (Win32 API).
    mwr::cng::CngRandom random;           ///< Random numbers (Windows CNG).
    mwr::cng::CngAesCbcHmacSuite aes;     ///< SymAlgo 2: AES-256-CBC + HMAC-SHA256 (default).
    mwr::cng::CngAesCbcSuite aes_no_mac;  ///< SymAlgo 3: AES-256-CBC only (encrypt --no-mac).
    mwr::cng::CngRsaKeyFactory rsa;       ///< KeyWrapAlgo 1: RSA-OAEP-SHA256 keys.
#if MWR_WITH_ZLIB
    mwr::zlib::DeflateCodec deflate;  ///< CompressionAlgo 2: raw DEFLATE (zlib).
#endif
#if MWR_WITH_LZMA
    mwr::lzma::LzmaCodec lzma;  ///< CompressionAlgo 3: LZMA2 (LZMA SDK).
#endif
    mwr::store::StoreCodec store;       ///< CompressionAlgo 0: no compression.
    mwr::AlgorithmRegistry algorithms;  ///< Header ID -> brick.
};

/// @brief Plugs the algorithm bricks into the registry. Call it once per Bricks object
///        (the Mwr* functions do not need it: they use GetBricks()).
mwr::ErrorCode Assemble(Bricks& b);

/// @brief The bricks shared by the Mwr* functions of this file: one Bricks
///        object, created and assembled on the first call and kept until the program exits.
///        The first call is thread-safe (C++11 "magic statics": a function-local static is
///        initialized exactly once even when several threads call at the same time).
/// @param out Receives the assembled bricks.
/// @return kOk, or the error of Assemble().
mwr::ErrorCode GetBricks(const Bricks*& out);

/// @brief Generates a new RSA-3072 key pair (like `keygen --name <name>`).
/// @param keystore Key store folder; empty = default location.
/// @param name     Free-text label of the key (UTF-8), may be empty.
/// @param out      Receives the new key's ID (SHA-256 of the public key), algorithm and name.
mwr::ErrorCode MwrKeygen(const std::wstring& keystore, const std::string& name, mwr::KeyInfo& out);

/// @brief Lists the keys of the store (like `keys list`). `has_private` = the key can decrypt.
mwr::ErrorCode MwrListKeys(const std::wstring& keystore, std::vector<mwr::KeyInfo>& out);

/// @brief Exports a public key as `<keyid>.pub.pem` into `out_dir` (like `keys export`).
/// @param out_path Receives the full path of the written PEM file.
mwr::ErrorCode MwrExportKey(const std::wstring& keystore, const std::string& key_id, const std::wstring& out_dir,
                            std::wstring& out_path);

/// @brief Adds someone else's public key from a PEM file (like `keys import`); encrypt only.
mwr::ErrorCode MwrImportKey(const std::wstring& keystore, const std::wstring& pem_file, const std::string& name,
                            mwr::KeyInfo& out);

/// @brief Deletes a key without asking (like `keys delete <keyid> --yes`).
mwr::ErrorCode MwrDeleteKey(const std::wstring& keystore, const std::string& key_id);

/// @brief Compresses + encrypts a file or folder into a .mwr archive (like `encrypt`).
/// @param input       File or folder to archive.
/// @param key_id      Recipient key ID (hex); only its public key is needed.
/// @param output      Archive path; empty = `<input>.mwr`.
/// @param compression "deflate", "lzma" or "none"; empty = the build's default.
/// @param no_mac      true = AES-256-CBC only, without HMAC: changes are NOT detected (not recommended).
/// @param out         Receives sizes, counts and skipped links.
mwr::ErrorCode MwrEncrypt(const std::wstring& keystore, const std::wstring& input, const std::string& key_id,
                          const std::wstring& output, const std::string& compression, bool no_mac,
                          mwr::EncryptResult& out);

/// @brief Decrypts + extracts a .mwr archive and restores metadata (like `decrypt`).
/// @param file      The .mwr archive.
/// @param out_dir   Destination folder; empty = the archive's folder.
/// @param overwrite true = replace an existing output.
/// @param out       Receives the output path, counts and warnings.
mwr::ErrorCode MwrDecrypt(const std::wstring& keystore, const std::wstring& file, const std::wstring& out_dir,
                          bool overwrite, mwr::ExtractResult& out);

/// @brief Reads the header of a .mwr archive, and its entry list if the private key is present
///        (like `info`). If only the entries cannot be read, `out.entries_error` says why.
mwr::ErrorCode MwrInfo(const std::wstring& keystore, const std::wstring& file, mwr::ArchiveInfo& out);
