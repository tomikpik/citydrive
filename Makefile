# CityDrive for the Palm m130. All Palm OS compilation takes place inside Docker, the tests run on the host.
IMAGE ?= citydrive-buildkit
PLATFORM ?= linux/amd64
DOCKER ?= docker
DOCKER_RUN = $(DOCKER) run --rm --platform $(PLATFORM) --network none \
	--user $$(id -u):$$(id -g) -e HOME=/tmp \
	--mount "type=bind,source=$(CURDIR),target=/work" -w /work

.DEFAULT_GOAL := help
.PHONY: help image app shell trailer demo clean
help:
	@echo "make image      Build the toolchain image (once, needs the network)"
	@echo "make app        Compile build/citydrive/CityDrive.prc with that image"
	@echo "make test       Tests on the computer, without Docker or a Palm"
	@echo "make emu-test   Run the compiled 68000 code in an emulator (after make app)"
	@echo "make trailer    Make docs/media again (needs ffmpeg, ImageMagick, gifsicle)"
	@echo "make demo       Make docs/index.html, the game for a browser"
	@echo "make shell      Open a shell in the toolchain image"
	@echo "make clean      Remove build/"

image:
	$(DOCKER) build --platform $(PLATFORM) -t $(IMAGE) .
app:
	$(DOCKER_RUN) $(IMAGE) make -f mk/palm-app.mk check
shell:
	$(DOCKER_RUN) -it $(IMAGE) /bin/bash
trailer:
	./trailer/make.sh
# Clang for WebAssembly in a small image of its own, built at the first use (needs the network then).
WEB_IMAGE ?= citydrive-web
demo:
	@$(DOCKER) image inspect $(WEB_IMAGE) >/dev/null 2>&1 || $(DOCKER) build -t $(WEB_IMAGE) web
	WEB_IMAGE=$(WEB_IMAGE) python3 web/build.py docs/index.html
clean:
	rm -rf build

# The game without its Palm OS parts; tests/mq_model.h plays the graphics chip.
SRC := $(addprefix src/,car.c crash.c town.c street.c ground.c paint.c auto.c near.c photo.c props.c inverse.c art.c colors.c trap.c mq.c)
HOST_CC ?= cc
HOST_CFLAGS ?= -std=c89 -O2 -Wall -Wextra -Werror -pedantic
# The parts do not depend on each other and run at the same time.
PARTS := test-drive test-main test-world test-demo test-scripts
.PHONY: test $(PARTS)
test:
	@mkdir -p build/host
	@$(MAKE) -j 5 $(PARTS)
test-drive:
	$(HOST_CC) $(HOST_CFLAGS) -Isrc -Itests $(SRC) tests/test_city_drive.c -o build/host/test_city_drive
	./build/host/test_city_drive & a=$$!; CITY_FEW=1 ./build/host/test_city_drive & b=$$!; wait $$a && wait $$b
test-main:
	$(HOST_CC) -std=gnu99 -O1 -g -w -Itests/palm -Isrc -Ires -Itests tests/test_drive_main.c src/title.c src/world.c src/watch.c $(SRC) -o build/host/test_drive_main
	./build/host/test_drive_main
test-world:
	$(HOST_CC) $(HOST_CFLAGS) -Isrc -Itests $(SRC) src/title.c src/world.c tests/test_world.c -o build/host/test_world
	./build/host/test_world
test-demo:
	$(HOST_CC) -std=c99 -O2 -Wall -Wextra -Wno-unused-function -Isrc -Itests $(SRC) src/title.c src/world.c tests/test_demo.c -o build/host/test_demo
	./build/host/test_demo
test-scripts:
	python3 -m unittest discover -s scripts

# Compiler and 16-bit errors do not show in "make test". EMU_PYTHON needs "pip install machine68k".
EMU_PYTHON ?= python3
.PHONY: emu-test
emu-test:
	@mkdir -p build/host
	$(HOST_CC) $(HOST_CFLAGS) -Isrc -Itests $(SRC) tests/test_city_drive.c -o build/host/views_drive
	./build/host/views_drive views > build/host/drive.bin
	CITY_FEW=1 ./build/host/views_drive views > build/host/drive16.bin
	$(HOST_CC) $(HOST_CFLAGS) -Isrc -Itests $(SRC) src/title.c src/world.c tests/test_world.c -o build/host/views_world
	./build/host/views_world views > build/host/world.bin
	$(DOCKER_RUN) $(IMAGE) sh -c 'for x in text data; do m68k-palmos-objcopy -O binary -j .$$x build/citydrive/CityDrive build/host/drv.$$x; done; m68k-palmos-objcopy -O binary -j front build/citydrive/CityDrive build/host/drv.front; m68k-palmos-nm build/citydrive/CityDrive > build/host/drv.nm; m68k-palmos-objdump -t build/citydrive/CityDrive | grep "(sec  2)" > build/host/drv.fun; m68k-palmos-objdump -h build/citydrive/CityDrive | grep " .bss " > build/host/drv.bss'
	@for p in 0 1 2 3; do EMU_PART=$$p/4 $(EMU_PYTHON) tests/emu_drive.py build/host/drv build/host/drive.bin $(EMU_ARGS) & all="$$all $$!"; done; \
	for p in 1/8 6/8; do CITY_FEW=1 EMU_PART=$$p $(EMU_PYTHON) tests/emu_drive.py build/host/drv build/host/drive16.bin & all="$$all $$!"; done; \
	$(EMU_PYTHON) tests/emu_palm.py build/citydrive/CityDrive.prc & all="$$all $$!"; SOUND=edge $(EMU_PYTHON) tests/emu_palm.py build/citydrive/CityDrive.prc & all="$$all $$!"; \
	$(EMU_PYTHON) tests/emu_title.py build/host/drv & all="$$all $$!"; \
	$(EMU_PYTHON) tests/emu_world.py build/host/drv build/host/world.bin & all="$$all $$!"; \
	$(EMU_PYTHON) tests/emu_start.py build/citydrive/CityDrive.prc $$(awk '$$3=="AppMain"{print $$1}' build/host/drv.nm) & all="$$all $$!"; \
	( $(EMU_PYTHON) tests/emu_watch.py build/host/drv build/host/watch.pdb && $(EMU_PYTHON) tests/drive_report.py build/host/watch.pdb build/host/drv > build/host/watch.txt ) & all="$$all $$!"; \
	bad=0; for p in $$all; do wait $$p || bad=1; done; exit $$bad
