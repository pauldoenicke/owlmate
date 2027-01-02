# Building

## Requirements

| Tool | Version | Notes |
|---|---|---|
| Qt | 6.12 or newer | Qt Quick with Controls, Dialogs and Shapes, Qt Svg and Qt Network, plus Qt Test for the tests. All of them are part of the basic installation. The packages use 6.12.1 |
| CMake | 3.25 or newer | The AppImage needs CPack 4.2 or newer |
| Compiler | C++20 and C | MinGW-w64 15.1 on Windows, see below |
| Ninja | any | Not needed for iOS, which uses Xcode |
| Node.js | any | Only for the tests of the browser engine and of the connections in the browser |
| OpenSSL 3 | any | Only for the AppImage, which contains it |
| Perl, make | any | Only for Android, to build OpenSSL. The build machine has to run Linux or macOS |

**Windows:** The build stops with any compiler other than MinGW. The MSVC runtime is proprietary and must not be part of a GPL package.

## Desktop

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
```

```bash
cmake --build build
```

```bash
ctest --test-dir build --output-on-failure
```

Some tests do not run on every system. They are built everywhere, but listed as disabled where they cannot work, see `tests/CMakeLists.txt`:

- `app.presentation` and all `app.friend_*` except `app.friend_text` run only on Linux. Each of the two players needs a data folder, set with `XDG_DATA_HOME`, which Qt ignores on Windows and macOS.
- `engine.engine_updater` and `app.stockfish.stockfish_versions` do not run on Windows, because their versions of Stockfish are shell scripts.

The tests of the user interface never touch the settings and data of the user. On Windows and macOS, their data is in the folder that Qt keeps for tests (`qttest`).

On Windows, the tests of the user interface need `QT_QPA_FONTDIR` with the path of a folder that contains some fonts, for example copies of Arial and Segoe UI. Without a screen, Qt does not find those of Windows. The app itself needs no such setting.

The Windows version can also be built and tested on Linux with [Wine](https://www.winehq.org), using the compiler of the packages. Install Qt with `aqt install-qt windows desktop 6.12.1 win64_mingw` and `aqt install-tool windows desktop tools_mingw1510 qt.tools.win64_mingw1510`, and unpack CMake and Ninja for Windows. Put the `bin` folders of all of them into `WINEPATH`, then run the commands above with `wine` in front. Wine 11 needs some help:

- Configure with `-DCMAKE_RC_FLAGS=--use-temp-file`, otherwise `windres` cannot start the compiler.
- `cmd.exe` cannot run the nested command that builds Mbed TLS. In `build.ninja`, remove `cmd.exe /C "…"` around `POST_BUILD` and keep what is inside.
- Wine ignores variables with `QT_` from outside. Set them inside: `wine cmake -E env QT_QPA_FONTDIR=D:/fonts ctest --test-dir build --output-on-failure`.
- Lock files, links and refused connections do not behave as on Windows. `app.files`, `app.old_name_takeover`, `app.search`, `app.update.app_updater`, `app.update.app_updates`, `engine.archive`, `sources.chesscom.http_client`, `sources.search.game_search` and `sources.game_source` fail for that reason, and locks left by `app.files` disturb the tests after it.

What passes there can still fail on Windows, and the other way round.

If CMake does not find Qt, add `-DCMAKE_PREFIX_PATH=/path/to/Qt/6.12.1/<kit>`.

| CMake option | Default | Meaning |
|---|---|---|
| `APP_VERSION` | `0.0.0` | Version of the app and its packages, set by the release workflow |
| `BUNDLE_STOCKFISH` | `ON` | Download Stockfish. `OFF` builds faster and offline, but without an engine and without packages |
| `STOCKFISH_EMBEDDED_TEST` | `ON` | On Linux, also build and test Stockfish as a library, as on iOS |
| `STOCKFISH_WEB_TEST` | empty | Browser variants to test with Node.js: `lite`, `full` or `"lite;full"` |
| `STOCKFISH_DOWNLOADS` | `<build>/downloads` | Folder for the downloaded archives, can be shared by several builds |
| `WEBRTC_DOWNLOADS` | `<build>/downloads` | The same for libdatachannel and its parts |

The first configuration downloads the official Stockfish for the target, about 80 MB, and for the browser variants the npm package, about 160 MB. `cmake/StockfishVersion.cmake` defines version and SHA-256 checksums. The build stops if a checksum is wrong.

Except for the browser, it also downloads the source code of libdatachannel, libjuice, usrsctp, plog and Mbed TLS, about 60 MB. `cmake/WebRtc.cmake` defines their versions and checksums. Compiling them takes about 45 seconds with four processors, once per build folder.

A failed download is tried again up to four times within about a minute, because servers sometimes refuse requests for a moment. After that, configuring stops and names the address and the reason. A wrong checksum stops it at once. Files that are already there with the right checksum are not loaded again.

Pictures of the user interface in all important window sizes, in light and dark, without opening a window. With `search`, `analysis`, `coach`, `desktop`, `stockfish`, `update`, `friend` or `presentation` as a second argument, only that part is included. Analysis and coach use the real Stockfish and need about a minute each:

```bash
cmake --build build --target screenshots
QT_QUICK_BACKEND=software build/tests/app/screenshots <folder>
```

The pictures of the README in `docs/images/` come from there as well, reduced to 256 colors. Renew them when the views they show change.

## Android, iOS and browser

These targets are cross-compiled. Use the `qt-cmake` of the target kit and pass the Qt of the build machine as `QT_HOST_PATH`.

| Target | Qt kit | Also required | Runs on |
|---|---|---|---|
| Android | `android_arm64_v8a` | NDK 30.0.16248370, platform `android-37.0`, JDK 21 | Android 10 or newer, arm64 |
| iOS | `ios_device` | macOS with Xcode | iPhone and iPad |
| Browser | `wasm_singlethread` | Emscripten 5.0.5 | Browsers with WebAssembly |

Android:

```bash
<Qt>/android_arm64_v8a/bin/qt-cmake -S . -B build-android -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DQT_HOST_PATH=<Qt>/gcc_64 -DANDROID_SDK_ROOT=<SDK> -DANDROID_NDK_ROOT=<NDK> \
  -DQT_ANDROID_DEPLOYMENT_TYPE=Debug
