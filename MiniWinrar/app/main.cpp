// MiniWinrar: key management, compress + encrypt, decrypt + extract, in one program.
//
// This file is the COMPOSITION ROOT: the only place that knows the concrete bricks. It creates
// them (struct Bricks), registers the algorithms and hands them to the pipeline as interfaces.
// To swap a brick (another file system, compression or crypto library), change Bricks/Assemble
// below; core/ stays untouched.
//
// Errors are returned as mwr::ErrorCode values (core/Error.h); here the last error message is printed
// and the code becomes the exit code. Nothing throws.
#include <cstdio>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include <windows.h>

#include "bricks/cng/CngAesCbc.h"
#include "bricks/cng/CngAesCbcHmac.h"
#include "bricks/cng/CngRandom.h"
#include "bricks/cng/CngRsa.h"
#include "bricks/folderkeystore/FolderKeyStore.h"
#include "bricks/store/StoreCodec.h"
#include "bricks/win32fs/Win32FileSystem.h"
#include "core/Components.h"
#include "core/Decryptor.h"
#include "core/Encryptor.h"
#include "core/KeyId.h"
#include "core/Time.h"
#include "core/Utf8.h"

// ------------------------------------------------------------------------- compression choice
// The build chooses the compression bricks (MwrCompression.props sets these macros):
//   MWR_WITH_ZLIB=1  deflate through zlib       MWR_WITH_LZMA=1  lzma through the LZMA SDK
// Without the macros (another build system) both bricks are built.
#ifndef MWR_WITH_ZLIB
#define MWR_WITH_ZLIB 1
#endif
#ifndef MWR_WITH_LZMA
#define MWR_WITH_LZMA 1
#endif
#if !MWR_WITH_ZLIB && !MWR_WITH_LZMA
#error "Build MiniWinrar with at least one compression brick: MWR_WITH_ZLIB=1 or MWR_WITH_LZMA=1"
#endif

#if MWR_WITH_ZLIB
#include "bricks/zlib/DeflateCodec.h"
#endif
#if MWR_WITH_LZMA
#include "bricks/lzma/LzmaCodec.h"
#endif

// Texts that depend on the bricks present: help/usage text and the default of --compression.
#if MWR_WITH_ZLIB && MWR_WITH_LZMA
#define MWR_COMPRESSION_TITLE "DEFLATE/LZMA2"
#define MWR_COMPRESSION_CHOICES "deflate|lzma|none"
#define MWR_COMPRESSION_HELP                                                                                       \
    "                                                     --compression: deflate (default, fast), lzma (smaller\n" \
    "                                                     archive, slower, about 400 MB of memory) or none\n"
#elif MWR_WITH_ZLIB
#define MWR_COMPRESSION_TITLE "DEFLATE"
#define MWR_COMPRESSION_CHOICES "deflate|none"
#define MWR_COMPRESSION_HELP "                                              --compression: deflate (default) or none\n"
#else
#define MWR_COMPRESSION_TITLE "LZMA2"
#define MWR_COMPRESSION_CHOICES "lzma|none"
#define MWR_COMPRESSION_HELP                                                                                      \
    "                                                     --compression: lzma (default; about 400 MB of memory\n" \
    "                                                     to compress) or none\n"
#endif

/// @brief Value of --compression when the option is not given: deflate if zlib is built in.
#if MWR_WITH_ZLIB
static const char kDefaultCompression[] = "deflate";
#else
static const char kDefaultCompression[] = "lzma";
#endif

// ------------------------------------------------------------------------------------- the bricks

/// @brief Every brick of this program. Created once in wmain and never moved (the registry and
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

/// @brief Plugs the algorithm bricks into the registry.
static mwr::ErrorCode Assemble(Bricks& b)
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

