#include "TestSupport.hpp"
#include "cli/ParseUtil.hpp"
#include "cli/commands/GpioArgs.hpp"

namespace {

const std::array<GPIO_Dir, 4> kAllInput = {GPIO_INPUT, GPIO_INPUT, GPIO_INPUT, GPIO_INPUT};

void testPinTokens() {
    TWI_CHECK_EQ(parseGpioPin("0"), 0);
    TWI_CHECK_EQ(parseGpioPin("3"), 3);
    TWI_CHECK_EQ(parseGpioPin("d2"), 2);
    TWI_CHECK_EQ(parseGpioPin("P1"), 1);
    TWI_CHECK_EQ(parseGpioPin("gpio2"), 2);
    TWI_CHECK_EQ(parseGpioPin("GPIO3"), 3);

    TWI_CHECK_THROWS(parseGpioPin("4"), ParseError);
    TWI_CHECK_THROWS(parseGpioPin("-1"), ParseError);
    TWI_CHECK_THROWS(parseGpioPin("d"), ParseError);
    TWI_CHECK_THROWS(parseGpioPin("gpio"), ParseError);
    TWI_CHECK_THROWS(parseGpioPin(""), ParseError);
}

void testDirectionTokens() {
    TWI_CHECK(parseGpioDir("in") == GPIO_INPUT);
    TWI_CHECK(parseGpioDir("input") == GPIO_INPUT);
    TWI_CHECK(parseGpioDir("OUT") == GPIO_OUTPUT);
    TWI_CHECK(parseGpioDir("Output") == GPIO_OUTPUT);

    // Опечатка обязана быть ошибкой: прежде любой неизвестный токен молча
    // превращался во вход, и вывод настраивался не так, как просил пользователь.
    TWI_CHECK_THROWS(parseGpioDir("outt"), ParseError);
    TWI_CHECK_THROWS(parseGpioDir("high"), ParseError);
    TWI_CHECK_THROWS(parseGpioDir("1"), ParseError);
    TWI_CHECK_THROWS(parseGpioDir(""), ParseError);
}

void testNoArgsKeepsCurrent() {
    const std::array<GPIO_Dir, 4> current = {GPIO_OUTPUT, GPIO_INPUT, GPIO_OUTPUT, GPIO_INPUT};
    const auto req = parseGpioInitArgs({}, current);
    TWI_CHECK(req.directions == current);
    TWI_CHECK(!req.replacedAll);
}

void testPinFormMergesWithCurrent() {
    const std::array<GPIO_Dir, 4> current = {GPIO_INPUT, GPIO_INPUT, GPIO_INPUT, GPIO_OUTPUT};
    const auto req = parseGpioInitArgs({"1", "out"}, current);

    TWI_CHECK(req.directions[0] == GPIO_INPUT);
    TWI_CHECK(req.directions[1] == GPIO_OUTPUT);
    TWI_CHECK(req.directions[2] == GPIO_INPUT);
    TWI_CHECK(req.directions[3] == GPIO_OUTPUT); // сохранено
    TWI_CHECK(!req.replacedAll);
}

void testSeveralPinsAtOnce() {
    const auto req = parseGpioInitArgs({"0", "out", "gpio2", "out"}, kAllInput);
    TWI_CHECK(req.directions[0] == GPIO_OUTPUT);
    TWI_CHECK(req.directions[1] == GPIO_INPUT);
    TWI_CHECK(req.directions[2] == GPIO_OUTPUT);
    TWI_CHECK(req.directions[3] == GPIO_INPUT);
    TWI_CHECK(!req.replacedAll);
}

void testPositionalFormReplacesAll() {
    const std::array<GPIO_Dir, 4> current = {GPIO_OUTPUT, GPIO_OUTPUT, GPIO_OUTPUT, GPIO_OUTPUT};
    const auto req = parseGpioInitArgs({"out", "in", "in", "out"}, current);

    TWI_CHECK(req.directions[0] == GPIO_OUTPUT);
    TWI_CHECK(req.directions[1] == GPIO_INPUT);
    TWI_CHECK(req.directions[2] == GPIO_INPUT);
    TWI_CHECK(req.directions[3] == GPIO_OUTPUT);
    TWI_CHECK(req.replacedAll);
}

// Прежде "gpio_init 1" означало «P1 на выход», а "gpio_init 1 0" — «P1 на вход»:
// одно и то же число значило то номер вывода, то направление.
void testAmbiguousFormsRejected() {
    TWI_CHECK_THROWS(parseGpioInitArgs({"1"}, kAllInput), ParseError);
    TWI_CHECK_THROWS(parseGpioInitArgs({"out"}, kAllInput), ParseError);
    TWI_CHECK_THROWS(parseGpioInitArgs({"out", "in"}, kAllInput), ParseError);
    TWI_CHECK_THROWS(parseGpioInitArgs({"1", "0"}, kAllInput), ParseError);
    TWI_CHECK_THROWS(parseGpioInitArgs({"0", "out", "1"}, kAllInput), ParseError);
    TWI_CHECK_THROWS(parseGpioInitArgs({"out", "in", "in", "out", "in"}, kAllInput), ParseError);
    TWI_CHECK_THROWS(parseGpioInitArgs({"9", "out"}, kAllInput), ParseError);
}

void testFormatting() {
    TWI_CHECK_EQ(formatGpioDirs(kAllInput), std::string("P0=in P1=in P2=in P3=in"));
    TWI_CHECK_EQ(formatGpioDirs({GPIO_OUTPUT, GPIO_INPUT, GPIO_INPUT, GPIO_OUTPUT}),
                 std::string("P0=out P1=in P2=in P3=out"));
}

} // namespace

int main() {
    testPinTokens();
    testDirectionTokens();
    testNoArgsKeepsCurrent();
    testPinFormMergesWithCurrent();
    testSeveralPinsAtOnce();
    testPositionalFormReplacesAll();
    testAmbiguousFormsRejected();
    testFormatting();
    return testing::summarize("test_gpio_args");
}
