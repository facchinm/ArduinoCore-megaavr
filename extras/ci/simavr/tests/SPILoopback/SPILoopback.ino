// Nano Every: SPI with MISO wired to MOSI by the runner (-s)
#include <ArduinoSimTest.h>
#include <SPI.h>

TEST(settings_registers) {
  SPI.begin();
  CHECK(SPI0.CTRLA & SPI_ENABLE_bm);
  CHECK(SPI0.CTRLA & SPI_MASTER_bm);
  SPI.beginTransaction(SPISettings(1000000, LSBFIRST, SPI_MODE3));
  CHECK(SPI0.CTRLA & SPI_DORD_bm);
  CHECK_EQUAL(SPI0.CTRLB & SPI_MODE_gm, SPI_MODE_3_gc);
  SPI.endTransaction();
  SPI.beginTransaction(SPISettings(4000000, MSBFIRST, SPI_MODE0));
  CHECK(!(SPI0.CTRLA & SPI_DORD_bm));
  CHECK_EQUAL(SPI0.CTRLB & SPI_MODE_gm, SPI_MODE_0_gc);
  SPI.endTransaction();
}

TEST(transfer_loopback) {
  SPI.beginTransaction(SPISettings(4000000, MSBFIRST, SPI_MODE0));
  CHECK_EQUAL(SPI.transfer(0x5A), 0x5A);
  CHECK_EQUAL(SPI.transfer(0xC3), 0xC3);
  CHECK_EQUAL(SPI.transfer16(0x1234), 0x1234);
  uint8_t buf[8] = {1, 2, 3, 4, 5, 6, 7, 8};
  SPI.transfer(buf, sizeof(buf));
  bool same = true;
  for (uint8_t i = 0; i < sizeof(buf); i++) same &= buf[i] == i + 1;
  CHECK(same);
  SPI.endTransaction();
}

TEST(transfer_time) {
  // 64 bytes at 1 MHz: 8 us each plus the loop
  SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
  unsigned long t = micros();
  for (int i = 0; i < 64; i++) SPI.transfer(i);
  t = micros() - t;
  SPI.endTransaction();
  REPORT("us", t);
  CHECK(t >= 512 && t < 800);
}

TEST(end) {
  SPI.end();
  CHECK(!(SPI0.CTRLA & SPI_ENABLE_bm));
}

void setup() {
  SimTest.begin();
  RUN_TEST(settings_registers);
  RUN_TEST(transfer_loopback);
  RUN_TEST(transfer_time);
  RUN_TEST(end);
  SimTest.end();
}

void loop() {}
