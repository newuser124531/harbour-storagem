# Third-party notices

The original Newuser Storage M code is licensed under [GPL-3.0](LICENSE). The components below keep their own licence and copyright notices. The native build packages upstream notices under `/usr/share/harbour-storagem/sdk-notices/`.

| Component | Use and terms |
| --- | --- |
| [MEGA C++ SDK](https://github.com/meganz/sdk), v10.24.0 | BSD-2-Clause. Copyright © 2013, Mega Limited. Statically linked into the SDK helper. The build checks the vendored licence against the pinned source and ships the original notices. [Licence](third_party/MEGA-SDK-LICENSE) · [SDK lock](third_party/mega-sdk.lock) |
| [Crypto++](https://www.cryptopp.com/), 8.9.0 | Its upstream notice distinguishes public-domain source from Boost Software License 1.0 for the compilation and identifies file-level exceptions. Linked into the SDK helpers. |
| [libsodium](https://github.com/jedisct1/libsodium), 1.0.22 | ISC with file-level notices. Statically linked into the SDK helpers and the application. |
| [libuv](https://libuv.org/), 1.53.0 | MIT with file-level notices. The verified archive and notices are retained for provenance. The standard SDK build disables libuv integration. |
| [ICU](https://icu.unicode.org/), 79.1 | Unicode-3.0. The Store worker links the pinned build statically. Its notices and exact source ship in the Store candidate’s release materials. The full build uses Sailfish’s ICU. |
| [LibRaw](https://www.libraw.org/), 0.22.3 with security patches | The shared library is distributed under LibRaw’s LGPL-2.1 option. The package retains its alternative CDDL text and upstream component notices, including the BSD and MIT attributions. The corresponding source includes the exact patches. |
| [MuPDF](https://mupdf.com/), 1.28.7 | AGPL-3.0-or-later. Copyright Artifex Software, Inc. The Harbour candidate statically links the PDF reader under GPLv3 and AGPLv3 section 13. MuPDF’s embedded fonts and decoder components retain their own licence notices. The RPM includes the upstream notices, and the corresponding-source asset contains the verified archive and build scripts. |
| [Lucide](https://lucide.dev/) | The bundled font subset retains the ISC and Feather terms in [the font notice](qml/assets/lucide-LICENSE.txt). |
| [Sailfish app icon template](https://sailfishos.org/design/icons/) | Launcher outline adapted from Jolla Ltd’s template under [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/). The outline was rotated and recoloured. The cloud and red letter badge are original artwork. |
| Qt, Sailfish Silica, libsailfishapp, Sailfish Secrets, GStreamer, and the platform libraries | Provided by the Sailfish runtime. The build records the SDK package inventory and linked-library evidence. Platform packages keep their own terms. |

The RAW decoder loads LibRaw from its own directory using `$ORIGIN`. The release includes the verified LibRaw source archive, patch series, build script, and native wrapper source in the `corresponding-source` asset. [Dependencies and source distribution](docs/DEPENDENCIES.md)

MEGA and Sailfish marks remain with their owners. An open-source software licence does not grant permission to redistribute cloud content or grant patent or trademark rights for formats, services, or branding.
