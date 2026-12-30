// Nano Every: the NVMCTRL EEPROM model (page buffer, commands, .eeprom section)
#include <ArduinoSimTest.h>
#include <EEPROM.h>
#include <avr/eeprom.h>

uint8_t EEMEM initial[4] = {1, 2, 3, 4};  // loaded from the ELF by simavr

TEST(eeprom_section) {
  CHECK_EQUAL(eeprom_read_byte(&initial[0]), 1);
  CHECK_EQUAL(eeprom_read_byte(&initial[3]), 4);
  CHECK_EQUAL(EEPROM.read(200), 0xFF);  // erased
}

TEST(page_buffer) {
  volatile uint8_t *mapped = (volatile uint8_t *)EEPROM_START;
  EEPROM.write(100, 0x11);
  // a store only loads the page buffer
  mapped[100] = 0x55;
  CHECK_EQUAL(mapped[100], 0x11);
  CHECK_EQUAL(NVMCTRL.ADDR, EEPROM_START + 100);
  // write page without erase: bits can only go from 1 to 0
  _PROTECTED_WRITE_SPM(NVMCTRL.CTRLA, NVMCTRL_CMD_PAGEWRITE_gc);
  CHECK_EQUAL(mapped[100], 0x11 & 0x55);
  // page buffer clear: nothing to commit
  mapped[100] = 0x00;
  _PROTECTED_WRITE_SPM(NVMCTRL.CTRLA, NVMCTRL_CMD_PAGEBUFCLR_gc);
  _PROTECTED_WRITE_SPM(NVMCTRL.CTRLA, NVMCTRL_CMD_PAGEERASEWRITE_gc);
  CHECK_EQUAL(mapped[100], 0x11 & 0x55);
  // erase only touches the bytes that were loaded
  EEPROM.write(101, 0x22);
  mapped[100] = 0;
  _PROTECTED_WRITE_SPM(NVMCTRL.CTRLA, NVMCTRL_CMD_PAGEERASE_gc);
  CHECK_EQUAL(mapped[100], 0xFF);
  CHECK_EQUAL(mapped[101], 0x22);
  CHECK(!(NVMCTRL.STATUS & NVMCTRL_EEBUSY_bm));
  CHECK(NVMCTRL.INTFLAGS & NVMCTRL_EEREADY_bm);
}

TEST(block_api) {
  const char msg[] = "megaAVR";
  eeprom_update_block(msg, (void *)40, sizeof(msg));
  char back[sizeof(msg)];
  eeprom_read_block(back, (const void *)40, sizeof(msg));
  CHECK_STRING(back, msg);
  // across a page boundary (32 byte pages)
  for (int i = 0; i < 40; i++) EEPROM.write(20 + i, i);
  bool ok = true;
  for (int i = 0; i < 40; i++) ok &= EEPROM.read(20 + i) == i;
  CHECK(ok);
}

void setup() {
  SimTest.begin();
  RUN_TEST(eeprom_section);
  RUN_TEST(page_buffer);
  RUN_TEST(block_api);
  SimTest.end();
}

void loop() {}