/// Process exit codes (documented in the help text and README).
enum ExitCode : int
{
    kExitOk = 0,
    kExitUsage = 1,
    kExitInvalidFormat = 2,
    kExitKeyNotFound = 3,
    kExitAuthFailure = 4,  ///< Wrong key or modified file.
    kExitIoError = 5,
    kExitInternalError = 6,  ///< A bug in MiniWinrar was detected; reported instead of aborting.
};

static void Print(const std::string& text)
{
    std::fwrite(text.data(), 1, text.size(), stdout);
}
static void PrintError(const std::string& text)
{
    std::fwrite(text.data(), 1, text.size(), stderr);
}

static void PrintHelp()
{
    Print("MiniWinrar: " MWR_COMPRESSION_TITLE " + AES-256-CBC/HMAC-SHA256 + RSA-OAEP (Windows CNG)\n");
    Print(
        "\n"
        "Keys:\n"
        "  MiniWinrar keygen [--name <name>]                  Generate a new RSA-3072 key pair\n"
        "  MiniWinrar keys list                               List keys (pair = can decrypt, public = encrypt only)\n"
        "  MiniWinrar keys export <keyid> --out <dir>         Export a public key (<keyid>.pub.pem) to share\n"
        "  MiniWinrar keys import <file.pub.pem> [--name <name>]\n"
        "                                                     Add someone else's public key (encrypt only)\n"
        "  MiniWinrar keys delete <keyid> [--yes]             Delete a key\n"
        "\n"
        "Files:\n");
    Print("  MiniWinrar encrypt <file|folder> --key <keyid> [--out <file.mwr>] [--compression " MWR_COMPRESSION_CHOICES
          "]\n");
    Print(
        "                     [--no-mac]                      Compress + encrypt (default output: <input>.mwr)\n"
        "                                                     --no-mac: AES-256-CBC only, without HMAC; changes\n"
        "                                                     to the file are NOT detected (not recommended)\n");
    Print(MWR_COMPRESSION_HELP);
    Print(
        "  MiniWinrar decrypt <file.mwr> [--out <dir>] [--overwrite]\n"
        "                                                     Decrypt + extract, restore modification/access times\n"
        "                                                     (default output: folder of the .mwr file)\n"
        "  MiniWinrar info <file.mwr> [--verbose]             Show the header, and the entries if the key is present\n"
        "\n"
        "  MiniWinrar version                                 List the bricks this program is built from\n"
        "  MiniWinrar help\n"
        "\n"
        "Common option:\n"
        "  --keystore <dir>   Key store (default: MWR_KEYSTORE, else %APPDATA%\\MiniWinrar\\keystore)\n"
        "\n"
        "Exit codes: 0 success, 1 usage error, 2 invalid format, 3 key/file not found,\n"
        "            4 wrong key / modified file, 5 I/O error, 6 internal error\n");
}

static int ExitCodeOf(mwr::ErrorCode code)
{
    switch (code)
    {
        case mwr::ErrorCode::kOk:
            return kExitOk;
        case mwr::ErrorCode::kInvalidArgument:
            return kExitUsage;
        case mwr::ErrorCode::kNotFound:
            return kExitKeyNotFound;
        case mwr::ErrorCode::kInvalidData:
        case mwr::ErrorCode::kCompressionFailure:
            return kExitInvalidFormat;
        case mwr::ErrorCode::kAuthFailure:
        case mwr::ErrorCode::kCryptoFailure:
            return kExitAuthFailure;
        case mwr::ErrorCode::kIoFailure:
            return kExitIoError;
        case mwr::ErrorCode::kInternalError:
            return kExitInternalError;
    }
    return kExitIoError;
}

/// @brief Prints the message of the last recorded error and returns the exit code for `code`.
static int Fail(mwr::ErrorCode code)
{
    PrintError("Error: " + mwr::LastErrorMessage() + "\n");
    return ExitCodeOf(code);
}

static int Usage(const std::string& message)
{
    PrintError("Error: " + std::string(message) + "\n\n");
    PrintHelp();
    return kExitUsage;
}

