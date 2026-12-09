# Security

English · [Tiếng Việt](../vi/SECURITY.md) · [Documentation index](../README.md)

| Mechanism | Purpose |
| --- | --- |
| Random 64-byte Session Key per file, random IV per chunk | No key or IV is ever reused |
| RSA-3072 OAEP-SHA256; the encrypted Session Key is in the Header | Only the Private Key holder can recover the Session Key |
| HMAC-SHA256 over the Header, the chunk index and the final-chunk flag | Detects modification, reordering, truncation, a dropped final chunk |
| MAC checked **before** decryption, constant-time comparison | Prevents padding-oracle and timing attacks |
| Entry path checks (`..`, `:`, `\`, device names, leaving the root folder) | Prevents path traversal |
| Write to staging, then move; `SecretBytes` wipes keys from memory after use | No partial files, no keys left in RAM |

Overall security is about 128 bits, limited by RSA-3072. Why each algorithm and parameter was chosen: [DESIGN_RATIONALE.md](DESIGN_RATIONALE.md). Checks performed on decryption: [FORMAT_SPEC.md §7](FORMAT_SPEC.md#7-decryption-rules).

## What is not protected

- **Private Keys are stored without a password** (unencrypted PKCS#8). Anyone who can read the keystore folder can decrypt every archive sent to that key; protect the folder.
- **The Header is not encrypted:** the algorithms, the recipient's Key ID, the total size and the entry count can be read without a key. File names, content and metadata are encrypted.
- **No sender signature:** the recipient knows the file was not modified, but not who created it.

These points and the other findings (F-01…F-09) are listed in [EVALUATION_REPORT.md](EVALUATION_REPORT.md#4-findings).

## Archives without MAC (`--no-mac`)

`MiniWinrar encrypt --no-mac` writes `SymAlgo 3`: AES-256-CBC only, **without HMAC**. The content is still confidential (nobody can read it without the Private Key), but **nothing protects it against modification**. Both `encrypt` and `decrypt` print a warning, and `MiniWinrar info` shows `SymAlgo 3`. The default (no option) is still AES-256-CBC + HMAC-SHA256.

What changes without the MAC:

| Risk | Meaning |
| --- | --- |
| Silent corruption | A changed byte decrypts to wrong data, and `decrypt` still succeeds |
| CBC malleability | Flipping a bit of the ciphertext flips the same bit in the next plaintext block: an attacker can change content in a predictable way without the key |
| Padding oracle | `decrypt` reports bad padding as a separate error (`Invalid padding in chunk N`); someone who can submit modified files and see the result can recover plaintext without the key |
| Header, order, truncation | The Header, the chunk order and the final chunk are not authenticated |

Measured with `x64 Release` on a 2.9 MB text file (one bit flipped or bytes cut, then `decrypt`):

| Damage | `--compression none` | `--compression deflate` |
| --- | --- | --- |
| Flip a ciphertext bit | **exit 0, wrong data written** | exit 2 (compressed stream broken) |
| Flip a bit of the IV | exit 2 (entry record broken) | exit 2 |
| Flip the last byte | exit 2 (padding) | exit 2 (padding) |
| Flip the Session Key | exit 4 (RSA-OAEP) | exit 4 |
| Flip the File Size field | exit 2 (size check) | exit 2 |
| Cut the last byte / everything after the Header | exit 2 | exit 2 |

With `deflate`, most damage happens to break the compressed stream. That is luck, not a guarantee: a change in a stored (uncompressed) region, or a carefully crafted change, can still pass. The first row was checked on purpose during verification (see `docs/vi/VERIFICATION_LOG.md`, section 26).

Use `--no-mac` only when integrity is guaranteed some other way (for example, a signed checksum of the `.mwr` file sent separately).
