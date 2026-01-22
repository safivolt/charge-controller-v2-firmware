# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(charge-controller)

add_subdirectory(src/drivers/phyInterface)
add_subdirectory(src/drivers/uart)
add_subdirectory(src/drivers/modbus)

target_sources(app PRIVATE 
    src/main.cpp
)

