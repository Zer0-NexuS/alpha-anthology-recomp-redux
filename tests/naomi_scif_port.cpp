#include "doctest.h"
#include "scif_port.h"

TEST_CASE("SCSPTR2 reset and reserved bits") {
    alpha::naomi::ScifPort p;
    CHECK(p.read(p.kBase,2)==0);
    p.write(p.kBase,0xffff,2);
    CHECK(p.read(p.kBase,2)==0xf2);
    p.write(p.kBase,0,2); // Original Upper startup operation.
    CHECK(p.read(p.kBase,2)==0);
}
TEST_CASE("SCSPTR2 directions select external pins or driven outputs") {
    alpha::naomi::ScifPort p;
    p.input_pins=0x51;
    CHECK(p.read(p.kBase,2)==0x51);
    p.write(p.kBase,0xa2,2);
    CHECK(p.read(p.kBase,2)==0xa3);
    REQUIRE(p.tx_gpio_output().has_value());
    CHECK(*p.tx_gpio_output()==false);
    p.write(p.kBase,0xf3,2);
    p.input_pins=0;
    CHECK(p.read(p.kBase,2)==0xf2);
    CHECK(*p.tx_gpio_output()==true);
    p.write(p.kBase,0x52,2);
    CHECK(p.read(p.kBase,2)==2);
    p.input_pins=0x50;
    CHECK(p.read(p.kBase,2)==0x52);
    p.write(p.kBase,0,2);
    CHECK_FALSE(p.tx_gpio_output().has_value());
}
TEST_CASE("SCSPTR2 does not silently accept other UART registers or widths") {
    alpha::naomi::ScifPort p;
    CHECK_THROWS(p.read(p.kBase,1));
    CHECK_THROWS(p.write(p.kBase,0,4));
    CHECK_THROWS(p.read(0xffe80010,2));
}
