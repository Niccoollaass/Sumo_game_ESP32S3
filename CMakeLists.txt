cmake_minimum_required(VERSION 3.10)
project(MyGame VERSION 1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED True)

add_compile_options(-Wall -Wextra -Wpedantic)

include_directories(include)

find_package(SFML 2.5 COMPONENTS graphics window system REQUIRED)

add_executable(my_game
    src/main.cpp
    src/mqtt_handler.cpp
    src/renderer.cpp
)

target_link_libraries(my_game
    sfml-graphics sfml-window sfml-system
    paho-mqttpp3 paho-mqtt3as
)