#include "bricks/cng/CngRsa.h"

#include <algorithm>
#include <climits>
#include <cstring>
#include <memory>
#include <utility>
#include <windows.h>
#include <wincrypt.h>

#include "bricks/cng/CngCommon.h"
#include "platform/windows/WinError.h"

namespace mwr
{
namespace cng
{

const char kPublicLabel[] = "PUBLIC KEY";
const char kPrivateLabel[] = "PRIVATE KEY";

/// DER encoding of the ASN.1 NULL value: the "parameters" of the rsaEncryption algorithm ID.
static std::uint8_t kAsn1Null[] = {0x05, 0x00};

/// @return true when `text` contains `needle`. PEM text is handled as bytes, so a private key
///         never needs an (unwiped) std::string copy.
static bool Contains(ByteView text, const std::string& needle)
{
    const ByteView pattern = AsBytes(needle);
    return std::search(text.begin(), text.end(), pattern.begin(), pattern.end()) != text.end();
}

/// @brief "-----BEGIN <label>-----" must be present (and no other label, e.g. "ENCRYPTED PRIVATE KEY").
static bool HasPemLabel(ByteView pem, const std::string& label)
{
    return Contains(pem, "-----BEGIN " + label + "-----");
}

/// @brief PEM text -> DER bytes (CryptStringToBinaryA skips the BEGIN/END lines).
static ErrorCode PemToDer(ByteView pem, SecretBytes& out)
{
    if (pem.size() > ULONG_MAX)
    {
        return SetError(ErrorCode::kInvalidData, "PEM text too large");
    }
    const DWORD pem_length = static_cast<DWORD>(pem.size());
    DWORD der_length = 0;
    const char* pem_text = reinterpret_cast<const char*>(pem.data());
    if (!CryptStringToBinaryA(pem_text, pem_length, CRYPT_STRING_BASE64HEADER, nullptr, &der_length, nullptr, nullptr))
    {
        return SetWin32Error(ErrorCode::kInvalidData, "Invalid PEM encoding", GetLastError());
    }
    SecretBytes der(der_length);
    if (!CryptStringToBinaryA(pem_text, pem_length, CRYPT_STRING_BASE64HEADER, der.data(), &der_length, nullptr,
                              nullptr))
    {
        return SetWin32Error(ErrorCode::kInvalidData, "Invalid PEM encoding", GetLastError());
    }
    der.Truncate(der_length);
    out = std::move(der);
    return ErrorCode::kOk;
}

/// @brief DER bytes -> PEM text with 64-character Base64 lines and '\n' line ends.
static ErrorCode DerToPem(ByteView der, const std::string& label, SecretBytes& out)
{
    ErrorCode rc = CheckLength(der.size(), "DER data");
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    DWORD base64_length = 0;
    const DWORD flags = CRYPT_STRING_BASE64 | CRYPT_STRING_NOCR;
    if (!CryptBinaryToStringA(der.data(), Length(der.size()), flags, nullptr, &base64_length))
    {
        return SetWin32Error(ErrorCode::kCryptoFailure, "Base64 encoding failed", GetLastError());
    }
    SecretBytes base64(base64_length);
    if (!CryptBinaryToStringA(der.data(), Length(der.size()), flags, reinterpret_cast<LPSTR>(base64.data()),
                              &base64_length))
    {
        return SetWin32Error(ErrorCode::kCryptoFailure, "Base64 encoding failed", GetLastError());
    }
    base64.Truncate(base64_length);  // excludes the terminating '\0'

    const std::string begin = "-----BEGIN " + std::string(label) + "-----\n";
    const std::string end = "-----END " + std::string(label) + "-----\n";
    SecretBytes pem(begin.size() + base64.size() + end.size());
    std::memcpy(pem.data(), begin.data(), begin.size());
    std::memcpy(pem.data() + begin.size(), base64.data(), base64.size());
    std::memcpy(pem.data() + begin.size() + base64.size(), end.data(), end.size());
    out = std::move(pem);
    return ErrorCode::kOk;
}

/// @brief Two-call CryptEncodeObjectEx into a self-wiping buffer (no LocalAlloc copy of secrets).
static ErrorCode EncodeObject(LPCSTR struct_type, const void* value, const std::string& what, SecretBytes& out)
{
    DWORD length = 0;
    if (!CryptEncodeObjectEx(X509_ASN_ENCODING, struct_type, value, 0, nullptr, nullptr, &length))
    {
        return SetWin32Error(ErrorCode::kCryptoFailure, "Cannot encode " + std::string(what), GetLastError());
    }
    SecretBytes encoded(length);
    if (!CryptEncodeObjectEx(X509_ASN_ENCODING, struct_type, value, 0, nullptr, encoded.data(), &length))
    {
        return SetWin32Error(ErrorCode::kCryptoFailure, "Cannot encode " + std::string(what), GetLastError());
    }
    encoded.Truncate(length);
    out = std::move(encoded);
    return ErrorCode::kOk;
}

/// @brief Two-call CryptDecodeObjectEx into a self-wiping buffer. The decoded structure may hold
///        pointers into the same buffer, so the buffer must outlive every use of the structure.
static ErrorCode DecodeObject(LPCSTR struct_type, ByteView der, const std::string& what, SecretBytes& out)
{
    ErrorCode rc = CheckLength(der.size(), what);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    DWORD length = 0;
    if (!CryptDecodeObjectEx(X509_ASN_ENCODING, struct_type, der.data(), Length(der.size()), 0, nullptr, nullptr,
                             &length))
    {
        return SetWin32Error(ErrorCode::kInvalidData, "Invalid " + std::string(what), GetLastError());
    }
    SecretBytes decoded(length);
    if (!CryptDecodeObjectEx(X509_ASN_ENCODING, struct_type, der.data(), Length(der.size()), 0, nullptr, decoded.data(),
                             &length))
    {
        return SetWin32Error(ErrorCode::kInvalidData, "Invalid " + std::string(what), GetLastError());
    }
    out = std::move(decoded);
    return ErrorCode::kOk;
}

/// @brief Exports a CNG key in the given blob format (two-call BCryptExportKey).
static ErrorCode ExportKey(BCRYPT_KEY_HANDLE key, LPCWSTR blob_type, SecretBytes& out)
{
    ULONG size = 0;
    NTSTATUS status = BCryptExportKey(key, nullptr, blob_type, nullptr, 0, &size, 0);
    if (!BCRYPT_SUCCESS(status))
    {
        return SetNtStatusError("BCryptExportKey (size)", status);
    }
    SecretBytes blob(size);
    status = BCryptExportKey(key, nullptr, blob_type, blob.data(), size, &size, 0);
    if (!BCRYPT_SUCCESS(status))
    {
        return SetNtStatusError("BCryptExportKey", status);
    }
    blob.Truncate(size);
    out = std::move(blob);
    return ErrorCode::kOk;
}

// ------------------------------------------------------------------------------------ RsaPublicKey

class RsaPublicKey final : public IPublicKey
{
public:
    /// @brief Builds the key from SPKI DER bytes (computes the key ID, imports into CNG).
    static ErrorCode FromSpkiDer(ByteView der, std::unique_ptr<RsaPublicKey>& out)
    {
        SecretBytes decoded;
        ErrorCode rc = DecodeObject(X509_PUBLIC_KEY_INFO, der, "SubjectPublicKeyInfo", decoded);
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }
        auto* info = reinterpret_cast<CERT_PUBLIC_KEY_INFO*>(decoded.data());
        if (info->Algorithm.pszObjId == nullptr || std::strcmp(info->Algorithm.pszObjId, szOID_RSA_RSA) != 0)
        {
            return SetError(ErrorCode::kInvalidData, "Public key is not RSA");
        }

