PYTHON ?= python3
PORT ?= 8000
SERIAL ?= /dev/ttyUSB0

.PHONY: test serve check flash monitor clean

test:
	./run.sh -m unittest discover -s src -p test_project.py

serve:
	PORT=$(PORT) ./run.sh src/server.py

check:
	scripts/check_live.sh

flash:
	scripts/flash.sh $(SERIAL)

monitor:
	scripts/serial.sh $(SERIAL)

clean:
	rm -f data/irrigation.db
