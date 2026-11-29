# Tests: the DSP suite and the JUCE-side parameter/preset round-trip.
add_executable(cz101_tests
    test_main.cpp
    dsp_tests.cpp
)
target_link_libraries(cz101_tests PRIVATE cz101_dsp)
target_compile_options(cz101_tests PRIVATE -Wall -Wextra)
add_test (NAME cz101_tests COMMAND cz101_tests)