        // Key ID over the canonical DER re-encoding, so equal keys always get equal IDs.
        SecretBytes canonical;
        rc = EncodeObject(X509_PUBLIC_KEY_INFO, info, "SubjectPublicKeyInfo", canonical);
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }
        Sha256Digest digest{};
        rc = Sha256(canonical.view(), digest);
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }
        KeyId key_id{};
        std::memcpy(key_id.data(), digest.data(), key_id.size());

        // CERT_PUBLIC_KEY_INFO -> CNG key
        UniqueKey key;
        if (!CryptImportPublicKeyInfoEx2(X509_ASN_ENCODING, info, 0, nullptr, key.Put()))
        {
            return SetWin32Error(ErrorCode::kInvalidData, "Cannot import RSA public key", GetLastError());
        }
        DWORD bits = 0;
        ULONG got = 0;
        const NTSTATUS status =
            BCryptGetProperty(key.get(), BCRYPT_KEY_LENGTH, reinterpret_cast<PUCHAR>(&bits), sizeof(bits), &got, 0);
        if (!BCRYPT_SUCCESS(status))
        {
            return SetNtStatusError("BCryptGetProperty(KeyLength)", status);
        }

        const ByteView canonical_view = canonical.view();
        out.reset(new RsaPublicKey(std::move(key), key_id, bits,
                                   std::vector<std::uint8_t>(canonical_view.begin(), canonical_view.end())));
        return ErrorCode::kOk;
    }

    RsaPublicKey(RsaPublicKey&&) noexcept = default;
    RsaPublicKey& operator=(RsaPublicKey&&) noexcept = default;

    std::uint8_t wrap_algorithm() const noexcept override
    {
        return CngRsaKeyFactory::kId;
    }
    const KeyId& key_id() const noexcept override
    {
        return key_id_;
    }
    std::string description() const override
    {
        return "RSA-" + std::to_string(bit_length_);
    }
    std::uint32_t bit_length() const noexcept
    {
        return bit_length_;
    }

    ErrorCode ToPem(std::string& out) const override
    {
        SecretBytes pem;
        ErrorCode rc = DerToPem(ByteView(spki_der_), kPublicLabel, pem);
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }
        out.assign(reinterpret_cast<const char*>(pem.data()), pem.size());
        return ErrorCode::kOk;
    }

    /// @brief RSA-OAEP (SHA-256, MGF1-SHA-256, empty label).
    ErrorCode Wrap(ByteView secret, std::vector<std::uint8_t>& wrapped) const override
    {
        if (!key_.valid())
        {
            return SetError(ErrorCode::kInternalError, "RSA public key is not initialized (moved from?)");
        }
        ErrorCode rc = CheckLength(secret.size(), "RSA plaintext");
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }
        // CNG uses the same hash for OAEP and MGF1 -> SHA-256 / MGF1-SHA-256.
        BCRYPT_OAEP_PADDING_INFO padding{BCRYPT_SHA256_ALGORITHM, nullptr, 0};
        ULONG needed = 0;
        NTSTATUS status = BCryptEncrypt(key_.get(), InputPointer(secret), Length(secret.size()), &padding, nullptr, 0,
                                        nullptr, 0, &needed, BCRYPT_PAD_OAEP);
        if (!BCRYPT_SUCCESS(status))
        {
            return SetNtStatusError("RSA-OAEP size query", status);
        }

        std::vector<std::uint8_t> out(needed);
        status = BCryptEncrypt(key_.get(), InputPointer(secret), Length(secret.size()), &padding, nullptr, 0,
                               out.data(), needed, &needed, BCRYPT_PAD_OAEP);
        if (!BCRYPT_SUCCESS(status))
        {
            return SetNtStatusError("RSA-OAEP encryption", status);
        }
        out.resize(needed);
        wrapped = std::move(out);
        return ErrorCode::kOk;
    }

