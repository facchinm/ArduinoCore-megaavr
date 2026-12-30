# simavr hardware tests

On-target tests for the core, run on a simulated Nano Every (ATmega4809)
with [simavr](https://github.com/buserror/simavr). They check that things
really work (timing, serial, pins, interrupts and their levels, ADC, PWM,
SPI, I2C, EEPROM) and not only that they compile. The workflow is
`.github/workflows/simavr-tests.yml`.

The ATmega4809 support (AVR-0 PORT, TCA, TCB, ADC, SPI, TWI, NVMCTRL, CPUINT)
is in the `mega4809` branch of https://github.com/facchinm/simavr until it is
merged upstream. The harness is the same as in ArduinoCore-avr
(`extras/ci/simavr` there), minus native USB.

```
extras/ci/simavr/
├── run_tests.py                 build + run + parse, writes a CI summary
├── runner/arduino_sim.c         small simavr front end (test bench wiring)
├── libraries/ArduinoSimTest/    tiny test harness used by the sketches
└── tests/<Name>/<Name>.ino      one sketch per test group
             └── sim.json        optional: runner arguments for this test
```

## Writing tests

```cpp
#include <ArduinoSimTest.h>

TEST(addition) {
  CHECK(1 + 1 == 2);
  CHECK_EQUAL(2 + 2, 4);
  CHECK_NEAR(analogRead(A0), 512, 2);
  CHECK_STRING(String(42).c_str(), "42");
}

void setup() {
  SimTest.begin();
  RUN_TEST(addition);
  SimTest.end();   // prints the summary and stops the simulation
}
void loop() {}
```

The output uses the same markers as the Arduino_Testing library of
Arduino_CoreTesting (`Test "x" terminated: Success`, `ARESULT "k" = "v"`,
`Execution Terminated`), on `Serial` (USART3 on the Nano Every).
`SimTest.end()` halts the MCU with interrupts disabled, which ends the
simulation; a test that never gets there fails on the simulated time limit.

`sim.json` sets up the test bench:

```json
{
  "args":    ["-I", "200", "-i", "text sent to Serial at 200 ms\n"],
  "boards":  {"every": ["-p", "F5:A0"]},
  "timeout": 5
}
```

`"skip"` and `"only"` (lists of board ids) restrict a test to some boards.

Runner options:

| option | meaning |
|---|---|
| `-m mcu -f hz` | MCU and clock (set by `run_tests.py` from the board) |
| `-t s` | simulated time limit in seconds (default 10) |
| `-u n` | UART used as console (default 0) |
| `-I ms` `-i str` | send `str` (C escapes) to the console RX at `ms`, once the sketch enabled the receiver; repeat for more chunks. Input is paced, it never overruns the UART |
| `-x a:b` | connect UART `a` TX to UART `b` RX |
| `-p F5:A0` | wire output of port pin PF5 to input PA0 (port names, not Arduino pin numbers: on the Nano Every pin 3 is PF5, pin 2 is PA0) |
| `-a ch:mV` | voltage on ADC channel `ch` (AINn; VDD = 5 V) |
| `-s` | SPI loopback (MISO = MOSI) |
| `-e addr` | a 256 byte I2C EEPROM (24C02) at the 7-bit address `addr` |
| `-v` | verbose simavr logging |

Exit status: 0 the sketch halted, 2 time limit reached, 3 crash, 1 usage or
setup error.

## Running locally (Linux or WSL)

```sh
sudo apt-get install libelf-dev gcc-avr avr-libc
git clone --branch mega4809 https://github.com/facchinm/simavr ~/simavr-4809
make -C ~/simavr-4809/simavr RELEASE=1
make -C extras/ci/simavr/runner SIMAVR=~/simavr-4809

# the repository must be installed as a platform, e.g. in the sketchbook:
#   ~/Arduino/hardware/dev/megaavr -> this repository (with cores/arduino/api)
# plus "arduino-cli core install arduino:megaavr" for the toolchain
python3 extras/ci/simavr/run_tests.py --vendor dev -v
```

`--test Name` runs a single sketch, `--json` saves the full output.
`--build-only` and `--prebuilt` split building and running: build with a
toolchain that only runs elsewhere, then run the ELFs left in `--build-root`.
Build directories (`--build-root`, default `build-simavr`) are reused between
runs; after restoring older files (e.g. `git checkout`, `rsync -a`) add
`--cli-arg=--clean` to avoid testing stale objects.

## Boards and limits

| id | board | simulated MCU |
|---|---|---|
| `every` | Arduino Nano Every | atmega4809 @ 16 MHz, console on USART3 |

* The Uno WiFi Rev2 has the same MCU but a different pinout; it only gets
  the build and code size checks for now.
* The CPU is cycle accurate, the peripherals are modelled at register level.
  Not simulated: TCA split mode and dual slope PWM, SPI buffer mode, TWI
  slave mode, arbitration and timeouts, flash self-programming and NVM busy
  times, CPUINT round robin and the compact vector table.
