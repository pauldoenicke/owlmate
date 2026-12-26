# SPDX-License-Identifier: GPL-3.0-or-later
# Releases on GitHub: the list, downloads from known servers, checksums and signatures. Used by the updates of Stockfish
# and of the app. Without user interface.

qt_add_library(OwlMateReleases STATIC
  checksum_list.cpp
  checksum_list.h
  file_checksum.cpp
  file_checksum.h
  github_release.cpp
  github_release.h
  github_servers.h
  http_transfer.cpp
  http_transfer.h
  release_signature.cpp
  release_signature.h
  update_error.h
)
target_include_directories(OwlMateReleases PUBLIC "${PROJECT_SOURCE_DIR}")
# Mbed TLS is part of the connections for rooms, see cmake/WebRtc.cmake.
target_link_libraries(OwlMateReleases PUBLIC Qt6::Network PRIVATE TF-PSA-Crypto::tfpsacrypto)
