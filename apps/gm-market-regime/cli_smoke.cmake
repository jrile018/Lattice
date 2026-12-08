set(panel "${TEST_OUTPUT_DIR}/regime-cli-test.csv")
set(rows "date,USDJPY,USDEUR\n2025-01-02,1,1\n2025-01-03,2,2\n2025-01-06,1,1\n2025-01-07,2,0.5\n2025-01-08,1,1\n")
file(WRITE "${panel}" "${rows}")
execute_process(COMMAND "${GM_REGIME_APP}" "${panel}" --window 2
  RESULT_VARIABLE status OUTPUT_VARIABLE report ERROR_VARIABLE error)
if(NOT status STREQUAL "0" OR NOT report MATCHES "\n2025-01-08,2,[^\r\n]+[\r\n]+$")
  message(FATAL_ERROR "Unexpected valid-panel result ${status}: ${report}${error}")
endif()

string(REPLACE "2025-01-08" "2025-01-07" duplicate "${rows}")
file(WRITE "${panel}" "${duplicate}")
execute_process(COMMAND "${GM_REGIME_APP}" "${panel}" --window 2
  RESULT_VARIABLE status OUTPUT_VARIABLE report ERROR_VARIABLE error)
if(status STREQUAL "0" OR NOT report STREQUAL "" OR NOT error MATCHES "strictly increasing")
  message(FATAL_ERROR "Duplicate dates must fail without a partial report: ${report}${error}")
endif()

file(WRITE "${panel}" "decision_ms,front,distillate,gasoline\n1000,-1,1,2\n2000,-2,2,1\n3000,1,4,2\n4000,2,2,1\n5000,4,3,-1\n")
execute_process(COMMAND "${GM_REGIME_APP}" "${panel}" --window 2 --values signed
  RESULT_VARIABLE status OUTPUT_VARIABLE report ERROR_VARIABLE error)
if(NOT status STREQUAL "0" OR NOT report MATCHES "^decision_ms,window_rows" OR NOT report MATCHES "\n5000,2,[^\r\n]+[\r\n]+$")
  message(FATAL_ERROR "Unexpected signed-panel result ${status}: ${report}${error}")
endif()
