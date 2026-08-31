#include "TestSupport.hpp"
#include "cli/ParseUtil.hpp"

namespace {

void testDecimalContext() {
    TWI_CHECK_EQ(parseCount("42", 100, "n"), 42UL);
    TWI_CHECK_EQ(parseCount("0", 100, "n"), 0UL);
    TWI_CHECK_EQ(parseCount("0x10", 100, "n"), 16UL);
    TWI_CHECK_EQ(parseCount("0b1010", 100, "n"), 10UL);
    TWI_CHECK_EQ(parseCount("0o17", 100, "n"), 15UL);
}

void testHexContext() {
    TWI_CHECK_EQ(parseByte("ff"), 0xFF);
    TWI_CHECK_EQ(parseByte("FF"), 0xFF);
    TWI_CHECK_EQ(parseByte("0xff"), 0xFF);
    TWI_CHECK_EQ(parseByte("0"), 0x00);
    TWI_CHECK_EQ(parseByte("050"), 0x50);
    TWI_CHECK_EQ(parseI2CAddress("50"), 0x50);
    TWI_CHECK_EQ(parseI2CAddress("0x7f"), 0x7F);
}

// Раньше основание угадывалось по наличию букв, из-за чего один и тот же
// разряд читался то как hex, то как decimal.
void testBaseIsDeterminedByField() {
    TWI_CHECK_EQ(parseByte("50"), 0x50);
    TWI_CHECK_EQ(parseCount("50", 100, "n"), 50UL);
}

void testTrailingGarbageRejected() {
    TWI_CHECK_THROWS(parseByte("12nonsense"), ParseError);
    TWI_CHECK_THROWS(parseCount("12abc", 1000, "n"), ParseError);
    TWI_CHECK_THROWS(parseCount("1 2", 1000, "n"), ParseError);
    TWI_CHECK_THROWS(parseByte("0x"), ParseError);
    TWI_CHECK_THROWS(parseByte("zz"), ParseError);
}

void testRangeEnforced() {
    // Прежде значение молча усекалось до 0xE7 и запись уходила по чужому адресу
    TWI_CHECK_THROWS(parseI2CAddress("999"), ParseError);
    TWI_CHECK_THROWS(parseI2CAddress("80"), ParseError);
    TWI_CHECK_THROWS(parseByte("100"), ParseError);
    TWI_CHECK_THROWS(parseCount("101", 100, "n"), ParseError);
    TWI_CHECK_NOTHROW(parseByte("ff"));
    TWI_CHECK_NOTHROW(parseI2CAddress("7f"));
}

void testEmptyAndSignRejected() {
    TWI_CHECK_THROWS(parseByte(""), ParseError);
    TWI_CHECK_THROWS(parseCount("", 10, "n"), ParseError);
    TWI_CHECK_THROWS(parseCount("-1", 10, "n"), ParseError);
    TWI_CHECK_THROWS(parseCount("+1", 10, "n"), ParseError);
}

void testOverflowRejected() {
    TWI_CHECK_THROWS(parseNumber("99999999999999999999999999", NumberBase::Decimal, 0,
                                 0xFFFFFFFFUL, "n"),
                     ParseError);
}

void testErrorMessageIsUseful() {
    try {
        parseI2CAddress("999");
        TWI_CHECK(false);
    } catch (const ParseError &ex) {
        const std::string msg = ex.what();
        TWI_CHECK(msg.find("I2C address") != std::string::npos);
        TWI_CHECK(msg.find("999") != std::string::npos);
        TWI_CHECK(msg.find("range") != std::string::npos);
    }
}

} // namespace

int main() {
    testDecimalContext();
    testHexContext();
    testBaseIsDeterminedByField();
    testTrailingGarbageRejected();
    testRangeEnforced();
    testEmptyAndSignRejected();
    testOverflowRejected();
    testErrorMessageIsUseful();
    return testing::summarize("test_parse");
}
