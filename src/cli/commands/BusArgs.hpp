#pragma once

#include "ft4222/ft4222.hpp"

#include <string>

/**
 * @brief Разобрать скорость шины I2C
 * @param token Токен "100", "400" или "1000" (кбит/с)
 * @throw ParseError Если скорость не поддерживается
 */
FTDevice::I2CSpeed parseI2CSpeed(const std::string &token);

/**
 * @brief Разобрать режим передачи SPI
 * @param token "single", "dual" или "quad"
 * @throw ParseError Если режим не распознан
 */
FT4222_SPIMode parseSpiMode(const std::string &token);

/**
 * @brief Разобрать делитель тактовой частоты SPI
 * @param token Степень двойки от "2" до "512"
 * @throw ParseError Если делитель не поддерживается
 */
FTDevice::SPIClockDivider parseSpiClockDivider(const std::string &token);

/**
 * @brief Разобрать полярность тактового сигнала SPI
 * @param token "low" или "high"
 * @throw ParseError Если значение не распознано
 */
FT4222_SPICPOL parseSpiPolarity(const std::string &token);

/**
 * @brief Разобрать фазу тактового сигнала SPI
 * @param token "leading" или "trailing"
 * @throw ParseError Если значение не распознано
 */
FT4222_SPICPHA parseSpiPhase(const std::string &token);

/**
 * @brief Разобрать системную частоту FT4222
 * @param token "24", "48", "60" или "80" (МГц)
 * @throw ParseError Если частота не поддерживается
 */
FT4222_ClockRate parseClockRate(const std::string &token);

/**
 * @brief Человекочитаемое значение системной частоты в МГц
 */
int clockRateMHz(FT4222_ClockRate rate);