/// @brief Command line split into positional arguments and `--flag [value]` options.
class Options
{
public:
    /// @brief Parses argv[first..]; unknown flags and missing values are usage errors.
    static mwr::ErrorCode Parse(int argc, wchar_t* argv[], int first, Options& out)
    {
        static const std::set<std::wstring> kValueFlags = {L"--name", L"--keystore", L"--out", L"--key",
                                                           L"--compression"};
        static const std::set<std::wstring> kSwitches = {L"--yes", L"--overwrite", L"--verbose", L"--no-mac"};
        Options options;
        for (int i = first; i < argc; ++i)
        {
            const std::wstring arg = argv[i];
            if (kValueFlags.count(arg) != 0)
            {
                if (i + 1 >= argc)
                {
                    return mwr::SetError(mwr::ErrorCode::kInvalidArgument, "Missing value for " + mwr::ToUtf8(arg));
                }
                options.values_[arg] = argv[++i];
            }
            else if (kSwitches.count(arg) != 0)
            {
                options.values_[arg] = L"";
            }
            else if (arg.size() > 2 && arg.rfind(L"--", 0) == 0)
            {
                return mwr::SetError(mwr::ErrorCode::kInvalidArgument, "Unknown option: " + mwr::ToUtf8(arg));
            }
            else
            {
                options.positional_.push_back(arg);
            }
        }
        out = std::move(options);
        return mwr::ErrorCode::kOk;
    }

    /// @return Positional argument `i`, or empty.
    std::wstring Positional(std::size_t i) const
    {
        return i < positional_.size() ? positional_[i] : std::wstring();
    }
    std::size_t positional_count() const noexcept
    {
        return positional_.size();
    }
    /// @return Value of `--flag`, or empty.
    std::wstring Get(const std::wstring& flag) const
    {
        const auto it = values_.find(flag);
        return it == values_.end() ? std::wstring() : it->second;
    }
    bool Has(const std::wstring& flag) const
    {
        return values_.count(flag) != 0;
    }

private:
    std::vector<std::wstring> positional_;
    std::map<std::wstring, std::wstring> values_;
};

/// @brief Reads an environment variable; empty if it is not set.
static std::wstring GetEnv(const wchar_t* name)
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

/// @brief Key store brick: --keystore, else MWR_KEYSTORE, else %APPDATA%\MiniWinrar\keystore.
static mwr::ErrorCode OpenKeyStore(const Bricks& b, const Options& options,
                                   std::unique_ptr<mwr::folderkeystore::FolderKeyStore>& out)
{
    std::wstring root = options.Get(L"--keystore");
    if (root.empty())
    {
        root = GetEnv(L"MWR_KEYSTORE");
    }
    if (root.empty())
    {
        const std::wstring app_data = GetEnv(L"APPDATA");
        if (app_data.empty())
        {
            return mwr::SetError(mwr::ErrorCode::kNotFound, "APPDATA is not set - use --keystore <dir>");
        }
        root = b.fs.Join(b.fs.Join(app_data, L"MiniWinrar"), L"keystore");
    }
    return mwr::folderkeystore::FolderKeyStore::Open(root, b.fs, b.rsa, out);
}

// ------------------------------------------------------------------------------------------ keys

static int CmdKeygen(const Bricks& b, const Options& o)
{
    if (o.positional_count() != 0)
    {
        return Usage("keygen takes no positional arguments");
    }
    std::unique_ptr<mwr::folderkeystore::FolderKeyStore> keys;
    mwr::ErrorCode rc = OpenKeyStore(b, o, keys);
    if (rc != mwr::ErrorCode::kOk)
    {
        return Fail(rc);
    }
    mwr::KeyInfo info;
    rc = keys->Generate(mwr::ToUtf8(o.Get(L"--name")), info);
    if (rc != mwr::ErrorCode::kOk)
    {
        return Fail(rc);
    }
    Print("Generated " + info.algorithm + " key pair. Key ID: " + info.id + "\n");
    Print("Key store: " + mwr::ToUtf8(keys->location()) + "\n");
    return kExitOk;
}

