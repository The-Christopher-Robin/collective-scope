add_library(csim_core STATIC
    src/config.cpp
    src/fabric.cpp
    src/flow.cpp
    src/congestion.cpp
    src/collective.cpp
    src/histogram.cpp
    src/tracer.cpp
)

target_include_directories(csim_core PUBLIC include)

add_executable(csim src/main.cpp)
target_link_libraries(csim PRIVATE csim_core)

install(TARGETS csim RUNTIME DESTINATION bin)

if(CSIM_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
