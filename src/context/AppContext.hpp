#pragma once

#include "ft4222/ft4222.hpp"

/**
 * @brief Состояние сеанса CLI
 *
 * @note Режим работы и конфигурация GPIO намеренно не дублируются здесь:
 *       единственным источником истины является FTDevice, иначе состояния
 *       расходятся при частично неудачной инициализации.
 */
struct AppContext {
    FTDevice device;         ///< Подключённое устройство (может быть закрыто)
    bool shouldExit = false; ///< Команда попросила завершить сеанс
    bool verbose = false;    ///< Включён подробный вывод бэкенда

    bool isConnected() const { return device.isOpen(); }
};
