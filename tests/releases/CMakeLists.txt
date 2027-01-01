# SPDX-License-Identifier: GPL-3.0-or-later

function(releases_test name)
  qt_add_executable(tst_${name} tst_${name}.cpp ${ARGN})
  target_link_libraries(tst_${name} PRIVATE OwlMateReleases Qt6::Test)
  add_test(NAME releases.${name} COMMAND tst_${name})
  set_tests_properties(releases.${name} PROPERTIES TIMEOUT 120)
endfunction()

releases_test(http_transfer)
releases_test(github_release)
releases_test(checksum_list)
releases_test(release_signature signing_keys.h)
# The keys of the tests are made at runtime, with Mbed TLS like the app.
target_link_libraries(tst_release_signature PRIVATE TF-PSA-Crypto::tfpsacrypto)
target_compile_definitions(tst_release_signature PRIVATE
  RELEASE_KEY_SCRIPT="${PROJECT_SOURCE_DIR}/scripts/release-key.sh" SOURCE_FOLDER="${PROJECT_SOURCE_DIR}")
