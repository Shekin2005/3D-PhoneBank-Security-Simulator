cmake_minimum_required(VERSION 3.16)
project(PhoneBankSimulator LANGUAGES CXX)
include(CTest)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(PHONEBANK_DATA_DIR "${CMAKE_CURRENT_SOURCE_DIR}" CACHE PATH
    "Directory containing the existing bank.db and schema.sql")
get_filename_component(PHONEBANK_DATA_DIR "${PHONEBANK_DATA_DIR}" ABSOLUTE)
option(PHONEBANK_PORTABLE_RUNTIME
    "Store the database beside the executable and load schema.sql from there" OFF)
find_package(SQLite3 REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(raylib CONFIG REQUIRED)
add_executable(PhoneBank
    main.cpp
    Phone.cpp
    Bank.cpp
    Database.cpp
    Hacker.cpp
    ApiServer.cpp
    PentestTerminal.cpp
    SecurityTester.cpp
    SecurityReport.cpp
    CommandRunner.cpp
    Renderer.cpp
    Smartphone3D.cpp
    BankUI.cpp
    HackerUI.cpp
    CameraController.cpp
    UIComponents.cpp
)
target_include_directories(PhoneBank PRIVATE "${raylib_INCLUDE_DIR}")
if(PHONEBANK_PORTABLE_RUNTIME)
    if(NOT WIN32)
        message(FATAL_ERROR "PHONEBANK_PORTABLE_RUNTIME is supported only on Windows.")
    endif()
    target_compile_definitions(PhoneBank PRIVATE PHONEBANK_PORTABLE_RUNTIME=1)
else()
    target_compile_definitions(PhoneBank PRIVATE
        PHONEBANK_DATA_DIR="${PHONEBANK_DATA_DIR}")
endif()

if(TARGET SQLite3::SQLite3)
    set(PHONEBANK_SQLITE_TARGET SQLite3::SQLite3)
else()
    set(PHONEBANK_SQLITE_TARGET SQLite::SQLite3)
endif()

if(WIN32)
    find_library(RAYLIB_GLFW_LIBRARY NAMES glfw3 HINTS "${CMAKE_PREFIX_PATH}/lib")
    target_link_libraries(PhoneBank PRIVATE
        "${raylib_LIBRARY}"
        "${RAYLIB_GLFW_LIBRARY}"
        opengl32 gdi32 winmm shell32 ws2_32
        ${PHONEBANK_SQLITE_TARGET}
        OpenSSL::Crypto
    )
else()
    target_link_libraries(PhoneBank PRIVATE raylib ${PHONEBANK_SQLITE_TARGET} OpenSSL::Crypto)
endif()
set_target_properties(PhoneBank PROPERTIES OUTPUT_NAME PhoneBank)

if(BUILD_TESTING)
    add_executable(PhoneBankDatabaseTests
        tests/DatabaseTests.cpp
        Database.cpp
    )
    target_include_directories(PhoneBankDatabaseTests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(PhoneBankDatabaseTests PRIVATE
        ${PHONEBANK_SQLITE_TARGET}
        OpenSSL::Crypto
    )
    add_test(NAME phonebank_database_flows
        COMMAND PhoneBankDatabaseTests "${CMAKE_CURRENT_SOURCE_DIR}")
endif()
