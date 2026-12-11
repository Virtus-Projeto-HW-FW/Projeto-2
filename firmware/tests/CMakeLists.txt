cmake_minimum_required(VERSION 3.22)
project(communication_tests C)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
enable_testing()
add_subdirectory(../../shared-platform shared-platform)
add_executable(communication_test test_communication.c)
target_link_libraries(communication_test PRIVATE command_handler m)
target_compile_options(communication_test PRIVATE -Wall -Wextra -Wconversion -Werror)
add_test(NAME communication COMMAND communication_test
    ${CMAKE_CURRENT_SOURCE_DIR}/../../shared-platform/protocol/test_vectors/frames.csv
    ${CMAKE_CURRENT_SOURCE_DIR}/../../shared-platform/protocol/test_vectors/frames_uart.csv)
add_executable(spi_test test_spi.c
    ../../shared-platform/firmware/ports/stm32/spi/src/spi_transport.c)
target_include_directories(spi_test PRIVATE fake_hal
    ../../shared-platform/firmware/ports/stm32/spi/include)
target_link_libraries(spi_test PRIVATE protocol)
target_compile_options(spi_test PRIVATE -Wall -Wextra -Werror)
add_test(NAME spi COMMAND spi_test)
add_executable(uart_test test_uart.c
    ../../shared-platform/firmware/ports/stm32/uart/src/uart_transport.c
    ../../shared-platform/firmware/services/communication/src/stream_parser.c)
target_include_directories(uart_test PRIVATE fake_hal
    ../../shared-platform/firmware/ports/stm32/uart/include
    ../../shared-platform/firmware/services/communication/include)
target_link_libraries(uart_test PRIVATE protocol)
target_compile_options(uart_test PRIVATE -Wall -Wextra -Werror)
add_test(NAME uart COMMAND uart_test)
add_executable(app_test test_app.c ../App/Src/app.c ../App/Src/sensor_sim.c
    ../../shared-platform/firmware/ports/stm32/uart/src/uart_transport.c
    ../../shared-platform/firmware/services/communication/src/stream_parser.c)
target_include_directories(app_test PRIVATE fake_hal ../App/Inc
    ../../shared-platform/firmware/ports/stm32/uart/include
    ../../shared-platform/firmware/ports/stm32/logger/include)
target_link_libraries(app_test PRIVATE command_handler m)
target_compile_options(app_test PRIVATE -Wall -Wextra -Werror)
add_test(NAME app COMMAND app_test)
add_executable(sensor_sim_test test_sensor_sim.c ../App/Src/sensor_sim.c)
target_include_directories(sensor_sim_test PRIVATE ../App/Inc)
target_link_libraries(sensor_sim_test PRIVATE protocol)
target_compile_options(sensor_sim_test PRIVATE -Wall -Wextra -Werror)
add_test(NAME sensor_sim COMMAND sensor_sim_test)
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
    add_test(NAME python_vectors COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test_vectors.py
        ${CMAKE_CURRENT_SOURCE_DIR}/../../shared-platform/protocol/test_vectors/frames.csv)
    add_test(NAME python_vectors_uart COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test_vectors_uart.py
        ${CMAKE_CURRENT_SOURCE_DIR}/../../shared-platform/protocol/test_vectors/frames_uart.csv)
endif()
