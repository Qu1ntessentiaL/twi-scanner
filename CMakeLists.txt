cmake_minimum_required(VERSION 3.15)

project(twi-scanner VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Без явного типа сборка идёт вообще без флагов оптимизации, что для утилиты
# опроса шины означает заметную разницу в скорости сканирования.
if (NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
    message(STATUS "CMAKE_BUILD_TYPE not set — defaulting to RelWithDebInfo")
endif()

option(TWI_MOCK_FT4222 "Build without LibFT4222 (stub backend, no hardware)" OFF)
option(TWI_REQUIRE_FT4222 "Fail if LibFT4222 is not found" OFF)
option(TWI_WERROR "Treat compiler warnings as errors" OFF)
option(TWI_SANITIZE "Build with address and undefined behaviour sanitizers" OFF)
option(TWI_DISABLE_READLINE "Ignore readline even if installed (exercises the plain stdin path)" OFF)

include(CTest)

# --- Поиск LibFT4222 / D2XX -------------------------------------------------
# Заголовки ищутся по отдельности: список NAMES в find_path трактуется как
# «любой из», поэтому одним вызовом нельзя убедиться в наличии обоих файлов.
find_path(FT4222_INCLUDE_DIR NAMES libft4222.h PATHS /usr/local/include /usr/include)
find_path(FTD2XX_INCLUDE_DIR NAMES ftd2xx.h PATHS /usr/local/include /usr/include)
find_library(FT4222_LIBRARY NAMES ft4222 PATHS /usr/local/lib /usr/lib)
# Код напрямую вызывает FT_Open/FT_Close/FT_GetDeviceInfo, поэтому D2XX нужен
# явно; в поставке FTDI для Linux эти символы обычно уже внутри libft4222.
find_library(FTD2XX_LIBRARY NAMES ftd2xx PATHS /usr/local/lib /usr/lib)

if (TWI_MOCK_FT4222)
    set(TWI_USE_MOCK_FT4222 TRUE)
elseif (FT4222_INCLUDE_DIR AND FTD2XX_INCLUDE_DIR AND FT4222_LIBRARY)
    set(TWI_USE_MOCK_FT4222 FALSE)
elseif (TWI_REQUIRE_FT4222)
    message(FATAL_ERROR
            "LibFT4222 not found (libft4222.h: ${FT4222_INCLUDE_DIR}, "
            "ftd2xx.h: ${FTD2XX_INCLUDE_DIR}, libft4222: ${FT4222_LIBRARY}). "
            "Install the FT4222 Linux library (see README) "
            "or configure with -DTWI_MOCK_FT4222=ON for a stub build.")
else()
    message(STATUS "LibFT4222 not found — using mock backend (no hardware I/O).")
    set(TWI_USE_MOCK_FT4222 TRUE)
endif()

# --- Общие настройки компиляции --------------------------------------------
add_library(twi_options INTERFACE)
# -Wconversion и -Wsign-conversion здесь не роскошь: молчаливое усечение
# адреса до uint8_t уже приводило к записи по чужому адресу на шине.
target_compile_options(twi_options INTERFACE
        -Wall -Wextra -Wpedantic -Wshadow -Wnon-virtual-dtor -Wcast-qual
        -Wconversion -Wsign-conversion -Wdouble-promotion -Wformat=2 -Wunused
)
if (TWI_WERROR)
    target_compile_options(twi_options INTERFACE -Werror)
endif()
if (TWI_SANITIZE)
    target_compile_options(twi_options INTERFACE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(twi_options INTERFACE -fsanitize=address,undefined)
endif()

# --- Ядро приложения --------------------------------------------------------
# Общие исходники собираются один раз и переиспользуются исполняемым файлом и
# тестами: иначе настройки целей расходятся, а файлы компилируются повторно.
add_library(twi_core STATIC
        src/cli/Cli.cpp
        src/cli/CommandRouter.cpp
        src/cli/CommandUtil.cpp
        src/cli/ParseUtil.cpp
        src/cli/commands/BusArgs.cpp
        src/cli/commands/CoreCommands.cpp
        src/cli/commands/DeviceCommands.cpp
        src/cli/commands/GpioArgs.cpp
        src/cli/commands/GpioCommands.cpp
        src/cli/commands/I2cCommands.cpp
        src/cli/commands/SpiCommands.cpp
        src/platform/Interrupt.cpp
)

target_include_directories(twi_core PUBLIC src)
target_link_libraries(twi_core PUBLIC twi_options)
target_compile_definitions(twi_core PUBLIC TWI_SCANNER_VERSION="${PROJECT_VERSION}")

# Определение видно в ft4222.hpp и переключает объявления типов, поэтому оно
# обязано быть PUBLIC: расхождение между целями нарушило бы ODR.
if (TWI_USE_MOCK_FT4222)
    target_sources(twi_core PRIVATE src/ft4222/ft4222_mock.cpp)
    target_compile_definitions(twi_core PUBLIC TWI_MOCK_FT4222=1)
else()
    target_sources(twi_core PRIVATE src/ft4222/ft4222.cpp)
    target_include_directories(twi_core SYSTEM PUBLIC ${FT4222_INCLUDE_DIR} ${FTD2XX_INCLUDE_DIR})
    target_link_libraries(twi_core PUBLIC ${FT4222_LIBRARY})
    if (FTD2XX_LIBRARY)
        target_link_libraries(twi_core PUBLIC ${FTD2XX_LIBRARY})
    endif()
endif()

find_path(READLINE_INCLUDE_DIR readline/readline.h)
find_library(READLINE_LIBRARY readline)
if (READLINE_INCLUDE_DIR AND READLINE_LIBRARY AND NOT TWI_DISABLE_READLINE)
    message(STATUS "Found readline: ${READLINE_LIBRARY}")
    target_include_directories(twi_core SYSTEM PRIVATE ${READLINE_INCLUDE_DIR})
    target_link_libraries(twi_core PRIVATE ${READLINE_LIBRARY})
    target_compile_definitions(twi_core PRIVATE HAVE_READLINE)
else()
    message(STATUS "readline disabled; CLI history/completion unavailable")
endif()

add_executable(${PROJECT_NAME} src/main.cpp)
target_link_libraries(${PROJECT_NAME} PRIVATE twi_core)

include(GNUInstallDirs)
install(TARGETS ${PROJECT_NAME}
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

# --- Тесты ------------------------------------------------------------------
if (BUILD_TESTING)
    set(twi_tests parse router gpio_args bus_args)

    # Проверки команд выполняют connect/i2c_send и потому допустимы только на
    # заглушке: на настоящем бэкенде они обращались бы к живой шине.
    if (TWI_USE_MOCK_FT4222)
        list(APPEND twi_tests commands)
    else()
        message(STATUS "test-commands is skipped: it requires the mock backend")
    endif()

    foreach (test_name IN LISTS twi_tests)
        add_executable(twi-scanner-test-${test_name} tests/test_${test_name}.cpp)
        target_link_libraries(twi-scanner-test-${test_name} PRIVATE twi_core)
        add_test(NAME test-${test_name} COMMAND twi-scanner-test-${test_name})
    endforeach()
endif()
