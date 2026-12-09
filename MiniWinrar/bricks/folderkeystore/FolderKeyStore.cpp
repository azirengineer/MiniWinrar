#include "bricks/folderkeystore/FolderKeyStore.h"

#include <algorithm>
#include <utility>

#include "core/Time.h"
#include "core/Utf8.h"

namespace mwr
{
namespace folderkeystore
{

const wchar_t kPublicFile[] = L"public.pem";
const wchar_t kPrivateFile[] = L"private.pem";
const wchar_t kInfoFile[] = L"key.info";
constexpr std::uint64_t kMaxKeyFileBytes = 64 * 1024;

static std::string FormatInfo(const KeyInfo& info)
{
    std::string safe_name(info.name);
    std::replace(safe_name.begin(), safe_name.end(), '\r', ' ');
    std::replace(safe_name.begin(), safe_name.end(), '\n', ' ');
    return "id=" + info.id + "\nname=" + safe_name + "\nalgorithm=" + info.algorithm + "\ncreated=" + info.created +
           "\nkind=" + (info.has_private ? "pair" : "public") + "\n";
}

/// @brief Value of `key=` in key.info text; empty if absent.
static std::string InfoValue(const std::string& text, const std::string& key)
{
    std::size_t start = 0;
    while (start < text.size())
    {
        std::size_t end = text.find('\n', start);
        if (end == std::string::npos)
        {
            end = text.size();
        }
        std::string line = text.substr(start, end - start);
        if (!line.empty() && line.back() == '\r')
        {
            line.pop_back();
        }
        if (line.size() > key.size() && line.compare(0, key.size(), key) == 0 && line[key.size()] == '=')
        {
            return line.substr(key.size() + 1);
        }
        start = end + 1;
    }
    return {};
}

static KeyInfo NewInfo(const IPublicKey& key, const std::string& name, bool has_private)
{
    KeyInfo info;
    info.id = ToHex(ByteView(key.key_id()));
    info.name = std::string(name);
    info.algorithm = key.description();
    info.created = NowUtcText();
    info.has_private = has_private;
    return info;
}

ErrorCode FolderKeyStore::Open(const std::wstring& root, const IFileSystem& fs, const IKeyFactory& factory,
                               std::unique_ptr<FolderKeyStore>& out)
{
    if (root.empty())
    {
        return SetError(ErrorCode::kInvalidArgument, "Key store path is empty");
    }
    std::wstring full;
    ErrorCode rc = fs.FullPath(root, full);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    out.reset(new FolderKeyStore(std::move(full), fs, factory));
    return ErrorCode::kOk;
}

ErrorCode FolderKeyStore::ReadText(const std::wstring& path, std::string& out) const
{
    std::vector<std::uint8_t> bytes;
    ErrorCode rc = ReadAll(*fs_, path, kMaxKeyFileBytes, bytes);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    out.assign(bytes.begin(), bytes.end());
    SecureZero(MutableByteView(bytes));
    return ErrorCode::kOk;
}

ErrorCode FolderKeyStore::WriteKeyFolder(const std::wstring& dir, const std::string& public_pem,
                                         const SecretBytes* private_pem, const std::string& info) const
{
    ErrorCode rc = fs_->EnsureDirectoryTree(dir);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    rc = WriteAll(*fs_, fs_->Join(dir, kPublicFile), AsBytes(public_pem));
    if (rc == ErrorCode::kOk && private_pem != nullptr)
    {
        rc = WriteAll(*fs_, fs_->Join(dir, kPrivateFile), private_pem->view());
    }
    if (rc == ErrorCode::kOk)
    {
        rc = WriteAll(*fs_, fs_->Join(dir, kInfoFile), AsBytes(info));
    }
    if (rc != ErrorCode::kOk)
    {
        fs_->RemoveTree(dir);  // clean-up: never records an error, so the message above is kept
    }
    return rc;
}

ErrorCode FolderKeyStore::Generate(const std::string& name, KeyInfo& out) const
{
    std::unique_ptr<IPrivateKey> key;
    ErrorCode rc = factory_->Generate(key);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    const IPublicKey& public_key = key->public_key();
    KeyInfo info = NewInfo(public_key, name, true);
    const std::wstring dir = fs_->Join(root_, FromUtf8(info.id));
    if (fs_->Exists(dir))
    {
        return SetError(ErrorCode::kIoFailure, "Key ID " + info.id + " already exists");
    }

    SecretBytes private_pem;
    rc = key->ToPem(private_pem);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    std::string public_pem;
    rc = public_key.ToPem(public_pem);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    rc = WriteKeyFolder(dir, public_pem, &private_pem, FormatInfo(info));
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    out = std::move(info);
    return ErrorCode::kOk;
}

ErrorCode FolderKeyStore::ImportPublic(const std::wstring& pem_file, const std::string& name, KeyInfo& out) const
{
    std::string pem;
    ErrorCode rc = ReadText(pem_file, pem);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    std::unique_ptr<IPublicKey> key;
    rc = factory_->PublicFromPem(pem, key);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    rc = factory_->CheckImport(*key);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }

