# SPDX-License-Identifier: GPL-3.0-or-later

function(app_update_test name)
  qt_add_executable(tst_${name} tst_${name}.cpp ${ARGN})
  target_link_libraries(tst_${name} PRIVATE OwlMateUi OwlMateUiplugin Qt6::Test TF-PSA-Crypto::tfpsacrypto)
  target_include_directories(tst_${name} PRIVATE .. "${PROJECT_SOURCE_DIR}")
  add_test(NAME app.update.${name} COMMAND tst_${name})
  set_tests_properties(app.update.${name} PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software" TIMEOUT 120)
endfunction()

app_update_test(app_release)
app_update_test(app_updater fake_app_github.h)
app_update_test(daily_check ../app_window.h)
app_update_test(appimage_installer fake_programs.h)
app_update_test(mac_installer fake_programs.h)
app_update_test(app_updates fake_app_github.h fake_installer.h ../app_window.h)
app_update_test(update_page fake_app_github.h fake_installer.h ../app_window.h ../wide_font.h)
set_tests_properties(app.update.update_page PROPERTIES TIMEOUT 300)
needs_shell_scripts(app.update.appimage_installer)
needs_shell_scripts(app.update.mac_installer)
