#include "TestSupport.hpp"
#include "cli/ParseUtil.hpp"
#include "cli/commands/BusArgs.hpp"

namespace {

void testI2CSpeed() {
    TWI_CHECK(parseI2CSpeed("100") == FTDevice::I2CSpeed::S100K);
    TWI_CHECK(parseI2CSpeed("400") == FTDevice::I2CSpeed::S400K);
    TWI_CHECK(parseI2CSpeed("1000") == FTDevice::I2CSpeed::S1M);

    TWI_CHECK_THROWS(parseI2CSpeed("200"), ParseError);
    TWI_CHECK_THROWS(parseI2CSpeed("0"), ParseError);
    TWI_CHECK_THROWS(parseI2CSpeed("fast"), ParseError);
    TWI_CHECK_THROWS(parseI2CSpeed("100000"), ParseError);
}

void testSpiMode() {
    TWI_CHECK(parseSpiMode("single") == SPI_IO_SINGLE);
    TWI_CHECK(parseSpiMode("DUAL") == SPI_IO_DUAL);
    TWI_CHECK(parseSpiMode("quad") == SPI_IO_QUAD);

    // Прежде распознавался только первый символ, поэтому "silly" молча
    // превращалось в single, а "xyz" — тоже в single.
    TWI_CHECK_THROWS(parseSpiMode("silly"), ParseError);
    TWI_CHECK_THROWS(parseSpiMode("d"), ParseError);
    TWI_CHECK_THROWS(parseSpiMode(""), ParseError);
}

void testSpiClockDivider() {
    TWI_CHECK(parseSpiClockDivider("2") == FTDevice::SPIClockDivider::DIV_2);
    TWI_CHECK(parseSpiClockDivider("64") == FTDevice::SPIClockDivider::DIV_64);
    TWI_CHECK(parseSpiClockDivider("512") == FTDevice::SPIClockDivider::DIV_512);

    TWI_CHECK_THROWS(parseSpiClockDivider("3"), ParseError);
    TWI_CHECK_THROWS(parseSpiClockDivider("1024"), ParseError);
    TWI_CHECK_THROWS(parseSpiClockDivider("0"), ParseError);
}

void testSpiPolarityAndPhase() {
    TWI_CHECK(parseSpiPolarity("low") == CLK_IDLE_LOW);
    TWI_CHECK(parseSpiPolarity("HIGH") == CLK_IDLE_HIGH);
    TWI_CHECK_THROWS(parseSpiPolarity("h"), ParseError);
    TWI_CHECK_THROWS(parseSpiPolarity("1"), ParseError);

    TWI_CHECK(parseSpiPhase("leading") == CLK_LEADING);
    TWI_CHECK(parseSpiPhase("Trailing") == CLK_TRAILING);
    TWI_CHECK_THROWS(parseSpiPhase("t"), ParseError);
    TWI_CHECK_THROWS(parseSpiPhase("later"), ParseError);
}

void testClockRate() {
    TWI_CHECK(parseClockRate("24") == SYS_CLK_24);
    TWI_CHECK(parseClockRate("48") == SYS_CLK_48);
    TWI_CHECK(parseClockRate("60") == SYS_CLK_60);
    TWI_CHECK(parseClockRate("80") == SYS_CLK_80);

    TWI_CHECK_THROWS(parseClockRate("100"), ParseError);
    TWI_CHECK_THROWS(parseClockRate("30"), ParseError);

    TWI_CHECK_EQ(clockRateMHz(SYS_CLK_24), 24);
    TWI_CHECK_EQ(clockRateMHz(SYS_CLK_80), 80);
}

} // namespace

int main() {
    testI2CSpeed();
    testSpiMode();
    testSpiClockDivider();
    testSpiPolarityAndPhase();
    testClockRate();
    return testing::summarize("test_bus_args");
}