    KeyInfo info = NewInfo(*key, name, false);
    const std::wstring dir = fs_->Join(root_, FromUtf8(info.id));
    if (fs_->Exists(dir))
    {
        return SetError(ErrorCode::kIoFailure, "Key " + info.id + " is already in the key store");
    }
    std::string public_pem;
    rc = key->ToPem(public_pem);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    rc = WriteKeyFolder(dir, public_pem, nullptr, FormatInfo(info));
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    out = std::move(info);
    return ErrorCode::kOk;
}

ErrorCode FolderKeyStore::ExportPublic(const std::string& key_id_hex, const std::wstring& out_dir,
                                       std::wstring& written_path) const
{
    std::wstring dir;
    ErrorCode rc = KeyDir(key_id_hex, dir);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    std::string pem;
    rc = ReadText(fs_->Join(dir, kPublicFile), pem);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }

    rc = fs_->EnsureDirectoryTree(out_dir);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    std::wstring target;
    rc = fs_->FullPath(fs_->Join(out_dir, fs_->FileName(dir) + L".pub.pem"), target);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    rc = WriteAll(*fs_, target, AsBytes(pem));
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    written_path = std::move(target);
    return ErrorCode::kOk;
}

ErrorCode FolderKeyStore::Delete(const std::string& key_id_hex) const
{
    std::wstring dir;
    ErrorCode rc = KeyDir(key_id_hex, dir);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    fs_->RemoveTree(dir);
    if (fs_->Exists(dir))
    {
        return SetError(ErrorCode::kIoFailure, "Cannot delete key folder " + Quote(dir));
    }
    return ErrorCode::kOk;
}

ErrorCode FolderKeyStore::List(std::vector<KeyInfo>& out) const
{
    std::vector<KeyInfo> keys;
    if (!fs_->Exists(root_))
    {
        out.clear();
        return ErrorCode::kOk;
    }
    std::vector<DirectoryEntry> entries;
    ErrorCode rc = fs_->List(root_, entries);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }

    for (const DirectoryEntry& entry : entries)
    {
        if (!entry.is_directory)
        {
            continue;
        }
        const std::string id = ToUtf8(entry.name);
        if (!IsValidKeyIdHex(id))
        {
            continue;
        }
        const std::wstring dir = fs_->Join(root_, entry.name);
        if (!fs_->Exists(fs_->Join(dir, kPublicFile)))
        {
            continue;
        }

        std::unique_ptr<IPublicKey> key;
        rc = LoadPublic(id, key);
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }

        KeyInfo info;
        info.id = id;
        info.has_private = fs_->Exists(fs_->Join(dir, kPrivateFile));
        info.algorithm = key->description();
        std::string text;
        if (ReadText(fs_->Join(dir, kInfoFile), text) == ErrorCode::kOk)  // key.info is optional
        {
            info.name = InfoValue(text, "name");
            info.created = InfoValue(text, "created");
        }
        keys.push_back(std::move(info));
    }
    std::sort(keys.begin(), keys.end(),
              [](const KeyInfo& a, const KeyInfo& b)
              {
                  return a.id < b.id;
              });
    out = std::move(keys);
    return ErrorCode::kOk;
}

ErrorCode FolderKeyStore::LoadPublic(const std::string& key_id_hex, std::unique_ptr<IPublicKey>& out) const
{
    std::wstring dir;
    ErrorCode rc = KeyDir(key_id_hex, dir);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    const std::wstring path = fs_->Join(dir, kPublicFile);
    std::string pem;
    rc = ReadText(path, pem);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    std::unique_ptr<IPublicKey> key;
    rc = factory_->PublicFromPem(pem, key);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    if (ToHex(ByteView(key->key_id())) != ToUtf8(fs_->FileName(dir)))
    {
        return SetError(ErrorCode::kInvalidData,
                        "Corrupted key store: key ID of " + Quote(path) + " does not match its folder");
    }
    out = std::move(key);
    return ErrorCode::kOk;
}

ErrorCode FolderKeyStore::LoadPrivate(const KeyId& key_id, std::unique_ptr<IPrivateKey>& out) const
{
    const std::string id = ToHex(ByteView(key_id));
    const std::wstring path = fs_->Join(fs_->Join(root_, FromUtf8(id)), kPrivateFile);
    if (!fs_->Exists(path))
    {
        return SetError(ErrorCode::kNotFound, "No private key for key ID " + id + " in key store " + ToUtf8(root_));
    }
    std::vector<std::uint8_t> bytes;
    ErrorCode rc = ReadAll(*fs_, path, kMaxKeyFileBytes, bytes);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    SecretBytes pem(bytes.size());  // self-wiping copy; the vector is wiped right away
    std::copy(bytes.begin(), bytes.end(), pem.data());
    SecureZero(MutableByteView(bytes));

    std::unique_ptr<IPrivateKey> key;
    rc = factory_->PrivateFromPem(pem.view(), key);  // as bytes: no unwiped std::string copy of the secret
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    if (key->public_key().key_id() != key_id)
    {
        return SetError(ErrorCode::kInvalidData, "Private key in key store does not match key ID " + id);
    }
    out = std::move(key);
    return ErrorCode::kOk;
}

ErrorCode FolderKeyStore::KeyDir(const std::string& key_id_hex, std::wstring& out) const
{
    std::string id;
    ErrorCode rc = NormalizeKeyIdHex(key_id_hex, id);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    const std::wstring dir = fs_->Join(root_, FromUtf8(id));
    if (!fs_->Exists(dir))
    {
        return SetError(ErrorCode::kNotFound, "Key " + id + " not found in key store " + ToUtf8(root_));
    }
    out = dir;
    return ErrorCode::kOk;
}

}  // namespace folderkeystore
}  // namespace mwr