cmake --build build-android --target apk
```

Without `QT_ANDROID_DEPLOYMENT_TYPE=Debug` the APK stays unsigned and Android refuses to install it.

iOS, without a signature:

```bash
<Qt for iOS>/bin/qt-cmake -S . -B build-ios -G Xcode -DQT_HOST_PATH=<Qt>/macos
cmake --build build-ios --config Release --target OwlMate -- -sdk iphoneos CODE_SIGNING_ALLOWED=NO
```

Browser:

```bash
<Qt>/wasm_singlethread/bin/qt-cmake -S . -B build-web -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DQT_HOST_PATH=<Qt>/gcc_64
cmake --build build-web
cmake --install build-web --prefix web
```

Serve the `web/` folder with any web server. Neither the single-threaded Qt nor Stockfish needs COOP or COEP headers.

## Packages

| Platform | File | Created by |
|---|---|---|
| Linux | `.AppImage`, x86_64, glibc 2.39 or newer | CPack |
| Windows | `.exe` installer, x64 | CPack with Inno Setup |
| macOS | `.dmg`, universal (Intel and Apple silicon) | CPack |
| Android | `.apk`, arm64 | Qt and Gradle |
| iOS | `.ipa`, unsigned | Xcode, zipped by the workflow |
| Browser | `.zip` | CMake install, zipped by the workflow |

For the desktop, run CPack after the build:

```bash
cpack --config build/CPackConfig.cmake -C Release -B dist
```

On Linux CPack also needs `appimagetool` and `patchelf`. For a universal macOS app, configure with `-DCMAKE_OSX_ARCHITECTURES="x86_64;arm64"`. With `-DCMAKE_OSX_DEPLOYMENT_TARGET=14.4`, the oldest version that Qt 6.12 supports, it also runs on systems older than the build machine. The kit for iOS sets its own minimum, iOS 18.

A package only offers the app for PGN files, it never makes it the default. To try the Linux entry without changing your own desktop, install into a folder of its own and point `XDG_DATA_HOME`, `XDG_CONFIG_HOME` and `XDG_CACHE_HOME` to it before calling `update-desktop-database` and `gio launch`.

A Qt from the Linux distribution (prefix `/usr`) is not bundled. Use the Qt from qt.io for packages that should run elsewhere.

## Signing a release

The app installs a new version of itself only if `SHA256SUMS` of the release carries a valid signature of the maintainer, see [architecture.md](architecture.md#new-versions-of-the-app). The private key exists only on the computer of the maintainer. It never goes into the repository, into GitHub Secrets, into a workflow or into a test. The tests make their own keys while they run.

**Once**, create the key pair in a folder outside the repository, for example on an encrypted disk. The script refuses folders inside this or any other git repository and never overwrites a key:

```bash
scripts/release-key.sh <folder outside the repository>
```

It prints the path of the public key. Copy that file to `packaging/release-signing-key.pub` and commit it. Only builds that contain it can install new versions themselves. Keep a backup of the private key in a second safe place: without it, no further version can be signed, and every installed app would need a new one by hand.

**After every release**, sign and publish it. `release.yml` creates the tag `v<version>` on the commit it built, attests every file, including `SHA256SUMS`, with `actions/attest-build-provenance`, and creates the release only as a draft. Nobody but the maintainer sees a draft, and the app ignores drafts, so a release cannot go out unsigned. The run ends with a warning that names the command. A signature vouches for every file of the release, so first run `git fetch`, then:

```bash
scripts/sign-release.sh v0.3.0 <folder>/release-signing-key.pem
```

The script downloads every file of the release with `gh`, several hundred megabytes in all. They go to a temporary folder in `$TMPDIR` or `/tmp`, which may be a small RAM disk. `OWLMATE_WORK_DIR=<folder on a disk>` puts it elsewhere and creates that folder if it does not exist yet. The temporary folder inside it is deleted at the end. The script compares each file with `SHA256SUMS`. It refuses lines of another form and files that `SHA256SUMS` does not list, hidden ones included, comparing names exactly. It fetches the tag with git, always from `https://github.com/<repository>.git` and not from whatever `origin` names, and says so if GitHub cannot be reached. It refuses a release whose tag does not exist on GitHub, and it refuses if git and GitHub name different commits, if the tag here differs from the one on GitHub, or if the commit is not part of `origin/main` in this clone. Then it checks each file with `gh attestation verify --repo <repository> --signer-workflow <repository>/.github/workflows/release.yml --source-ref refs/heads/main --source-digest <commit of the tag> --deny-self-hosted-runners`: the file must have been built by `release.yml`, on `main`, from exactly that commit, on a runner of GitHub. One file without such an attestation and nothing is signed. Then it shows the tag, the commit with its title, `origin/main`, `SHA256SUMS`, the result of the attestations and whether the release is a draft, and asks. Compare this with what you released, and look at the commits since the last release: an attestation only proves where a file was built, not that the code on `main` is good. Only after `y` does it sign with `openssl`, check the signature against `packaging/release-signing-key.pub`, upload `SHA256SUMS.sig` and then publish the draft with `gh release edit <tag> --draft=false --latest`. If the upload fails, the release stays a draft, and the script can simply run again. If publishing fails after the upload, the script prints the `gh release edit` command to run.

