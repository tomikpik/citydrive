# Internal app build, executed inside the toolchain container.
APP ?= citydrive
APP_DIR := .
OUT := build/$(APP)
include $(APP_DIR)/app.mk

PALM_CC ?= m68k-palmos-gcc
PALM_CXX ?= m68k-palmos-g++
PILRC ?= pilrc
BUILD_PRC ?= build-prc
SDK_FLAGS := -palmos4
CPPFLAGS += -I$(APP_DIR)/res -I$(APP_DIR)/src
CFLAGS ?= -Os -g -Wall
CXXFLAGS ?= -Os -g -Wall -fno-exceptions -fno-rtti
LDLIBS ?= -lPalmOSGlue

C_SRC := $(wildcard $(APP_DIR)/src/*.c)
CXX_SRC := $(wildcard $(APP_DIR)/src/*.cpp)
OBJ := $(patsubst $(APP_DIR)/src/%.c,$(OUT)/obj/%.c.o,$(C_SRC)) \
       $(patsubst $(APP_DIR)/src/%.cpp,$(OUT)/obj/%.cpp.o,$(CXX_SRC))
# Programs above 32 KB: a call reaches 32 KB, so an app.mk can name the files to link
# first, then the libraries (LINK_LIBS), then the rest, the most distant callers last.
# LINK_START: what must lie at the very front, with $(OUT)/sections.o if there is one.
ifneq ($(LINK_FIRST),)
LINK_OBJ := $(LINK_START) $(foreach f,$(LINK_FIRST),$(OUT)/obj/$(f).c.o) $(LINK_LIBS) $(foreach f,$(LINK_LAST),$(OUT)/obj/$(f).c.o)
else
LINK_OBJ := $(OBJ)
endif
# A program of several code resources names them in sections.def. SECTION_SIZE: allows them more than 32 KB.
SECTIONS :=
ifneq ($(wildcard $(APP_DIR)/sections.def),)
SECTIONS := $(OUT)/sections.o $(OUT)/sections.ld
$(OUT)/sections.ld $(OUT)/sections.s: $(APP_DIR)/sections.def $(APP_DIR)/app.mk mk/palm-app.mk
	@mkdir -p "$(@D)"
	m68k-palmos-multigen -b "$(OUT)/sections" "$<"
	$(if $(SECTION_SIZE),sed -i "s/LENGTH = 32768/LENGTH = $(SECTION_SIZE)/" "$(OUT)/sections.ld")
$(OUT)/sections.o: $(OUT)/sections.s
	$(PALM_CC) $(SDK_FLAGS) -c "$<" -o "$@"
endif
HEADERS := $(wildcard $(APP_DIR)/src/*.h $(APP_DIR)/res/*.h)
RCP := $(APP_DIR)/res/main.rcp
RES_DIR := $(OUT)/resources
RES_STAMP := $(OUT)/resources.stamp
EXE := $(OUT)/$(APP_NAME)
PRC := $(OUT)/$(APP_NAME).prc
LINKER := $(if $(CXX_SRC),$(PALM_CXX),$(PALM_CC))

.DEFAULT_GOAL := all
.DELETE_ON_ERROR:
.PHONY: all check

all: $(PRC)

# FAR_FILES: files whose functions lie in a second code resource, see scripts/far_calls.py.
$(foreach f,$(FAR_FILES),$(OUT)/obj/$(f).c.o): $(OUT)/obj/%.c.o: $(APP_DIR)/src/%.c $(HEADERS) $(APP_DIR)/app.mk mk/palm-app.mk scripts/far_calls.py
	@mkdir -p "$(@D)"
	$(PALM_CC) $(SDK_FLAGS) $(CPPFLAGS) $(CFLAGS) -S "$<" -o "$(OUT)/obj/$*.raw"
	python3 scripts/far_calls.py < "$(OUT)/obj/$*.raw" > "$(OUT)/obj/$*.s"
	$(PALM_CC) $(SDK_FLAGS) -c "$(OUT)/obj/$*.s" -o "$@"
	python3 scripts/far_calls.py --check "$@"

$(OUT)/obj/%.c.o: $(APP_DIR)/src/%.c $(HEADERS) $(APP_DIR)/app.mk mk/palm-app.mk
	@mkdir -p "$(@D)"
	$(PALM_CC) $(SDK_FLAGS) $(CPPFLAGS) $(CFLAGS) -c "$<" -o "$@"

$(OUT)/obj/%.cpp.o: $(APP_DIR)/src/%.cpp $(HEADERS) $(APP_DIR)/app.mk mk/palm-app.mk
	@mkdir -p "$(@D)"
	$(PALM_CXX) $(SDK_FLAGS) $(CPPFLAGS) $(CXXFLAGS) -c "$<" -o "$@"

$(EXE): $(OBJ) $(SECTIONS)
	@mkdir -p "$(@D)"
	$(LINKER) $(SDK_FLAGS) -g -o "$@" $(LINK_OBJ) $(filter %.ld,$(SECTIONS)) $(if $(LINK_START),,$(filter %.o,$(SECTIONS))) $(LDFLAGS) $(LDLIBS)

$(RES_STAMP): $(wildcard $(APP_DIR)/res/*) mk/palm-app.mk
	@rm -rf "$(RES_DIR)"
	@mkdir -p "$(RES_DIR)"
	$(PILRC) -q -I "$(APP_DIR)/res" "$(RCP)" "$(RES_DIR)"
	@touch "$@"

$(PRC): $(EXE) $(RES_STAMP) $(APP_DIR)/app.mk
ifneq ($(SECTIONS),)
	@# "static const" in a function of another part, or "extern const": the compiler gets the address wrong
	@if m68k-palmos-objdump -d "$(EXE)" | grep 'lea %a5@([0-9]'; then echo "wrong address of a constant"; exit 1; fi
endif
	$(BUILD_PRC) -o "$@" -n "$(APP_NAME)" -t appl -c "$(CREATOR)" -v "$(DB_VERSION)" $(wildcard $(APP_DIR)/sections.def) "$(EXE)" "$(RES_DIR)"/*.bin

check: $(PRC)
	python3 scripts/verify_prc.py "$<" --name "$(APP_NAME)" --creator "$(CREATOR)"