static bool Confirm(const std::string& question)
{
    Print(question + " (y/N): ");
    std::fflush(stdout);
    char line[16] = {};
    if (std::fgets(line, sizeof(line), stdin) == nullptr)
    {
        return false;
    }
    return line[0] == 'y' || line[0] == 'Y';
}

static int CmdKeys(const Bricks& b, const Options& o)
{
    std::unique_ptr<mwr::folderkeystore::FolderKeyStore> opened;
    mwr::ErrorCode rc = OpenKeyStore(b, o, opened);
    if (rc != mwr::ErrorCode::kOk)
    {
        return Fail(rc);
    }
    const mwr::IKeyStore& keys = *opened;
    const std::wstring sub = o.Positional(0);

    if (sub == L"list")
    {
        std::vector<mwr::KeyInfo> list;
        rc = keys.List(list);
        if (rc != mwr::ErrorCode::kOk)
        {
            return Fail(rc);
        }
        Print("Key store: " + mwr::ToUtf8(keys.location()) + "\n");
        if (list.empty())
        {
            Print("(empty)\n");
        }
        for (const mwr::KeyInfo& k : list)
        {
            std::string algorithm = k.algorithm;
            algorithm.resize(9, ' ');
            Print(k.id + "  " + (k.has_private ? "pair  " : "public") + "  " + algorithm + "  " + k.created + "  " +
                  k.name + "\n");
        }
        return kExitOk;
    }
    if (sub == L"export")
    {
        if (o.positional_count() != 2 || o.Get(L"--out").empty())
        {
            return Usage("Usage: MiniWinrar keys export <keyid> --out <dir>");
        }
        std::wstring path;
        rc = keys.ExportPublic(mwr::ToUtf8(o.Positional(1)), o.Get(L"--out"), path);
        if (rc != mwr::ErrorCode::kOk)
        {
            return Fail(rc);
        }
        Print("Public key exported: " + mwr::ToUtf8(path) + "\n");
        return kExitOk;
    }
    if (sub == L"import")
    {
        if (o.positional_count() != 2)
        {
            return Usage("Usage: MiniWinrar keys import <file.pub.pem> [--name <name>]");
        }
        mwr::KeyInfo info;
        rc = keys.ImportPublic(o.Positional(1), mwr::ToUtf8(o.Get(L"--name")), info);
        if (rc != mwr::ErrorCode::kOk)
        {
            return Fail(rc);
        }
        Print("Public key imported. Key ID: " + info.id + "\n");
        return kExitOk;
    }
    if (sub == L"delete")
    {
        if (o.positional_count() != 2)
        {
            return Usage("Usage: MiniWinrar keys delete <keyid> [--yes]");
        }
        const std::string id = mwr::ToUtf8(o.Positional(1));
        if (!o.Has(L"--yes") &&
            !Confirm("Permanently delete key " + id + "? Files encrypted for it can no longer be decrypted."))
        {
            Print("Cancelled.\n");
            return kExitOk;
        }
        rc = keys.Delete(id);
        if (rc != mwr::ErrorCode::kOk)
        {
            return Fail(rc);
        }
        Print("Deleted key " + id + "\n");
        return kExitOk;
    }
    return Usage(sub.empty() ? "Missing subcommand: list | export | import | delete"
                             : "Unknown subcommand: " + mwr::ToUtf8(sub));
}

// ----------------------------------------------------------------------------------------- files

