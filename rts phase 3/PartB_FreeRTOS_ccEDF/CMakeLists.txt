cmake_minimum_required(VERSION 3.15)
project(ccedf_demo C)

set(FREERTOS_KERNEL_PATH "../../FreeRTOS/FreeRTOS-Kernel")

add_library(freertos_config INTERFACE)

target_include_directories(freertos_config
    INTERFACE
    "."
    "../PartA_Normal_ADT_ccEDF"
)

set(FREERTOS_HEAP "4" CACHE STRING "" FORCE)

if (WIN32)
    set(FREERTOS_PORT "MSVC_MINGW" CACHE STRING "" FORCE)
elseif (UNIX)
    set(FREERTOS_PORT "GCC_POSIX" CACHE STRING "" FORCE)
else()
    set(FREERTOS_PORT "TEMPLATE" CACHE STRING "" FORCE)
endif()

add_subdirectory(${FREERTOS_KERNEL_PATH} FreeRTOS-Kernel)

add_executable(${PROJECT_NAME}
    main.c
    ccedf_freertos.c
    ../PartA_Normal_ADT_ccEDF/ccedf_adt.c
)

target_link_libraries(${PROJECT_NAME} freertos_kernel freertos_config)

set_property(TARGET freertos_kernel PROPERTY C_STANDARD 99)
set_property(TARGET ${PROJECT_NAME} PROPERTY C_STANDARD 99)
