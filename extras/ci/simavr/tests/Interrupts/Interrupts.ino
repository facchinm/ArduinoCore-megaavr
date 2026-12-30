// Nano Every: CPUINT semantics. Inside an ISR the I flag stays set and
// CPUINT.STATUS.LVL0EX blocks the other level 0 vectors; Serial raises its
// DRE vector to level 1 to drain the buffer when written from an ISR.
// Pin 3 is wired to pin 2 by the runner.
#include <ArduinoSimTest.h>

volatile uint8_t isrSreg, isrStatus, outStatus;
volatile unsigned long isrMillisDelta;
volatile bool printed;

void probe() {
  isrSreg = SREG;
  isrStatus = CPUINT.STATUS;
}

void blockMillis() {
  // the millis() timer (TCB3, level 0) can't run inside this ISR
  unsigned long m = millis();
  delayMicroseconds(3000);
  isrMillisDelta = millis() - m;
}

void printFromIsr() {
  // more than the 64 byte TX buffer
  for (int i = 0; i < 4; i++)
    SIMTEST_SERIAL.println(F("printing from an ISR: this line is about 50 chars"));
  printed = true;
}

static void pulse() {
  digitalWrite(3, HIGH);
  delayMicroseconds(10);
  digitalWrite(3, LOW);
  delayMicroseconds(10);
}

TEST(levels) {
  pinMode(3, OUTPUT);
  outStatus = CPUINT.STATUS;
  CHECK_EQUAL(outStatus, 0);
  attachInterrupt(digitalPinToInterrupt(2), probe, RISING);
  pulse();
  detachInterrupt(digitalPinToInterrupt(2));
  CHECK(isrSreg & CPU_I_bm);
  CHECK_EQUAL(isrStatus, CPUINT_LVL0EX_bm);
  CHECK_EQUAL(CPUINT.STATUS, 0);
}

TEST(level0_blocked) {
  attachInterrupt(digitalPinToInterrupt(2), blockMillis, RISING);
  pulse();
  detachInterrupt(digitalPinToInterrupt(2));
  CHECK_EQUAL(isrMillisDelta, 0UL);
}

TEST(serial_from_isr) {
  SIMTEST_SERIAL.flush();
  attachInterrupt(digitalPinToInterrupt(2), printFromIsr, RISING);
  pulse();
  detachInterrupt(digitalPinToInterrupt(2));
  CHECK(printed);
  // the DRE vector was elevated to level 1 while in the ISR, and the previous
  // LVL1VEC (none) is restored once the buffer drained
  SIMTEST_SERIAL.flush();
  CHECK_EQUAL(CPUINT.LVL1VEC, 0);
}

void setup() {
  SimTest.begin();
  RUN_TEST(levels);
  RUN_TEST(level0_blocked);
  RUN_TEST(serial_from_isr);
  SimTest.end();
}

void loop() {}
