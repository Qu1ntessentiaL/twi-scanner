#pragma once

#include "ft4222/ft4222.hpp"

#include <array>
#include <string>
#include <vector>

/**
 * @brief Направления GPIO, полученные из аргументов команды gpio_init
 */
struct GpioInitRequest {
    std::array<GPIO_Dir, 4> directions; ///< Итоговые направления P0..P3
    bool replacedAll;                   ///< true, если заданы все четыре направления
};

/**
 * @brief Разобрать номер вывода GPIO
 * @param token Токен вида "2", "d2", "p2", "gpio2"
 * @return Номер вывода 0..3
 * @throw ParseError Если токен не является номером вывода в диапазоне 0..3
 */
int parseGpioPin(const std::string &token);

/**
 * @brief Разобрать направление вывода GPIO
 * @param token Токен "in", "input", "out" или "output" в любом регистре
 * @return GPIO_INPUT или GPIO_OUTPUT
 * @throw ParseError Если токен не распознан
 *
 * @note Числовые обозначения намеренно не поддерживаются: они путались бы
 *       с номерами выводов, а числовые значения GPIO_Dir в LibFT4222
 *       обратны интуиции (GPIO_OUTPUT равен нулю).
 */
GPIO_Dir parseGpioDir(const std::string &token);

/**
 * @brief Проверить, выглядит ли токен как направление
 *
 * @note Множества токенов направлений и номеров выводов не пересекаются,
 *       что и позволяет разбирать аргументы gpio_init без неоднозначности.
 */
bool looksLikeGpioDir(const std::string &token);

/**
 * @brief Разобрать аргументы команды gpio_init
 * @param tokens Аргументы команды без её имени
 * @param current Текущие направления, с которыми выполняется слияние
 * @return Итоговые направления и признак полной замены
 * @throw ParseError При нераспознанной форме аргументов
 *
 * Поддерживаемые формы:
 * - без аргументов — повторная инициализация с текущими направлениями;
 * - `<in|out> <in|out> <in|out> <in|out>` — задать все четыре вывода;
 * - `<pin> <in|out> [<pin> <in|out>]...` — изменить указанные выводы,
 *   остальные сохранить.
 */
GpioInitRequest parseGpioInitArgs(const std::vector<std::string> &tokens,
                                  const std::array<GPIO_Dir, 4> &current);

/**
 * @brief Отформатировать направления как "P0=out P1=in P2=in P3=in"
 */
std::string formatGpioDirs(const std::array<GPIO_Dir, 4> &dirs);