private:
    RsaPublicKey(UniqueKey key, KeyId key_id, std::uint32_t bit_length, std::vector<std::uint8_t> spki_der) noexcept
        : key_(std::move(key)), key_id_(key_id), bit_length_(bit_length), spki_der_(std::move(spki_der))
    {}

    UniqueKey key_;  ///< CNG key handle.
    KeyId key_id_{};
    std::uint32_t bit_length_ = 0;
    std::vector<std::uint8_t> spki_der_;  ///< Canonical DER SubjectPublicKeyInfo.
};

static ErrorCode PublicFromPemText(ByteView pem, std::unique_ptr<RsaPublicKey>& out)
{
    if (Contains(pem, "PRIVATE KEY"))
    {
        return SetError(ErrorCode::kInvalidData, "File contains a private key - a public key was expected");
    }
    if (!HasPemLabel(pem, kPublicLabel))
    {
        return SetError(ErrorCode::kInvalidData, "Not a PEM public key (missing '-----BEGIN PUBLIC KEY-----')");
    }
    SecretBytes der;
    ErrorCode rc = PemToDer(pem, der);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    return RsaPublicKey::FromSpkiDer(der.view(), out);
}

// ----------------------------------------------------------------------------------- RsaPrivateKey

class RsaPrivateKey final : public IPrivateKey
{
public:
    /// @brief Wraps a CNG key pair handle and derives its public key.
    static ErrorCode FromHandle(UniqueKey key, std::unique_ptr<IPrivateKey>& out)
    {
        // Public half: CNG public blob -> PKCS#1 RSAPublicKey -> SubjectPublicKeyInfo (NULL parameters).
        SecretBytes public_blob;
        ErrorCode rc = ExportKey(key.get(), BCRYPT_RSAPUBLIC_BLOB, public_blob);
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }
        SecretBytes pkcs1;
        rc = EncodeObject(CNG_RSA_PUBLIC_KEY_BLOB, public_blob.data(), "RSA public key", pkcs1);
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }

        CERT_PUBLIC_KEY_INFO spki{};
        spki.Algorithm.pszObjId = const_cast<LPSTR>(szOID_RSA_RSA);
        spki.Algorithm.Parameters.cbData = sizeof(kAsn1Null);
        spki.Algorithm.Parameters.pbData = kAsn1Null;
        spki.PublicKey.cbData = static_cast<DWORD>(pkcs1.size());
        spki.PublicKey.pbData = pkcs1.data();
        spki.PublicKey.cUnusedBits = 0;
        SecretBytes spki_der;
        rc = EncodeObject(X509_PUBLIC_KEY_INFO, &spki, "SubjectPublicKeyInfo", spki_der);
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }

        std::unique_ptr<RsaPublicKey> public_key;
        rc = RsaPublicKey::FromSpkiDer(spki_der.view(), public_key);
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }
        if (public_key->bit_length() < CngRsaKeyFactory::kMinBits)
        {
            return SetError(ErrorCode::kInvalidData, "RSA key too short (at least 2048 bits required)");
        }
        out.reset(new RsaPrivateKey(std::move(key), std::move(*public_key)));
        return ErrorCode::kOk;
    }

    const IPublicKey& public_key() const noexcept override
    {
        return public_key_;
    }

    /// @brief PKCS#8 PEM ("-----BEGIN PRIVATE KEY-----").
    ErrorCode ToPem(SecretBytes& out) const override
    {
        SecretBytes blob;
        ErrorCode rc = ExportKey(key_.get(), BCRYPT_RSAFULLPRIVATE_BLOB, blob);
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }
        SecretBytes pkcs1;
        rc = EncodeObject(CNG_RSA_PRIVATE_KEY_BLOB, blob.data(), "RSA private key", pkcs1);
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }

        CRYPT_PRIVATE_KEY_INFO info{};
        info.Version = 0;
        info.Algorithm.pszObjId = const_cast<LPSTR>(szOID_RSA_RSA);
        info.Algorithm.Parameters.cbData = sizeof(kAsn1Null);
        info.Algorithm.Parameters.pbData = kAsn1Null;
        info.PrivateKey.cbData = static_cast<DWORD>(pkcs1.size());
        info.PrivateKey.pbData = pkcs1.data();
        info.pAttributes = nullptr;
        SecretBytes pkcs8;
        rc = EncodeObject(PKCS_PRIVATE_KEY_INFO, &info, "PKCS#8 private key", pkcs8);
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }
        return DerToPem(pkcs8.view(), kPrivateLabel, out);
    }

    ErrorCode Unwrap(ByteView wrapped, SecretBytes& secret) const override
    {
        if (!key_.valid())
        {
            return SetError(ErrorCode::kInternalError, "RSA private key is not initialized (moved from?)");
        }
        BCRYPT_OAEP_PADDING_INFO padding{BCRYPT_SHA256_ALGORITHM, nullptr, 0};
        // The plaintext is never longer than the modulus, so one call with a modulus-sized buffer is
        // enough. (A separate size query would already fail on a modified ciphertext.)
        const std::size_t modulus_bytes = (public_key_.bit_length() + 7) / 8;
        if (wrapped.size() != modulus_bytes)
        {
            return SetError(ErrorCode::kAuthFailure,
                            "Encrypted session key does not match the size of the private key");
        }
        SecretBytes out(modulus_bytes);
        ULONG needed = 0;
        const NTSTATUS status = BCryptDecrypt(key_.get(), InputPointer(wrapped), Length(wrapped.size()), &padding,
                                              nullptr, 0, out.data(), Length(out.size()), &needed, BCRYPT_PAD_OAEP);
        if (!BCRYPT_SUCCESS(status))
        {
            return SetError(ErrorCode::kAuthFailure,
                            "Cannot recover the session key - wrong private key or modified header");
        }
        out.Truncate(needed);
        secret = std::move(out);
        return ErrorCode::kOk;
    }

