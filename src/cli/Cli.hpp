#pragma once

#include "CommandRouter.hpp"

#include <ostream>
#include <string>
#include <vector>

/**
 * @brief Точка входа CLI: разбор аргументов, пакетный и интерактивный режимы
 */
class Cli {
public:
    /// Успешное завершение
    static constexpr int ExitOk = 0;
    /// Команда завершилась с ошибкой
    static constexpr int ExitFailure = 1;
    /// Некорректные аргументы командной строки
    static constexpr int ExitUsage = 2;
    /// Работа прервана по SIGINT (принятое в оболочках значение 128 + SIGINT)
    static constexpr int ExitInterrupted = 130;

    /**
     * @brief Выполнить программу
     * @param argc Количество аргументов
     * @param argv Аргументы
     * @return Код завершения процесса
     */
    int run(int argc, char *argv[]);

private:
    AppContext m_ctx;
    CommandRouter m_router;

    std::string prompt() const;

    /**
     * @brief Выполнить список команд, полученных через -c
     * @return Код завершения: первая же неудачная команда останавливает работу
     */
    int runBatch(const std::vector<std::string> &commands);

    /**
     * @brief Читать и выполнять команды до конца ввода или команды exit
     * @return Код завершения
     */
    int runInteractive();

    /**
     * @brief Основной цикл чтения и выполнения команд
     * @param interactive Ввод является терминалом
     * @return Код завершения
     */
    int commandLoop(bool interactive);

    /**
     * @brief Прочитать строку команды
     * @param line Прочитанная строка
     * @return false если ввод закончился
     */
    bool readCommandLine(std::string &line);

    static void printUsage(const char *prog, std::ostream &out);
};
