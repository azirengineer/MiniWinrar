// MiniWinrarApi.h: encrypt one file into a .mwr archive and decrypt it back into memory, with the
// built-in key pairs of app/DefaultKeys.h. No key store folder is used: the keys stay in memory.
//
// Usage:
//   mwr::ErrorCode rc = MwrEncryptFile(L"D:\\report.pdf", L"D:\\report.mwr");   // random key + compression
//   std::vector<unsigned char> content;
//   rc = MwrDecryptFile(L"D:\\report.mwr", content);  // content = the bytes of report.pdf
//   if (rc != mwr::ErrorCode::kOk)
//   {
//       std::string why = mwr::LastErrorMessage();
//   }
//
// Every function returns an mwr::ErrorCode (kOk = success; mwr::LastErrorMessage() explains a
// failure), needs no setup (MiniWinrarApi.cpp creates its own bricks on the first call) and prints
// nothing. The definitions are in app/MiniWinrarApi.cpp; this API does not use app/MwrApi.
//
// The private keys are compiled into the program (see the warning in app/DefaultKeys.h), so these
// archives can be opened by anyone who has the program.
#pragma once

#include <string>
#include <vector>

#include "core/Error.h"

/// @brief Compresses + encrypts ONE file into a .mwr archive with a randomly chosen built-in key
///        pair (app/DefaultKeys.h) and a randomly chosen compression (deflate or lzma, among those
///        built in). The key ID and the algorithms are stored in the archive header, so
///        MwrDecryptFile (or `MiniWinrar info`) can tell which ones were used.
/// @param input  The file to encrypt (a folder is rejected with kInvalidArgument).
/// @param output Archive path; empty = `<input>.mwr`. An existing file is replaced.
/// @param no_mac true = AES-256-CBC only, without HMAC (message authentication code): changes to the
///               archive are NOT detected (not recommended). false = AES-256-CBC + HMAC-SHA256.
/// @return kOk, or an error; on error no archive is left behind.
mwr::ErrorCode MwrEncryptFile(const std::wstring& input, const std::wstring& output, bool no_mac = false);

/// @brief Decrypts + decompresses a .mwr archive made by MwrEncryptFile (or by MiniWinrar from a
///        single file with one of the built-in keys) into memory. Nothing is written to disk.
/// @param mwr_file The .mwr archive.
/// @param content  Receives the original file's bytes; empty on error.
/// @return kOk; kNotFound when the archive's key is not a built-in key; kAuthFailure when the
///         archive was modified; kInvalidArgument for an archive of a folder.
mwr::ErrorCode MwrDecryptFile(const std::wstring& mwr_file, std::vector<unsigned char>& content);