private:
    RsaPrivateKey(UniqueKey key, RsaPublicKey public_key) noexcept
        : key_(std::move(key)), public_key_(std::move(public_key))
    {}

    UniqueKey key_;            ///< CNG key pair handle.
    RsaPublicKey public_key_;  ///< Same modulus/exponent, imported as a public key.
};

// -------------------------------------------------------------------------------- CngRsaKeyFactory

ErrorCode CngRsaKeyFactory::Generate(std::unique_ptr<IPrivateKey>& out) const
{
    UniqueAlgorithm algorithm;
    ErrorCode rc = OpenAlgorithm(BCRYPT_RSA_ALGORITHM, 0, algorithm);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }

    UniqueKey key;
    NTSTATUS status = BCryptGenerateKeyPair(algorithm.get(), key.Put(), kDefaultBits, 0);
    if (BCRYPT_SUCCESS(status))
    {
        status = BCryptFinalizeKeyPair(key.get(), 0);
    }
    if (!BCRYPT_SUCCESS(status))
    {
        return SetNtStatusError("RSA key generation", status);
    }
    return RsaPrivateKey::FromHandle(std::move(key), out);
}

ErrorCode CngRsaKeyFactory::PublicFromPem(const std::string& pem, std::unique_ptr<IPublicKey>& out) const
{
    std::unique_ptr<RsaPublicKey> key;
    ErrorCode rc = PublicFromPemText(AsBytes(pem), key);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    out = std::move(key);
    return ErrorCode::kOk;
}

