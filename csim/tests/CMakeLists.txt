add_executable(test_histogram test_histogram.cpp)
target_link_libraries(test_histogram PRIVATE csim_core)
add_test(NAME histogram COMMAND test_histogram)

add_executable(test_congestion test_congestion.cpp)
target_link_libraries(test_congestion PRIVATE csim_core)
add_test(NAME congestion COMMAND test_congestion)