static int CmdEncrypt(const Bricks& b, const Options& o)
{
    std::wstring input = o.Positional(0);
    const std::wstring key_id = o.Get(L"--key");
    if (o.positional_count() != 1 || key_id.empty())
    {
        return Usage(
            "Usage: MiniWinrar encrypt <file|folder> --key <keyid> [--out <file.mwr>] "
            "[--compression " MWR_COMPRESSION_CHOICES
            "] "
            "[--no-mac]");
    }
    const std::string compression_name =
        o.Has(L"--compression") ? mwr::ToUtf8(o.Get(L"--compression")) : kDefaultCompression;
    const mwr::ICompressionCodec* compression = b.algorithms.FindCompression(compression_name);
    if (compression == nullptr)
    {
        return Usage("Unknown compression: " + compression_name);
    }
    while (input.size() > 1 && (input.back() == L'\\' || input.back() == L'/'))
    {
        input.pop_back();
    }
    std::wstring output = o.Get(L"--out");
    if (output.empty())
    {
        output = input + L".mwr";
    }

    std::unique_ptr<mwr::folderkeystore::FolderKeyStore> keys;
    mwr::ErrorCode rc = OpenKeyStore(b, o, keys);
    if (rc != mwr::ErrorCode::kOk)
    {
        return Fail(rc);
    }
    const mwr::Components parts{b.fs, b.random, *keys, b.algorithms};
    // Default: SymAlgo 2 (AES-256-CBC + HMAC). --no-mac: SymAlgo 3 (AES-256-CBC only).
    const bool no_mac = o.Has(L"--no-mac");
    const mwr::ICipherSuite& cipher =
        no_mac ? static_cast<const mwr::ICipherSuite&>(b.aes_no_mac) : static_cast<const mwr::ICipherSuite&>(b.aes);
    if (no_mac)
    {
        PrintError(
            "Warning: --no-mac: the archive is encrypted with AES-256-CBC only, without HMAC.\n"
            "         Modified, truncated or reordered data will NOT be detected when decrypting.\n");
    }
    const mwr::EncryptSettings settings{*compression, cipher};
    mwr::EncryptResult r;
    rc = mwr::EncryptToMwr(parts, settings, input, output, mwr::ToUtf8(key_id), r);
    if (rc != mwr::ErrorCode::kOk)
    {
        return Fail(rc);
    }

    Print("Encrypted: " + mwr::ToUtf8(input) + " -> " + mwr::ToUtf8(output) + "\n");
    Print("  Key ID  : " + r.key_id_hex + "\n");
    Print("  Cipher  : " + cipher.description() + "\n");
    Print("  Entries : " + std::to_string(r.file_count) + " file(s), " + std::to_string(r.directory_count) +
          " folder(s)\n");
    Print("  Size    : " + std::to_string(r.original_size) + " -> " + std::to_string(r.output_size) + " bytes\n");
    Print("  Chunks  : " + std::to_string(r.chunk_count) + "\n");
    for (const std::string& skipped : r.skipped)
    {
        Print("  Skipped (link/reparse point): " + skipped + "\n");
    }
    return kExitOk;
}

static int CmdDecrypt(const Bricks& b, const Options& o)
{
    const std::wstring file = o.Positional(0);
    if (o.positional_count() != 1)
    {
        return Usage("Usage: MiniWinrar decrypt <file.mwr> [--out <dir>] [--overwrite]");
    }
    std::wstring out_dir = o.Get(L"--out");
    if (out_dir.empty())
    {
        std::wstring full;
        const mwr::ErrorCode rc = b.fs.FullPath(file, full);
        if (rc != mwr::ErrorCode::kOk)
        {
            return Fail(rc);
        }
        out_dir = b.fs.ParentDirectory(full);
    }

    std::unique_ptr<mwr::folderkeystore::FolderKeyStore> keys;
    mwr::ErrorCode rc = OpenKeyStore(b, o, keys);
    if (rc != mwr::ErrorCode::kOk)
    {
        return Fail(rc);
    }
    const mwr::Components parts{b.fs, b.random, *keys, b.algorithms};
    mwr::ExtractResult r;
    rc = mwr::DecryptMwr(parts, file, out_dir, o.Has(L"--overwrite"), r);
    if (rc != mwr::ErrorCode::kOk)
    {
        return Fail(rc);
    }

    Print("Decrypted: " + mwr::ToUtf8(file) + " -> " + mwr::ToUtf8(r.output_path) + "\n");
    Print("  Key ID  : " + mwr::ToHex(mwr::ByteView(r.header.key_id)) + "\n");
    Print("  Entries : " + std::to_string(r.file_count) + " file(s), " + std::to_string(r.directory_count) +
          " folder(s)\n");
    Print("  Size    : " + std::to_string(r.bytes_written) + " bytes, " + std::to_string(r.chunk_count) +
          " chunk(s)\n");
    if (r.header.sym_algo == mwr::cng::CngAesCbcSuite::kId)
    {
        Print("  Warning : archive made with --no-mac (AES-256-CBC only): modifications could not be detected\n");
    }
    for (const std::string& warning : r.warnings)
    {
        Print("  Warning : " + warning + "\n");
    }
    return kExitOk;
}

