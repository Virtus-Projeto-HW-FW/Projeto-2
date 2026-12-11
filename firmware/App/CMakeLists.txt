# Project-specific application wiring (NOT a reusable library, see
# shared-platform/firmware/README.md): connects protocol + command_handler + uart_transport + logger to
# this board's concrete USART1 (protocol)/USART2 (log) handles.
add_library(app STATIC
    Src/app.c
    Src/app_timer.c
    Src/sensor_sim.c
)

target_include_directories(app PUBLIC Inc)

target_link_libraries(app PUBLIC protocol command_handler uart_transport logger)

target_compile_options(app PRIVATE -Wall -Wextra -Werror)
# Note: -Wconversion is intentionally NOT applied here; see
# spi/CMakeLists.txt for why (same root cause: stm32g4xx_hal.h).
