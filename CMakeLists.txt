cmake_minimum_required(VERSION 3.16)
project(NotesMaster LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets PrintSupport Sql Network)

add_executable(NotesMaster WIN32
    src/core/crypto.cpp
    src/core/database.cpp
    src/core/i18n.cpp
    src/core/models.cpp
    src/ui/icons.cpp
    src/ui/editor.cpp
    src/ui/main_window.cpp
    src/ui/search_tags.cpp
    src/ui/about.cpp
    src/main.cpp
)

target_link_libraries(NotesMaster PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::PrintSupport
    Qt6::Sql
    Qt6::Network
)

target_include_directories(NotesMaster PRIVATE src)

add_executable(DbSmokeTest
    src/core/crypto.cpp
    src/core/database.cpp
    src/core/models.cpp
    src/core/db_smoke_test.cpp
)

target_link_libraries(DbSmokeTest PRIVATE
    Qt6::Core
    Qt6::Sql
    Qt6::Network
)

target_include_directories(DbSmokeTest PRIVATE src)