static std::string TimeText(std::int64_t ms)
{
    return std::to_string(ms) + " (" + mwr::FormatIsoUtc(ms) + ")";
}

/// @brief "N (description)" of the brick registered for an algorithm ID.
template <typename Brick>
static std::string AlgorithmText(std::uint8_t id, const Brick* brick)
{
    return std::to_string(id) + " (" + (brick != nullptr ? brick->description() : std::string("unknown")) + ")";
}

static int CmdInfo(const Bricks& b, const Options& o)
{
    const std::wstring file = o.Positional(0);
    if (o.positional_count() != 1)
    {
        return Usage("Usage: MiniWinrar info <file.mwr> [--verbose]");
    }
    std::unique_ptr<mwr::folderkeystore::FolderKeyStore> keys;
    mwr::ErrorCode rc = OpenKeyStore(b, o, keys);
    if (rc != mwr::ErrorCode::kOk)
    {
        return Fail(rc);
    }
    const mwr::Components parts{b.fs, b.random, *keys, b.algorithms};
    mwr::ArchiveInfo info;
    rc = mwr::ReadArchiveInfo(parts, file, info);
    if (rc != mwr::ErrorCode::kOk)
    {
        return Fail(rc);
    }

    const mwr::HeaderInfo& h = info.header;
    Print("File            : " + mwr::ToUtf8(file) + "\n[Header]\n");
    Print("  Signature     : MINIWRAR\n");
    Print("  Version       : " + std::to_string(mwr::kFormatVersion) + "\n");
    Print("  HeaderSize    : " + std::to_string(mwr::kHeaderFixedSize + h.enc_session_key.size()) + "\n");
    Print("  SymAlgo       : " + AlgorithmText(h.sym_algo, b.algorithms.FindCipher(h.sym_algo)) + "\n");
    Print("  KeyWrapAlgo   : " + AlgorithmText(h.key_wrap_algo, b.algorithms.FindKeyWrap(h.key_wrap_algo)) + "\n");
    Print("  Compression   : " + AlgorithmText(h.compression, b.algorithms.FindCompression(h.compression)) + "\n");
    Print("  ArchiveType   : " + std::to_string(h.archive_type) +
          (h.archive_type == mwr::kArchiveFolder ? " (folder)\n" : " (single file)\n"));
    Print("  File Size     : " + std::to_string(h.original_size) + " bytes (total of all files)\n");
    Print("  Key ID        : " + mwr::ToHex(mwr::ByteView(h.key_id)) + "\n");
    Print("  ChunkSize     : " + std::to_string(h.chunk_size) + "\n");
    Print("  EntryCount    : " + std::to_string(h.entry_count) + "\n");
    Print("  EncSessionKey : " + std::to_string(h.enc_session_key.size()) +
          " bytes (session key encrypted with the public key)\n");

    const std::vector<mwr::FileMetadata>& entries = info.entries;
    if (!entries.empty())
    {
        const bool verbose = o.Has(L"--verbose") || entries.size() == 1;
        Print("[Entries]\n");
        for (const mwr::FileMetadata& e : entries)
        {
            const bool is_directory = e.file_type == mwr::FileType::kDirectory;
            if (verbose)
            {
                Print("  - File Path   : " + e.path + "\n");
                Print("    File Type   : " + std::to_string(static_cast<int>(e.file_type)) +
                      (is_directory ? " (directory)\n" : " (file)\n"));
                Print("    Extension   : " + e.extension + "\n");
                Print("    Size        : " + std::to_string(e.size) + " bytes\n");
                Print("    atime       : " + TimeText(e.atime_ms) + "\n");
                Print("    ctime       : " + TimeText(e.ctime_ms) + "\n");
                Print("    mtime       : " + TimeText(e.mtime_ms) + "\n");
            }
            else
            {
                std::string size = std::to_string(e.size);
                if (size.size() < 12)
                {
                    size.insert(0, 12 - size.size(), ' ');
                }
                Print(std::string("  ") + (is_directory ? "<DIR>" : "     ") + " " + size + "  " +
                      mwr::FormatIsoUtc(e.mtime_ms) + "  " + e.path + "\n");
            }
        }
    }
    if (!info.entries_error.empty())
    {
        Print("[Entries] unavailable: " + info.entries_error + "\n");
    }
    return kExitOk;
}