A release that is already published, for example one from before the drafts, gets the signature and stays as it is, and the script says so. Releases up to 0.2.0 have no attestations. Only for them, `scripts/sign-release.sh --no-attestations <tag> <key>` skips the check, with a warning before the question. The option is refused for a draft: every draft comes from the current `release.yml`, so a file without an attestation there is exactly what the check is for.

A second release cannot start while the last one is still a draft: `release.yml` stops at once if the newest version tag has no published release, and names the command that signs it. The same happens if a run failed after it had created the tag. If a run fails, use only **Re-run failed jobs**: it keeps the finished `prepare` job, reuses the tag, and completes a draft of the earlier attempt by uploading all files again. **Re-run all jobs** and a new run always stop in `prepare` once the tag exists. Then delete the draft, if there is one, and the tag `v<version>` on GitHub, and start a new run.

**What the script cannot notice:** The attestations close most of the gap between building and signing. Whoever replaces packages and `SHA256SUMS` on the draft cannot make an attestation for them that names `release.yml` on `main`, because the certificate of an attestation names the workflow, branch and commit of the run that made it, and nobody can choose them. What stays: whoever can bring code to `main`, or can start `release.yml` with changed code on `main`, for example with a taken over account or token, gets files that are attested correctly. The script signs them as well. That is why you look at the commit and the changes since the last release before answering `y`, and stop if anything about the release looks unexpected, for example its time or the sizes of its files.

