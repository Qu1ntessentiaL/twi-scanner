#pragma once

#include "context/AppContext.hpp"

#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

/**
 * @brief Сообщить об ошибке команды в стандартный поток ошибок
 * @param message Текст ошибки без завершающего перевода строки
 * @return Всегда false, чтобы обработчик мог написать `return fail(...)`
 *
 * @note Диагностика идёт в stderr, а данные — в stdout: это позволяет
 *       использовать вывод команд в конвейерах.
 */
bool fail(const std::string &message);

/**
 * @brief Напечатать подсказку по использованию команды и вернуть признак ошибки
 * @param text Строка вида "i2c_send <addr> <byte>..."
 * @return Всегда false
 */
bool usage(const std::string &text);

/**
 * @brief Отформатировать байты как шестнадцатеричный дамп через пробел
 * @param data Байты
 * @return Строка вида "FF 00 1A" или пустая строка
 *
 * @note Форматирование выполняется в локальном потоке, поэтому флаги
 *       std::cout не изменяются.
 */
std::string toHexDump(const std::vector<uint8_t> &data);

/**
 * @brief Отформатировать один байт как "0xNN"
 */
std::string toHexByte(uint8_t value);

/**
 * @brief Прочитать все оставшиеся токены аргументов
 */
std::vector<std::string> readTokens(std::istringstream &iss);

/**
 * @brief Разобрать оставшиеся токены как байты данных
 * @param iss Поток аргументов
 * @return Разобранные байты (возможно, пустой вектор)
 * @throw ParseError При некорректном токене или превышении лимита транзакции
 *
 * @note Основание по умолчанию шестнадцатеричное: "ff" и "0xff" эквивалентны.
 */
std::vector<uint8_t> parseByteList(std::istringstream &iss);

/**
 * @brief Проверить, что устройство подключено
 * @return true если подключено; иначе печатает подсказку и возвращает false
 */
bool requireConnection(const AppContext &ctx);

/**
 * @brief Проверить, что устройство находится в нужном режиме
 * @param ctx Состояние приложения
 * @param mode Требуемый режим
 * @param initCommand Команда, которой этот режим включается, для подсказки
 * @return true если режим совпадает; иначе печатает подсказку и возвращает false
 */
bool requireMode(const AppContext &ctx, FTDevice::Mode mode, const char *initCommand);