static int CmdVersion(const Bricks& b)
{
    Print("MiniWinrar is assembled from these bricks (app/main.cpp, struct Bricks):\n");
    Print("  file system      Win32 API (bricks/win32fs)\n");
    Print("  random           Windows CNG BCryptGenRandom (bricks/cng)\n");
    Print("  key store        one folder per key (bricks/folderkeystore)\n");
    for (const mwr::ICipherSuite* suite : b.algorithms.ciphers())
    {
        Print("  SymAlgo     " + std::to_string(suite->id()) + "    " + std::string(suite->name()) + ": " +
              suite->description() + "\n");
    }
    for (const mwr::IKeyFactory* factory : b.algorithms.key_wraps())
    {
        Print("  KeyWrapAlgo " + std::to_string(factory->id()) + "    " + std::string(factory->name()) + ": " +
              factory->description() + "\n");
    }
    for (const mwr::ICompressionCodec* codec : b.algorithms.compressions())
    {
        Print("  Compression " + std::to_string(codec->id()) + "    " + std::string(codec->name()) + ": " +
              codec->description() + "\n");
    }
    return kExitOk;
}

int wmain(int argc, wchar_t* argv[])
{
    SetConsoleOutputCP(CP_UTF8);

    // Composition root: create the bricks once, plug the algorithms into the registry.
    static Bricks bricks;  // static: lives until exit, never moves
    const mwr::ErrorCode assembled = Assemble(bricks);
    if (assembled != mwr::ErrorCode::kOk)
    {
        return Fail(assembled);
    }

    if (argc < 2)
    {
        return Usage("Missing command");
    }

    const std::wstring command = argv[1];
    if (command == L"help" || command == L"--help" || command == L"-h")
    {
        PrintHelp();
        return kExitOk;
    }
    if (command == L"version")
    {
        return CmdVersion(bricks);
    }

    Options o;
    if (Options::Parse(argc, argv, 2, o) != mwr::ErrorCode::kOk)
    {
        return Usage(mwr::LastErrorMessage());
    }

    if (command == L"keygen")
    {
        return CmdKeygen(bricks, o);
    }
    if (command == L"keys")
    {
        return CmdKeys(bricks, o);
    }
    if (command == L"encrypt")
    {
        return CmdEncrypt(bricks, o);
    }
    if (command == L"decrypt")
    {
        return CmdDecrypt(bricks, o);
    }
    if (command == L"info")
    {
        return CmdInfo(bricks, o);
    }
    return Usage("Unknown command: " + mwr::ToUtf8(command));
}
