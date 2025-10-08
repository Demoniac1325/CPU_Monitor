cmake_minimum_required(VERSION 3.10)
project(QtUdpCpuServerPro LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)


set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)


find_package(Qt5 5.9 REQUIRED COMPONENTS Widgets Network Charts Test)


set(APP_SOURCES
    main.cpp
    MainWindow.cpp
    ChartViewEx.cpp
)

set(APP_HEADERS
    MainWindow.h
    ChartViewEx.h
)

add_executable(${PROJECT_NAME}
    ${APP_SOURCES}
    ${APP_HEADERS}
)

target_link_libraries(${PROJECT_NAME}
    PRIVATE Qt5::Widgets Qt5::Network Qt5::Charts
)


option(BUILD_TESTS "Build Qt server tests" ON)
option(COVERAGE "Enable coverage flags" OFF)

if(COVERAGE)
    message(STATUS "Coverage enabled")
    target_compile_options(${PROJECT_NAME} PRIVATE --coverage -O0 -g -fprofile-arcs -ftest-coverage)
    target_link_libraries(${PROJECT_NAME} PRIVATE gcov)
endif()


if(BUILD_TESTS)
    enable_testing()

    add_executable(qt_server_tests
        tests/tst_server.cpp
        MainWindow.cpp         
        MainWindow.h           
        ChartViewEx.cpp
        ChartViewEx.h
    )

    target_link_libraries(qt_server_tests
        PRIVATE Qt5::Test Qt5::Widgets Qt5::Network Qt5::Charts
    )

    if(COVERAGE)
        target_compile_options(qt_server_tests PRIVATE --coverage -O0 -g -fprofile-arcs -ftest-coverage)
        target_link_libraries(qt_server_tests PRIVATE gcov)
    endif()


    add_test(NAME qt_server_tests
             COMMAND qt_server_tests -platform offscreen)
endif()

