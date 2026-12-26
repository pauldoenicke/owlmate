# SPDX-License-Identifier: GPL-3.0-or-later

foreach(name IN ITEMS coach explanation_text reason_text)
  qt_add_executable(tst_${name} tst_${name}.cpp)
  target_link_libraries(tst_${name} PRIVATE OwlMateUi OwlMateUiplugin Qt6::Test)
  target_compile_definitions(tst_${name} PRIVATE ANALYZED_GAMES="${PROJECT_SOURCE_DIR}/tests/core/coach/games")
  add_test(NAME app.coach.${name} COMMAND tst_${name})
  set_tests_properties(app.coach.${name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60)
endforeach()

# In windows
foreach(name IN ITEMS coach_view coach_phone)
  qt_add_executable(tst_${name} tst_${name}.cpp engine_script.h ../app_window.h ../engine_program.h)
  target_link_libraries(tst_${name} PRIVATE OwlMateUi OwlMateUiplugin Qt6::Test)
  target_compile_definitions(tst_${name} PRIVATE ANALYZED_GAMES="${PROJECT_SOURCE_DIR}/tests/core/coach/games" TEST_ENGINE="$<TARGET_FILE:test_engine>")
  target_include_directories(tst_${name} PRIVATE ..)
  add_dependencies(tst_${name} test_engine)
  add_test(NAME app.coach.${name} COMMAND tst_${name})
  # Software renderer, because the GitHub machines have no graphics card.
  set_tests_properties(app.coach.${name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software" TIMEOUT 180)
endforeach()
