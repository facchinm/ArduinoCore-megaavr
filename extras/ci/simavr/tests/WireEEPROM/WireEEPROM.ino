// Nano Every: Wire with a 24C02 EEPROM at 0x50 (runner -e) and nothing at 0x42
#include <ArduinoSimTest.h>
#include <Wire.h>

TEST(begin_clock) {
  Wire.begin();
  CHECK(TWI0.MCTRLA & TWI_ENABLE_bm);
  CHECK_EQUAL(TWI0.MSTATUS & TWI_BUSSTATE_gm, TWI_BUSSTATE_IDLE_gc);
  uint8_t baud100 = TWI0.MBAUD;
  Wire.setClock(400000);
  REPORT("mbaud100", baud100);
  REPORT("mbaud400", TWI0.MBAUD);
  CHECK(TWI0.MBAUD < baud100);
  Wire.setClock(100000);
}

TEST(no_device) {
  Wire.beginTransmission(0x42);
  Wire.write(1);
  uint8_t r = Wire.endTransmission();
  REPORT("endTransmission", r);
  CHECK(r != 0);
  CHECK_EQUAL(Wire.requestFrom(0x42, 2), 0);
  CHECK_EQUAL(Wire.available(), 0);
}

TEST(eeprom_write_read) {
  Wire.beginTransmission(0x50);
  Wire.write(0x10);                 // word address
  Wire.write((const uint8_t *)"ABCD", 4);
  CHECK_EQUAL(Wire.endTransmission(), 0);

  Wire.beginTransmission(0x50);
  Wire.write(0x10);
  CHECK_EQUAL(Wire.endTransmission(false), 0);   // repeated start
  CHECK_EQUAL(Wire.requestFrom(0x50, 4), 4);
  char got[5] = {0};
  for (int i = 0; i < 4 && Wire.available(); i++) got[i] = Wire.read();
  CHECK_STRING(got, "ABCD");
  CHECK_EQUAL(Wire.available(), 0);

  // reading from another address (the simavr i2c_eeprom part forgets the
  // word address on STOP, so this uses a repeated start as well)
  Wire.beginTransmission(0x50);
  Wire.write(0x11);
  CHECK_EQUAL(Wire.endTransmission(false), 0);
  CHECK_EQUAL(Wire.requestFrom(0x50, 2), 2);
  CHECK_EQUAL(Wire.read(), 'B');
  CHECK_EQUAL(Wire.read(), 'C');
  CHECK_EQUAL(TWI0.MSTATUS & TWI_BUSSTATE_gm, TWI_BUSSTATE_IDLE_gc);
}

TEST(transfer_time) {
  // 1 + 16 bytes at 100 kHz: 9 bits each, ~1.5 ms
  uint8_t buf[16] = {0};
  unsigned long t = micros();
  Wire.beginTransmission(0x50);
  Wire.write(0x20);
  Wire.write(buf, sizeof(buf));
  CHECK_EQUAL(Wire.endTransmission(), 0);
  t = micros() - t;
  REPORT("us", t);
  CHECK(t > 1300 && t < 2500);
}

TEST(end) {
  Wire.end();
  CHECK(!(TWI0.MCTRLA & TWI_ENABLE_bm));
}

void setup() {
  SimTest.begin();
  RUN_TEST(begin_clock);
  RUN_TEST(no_device);
  RUN_TEST(eeprom_write_read);
  RUN_TEST(transfer_time);
  RUN_TEST(end);
  SimTest.end();
}

void loop() {}
