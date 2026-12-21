# SPDX-License-Identifier: MPL-2.0
# Aura for NBT Manager: animated scenes drawn with OpenGL ES 2, with menus
# and text in LVGL widgets (third_party/lvgl, a submodule). Targets:
#   host              build/nbt-aura-host (Linux, X11)
#   test              the unit tests of the logic (unit-test), then the Python
#                     tests (the host build started as NBT Manager starts it,
#                     the package, the notices)
#   unit-test         the logic alone (tests/unit/), under ASan and UBSan
#   test-asan         the launches under AddressSanitizer and UBSan
#   check-static-init nothing of ours runs before main
#   notice            legal/NOTICE.txt (notice-check: it is current)
# For the head unit, with the NBT toolchain, in three forms (FORM):
#   module            build/nbt-aura.so, loaded into NBT Manager's nbt-runner
#   guest             build/nbt-aura.guest, nbt-runner's child process
#   native            build/nbt-aura-native, a program of its own, without
#                     the runner; native-check: its imports exist on the car
#   vm-test           FORM's payload in the SDK's VM
#   package           FORM's signed package (APP_KEY; APP_VERSION, APP_SEQ)
#   format, clean
SHELL := /bin/bash

# Build artifact stem. The separate installation ID lives in release/package.args.
APP := aura

BUILD_DIR ?= build
OBJ_DIR := $(BUILD_DIR)/obj

APP_VERSION ?= $(strip $(shell cat VERSION))
APP_SEQ ?= 1000
APP_KEY ?=
# Sibling NBTFoundry checkouts; override as needed. The SDK is built into
# $(BUILD_DIR)/sdk; the manager is only needed for packaging.
NBT_SDK_DIR ?= ../sdk
NBT_MGR_DIR ?= ../manager
CC ?= gcc
CXX ?= g++
PYTHON ?= python3

NBT_SDK_BUILD_DIR := $(abspath $(BUILD_DIR))/sdk
include $(NBT_SDK_DIR)/nbt-sdk.mk
# Each kind of object rebuilds when its compile command changes (the SDK's
# nbt-stamp.mk; the stamps are written at the end of this file).
stamp = $(OBJ_DIR)/$(1).stamp
ifeq ($(value nbt_stamp),)
$(error $(NBT_SDK_ROOT) has no nbt-stamp.mk: update that SDK checkout)
endif

# --- LVGL (MIT), unmodified: its own source list, without its demos and
# examples. Its C++ sources (ThorVG) and assembly are for features left off
# in src/lv_conf.h. One library per kind of build. ---
LVGL_PATH := $(abspath third_party/lvgl)
ifeq ($(wildcard $(LVGL_PATH)/lvgl.mk),)
$(error no LVGL in $(LVGL_PATH): git submodule update --init)
endif
lvgl_saved_cflags := $(CFLAGS)
lvgl_saved_cxxflags := $(CXXFLAGS)
include $(LVGL_PATH)/lvgl.mk
LVGL_SRC := $(sort $(filter $(LVGL_PATH)/src/%,$(CSRCS)))
CFLAGS := $(lvgl_saved_cflags)
CXXFLAGS := $(lvgl_saved_cxxflags)
lvgl_objs = $(patsubst $(LVGL_PATH)/%.c,$(OBJ_DIR)/$(1)/lvgl/%.o,$(LVGL_SRC))
LVGL_DEFS := -DLV_CONF_INCLUDE_SIMPLE -Isrc -I$(LVGL_PATH)

# --- Our sources ---
# The logic (no window, no LVGL, no SDK): core/, look/ and each scene's files
# other than its *_gl.cpp. It is what the unit tests in tests/unit/ link.
LOGIC_SRC := $(sort $(wildcard src/core/*.cpp src/look/*.cpp)) \
	$(filter-out %_gl.cpp,$(sort $(wildcard src/scenes/*/*.cpp)))
