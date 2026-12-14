# Packaging the light engine

The standalone source archive contains build scripts, editable sources, compact ranking parameters, spelling tables, tests, practice material and media. Its dependencies can be acquired before an offline build. See [NOTICE.md](../NOTICE.md) for the licenses and data modifications.

## Stage into a package root

Provide the two [pinned input archives](../docs/setup.md#updates-and-offline-builds) in `build/cache/`. Work as a regular user. For a local example on Arch, run the following from the extracted project directory.

```bash
./build.sh
pkgdir=$(mktemp -d)
DESTDIR="$pkgdir" cmake --install build/cmake --prefix /usr
find "$pkgdir" -type f | sort
```

The CMake target installs the plugin in `usr/lib/fcitx5`, the registration files under `usr/share/fcitx5/{addon,inputmethod}`, and runtime data in `usr/share/fcitx5/arabizi`. It includes two Classic UI themes, the scalable icon and license notices. CMake leaves `Library=arabizi` intact so the system loader can find it. The user installer substitutes the absolute private path only for a local installation.

A distribution should use its own package manager to install or remove those staged files. Do not call `setup.py`, alter an existing user profile or restart a desktop from a package hook. Let each user enable **Egyptian Arabizi** in their current input group. A user-level installation of the same ID takes precedence and should be removed before testing system packages.

## Build phases

For builders that separate the build and test stages, the following commands show the underlying steps. Use a private build HOME. No step below contacts the network.

```bash
python3 -I tools/data.py
cmake -S . -B build/cmake -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX=/usr -DCMAKE_INSTALL_LIBDIR=lib
cmake --build build/cmake --parallel 4
python3 -I tools/data.py --compile
ctest --test-dir build/cmake --output-on-failure
```

The compiled trie and aligned dialect counts are generated locally. The package must preserve the dictionary and dialect notices. The inference worker is separate from the CMake install target and has no role in producing a light package. Do not include its downloads or compiled vocabulary.

## Source release

Use `./tools/source.sh` in a clean, reviewed checkout. Verify from the project root with the commands below. An archive includes its own top-level directory.

```bash
(cd dist && sha256sum --check omarchy-arabizi-source.tar.gz.sha256)
tmp=$(mktemp -d)
tar -xzf dist/omarchy-arabizi-source.tar.gz -C "$tmp"
cd "$tmp/omarchy-arabizi"
./build.sh --fetch
./tools/test.sh
```

Publish only after reviewing the file list, test results and the applicable data notices.
