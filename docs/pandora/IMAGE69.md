# Pandora image 69 source baseline

Image 69 was built from the Pandora iOS Hyper workspace. Its recorded SHA-256 is
`15d84c2d14fe9f70f95e6bf3fe0ff19fd49744c46c118b0a1ff837311520a543`. The image itself is excluded.

- [XNU delta](patches/xnu-12377-hakios.patch) applies to the assembled HakiOS XNU tree at `41a643fc8a55aa39f17e6a5396b7d11bc352918d` (Apple XNU `xnu-12377.121.6`, with the iOS Hyper overlay and patches). The tracked kernel files changed from that base and the new QRTR header are also copied verbatim under [xnu-source](xnu-source), preserving their XNU paths.
- [UEFI delta](patches/xnu-uefi.patch) applies to xnu-uefi at `5dd464ab23244c43152df4ee8aa6db27c9975c21`. The Pandora template omits the local device identity.
- The UI scheduling portion comes from [iOS Hyper commit 68d7f49](https://github.com/melvincarroz/ios-hyper/commit/68d7f49a63f87a70741d1a5d2f48c63fb7e8e46b), which credits UniXNU under the BSD-2-Clause-Patent license.
- [STATUS.md](STATUS.md) records the diagnostics. Image 69 still exhibits UI stutter and has a read-only rear display probe. Call downlink remains unresolved.

Private inputs, logs, generated board headers, firmware, and build outputs are excluded. This commit archives sources and was not rebuilt.
