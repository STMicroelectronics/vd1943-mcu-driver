cmake_minimum_required(VERSION 3.27)
message(STATUS "driver_vd1943")

add_library(driver_vd1943 OBJECT)
target_sources(driver_vd1943
    PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/vd1943.c
)
target_include_directories(driver_vd1943 PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(driver_vd1943 PRIVATE ${EXTRA_WARN_FLAG})
target_link_libraries(driver_vd1943 PUBLIC img_sensor_ll)
