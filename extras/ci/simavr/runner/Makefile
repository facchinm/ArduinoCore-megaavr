# Build arduino_sim against a simavr source tree with ATmega4809 support,
# built with
#   make -C $(SIMAVR)/simavr RELEASE=1
SIMAVR ?= $(HOME)/simavr
OBJ := $(firstword $(wildcard $(SIMAVR)/simavr/obj-*))
PARTS := $(SIMAVR)/examples/parts

CFLAGS ?= -O2 -g -Wall -Wextra
CPPFLAGS += -I$(SIMAVR)/simavr/sim -I$(PARTS)
LDLIBS += $(OBJ)/libsimavr.a -lelf -lm -lpthread

arduino_sim: arduino_sim.c i2c_eeprom.o
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ $^ $(LDLIBS)

# simavr's example part, not -Wextra clean
i2c_eeprom.o: $(PARTS)/i2c_eeprom.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -Wno-unused-parameter -c -o $@ $<

clean:
	rm -f arduino_sim i2c_eeprom.o

.PHONY: clean
