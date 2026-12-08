gm_add_stage_app(gm-market-regime)
target_link_libraries(gm-market-regime PRIVATE gm::geometry gm::io)

if (GM_BUILD_TESTS)
  add_test(NAME "Market regime CLI validates date and decision timestamp panels"
    COMMAND ${CMAKE_COMMAND}
      -DGM_REGIME_APP=$<TARGET_FILE:gm-market-regime>
      -DTEST_OUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cli_smoke.cmake)
endif()
