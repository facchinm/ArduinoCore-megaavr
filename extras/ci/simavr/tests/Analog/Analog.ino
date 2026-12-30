// Nano Every: analogRead() with the voltages of sim.json (A0..A3 are AIN3..0)
// and analogWrite() on TCA0 (pin 5 -> pin 7) and TCB1 (pin 3 -> pin 2).
#include <ArduinoSimTest.h>

TEST(analog_read) {
  CHECK_NEAR(analogRead(A0), 512, 2);
  CHECK_NEAR(analogRead(A1), 1023, 1);
  CHECK_NEAR(analogRead(A2), 0, 1);
  CHECK_NEAR(analogRead(A3), 205, 2);
}

TEST(analog_reference) {
  analogReference(INTERNAL2V5);
  CHECK_EQUAL(ADC0.CTRLC & ADC_REFSEL_gm, ADC_REFSEL_INTREF_gc);
  CHECK_EQUAL(VREF.CTRLA & VREF_ADC0REFSEL_gm, VREF_ADC0REFSEL_2V5_gc);
  CHECK_NEAR(analogRead(A3), 410, 2);   // 1 V of 2.5 V
  analogReference(INTERNAL1V1);
  CHECK_NEAR(analogRead(A3), 931, 2);   // 1 V of 1.1 V
  CHECK_EQUAL(analogRead(A0), 1023);    // above the reference
  analogReference(INTERNAL4V3);
  CHECK_NEAR(analogRead(A3), 236, 2);   // 1 V of 4.34 V
  analogReference(DEFAULT);             // 0.55 V on megaAVR 0
  CHECK_EQUAL(analogRead(A3), 1023);
  analogReference(VDD);
  CHECK_EQUAL(ADC0.CTRLC & ADC_REFSEL_gm, ADC_REFSEL_VDDREF_gc);
  CHECK_NEAR(analogRead(A0), 512, 2);
}

// one PWM period on TCA0 and TCB (CLKTCA, /64) is 256 * 4 us
TEST(pwm_tca) {
  pinMode(5, OUTPUT);
  analogWrite(5, 128);
  CHECK(TCA0.SINGLE.CTRLB & TCA_SINGLE_CMP2EN_bm);
  unsigned long high = pulseIn(7, HIGH, 5000);
  unsigned long low = pulseIn(7, LOW, 5000);
  REPORT("tca_high", high);
  REPORT("tca_low", low);
  CHECK_NEAR(high, 512UL, 16UL);
  CHECK_NEAR(high + low, 1020UL, 24UL);
  CHECK_EQUAL(TCA0.SINGLE.CMP2, 128u);
  analogWrite(5, 32);   // the new duty cycle starts with the next period
  delay(2);
  SIMTEST_SERIAL.flush();  // UART interrupts would stretch pulseIn()'s loop
  CHECK_NEAR(pulseIn(7, HIGH, 5000), 128UL, 12UL);
  analogWrite(5, 256);  // above 255: digital HIGH
  CHECK_EQUAL(digitalRead(7), HIGH);
  CHECK_EQUAL(pulseIn(7, LOW, 3000), 0UL);
  analogWrite(5, 0);
  CHECK_EQUAL(digitalRead(5), LOW);
  CHECK_EQUAL(digitalRead(7), LOW);
}

TEST(pwm_tcb) {
  pinMode(3, OUTPUT);
  analogWrite(3, 64);
  CHECK(TCB1.CTRLB & TCB_CCMPEN_bm);
  CHECK_EQUAL(TCB1.CCMPH, 64);
  unsigned long high = pulseIn(2, HIGH, 5000);
  unsigned long low = pulseIn(2, LOW, 5000);
  REPORT("tcb_high", high);
  REPORT("tcb_low", low);
  CHECK_NEAR(high, 256UL, 12UL);
  CHECK_NEAR(high + low, 1020UL, 24UL);
  analogWrite(3, 0);
  CHECK_EQUAL(digitalRead(2), LOW);
}

void setup() {
  SimTest.begin();
  RUN_TEST(analog_read);
  RUN_TEST(analog_reference);
  RUN_TEST(pwm_tca);
  RUN_TEST(pwm_tcb);
  SimTest.end();
}

void loop() {}
