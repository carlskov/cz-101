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
