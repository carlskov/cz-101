# Tests: the DSP suite and the JUCE-side parameter/preset round-trips live in
# one binary (cz101_tests); cz101_shared brings JUCE so the plugin layer can
# be exercised headlessly.
add_executable(cz101_tests
    test_main.cpp
    dsp_tests.cpp
    plugin_tests.cpp
)
target_link_libraries(cz101_tests PRIVATE cz101_shared)
target_compile_definitions(cz101_tests PRIVATE
    CZ101_NO_PLUGIN_ENTRY=1
    JUCE_STANDALONE_APPLICATION=1)
target_compile_options(cz101_tests PRIVATE -Wall -Wextra)
add_test (NAME cz101_tests COMMAND cz101_tests)

# Standalone MAME reference comparison — verifies core uPD933 math
# (cosine table, phase warping, window functions, volume curve) against
# the formulas extracted from docs/reference/upd933_ref.cpp.
add_executable(upd933_mame_compare
    upd933_mame_compare.cpp
)
target_link_libraries(upd933_mame_compare PRIVATE cz101_dsp)
target_compile_options(upd933_mame_compare PRIVATE -Wall -Wextra)
add_test (NAME upd933_mame_compare COMMAND upd933_mame_compare)

# Direct MAME chip model comparison — compiles the actual MAME uPD933
# behavioral model and compares its audio output against our oscillator.
add_executable(mame_chip_compare
    mame_chip_compare.cpp
    ../docs/reference/upd933_ref.cpp
)
target_include_directories(mame_chip_compare PRIVATE ../docs/reference)
target_link_libraries(mame_chip_compare PRIVATE cz101_dsp)
target_compile_options(mame_chip_compare PRIVATE -Wall -Wextra)
add_test (NAME mame_chip_compare COMMAND mame_chip_compare)

# Debug harness for MAME chip programming
add_executable(mame_debug
    mame_debug.cpp
    ../docs/reference/upd933_ref.cpp
)
target_include_directories(mame_debug PRIVATE ../docs/reference)
target_link_libraries(mame_debug PRIVATE cz101_dsp)
