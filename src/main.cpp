#include "cli/Cli.hpp"

#include <exception>
#include <iostream>

int main(int argc, char *argv[]) {
    // Последний рубеж: без него исключение, не перехваченное обработчиком
    // команды, завершало бы процесс через std::terminate, оставляя устройство
    // неосвобождённым и без внятного сообщения.
    try {
        Cli cli;
        return cli.run(argc, argv);
    } catch (const std::exception &ex) {
        std::cerr << "fatal: " << ex.what() << "\n";
        return Cli::ExitFailure;
    } catch (...) {
        std::cerr << "fatal: unknown error\n";
        return Cli::ExitFailure;
    }
}