ErrorCode CngRsaKeyFactory::PrivateFromPem(ByteView pem, std::unique_ptr<IPrivateKey>& out) const
{
    if (!HasPemLabel(pem, kPrivateLabel) || HasPemLabel(pem, "ENCRYPTED PRIVATE KEY"))
    {
        return SetError(ErrorCode::kInvalidData,
                        "Not an unencrypted PKCS#8 private key ('-----BEGIN PRIVATE KEY-----')");
    }
    SecretBytes der;
    ErrorCode rc = PemToDer(pem, der);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }

    // PKCS#8 PrivateKeyInfo -> algorithm ID + PKCS#1 RSAPrivateKey
    SecretBytes info_buffer;
    rc = DecodeObject(PKCS_PRIVATE_KEY_INFO, der.view(), "PKCS#8 private key", info_buffer);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    auto* info = reinterpret_cast<CRYPT_PRIVATE_KEY_INFO*>(info_buffer.data());
    if (info->Algorithm.pszObjId == nullptr || std::strcmp(info->Algorithm.pszObjId, szOID_RSA_RSA) != 0)
    {
        return SetError(ErrorCode::kInvalidData, "Private key is not RSA");
    }

    // PKCS#1 RSAPrivateKey -> CNG key blob -> CNG key
    SecretBytes blob;
    rc = DecodeObject(CNG_RSA_PRIVATE_KEY_BLOB, ByteView(info->PrivateKey.pbData, info->PrivateKey.cbData),
                      "RSA private key", blob);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    if (blob.size() < sizeof(BCRYPT_RSAKEY_BLOB))
    {
        return SetError(ErrorCode::kInvalidData, "Invalid RSA private key");
    }
    const auto* blob_header = reinterpret_cast<const BCRYPT_RSAKEY_BLOB*>(blob.data());
    const LPCWSTR blob_type =
        blob_header->Magic == BCRYPT_RSAFULLPRIVATE_MAGIC ? BCRYPT_RSAFULLPRIVATE_BLOB : BCRYPT_RSAPRIVATE_BLOB;

    UniqueAlgorithm algorithm;
    rc = OpenAlgorithm(BCRYPT_RSA_ALGORITHM, 0, algorithm);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    UniqueKey key;
    const NTSTATUS status =
        BCryptImportKeyPair(algorithm.get(), nullptr, blob_type, key.Put(), blob.data(), Length(blob.size()), 0);
    if (!BCRYPT_SUCCESS(status))
    {
        return SetNtStatusError("Import RSA private key", status);
    }
    return RsaPrivateKey::FromHandle(std::move(key), out);
}

ErrorCode CngRsaKeyFactory::CheckImport(const IPublicKey& key) const
{
    // dynamic_cast returns nullptr (no crash) when the key was made by another brick.
    const auto* rsa = dynamic_cast<const RsaPublicKey*>(&key);
    if (rsa == nullptr)
    {
        return SetError(ErrorCode::kInvalidData, "Key is not an RSA key of this brick");
    }
    if (rsa->bit_length() < kMinBits)
    {
        return SetError(ErrorCode::kInvalidData, "RSA key too short (at least 2048 bits required)");
    }
    return ErrorCode::kOk;
}

}  // namespace cng
}  // namespace mwr