Until then, apps that contain the key do not offer the new version at all, because they could not install it. Apps built without a key show it with a link to its page. If the key is lost or may be known to others, create a new one, publish a version with the new public key, and install that version by hand everywhere. A signature of the old key can no longer be trusted.

## Continuous integration

| Workflow | Runs | Does |
|---|---|---|
| `ci.yml` | on pull requests that are not drafts | Checks branch name and title, searches for credentials, runs `scripts/check.sh` unless only documentation changed. Tests Stockfish as a library and in the browser variant only if the change concerns the engine. Reuses compiled files with ccache, see below |
| `build.yml` | manually, only from `main` | Builds test packages for the selected platform, kept for three days |
| `release.yml` | manually, only from `main` | Builds the packages for all platforms, creates the tag, attests every file and creates the new version as a draft, which `scripts/sign-release.sh` signs and publishes |

Run the same checks locally before pushing. Arguments are passed on to CMake:

```bash
scripts/check.sh
```

The CI installs only the system libraries needed for compiling and for tests without a screen, see `.github/actions/qt/action.yml`. A pull request can use its own caches and those of `main`. Because nothing runs on `main` by itself, start **Actions → CI → Run workflow** there after larger changes, so that the first run of new pull requests is fast as well.

Pull requests never build packages. To start a build, open **Actions → Build packages → Run workflow** and select a platform, or use the command line:

```bash
gh workflow run build.yml -f platform=linux
```

Platforms are `linux`, `windows`, `macos`, `android`, `ios`, `web` and `all`.

Branches are named `feature/…`, `fix/…`, `chore/…` or `docs/…`.

Titles of pull requests follow [Conventional Commits](https://www.conventionalcommits.org). They become the commit message and determine the next version:

| Title | Next version |
|---|---|
| `feat:` | minor |
| `fix:`, `perf:` | patch |
| with `!`, before 1.0.0 | minor |
| with `!`, from 1.0.0 on | major |
| anything else | no release |

A release signs the APK with the key from these repository secrets: `ANDROID_KEYSTORE_BASE64`, `ANDROID_KEYSTORE_PASSWORD` and `ANDROID_KEY_ALIAS`. Keystore and key share one password. Without them, the release is published without an APK and shows a warning, because an APK with a debug signature could not be updated later by a signed one.

With the option `skip_windows`, a release has no installer for Windows. All other systems have to build and pass their tests, otherwise nothing is published.

After publishing, the release removes the packages of its run from the artifact storage. GitHub Free includes only 500 MB for artifacts. Test packages from "Build packages" are deleted after three days.

Optional check before every push for credentials and for commit addresses other than GitHub's noreply addresses:

```bash
git config core.hooksPath .githooks
```
