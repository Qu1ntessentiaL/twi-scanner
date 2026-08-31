#include "TestSupport.hpp"
#include "cli/CommandRouter.hpp"

#include <stdexcept>

namespace {

CommandRouter makeRouter(bool &called) {
    CommandRouter router;
    router.registerCommand(
        "ping",
        [&called](AppContext &, std::istringstream &) {
            called = true;
            return true;
        },
        "Ping test");
    return router;
}

void testDispatch() {
    bool called = false;
    const CommandRouter router = makeRouter(called);
    AppContext ctx;

    TWI_CHECK(router.execute(ctx, "ping") == ExecStatus::Ok);
    TWI_CHECK(called);
    TWI_CHECK(router.execute(ctx, "  ping  ") == ExecStatus::Ok);
}

void testUnknownAndEmpty() {
    bool called = false;
    const CommandRouter router = makeRouter(called);
    AppContext ctx;

    const auto captured = testing::capture([&] {
        TWI_CHECK(router.execute(ctx, "missing") == ExecStatus::UnknownCommand);
    });
    TWI_CHECK(captured.out.empty());
    TWI_CHECK(captured.err.find("Unknown command") != std::string::npos);

    TWI_CHECK(router.execute(ctx, "") == ExecStatus::Empty);
    TWI_CHECK(router.execute(ctx, "   ") == ExecStatus::Empty);
    TWI_CHECK(isSuccess(ExecStatus::Empty));
    TWI_CHECK(!isSuccess(ExecStatus::UnknownCommand));
}

// Неудача команды обязана быть отличима от успеха, иначе пакетный режим
// возвращает нулевой код при полностью провалившемся сценарии.
void testFailureIsReported() {
    CommandRouter router;
    router.registerCommand("nope", [](AppContext &, std::istringstream &) { return false; });

    AppContext ctx;
    TWI_CHECK(router.execute(ctx, "nope") == ExecStatus::Failed);
    TWI_CHECK(!isSuccess(ExecStatus::Failed));
}

// Исключение обработчика не должно завершать процесс
void testExceptionBecomesFailure() {
    CommandRouter router;
    router.registerCommand("boom", [](AppContext &, std::istringstream &) -> bool {
        throw std::runtime_error("kaboom");
    });
    router.registerCommand("odd", [](AppContext &, std::istringstream &) -> bool { throw 42; });

    AppContext ctx;
    const auto captured = testing::capture([&] {
        TWI_CHECK(router.execute(ctx, "boom") == ExecStatus::Failed);
        TWI_CHECK(router.execute(ctx, "odd") == ExecStatus::Failed);
    });

    TWI_CHECK(captured.out.empty());
    TWI_CHECK(captured.err.find("kaboom") != std::string::npos);
    TWI_CHECK(captured.err.find("boom:") != std::string::npos);
}

void testArgumentsArePassedThrough() {
    CommandRouter router;
    std::string seen;
    router.registerCommand("echo", [&seen](AppContext &, std::istringstream &iss) {
        std::getline(iss, seen);
        return true;
    });

    AppContext ctx;
    TWI_CHECK(router.execute(ctx, "echo a b c") == ExecStatus::Ok);
    TWI_CHECK_EQ(seen, std::string(" a b c"));
}

void testDescriptionsAndListing() {
    bool called = false;
    const CommandRouter router = makeRouter(called);

    const std::string *desc = router.findDescription("ping");
    TWI_CHECK(desc != nullptr && *desc == "Ping test");
    TWI_CHECK(router.findDescription("nope") == nullptr);
    TWI_CHECK_EQ(router.listCommands().size(), size_t{1});
}

void testListingIsSorted() {
    CommandRouter router;
    for (const char *name : {"zulu", "alpha", "mike"})
        router.registerCommand(name, [](AppContext &, std::istringstream &) { return true; });

    const auto cmds = router.listCommands();
    TWI_CHECK_EQ(cmds.size(), size_t{3});
    TWI_CHECK_EQ(cmds[0].first, std::string("alpha"));
    TWI_CHECK_EQ(cmds[1].first, std::string("mike"));
    TWI_CHECK_EQ(cmds[2].first, std::string("zulu"));
}

void testCompletions() {
    CommandRouter router;
    for (const char *name : {"i2c_init", "i2c_scan", "spi_init"})
        router.registerCommand(name, [](AppContext &, std::istringstream &) { return true; });

    const auto i2c = router.completions("i2c_");
    TWI_CHECK_EQ(i2c.size(), size_t{2});
    TWI_CHECK_EQ(i2c[0], std::string("i2c_init"));
    TWI_CHECK_EQ(i2c[1], std::string("i2c_scan"));

    TWI_CHECK_EQ(router.completions("").size(), size_t{3});
    TWI_CHECK_EQ(router.completions("gpio").size(), size_t{0});
    TWI_CHECK_EQ(router.completions("spi_init").size(), size_t{1});
}

// Дубликат имени — почти всегда следствие копирования блока регистрации
void testDuplicateRegistrationRejected() {
    CommandRouter router;
    router.registerCommand("dup", [](AppContext &, std::istringstream &) { return true; });
    TWI_CHECK_THROWS(
        router.registerCommand("dup", [](AppContext &, std::istringstream &) { return true; }),
        std::logic_error);
}

} // namespace

int main() {
    testDispatch();
    testUnknownAndEmpty();
    testFailureIsReported();
    testExceptionBecomesFailure();
    testArgumentsArePassedThrough();
    testDescriptionsAndListing();
    testListingIsSorted();
    testCompletions();
    testDuplicateRegistrationRejected();
    return testing::summarize("test_router");
}
