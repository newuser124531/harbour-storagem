# Third-party notices

The original DriveFish code is licensed under [GPL-3.0](LICENSE). The components below keep their own licence and copyright notices. The native build packages upstream notices under `/usr/share/harbour-megafish/sdk-notices/`, using the original application resource path.

| Component | Use and terms |
| --- | --- |
| [MEGA C++ SDK](https://github.com/meganz/sdk), v10.22.0 | BSD-2-Clause. Statically linked into the SDK helpers. The revision is in [mega-sdk.lock](third_party/mega-sdk.lock). The build ships the notices and identifies the local transport patch. |
| [Crypto++](https://www.cryptopp.com/), 8.9.0 | Its upstream notice distinguishes public-domain source from Boost Software License 1.0 for the compilation and identifies file-level exceptions. Linked into the SDK helpers. |
| [libsodium](https://github.com/jedisct1/libsodium), 1.0.22 | ISC with file-level notices. Statically linked into the SDK helpers and the application. |
| [libuv](https://libuv.org/), 1.53.0 | MIT with file-level notices. The verified archive and notices are retained for provenance. The standard SDK build disables libuv integration. |
| [libheif](https://github.com/strukturag/libheif), 1.23.7 | LGPL-3.0-or-later for the library, with MIT terms for upstream wrappers and examples. DriveFish packages the shared library and builds without the upstream applications. |
| [libde265](https://github.com/strukturag/libde265), 1.1.3 | LGPL-3.0-or-later for the library. DriveFish packages the shared decoder library. |
| [LibRaw](https://www.libraw.org/), 0.22.3 | The shared library is distributed under LibRaw’s LGPL-2.1 option. The package retains its alternative CDDL text and upstream component notices, including the BSD and MIT attributions. |
| [Lucide](https://lucide.dev/) | The bundled font subset retains the ISC and Feather terms in [the font notice](qml/assets/lucide-LICENSE.txt). |
| [Sailfish app icon template](https://sailfishos.org/design/icons/) | Launcher outline adapted from Jolla Ltd’s template under [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/). The outline was rotated and recoloured. The cloud-fish mark and red badge are separate artwork. |
| Qt, Sailfish Silica, libsailfishapp, Sailfish Secrets, GStreamer and the platform libraries | Provided by the Sailfish runtime. The build records the SDK package inventory and linked-library evidence. Platform packages keep their own terms. |

Part of the separate Secrets test fixture was adapted from the project owner’s NordPassFish application. The source comments retain that provenance.

The image decoder loads shared libraries from its own directory using `$ORIGIN`. The release includes their unchanged, verified source archives, exact build flags and native wrapper source in the `corresponding-source` asset. See [dependencies and source distribution](docs/DEPENDENCIES.md).

MEGA and Sailfish marks remain with their owners. An open-source software licence does not grant permission to redistribute cloud content or grant patent or trademark rights for formats, services or branding.