# With a window: OpenGL ES 2 (gl/, a scene's *_gl.cpp), LVGL (ui/), platform
# (SDK-facing helpers), the loop.
APP_SRC := $(LOGIC_SRC) \
	$(sort $(wildcard src/gl/*.cpp src/platform/*.cpp src/scenes/*/*_gl.cpp src/ui/*.cpp)) \
	src/main.cpp
APP_INC := $(NBT_SDK_INC) -Isrc -isystem $(LVGL_PATH) -DLV_CONF_INCLUDE_SIMPLE
APP_CXXFLAGS := -std=c++11 -O2 -Wall -Wextra -Werror -Wdouble-promotion -fno-exceptions -fno-rtti $(CXXFLAGS)
ASAN_FLAGS := -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer
objs = $(patsubst %.cpp,$(OBJ_DIR)/$(1)/%.o,$(2))

# LVGL's own warnings are its business: -w.
HOST_COMPILE = $(CXX) $(APP_INC) $(APP_CXXFLAGS)
ASAN_COMPILE = $(HOST_COMPILE) $(ASAN_FLAGS)
HOST_C_COMPILE = $(CC) -std=gnu99 -O2 -w $(LVGL_DEFS) $(CFLAGS)

HOST_APP := $(BUILD_DIR)/nbt-$(APP)-host
ASAN_APP := $(BUILD_DIR)/nbt-$(APP)-asan
# The tests name the build they start in NBT_<APP>_APP.
APP_ENV := NBT_$(shell echo $(APP) | tr a-z- A-Z_)_APP

.PHONY: all host unit-test test test-asan check-static-init format module guest native native-check vm-test package \
	notice notice-check clean

all: host test

# --- Embedded assets: each assets/*.S pulls its data in with .incbin and is
# assembled for each ABI. A film's frames are inflated once into the build
# tree; a sound is raw PCM in assets/. ---
ASSET_ASM := $(sort $(wildcard assets/*.S))
FILMS_RAW := $(patsubst assets/%.nv12.gz,$(BUILD_DIR)/assets/%.nv12,$(sort $(wildcard assets/*.nv12.gz)))
ASSET_DATA := $(FILMS_RAW) $(sort $(wildcard assets/*.s16le))
asset_objs = $(patsubst assets/%.S,$(OBJ_DIR)/$(1)/assets/%.o,$(ASSET_ASM))

# $(1) writes to the temporary file; never publish partial frames or objects.
asset_output = mkdir -p -- "$(@D)" && tmp=$$(mktemp -- "$@.XXXXXX") && \
	trap 'rm -f -- "$$tmp"' EXIT && $(1) && mv -f -- "$$tmp" "$@"
asset_assemble = $(call asset_output,$(1) -Xassembler -I -Xassembler "$(BUILD_DIR)/assets/" \
	-Xassembler -I -Xassembler assets -c "$<" -o "$$tmp")

# Kept between builds: make would delete a pattern rule's product after use.
.SECONDARY: $(FILMS_RAW)
$(BUILD_DIR)/assets/%.nv12: assets/%.nv12.gz
	@$(call asset_output,gzip -dc -- "$<" > "$$tmp")

# Host and ASan share these read-only data objects; there is no code to instrument.
$(OBJ_DIR)/host/assets/%.o: assets/%.S $(ASSET_DATA) $(call stamp,host-c)
	$(call asset_assemble,$(CC) $(CFLAGS))

$(OBJ_DIR)/mod/assets/%.o: assets/%.S $(ASSET_DATA) $(call stamp,mod-c) | nbt-sdk-mod
	$(call asset_assemble,$(NBT_MOD_CC) $(NBT_MOD_ARCH))

$(OBJ_DIR)/native/assets/%.o: assets/%.S $(ASSET_DATA) $(call stamp,native-c)
	$(call asset_assemble,$(NBT_QNX_CC) $(NBT_QNX_ARCH))

# --- Host (Linux, X11) ---
$(OBJ_DIR)/host/%.o: %.cpp $(call stamp,host)
	@mkdir -p $(dir $@)
	$(HOST_COMPILE) -MMD -MP -c $< -o $@

$(OBJ_DIR)/host/lvgl/%.o: $(LVGL_PATH)/%.c $(call stamp,host-c)
	@mkdir -p $(dir $@)
	@$(HOST_C_COMPILE) -MMD -MP -c $< -o $@

$(BUILD_DIR)/liblvgl-host.a: $(call lvgl_objs,host)
	@rm -f $@
	@ar rcs $@ $^
	@echo "liblvgl-host.a: $(words $^) objects"

$(HOST_APP): $(call objs,host,$(APP_SRC)) $(call asset_objs,host) $(BUILD_DIR)/liblvgl-host.a $(NBT_SDK_FRONT_HOST_LIBS)
	$(CXX) $^ $(LDFLAGS) $(NBT_SDK_HOST_LDLIBS) -o $@

host: $(HOST_APP)

# --- Sanitizer build: ours under ASan and UBSan, with the host's LVGL ---
$(OBJ_DIR)/asan/%.o: %.cpp $(call stamp,asan)
	@mkdir -p $(dir $@)
	$(ASAN_COMPILE) -MMD -MP -c $< -o $@

$(ASAN_APP): $(call objs,asan,$(APP_SRC)) $(call asset_objs,host) $(BUILD_DIR)/liblvgl-host.a $(NBT_SDK_FRONT_ASAN_LIBS)
	$(CXX) $(ASAN_FLAGS) $^ $(LDFLAGS) $(NBT_SDK_HOST_LDLIBS) -o $@

# --- Tests ---
# The logic alone, under ASan and UBSan: no window, no LVGL, no SDK.
UNIT_TEST := $(BUILD_DIR)/aura-unit-test
UNIT_SRC := $(sort $(shell find tests/unit -name '*.cpp'))
$(UNIT_TEST): $(UNIT_SRC) $(LOGIC_SRC) $(shell find src tests/unit -name '*.hpp')
	@mkdir -p $(dir $@)
	$(CXX) -Isrc -Itests/unit $(APP_CXXFLAGS) $(ASAN_FLAGS) $(UNIT_SRC) $(LOGIC_SRC) -o $@

unit-test: $(UNIT_TEST)
	ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 $(UNIT_TEST)

test: host unit-test
	$(APP_ENV)=$(abspath $(HOST_APP)) NBT_MGR_DIR=$(abspath $(NBT_MGR_DIR)) NBT_SDK_DIR=$(NBT_SDK_ROOT) \
		NBT_APP_FORM=$(FORM) $(PYTHON) -m unittest discover -s tests -v

test-asan: $(ASAN_APP)
	ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
		$(APP_ENV)=$(abspath $(ASAN_APP)) $(PYTHON) -m unittest discover -s tests -v -k Launch

# Our objects only: LVGL has no C++.
check-static-init: $(call objs,host,$(APP_SRC)) $(call asset_objs,host)
	@set -e; \
	for obj in $^; do \
		ctors="$$(readelf -S "$$obj" | awk '/\.init_array|\.ctors/ {print $$2}')"; \
		if test -n "$$ctors"; then \
			echo "ERROR: static constructor section in $$obj: $$ctors"; exit 1; \
		fi; \
	done; \
	echo "OK: no .init_array/.ctors in our objects"
	+@$(NBT_SDK_MAKE) check-static-init

format:
	clang-format -i $$(find src tests -name '*.cpp' -o -name '*.hpp')

# --- The head unit: built with the NBT toolchain ("make toolchain" in the
# SDK once; its docs/native-apps.md). ---
# The form the package carries. An application keeps one and drops the rest:
#   module  loaded into NBT Manager's nbt-runner; not for GPL or LGPL code
#   guest   nbt-runner's child process; the only form for GPL or LGPL code
#   native  an ordinary program of the head unit's system, linking the car's
#           own libraries, started by NBT Manager without the runner
FORM ?= module

# With the runner: the same objects link as a module or as a guest.
MOD_APP := $(BUILD_DIR)/nbt-$(APP).so
GUEST_APP := $(BUILD_DIR)/nbt-$(APP).guest
# The app, LVGL, its fonts, the adapted fireplace strip and the sound
# recordings (dedicated to the public domain).
APP_LICENSE := MPL-2.0 AND MIT AND OFL-1.1 AND CC-BY-SA-4.0 AND CC0-1.0
MOD_COMPILE = $(NBT_MOD_CXX) $(NBT_MOD_CXXFLAGS) -O2 -std=c++11 -Wall -Wextra -Werror -Wdouble-promotion \
	-fno-exceptions -fno-rtti $(APP_INC)
MOD_C_COMPILE = $(NBT_MOD_CC) $(NBT_MOD_CFLAGS) -std=gnu99 -O2 -w $(LVGL_DEFS)

$(OBJ_DIR)/mod/%.o: %.cpp $(call stamp,mod) | nbt-sdk-mod
	@mkdir -p $(dir $@)
	$(MOD_COMPILE) -MMD -MP -c $< -o $@

$(OBJ_DIR)/mod/lvgl/%.o: $(LVGL_PATH)/%.c $(call stamp,mod-c) | nbt-sdk-mod
	@mkdir -p $(dir $@)
	@$(MOD_C_COMPILE) -MMD -MP -c $< -o $@

$(BUILD_DIR)/liblvgl-mod.a: $(call lvgl_objs,mod)
	@rm -f $@
	@$(NBT_MOD_AR) rcs $@ $^
	@echo "liblvgl-mod.a: $(words $^) objects"

MOD_OBJ := $(call objs,mod,$(APP_SRC)) $(call asset_objs,mod) $(BUILD_DIR)/liblvgl-mod.a

$(MOD_APP): $(MOD_OBJ) $(NBT_SDK_MOD_DEPS)
	$(call nbt_module_link,$@,$(MOD_OBJ),$(APP_LICENSE))
	@size=$$(stat -c %s $@); echo "$@: $$((size / 1024)) KiB ($$size bytes; a package holds 64 MiB)"

$(GUEST_APP): $(MOD_OBJ) $(NBT_SDK_MOD_DEPS)
	$(call nbt_guest_link,$@,$(MOD_OBJ),$(APP_LICENSE))
	@size=$$(stat -c %s $@); echo "$@: $$((size / 1024)) KiB ($$size bytes; a package holds 64 MiB)"

module: $(MOD_APP)
guest: $(GUEST_APP)

# Without the runner: the toolchain's target for the head unit's own system.
# The car's libraries come as link stubs; the program links the real ones
# when it starts.
NATIVE_APP := $(BUILD_DIR)/nbt-$(APP)-native
NATIVE_COMPILE = $(NBT_QNX_CXX) $(NBT_QNX_CXXFLAGS) $(NBT_QNX_SDK_INC) $(APP_INC) $(APP_CXXFLAGS)
NATIVE_C_COMPILE = $(NBT_QNX_CC) $(NBT_QNX_CFLAGS) -std=gnu99 -O2 -w $(LVGL_DEFS)

$(OBJ_DIR)/native/%.o: %.cpp $(call stamp,native)
	@mkdir -p $(dir $@)
	$(NATIVE_COMPILE) -MMD -MP -c $< -o $@

$(OBJ_DIR)/native/lvgl/%.o: $(LVGL_PATH)/%.c $(call stamp,native-c)
	@mkdir -p $(dir $@)
	@$(NATIVE_C_COMPILE) -MMD -MP -c $< -o $@

$(BUILD_DIR)/liblvgl-native.a: $(call lvgl_objs,native)
	@rm -f $@
	@$(NBT_LLVM_BIN)/llvm-ar rcs $@ $^
	@echo "liblvgl-native.a: $(words $^) objects"

$(NATIVE_APP)-unstripped: $(call objs,native,$(APP_SRC)) $(call asset_objs,native) $(BUILD_DIR)/liblvgl-native.a $(NBT_SDK_FRONT_QNX_LIBS)
	$(call nbt_qnx_link,$@,$(filter %.o %.a,$^),$(NBT_SDK_QNX_LDLIBS))

$(NATIVE_APP): $(NATIVE_APP)-unstripped
	$(NBT_LLVM_BIN)/llvm-strip -o $@ $<
	@size=$$(stat -c %s $@); echo "$@: $$((size / 1024)) KiB ($$size bytes; a package holds 64 MiB)"

native: $(NATIVE_APP)

# The program's imports must exist on the car (CAR_SYSROOT: a sysroot of the
# release the car runs; skipped without); its window library calls its kdMain.
# (A module or a guest was checked when it was linked.)
CAR_SYSROOT ?=
native-check: native
	@$(NBT_LLVM_BIN)/llvm-nm -D --defined-only $(NATIVE_APP)-unstripped | grep -qw kdMain \
		|| { echo "$(NATIVE_APP): kdMain is not exported"; exit 1; }
	@if test -d "$(CAR_SYSROOT)"; then \
		$(PYTHON) $(NBT_SDK_ROOT)/tools/check_qnx_imports.py --sysroot "$(CAR_SYSROOT)" \
			--readelf $(NBT_MOD_READELF) $(NATIVE_APP)-unstripped; \
	else echo "skipped: CAR_SYSROOT names no sysroot of the car's system"; fi

PAYLOAD_module := $(MOD_APP)
PAYLOAD_guest := $(GUEST_APP)
PAYLOAD_native := $(NATIVE_APP)
PAYLOAD := $(PAYLOAD_$(FORM))
ifeq ($(PAYLOAD),)
$(error FORM is module, guest or native, not "$(FORM)")
endif

# --- The payload in the SDK's VM under QEMU (no GPU, no sound;
# sdk/docs/native-apps.md for what it needs): the health check, which builds
# the screen and draws a frame off screen, and with the runner (which fakes
# both) a user launch that must draw frames and stop cleanly. ---
ifeq ($(FORM),native)
VM_DIR := $(BUILD_DIR)/vm
vm-test: $(NATIVE_APP)
	@mkdir -p $(VM_DIR)
	cp $(NATIVE_APP) $(VM_DIR)/nbt-$(APP)
	QEMU_RUN_SECS=60 $(NBT_SDK_VM_RUN) \
		-c "NBT_LAUNCH=check NBT_DATA_DIR=/dev/shmem nbt-$(APP) &" -c "waitfor /none 10" \
		-c "slay -s TERM nbt-$(APP)" -c "waitfor /none 2" \
		-x 'ready, 1280x480' \
		$(VM_DIR)/nbt-$(APP)
else
VM_RUN := NBT_DATA_DIR=/dev/shmem nbt-runner --nbt-payload /proc/boot/$(notdir $(PAYLOAD))
vm-test: $(NBT_SDK_RUNNER) $(PAYLOAD)
	QEMU_RUN_SECS=120 $(NBT_SDK_VM_RUN) \
		-c "NBT_LAUNCH=check $(VM_RUN) &" \
		-c "waitfor /none 10" -c "slay -s TERM nbt-runner" -c "waitfor /none 3" \
		-c "NBT_LAUNCH=user NBT_SURFACE=5 NBT_RUNNER_FAKE_GL=1 NBT_RUNNER_FAKE_AUDIO=1 $(VM_RUN) &" \
		-c "waitfor /none 20" -c "slay -s TERM nbt-runner" -c "waitfor /none 3" \
		-x 'ready, 1280x480' -x 'fake-gl: closed: [1-9][0-9]* frames' \
		$^
endif

# --- The signed package: release/package.args describes it; a native
# program declares no runner (release/native.args, read after it). ---
PACKAGE_INPUT ?= $(PAYLOAD)
PACKAGE := $(BUILD_DIR)/$(APP)-$(APP_VERSION).nbt
PACKAGE_ARGS := @release/package.args $(if $(filter native,$(FORM)),@release/native.args)

package: $(PACKAGE_INPUT)
	@test -f "$(APP_KEY)" || { echo "APP_KEY must name the RSA signing key"; exit 1; }
	@test -f "$(NBT_MGR_DIR)/tools/package.py" || { echo "NBT_MGR_DIR=$(NBT_MGR_DIR) has no tools/package.py"; exit 1; }
	rm -f $(PACKAGE)
	$(PYTHON) $(NBT_MGR_DIR)/tools/package.py $(PACKAGE_ARGS) \
		--version "$(APP_VERSION)" \
		--sequence "$(APP_SEQ)" \
		--key "$(APP_KEY)" \
		--output $(PACKAGE) \
		$(PACKAGE_INPUT)

# legal/NOTICE.txt (tools/make_notice.py, with LVGL's notices): again when a
# dependency, the SDK or the toolchain changes; `make test` fails until then.
notice:
	NBT_SDK_DIR=$(NBT_SDK_ROOT) NBT_TOOLCHAIN=$(NBT_TOOLCHAIN) $(PYTHON) tools/make_notice.py

notice-check:
	NBT_SDK_DIR=$(NBT_SDK_ROOT) NBT_TOOLCHAIN=$(NBT_TOOLCHAIN) $(PYTHON) tools/make_notice.py --check

clean:
	rm -rf $(BUILD_DIR)

DEPS := $(shell find $(OBJ_DIR) -name '*.d' 2>/dev/null)
-include $(DEPS)

$(call nbt_stamp,$(call stamp,host),$(HOST_COMPILE),$(CXX))
$(call nbt_stamp,$(call stamp,asan),$(ASAN_COMPILE),$(CXX))
$(call nbt_stamp,$(call stamp,host-c),$(HOST_C_COMPILE),$(CC))
$(call nbt_stamp,$(call stamp,mod),$(MOD_COMPILE),,$(NBT_TOOLCHAIN)/VERSION)
$(call nbt_stamp,$(call stamp,mod-c),$(MOD_C_COMPILE),,$(NBT_TOOLCHAIN)/VERSION)
$(call nbt_stamp,$(call stamp,native),$(NATIVE_COMPILE),,$(NBT_TOOLCHAIN)/VERSION)
$(call nbt_stamp,$(call stamp,native-c),$(NATIVE_C_COMPILE),,$(NBT_TOOLCHAIN)/VERSION)
