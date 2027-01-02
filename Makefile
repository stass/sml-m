# SML/M top-level build: the entry point for every check.
#
# Each component adds its own check-<component> target and its
# suites to GATE below.
#
# Build output goes out of tree, to $(BUILD).  Override it per command,
# for example: make gate BUILD=/fast/disk/smlmicro-build

BUILD ?= $(abspath $(CURDIR)/../microml-build)
RUBY ?= ruby
# dune and the OCaml libraries come from the opam switch: run eval $(opam env)
# first, or pass DUNE='opam exec -- dune'.
DUNE ?= dune
CMAKE ?= cmake
CTEST ?= ctest
CBMC ?= cbmc
NODE ?= node

# Suites that make gate runs: every suite that exists so far.
GATE = check-comments check-ascii check-region-authority check-jlink-starts check-tried spec check-gen check-runner check-bench check-compiler check-runtime check-isa-search check-avoidable-work check-cbmc \
	check-end-to-end check-differential check-bench-programs check-smlnj check-smlnj-status \
	check-qemu check-rp2040 check-rp2350 check-nrf54l15 check-cortex-m4f check-alif-hp check-esp32s3 check-zephyr-esp32s3 check-riscv32 check-rp2350-riscv

# A gate host whose platform has no SML/NJ release at the minimum version sets
# SMLNJ_NOT_RUN to the reason on make's command line: check-smlnj then compares nothing and
# prints "check-smlnj: not run:" and the reason, and make gate's summary
# repeats it.  Unset, empty, blank or only in the environment, where a
# leftover value would go unnoticed, check-smlnj runs, and a missing or
# unqualified SML/NJ fails it.
SMLNJ_DECLARED := $(if $(filter command line,$(origin SMLNJ_NOT_RUN)),$(strip $(SMLNJ_NOT_RUN)))
export SMLNJ_NOT_RUN

# The runtime's host builds, one CMake build directory each.
RUNTIME_BUILDS = plain sanitize tsan
RUNTIME_FLAGS_plain = -DCMAKE_BUILD_TYPE=RelWithDebInfo
RUNTIME_FLAGS_sanitize = -DCMAKE_BUILD_TYPE=Debug -DSMLM_SANITIZE=ON
# The POSIX port's suite alone, under ThreadSanitizer.
RUNTIME_FLAGS_tsan = -DCMAKE_BUILD_TYPE=Debug -DSMLM_TSAN=ON
# The 32-bit host build: size_t, pointers and long as wide as
# on the 32-bit device, and floats computed with SSE2 under the x87 seeded
# faults (runtime/CMakeLists.txt).  On x86-64 Linux and FreeBSD, whose
# toolchains link -m32 programs; macOS runs no 32-bit program.
ifneq ($(filter x86_64 amd64,$(shell uname -m)),)
ifneq ($(shell uname -s),Darwin)
RUNTIME_BUILDS += host32
RUNTIME_FLAGS_host32 = -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_C_FLAGS=-m32
endif
endif

.DELETE_ON_ERROR:
# The cases of the Zephyr port's test firmware.
ZEPHYR_CASES = app fault stack loop_store data_run clock wake post tick float starts starts_once \
	$(ZEPHYR_SCRIPTS:%=script_%) seed_registers seed_helper \
	seed_unprotected_loop_store seed_unprotected_data_run \
	seed_thread seed_priority seed_idle seed_window seed_alarm seed_post \
	$(ZEPHYR_BLUETOOTH) $(ZEPHYR_DEVICES)
ZEPHYR_BLUETOOTH = advertises advertises_quiet_at_once advertises_closes_at_once
ZEPHYR_PINS = pins radio_pins pins_change_untold pins_reset_keeps pins_unrung
ZEPHYR_LIGHTS = lights radio_lights lights_exchanged lights_level_short lights_period_at_once
ZEPHYR_ANALOG = analog radio_analog seed_input
ZEPHYR_TEMPERATURE = temperature radio_temperature
ZEPHYR_DEVICES = $(ZEPHYR_LIGHTS) $(ZEPHYR_PINS) $(ZEPHYR_ANALOG) $(ZEPHYR_TEMPERATURE)
ZEPHYR_CASES += $(addprefix radio_,app fault clock wake post tick float \
	$(filter-out script_seed_changed,$(ZEPHYR_SCRIPTS:%=script_%)) \
	stop masked seed_lock seed_hold seed_settings)
ZEPHYR_SCRIPTS = $(basename $(notdir $(wildcard runtime/ports/scripted/schedules/*.sched))) seed_changed
empty =
space = $(empty) $(empty)
comma = ,

.PHONY: help check kinds-c spec spec-deep check-gen check-runner check-bench check-isa-search check-avoidable-work avoidable-work avoidable-work-tools check-bench-programs stage-smlmc gate soak board \
	check-compiler check-runtime $(RUNTIME_BUILDS:%=check-runtime-%) \
	check-end-to-end check-differential check-smlnj check-smlnj-status \
	check-cbmc check-qemu check-rp2 check-rp2040 build-rp2040 check-rp2350 build-rp2350 check-rp2350-riscv rp2350-riscv build-rp2350-riscv firmware archive archive-ocaml archive-begun check-archive linux-device-rule firmware-zephyr firmware-rp2350 firmware-rp2350-panel-test firmware-rp2350-riscv configure-nrf54l15 check-nrf54l15 configure-cortex-m4f check-cortex-m4f check-alif-hp \
	check-comments \
	check-ascii check-region-authority check-jlink-starts check-tried page-module page-compiler page-node page-parts page-notices web check-page-compiler board-entries check-pins check-web fetch fetch-web fetch-browsers fetch-archive fetch-zephyr fetch-banglejs2 fetch-esp32s3 zephyr-app zephyr-esp32s3 esp32s3 configure-esp32s3 check-esp32s3 check-zephyr-esp32s3 fetch-riscv32 riscv32 check-riscv32 runtime-sizes zephyr-nrf54l15 board-zephyr-nrf54l15 zephyr-qemu zephyr-dongle zephyr-banglejs2 zephyr-m4f-archives $(ZEPHYR_QEMU_CASES:%=zephyr-qemu-%) zephyr-nrf54l15-archives $(ZEPHYR_CASES:%=zephyr-nrf54l15-%) zephyr-nrf54l15-refused zephyr-nrf54l15-unnamed zephyr-nrf54l15-writers zephyr-nrf54l15-programs \
	board-nrf54l15 board-alif-hp board-rp2040 board-rp2040-load board-rp2040-rows cut-pico board-host-smlm \
	app-images image-tools runtime-profile alif-hp-programs measure-alif-hp \
	nrf54l15-programs measure-nrf54l15 rp2040-programs measure-rp2040

help:
	@echo 'make check C=<component>  unit tests of one component'
	@echo '                           (runtime: plain and sanitizer builds,'
	@echo '                           and a 32-bit one on x86-64 Linux and'
	@echo '                           FreeBSD),'
	@echo '                           spec/<name> for one specification,'
	@echo '                           tla/<filter> for matching models,'
	@echo '                           gen for the table generator,'
	@echo '                           bench for the benchmark harness readers,'
	@echo '                           isa-search for the pattern search,'
	@echo '                           avoidable-work for the trace of steps that'
	@echo '                           need not run,'
	@echo '                           bench-programs for the result of every'
	@echo '                           benchmark program,'
	@echo '                           end-to-end for smlmc build with smlm-verify,'
	@echo '                           differential for compiled programs against'
	@echo '                           the evaluator, DIFFERENTIAL_WORKERS='
	@echo '                           processes at a time, smlnj for the Basis against'
	@echo '                           SML/NJ, which needs sml in PATH or SML=,'
	@echo '                           cbmc for the bounded checks of the runtime,'
	@echo '                           which need cbmc in PATH or CBMC=,'
	@echo '                           qemu for the AN547 firmware under QEMU,'
	@echo '                           which needs ARM_TOOLCHAIN=, the root of'
	@echo '                           Arm Toolchain for Embedded,'
	@echo '                           rp2 for the two checks below, of the port'
	@echo '                           that serves both chips,'
	@echo '                           rp2040 for the runtime built for the'
	@echo '                           Cortex-M0+ and its link check, and the'
	@echo '                           stage 2, which need ARM_TOOLCHAIN= too'
	@echo '                           and pico-sdk from make fetch,'
	@echo '                           rp2350 for the same of the RP2350 on its'
	@echo '                           Arm cores (needs what check C=rp2040 does),'
	@echo '                           rp2350-riscv for the same on its RISC-V'
	@echo '                           cores (needs what C=riscv32 does too),'
	@echo '                           cortex-m4f for the runtime built for a'
	@echo '                           Cortex-M4 with its FPU, as the nRF52840'
	@echo '                           has (needs what check C=qemu does);'
	@echo '                           esp32s3 for the runtime built for the'
	@echo '                           ESP32-S3 and its link check (needs what'
	@echo '                           make fetch-esp32s3 fetches);'
	@echo '                           riscv32 for the runtime built for a'
	@echo '                           RISC-V core and its tests under QEMU'
	@echo '                           (needs what make fetch-riscv32 fetches);'
	@echo '                           nrf54l15 for the runtime built for the'
	@echo '                           Cortex-M33 and its link check, and the'
	@echo '                           port firmware built and link-checked,'
	@echo '                           which need ARM_TOOLCHAIN= too and nrfx'
	@echo '                           and CMSIS-Core from make fetch,'
	@echo '                           alif-hp for the runtime built for the'
	@echo '                           Cortex-M55-HP of the Alif DevKit and its'
	@echo '                           link check, the park image and the'
	@echo '                           skeleton firmware built, and the build'
	@echo '                           checks with their seeds, which need'
	@echo '                           ARM_TOOLCHAIN= too and CMSIS-Core from'
	@echo '                           make fetch)'
	@echo 'make firmware              the files to drag onto a KB2040, a Raspberry'
	@echo '                           Pi Pico or Pico W and a Feather RP2040 DVI,'
	@echo '                           in $$(BUILD)/firmware'
	@echo '                           (needs what check C=rp2040 does, and'
	@echo '                           picotool: PICOTOOL= names it)'
	@echo 'make archive               what a person downloads, for this Mac:'
	@echo '                           $$(BUILD)/archive/smlmicro-COMMIT-....tar.gz'
	@echo '                           (needs what make firmware does, and what'
	@echo '                           make fetch-zephyr, fetch-esp32s3,'
	@echo '                           fetch-riscv32 and fetch-archive fetch, and make'
	@echo '                           archive-ocaml once: an OCaml from its'
	@echo '                           source for the oldest macOS, with opam)'
	@echo 'make check-archive         that archive unpacked and used with an'
	@echo '                           empty environment'
	@echo 'make linux-device-rule     what lets a person at a Linux computer use'
	@echo '                           the boards, a file for its udev'
	@echo 'make firmware-zephyr       the files that install the firmware on a'
	@echo '                           micro:bit V2, an nRF52840 Dongle and an'
	@echo '                           nRF54L15-PDK, in $$(BUILD)/firmware-zephyr'
	@echo '                           (needs what make fetch-zephyr fetches)'
	@echo 'make firmware-rp2350       the same for a Raspberry Pi Pico 2 and'
	@echo '                           an Interstate 75 W, in'
	@echo '                           $$(BUILD)/firmware-rp2350;'
	@echo '                           firmware-rp2350-panel-test: a test build'
	@echo '                           that lights the Interstate'"'"'s panel'
	@echo 'make fetch                 download the pinned external inputs and'
	@echo '                           check their hashes (the one step that'
	@echo '                           uses the network)'
	@echo 'make web                   the page, with a board that runs a program in'
	@echo '                           it, as a directory of static files in'
	@echo '                           $$(BUILD)/page-site (needs what check-web does)'
	@echo 'make check-web             the page and its code, and'
	@echo '                           the board that a page draws and the compiler,'
	@echo '                           as WebAssembly modules, against their native'
	@echo '                           builds (needs wasm-ld, node, wasm_of_ocaml,'
	@echo '                           Binaryen and what make fetch-web fetches; not'
	@echo '                           in make gate), and the page in browser engines'
	@echo '                           (make fetch-browsers; one that is not here is'
	@echo '                           said to be not run)'
	@echo 'make spec                  every specification and model'
	@echo 'make spec-deep             the extended explorations'
	@echo 'make gate                  every suite, once before each commit'
	@echo '                           (SMLNJ_NOT_RUN= the reason, on a host'
	@echo '                           with no SML/NJ at the floor: smlnj is'
	@echo '                           reported not run)'
	@echo 'make soak                  long random and fuzz runs (CC= a clang'
	@echo '                           with libFuzzer; SOAK_TIME= seconds,'
	@echo '                           SOAK_SEEDS= count, SOAK_SEED= seed)'
	@echo 'make fetch-zephyr          download the pinned inputs of the Zephyr'
	@echo '                           builds (about 2 GB unpacked), which nothing else needs'
	@echo 'make fetch-banglejs2       download the published key and the package of the'
	@echo '                           Bangle.js 2'"'"'s maker (60 MB, 1 MB kept), which only'
	@echo '                           make zephyr-banglejs2-packages needs'
	@echo 'make fetch-esp32s3         download the pinned inputs of the ESP32-S3'"'"'s'
	@echo '                           builds (about 4 GB unpacked), and of its file'
	@echo '                           in make archive'
	@echo 'make fetch-riscv32         download LLVM'"'"'s source, for the helper routines'
	@echo '                           of the RISC-V build (180 MB, 2 MB unpacked)'
	@echo 'make zephyr-esp32s3        build Zephyr'"'"'s greeting and the Zephyr'
	@echo '                           port'"'"'s cases for the ESP32-S3 from them and'
	@echo '                           run them in the emulator'
	@echo 'make runtime-sizes         the runtime'"'"'s bytes by core and strategy, of'
	@echo '                           the device builds that this BUILD holds'
	@echo 'make zephyr-app            build one Zephyr application from them'
	@echo '                           (ZEPHYR_APP=, ZEPHYR_BOARD=)'
	@echo 'make zephyr-nrf54l15       the Zephyr port'"'"'s test firmware for the'
	@echo '                           nRF54L15 (ARM_TOOLCHAIN= too)'
	@echo 'make zephyr-qemu           its cases on a Cortex-M4 under QEMU'
	@echo 'make zephyr-nrf54l15-ready the ready-made firmware of the nRF54L15-PDK,'
	@echo '                           a .hex (ARM_TOOLCHAIN= too)'
	@echo 'make zephyr-dongle         the nRF52840 Dongle'"'"'s firmware, a .hex'
	@echo '                           for each program, to load over its USB'
	@echo 'make zephyr-microbit       the micro:bit V2'"'"'s firmware, a .hex'
	@echo 'make zephyr-serial-lines   the test of the serial line of both boards,'
	@echo '                           a .hex each that needs no runner'
	@echo 'make zephyr-microbit_sensor_bus  the test of a read of its sensors stopped midway'
	@echo 'make zephyr-spi-boards     the test of the SPI bus of each board with a Nordic chip'
	@echo 'make zephyr-banglejs2      the Bangle.js 2'"'"'s firmwares, checked and not packed'
	@echo 'make board-zephyr-nrf54l15 its cases on the board (NRF54L15_CONFIG=)'
	@echo 'make board-nrf54l15-ready  the cases of its ready-made firmware there'
	@echo 'make board                 the board cases on the boards configured'
	@echo '                           (NRF54L15_CONFIG=, ALIF_HP_CONFIG=,'
	@echo '                           RP2040_CONFIG= their files; ARM_TOOLCHAIN= as check-nrf54l15)'
	@echo 'make cut-pico              cut a Pico'"'"'s power within writes and erases of its'
	@echo '                           flash, CUTS times, by a Pico 2 wired to it'
	@echo '                           (runtime/ports/rp2/cut/README.md, RP2040_CONFIG='
	@echo '                           CUTTER_CONFIG=)'
	@echo 'make board-rp2040-load     the slowest load of a full slot on a board'
	@echo '                           (RP2040_BOARD=kb2040 or pico, RP2040_CONFIG=)'
	@echo 'make board-rp2040-rows     the range for rows, through the loader of an'
	@echo '                           RP2040 (RP2040_CONFIG=)'
	@echo 'Build output: $(BUILD) (set BUILD= to move it)'

check:
	@test -n '$(C)' || { echo 'make check: name a component with C=' >&2; exit 2; }
	@$(MAKE) --no-print-directory 'check-$(C)'

# Specifications and models.  Each specification is spec/<name>/ with its
# test file test_<name>.rb; the TLA+ runner checks every model in spec/tla/.
SPECS = $(patsubst spec/%/,%,$(sort $(dir $(wildcard spec/*/test_*.rb))))

spec: $(addprefix check-spec/,$(SPECS)) check-tla
	tools/track

# The opt-in cases that are too slow for every change.  Milestone evidence,
# so every model is checked by this run, none carried over from the cache.
spec-deep:
	SPEC_DEEP=1 TLA_NO_CACHE=1 $(MAKE) --no-print-directory spec

check-spec/%:
	$(RUBY) -I tools/strata/lib spec/$*/test_$*.rb

# The scheduler model's exported traces are build outputs, for the engine's
# tests (spec/tla/README.md, "Exported traces").
TLA_TRACES = $(BUILD)/tla-traces
# Its cache of met expectations is a build output too, exported so that the
# runtime builds' trace export (runtime/test/CMakeLists.txt) reads the same
# one: a trace row checked once is not checked again by every build.
export TLA_CACHE_DIR ?= $(abspath $(BUILD))/tla-cache

check-tla:
	TLA_TRACE_DIR='$(TLA_TRACES)' TLA_LOG_DIR='$(BUILD)/tla-logs' \
	    RUBY='$(RUBY)' spec/tla/run.sh

check-tla/%:
	TLA_TRACE_DIR='$(TLA_TRACES)' TLA_LOG_DIR='$(BUILD)/tla-logs' \
	    RUBY='$(RUBY)' spec/tla/run.sh '$*'

# The table generator, tools/gen/gen.rb.  Each build runs it into its own
# build tree (runtime/CMakeLists.txt, compiler/lib/tables/dune); its tests
# compile and run what it renders.  And the generator of the fonts
# (compiler/lib/libraries/dune): the font files that it refuses.
check-gen:
	mkdir -p '$(BUILD)/tmp'
	TMPDIR='$(BUILD)/tmp' $(RUBY) -I tools/strata/lib tools/gen/test_gen.rb
	TMPDIR='$(BUILD)/tmp' $(RUBY) tools/gen/test_fonts.rb

# The board runners' host side: the run reader and writers
# (tools/board/run_format.rb, from spec/run), their funnel for target output,
# each runner's cases with its debugger and the board stood in for, the
# replay of each reader's fuzz findings, and the board suite's own checks; and what
# of the stack bound no firmware shows.
check-runner:
	$(RUBY) tools/board/test_run_format.rb
	$(RUBY) tools/board/test_program_text.rb
	$(RUBY) tools/zephyr/test_build.rb
	$(RUBY) tools/zephyr/test_hex_range.rb
	$(RUBY) tools/zephyr/test_empty_slot.rb
	$(RUBY) tools/size/test_archives.rb
	$(RUBY) tools/archive/test_archive.rb
	$(RUBY) tools/board/test_firmware_hex.rb
	$(RUBY) runtime/ports/arm-m/test_stack_bound.rb
	$(RUBY) runtime/ports/readymade/test_memory_figures.rb
	$(RUBY) runtime/ports/rp2/test_driver_code.rb
	$(RUBY) tools/board/test_measurements.rb
	$(RUBY) tools/board/test_program_figures.rb
	$(RUBY) tools/board/test_programs.rb
	$(RUBY) tools/board/test_serial_console.rb
	$(RUBY) tools/board/test_banglejs2_rehearsal.rb
	$(RUBY) runtime/ports/zephyr/test_banglejs2_code.rb
	$(RUBY) runtime/ports/zephyr/test_esp32s3_code.rb
	$(RUBY) runtime/ports/zephyr/test_banglejs2_package.rb
	$(RUBY) tools/board/test_nrf54l15.rb
	$(RUBY) tools/board/test_nrf54l15_suite.rb
	$(RUBY) tools/board/test_zephyr_esp32s3_suite.rb
	$(RUBY) tools/board/test_nrf54l15_ready_suite.rb
	$(RUBY) tools/board/test_rp2040.rb
	$(RUBY) tools/board/test_rp2040_suite.rb
	$(RUBY) tools/board/test_rp2040_ready_suite.rb
	$(RUBY) tools/board/test_rp2040_load_suite.rb
	$(RUBY) tools/board/test_cut_power.rb
	$(RUBY) tools/board/test_firmware_file.rb
	$(RUBY) tools/board/test_firmware_flash.rb
	$(RUBY) tools/board/test_rp2350_rom_search.rb
	$(RUBY) tools/board/test_rp2350_installation.rb
	$(RUBY) tools/board/test_rp2350_suite.rb
	$(RUBY) tools/board/test_alif_hp.rb
	$(RUBY) tools/board/test_alif_hp_setup_check.rb
	$(RUBY) tools/board/test_alif_hp_suite.rb

# The host benchmark harness (bench/run.rb): its readers of counter-tool
# and benchmark output.
check-bench:
	$(RUBY) bench/test_run.rb

# The search for instruction patterns (tools/isa-search): its tests, one of
# them over what the bench counter lists of a program whose starts are known.
check-isa-search: kinds-c
	$(CMAKE) -S runtime -B '$(BUILD)/runtime/plain' -G Ninja \
	    -DSMLM_HOST_TESTS=ON '-DSMLM_RUBY:STRING=$(RUBY)' '-DSMLM_KINDS=$(KINDS_C)' $(RUNTIME_FLAGS_plain)
	$(CMAKE) --build '$(BUILD)/runtime/plain' \
	    --target bench_counter bench_counter_seed_operand \
	    bench_runner_images
	RUNTIME_TESTS='$(abspath $(BUILD))/runtime/plain/test' $(RUBY) tools/isa-search/test_isa_search.rb

# What tools/avoidable-work runs: the build of a program with the place of each
# instruction, and the bench tracer.
avoidable-work-tools: kinds-c
	mkdir -p '$(abspath $(BUILD))'
	RUBY='$(RUBY)' $(DUNE) build --root . \
	  --build-dir '$(abspath $(BUILD))/compiler' \
	  compiler/test/avoidable_work/traced_build.exe
	$(CMAKE) -S runtime -B '$(BUILD)/runtime/plain' -G Ninja \
	    -DSMLM_HOST_TESTS=ON '-DSMLM_RUBY:STRING=$(RUBY)' '-DSMLM_KINDS=$(KINDS_C)' $(RUNTIME_FLAGS_plain)
	$(CMAKE) --build '$(BUILD)/runtime/plain' --target bench_tracer

# The report itself, written to OUT; BEFORE names the directory of an earlier
# one to compare it with.
avoidable-work: avoidable-work-tools
	$(RUBY) tools/avoidable-work/avoidable_work.rb '$(BUILD)' \
	    '$(or $(OUT),$(error name the directory of the report: OUT=DIR))' \
	    $(if $(BEFORE),--before '$(BEFORE)')

# The tests of the tracer and the report: small programs whose steps in each
# class are counted by hand, and one with a pass of the compiler off.
check-avoidable-work: avoidable-work-tools
	$(CMAKE) --build '$(BUILD)/runtime/plain' --target bench_tracer_tests
	BUILD='$(abspath $(BUILD))' $(RUBY) tools/avoidable-work/test_avoidable_work.rb

# The result of every benchmark program, both groups, at its smallest count:
# the evaluator's, the compiled image's and the C version's (bench/check.rb).
# It reports no time.
check-bench-programs: stage-smlmc
	RUBY='$(RUBY)' $(DUNE) build --root . \
	  --build-dir '$(abspath $(BUILD))/compiler' compiler/test/evaluate.exe
	$(CMAKE) --build '$(BUILD)/runtime/plain' --target bench_runner_goto
	$(RUBY) bench/check.rb '$(abspath $(BUILD))' '$(CC)'

# Comments cite no design document, plan item or docs/ path: the check's
# own seeded-fault test, then the check over the tree.
check-comments:
	$(RUBY) tools/check/test_comment_references.rb
	$(RUBY) tools/check/comment_references.rb .

# Sources we wrote hold no byte above 0x7f: the check's own seeded-fault
# test, then the check over the tree.
check-ascii:
	$(RUBY) tools/check/test_ascii_sources.rb
	$(RUBY) tools/check/ascii_sources.rb .

# SEGGER's J-Link software, which can reset a board by itself, is started
# at one place: the check's own seeded-fault test, then the check over the
# tree.
check-jlink-starts:
	$(RUBY) tools/check/test_jlink_starts.rb
	$(RUBY) tools/check/jlink_starts.rb .

# What the pages say was tried on a real board is what one list says, docs/tried.md, which
# has an entry for every example and library: the check's own seeded faults, then the check
# over the tree.  RECORDS is the repository of the records that the list names, beside the
# main checkout: each is looked up there, and where a machine has none, make gate's summary
# says so.
RECORDS ?= $(dir $(shell git rev-parse --path-format=absolute --git-common-dir))../microml-records
check-tried:
	$(RUBY) tools/check/test_tried.rb
	$(RUBY) tools/check/tried.rb . '$(RECORDS)'
	mkdir -p '$(BUILD)/not_run'
	test -d '$(RECORDS)' && : > '$(call suite_not_run,$@)' || \
	    echo 'the look at the records, which are not at $(RECORDS)' > '$(call suite_not_run,$@)'

# Only the driver makes the program's supply of names, whose authority makes
# every region operand, and only the copy of a region block makes a region
# without it: the check's own seeded-fault test, then the check over the tree.
check-region-authority:
	$(RUBY) tools/check/test_region_authority.rb
	$(RUBY) tools/check/region_authority.rb .

# The compiler (compiler/, in the dune project at the repository root, which
# also reads spec/ and tools/ to generate its tables): builds everything and
# runs its tests, with the build under $(BUILD)/compiler.
check-compiler:
	mkdir -p '$(abspath $(BUILD))'
	RUBY='$(RUBY)' $(DUNE) build --root . \
	  --build-dir '$(abspath $(BUILD))/compiler' @default @runtest

# The C of the kinds of device, which smlmc kinds writes and every build of the
# runtime with a board's table compiles.  A file that did not change keeps its
# time, so nothing is compiled again for it.
KINDS_C = $(abspath $(BUILD))/kinds-c

kinds-c:
	mkdir -p '$(KINDS_C)' '$(KINDS_C).new'
	RUBY='$(RUBY)' $(DUNE) build --root . \
	  --build-dir '$(abspath $(BUILD))/compiler' compiler/bin/smlmc.exe
	'$(abspath $(BUILD))/compiler/default/compiler/bin/smlmc.exe' kinds \
	    '$(KINDS_C).new'
	$(CMAKE) -E copy_if_different '$(KINDS_C).new/smlm_kinds.c' \
	    '$(KINDS_C).new/smlm_kinds.h' '$(KINDS_C).new/'smlm_kind_*.h \
	    '$(KINDS_C).new/smlm_kinds_fake.c' '$(KINDS_C).new/smlm_kinds_fake.h' \
	    '$(KINDS_C)'

# smlmc, smlm and the plain build's smlm-verify staged side by side in
# $(BUILD)/bin, as a release lays them out: smlmc build looks for the verifier
# there, and smlm run for smlmc.
stage-smlmc: kinds-c
	mkdir -p '$(abspath $(BUILD))/bin'
	RUBY='$(RUBY)' $(DUNE) build --root . \
	  --build-dir '$(abspath $(BUILD))/compiler' compiler/bin/smlmc.exe
	$(CMAKE) -S runtime -B '$(BUILD)/runtime/plain' -G Ninja \
	    -DSMLM_HOST_TESTS=ON '-DSMLM_RUBY:STRING=$(RUBY)' '-DSMLM_KINDS=$(KINDS_C)' $(RUNTIME_FLAGS_plain)
	$(CMAKE) --build '$(BUILD)/runtime/plain' --target smlm-verify smlm
	cp -f '$(abspath $(BUILD))/compiler/default/compiler/bin/smlmc.exe' \
	    '$(abspath $(BUILD))/bin/smlmc'
	cp -f '$(BUILD)/runtime/plain/smlm-verify' '$(abspath $(BUILD))/bin/smlm-verify'
	cp -f '$(BUILD)/runtime/plain/smlm' '$(abspath $(BUILD))/bin/smlm'
	test ! -x '$(BUILD)/runtime/plain/smlm-bluetooth' || \
	    cp -f '$(BUILD)/runtime/plain/smlm-bluetooth' '$(abspath $(BUILD))/bin/smlm-bluetooth'

# The compiler and the runtime together, staged: each program of
# compiler/test/end_to_end/ built twice to the same bytes, which smlm-verify
# admits, and refuses once root_map_fault.exe has swapped two entries of its
# root-map table; then the image of each program of
# compiler/test/layout_facts/ with its shape section, which smlm-verify
# admits, and with a fault seeded in it, which it refuses
# (compiler/test/layout_facts/admitted.rb).
# Then the C that smlmc kinds writes, compiled and linked with the runtime
# (compiler/test/end_to_end/kinds.rb).
# Then the programs of compiler/test/end_to_end/apps.rb, built with their
# manifests and run through smlm_load, compared with the private runner.
# Then smlm run on projects, and smlm new, whose program is built and run.
# Then the guide for newcomers, followed from its first page to its last, on a computer
# whose one board is played (compiler/test/end_to_end/guide.rb).
# Then the page about smlm, all of whose commands are typed, with and without that board
# (compiler/test/end_to_end/smlm_page.rb).
# Then the pages of the language reference: that they name every function there is
# (compiler/test/end_to_end/named.rb), each program they print, and each row of
# their tables (compiler/test/end_to_end/reference.rb).
# Then the pages that teach the language to a programmer: what each program and each change
# of it says, and what the compiler does (compiler/test/end_to_end/chapters.rb).
# Then the Bluetooth programs of examples/, its games and the programs that
# docs/language/games.md prints, built and run on a desk
# (compiler/test/end_to_end/desk.rb), the games held to one list and to their pictures
# (compiler/test/end_to_end/games.rb), each program that the pages about parts print
# (compiler/test/end_to_end/parts.rb), what the pages offer to each board, and programs with
# a radio, over that board's table (compiler/test/end_to_end/board_pages.rb), and the programs of the libraries that set
# outputs or read a part (compiler/test/end_to_end/libraries.rb).
# Then every cell of the fonts against its file, and the images of programs that
# use one (compiler/test/end_to_end/fonts.rb).
BOARD_PROGRAMS = compiler/test/end_to_end/board_programs
BOARD_RADIO_PROGRAMS = $(patsubst %,$(BOARD_PROGRAMS)/%.toml,count voice_sends voice_counts asks_the_parrot)
# The boards with a radio, each with the seeded fault of its table.
BOARD_TAKES_RADIO = $(foreach board,microbit nrf52840dongle nrf54l15,board_takes_$(board) \
    board_takes_$(board)_seed_messages_in_radio)
check-end-to-end: stage-smlmc
	RUBY='$(RUBY)' $(DUNE) build --root . \
	  --build-dir '$(abspath $(BUILD))/compiler' \
	  compiler/test/end_to_end/root_map_fault.exe \
	  compiler/test/kind_samples.exe compiler/test/structure_names.exe \
	  compiler/test/layout_facts/shape_image.exe
	$(CMAKE) --build '$(BUILD)/runtime/plain' --target \
	    smlmicro smlm smlm-inspect smlm_no_boards engine_runner engine_runner_collects \
	    smlm_on_a_desk app_runner_switch app_runner_counts app_runners_of_waves bench_runner_switch \
	    board_takes_pico board_takes_pico2 board_takes_tdeck $(BOARD_TAKES_RADIO) $(PAGE_RUNNERS)
	mkdir -p '$(BUILD)/bin-no-boards'
	cp -f '$(BUILD)/bin/smlmc' '$(BUILD)/bin/smlm-verify' \
	    '$(BUILD)/bin-no-boards'
	cp -f '$(BUILD)/runtime/plain/smlm_no_boards' \
	    '$(BUILD)/bin-no-boards/smlm'
	$(RUBY) compiler/test/end_to_end/run.rb '$(abspath $(BUILD))/bin/smlmc' \
	    '$(abspath $(BUILD))/bin/smlm-verify' \
	    '$(abspath $(BUILD))/compiler/default/compiler/test/end_to_end/root_map_fault.exe' \
	    compiler/test/end_to_end '$(abspath $(BUILD))/end-to-end'
	$(RUBY) compiler/test/end_to_end/board_run.rb '$(abspath $(BUILD))/bin-no-boards' \
	    '$(abspath $(BUILD))/board-run'
	$(RUBY) compiler/test/end_to_end/fault_lines.rb '$(abspath $(BUILD))/bin' \
	    '$(abspath $(BUILD))/fault-lines'
	$(RUBY) compiler/test/end_to_end/ends.rb '$(abspath $(BUILD))/bin' \
	    '$(abspath $(BUILD))/ends'
	$(RUBY) compiler/test/end_to_end/new_project.rb '$(abspath $(BUILD))/bin-no-boards' \
	    '$(abspath $(BUILD))/runtime/plain/test/app_runner_switch' \
	    '$(abspath $(BUILD))/new-project'
	$(RUBY) compiler/test/end_to_end/guide.rb '$(abspath $(BUILD))/bin' \
	    '$(abspath $(BUILD))/runtime/plain/smlm_on_a_desk' \
	    '$(abspath $(BUILD))/runtime/plain/test/app_runner_switch' docs/guide \
	    '$(abspath $(BUILD))/guide'
	$(RUBY) compiler/test/end_to_end/smlm_page.rb '$(abspath $(BUILD))/bin-no-boards' \
	    '$(abspath $(BUILD))/runtime/plain/smlm_on_a_desk' docs/smlm.md \
	    runtime/ports/scripted/schedules '$(abspath $(BUILD))/runtime/plain/gen/c/smlm_slot.h' \
	    '$(abspath $(BUILD))/smlm-page'
	$(RUBY) compiler/test/end_to_end/named.rb \
	    '$(abspath $(BUILD))/compiler/default/compiler/test/structure_names.exe' docs/language
	$(RUBY) compiler/test/end_to_end/reference.rb '$(abspath $(BUILD))/bin' \
	    '$(abspath $(BUILD))/runtime/plain/test/app_runner_switch' docs/language \
	    '$(abspath $(BUILD))/reference'
	$(RUBY) compiler/test/end_to_end/chapters.rb '$(abspath $(BUILD))/bin' \
	    '$(abspath $(BUILD))/runtime/plain/test/app_runner_switch' docs/language \
	    '$(abspath $(BUILD))/chapters'
	$(RUBY) compiler/test/layout_facts/admitted.rb \
	    '$(abspath $(BUILD))/compiler/default/compiler/test/layout_facts/shape_image.exe' \
	    '$(abspath $(BUILD))/bin/smlm-verify' compiler/test/layout_facts \
	    '$(abspath $(BUILD))/shape-images'
	$(RUBY) compiler/test/end_to_end/kinds.rb '$(abspath $(BUILD))/bin/smlmc' \
	    '$(BUILD)/runtime/plain' \
	    '$(abspath $(BUILD))/compiler/default/compiler/test/kind_samples.exe' \
	    '$(abspath $(BUILD))/kinds' 40 1
	$(RUBY) compiler/test/end_to_end/apps.rb '$(abspath $(BUILD))/bin/smlmc' \
	    '$(BUILD)/runtime/plain' bench '$(abspath $(BUILD))/apps'
	$(RUBY) compiler/test/end_to_end/desk.rb '$(abspath $(BUILD))/bin/smlmc' \
	    '$(BUILD)/runtime/plain/test/app_runner_switch' examples \
	    docs/design/31-bluetooth.md '$(abspath $(BUILD))/desk'
	$(RUBY) compiler/test/end_to_end/games.rb examples docs/design/50-first-games.md \
	    docs/language/games.md '$(abspath $(BUILD))/games'
	$(RUBY) compiler/test/end_to_end/parts.rb '$(abspath $(BUILD))/bin/smlmc' \
	    '$(BUILD)/runtime/plain/test/app_runner_switch' docs/language examples \
	    '$(abspath $(BUILD))/parts'
	$(RUBY) compiler/test/end_to_end/board_pages.rb '$(abspath $(BUILD))/bin/smlmc' \
	    '$(BUILD)/runtime/plain/test/board_takes_pico' examples '$(abspath $(BUILD))/pico-pages' \
	    docs/pico.md
	$(RUBY) compiler/test/end_to_end/board_pages.rb '$(abspath $(BUILD))/bin/smlmc' \
	    '$(BUILD)/runtime/plain/test/board_takes_pico2' examples '$(abspath $(BUILD))/pico2-pages' \
	    docs/pico2.md docs/language/every-device.md docs/language/temperature.md
	$(RUBY) compiler/test/end_to_end/board_pages.rb '$(abspath $(BUILD))/bin/smlmc' \
	    '$(BUILD)/runtime/plain/test/board_takes_microbit' examples '$(abspath $(BUILD))/microbit-pages' \
	    docs/microbit.md docs/language/recording.md docs/language/microphone.md \
	    docs/language/voice.md docs/language/compass.md docs/language/touch.md \
	    docs/language/light-level.md \
	    $(BOARD_RADIO_PROGRAMS) $(BOARD_PROGRAMS)/touches.toml \
	    $(foreach program,battery beacon clap clock hearts lcd needle night_light roll say_again thermometer touch voice_messages weather,examples/$(program)/$(program).toml)
	$(RUBY) compiler/test/end_to_end/board_pages.rb '$(abspath $(BUILD))/bin/smlmc' \
	    '$(BUILD)/runtime/plain/test/board_takes_nrf52840dongle' examples '$(abspath $(BUILD))/dongle-pages' \
	    docs/dongle.md $(BOARD_RADIO_PROGRAMS) $(BOARD_PROGRAMS)/radio_lamp.toml $(BOARD_PROGRAMS)/parrot.toml
	$(RUBY) compiler/test/end_to_end/board_pages.rb '$(abspath $(BUILD))/bin/smlmc' \
	    '$(BUILD)/runtime/plain/test/board_takes_nrf54l15' examples '$(abspath $(BUILD))/nrf54l15-pages' \
	    docs/nrf54l15.md $(BOARD_RADIO_PROGRAMS)
	$(RUBY) compiler/test/end_to_end/board_pages.rb '$(abspath $(BUILD))/bin/smlmc' \
	    '$(BUILD)/runtime/plain/test/board_takes_tdeck' examples '$(abspath $(BUILD))/tdeck-pages' \
	    docs/t-deck.md $(BOARD_RADIO_PROGRAMS) \
	    examples/voice_messages_tdeck/voice_messages_tdeck.toml
	$(RUBY) compiler/test/end_to_end/libraries.rb '$(abspath $(BUILD))/bin/smlmc' \
	    '$(BUILD)/runtime/plain/test' libraries examples runtime/test/device_apps \
	    '$(abspath $(BUILD))/libraries'
	$(RUBY) compiler/test/end_to_end/fonts.rb '$(abspath $(BUILD))/bin/smlmc' \
	    '$(BUILD)/runtime/plain/test/app_runner_switch' libraries/spleen compiler/test/end_to_end/fonts \
	    '$(abspath $(BUILD))/fonts'
	$(RUBY) runtime/ports/page/check_page.rb '$(abspath $(BUILD))/bin/smlmc' \
	    '$(BUILD)/runtime/plain' '$(abspath $(BUILD))/page'

# The compiler that a page runs: smlmc's own, as a WebAssembly module.  It needs
# js_of_ocaml and wasm_of_ocaml in the opam switch and Binaryen in PATH.  A
# number too wide for an int of the module fails the build, as an error of the tool.
WASM_OF_OCAML ?= wasm_of_ocaml
PAGE_COMPILER = $(abspath $(BUILD))/page-compiler
PAGE_COMPILE = $(WASM_OF_OCAML) compile --Werror --effects=disabled --opt=2
PAGE_BYTECODE = $(PAGE_COMPILER)/dune/default/compiler/page

page-compiler:
	mkdir -p '$(PAGE_COMPILER)'
	RUBY='$(RUBY)' $(DUNE) build --root . --profile page \
	  --build-dir '$(PAGE_COMPILER)/dune' ./compiler/page/page_compiler.bc \
	  ./compiler/page/checked_int_in_page.bc
	$(PAGE_COMPILE) -o '$(PAGE_COMPILER)/page_compiler.js' '$(PAGE_BYTECODE)/page_compiler.bc'

# The checks of the page run its modules under Node, and say first where it is missing.
page-node:
	@command -v '$(NODE)' > /dev/null || { echo "the checks of the page: Node runs the modules, and $(NODE) is not here: install it, or name it by NODE=" >&2; exit 2; }
	@'$(NODE)' -e 'process.exit(process.features.typescript ? 0 : 1)' || { echo "the checks of the page: $(NODE) reads no TypeScript, as Node does from 22.18 on" >&2; exit 2; }

# The compiler's integers in the module, then the module against smlmc on every
# program of the tree and on random ones, under NODE.
check-page-compiler: page-node stage-smlmc page-compiler
	$(PAGE_COMPILE) -o '$(PAGE_COMPILER)/checked_int.js' '$(PAGE_BYTECODE)/checked_int_in_page.bc'
	'$(NODE)' '$(PAGE_COMPILER)/checked_int.js'
	RUBY='$(RUBY)' $(DUNE) build --root . \
	  --build-dir '$(abspath $(BUILD))/compiler' compiler/test/generated_programs.exe
	NODE='$(NODE)' $(RUBY) tools/check/page_compiler.rb \
	    '$(PAGE_COMPILER)/page_compiler.js' '$(abspath $(BUILD))/bin/smlmc' \
	    '$(abspath $(BUILD))/compiler/default/compiler/test/generated_programs.exe' \
	    '$(PAGE_COMPILER)/compared'

# The differential test: the generator's programs on the
# evaluator and, compiled, on the differential test runner of the plain
# runtime build (runtime/test/differential_runner.c), which is run where
# the build leaves it and never staged in $(BUILD)/bin; the results
# compared (compiler/test/differential.ml).  The float vectors of spec/isa
# run there as programs too, and on a runner whose float
# steps keep a NaN's pattern, which they must catch; forged views run on a
# runner whose window load tests only where a window starts, which they
# must catch too.  Then the apps of several processes that send each other
# messages (compiler/test/app_differential.ml), compared under the schedule
# that the app runners (runtime/test/app_runner.c) took; the programs of
# docs/language/waiting.md are among them, and those of the walkthrough that start
# processes and come to rest, and the examples that ask a converter (examples/dial),
# a sensor of distance (examples/sonar) and one of the air (examples/climate), and that
# write on a screen (examples/screen).
# The comparison runs in jobs, one worker process each, as many at a time as
# DIFFERENTIAL_WORKERS says: unset, a quarter of the host's cores and at most
# eight, since a gate runs other checks beside it.
check-differential: kinds-c
	mkdir -p '$(abspath $(BUILD))/differential'
	RUBY='$(RUBY)' $(DUNE) build --root . \
	  --build-dir '$(abspath $(BUILD))/compiler' compiler/test/differential.exe \
	  compiler/test/app_differential.exe compiler/test/bit_vectors.txt
	$(CMAKE) -S runtime -B '$(BUILD)/runtime/plain' -G Ninja \
	    -DSMLM_HOST_TESTS=ON '-DSMLM_RUBY:STRING=$(RUBY)' '-DSMLM_KINDS=$(KINDS_C)' $(RUNTIME_FLAGS_plain)
	$(CMAKE) --build '$(BUILD)/runtime/plain' \
	    --target differential_runner differential_runner_seeded \
	    differential_runner_seeded_nan differential_runner_seeded_start_only \
	    app_runners
	'$(abspath $(BUILD))/compiler/default/compiler/test/app_differential.exe' \
	    '$(abspath $(BUILD))/runtime/plain/test' runtime/test/apps runtime/test/device_apps \
	    docs/language/waiting.md docs/design/19-walkthrough.md \
	    '$(abspath $(BUILD))/differential' examples/dial examples/sonar examples/climate \
	    examples/screen docs/design/42-store.md compiler/test/kept_values
	'$(abspath $(BUILD))/compiler/default/compiler/test/differential.exe' \
	    $(if $(DIFFERENTIAL_WORKERS),--workers '$(DIFFERENTIAL_WORKERS)') \
	    '$(abspath $(BUILD))/runtime/plain/test/differential_runner' \
	    '$(abspath $(BUILD))/runtime/plain/test/differential_runner_seeded' \
	    '$(abspath $(BUILD))/runtime/plain/test/differential_runner_seeded_nan' \
	    '$(abspath $(BUILD))/runtime/plain/test/differential_runner_seeded_start_only' \
	    spec/isa/float_vectors.txt compiler/test/float_reference/math.txt \
	    compiler/test/float_reference/shortest.txt \
	    '$(abspath $(BUILD))/compiler/default/compiler/test/bit_vectors.txt' \
	    spec/bytes/telemetry.txt '$(abspath $(BUILD))/differential'

# The Basis against SML/NJ's, level 1: every
# paired binding on generated inputs, and the seeded faults
# (compiler/test/smlnj_level1.ml).  SML/NJ is sml in PATH or $(SML); a
# missing SML/NJ fails the target, never passes it, unless SMLNJ_NOT_RUN
# declares the host has none.  The executable runs outside dune, so a
# result dune memoized never stands for a run.
check-smlnj:
ifneq ($(SMLNJ_DECLARED),)
	@printf 'check-smlnj: not run: %s\n' "$$SMLNJ_NOT_RUN"
else
	mkdir -p '$(abspath $(BUILD))'
	RUBY='$(RUBY)' $(DUNE) build --root . \
	  --build-dir '$(abspath $(BUILD))/compiler' compiler/test/smlnj_level1.exe
	'$(abspath $(BUILD))/compiler/default/compiler/test/smlnj_level1.exe' \
	  compiler/test/smlnj
endif

# Both statuses of check-smlnj without a comparison, and the gate's summary
# of each (compiler/test/smlnj_not_run.rb).
check-smlnj-status:
	$(RUBY) compiler/test/smlnj_not_run.rb '$(MAKE)'

# The gate's verdict is make's exit status.  A suite declared not run is
# named last, with its reason, so a passing gate never hides it.
gate: $(GATE)
ifneq ($(SMLNJ_DECLARED),)
	@printf 'make gate: not run: check-smlnj: %s\n' "$$SMLNJ_NOT_RUN"
endif
	@$(foreach suite,$(GATE),{ test ! -s '$(call suite_not_run,$(suite))' || sed 's/^/make gate: not run: $(suite): /' '$(call suite_not_run,$(suite))'; } &&) true

check-runtime: $(RUNTIME_BUILDS:%=check-runtime-%)

$(RUNTIME_BUILDS:%=check-runtime-%): check-runtime-%: kinds-c
	$(CMAKE) -S runtime -B '$(BUILD)/runtime/$*' -G Ninja \
	    -DSMLM_HOST_TESTS=ON '-DSMLM_RUBY:STRING=$(RUBY)' '-DSMLM_KINDS=$(KINDS_C)' $(RUNTIME_FLAGS_$*)
	$(CMAKE) --build '$(BUILD)/runtime/$*'
	$(CTEST) --test-dir '$(BUILD)/runtime/$*' --output-on-failure \
	    --no-tests=error --timeout 120

# The bounded checks of the runtime's pure arithmetic with CBMC (plan
# M2.9): each harness of runtime/test/cbmc/ verified, and each seeded fault
# caught (runtime/test/cbmc/run.rb).  CBMC is cbmc in PATH or $(CBMC).
check-cbmc:
	CBMC='$(CBMC)' $(RUBY) runtime/test/cbmc/run.rb '$(BUILD)/cbmc'

# The programs of the ports' shared app test (runtime/ports/arm-m/test_app.c),
# each built from its source and manifest and run on this host; and beside them
# the images of the blink test (test_blink.c), which then runs here with them on
# a pin of the host's.
APP_IMAGES = $(abspath $(BUILD))/app-images/app_images.c
# The programs that the ready-made firmware of a board is tested with; numbers, words,
# nine and event state no size, for the test of the default memory too.
READY_PROGRAMS = lamp spin fault crowd $(STRIP_PROGRAMS) numbers words nine event button talk
READY_APPS = runtime/test/device_apps/ready
# Those of the test of a strip's signal (rp2/test_color_led.c), which are built for a strip
# on the edge of a board too, on the contact and of the pixels that the test takes there.
STRIP_PROGRAMS = rainbow racing restarting

# A seeded fault of the T-Deck's selects, and the check of its screen's test that finds it.
tdeck_screen_seed = '$(BUILD)/runtime/plain/zephyr_tdeck_screen_seed_select_$(1)' \
	'$(dir $(APP_IMAGES))tdeck/picture.img' '$(dir $(APP_IMAGES))tdeck/driven.img' 2>&1 | \
	grep '$(2)'

app-images: image-tools
	$(RUBY) runtime/ports/arm-m/app_images.rb \
	    --smlmc '$(abspath $(BUILD))/bin/smlmc' \
	    --runner '$(abspath $(BUILD))/runtime/plain/test/engine_runner' \
	    --out '$(dir $(APP_IMAGES))'
	$(RUBY) runtime/ports/arm-m/blink_asked.rb \
	    --smlmc '$(abspath $(BUILD))/bin/smlmc' \
	    --writer '$(abspath $(BUILD))/runtime/plain/test/blink_images' \
	    --out '$(dir $(APP_IMAGES))'
	$(CMAKE) --build '$(BUILD)/runtime/plain' --target test_blink_asked
	'$(BUILD)/runtime/plain/test/test_blink_asked'
	set -e; for program in $(READY_PROGRAMS); do \
	    '$(abspath $(BUILD))/bin/smlmc' build "$(READY_APPS)/$$program.toml" \
	    "$(READY_APPS)/$$program.sml" '$(dir $(APP_IMAGES))'"$$program.img"; done
	mkdir -p '$(dir $(APP_IMAGES))edge_strip'
	set -e; for program in $(STRIP_PROGRAMS); do \
	    name='$(dir $(APP_IMAGES))edge_strip/'"$$program"; \
	    sed 's/"NEOPIXEL"/{ at = "GP15", pixels = 2 }/' \
	        "$(READY_APPS)/$$program.toml" > "$$name.toml"; \
	    '$(abspath $(BUILD))/bin/smlmc' build "$$name.toml" \
	    "$(READY_APPS)/$$program.sml" "$$name.img"; done
	mkdir -p '$(dir $(APP_IMAGES))pico'
	set -e; for program in fade knob ready/rainbow warm; do \
	    name="pico/$$(basename "$$program")"; \
	    '$(abspath $(BUILD))/bin/smlmc' build "runtime/test/device_apps/$$name.toml" \
	    "runtime/test/device_apps/$$program.sml" '$(dir $(APP_IMAGES))'"$$name.img"; done
	$(CMAKE) --build '$(BUILD)/runtime/plain' --target test_pico_programs_pico \
	    test_pico_programs_pico2
	'$(BUILD)/runtime/plain/test/test_pico_programs_pico'
	'$(BUILD)/runtime/plain/test/test_pico_programs_pico2'
	'$(abspath $(BUILD))/bin/smlmc' build runtime/test/device_apps/serial/echo.toml \
	    runtime/test/device_apps/serial/echo.sml '$(dir $(APP_IMAGES))serial_echo.img'
	set -e; for program in tick_every1 tick_every20; do \
	    '$(abspath $(BUILD))/bin/smlmc' build "runtime/test/device_apps/ticks/$$program.toml" \
	    runtime/test/device_apps/ticks/tick.sml '$(dir $(APP_IMAGES))'"$$program.img"; done
	'$(abspath $(BUILD))/bin/smlmc' build runtime/test/device_apps/led1/fade.toml \
	    runtime/test/device_apps/fade.sml '$(dir $(APP_IMAGES))led1_fade.img'
	'$(abspath $(BUILD))/bin/smlmc' build runtime/test/device_apps/led1/blink.toml \
	    runtime/test/device_apps/led1/blink.sml '$(dir $(APP_IMAGES))led1_blink.img'
	'$(abspath $(BUILD))/bin/smlmc' build runtime/test/device_apps/dongle/blink.toml \
	    examples/blink/blink.sml '$(dir $(APP_IMAGES))dongle_blink.img'
	'$(abspath $(BUILD))/bin/smlmc' build runtime/test/device_apps/dongle/nothing.toml \
	    runtime/test/device_apps/dongle/nothing.sml '$(dir $(APP_IMAGES))dongle_nothing.img'
	'$(abspath $(BUILD))/bin/smlmc' build runtime/test/device_apps/dongle/colors.toml \
	    runtime/test/device_apps/dongle/colors.sml '$(dir $(APP_IMAGES))dongle_colors.img'
	'$(abspath $(BUILD))/bin/smlmc' build runtime/test/device_apps/dongle/button.toml \
	    $(READY_APPS)/button.sml '$(dir $(APP_IMAGES))dongle_button.img'
	'$(abspath $(BUILD))/bin/smlmc' build examples/rgb_lamp/rgb_lamp.toml \
	    examples/rgb_lamp/rgb_lamp.sml '$(dir $(APP_IMAGES))dongle_rgb_lamp.img'
	'$(abspath $(BUILD))/bin/smlmc' build runtime/test/device_apps/banglejs2/buzz.toml \
	    runtime/test/device_apps/banglejs2/buzz.sml '$(dir $(APP_IMAGES))banglejs2_buzz.img'
	'$(abspath $(BUILD))/bin/smlmc' build runtime/test/device_apps/banglejs2/blink.toml \
	    examples/blink/blink.sml '$(dir $(APP_IMAGES))banglejs2_blink.img'
	'$(abspath $(BUILD))/bin/smlmc' build runtime/test/device_apps/banglejs2/nothing.toml \
	    runtime/test/device_apps/dongle/nothing.sml '$(dir $(APP_IMAGES))banglejs2_nothing.img'
	'$(abspath $(BUILD))/bin/smlmc' build runtime/test/device_apps/pdk/blink.toml \
	    examples/blink/blink.sml '$(dir $(APP_IMAGES))pdk_blink.img'
	'$(abspath $(BUILD))/bin/smlmc' build runtime/test/device_apps/pdk/nothing.toml \
	    runtime/test/device_apps/dongle/nothing.sml '$(dir $(APP_IMAGES))pdk_nothing.img'
	'$(abspath $(BUILD))/bin/smlmc' build examples/lamp/lamp.toml \
	    examples/lamp/lamp.sml '$(dir $(APP_IMAGES))pdk_lamp.img'
	'$(abspath $(BUILD))/bin/smlmc' build runtime/test/device_apps/microbit/blink.toml \
	    examples/blink/blink.sml '$(dir $(APP_IMAGES))microbit_blink.img'
	'$(abspath $(BUILD))/bin/smlmc' build runtime/test/device_apps/microbit/nothing.toml \
	    runtime/test/device_apps/dongle/nothing.sml '$(dir $(APP_IMAGES))microbit_nothing.img'
	'$(abspath $(BUILD))/bin/smlmc' build runtime/test/device_apps/microbit/remote.toml \
	    examples/remote/remote.sml '$(dir $(APP_IMAGES))microbit_remote.img'
	'$(abspath $(BUILD))/bin/smlmc' build examples/heart/heart.toml \
	    examples/heart/heart.sml '$(dir $(APP_IMAGES))microbit_heart.img'
	'$(abspath $(BUILD))/bin/smlmc' build examples/marble/marble.toml \
	    examples/marble/marble.sml '$(dir $(APP_IMAGES))microbit_marble.img'
	'$(abspath $(BUILD))/bin/smlmc' build examples/trackball/trackball.toml \
	    examples/trackball/trackball.sml '$(dir $(APP_IMAGES))tdeck_trackball.img'
	mkdir -p '$(dir $(APP_IMAGES))tdeck'
	set -e; for program in keys seconds update microphones; do \
	    source=$$program; test $$program != microphones || source=keys; \
	    '$(abspath $(BUILD))/bin/smlmc' build "runtime/test/device_apps/tdeck/$$program.toml" \
	    "runtime/test/device_apps/tdeck/$$source.sml" '$(dir $(APP_IMAGES))tdeck/'"$$program.img"; done
	'$(abspath $(BUILD))/bin/smlmc' build examples/keyboard/keyboard.toml \
	    examples/keyboard/keyboard.sml '$(dir $(APP_IMAGES))tdeck/keyboard.img'
	$(CMAKE) --build '$(BUILD)/runtime/plain' --target zephyr_tdeck_keyboard
	'$(BUILD)/runtime/plain/zephyr_tdeck_keyboard' '$(dir $(APP_IMAGES))tdeck/keys.img' \
	    '$(dir $(APP_IMAGES))tdeck/keyboard.img' '$(dir $(APP_IMAGES))tdeck/seconds.img' \
	    '$(dir $(APP_IMAGES))tdeck/update.img' \
	    '$(dir $(APP_IMAGES))tdeck/microphones.img'
	set -e; for program in picture driven; do \
	    '$(abspath $(BUILD))/bin/smlmc' build "runtime/test/device_apps/tdeck/$$program.toml" \
	    "runtime/test/device_apps/tdeck/$$program.sml" '$(dir $(APP_IMAGES))tdeck/'"$$program.img"; done
	$(CMAKE) --build '$(BUILD)/runtime/plain' --target zephyr_tdeck_screen \
	    zephyr_tdeck_screen_seed_select_left zephyr_tdeck_screen_seed_select_pulled \
	    zephyr_tdeck_screen_seed_select_driven
	'$(BUILD)/runtime/plain/zephyr_tdeck_screen' '$(dir $(APP_IMAGES))tdeck/picture.img' \
	    '$(dir $(APP_IMAGES))tdeck/driven.img'
	$(call tdeck_screen_seed,left,taken before every select is high)
	$(call tdeck_screen_seed,pulled,the radio is held off)
	$(call tdeck_screen_seed,driven,!= SMLM_OK)
	'$(abspath $(BUILD))/bin/smlmc' build runtime/test/device_apps/tdeck/tone.toml \
	    runtime/test/device_apps/tdeck/tone.sml '$(dir $(APP_IMAGES))tdeck/tone.img'
	$(CMAKE) --build '$(BUILD)/runtime/plain' --target zephyr_tdeck_speaker \
	    zephyr_tdeck_speaker_seed_speaker_forgotten
	'$(BUILD)/runtime/plain/zephyr_tdeck_speaker' '$(dir $(APP_IMAGES))tdeck/tone.img'
	'$(BUILD)/runtime/plain/zephyr_tdeck_speaker_seed_speaker_forgotten' \
	    '$(dir $(APP_IMAGES))tdeck/tone.img' 2>&1 | grep '!smlm_zephyr_quiet'
	$(CMAKE) --build '$(BUILD)/runtime/plain' --target zephyr_dongle zephyr_microbit zephyr_ready \
	    zephyr_ready_nrf54l15 zephyr_ready_microbit \
	    zephyr_ready_seed_not_installed zephyr_ready_seed_no_word zephyr_ready_seed_no_repeat \
	    zephyr_watch zephyr_watch_seed_unmarked_slot zephyr_banglejs2_table \
	    zephyr_trackball
	'$(BUILD)/runtime/plain/zephyr_dongle' '$(dir $(APP_IMAGES))dongle_blink.img' \
	    '$(dir $(APP_IMAGES))dongle_nothing.img' '$(dir $(APP_IMAGES))dongle_colors.img' \
	    '$(DONGLE_ARENA)'
	'$(BUILD)/runtime/plain/zephyr_microbit' '$(dir $(APP_IMAGES))microbit_heart.img' \
	    '$(MICROBIT_ARENA)' heart
	'$(BUILD)/runtime/plain/zephyr_microbit' '$(dir $(APP_IMAGES))microbit_marble.img' \
	    '$(MICROBIT_ARENA)' marble
	'$(BUILD)/runtime/plain/zephyr_banglejs2_table' '$(dir $(APP_IMAGES))banglejs2_buzz.img' \
	    '$(BANGLEJS2_ARENA)'
	'$(BUILD)/runtime/plain/zephyr_trackball' '$(dir $(APP_IMAGES))tdeck_trackball.img'
	$(RUBY) runtime/ports/zephyr/host/test_ready.rb '$(BUILD)/runtime/plain' \
	    '$(dir $(APP_IMAGES))dongle_blink.img' '$(dir $(APP_IMAGES))dongle_nothing.img' \
	    '$(dir $(APP_IMAGES))dongle_rgb_lamp.img' '$(DONGLE_READY_ARENA)' \
	    '$(dir $(APP_IMAGES))pdk_blink.img' '$(dir $(APP_IMAGES))pdk_nothing.img' \
	    '$(dir $(APP_IMAGES))pdk_lamp.img' '$(NRF54L15_READY_ARENA)' \
	    '$(dir $(APP_IMAGES))microbit_blink.img' '$(dir $(APP_IMAGES))microbit_nothing.img' \
	    '$(dir $(APP_IMAGES))microbit_remote.img' \
	    '$(MICROBIT_ARENA)' \
	    '$(dir $(APP_IMAGES))banglejs2_blink.img' '$(dir $(APP_IMAGES))banglejs2_nothing.img' \
	    '$(BANGLEJS2_ARENA)'
	set -e; for board in alif-hp nrf54l15; do \
	    mkdir -p '$(dir $(APP_IMAGES))'"$$board"; \
	    '$(abspath $(BUILD))/bin/smlmc' build "runtime/test/device_apps/$$board/button.toml" \
	    $(READY_APPS)/button.sml '$(dir $(APP_IMAGES))'"$$board/button.img"; done
	'$(abspath $(BUILD))/bin/smlmc' build runtime/test/device_apps/pdk/button.toml \
	    $(READY_APPS)/button.sml '$(dir $(APP_IMAGES))pdk_button.img'
	'$(abspath $(BUILD))/bin/smlmc' build runtime/test/device_apps/pdk/knob.toml \
	    runtime/test/device_apps/knob.sml '$(dir $(APP_IMAGES))pdk_knob.img'
	'$(abspath $(BUILD))/bin/smlmc' build runtime/test/device_apps/pdk/warm.toml \
	    runtime/test/device_apps/warm.sml '$(dir $(APP_IMAGES))pdk_warm.img'
	set -e; for program in busy_alone busy_turns; do \
	    '$(abspath $(BUILD))/bin/smlmc' build "runtime/test/device_apps/busy/$$program.toml" \
	    runtime/test/device_apps/busy/busy.sml '$(dir $(APP_IMAGES))'"$$program.img"; done

# The AN547 port (runtime/ports/an547): the runtime and the port built for the
# Cortex-M55 by CC, linked by lld with the run-time library of Arm Toolchain
# for Embedded at ARM_TOOLCHAIN, each firmware run
# under QEMU, and the link check on the archive as built for the core.  The
# scripted mode's tests compare each trace with smlm's of the same schedule,
# so smlm is built for this host first, in a build directory of its own.
ARM_TOOLCHAIN ?=
ARM_MULTILIB = lib/clang-runtimes/arm-none-eabi/armv8.1m.main_hard_fpdp_nomve_unaligned

check-qemu: kinds-c app-images
	@test -n '$(ARM_TOOLCHAIN)' || { echo 'make check-qemu: set ARM_TOOLCHAIN to the root of Arm Toolchain for Embedded' >&2; exit 2; }
	$(CMAKE) -S runtime -B '$(BUILD)/runtime/an547-host' -G Ninja \
	    -DCMAKE_BUILD_TYPE=RelWithDebInfo '-DSMLM_RUBY:STRING=$(RUBY)' '-DSMLM_KINDS=$(KINDS_C)'
	$(CMAKE) --build '$(BUILD)/runtime/an547-host' --target smlm
	$(CMAKE) -S runtime -B '$(BUILD)/runtime/an547' -G Ninja \
	    '-DSMLM_HOST_SMLM=$(abspath $(BUILD))/runtime/an547-host/smlm' \
	    '-DSMLM_APP_IMAGES=$(APP_IMAGES)' \
	    -DCMAKE_BUILD_TYPE=RelWithDebInfo -DSMLM_PORT=an547 \
	    '-DCMAKE_TOOLCHAIN_FILE=$(abspath runtime/ports/an547/toolchain.cmake)' \
	    '-DSMLM_ARM_RUNTIMES=$(ARM_TOOLCHAIN)/$(ARM_MULTILIB)' \
	    '-DSMLM_RUBY:STRING=$(RUBY)' '-DSMLM_KINDS=$(KINDS_C)'
	$(CMAKE) --build '$(BUILD)/runtime/an547'
	$(CTEST) --test-dir '$(BUILD)/runtime/an547' --output-on-failure \
	    --no-tests=error --timeout 120

# The RP2040's build (runtime/ports/rp2, over the chip's directory in it): the runtime archive built for
# the Cortex-M0+ by CC with the chip's toolchain.cmake, an Armv6-M core with no FPU
# and no exclusive access, and the link check on it, which admits the
# floating-point helpers of the multilib's run-time library that the port's
# list names, and only those the list marks qualified; the firmware that
# qualifies them, which applies each to the float vectors on QEMU's microbit
# machine, an Armv6-M core; and the stage 2, assembled from pico-sdk's source
# and given its checksum by the port's generator, compared with the block
# pico-sdk's own tool made; and the port's test firmware for the board, built
# and link-checked only (firmware_check.rb), never run here.  It takes the
# same ARM_TOOLCHAIN and QEMU as check-qemu, so the gate runs it wherever
# those are present, and pico-sdk and TinyUSB from make fetch.
ARM_MULTILIB_RP2040 = lib/clang-runtimes/arm-none-eabi/armv6m_soft_nofp_size

# $(call build_rp_chip,CHIP,name of the chip,its multilib): the build of the port
# for a chip's Arm cores.  $(call build_rp,NAME,name of the chip,toolchain file,flags)
# is the build for any core, in the directory NAME.
define build_rp_chip
	@test -n '$(ARM_TOOLCHAIN)' || { echo 'the $(2) build: set ARM_TOOLCHAIN to the root of Arm Toolchain for Embedded 23.1.0' >&2; exit 2; }
	@test -f '$(ARM_TOOLCHAIN)/$(3)/lib/libclang_rt.builtins.a' || { echo 'the $(2) build: $(ARM_TOOLCHAIN) has no multilib $(notdir $(3))' >&2; exit 2; }
	$(call build_rp,$(1),$(2),$(1)/toolchain.cmake,'-DSMLM_ARM_RUNTIMES=$(ARM_TOOLCHAIN)/$(3)' '-DSMLM_PROFILE=$(PROFILE)')
endef

define build_rp
	@test -d '$(PICO_SDK)' || { echo 'the $(2) build: pico-sdk $(PICO_SDK_VERSION) has not been fetched into $(BUILD)/external: run make fetch BUILD=$(BUILD) first, the one step that uses the network' >&2; exit 2; }
	@test -d '$(TINYUSB)' || { echo 'the $(2) build: TinyUSB $(TINYUSB_COMMIT) has not been fetched into $(BUILD)/external: run make fetch BUILD=$(BUILD) first, the one step that uses the network' >&2; exit 2; }
	$(CMAKE) -S runtime -B '$(BUILD)/runtime/$(1)' -G Ninja \
	    -DCMAKE_BUILD_TYPE=RelWithDebInfo -DSMLM_PORT=rp2 \
	    '-DCMAKE_TOOLCHAIN_FILE=$(abspath runtime/ports/rp2/$(3))' $(4) \
	    '-DSMLM_PICO_SDK=$(PICO_SDK)' '-DSMLM_TINYUSB=$(TINYUSB)' \
	    '-DSMLM_APP_IMAGES=$(APP_IMAGES)' \
	    '-DSMLM_RUBY:STRING=$(RUBY)' '-DSMLM_KINDS=$(KINDS_C)'
	$(CMAKE) --build '$(BUILD)/runtime/$(1)'
endef

build-rp2040: kinds-c app-images runtime-profile
	$(RUBY) tools/fetch/test_fetch.rb
	$(call build_rp_chip,rp2040,RP2040,$(ARM_MULTILIB_RP2040))

check-rp2040: build-rp2040
	$(CTEST) --test-dir '$(BUILD)/runtime/rp2040' --output-on-failure \
	    --no-tests=error --timeout 120

# The RP2350's build of the same port on its Arm cores (runtime/ports/rp2/rp2350):
# the archive for the Cortex-M33 with that core's checks; the test firmwares of the
# start, in SRAM alone and in flash, and a board's ready-made one, built and checked
# only, never run here, with the image definition read from each; and on QEMU's
# mps2-an505 machine the chip's maps and the order of the arming's writes.  It needs
# what check-rp2040 does.
ARM_MULTILIB_RP2350 = lib/clang-runtimes/arm-none-eabi/armv8m.main_hard_fp_unaligned_size

build-rp2350: kinds-c app-images runtime-profile
	$(call build_rp_chip,rp2350,RP2350,$(ARM_MULTILIB_RP2350))

check-rp2350: build-rp2350
	$(CTEST) --test-dir '$(BUILD)/runtime/rp2350' --output-on-failure \
	    --no-tests=error --timeout 120

# Both chips of the port.
check-rp2: check-rp2040 check-rp2350

# The files that a person drags onto a board in its loader to put SML/M on it,
# one for each board of the RP2040 but for the Pico and the Pico W, which have one
# together, in $(BUILD)/firmware, named by the release and the board: the
# ready-made firmware, which also clears the program that the board held.  PICOTOOL
# converts it, and the maker reads what came out.
PICOTOOL ?= picotool

firmware: build-rp2040
	$(RUBY) tools/board/firmware_file.rb --chip rp2040 --picotool '$(PICOTOOL)' \
	    --slot '$(BUILD)/runtime/rp2040/gen/c/smlm_slot.h' \
	    --out '$(BUILD)/firmware' \
	    '$(BUILD)/runtime/rp2040/ports/rp2/rp2040_ready.elf' \
	    '$(BUILD)/runtime/rp2040/ports/rp2/rp2040_ready_pico.elf' \
	    '$(BUILD)/runtime/rp2040/ports/rp2/rp2040_ready_feather_dvi.elf'

# The files that install the ready-made firmware on the boards that Zephyr runs on, as
# their recipes below check them, in $(BUILD)/firmware-zephyr under the names that a
# person sees.
firmware-zephyr: zephyr-microbit zephyr-dongle-ready zephyr-nrf54l15-ready
	$(RUBY) tools/board/firmware_hex.rb --from '$(BUILD)/zephyr' --out '$(BUILD)/$@'

# What a person downloads, for the platform of this machine (tools/archive/archive.rb),
# as $(ARCHIVES)/$(ARCHIVE).tar.gz: programs built for it alone, the firmware's files,
# the libraries, the examples and the pages.  It takes the inputs of make fetch,
# make fetch-zephyr, make fetch-esp32s3, make fetch-riscv32 and make fetch-archive.  An
# earlier archive of the same name goes before anything is built, so that one is there
# only when all of this went well.  The programs are those of the plain build without
# its debugging text, which holds this machine's paths; the linker's -S leaves out that
# of OCaml's runtime, which its own build put in.  picotool is C++, which the system's own
# compiler builds with the system's own library; the prefix goes into it, and /usr is
# one that no machine has for itself.  Flags and inputs of the caller's environment
# do not reach the programs that are not ours.
#
# ARCHIVE_MACOS is the oldest macOS that the archive is for.  A package manager builds
# OCaml for this machine's own macOS, and OCaml's runtime and libraries are linked into
# smlmc.  So the archive's compiler is built by an OCaml of its own, which make
# archive-ocaml builds from source for ARCHIVE_MACOS, once: below ARCHIVE_OPAM, in a root
# of opam's apart from the caller's, which can lie outside BUILD to outlive it.  The commit
# of opam's repository fixes every source and its digest.  The root's name is a digest of
# all that, so that after a change an earlier OCaml is not taken for this one.  dune's
# cache is off, and so is the cloning of an OCaml from another switch: either could give
# what was built for another macOS.
ARCHIVE_MACOS = 14.0
ARCHIVE_OPAM ?= $(abspath $(BUILD))/archive-opam
ARCHIVE_PACKAGES = compiler-cloning.disabled ocaml-base-compiler.5.5.2 dune.3.25.0 \
	menhir.20260209 otoml.2.0.0 ocamlfind.1.9.9~preview
OPAM_REPOSITORY = git+https://github.com/ocaml/opam-repository.git\#d58a811a1fc86ed0f8039aeefd42c8c01a3c96c8
ARCHIVE_ROOT = $(ARCHIVE_OPAM)/$(shell echo '$(ARCHIVE_MACOS) $(ARCHIVE_PACKAGES) $(OPAM_REPOSITORY)' | \
	shasum -a 256 | cut -c 1-12)
ARCHIVE_SWITCH = macos-$(ARCHIVE_MACOS)
ARCHIVE_OCAML = $(ARCHIVE_ROOT)/$(ARCHIVE_SWITCH)/bin
ARCHIVES = $(abspath $(BUILD))/archive
ARCHIVE_COMMIT = $(shell git rev-parse --short=12 HEAD)$(if $(shell git status --porcelain),+changes)
ARCHIVE = smlmicro-$(ARCHIVE_COMMIT)-macos-$(shell uname -m)
# A call to something that a later macOS brought ends the compilation.
ARCHIVE_C = -Werror=unguarded-availability
ARCHIVE_ENV = env -u CFLAGS -u CXXFLAGS -u CPPFLAGS -u LDFLAGS -u PICO_MBEDTLS_PATH \
	MACOSX_DEPLOYMENT_TARGET=$(ARCHIVE_MACOS) DUNE_CACHE=disabled
ARCHIVE_DUNE = $(ARCHIVE_ENV) opam exec --root '$(ARCHIVE_ROOT)' --switch $(ARCHIVE_SWITCH) -- dune

ARCHIVE_FIRMWARE = firmware firmware-rp2350 firmware-rp2350-riscv firmware-zephyr firmware-esp32s3

archive-ocaml:
	mkdir -p '$(ARCHIVE_OPAM)'
	test -f '$(ARCHIVE_ROOT)/config' || \
	  opam init --root '$(ARCHIVE_ROOT)' --bare --no-setup --no-opamrc default '$(OPAM_REPOSITORY)'
	test -d '$(ARCHIVE_ROOT)/$(ARCHIVE_SWITCH)' || \
	  opam switch create $(ARCHIVE_SWITCH) --root '$(ARCHIVE_ROOT)' --empty --no-switch
	$(ARCHIVE_ENV) opam install --root '$(ARCHIVE_ROOT)' --switch $(ARCHIVE_SWITCH) --yes --require-checksums \
	  $(ARCHIVE_PACKAGES)

archive-begun:
	@test -x '$(ARCHIVE_OCAML)/ocamlfind' || \
	  { echo 'make archive: $(ARCHIVE_ROOT) has no OCaml for macOS $(ARCHIVE_MACOS): make archive-ocaml builds it'; exit 1; }
	rm -f '$(ARCHIVES)/$(ARCHIVE).tar.gz'

archive: archive-begun $(ARCHIVE_FIRMWARE)
	mkdir -p '$(ARCHIVES)'
	RUBY='$(RUBY)' SMLMC_LINK='-Wl,-S,-map,$(ARCHIVES)/smlmc.map' $(ARCHIVE_DUNE) build --root . \
	  --build-dir '$(ARCHIVES)/compiler' compiler/bin/smlmc.exe
	$(ARCHIVE_ENV) $(CMAKE) -S runtime -B '$(ARCHIVES)/runtime' -G Ninja \
	    '-DSMLM_RUBY:STRING=$(RUBY)' '-DSMLM_KINDS=$(KINDS_C)' $(RUNTIME_FLAGS_plain) \
	    -DCMAKE_OSX_DEPLOYMENT_TARGET=$(ARCHIVE_MACOS) -DCMAKE_C_FLAGS=$(ARCHIVE_C) \
	    '-DCMAKE_C_FLAGS_RELWITHDEBINFO=-O2 -DNDEBUG'
	$(CMAKE) --build '$(ARCHIVES)/runtime' --target smlm smlm-verify
	$(ARCHIVE_ENV) $(CMAKE) --fresh -S tools/archive/libusb -B '$(ARCHIVES)/libusb' -G Ninja \
	    -DCMAKE_BUILD_TYPE=Release '-DLIBUSB_SOURCE=$(LIBUSB_SOURCE)' -DCMAKE_C_FLAGS=$(ARCHIVE_C) \
	    -DCMAKE_SHARED_LINKER_FLAGS=-Wl,-map,libusb.map
	$(CMAKE) --build '$(ARCHIVES)/libusb'
	$(ARCHIVE_ENV) CC=/usr/bin/cc CXX=/usr/bin/c++ $(CMAKE) --fresh -S '$(PICOTOOL_SOURCE)' \
	    -B '$(ARCHIVES)/picotool' -G Ninja -DCMAKE_BUILD_TYPE=Release \
	    '-DPICO_SDK_PATH=$(PICO_SDK)' '-DLIBUSB_INCLUDE_DIR=$(LIBUSB_SOURCE)/libusb' \
	    '-DLIBUSB_LIBRARIES=$(ARCHIVES)/libusb/libusb-1.0.0.dylib' -DCMAKE_INSTALL_PREFIX=/usr \
	    -DCMAKE_BUILD_WITH_INSTALL_RPATH=ON -DCMAKE_INSTALL_RPATH=@loader_path/../lib \
	    -DCMAKE_C_FLAGS=$(ARCHIVE_C) -DCMAKE_CXX_FLAGS=$(ARCHIVE_C) -DCMAKE_EXE_LINKER_FLAGS=-Wl,-map,picotool.map
	$(CMAKE) --build '$(ARCHIVES)/picotool'
	$(ARCHIVE_DUNE) describe workspace --root . --build-dir '$(ARCHIVES)/compiler' compiler/bin \
	    > '$(ARCHIVES)/packages.txt'
	$(RUBY) tools/archive/archive.rb --commit '$(ARCHIVE_COMMIT)' --machine "$$(uname -m)" \
	    --epoch "$$(git log -1 --format=%ct)" --system $(ARCHIVE_MACOS) \
	    --program 'bin/smlmc=$(ARCHIVES)/compiler/default/compiler/bin/smlmc.exe,$(ARCHIVES)/smlmc.map' \
	    --program 'bin/smlm=$(ARCHIVES)/runtime/smlm,$(ARCHIVES)/runtime/smlm.map' \
	    --program 'bin/smlm-verify=$(ARCHIVES)/runtime/smlm-verify,$(ARCHIVES)/runtime/smlm-verify.map' \
	    --program 'bin/picotool=$(ARCHIVES)/picotool/picotool,$(ARCHIVES)/picotool/picotool.map' \
	    --program 'lib/libusb-1.0.0.dylib=$(ARCHIVES)/libusb/libusb-1.0.0.dylib,$(ARCHIVES)/libusb/libusb.map' \
	    --packages '$(ARCHIVES)/packages.txt' --ocaml '$(ARCHIVE_ROOT)/$(ARCHIVE_SWITCH)/lib/ocaml' --opam '$(ARCHIVE_ROOT)' \
	    --toolchain '$(ARM_TOOLCHAIN)' $(ARCHIVE_FIRMWARE:%=--firmware '$(BUILD)/%') \
	    --build '$(abspath $(BUILD))'

# The archive as a person has it, after make archive: unpacked and used with an
# environment that has the system's directories alone.
check-archive:
	$(RUBY) tools/archive/check_unpacked.rb '$(ARCHIVES)/$(ARCHIVE).tar.gz' '$(ARCHIVES)' \
	    $(ARCHIVE_FIRMWARE:%='$(BUILD)/%')

# What lets a person at a Linux computer use the boards, for an archive of that system.
linux-device-rule:
	mkdir -p '$(ARCHIVES)'
	$(RUBY) tools/archive/device_rule.rb > '$(ARCHIVES)/60-smlmicro.rules'
	@echo '$(ARCHIVES)/60-smlmicro.rules'

# The same for the RP2350's boards, in a directory of its own, and each file laid by a
# model of the chip's boot ROM over an erased flash, cut at every step.
RP2350_BOARDS = pico2 interstate75w
firmware-rp2350: FILES = $(RP2350_BOARDS)
# The Interstate 75 W's test build, whose programs have its panel: no release has it, since
# nothing of ours holds that panel dark while the board is in its loader.
firmware-rp2350-panel-test: FILES = interstate75w_panel_test
firmware-rp2350 firmware-rp2350-panel-test: build-rp2350
	$(RUBY) tools/board/firmware_file.rb --chip rp2350 --picotool '$(PICOTOOL)' \
	    --slot '$(BUILD)/runtime/rp2350/gen/c/smlm_slot.h' \
	    --out '$(BUILD)/$@' \
	    $(FILES:%='$(BUILD)/runtime/rp2350/ports/rp2/rp2350_ready_%.elf')
	for file in '$(BUILD)/$@'/*.uf2; do \
	    $(RUBY) tools/board/rp2350_installation.rb "$$file" || exit 1; done

# The same boards' files for the chip's RISC-V cores.
firmware-rp2350-riscv: build-rp2350-riscv
	$(RUBY) tools/board/firmware_file.rb --chip rp2350-riscv --picotool '$(PICOTOOL)' \
	    --slot '$(BUILD)/runtime/rp2350-riscv/gen/c/smlm_slot.h' \
	    --out '$(BUILD)/$@' \
	    $(RP2350_BOARDS:%='$(BUILD)/runtime/rp2350-riscv/ports/rp2/rp2350_ready_%.elf')
	for file in '$(BUILD)/$@'/*.uf2; do \
	    $(RUBY) tools/board/rp2350_installation.rb "$$file" || exit 1; done

# The nRF54L15's build (runtime/ports/nrf54l15): the runtime archive built
# for the Cortex-M33 by CC with toolchain.cmake, an Armv8-M Mainline core
# whose FPU computes f32 alone, under each of the three dispatch strategies,
# and the link check on each, which admits the double-precision helpers of
# the multilib's run-time library that the port's list names, and only those
# the list marks qualified; and the firmware that qualifies them, which
# applies each to the float vectors on QEMU's mps2-an505 machine, a
# Cortex-M33 with the same FPU; and the port's firmware for the board,
# compiled with nrfx's device headers and SystemInit and CMSIS-Core's
# headers from make fetch, built and link-checked only, never run here,
# with the link check's seed.  It takes the same ARM_TOOLCHAIN and QEMU as
# check-qemu, so the gate runs it wherever those are present.
ARM_MULTILIB_NRF54L15 = lib/clang-runtimes/arm-none-eabi/armv8m.main_hard_fp_unaligned_size

configure-nrf54l15: kinds-c app-images runtime-profile
	@test -n '$(ARM_TOOLCHAIN)' || { echo 'the nRF54L15 build: set ARM_TOOLCHAIN to the root of Arm Toolchain for Embedded 23.1.0' >&2; exit 2; }
	@test -f '$(ARM_TOOLCHAIN)/$(ARM_MULTILIB_NRF54L15)/lib/libclang_rt.builtins.a' || { echo 'the nRF54L15 build: $(ARM_TOOLCHAIN) has no multilib armv8m.main_hard_fp_unaligned_size' >&2; exit 2; }
	@test -d '$(NRFX)' -a -d '$(CMSIS)' || { echo 'the nRF54L15 build: nrfx $(NRFX_VERSION) and CMSIS-Core $(CMSIS_VERSION) have not been fetched into $(BUILD)/external: run make fetch BUILD=$(BUILD) first, the one step that uses the network' >&2; exit 2; }
	$(CMAKE) -S runtime -B '$(BUILD)/runtime/nrf54l15' -G Ninja \
	    -DCMAKE_BUILD_TYPE=RelWithDebInfo -DSMLM_PORT=nrf54l15 \
	    '-DCMAKE_TOOLCHAIN_FILE=$(abspath runtime/ports/nrf54l15/toolchain.cmake)' \
	    '-DSMLM_APP_IMAGES=$(APP_IMAGES)' \
	    '-DSMLM_PROFILE=$(PROFILE)' \
	    '-DSMLM_NRFX=$(NRFX)' '-DSMLM_CMSIS=$(CMSIS)' \
	    '-DSMLM_ARM_RUNTIMES=$(ARM_TOOLCHAIN)/$(ARM_MULTILIB_NRF54L15)' \
	    '-DSMLM_RUBY:STRING=$(RUBY)' '-DSMLM_KINDS=$(KINDS_C)'

check-nrf54l15: configure-nrf54l15
	$(CMAKE) --build '$(BUILD)/runtime/nrf54l15'
	$(CTEST) --test-dir '$(BUILD)/runtime/nrf54l15' --output-on-failure \
	    --no-tests=error --timeout 120

# The build for a Cortex-M4 with its FPU (runtime/ports/cortex-m4f): the runtime
# archive under each dispatch strategy with the link check and the steps' code,
# and the floating-point helpers qualified under QEMU. It takes the same
# ARM_TOOLCHAIN and QEMU as check-qemu.
ARM_MULTILIB_CORTEX_M4F = lib/clang-runtimes/arm-none-eabi/armv7m_hard_fpv4_sp_d16_unaligned_size

configure-cortex-m4f: kinds-c app-images runtime-profile
	@test -f '$(ARM_TOOLCHAIN)/$(ARM_MULTILIB_CORTEX_M4F)/lib/libclang_rt.builtins.a' || { echo 'the Cortex-M4 build: set ARM_TOOLCHAIN to the root of Arm Toolchain for Embedded 23.1.0, which has the multilib armv7m_hard_fpv4_sp_d16_unaligned_size' >&2; exit 2; }
	$(CMAKE) -S runtime -B '$(BUILD)/runtime/cortex-m4f' -G Ninja \
	    -DCMAKE_BUILD_TYPE=RelWithDebInfo -DSMLM_PORT=cortex-m4f \
	    '-DCMAKE_TOOLCHAIN_FILE=$(abspath runtime/ports/cortex-m4f/toolchain.cmake)' \
	    '-DSMLM_APP_IMAGES=$(APP_IMAGES)' '-DSMLM_PROFILE=$(PROFILE)' \
	    '-DSMLM_ARM_RUNTIMES=$(ARM_TOOLCHAIN)/$(ARM_MULTILIB_CORTEX_M4F)' \
	    '-DSMLM_RUBY:STRING=$(RUBY)' '-DSMLM_KINDS=$(KINDS_C)'

check-cortex-m4f: configure-cortex-m4f
	$(CMAKE) --build '$(BUILD)/runtime/cortex-m4f'
	$(CTEST) --test-dir '$(BUILD)/runtime/cortex-m4f' --output-on-failure \
	    --no-tests=error --timeout 120

# The build for the ESP32-S3's core (runtime/ports/esp32s3): the runtime archive
# under each of the two dispatch strategies that the compiler builds for it, with
# the link check on each, and the refusal of the third.  Espressif's clang is one
# of the inputs of make fetch-esp32s3.
# ESP32S3_INPUT_DIR, with the name of one of them behind it, prints its directory.
ESP32S3_INPUT_DIR = $(RUBY) -r ./tools/zephyr/inputs.rb \
	-e 'inputs = ZephyrInputs::ESP32S3.tools.merge(toolchain: ZephyrInputs::ESP32S3.toolchain)' \
	-e 'puts inputs.fetch(ARGV[1].to_sym).dir(ARGV[0])' '$(abspath $(BUILD))/external'

# What reads the code of a linked firmware for the core, and the chip's ROM, which holds
# routines that it calls: the emulator's image of it.
ESP32S3_OBJDUMP = $(shell $(ESP32S3_INPUT_DIR) toolchain)/bin/xtensa-esp32s3-elf-objdump
ESP32S3_ROM = $(shell $(ESP32S3_INPUT_DIR) emulator)/share/qemu/esp32s3_rev0_rom.bin

configure-esp32s3: kinds-c app-images
	clang=$$($(ESP32S3_INPUT_DIR) clang) && \
	CC="$$clang/bin/clang" $(CMAKE) -S runtime -B '$(BUILD)/runtime/esp32s3' -G Ninja \
	    -DCMAKE_BUILD_TYPE=RelWithDebInfo -DSMLM_PORT=esp32s3 \
	    '-DCMAKE_TOOLCHAIN_FILE=$(abspath runtime/ports/esp32s3/toolchain.cmake)' \
	    '-DSMLM_APP_IMAGES=$(APP_IMAGES)' \
	    '-DSMLM_XTENSA_OBJDUMP=$(ESP32S3_OBJDUMP)' '-DSMLM_ESP32S3_ROM=$(ESP32S3_ROM)' \
	    '-DSMLM_RUBY:STRING=$(RUBY)' '-DSMLM_KINDS=$(KINDS_C)' \
	    -DSMLM_ZEPHYR_HOST_CLOCK=ON

esp32s3: configure-esp32s3
	$(CMAKE) --build '$(BUILD)/runtime/esp32s3'
	$(CTEST) --test-dir '$(BUILD)/runtime/esp32s3' --output-on-failure \
	    --no-tests=error --timeout 120

# The build for the Hazard3, a 32-bit RISC-V core (runtime/ports/hazard3), and its
# tests on QEMU's RISC-V machine (runtime/ports/riscv32): the runtime archive under the
# three dispatch strategies with the link check on each, the ports' shared tests, the
# float vectors, the stack's guard and the scripted mode, and the stack bound of every
# firmware with its seeds.  The helper routines that the archive calls are
# compiler-rt's, compiled from the source that make fetch-riscv32 fetches: without it
# the suite says that it did not run and why, and make gate's summary repeats it.
LLVM_VERSION = 23.1.0
LLVM_SHA256 = ab1f0e3ec52448c33e8782eaf0422504b87c7b016b22514653ee0d8fcee479ff
LLVM_SOURCE = $(abspath $(BUILD))/external/llvm-builtins-$(LLVM_SHA256)

riscv32: kinds-c app-images
	$(CMAKE) --build '$(BUILD)/runtime/plain' --target smlm
	$(CMAKE) -S runtime -B '$(BUILD)/runtime/riscv32' -G Ninja \
	    -DCMAKE_BUILD_TYPE=RelWithDebInfo -DSMLM_PORT=riscv32 \
	    '-DCMAKE_TOOLCHAIN_FILE=$(abspath runtime/ports/riscv32/toolchain.cmake)' \
	    '-DSMLM_BUILTINS=$(LLVM_SOURCE)/compiler-rt/lib/builtins' \
	    '-DSMLM_APP_IMAGES=$(APP_IMAGES)' \
	    '-DSMLM_HOST_SMLM=$(abspath $(BUILD))/runtime/plain/smlm' \
	    '-DSMLM_RUBY:STRING=$(RUBY)' '-DSMLM_KINDS=$(KINDS_C)'
	$(CMAKE) --build '$(BUILD)/runtime/riscv32'
	$(CTEST) --test-dir '$(BUILD)/runtime/riscv32' --output-on-failure \
	    --no-tests=error --timeout 120

ifneq ($(wildcard $(LLVM_SOURCE)),)
check-riscv32: riscv32
	mkdir -p '$(BUILD)/not_run'
	: > '$(call suite_not_run,$@)'
else
check-riscv32:
	mkdir -p '$(BUILD)/not_run'
	echo "LLVM's source is not fetched: make fetch-riscv32 BUILD=$(BUILD)" > '$(call suite_not_run,$@)'
	@sed 's/^/$@: not run: /' '$(call suite_not_run,$@)'
endif

# The native builds of the boards that a page draws, and with their seeded faults.
PAGE_RUNNERS = page_runner_pico $(addprefix page_runner_pico_seed_,inverted whole_run \
	one_word pulled one_short bit_exchanged) \
	page_runner_interstate75w $(addprefix page_runner_interstate75w_seed_,row_shifted \
	red_for_blue named_wrong) \
	page_runner_microbit $(addprefix page_runner_microbit_seed_,led_right any_time \
	rows_for_columns buttons_exchanged clap_lasts voice_goes_on run_twice keeps_what_it_said)

# The board that a page draws, as a WebAssembly module (runtime/ports/page): it needs
# LLVM's wasm-ld and what make fetch-web fetches, and says so where one is missing.
PAGE_BOARDS = pico interstate75w microbit
# A visitor waits for its bytes: clang's -Os makes a seventh less of them by gzip than -O2,
# and runs a program at most a twentieth slower.
page-module: kinds-c
	$(CMAKE) -S runtime -B '$(BUILD)/runtime/page' -G Ninja \
	    -DCMAKE_BUILD_TYPE=MinSizeRel -DSMLM_PORT=page \
	    '-DCMAKE_TOOLCHAIN_FILE=$(abspath runtime/ports/page/toolchain.cmake)' \
	    '-DSMLM_BUILTINS=$(LLVM_SOURCE)/compiler-rt/lib/builtins' \
	    '-DSMLM_RUBY:STRING=$(RUBY)' '-DSMLM_KINDS=$(KINDS_C)'
	$(CMAKE) --build '$(BUILD)/runtime/page' --target $(PAGE_BOARDS:%=page_%) \
	    page_pico_seed_inverted page_pico_seed_one_word page_pico_test_role \
	    page_pico_seed_unjudged

# What the site is made of beside web/: the tables of what the page and its workers say,
# each board's module, and the image of each example and of each step of a tutorial with its
# places, built by smlmc as smlm run has it build, so that a fault says its line.
PAGE_EXAMPLES = $(basename $(notdir $(wildcard web/examples/*.toml)))
PAGE_PARTS = $(abspath $(BUILD))/page-parts
# The images have directories, which the generator of the tables refuses beside its own.
PAGE_IMAGES = $(abspath $(BUILD))/page-images
PAGE_MODULES = $(abspath $(BUILD))/runtime/page/ports/page
page-parts: page-node stage-smlmc page-module
	mkdir -p '$(PAGE_PARTS)' '$(PAGE_IMAGES)'
	$(RUBY) tools/gen/gen.rb typescript '$(PAGE_PARTS)'
	$(foreach name,$(PAGE_EXAMPLES),'$(abspath $(BUILD))/bin/smlmc' build --debug \
	    --places '$(PAGE_IMAGES)/$(name).places' web/examples/$(name).toml \
	    examples/$(name)/$(name).sml '$(PAGE_IMAGES)/$(name).img' &&) :
	'$(NODE)' web/build/step_images.ts '$(abspath $(BUILD))/bin/smlmc' '$(PAGE_IMAGES)'

# The notices of what the site holds of others, by what its modules are linked from
# (tools/archive/site_notices.rb); a part without a notice ends the build of the site.
SITE_LINKED = --packages '$(PAGE_COMPILER)/packages.txt' \
	--maps '$(subst $(space),$(comma),$(PAGE_BOARDS:%=$(PAGE_MODULES)/page_%.map))' \
	--script '$(PAGE_COMPILER)/page_compiler.js' \
	--ocaml "$$($(DUNE) exec --root . --build-dir '$(PAGE_COMPILER)/dune' -- ocamlc -where)" \
	--build '$(abspath $(BUILD))'
page-notices: page-parts page-compiler
	$(DUNE) describe workspace --root . --profile page --build-dir '$(PAGE_COMPILER)/dune' \
	    compiler/page > '$(PAGE_COMPILER)/packages.txt'
	$(RUBY) tools/archive/site_notices.rb $(SITE_LINKED) > '$(PAGE_PARTS)/notices.new'
	mv '$(PAGE_PARTS)/notices.new' '$(PAGE_PARTS)/notices.txt'

# The tables of the boards whose pins a page of the guide shows, as text.
BOARD_ENTRIES = $(abspath $(BUILD))/board-entries
ENTRIES_OF = pico pico_w pico2 microbit tdeck
board-entries: stage-smlmc
	$(CMAKE) --build '$(BUILD)/runtime/plain' --target $(ENTRIES_OF:%=board_entries_%)
	mkdir -p '$(BOARD_ENTRIES)'
	$(foreach board,$(ENTRIES_OF),'$(BUILD)/runtime/plain/test/board_entries_$(board)' \
	    > '$(BOARD_ENTRIES)/$(board).txt' &&) :

# The pins on a board's page and in its pictures against the board's table in C, and each
# line that the page has for a pin over that table.  Where a table in C changed, it says
# in which files what the page has to be is.
check-pins: page-node board-entries
	$(CMAKE) --build '$(BUILD)/runtime/plain' --target board_takes_pico board_takes_pico2 \
	    board_takes_microbit board_takes_tdeck
	ENTRIES='$(BOARD_ENTRIES)' SMLMC='$(abspath $(BUILD))/bin/smlmc' \
	    TAKES='$(BUILD)/runtime/plain/test' WORK='$(BUILD)/pins' '$(NODE)' --test web/test/pins.mjs

# The page as a directory of static files, which any host of such files can publish.
# What it says of the release follows from the runtime's version.
PAGE_SITE = $(abspath $(BUILD))/page-site
PAGE_VERSION = $(shell sed -n 's/^set(SMLM_RELEASE \(.*\))$$/\1/p' runtime/CMakeLists.txt)
web: page-notices board-entries
	'$(NODE)' web/build/site.ts '$(PAGE_VERSION)' '$(PAGE_PARTS)' '$(TYPESCRIPT)' '$(PAGE_MODULES)' \
	    '$(PAGE_COMPILER)/page_compiler.js' '$(PAGE_IMAGES)' '$(BOARD_ENTRIES)' \
	    '$(PAGE_SITE)-work' '$(PAGE_SITE)'

# The checks of the page, which make gate does not run: the page's own code, with the
# seeded faults that the site's build must refuse; the compiler's module against smlmc;
# and the board's module against the native build of the same board, under Node.
check-web: web check-page-compiler check-pins
	$(RUBY) tools/archive/test_site_notices.rb $(SITE_LINKED)
	'$(NODE)' '$(TYPESCRIPT)/lib/tsc.js' -p web/build
	$(CMAKE) --build '$(BUILD)/runtime/plain' --target $(PAGE_RUNNERS) page_forbidden
	SITE='$(PAGE_SITE)' SMLMC='$(abspath $(BUILD))/bin/smlmc' \
	    RUNNERS='$(abspath $(BUILD))/runtime/plain' WORK='$(PAGE_SITE)-check/conversation' \
	    '$(NODE)' --test web/test/conversation.mjs
	SITE='$(PAGE_SITE)' WORK='$(PAGE_SITE)-check/guide' '$(NODE)' --test web/test/guide.mjs
	SITE='$(PAGE_SITE)' SMLMC='$(abspath $(BUILD))/bin/smlmc' WORK='$(PAGE_SITE)-check/tutorials' \
	    '$(NODE)' --test web/test/tutorials.mjs
	SITE='$(PAGE_SITE)' WORK='$(PAGE_SITE)-check/editing' '$(NODE)' --test web/test/editing.mjs
	SITE='$(PAGE_SITE)' WORK='$(PAGE_SITE)-check/link' '$(NODE)' --test web/test/link.mjs
	SITE='$(PAGE_SITE)' WORK='$(PAGE_SITE)-check/keys_and_voice' '$(NODE)' --test web/test/keys_and_voice.mjs
	SITE='$(PAGE_SITE)' WORK='$(PAGE_SITE)-check/sound' '$(NODE)' --test web/test/sound.mjs
	SITE='$(PAGE_SITE)' TABLES='$(PAGE_PARTS)' TYPESCRIPT='$(TYPESCRIPT)' MODULES='$(PAGE_MODULES)' \
	    COMPILER='$(PAGE_COMPILER)/page_compiler.js' IMAGES='$(PAGE_IMAGES)' \
	    ENTRIES='$(BOARD_ENTRIES)' WORK='$(PAGE_SITE)-check/site' '$(NODE)' --test web/test/site.mjs
	SITE='$(PAGE_SITE)' PLAYWRIGHT='$(PLAYWRIGHT)' '$(NODE)' --test --test-force-exit web/test/browsers.mjs
	$(RUBY) runtime/ports/page/check_page.rb '$(abspath $(BUILD))/bin/smlmc' \
	    '$(BUILD)/runtime/plain' '$(abspath $(BUILD))/page-web' \
	    '$(NODE)' '$(BUILD)/runtime/page/ports/page'

# The RP2350's build of the port on its RISC-V cores, each a Hazard3: what check-rp2350
# builds and checks but for the tests on QEMU, which has no machine with this core's
# interrupt controller; check-riscv32 has the core's tests.  It needs what
# check-riscv32 does, and pico-sdk, TinyUSB and ARM_TOOLCHAIN too, the last for two
# headers of a C library alone.
RP_C_HEADERS = $(ARM_TOOLCHAIN)/lib/clang-runtimes/arm-none-eabi/include

build-rp2350-riscv: kinds-c app-images
	@test -f '$(RP_C_HEADERS)/assert.h' || { echo 'the RP2350 build: set ARM_TOOLCHAIN to the root of Arm Toolchain for Embedded 23.1.0' >&2; exit 2; }
	$(call build_rp,rp2350-riscv,RP2350,rp2350/toolchain_riscv.cmake,'-DSMLM_C_HEADERS=$(RP_C_HEADERS)' '-DSMLM_BUILTINS=$(LLVM_SOURCE)/compiler-rt/lib/builtins')

rp2350-riscv: build-rp2350-riscv
	$(CTEST) --test-dir '$(BUILD)/runtime/rp2350-riscv' --output-on-failure \
	    --no-tests=error --timeout 120

ifneq ($(wildcard $(LLVM_SOURCE)),)
check-rp2350-riscv: rp2350-riscv
	mkdir -p '$(BUILD)/not_run'
	: > '$(call suite_not_run,$@)'
else
check-rp2350-riscv: check-riscv32
	mkdir -p '$(BUILD)/not_run'
	cp '$(call suite_not_run,check-riscv32)' '$(call suite_not_run,$@)'
	@sed 's/^/$@: not run: /' '$(call suite_not_run,$@)'
endif

# The size report of the runtime: the bytes of each archive of the device builds
# that $(BUILD) holds, brought up to date first, by core and dispatch strategy,
# with a port that is not configured there named so (tools/size/archives.rb).
# CC is a clang with LLVM's tools beside it.
runtime-sizes:
	$(RUBY) tools/size/archives.rb "$$($(CC) -print-prog-name=llvm-size)" '$(BUILD)/runtime'

# The Alif DevKit's HP core build (runtime/ports/alif-hp): the runtime
# archive built for the Cortex-M55-HP by CC with toolchain.cmake, its
# scalar FPU of both precisions and no MVE instruction, under each of the
# three dispatch strategies, and the link check on each; the park image
# and the skeleton firmware, compiled with CMSIS-Core's headers from make
# fetch and linked into ITCM and DTCM, built only, never run here; and the
# check that the build reads no header from outside its named inputs, with
# its seed.  It takes the same ARM_TOOLCHAIN as check-qemu, so the gate
# runs it wherever that is present.
check-alif-hp: kinds-c app-images runtime-profile
	@test -n '$(ARM_TOOLCHAIN)' || { echo 'make check-alif-hp: set ARM_TOOLCHAIN to the root of Arm Toolchain for Embedded 23.1.0' >&2; exit 2; }
	@test -f '$(ARM_TOOLCHAIN)/$(ARM_MULTILIB)/lib/libclang_rt.builtins.a' || { echo 'make check-alif-hp: $(ARM_TOOLCHAIN) has no multilib armv8.1m.main_hard_fpdp_nomve_unaligned' >&2; exit 2; }
	@test -d '$(CMSIS)' || { echo 'make check-alif-hp: CMSIS-Core $(CMSIS_VERSION) has not been fetched into $(BUILD)/external: run make fetch BUILD=$(BUILD) first, the one step that uses the network' >&2; exit 2; }
	$(CMAKE) -S runtime -B '$(BUILD)/runtime/alif-hp' -G Ninja \
	    -DCMAKE_BUILD_TYPE=RelWithDebInfo -DSMLM_PORT=alif-hp \
	    '-DSMLM_APP_IMAGES=$(APP_IMAGES)' \
	    '-DSMLM_PROFILE=$(PROFILE)' \
	    '-DCMAKE_TOOLCHAIN_FILE=$(abspath runtime/ports/alif-hp/toolchain.cmake)' \
	    '-DSMLM_CMSIS=$(CMSIS)' \
	    '-DSMLM_ARM_RUNTIMES=$(ARM_TOOLCHAIN)/$(ARM_MULTILIB)' \
	    '-DSMLM_RUBY:STRING=$(RUBY)' '-DSMLM_KINDS=$(KINDS_C)'
	$(CMAKE) --build '$(BUILD)/runtime/alif-hp'
	$(CTEST) --test-dir '$(BUILD)/runtime/alif-hp' --output-on-failure \
	    --no-tests=error --timeout 120

# The pinned external inputs, each downloaded by make fetch, the one step
# that uses the network, and checked against its SHA-256 before it is
# unpacked into $(BUILD)/external (tools/fetch/fetch.rb).  Each unpacks
# into a directory named after its hash, which the tool insists on, so a
# changed pin is fetched anew.  The tool's own test, with its seeded
# faults, runs before each fetch and in check-rp2040, which the gate runs.
PICO_SDK_VERSION = 2.3.1
PICO_SDK_SHA256 = 38d315b7091985134721cd3bb6a9656f0ef8462ec8dc7b62d5886bc7a9d275a2
PICO_SDK = $(abspath $(BUILD))/external/pico-sdk-$(PICO_SDK_SHA256)
TINYUSB_COMMIT = 86ad6e56c1700e85f1c5678607a762cfe3aa2f47
TINYUSB_SHA256 = 9f43fd2a745e2543a42ac79b99774c24155e6ef1e0d2ae3cb16ed4ffacf5c517
TINYUSB = $(abspath $(BUILD))/external/tinyusb-$(TINYUSB_SHA256)
NRFX_VERSION = 4.7.1
NRFX_SHA256 = 5e86e28e1e24385b2b4d6c87ddaa5a0dc4a9891eef33328386d239beb1628c0e
NRFX = $(abspath $(BUILD))/external/nrfx-$(NRFX_SHA256)
CMSIS_VERSION = 6.4.0
CMSIS_SHA256 = 3f8ccae0c7f8ec2e1db2b671ddd1f5d97f5b42558ca7b15fff337c43d813fa02
CMSIS = $(abspath $(BUILD))/external/cmsis-$(CMSIS_SHA256)

PICOTOOL_VERSION = 2.3.1
PICOTOOL_SHA256 = 07946d294ab5c474b610660c53c5d94216e4ab13555de075ed521f98afc4f44c
PICOTOOL_SOURCE = $(abspath $(BUILD))/external/picotool-$(PICOTOOL_SHA256)
LIBUSB_VERSION = 1.0.30
LIBUSB_SHA256 = 2ae28adb0bb9558c86135c4e1c11b320b0805461e207a64a6e520a114094bf07
LIBUSB_SOURCE = $(abspath $(BUILD))/external/libusb-$(LIBUSB_SHA256)

fetch:
	$(RUBY) tools/fetch/test_fetch.rb
	$(RUBY) tools/fetch/fetch.rb \
	    'https://github.com/raspberrypi/pico-sdk/archive/refs/tags/$(PICO_SDK_VERSION).tar.gz' \
	    '$(PICO_SDK_SHA256)' '$(PICO_SDK)'
	$(RUBY) tools/fetch/fetch.rb \
	    'https://codeload.github.com/hathach/tinyusb/tar.gz/$(TINYUSB_COMMIT)' \
	    '$(TINYUSB_SHA256)' '$(TINYUSB)'
	$(RUBY) tools/fetch/fetch.rb \
	    'https://github.com/NordicSemiconductor/nrfx/archive/refs/tags/v$(NRFX_VERSION).tar.gz' \
	    '$(NRFX_SHA256)' '$(NRFX)'
	$(RUBY) tools/fetch/fetch.rb \
	    'https://github.com/ARM-software/CMSIS_6/archive/refs/tags/v$(CMSIS_VERSION).tar.gz' \
	    '$(CMSIS_SHA256)' '$(CMSIS)'

# The pinned inputs of the Zephyr builds (tools/zephyr/inputs.rb), beside
# the others: a step of its own, since no other target needs them.
fetch-zephyr:
	$(RUBY) tools/zephyr/inputs.rb arm '$(abspath $(BUILD))/external'

# The pinned inputs of the ESP32-S3's builds, another release of Zephyr with
# the vendor's compilers and emulator among them: a step of its own again.
fetch-esp32s3:
	$(RUBY) tools/fetch/test_fetch.rb
	$(RUBY) tools/zephyr/inputs.rb esp32s3 '$(abspath $(BUILD))/external'

# The sources of the programs that the archive carries and that are not ours: a step
# of its own, since nothing else needs them.
fetch-archive:
	$(RUBY) tools/fetch/test_fetch.rb
	$(RUBY) tools/fetch/fetch.rb \
	    'https://github.com/raspberrypi/picotool/archive/refs/tags/$(PICOTOOL_VERSION).tar.gz' \
	    '$(PICOTOOL_SHA256)' '$(PICOTOOL_SOURCE)'
	$(RUBY) tools/fetch/fetch.rb \
	    'https://github.com/libusb/libusb/archive/refs/tags/v$(LIBUSB_VERSION).tar.gz' \
	    '$(LIBUSB_SHA256)' '$(LIBUSB_SOURCE)'

# What makes a package for the Bangle.js 2: from its maker's source the key that the maker
# publishes for others' firmware, and the maker's own package, which shows that ours have
# the form that the watch takes.  A step of its own, since no other build needs them;
# nothing of either goes into the tree or into a package.
ESPRUINO_COMMIT = 1bc4ba13848e45c010261e36b713dac5d20d0b9c
ESPRUINO_SHA256 = 3918b5897fc51084e39cdf3e56ea6034c520358f00951281e0f90bfb3532eda7
ESPRUINO = $(abspath $(BUILD))/external/espruino-$(ESPRUINO_SHA256)
ESPRUINO_KEY = targets/nrf5x_dfu/dfu_private_key.pem
ESPRUINO_PACKAGE = espruino_2v29_banglejs2.zip
ESPRUINO_PACKAGE_SHA256 = 07e62b3c94e74cc644ff0c058fbd62dc6c9855d06ea89f29abdc6b9c7192a195
ESPRUINO_PACKAGES = $(abspath $(BUILD))/external/espruino-package-$(ESPRUINO_PACKAGE_SHA256)
fetch-banglejs2:
	$(RUBY) tools/fetch/test_fetch.rb
	$(RUBY) tools/fetch/fetch.rb \
	    'https://codeload.github.com/espruino/Espruino/tar.gz/$(ESPRUINO_COMMIT)' \
	    '$(ESPRUINO_SHA256)' '$(ESPRUINO)' 'Espruino-$(ESPRUINO_COMMIT)/$(ESPRUINO_KEY)'
	$(RUBY) tools/fetch/fetch.rb --packed 'https://www.espruino.com/binaries/$(ESPRUINO_PACKAGE)' \
	    '$(ESPRUINO_PACKAGE_SHA256)' '$(ESPRUINO_PACKAGES)'

# The source of the helper routines of the RISC-V build, from LLVM's release: a
# step of its own, since its archive is larger than all of make fetch's.
fetch-riscv32:
	$(RUBY) tools/fetch/test_fetch.rb
	$(RUBY) tools/fetch/fetch.rb \
	    'https://github.com/llvm/llvm-project/releases/download/llvmorg-$(LLVM_VERSION)/llvm-project-$(LLVM_VERSION).src.tar.xz' \
	    '$(LLVM_SHA256)' '$(LLVM_SOURCE)' \
	    'llvm-project-$(LLVM_VERSION).src/compiler-rt/lib/builtins' \
	    'llvm-project-$(LLVM_VERSION).src/compiler-rt/LICENSE.TXT'

# What the page's module takes from LLVM's source is of the same archive.  TypeScript
# checks the page's code and turns it into JavaScript, and nothing of it is in the site.
TYPESCRIPT_VERSION = 6.0.3
TYPESCRIPT_SHA256 = 33cd0ee1beaa8c9e9d15a9da836c62ddea4c34a42d7c2d349dbc80d94165d22a
TYPESCRIPT = $(abspath $(BUILD))/external/typescript-$(TYPESCRIPT_SHA256)
# Of the release of js_of_ocaml whose wasm_of_ocaml makes the page's compiler: the sources
# of the runtime that is linked into it, which the opam package does not install whole,
# for their notices; and of the release of zstd that the runtime has, the license.
JS_OF_OCAML_VERSION = 6.5.0
JS_OF_OCAML_SHA256 = 5b2afc8f7927a83fccaa82891e3b18f72a66a1058a4d5b90d184303fe45e3065
ZSTD_VERSION = 1.5.7
ZSTD_SHA256 = eb33e51f49a15e023950cd7825ca74a4a2b43db8354825ac24fc1b7ee09e6fa3
# Drives the page in browsers, in a test.
PLAYWRIGHT_VERSION = 1.65.2
PLAYWRIGHT_SHA256 = 7430e43aaff66666975cef27e2268c670d79ad35da50215e654d9cb7be53643e
PLAYWRIGHT = $(abspath $(BUILD))/external/playwright-core-$(PLAYWRIGHT_SHA256)
fetch-web: fetch-riscv32
	$(RUBY) tools/fetch/fetch.rb \
	    'https://registry.npmjs.org/typescript/-/typescript-$(TYPESCRIPT_VERSION).tgz' \
	    '$(TYPESCRIPT_SHA256)' '$(TYPESCRIPT)' package/lib package/LICENSE.txt package/package.json
	$(RUBY) tools/fetch/fetch.rb \
	    'https://github.com/ocsigen/js_of_ocaml/archive/refs/tags/$(JS_OF_OCAML_VERSION).tar.gz' \
	    '$(JS_OF_OCAML_SHA256)' '$(BUILD)/external/js_of_ocaml-$(JS_OF_OCAML_SHA256)' \
	    'js_of_ocaml-$(JS_OF_OCAML_VERSION)/runtime/wasm'
	$(RUBY) tools/fetch/fetch.rb \
	    'https://github.com/facebook/zstd/releases/download/v$(ZSTD_VERSION)/zstd-$(ZSTD_VERSION).tar.gz' \
	    '$(ZSTD_SHA256)' '$(BUILD)/external/zstd-$(ZSTD_SHA256)' \
	    'zstd-$(ZSTD_VERSION)/LICENSE' 'zstd-$(ZSTD_VERSION)/lib/zstd.h'
	$(RUBY) tools/fetch/fetch.rb \
	    'https://registry.npmjs.org/playwright-core/-/playwright-core-$(PLAYWRIGHT_VERSION).tgz' \
	    '$(PLAYWRIGHT_SHA256)' '$(PLAYWRIGHT)'

# The browsers that Playwright drives, each the build that its release names, by its own
# installer into its own directory of the user's.  On a Mac the system's own WebKit is used.
fetch-browsers: fetch-web
	'$(NODE)' '$(PLAYWRIGHT)/cli.js' install chromium-headless-shell firefox \
	    $(if $(filter Darwin,$(shell uname -s)),,webkit)

# Zephyr on the ESP32-S3 in the vendor's emulator: Zephyr's own greeting, built from
# those inputs (tools/zephyr/esp32s3.rb), and then the Zephyr port's cases, each in
# a firmware of its own, functional results alone (tools/board/zephyr_esp32s3_suite.rb).
ZEPHYR_ESP32S3_CASES = app fault clock wake post float $(ZEPHYR_SCRIPTS:%=script_%) \
	headroom seed_registers seed_helper seed_modes seed_thread seed_priority seed_idle \
	seed_window seed_alarm seed_post seed_headroom
# Those that say how deep the engine thread's stack went, which the bound has to hold.
ZEPHYR_ESP32S3_BOUNDED = app clock wake post float
ESP32S3_ARCHIVES = $(abspath $(BUILD))/runtime/esp32s3
.PHONY: zephyr-esp32s3-greeting zephyr-esp32s3-archives $(ZEPHYR_ESP32S3_CASES:%=zephyr-esp32s3-%)

zephyr-esp32s3: zephyr-esp32s3-greeting esp32s3-rom esp32s3-rom-ready tdeck-rom $(ZEPHYR_ESP32S3_CASES:%=zephyr-esp32s3-%) board-host-smlm
	$(RUBY) tools/board/zephyr_esp32s3_suite.rb --external '$(abspath $(BUILD))/external' \
	    --firmware '$(BUILD)/zephyr-esp32s3' --logs '$(BUILD)/zephyr-esp32s3/logs' \
	    --smlm '$(abspath $(BUILD))/runtime/board-host/smlm' --cases '$(ZEPHYR_ESP32S3_CASES)'

# smlm's load and stop against the loader in the chip's ROM, in that emulator
# (tools/board/esp32s3_rom_suite.rb).
.PHONY: esp32s3-rom
esp32s3-rom: board-host-smlm
	$(CMAKE) --build '$(BUILD)/runtime/board-host' --target rom_in_emulator
	$(RUBY) tools/board/esp32s3_rom_suite.rb --external '$(abspath $(BUILD))/external' \
	    --program '$(abspath $(BUILD))/runtime/board-host/rom_in_emulator' \
	    --logs '$(BUILD)/zephyr-esp32s3/logs'

# The same with the ready-made firmware in that flash, which says what became of the
# program that smlm loaded.
.PHONY: esp32s3-rom-ready
esp32s3-rom-ready: esp32s3-rom zephyr-esp32s3-ready app-images
	$(RUBY) tools/board/esp32s3_rom_suite.rb --external '$(abspath $(BUILD))/external' \
	    --program '$(abspath $(BUILD))/runtime/board-host/rom_in_emulator' \
	    --logs '$(BUILD)/zephyr-esp32s3/logs' --firmware '$(abspath $(BUILD))/zephyr-esp32s3' \
	    --images '$(dir $(APP_IMAGES))'

zephyr-esp32s3-greeting:
	$(RUBY) tools/zephyr/esp32s3.rb --external '$(abspath $(BUILD))/external' \
	    --out '$(abspath $(BUILD))/zephyr-esp32s3/hello_world'

zephyr-esp32s3-archives: configure-esp32s3
	$(CMAKE) --build '$(BUILD)/runtime/esp32s3' --target smlmicro smlm_run_lines \
	    smlm_trace_readers smlmicro_stack_ir $(ZEPHYR_ESP32S3_CASES:%=smlm_zephyr_%)

$(ZEPHYR_ESP32S3_CASES:%=zephyr-esp32s3-%): zephyr-esp32s3-%: zephyr-esp32s3-archives
	$(RUBY) tools/zephyr/build.rb --inputs esp32s3 --external '$(abspath $(BUILD))/external' \
	    --board esp32s3_devkitc/esp32s3/procpu/qemu --app runtime/ports/zephyr/firmware \
	    --module runtime/ports/zephyr --out '$(abspath $(BUILD))/zephyr-esp32s3/zephyr_$*' \
	    -- '-DSMLMICRO_ARCHIVES=$(subst $(space),;,$(patsubst %,$(ESP32S3_ARCHIVES)/%.a,ports/esp32s3/libsmlm_zephyr_$* libsmlm_run_lines libsmlm_trace_readers libsmlmicro))' \
	    $(ZEPHYR_SEED) $(ZEPHYR_ARENA)
	$(if $(filter $(ZEPHYR_ESP32S3_BOUNDED),$*),$(call esp32s3_stack,$(BUILD)/zephyr-esp32s3/zephyr_$*))
zephyr-esp32s3-app: ZEPHYR_ARENA = -DCONFIG_SMLMICRO_ARENA_BYTES=131072

# The bound of the engine thread's stack in the firmware $(1), beside it as $(1).elf.stack,
# with the options $(2).
esp32s3_stack = $(RUBY) runtime/ports/zephyr/thread_stack.rb \
	--objdump '$(ESP32S3_OBJDUMP)' \
	--mcpu esp32s3 --code .text,.iram0.text \
	--rom '$(ESP32S3_ROM),0x40000000' \
	--targets runtime/ports/arm-m/stack_targets.txt \
	--targets runtime/ports/zephyr/stack_targets.txt \
	--targets runtime/ports/zephyr/stack_targets_esp32s3.txt $(2) \
	--report '$(1).elf.stack' '$(1).elf' \
	$$(find '$(ESP32S3_ARCHIVES)' -path '*/smlmicro_stack_ir.dir/*' -name '*.o*')

# The ready-made firmware for the chip's emulated board, as $(BUILD)/zephyr-esp32s3/ready_rom.elf
# with the boot image in ready_rom/zephyr/zephyr.bin, held to its stack's bound and to what
# may change flash; those with an answer of the chip's that the emulator does not give; and
# the seeds: a flash of any size taken for one that has the slot, and a feed of the
# watchdog that does not look at the engine's stack.
ESP32S3_READY_ARCHIVES = ready_rom ready_rom_any_flash tdeck
ESP32S3_READY = ready_rom ready_rom_any_flash ready_rom_small_flash ready_rom_own_watchdog \
	ready_rom_deep ready_rom_unseen
.PHONY: zephyr-esp32s3-ready zephyr-esp32s3-ready-archives zephyr-esp32s3-ready-refused \
	$(ESP32S3_READY:%=zephyr-esp32s3-%)
zephyr-esp32s3-ready: $(ESP32S3_READY:%=zephyr-esp32s3-%) zephyr-esp32s3-ready-refused
	$(call esp32s3_stack,$(BUILD)/zephyr-esp32s3/ready_rom,--targets runtime/ports/zephyr/stack_targets_ready_rom.txt)
	$(call esp32s3_code,$(BUILD)/zephyr-esp32s3/ready_rom)
	$(call esp32s3_code,$(BUILD)/zephyr-esp32s3/ready_rom_deep) 2>&1 | \
	    grep "smlm_seed_erases reaches flash code by the ROM's esp_rom_spiflash_erase_sector"

# The T-Deck's: the firmware; the same in the emulator, where its console is a UART; and
# three that fail twenty seconds after a start, for the watchdog's test on the board.
TDECK_FAILS = tdeck_busy tdeck_masked tdeck_halted
TDECK = tdeck $(TDECK_FAILS) tdeck_emulated
# The radio's, whose controller is not Zephyr's own, and what it adds of the vendor's code.
TDECK_CODE = --list runtime/ports/zephyr/radio_code_esp32s3.txt
TDECK_CONF = $(subst $(space),;,$(addprefix $(abspath runtime/ports/zephyr/firmware)/,bluetooth.conf messages.conf vendor_controller.conf))
.PHONY: zephyr-tdeck firmware-esp32s3 firmware-esp32s3-watchdog-test tdeck-rom $(TDECK:%=zephyr-esp32s3-%)
zephyr-tdeck: firmware-esp32s3 firmware-esp32s3-watchdog-test zephyr-esp32s3-tdeck_emulated

# The files that install the ready-made firmware on the boards with the chip, read back
# before each gets its name.
firmware-esp32s3: zephyr-esp32s3-tdeck
	$(call esp32s3_stack,$(BUILD)/zephyr-esp32s3/tdeck,--targets runtime/ports/zephyr/stack_targets_tdeck.txt --targets runtime/ports/zephyr/stack_targets_speaker.txt --targets runtime/ports/zephyr/stack_targets_microphone.txt --targets runtime/ports/zephyr/stack_targets_bluetooth.txt --targets runtime/ports/zephyr/stack_targets_messages.txt)
	$(call esp32s3_code,$(BUILD)/zephyr-esp32s3/tdeck,$(TDECK_CODE))
	$(call esp32s3_files,tdeck)

# The T-Deck's three that fail, in a directory of their own: no archive has them.
firmware-esp32s3-watchdog-test: $(TDECK_FAILS:%=zephyr-esp32s3-%)
	$(call esp32s3_code,$(BUILD)/zephyr-esp32s3/tdeck_busy,$(TDECK_CODE))
	$(call esp32s3_code,$(BUILD)/zephyr-esp32s3/tdeck_masked,$(TDECK_CODE))
	$(call esp32s3_code,$(BUILD)/zephyr-esp32s3/tdeck_halted,$(TDECK_CODE))
	$(call esp32s3_files,$(TDECK_FAILS))

esp32s3_files = $(RUBY) tools/board/firmware_flash.rb --slot '$(ESP32S3_ARCHIVES)/gen/c/smlm_slot.h' \
	--from '$(BUILD)/zephyr-esp32s3' --out '$(BUILD)/$@' $(1)

# What the emulator shows of the T-Deck's (tools/board/esp32s3_rom_suite.rb).
tdeck-rom: board-host-smlm zephyr-tdeck app-images
	$(CMAKE) --build '$(BUILD)/runtime/board-host' --target rom_in_emulator
	$(RUBY) tools/board/esp32s3_rom_suite.rb --external '$(abspath $(BUILD))/external' \
	    --program '$(abspath $(BUILD))/runtime/board-host/rom_in_emulator' \
	    --logs '$(BUILD)/zephyr-esp32s3/logs' --firmware '$(abspath $(BUILD))/zephyr-esp32s3' \
	    --images '$(dir $(APP_IMAGES))' --tdeck '$(BUILD)/firmware-esp32s3'

zephyr-esp32s3-ready-archives: configure-esp32s3
	$(CMAKE) --build '$(BUILD)/runtime/esp32s3' --target smlmicro smlm_kinds smlm_slot \
	    smlm_run_lines smlmicro_stack_ir $(ESP32S3_READY_ARCHIVES:%=smlm_zephyr_%)

# The firmware $(1), with the engine's archive $(2), for the board ESP32S3_BOARD.
ESP32S3_BOARD = esp32s3_devkitc/esp32s3/procpu/qemu
$(TDECK:%=zephyr-esp32s3-%): ESP32S3_BOARD = tdeck/esp32s3/procpu
esp32s3_ready = $(RUBY) tools/zephyr/build.rb --inputs esp32s3 --external '$(abspath $(BUILD))/external' \
	--board '$(ESP32S3_BOARD)' --app runtime/ports/zephyr/firmware/ready \
	--module runtime/ports/zephyr --out '$(abspath $(BUILD))/zephyr-esp32s3/$(1)' \
	-- '-DSMLMICRO_ARCHIVES=$(subst $(space),;,$(patsubst %,$(ESP32S3_ARCHIVES)/%.a,ports/esp32s3/libsmlm_zephyr_$(2) libsmlm_kinds libsmlm_slot libsmlm_run_lines libsmlmicro))' \
	'-DSMLMICRO_SLOT_INCLUDE=$(ESP32S3_ARCHIVES)/gen/c'

$(ESP32S3_READY:%=zephyr-esp32s3-%): zephyr-esp32s3-%: zephyr-esp32s3-ready-archives
	$(call esp32s3_ready,$*,$(or $(filter $*,$(ESP32S3_READY_ARCHIVES)),ready_rom)) $(READY_SEED)
$(TDECK:%=zephyr-esp32s3-%): zephyr-esp32s3-%: zephyr-esp32s3-ready-archives
	$(call esp32s3_ready,$*,tdeck) '-DEXTRA_CONF_FILE=$(TDECK_CONF)' $(READY_SEED)
zephyr-esp32s3-tdeck_emulated: READY_SEED = -DEXTRA_DTC_OVERLAY_FILE=xtensa/uart_console.overlay
zephyr-esp32s3-tdeck_busy: READY_SEED = -DSMLM_READY_SEED=busy
zephyr-esp32s3-tdeck_masked: READY_SEED = -DSMLM_READY_SEED=masked
zephyr-esp32s3-tdeck_halted: READY_SEED = -DSMLM_READY_SEED=halted
zephyr-esp32s3-ready_rom_any_flash zephyr-esp32s3-ready_rom_small_flash: READY_SEED = -DSMLM_READY_SEED=small_flash
zephyr-esp32s3-ready_rom_own_watchdog: READY_SEED = -DSMLM_READY_SEED=own_watchdog
zephyr-esp32s3-ready_rom_deep: READY_SEED = -DSMLM_READY_SEED=deep
zephyr-esp32s3-ready_rom_unseen: READY_SEED = -DSMLM_READY_SEED=deep -DSMLMICRO_SEED_FEEDS_UNSEEN=ON

# Options that the chip's firmware excludes, turned on: each ends the build and is named.
# Encrypted flash needs another kind of boot image and another unit of writing to be on.
ESP32S3_TURNED = PM FLASH ESP_FLASH_ENCRYPTION
.PHONY: $(ESP32S3_TURNED:%=zephyr-esp32s3-turned-%)
zephyr-esp32s3-ready-refused: $(ESP32S3_TURNED:%=zephyr-esp32s3-turned-%)
zephyr-esp32s3-turned-ESP_FLASH_ENCRYPTION: READY_SEED = -DCONFIG_BOOTLOADER_MCUBOOT=y \
	-DEXTRA_DTC_OVERLAY_FILE=xtensa/encrypted_flash.overlay
$(ESP32S3_TURNED:%=zephyr-esp32s3-turned-%): zephyr-esp32s3-turned-%: zephyr-esp32s3-ready-archives
	$(call esp32s3_ready,turned_$*,ready_rom) -DCONFIG_$*=y $(READY_SEED) 2>&1 | \
	    grep 'SML/M needs CONFIG_$* off on the ESP32-S3'

# What the ready-made firmware $(1) may change, by the places of the generated header.
esp32s3_code = $(RUBY) runtime/ports/zephyr/esp32s3_code.rb \
	--objdump '$(ESP32S3_OBJDUMP)' --objcopy '$(ESP32S3_OBJDUMP:%objdump=%objcopy)' \
	--list runtime/ports/zephyr/start_code_esp32s3.txt $(2) \
	--header '$(ESP32S3_ARCHIVES)/gen/c/smlm_slot.h' \
	--image '$(1)/zephyr/zephyr.bin' '$(1).elf'

# The builds for the ESP32-S3 as suites of the gate, on a host that fetched their
# inputs: without them, as where the vendor has no build for the host, a suite
# says that it did not run and why, and make gate's summary repeats it.
ESP32S3_SUITES = check-esp32s3 check-zephyr-esp32s3
suite_not_run = $(BUILD)/not_run/$(1)

$(ESP32S3_SUITES): check-%:
	mkdir -p '$(BUILD)/not_run'
	$(RUBY) tools/zephyr/inputs.rb --absent esp32s3 '$(abspath $(BUILD))/external' > '$(call suite_not_run,$@)'
	@if test -s '$(call suite_not_run,$@)'; then \
	    sed 's/^/$@: not run: /' '$(call suite_not_run,$@)'; \
	else $(MAKE) $*; fi

# One Zephyr application, by default Zephyr's own greeting, built from
# those inputs into $(BUILD)/zephyr, offline (tools/zephyr/build.rb).
ZEPHYR_BOARD ?= nrf54l15dk/nrf54l15/cpuapp
ZEPHYR_APP ?= zephyr:samples/hello_world
ZEPHYR_BUILD = $(RUBY) tools/zephyr/build.rb --external '$(abspath $(BUILD))/external' \
	--board '$(ZEPHYR_BOARD)'

zephyr-app:
	$(ZEPHYR_BUILD) --app '$(ZEPHYR_APP)' \
	    --out '$(abspath $(BUILD))/zephyr/$(notdir $(ZEPHYR_APP))'

# The Zephyr port's test firmware for the nRF54L15 (runtime/ports/zephyr), one
# for each case, as $(BUILD)/zephyr/zephyr_<case>.elf for the board's runner:
# the archives of the bare-metal port's build, linked by Zephyr's.
zephyr-nrf54l15: $(ZEPHYR_CASES:%=zephyr-nrf54l15-%) zephyr-nrf54l15-refused \
    zephyr-nrf54l15-unnamed zephyr-nrf54l15-flash zephyr-nrf54l15-writers \
    zephyr-nrf54l15-bluetooth \
    zephyr-nrf54l15-ready

zephyr-nrf54l15-archives: configure-nrf54l15
	$(CMAKE) --build '$(BUILD)/runtime/nrf54l15' --target smlmicro \
	    smlm_run_lines smlm_trace_readers $(ZEPHYR_CASES:%=smlm_zephyr_%) \
	    smlmicro_stack_ir

# The firmware of case $(1), named zephyr_$(2).
zephyr_firmware = $(ZEPHYR_BUILD) --app runtime/ports/zephyr/firmware \
	--module runtime/ports/zephyr --out '$(abspath $(BUILD))/zephyr/zephyr_$(2)' \
	-- '-DSMLMICRO_ARCHIVES=$(subst $(space),;,$(foreach archive,ports/nrf54l15/libsmlm_zephyr_$(1) libsmlm_run_lines libsmlm_trace_readers $(if $(filter $(ZEPHYR_BLUETOOTH) $(ZEPHYR_DEVICES),$(1)),libsmlm_kinds) libsmlmicro,$(abspath $(BUILD))/runtime/nrf54l15/$(archive).a))'

$(ZEPHYR_CASES:%=zephyr-nrf54l15-%): zephyr-nrf54l15-%: zephyr-nrf54l15-archives
	$(call zephyr_firmware,$*,$*) $(ZEPHYR_SEED) $(ZEPHYR_ARENA) $(ZEPHYR_CONF)
	$(if $(filter app float lights pins analog temperature radio_app radio_float radio_lights radio_pins radio_analog radio_temperature,$*),$(call zephyr_stack,$*))

# The firmware of the lights, of the pins, of the analog input and of the temperature has
# the drivers of the board's table beside the rest, the radio's has Zephyr's Bluetooth, and
# that of what programs advertise has the radio driver over it.
ZEPHYR_CONFS = $(strip $(if $(filter $(ZEPHYR_BLUETOOTH) $(ZEPHYR_DEVICES),$*),table.conf) \
    $(if $(filter $(ZEPHYR_BLUETOOTH),$*),bluetooth.conf controller.conf bluetooth_checked.conf) \
    $(if $(filter radio_%,$*),radio.conf))
ZEPHYR_CONF = $(if $(ZEPHYR_CONFS),'-DEXTRA_CONF_FILE=$(subst $(space),;,$(ZEPHYR_CONFS))')

# What a case's firmware has in place of the port's.
ZEPHYR_SEED = $(patsubst seed_%,-DSMLM_SEED=%,$(filter seed_%,$*))
zephyr-nrf54l15-seed_unprotected_loop_store zephyr-nrf54l15-seed_unprotected_data_run: \
    ZEPHYR_SEED = -DSMLM_SEED=unprotected
zephyr-nrf54l15-starts: ZEPHYR_SEED = -DSMLM_COUNTS_STARTS=ON
zephyr-nrf54l15-starts_once: ZEPHYR_SEED = -DSMLM_COUNTS_STARTS=ON -DSMLM_STARTS_ONCE=ON
zephyr-nrf54l15-advertises_closes_at_once: ZEPHYR_SEED = -DSMLMICRO_SEED_CLOSES_AT_ONCE=ON
zephyr-nrf54l15-radio_seed_lock: ZEPHYR_SEED = -DSMLM_SEED=lock
zephyr-nrf54l15-radio_seed_hold: ZEPHYR_SEED = -DSMLM_SEED=hold

zephyr-nrf54l15-radio_seed_settings: \
    ZEPHYR_CONF += -DEXTRA_DTC_OVERLAY_FILE=seed_settings.overlay

# The bound of the engine thread's stack in the firmware zephyr_$(1), beside
# it as zephyr_$(1).elf.stack; one above the stack's size fails.  The archive
# named is the library whose routines share code.
ZEPHYR_GCC = $(wildcard $(abspath $(BUILD))/external/arm-gnu-toolchain-*)
zephyr_stack = $(call thread_stack,$(BUILD)/zephyr/zephyr_$(1),cortex-m33,v8-m.main+fp/hard,nrf54l15,--targets runtime/ports/zephyr/stack_targets_uarte.txt)
# The same of the firmware $(1) for the core $(2), whose libgcc.a is in $(3),
# with the runtime of the build $(4), and what else the check is given.
thread_stack = $(RUBY) runtime/ports/zephyr/thread_stack.rb \
	--objdump '$(dir $(CC))llvm-objdump' --nm '$(dir $(CC))llvm-nm' \
	--mcpu $(2) --code text,.ramfunc \
	--archive '$(wildcard $(ZEPHYR_GCC)/lib/gcc/arm-none-eabi/*/thumb/$(3)/libgcc.a)' \
	--targets runtime/ports/arm-m/stack_targets.txt \
	--targets runtime/ports/zephyr/stack_targets.txt $(5) \
	--report '$(1).elf.stack' '$(1).elf' \
	$$(find '$(BUILD)/runtime/$(4)' -path '*/$(or $(6),smlmicro)_stack_ir.dir/*' -name '*.o*')

# Where the RAM of the ready-made firmware $(1) goes, printed and written beside it as
# $(1).elf.memory, and held to the list of what each driver of the board $(2) keeps there,
# with the headers of the build $(3).
memory_figures = $(RUBY) runtime/ports/readymade/memory_figures.rb \
	--cc '$(CC)' --qemu qemu-system-arm --include '$(KINDS_C)' \
	--include '$(BUILD)/runtime/$(3)/gen/c' --arena smlm_zephyr_arena_bytes \
	--board smlm_board --list runtime/ports/zephyr/driver_data/$(2).txt \
	--report '$(1).elf.memory' '$(1).elf' '$(1)/zephyr/zephyr.map'

# The cycles of the tuning programs under Zephyr, without the radio and beside
# it, from the build of nrf54l15-programs: a firmware for the board's runner alone (tools/board/
# nrf54l15.rb), to hold beside nrf54l15_programs_goto of the same build.
zephyr-nrf54l15-programs: nrf54l15-programs
	$(CMAKE) --build '$(BUILD)/runtime/nrf54l15-programs' --target smlmicro \
	    smlm_run_lines smlm_trace_readers smlm_zephyr_programs \
	    smlm_zephyr_radio_programs
	$(subst /runtime/nrf54l15/,/runtime/nrf54l15-programs/,$(call zephyr_firmware,programs,programs)) \
	    -DCONFIG_SMLMICRO_ARENA_BYTES=4096
	$(subst /runtime/nrf54l15/,/runtime/nrf54l15-programs/,$(call zephyr_firmware,radio_programs,radio_programs)) \
	    -DCONFIG_SMLMICRO_ARENA_BYTES=4096 -DEXTRA_CONF_FILE=radio.conf \
	    -DEXTRA_DTC_OVERLAY_FILE=programs.overlay

# Most of an hour of sleeps beside the radio, with the board's workaround and
# without: firmwares for the board's runner alone, with its longest deadline.
zephyr-nrf54l15-hours: zephyr-nrf54l15-archives
	$(CMAKE) --build '$(BUILD)/runtime/nrf54l15' --target \
	    smlm_zephyr_radio_sleep smlm_zephyr_radio_seed_domain
	$(call zephyr_firmware,radio_sleep,radio_sleep) -DEXTRA_CONF_FILE=radio.conf
	$(call zephyr_firmware,radio_seed_domain,radio_seed_domain) \
	    -DEXTRA_CONF_FILE=radio.conf -DSMLM_SEED=domain

# Room for the largest of the shared test's compiled programs.
zephyr-nrf54l15-app zephyr-nrf54l15-radio_app: ZEPHYR_ARENA = -DCONFIG_SMLMICRO_ARENA_BYTES=131072

# The seed of the port's check of its options: with the stack's limit turned
# off the build fails and names the option.
zephyr-nrf54l15-refused: zephyr-nrf54l15-archives
	$(call zephyr_firmware,fault,refused) -DCONFIG_HW_STACK_PROTECTION=n 2>&1 | \
	    grep 'SML/M needs CONFIG_HW_STACK_PROTECTION,'

# The radio's configuration, as the firmware that advertises has it: what Zephyr's own
# services hold, with a seed that adds one more, and options that the port states turned
# the other way, each of which fails the build and is named.
ZEPHYR_TURNED = SMP SETTINGS DEVICE_NAME_GATT_WRITABLE DEVICE_APPEARANCE_GATT_WRITABLE \
	OBSERVER CENTRAL GATT_CACHING GATT_SERVICE_CHANGED DEVICE_NAME_DYNAMIC
.PHONY: zephyr-nrf54l15-bluetooth $(ZEPHYR_TURNED:%=zephyr-nrf54l15-turned-%)
zephyr-nrf54l15-bluetooth: zephyr-nrf54l15-advertises $(ZEPHYR_TURNED:%=zephyr-nrf54l15-turned-%)
	$(RUBY) runtime/ports/zephyr/own_services.rb '$(BUILD)/zephyr/zephyr_advertises.elf'
	$(call zephyr_firmware,advertises,another_service) '-DEXTRA_CONF_FILE=table.conf;bluetooth.conf;controller.conf' \
	    -DCONFIG_BT_DIS=y
	$(RUBY) runtime/ports/zephyr/own_services.rb '$(BUILD)/zephyr/zephyr_another_service.elf' 2>&1 | \
	    grep 'service 180A is not kept from an image'
turned_SMP = -DCONFIG_BT_SMP=y
turned_SETTINGS = -DCONFIG_BT_SETTINGS=y -DCONFIG_SETTINGS=y -DCONFIG_SETTINGS_NONE=y
turned_DEVICE_NAME_GATT_WRITABLE = -DCONFIG_BT_DEVICE_NAME_GATT_WRITABLE=y
turned_DEVICE_APPEARANCE_GATT_WRITABLE = -DCONFIG_BT_DEVICE_APPEARANCE_DYNAMIC=y \
	-DCONFIG_BT_DEVICE_APPEARANCE_GATT_WRITABLE=y
turned_OBSERVER = -DCONFIG_BT_OBSERVER=y
turned_CENTRAL = -DCONFIG_BT_CENTRAL=y
turned_GATT_CACHING = -DCONFIG_BT_GATT_CACHING=n
turned_GATT_SERVICE_CHANGED = -DCONFIG_BT_GATT_SERVICE_CHANGED=n -DCONFIG_BT_GATT_DYNAMIC_DB=n \
	-DCONFIG_BT_GATT_CACHING=n
turned_DEVICE_NAME_DYNAMIC = -DCONFIG_BT_DEVICE_NAME_DYNAMIC=n
$(ZEPHYR_TURNED:%=zephyr-nrf54l15-turned-%): zephyr-nrf54l15-turned-%: zephyr-nrf54l15-archives
	$(call zephyr_firmware,advertises,turned_$*) '-DEXTRA_CONF_FILE=table.conf;bluetooth.conf;controller.conf' \
	    $(turned_$*) 2>&1 | grep "SML/M's Bluetooth .* CONFIG_BT_$*,"

# The ready-made firmware of the nRF54L15-PDK, as $(BUILD)/zephyr/nrf54l15_ready.hex,
# with the header's unit of the app slot empty; and beside it one whose loop hangs, one
# whose processor faults and one that the radio's controller stops, for the board alone.
# The check of the file states the range itself, so a devicetree that moved the firmware is
# refused.
#
# FIRMWARE_WAY is a ready-made firmware of one of Nordic's boards that fails a second after its
# start, in the way of firmware/ready/arm/seed_fails.c that is the last word of its name.
# zephyr-ready-fails builds those that the boards' cases want.
#
# The two options of READY_TURNED on fail the build, and are named.
NRF54L15_FAILS = $(addprefix nrf54l15_ready_,busy halted asserts)
NRF54L15_READY = nrf54l15_ready $(NRF54L15_FAILS)
ready_seed = -DSMLM_READY_SEED=$(lastword $(subst _, ,$(1)))
READY_TURNED = ASSERT_DEBUG ASSERT_OVERHEAD_START
.PHONY: zephyr-ready-fails zephyr-nrf54l15-ready zephyr-nrf54l15-ready-archives \
	$(NRF54L15_READY:%=zephyr-%) $(READY_TURNED:%=zephyr-ready-turned-%)
zephyr-nrf54l15-ready: $(NRF54L15_READY:%=zephyr-%) $(READY_TURNED:%=zephyr-ready-turned-%)
	$(RUBY) runtime/ports/zephyr/own_services.rb '$(BUILD)/zephyr/nrf54l15_ready.elf'
	$(call thread_stack,$(BUILD)/zephyr/nrf54l15_ready,cortex-m33,v8-m.main+fp/hard,nrf54l15,--targets runtime/ports/zephyr/stack_targets_ready_uart.txt --targets runtime/ports/zephyr/stack_targets_flash_rram.txt --targets runtime/ports/zephyr/stack_targets_bluetooth.txt --targets runtime/ports/zephyr/stack_targets_messages.txt)
	$(call memory_figures,$(BUILD)/zephyr/nrf54l15_ready,nrf54l15,nrf54l15)

zephyr-nrf54l15-ready-archives: configure-nrf54l15
	$(CMAKE) --build '$(BUILD)/runtime/nrf54l15' --target smlmicro smlm_kinds smlm_slot \
	    smlm_run_lines smlm_zephyr_ready smlmicro_stack_ir

# What the firmwares of Bluetooth are built with, messages between boards included, and the
# files of $(1) behind them.
ZEPHYR_MESSAGES_CONF = $(subst $(space),;,$(addprefix $(abspath runtime/ports/zephyr/firmware)/,bluetooth.conf controller.conf messages.conf controller_messages.conf $(1)))
nrf54l15_ready_build = $(ZEPHYR_BUILD) --app runtime/ports/zephyr/firmware/ready --module runtime/ports/zephyr \
	    --out '$(abspath $(BUILD))/zephyr/$(1)' -- \
	    '-DSMLMICRO_ARCHIVES=$(subst $(space),;,$(foreach archive,ports/nrf54l15/libsmlm_zephyr_ready libsmlm_kinds libsmlm_slot libsmlm_run_lines libsmlmicro,$(abspath $(BUILD))/runtime/nrf54l15/$(archive).a))' \
	    '-DSMLMICRO_SLOT_INCLUDE=$(abspath $(BUILD))/runtime/nrf54l15/gen/c' \
	    '-DEXTRA_CONF_FILE=$(call ZEPHYR_MESSAGES_CONF)'
$(READY_TURNED:%=zephyr-ready-turned-%): zephyr-ready-turned-%: zephyr-nrf54l15-ready-archives
	$(call nrf54l15_ready_build,ready_turned_$*) -DCONFIG_BT_CTLR_$*=y 2>&1 | \
	    grep "SML/M's Bluetooth .* CONFIG_BT_CTLR_$*,"
$(NRF54L15_READY:%=zephyr-%): zephyr-%: zephyr-nrf54l15-ready-archives
	rm -f '$(BUILD)/zephyr/$*.hex'
	$(call nrf54l15_ready_build,$*) $(if $(filter $(NRF54L15_FAILS),$*),$(call ready_seed,$*))
	$(RUBY) runtime/ports/zephyr/slot_writer.rb '$(BUILD)/zephyr/$*.elf'
	$(RUBY) tools/zephyr/empty_slot.rb NRF54L15 '$(BUILD)/runtime/nrf54l15/gen/c/smlm_slot.h' \
	    '$(BUILD)/zephyr/$*/zephyr/zephyr.hex' '$(BUILD)/zephyr/$*/installs.hex'
	$(RUBY) tools/zephyr/hex_range.rb 0 0xC3000 '$(BUILD)/zephyr/$*/installs.hex'
	cp -f '$(BUILD)/zephyr/$*/installs.hex' '$(BUILD)/zephyr/$*.hex'

# The seeds of the three ranges of flash, none of which links: a firmware that
# goes on into the range of a loaded program, an image placed in the storage, and
# a loaded program's range declared over the storage.  The last is refused as one
# of many files compiled at once, so its line is looked for in the whole log.
zephyr-nrf54l15-flash: zephyr-nrf54l15-archives
	$(call zephyr_firmware,fault,reach) -DSMLM_SEED=reach 2>&1 | \
	    grep 'region .FLASH. overflowed'
	$(call zephyr_firmware,fault,storage) -DSMLM_SEED=storage 2>&1 | \
	    grep 'smlm_seed_storage. .*not within region .FLASH.'
	if $(call zephyr_firmware,fault,overlap) \
	    -DEXTRA_DTC_OVERLAY_FILE=seed_overlap.overlay > /dev/null 2>&1; then exit 1; fi; \
	    grep 'SML/M: a loaded program.*range shares flash with the storage' '$(BUILD)/zephyr/zephyr_overlap.log'

# The seed of the one writer of flash: a firmware in which Zephyr stores settings.
zephyr-nrf54l15-writers: zephyr-nrf54l15-radio_app
	$(RUBY) runtime/ports/zephyr/slot_writer.rb '$(BUILD)/zephyr/zephyr_radio_app.elf' 2>&1 | \
	    grep 'settings_backend_init refers to flash_area_open'

# The seed of the stack's bound: without the line that names a function of the
# port among its caller's targets, no bound is given.
zephyr-nrf54l15-unnamed: zephyr-nrf54l15-app
	sed 's/ port_now / gone /' runtime/ports/arm-m/stack_targets.txt \
	    > '$(BUILD)/zephyr/unnamed_targets.txt'
	$(subst zephyr_app.elf.stack,unnamed.stack,$(subst runtime/ports/arm-m/stack_targets.txt,'$(BUILD)/zephyr/unnamed_targets.txt',$(call zephyr_stack,app))) 2>&1 | \
	    grep 'undeclared_target: the address of port_now '

# The long runs, in the runtime's fuzzing build (SMLM_FUZZER, which needs CC
# set to a clang with libFuzzer): each fuzz target under libFuzzer
# for SOAK_TIME seconds, then test_schedules over SOAK_SEEDS seeds, both from
# SOAK_SEED, or a random seed when it is empty (runtime/test/soak.rb).  First
# the C of SOAK_KINDS random declarations of kinds, from SOAK_SEED or from 1,
# written and compiled, and the fuzz targets of smlmc's readers, each a hundred
# times as long as in the tests (compiler/test/fuzz_target.mli), from the same seed.
SOAK_TIME ?= 600
SOAK_SEEDS ?= 100000
SOAK_SEED ?=
SOAK_KINDS ?= 5000
SMLMC_FUZZ = fuzz_syntax fuzz_code fuzz_kind fuzz_sound

soak: kinds-c stage-smlmc
	RUBY='$(RUBY)' $(DUNE) build --root . \
	  --build-dir '$(abspath $(BUILD))/compiler' compiler/test/kind_samples.exe \
	  $(SMLMC_FUZZ:%=compiler/test/%.exe)
	mkdir -p '$(BUILD)/soak/smlmc'
	for target in $(SMLMC_FUZZ); do \
	    QCHECK_LONG=1 SOAK_SEED='$(or $(SOAK_SEED),1)' \
	        "$(abspath $(BUILD))/compiler/default/compiler/test/$$target.exe" \
	        -o '$(abspath $(BUILD))/soak/smlmc' || exit 1; \
	done
	$(CMAKE) --build '$(BUILD)/runtime/plain' --target smlmicro
	$(RUBY) compiler/test/end_to_end/kinds.rb '$(abspath $(BUILD))/bin/smlmc' \
	    '$(BUILD)/runtime/plain' \
	    '$(abspath $(BUILD))/compiler/default/compiler/test/kind_samples.exe' \
	    '$(abspath $(BUILD))/soak/kinds' '$(SOAK_KINDS)' '$(or $(SOAK_SEED),1)'
	$(CMAKE) -S runtime -B '$(BUILD)/runtime/soak' -G Ninja \
	    -DCMAKE_BUILD_TYPE=RelWithDebInfo -DSMLM_HOST_TESTS=ON \
	    -DSMLM_SANITIZE=ON -DSMLM_FUZZER=ON '-DSMLM_RUBY:STRING=$(RUBY)' '-DSMLM_KINDS=$(KINDS_C)'
	SOAK_TIME='$(SOAK_TIME)' SOAK_SEEDS='$(SOAK_SEEDS)' \
	    SOAK_SEED='$(SOAK_SEED)' \
	    $(CMAKE) --build '$(BUILD)/runtime/soak' --target soak
	$(RUBY) tools/board/fuzz_run_format.rb --time '$(SOAK_TIME)' \
	    --seed '$(SOAK_SEED)' --dir '$(BUILD)/soak/run_format'
	$(RUBY) tools/board/fuzz_nrf54l15.rb --time '$(SOAK_TIME)' \
	    --seed '$(SOAK_SEED)' --dir '$(BUILD)/soak/nrf54l15'
	$(RUBY) tools/board/fuzz_rp2040.rb --time '$(SOAK_TIME)' \
	    --seed '$(SOAK_SEED)' --dir '$(BUILD)/soak/rp2040'
	$(RUBY) tools/board/fuzz_alif_hp.rb --time '$(SOAK_TIME)' \
	    --seed '$(SOAK_SEED)' --dir '$(BUILD)/soak/alif_hp'
	$(RUBY) runtime/ports/zephyr/fuzz_banglejs2_package.rb --time '$(SOAK_TIME)' \
	    --seed '$(SOAK_SEED)' --dir '$(BUILD)/soak/banglejs2_package'
	mkdir -p '$(BUILD)/soak/link'
	$(RUBY) tools/gen/gen.rb typescript '$(BUILD)/soak/link/tables'
	cp web/link.ts '$(BUILD)/soak/link/tables/page_tables.ts' '$(BUILD)/soak/link/'
	if '$(NODE)' -e 'process.exit(process.features.typescript ? 0 : 1)' 2> /dev/null; then \
	    LINK='$(BUILD)/soak/link/link.ts' '$(NODE)' web/test/fuzz_link.mjs '$(SOAK_TIME)' \
	        '$(BUILD)/soak/link/findings' '$(SOAK_SEED)'; \
	else echo 'soak: not run: the reader of links (web/link.ts), which needs Node 22.18 or later as $(NODE)'; fi

# The board cases on each board whose configuration is given:
# NRF54L15_CONFIG, the nRF54L15-PDK's, and ALIF_HP_CONFIG, the Alif
# DevKit's.
board: $(if $(NRF54L15_CONFIG),board-nrf54l15) $(if $(ALIF_HP_CONFIG),board-alif-hp) $(if $(RP2040_CONFIG),board-rp2040)
	@test -n '$(NRF54L15_CONFIG)$(ALIF_HP_CONFIG)$(RP2040_CONFIG)' || { echo 'make board: set NRF54L15_CONFIG, ALIF_HP_CONFIG or RP2040_CONFIG to a board configuration' >&2; exit 2; }

# The board cases on the nRF54L15-PDK that NRF54L15_CONFIG names (probe,
# device identifier, console), over the port's firmware that
# check-nrf54l15 builds, with the runner's transcripts in BOARD_LOGS.  The
# scripted cases compare each trace with smlm's of the same schedule, so
# smlm is built for this host first, in a build directory of its own.
BOARD_LOGS ?= $(BUILD)/board

# smlm for this host, whose traces the boards' scripted cases compare with.
board-host-smlm: kinds-c
	$(CMAKE) -S runtime -B '$(BUILD)/runtime/board-host' -G Ninja \
	    -DCMAKE_BUILD_TYPE=RelWithDebInfo '-DSMLM_RUBY:STRING=$(RUBY)' '-DSMLM_KINDS=$(KINDS_C)'
	$(CMAKE) --build '$(BUILD)/runtime/board-host' --target smlm

board-nrf54l15: check-nrf54l15 board-host-smlm
	mkdir -p '$(BOARD_LOGS)'
	$(RUBY) tools/board/nrf54l15_suite.rb --config '$(NRF54L15_CONFIG)' \
	    --firmware '$(BUILD)/runtime/nrf54l15/ports/nrf54l15' \
	    --logs '$(BOARD_LOGS)' \
	    --smlm '$(abspath $(BUILD))/runtime/board-host/smlm'

# The Zephyr port on a Cortex-M4 with its FPU: the port's cases in firmware for
# QEMU's mps2-an386, run there, functional results alone; and the firmware of the
# nRF52840 Dongle with each of its programs, as $(BUILD)/zephyr/dongle_PROGRAM.hex, and
# the ready-made firmware, dongle_ready.hex, whose
# every byte is checked to lie in the firmware's range of flash before the file is
# put there.  The check states the range itself, so a devicetree that moved it is
# refused.
ZEPHYR_QEMU_CASES = app on_dongle_blink on_dongle_colors on_dongle_button fault stack loop_store data_run clock wake post float \
	$(ZEPHYR_SCRIPTS:%=script_%) seed_registers seed_helper seed_thread \
	seed_priority seed_idle seed_window seed_alarm seed_post \
	seed_unprotected_loop_store seed_unprotected_data_run
DONGLE_PROGRAMS = blink colors
# The arena that a configuration states, for the tests of a firmware's code: that of the
# Dongle's firmware of one program, and those of two ready-made ones.
arena_of = $(shell sed -n 's/^CONFIG_SMLMICRO_ARENA_BYTES=//p' runtime/ports/zephyr/firmware/$(1).conf)
DONGLE_ARENA = $(call arena_of,app/boards/nrf52840dongle_nrf52840)
DONGLE_READY_ARENA = $(call arena_of,ready/boards/nrf52840dongle_nrf52840)
NRF54L15_READY_ARENA = $(call arena_of,ready/boards/nrf54l15dk_nrf54l15_cpuapp)
CORTEX_M4F = $(abspath $(BUILD))/runtime/cortex-m4f
zephyr_m4f = $(RUBY) tools/zephyr/build.rb --external '$(abspath $(BUILD))/external' \
	--board '$(1)' --app '$(2)' --module runtime/ports/zephyr --out '$(3)' \
	-- '-DSMLMICRO_ARCHIVES=$(subst $(space),;,$(4:%=$(CORTEX_M4F)/%.a))'
zephyr_m4f_stack = $(call thread_stack,$(1),cortex-m4,v7e-m+fp/hard,cortex-m4f,$(2),$(3))

zephyr-m4f-archives: configure-cortex-m4f
	$(CMAKE) --build '$(BUILD)/runtime/cortex-m4f' --target smlmicro smlm_run_lines \
	    smlm_trace_readers smlm_kinds smlm_slot smlmicro_stack_ir \
	    $(ZEPHYR_QEMU_CASES:%=smlm_zephyr_%)

$(ZEPHYR_QEMU_CASES:%=zephyr-qemu-%): zephyr-qemu-%: zephyr-m4f-archives
	$(call zephyr_m4f,mps2/an386,runtime/ports/zephyr/firmware,$(abspath $(BUILD))/zephyr-qemu/zephyr_$*,ports/cortex-m4f/libsmlm_zephyr_$* libsmlm_run_lines libsmlm_trace_readers $(if $(filter on_dongle_%,$*),libsmlm_kinds libsmlm_slot) libsmlmicro) \
	    $(ZEPHYR_SEED) $(ZEPHYR_ARENA)
	$(if $(filter app float,$*),$(call zephyr_m4f_stack,$(BUILD)/zephyr-qemu/zephyr_$*,--targets runtime/ports/zephyr/stack_targets_an386.txt))
zephyr-qemu-seed_unprotected_loop_store zephyr-qemu-seed_unprotected_data_run: \
    ZEPHYR_SEED = -DSMLM_SEED=unprotected
zephyr-qemu-app: ZEPHYR_ARENA = -DCONFIG_SMLMICRO_ARENA_BYTES=131072
zephyr-qemu-on_dongle_colors: ZEPHYR_ARENA = -DCONFIG_SMLMICRO_ARENA_BYTES=$(DONGLE_ARENA)
# The micro:bit V2's arena, under a larger table than its own: for a program that states no
# memory of its own, and for one that states its heap.
zephyr-qemu-on_dongle_blink zephyr-qemu-on_dongle_button: \
    ZEPHYR_ARENA = -DCONFIG_SMLMICRO_ARENA_BYTES=$(MICROBIT_ARENA)

zephyr-qemu: $(ZEPHYR_QEMU_CASES:%=zephyr-qemu-%) board-host-smlm
	$(RUBY) tools/board/zephyr_qemu_suite.rb --firmware '$(BUILD)/zephyr-qemu' \
	    --logs '$(BUILD)/zephyr-qemu/logs' --smlm '$(abspath $(BUILD))/runtime/board-host/smlm' \
	    --cases '$(ZEPHYR_QEMU_CASES)'

.PHONY: zephyr-dongle-archives zephyr-dongle-ready $(DONGLE_PROGRAMS:%=zephyr-dongle-%)
zephyr-dongle: $(DONGLE_PROGRAMS:%=zephyr-dongle-%) zephyr-dongle-ready

$(DONGLE_PROGRAMS:%=zephyr-dongle-%): zephyr-dongle-%: zephyr-dongle-archives
	rm -f '$(BUILD)/zephyr/dongle_$*.hex'
	$(call zephyr_m4f,nrf52840dongle/nrf52840,runtime/ports/zephyr/firmware/app,$(abspath $(BUILD))/zephyr/dongle_$*,ports/cortex-m4f/libsmlm_zephyr_dongle_$* libsmlm_kinds libsmlm_slot libsmlmicro)
	$(call zephyr_m4f_stack,$(BUILD)/zephyr/dongle_$*,--targets runtime/ports/zephyr/stack_targets_app.txt)
	$(RUBY) tools/zephyr/hex_range.rb 0x1000 0x76000 '$(BUILD)/zephyr/dongle_$*/zephyr/zephyr.hex'
	cp -f '$(BUILD)/zephyr/dongle_$*/zephyr/zephyr.hex' '$(BUILD)/zephyr/dongle_$*.hex'

dongle_ready_build = $(call zephyr_m4f,nrf52840dongle/nrf52840,runtime/ports/zephyr/firmware/ready,$(abspath $(BUILD))/zephyr/$(1),ports/cortex-m4f/libsmlm_zephyr_dongle_ready libsmlm_kinds libsmlm_slot libsmlm_run_lines libsmlmicro) \
	    '-DSMLMICRO_SLOT_INCLUDE=$(CORTEX_M4F)/gen/c' \
	    '-DEXTRA_CONF_FILE=$(call ZEPHYR_MESSAGES_CONF)'
zephyr-dongle-ready: zephyr-dongle-archives
	rm -f '$(BUILD)/zephyr/dongle_ready.hex'
	$(call dongle_ready_build,dongle_ready)
	$(RUBY) runtime/ports/zephyr/own_services.rb '$(BUILD)/zephyr/dongle_ready.elf'
	$(RUBY) runtime/ports/zephyr/slot_writer.rb '$(BUILD)/zephyr/dongle_ready.elf'
	$(call zephyr_m4f_stack,$(BUILD)/zephyr/dongle_ready,--targets runtime/ports/zephyr/stack_targets_ready.txt --targets runtime/ports/zephyr/stack_targets_flash_nvmc.txt --targets runtime/ports/zephyr/stack_targets_bluetooth.txt --targets runtime/ports/zephyr/stack_targets_messages.txt)
	$(call memory_figures,$(BUILD)/zephyr/dongle_ready,dongle,cortex-m4f)
	$(RUBY) tools/zephyr/hex_range.rb 0x1000 0x76000 '$(BUILD)/zephyr/dongle_ready/zephyr/zephyr.hex'
	cp -f '$(BUILD)/zephyr/dongle_ready/zephyr/zephyr.hex' '$(BUILD)/zephyr/dongle_ready.hex'

DONGLE_FAILS = $(addprefix dongle_ready_,busy halted asserts)
.PHONY: $(DONGLE_FAILS:%=zephyr-%)
$(DONGLE_FAILS:%=zephyr-%): zephyr-%: zephyr-dongle-archives
	$(call dongle_ready_build,$*) $(call ready_seed,$*)
	$(RUBY) tools/zephyr/hex_range.rb 0x1000 0x76000 '$(BUILD)/zephyr/$*/zephyr/zephyr.hex'
	cp -f '$(BUILD)/zephyr/$*/zephyr/zephyr.hex' '$(BUILD)/zephyr/$*.hex'

# The micro:bit V2's ready-made firmware, as $(BUILD)/zephyr/microbit_ready.hex, with the
# header's unit of the app slot empty.  The bytes of memory that it leaves a program stand in
# a file of their own, which the board of a page reads too: whole kilobytes of what the rest
# leaves of RAM, but for 1.5 at least that are kept for the board's next drivers.
MICROBIT_ARENA := $(shell sed -n 's/^set(SMLM_CHIP_READY_ARENA \([0-9]*\))$$/\1/p' runtime/ports/zephyr/microbit/ready_arena.cmake)
.PHONY: zephyr-microbit zephyr-microbit-archives zephyr-microbit_ready
zephyr-microbit: zephyr-microbit_ready zephyr-microbit_ready_busy

zephyr-microbit-archives: configure-cortex-m4f
	$(CMAKE) --build '$(BUILD)/runtime/cortex-m4f' --target smlmicro smlm_kinds smlm_slot \
	    smlm_run_lines smlm_zephyr_microbit_ready smlmicro_stack_ir

# The build of the firmware as $(1), and the file that installs it.
microbit_ready_build = $(call zephyr_m4f,bbc_microbit_v2/nrf52833,runtime/ports/zephyr/firmware/ready,$(abspath $(BUILD))/zephyr/$(1),ports/cortex-m4f/libsmlm_zephyr_microbit_ready libsmlm_kinds libsmlm_slot libsmlm_run_lines libsmlmicro) \
	    '-DSMLMICRO_SLOT_INCLUDE=$(CORTEX_M4F)/gen/c' \
	    -DCONFIG_SMLMICRO_ARENA_BYTES=$(MICROBIT_ARENA) \
	    '-DEXTRA_CONF_FILE=$(call ZEPHYR_MESSAGES_CONF,messages_small.conf)'
define microbit_ready_file
	$(RUBY) tools/zephyr/empty_slot.rb NRF52833 '$(CORTEX_M4F)/gen/c/smlm_slot.h' \
	    '$(BUILD)/zephyr/$(1)/zephyr/zephyr.hex' '$(BUILD)/zephyr/$(1)/installs.hex'
	$(RUBY) tools/zephyr/hex_range.rb 0 0x59000 '$(BUILD)/zephyr/$(1)/installs.hex'
	cp -f '$(BUILD)/zephyr/$(1)/installs.hex' '$(BUILD)/zephyr/$(1).hex'
endef
zephyr-microbit_ready: zephyr-%: zephyr-microbit-archives
	rm -f '$(BUILD)/zephyr/$*.hex'
	$(call microbit_ready_build,$*)
	$(RUBY) runtime/ports/zephyr/own_services.rb --without-digest '$(BUILD)/zephyr/$*.elf'
	$(RUBY) runtime/ports/zephyr/slot_writer.rb '$(BUILD)/zephyr/$*.elf'
	$(call zephyr_m4f_stack,$(BUILD)/zephyr/$*,--targets runtime/ports/zephyr/stack_targets_ready_uart.txt --targets runtime/ports/zephyr/stack_targets_flash_nvmc.txt --targets runtime/ports/zephyr/stack_targets_speaker.txt --targets runtime/ports/zephyr/stack_targets_microphone.txt --targets runtime/ports/zephyr/stack_targets_bluetooth.txt --targets runtime/ports/zephyr/stack_targets_messages.txt)
	$(call memory_figures,$(BUILD)/zephyr/$*,microbit,cortex-m4f)
	$(call microbit_ready_file,$*)

MICROBIT_FAILS = $(addprefix microbit_ready_,busy unwatched masked halted asserts)
.PHONY: $(MICROBIT_FAILS:%=zephyr-%)
$(MICROBIT_FAILS:%=zephyr-%): zephyr-%: zephyr-microbit-archives
	$(call microbit_ready_build,$*) $(call ready_seed,$*)
	$(call microbit_ready_file,$*)

zephyr-ready-fails: $(NRF54L15_FAILS:%=zephyr-%) $(MICROBIT_FAILS:%=zephyr-%) $(DONGLE_FAILS:%=zephyr-%)

# The serial line's test on the micro:bit V2 and on the nRF52840 Dongle, each a
# $(BUILD)/zephyr/NAME.hex that says on the board's console what it finds, over and over,
# and needs no runner: over one pad with nothing wired, over a wire between P1 and P2,
# and beside the radio, where what is lost is said and fails nothing.
ZEPHYR_LINE_microbit = microbit_serial_line microbit_serial_wire microbit_serial_radio
ZEPHYR_LINE_dongle = dongle_serial_line dongle_serial_radio
ZEPHYR_LINES = $(ZEPHYR_LINE_microbit) $(ZEPHYR_LINE_dongle)
.PHONY: zephyr-serial-lines zephyr-serial-archives $(ZEPHYR_LINES:%=zephyr-%)
zephyr-serial-lines: $(ZEPHYR_LINES:%=zephyr-%)

zephyr-serial-archives: configure-cortex-m4f
	$(CMAKE) --build '$(BUILD)/runtime/cortex-m4f' --target smlmicro smlm_kinds \
	    $(ZEPHYR_LINES:%=smlm_zephyr_%)

$(ZEPHYR_LINES:%=zephyr-%): zephyr-%: zephyr-serial-archives
	rm -f '$(BUILD)/zephyr/$*.hex'
	$(call zephyr_m4f,$(if $(filter dongle_%,$*),nrf52840dongle/nrf52840,bbc_microbit_v2/nrf52833),runtime/ports/zephyr/firmware/serial,$(abspath $(BUILD))/zephyr/$*,ports/cortex-m4f/libsmlm_zephyr_$* libsmlm_kinds libsmlmicro) \
	    $(if $(filter %_radio,$*),'-DEXTRA_CONF_FILE=$(abspath runtime/ports/zephyr/firmware/serial/radio.conf)')
	$(RUBY) tools/zephyr/hex_range.rb $(if $(filter dongle_%,$*),0x1000 0x76000,0 0x50000) '$(BUILD)/zephyr/$*/zephyr/zephyr.hex'
	cp -f '$(BUILD)/zephyr/$*/zephyr/zephyr.hex' '$(BUILD)/zephyr/$*.hex'

# The test of the micro:bit V2's sensors' bus, whose reader is stopped in the middle of a read:
# microbit_sensor_bus.hex, which says what it finds as the serial line's does.
.PHONY: zephyr-microbit_sensor_bus zephyr-sensor-bus-archive
zephyr-sensor-bus-archive: configure-cortex-m4f
	$(CMAKE) --build '$(BUILD)/runtime/cortex-m4f' --target smlmicro smlm_kinds \
	    smlm_zephyr_microbit_sensor_bus

zephyr-microbit_sensor_bus: zephyr-%: zephyr-sensor-bus-archive
	rm -f '$(BUILD)/zephyr/$*.hex'
	$(call zephyr_m4f,bbc_microbit_v2/nrf52833,runtime/ports/zephyr/firmware/i2c,$(abspath $(BUILD))/zephyr/$*,ports/cortex-m4f/libsmlm_zephyr_$* libsmlm_kinds libsmlmicro)
	$(RUBY) tools/zephyr/hex_range.rb 0 0x50000 '$(BUILD)/zephyr/$*/zephyr/zephyr.hex'
	cp -f '$(BUILD)/zephyr/$*/zephyr/zephyr.hex' '$(BUILD)/zephyr/$*.hex'

# The test of the SPI bus on each board with a Nordic chip, which says what it finds on the
# board's console, run behind run, and needs no runner; with a wire from the bus's data out to
# its data in each run finds that by itself.  And beside the radio, which may take longer.
ZEPHYR_SPI_M4F = microbit_spi_bus microbit_spi_radio dongle_spi_bus dongle_spi_radio
.PHONY: zephyr-spi-boards zephyr-spi-archives zephyr-nrf54l15_spi_bus \
	$(ZEPHYR_SPI_M4F:%=zephyr-%)
zephyr-spi-boards: $(ZEPHYR_SPI_M4F:%=zephyr-%) zephyr-nrf54l15_spi_bus

zephyr-spi-archives: configure-cortex-m4f
	$(CMAKE) --build '$(BUILD)/runtime/cortex-m4f' --target smlmicro smlm_kinds \
	    $(ZEPHYR_SPI_M4F:%=smlm_zephyr_%)

$(ZEPHYR_SPI_M4F:%=zephyr-%): zephyr-%: zephyr-spi-archives
	rm -f '$(BUILD)/zephyr/$*.hex'
	$(call zephyr_m4f,$(if $(filter dongle_%,$*),nrf52840dongle/nrf52840,bbc_microbit_v2/nrf52833),runtime/ports/zephyr/firmware/spi,$(abspath $(BUILD))/zephyr/$*,ports/cortex-m4f/libsmlm_zephyr_$* libsmlm_kinds libsmlmicro) \
	    $(if $(filter %_radio,$*),'-DEXTRA_CONF_FILE=$(abspath runtime/ports/zephyr/firmware/serial/radio.conf)')
	$(RUBY) tools/zephyr/hex_range.rb $(if $(filter dongle_%,$*),0x1000 0x76000,0 0x50000) '$(BUILD)/zephyr/$*/zephyr/zephyr.hex'
	cp -f '$(BUILD)/zephyr/$*/zephyr/zephyr.hex' '$(BUILD)/zephyr/$*.hex'

zephyr-nrf54l15_spi_bus: configure-nrf54l15
	$(CMAKE) --build '$(BUILD)/runtime/nrf54l15' --target smlmicro smlm_kinds smlm_zephyr_spi_bus
	$(ZEPHYR_BUILD) --app runtime/ports/zephyr/firmware/spi --module runtime/ports/zephyr \
	    --out '$(abspath $(BUILD))/zephyr/nrf54l15_spi_bus' -- \
	    '-DSMLMICRO_ARCHIVES=$(subst $(space),;,$(foreach archive,ports/nrf54l15/libsmlm_zephyr_spi_bus libsmlm_kinds libsmlmicro,$(abspath $(BUILD))/runtime/nrf54l15/$(archive).a))'

# The test of timed pulses on each board with a Nordic chip, alone and beside the radio, which
# advertises and takes a connection.  It says what it finds on the board's console, run behind
# run, and needs neither a runner nor a wire.
ZEPHYR_PULSES_M4F = microbit_pulses dongle_pulses
ZEPHYR_PULSES_RADIO = '-DEXTRA_CONF_FILE=$(abspath runtime/ports/zephyr/firmware/pulse/radio.conf)'
.PHONY: zephyr-pulse-boards zephyr-pulse-archives zephyr-nrf54l15_pulses \
	zephyr-nrf54l15_pulses_radio $(ZEPHYR_PULSES_M4F:%=zephyr-%) \
	$(ZEPHYR_PULSES_M4F:%=zephyr-%_radio)
zephyr-pulse-boards: $(ZEPHYR_PULSES_M4F:%=zephyr-%) $(ZEPHYR_PULSES_M4F:%=zephyr-%_radio) \
	zephyr-nrf54l15_pulses zephyr-nrf54l15_pulses_radio

zephyr-pulse-archives: configure-cortex-m4f
	$(CMAKE) --build '$(BUILD)/runtime/cortex-m4f' --target smlmicro smlm_kinds \
	    $(ZEPHYR_PULSES_M4F:%=smlm_zephyr_%)

$(ZEPHYR_PULSES_M4F:%=zephyr-%) $(ZEPHYR_PULSES_M4F:%=zephyr-%_radio): zephyr-%: zephyr-pulse-archives
	rm -f '$(BUILD)/zephyr/$*.hex'
	$(call zephyr_m4f,$(if $(filter dongle_%,$*),nrf52840dongle/nrf52840,bbc_microbit_v2/nrf52833),runtime/ports/zephyr/firmware/pulse,$(abspath $(BUILD))/zephyr/$*,ports/cortex-m4f/libsmlm_zephyr_$(patsubst %_radio,%,$*) libsmlm_kinds libsmlmicro) \
	    $(if $(filter %_radio,$*),$(ZEPHYR_PULSES_RADIO))
	$(RUBY) tools/zephyr/hex_range.rb $(if $(filter dongle_%,$*),0x1000 0x76000,0 0x50000) '$(BUILD)/zephyr/$*/zephyr/zephyr.hex'
	cp -f '$(BUILD)/zephyr/$*/zephyr/zephyr.hex' '$(BUILD)/zephyr/$*.hex'

zephyr-nrf54l15_pulses zephyr-nrf54l15_pulses_radio: zephyr-nrf54l15_%: configure-nrf54l15
	$(CMAKE) --build '$(BUILD)/runtime/nrf54l15' --target smlmicro smlm_kinds smlm_zephyr_pulses
	$(ZEPHYR_BUILD) --app runtime/ports/zephyr/firmware/pulse --module runtime/ports/zephyr \
	    --out '$(abspath $(BUILD))/zephyr/nrf54l15_$*' -- \
	    '-DSMLMICRO_ARCHIVES=$(subst $(space),;,$(foreach archive,ports/nrf54l15/libsmlm_zephyr_pulses libsmlm_kinds libsmlmicro,$(abspath $(BUILD))/runtime/nrf54l15/$(archive).a))' \
	    $(if $(filter %_radio,$*),$(ZEPHYR_PULSES_RADIO))

# The test of messages between two boards with a Nordic chip, by hand and counted: it says
# what it heard and sent on the board's console, a line a second, and is told what to do there.
ZEPHYR_MESSAGES_M4F = microbit_messages dongle_messages
.PHONY: zephyr-messages-boards zephyr-messages-archives zephyr-nrf54l15_messages \
	$(ZEPHYR_MESSAGES_M4F:%=zephyr-%)
zephyr-messages-boards: $(ZEPHYR_MESSAGES_M4F:%=zephyr-%) zephyr-nrf54l15_messages \
	zephyr-dongle_flood

zephyr-messages-archives: configure-cortex-m4f
	$(CMAKE) --build '$(BUILD)/runtime/cortex-m4f' --target smlmicro smlm_kinds \
	    $(ZEPHYR_MESSAGES_M4F:%=smlm_zephyr_%)

$(ZEPHYR_MESSAGES_M4F:%=zephyr-%): zephyr-%: zephyr-messages-archives
	rm -f '$(BUILD)/zephyr/$*.hex'
	$(call zephyr_m4f,$(if $(filter dongle_%,$*),nrf52840dongle/nrf52840,bbc_microbit_v2/nrf52833),runtime/ports/zephyr/firmware/messages,$(abspath $(BUILD))/zephyr/$*,ports/cortex-m4f/libsmlm_zephyr_$* libsmlm_kinds libsmlmicro) \
	    '-DEXTRA_CONF_FILE=$(call ZEPHYR_MESSAGES_CONF,$(if $(filter microbit_%,$*),messages_small.conf))' \
	    -DCONFIG_SYSTEM_WORKQUEUE_STACK_SIZE=4096
	$(RUBY) tools/zephyr/hex_range.rb $(if $(filter dongle_%,$*),0x1000 0x76000,0 0x50000) '$(BUILD)/zephyr/$*/zephyr/zephyr.hex'
	cp -f '$(BUILD)/zephyr/$*/zephyr/zephyr.hex' '$(BUILD)/zephyr/$*.hex'

zephyr-nrf54l15_messages: configure-nrf54l15
	$(CMAKE) --build '$(BUILD)/runtime/nrf54l15' --target smlmicro smlm_kinds smlm_zephyr_messages
	$(ZEPHYR_BUILD) --app runtime/ports/zephyr/firmware/messages --module runtime/ports/zephyr \
	    --out '$(abspath $(BUILD))/zephyr/nrf54l15_messages' -- \
	    '-DSMLMICRO_ARCHIVES=$(subst $(space),;,$(foreach archive,ports/nrf54l15/libsmlm_zephyr_messages libsmlm_kinds libsmlmicro,$(abspath $(BUILD))/runtime/nrf54l15/$(archive).a))' \
	    '-DEXTRA_CONF_FILE=$(call ZEPHYR_MESSAGES_CONF)' -DCONFIG_SYSTEM_WORKQUEUE_STACK_SIZE=4096

# Advertisements of a stranger without a pause, from the Dongle, for what listening costs a
# board that runs the test above.
.PHONY: zephyr-dongle_flood
zephyr-dongle_flood:
	rm -f '$(BUILD)/zephyr/dongle_flood.hex'
	$(RUBY) tools/zephyr/build.rb --external '$(abspath $(BUILD))/external' \
	    --board nrf52840dongle/nrf52840 --app runtime/ports/zephyr/firmware/flood \
	    --out '$(abspath $(BUILD))/zephyr/dongle_flood'
	$(RUBY) tools/zephyr/hex_range.rb 0x1000 0x76000 '$(BUILD)/zephyr/dongle_flood/zephyr/zephyr.hex'
	cp -f '$(BUILD)/zephyr/dongle_flood/zephyr/zephyr.hex' '$(BUILD)/zephyr/dongle_flood.hex'

# What looks at twelve pads cost on the micro:bit V2, alone and beside the radio, said on the
# board's console run behind run.
.PHONY: zephyr-looks-archive zephyr-microbit_looks zephyr-microbit_looks_radio
zephyr-looks-archive: configure-cortex-m4f
	$(CMAKE) --build '$(BUILD)/runtime/cortex-m4f' --target smlmicro smlm_zephyr_microbit_looks

zephyr-microbit_looks zephyr-microbit_looks_radio: zephyr-%: zephyr-looks-archive
	rm -f '$(BUILD)/zephyr/$*.hex'
	$(call zephyr_m4f,bbc_microbit_v2/nrf52833,runtime/ports/zephyr/firmware/looks,$(abspath $(BUILD))/zephyr/$*,ports/cortex-m4f/libsmlm_zephyr_microbit_looks libsmlmicro) \
	    $(if $(filter %_radio,$*),$(ZEPHYR_PULSES_RADIO))
	$(RUBY) tools/zephyr/hex_range.rb 0 0x50000 '$(BUILD)/zephyr/$*/zephyr/zephyr.hex'
	cp -f '$(BUILD)/zephyr/$*/zephyr/zephyr.hex' '$(BUILD)/zephyr/$*.hex'

# The trial firmwares of the Bangle.js 2, each checked as linked: smallest, without Zephyr,
# and never_feeds and feeds, which feeds the watchdog for a minute.  And what the
# checks have to refuse, by the finding that names it: in the smallest program each
# function of banglejs2_seeds.c, and under Zephyr what a devicetree can ask for and
# Nordic's driver of the slow clock as it ships.
BANGLEJS2_APP = runtime/ports/zephyr/firmware/banglejs2
BANGLEJS2_FEEDS = 48
BANGLEJS2_HAL = $(wildcard $(abspath $(BUILD))/external/hal_nordic-*)/nrfx/bsp/stable
BANGLEJS2_CMSIS = $(wildcard $(abspath $(BUILD))/external/cmsis_6-*)/CMSIS/Core/Include
BANGLEJS2_SEEDS = feed second_feed watchdog_period erase_page erase_all erase_configuration \
	enable_writes deepest_sleep deepest_sleep_by_argument clock_source controller_by_sum \
	controller_in_a_table bluetooth_stack early_call
banglejs2_seed_feed = 1 writes of the watchdog's reload register, not 0
banglejs2_seed_second_feed = 2 writes of the watchdog's reload register, not 1
banglejs2_seed_watchdog_period = seed_watchdog_period: a write to the watchdog at 40010504
banglejs2_seed_erase_page = seed_erase_page: a write to the flash controller at 4001E508
banglejs2_seed_erase_all = seed_erase_all: a write to the flash controller at 4001E50C
banglejs2_seed_erase_configuration = seed_erase_configuration: a write to the flash controller at 4001E514
banglejs2_seed_enable_writes = seed_enable_writes: a write to the flash controller at 4001E504
banglejs2_seed_deepest_sleep = seed_deepest_sleep: an access to the register that switches the chip off
banglejs2_seed_deepest_sleep_by_argument = switch_the_chip_off: an access to the register that switches the chip off
banglejs2_seed_clock_source = seed_clock_source: a write of the slow clock's source
banglejs2_seed_controller_by_sum = seed_controller_by_sum: the address of the flash controller
banglejs2_seed_controller_in_a_table = the address of the flash controller stands at
banglejs2_seed_bluetooth_stack = seed_bluetooth_stack: a call to the Bluetooth stack
banglejs2_seed_early_call = the start leaves its first instructions before
banglejs2_zephyr = $(RUBY) tools/zephyr/build.rb --external '$(abspath $(BUILD))/external' \
	--board banglejs2 --app $(BANGLEJS2_APP) --module runtime/ports/zephyr \
	--out '$(abspath $(BUILD))/zephyr/banglejs2_$(1)' --
# The first code is linked last, so that a constant behind it is seen to be nobody's.
banglejs2_smallest = '$(ZEPHYR_GCC)/bin/arm-none-eabi-gcc' -mcpu=cortex-m4 -mthumb -Os -g \
	-std=gnu17 -ffreestanding -nostdlib -Wall -Wextra -Werror -DNRF52840_XXAA \
	-I runtime/ports/zephyr/glue/boards -isystem '$(BANGLEJS2_HAL)' -isystem '$(BANGLEJS2_CMSIS)' \
	-ffunction-sections -Wl,--gc-sections -Wl,--fatal-warnings -T $(BANGLEJS2_APP)/smallest.ld \
	-o '$(BUILD)/zephyr/banglejs2_$(1).elf' $(BANGLEJS2_APP)/smallest.c $(2) \
	runtime/ports/zephyr/glue/boards/banglejs2_start.c
banglejs2_code = $(RUBY) runtime/ports/zephyr/banglejs2_code.rb --objdump '$(dir $(CC))llvm-objdump' \
	--feeds $(2) '$(BUILD)/zephyr/banglejs2_$(1).elf'
banglejs2_tree = $(RUBY) runtime/ports/zephyr/banglejs2_tree.rb '$(BUILD)/zephyr/banglejs2_$(1)/zephyr/zephyr.dts'
.PHONY: zephyr-banglejs2 zephyr-banglejs2-smallest zephyr-banglejs2-never_feeds zephyr-banglejs2-feeds \
	zephyr-banglejs2-refused $(BANGLEJS2_SEEDS:%=zephyr-banglejs2-seed-%) zephyr-banglejs2-ready \
	zephyr-banglejs2-ready-refused
zephyr-banglejs2: zephyr-banglejs2-smallest zephyr-banglejs2-never_feeds zephyr-banglejs2-feeds \
	zephyr-banglejs2-refused $(BANGLEJS2_SEEDS:%=zephyr-banglejs2-seed-%) zephyr-banglejs2-ready \
	zephyr-banglejs2-ready-refused

# Linked and not checked: what the checks of a firmware and its package begin with.  A
# package of an earlier one goes.
BANGLEJS2_TRIALS = smallest never_feeds feeds
.PHONY: $(BANGLEJS2_TRIALS:%=zephyr-banglejs2-linked-%)
zephyr-banglejs2-linked-smallest:
	mkdir -p '$(BUILD)/zephyr'
	rm -f '$(BUILD)/zephyr/banglejs2_smallest.zip'
	$(call banglejs2_smallest,smallest)

zephyr-banglejs2-linked-never_feeds zephyr-banglejs2-linked-feeds: zephyr-banglejs2-linked-%:
	mkdir -p '$(BUILD)/zephyr'
	rm -f '$(BUILD)/zephyr/banglejs2_$*.zip'
	$(call banglejs2_zephyr,$*) -DCONFIG_BANGLEJS2_FEEDS=$(if $(filter feeds,$*),$(BANGLEJS2_FEEDS),0)

zephyr-banglejs2-smallest: zephyr-banglejs2-linked-smallest
	$(call banglejs2_code,smallest,0)

zephyr-banglejs2-never_feeds zephyr-banglejs2-feeds: zephyr-banglejs2-%: zephyr-banglejs2-linked-%
	$(call banglejs2_code,$*,$(if $(filter feeds,$*),1,0))
	$(call banglejs2_tree,$*)

$(BANGLEJS2_SEEDS:%=zephyr-banglejs2-seed-%): zephyr-banglejs2-seed-%:
	mkdir -p '$(BUILD)/zephyr'
	$(call banglejs2_smallest,seed_$*,$(BANGLEJS2_APP)/banglejs2_seeds.c \
	    runtime/ports/zephyr/glue/boards/banglejs2_feed.c) -DSMLM_BANGLEJS2_SEED=seed_$* \
	    $(if $(filter early_call,$*),-DSMLM_BANGLEJS2_SEED_EARLY)
	$(call banglejs2_code,seed_$*,$(if $(filter second_feed,$*),1,0)) 2>&1 | grep -F "$(banglejs2_seed_$*)"

zephyr-banglejs2-refused:
	$(call banglejs2_zephyr,asks_antenna) \
	    '-DEXTRA_DTC_OVERLAY_FILE=$(abspath $(BANGLEJS2_APP)/seed_antenna.overlay)'
	$(call banglejs2_code,asks_antenna,0) 2>&1 | grep -F 'soc_reset_hook: a write to the flash controller'
	$(call banglejs2_tree,asks_antenna) 2>&1 | grep -F "psels has the button's pad"
	$(call banglejs2_zephyr,asks_reset_pin) \
	    '-DEXTRA_DTC_OVERLAY_FILE=$(abspath $(BANGLEJS2_APP)/seed_reset_pin.overlay)'
	$(call banglejs2_code,asks_reset_pin,0) 2>&1 | grep -F 'soc_reset_hook: a write to the flash controller'
	$(call banglejs2_tree,asks_reset_pin) 2>&1 | grep -F "lamp-gpios has the button's pad"
	$(call banglejs2_tree,asks_reset_pin) 2>&1 | grep -F 'the slow clock is "xtal"'
	$(call banglejs2_zephyr,shipped_clock) -DSMLMICRO_BANGLEJS2_SEED_CLOCK=ON
	$(call banglejs2_code,shipped_clock,0) 2>&1 | \
	    grep -F "nrfx_clock_lfclk_init: a write of the slow clock's source"

# The watch's ready-made firmware, $(BUILD)/zephyr/banglejs2_ready.elf, with the engine and
# the radio, held to the same checks, of which its range is one.  And what they have to
# refuse of it: Zephyr's drivers of the flash and of the watchdog, and the backlight's unit
# on the button's pad.  Nothing here loads anything anywhere.
BANGLEJS2_READY = runtime/ports/zephyr/firmware/ready
BANGLEJS2_ARENA = $(shell sed -n 's/^CONFIG_SMLMICRO_ARENA_BYTES=//p' $(BANGLEJS2_READY)/boards/banglejs2_nrf52840.conf)
banglejs2_ready = $(call zephyr_m4f,banglejs2,$(BANGLEJS2_READY),$(abspath $(BUILD))/zephyr/banglejs2_$(1),ports/cortex-m4f/libsmlm_zephyr_banglejs2_$(if $(filter on_dongle%,$(1)),on_dongle,ready) libsmlm_kinds ports/cortex-m4f/libsmlm_watch_lines ports/cortex-m4f/libsmlmicro_watch) \
	'-DSMLMICRO_SLOT_INCLUDE=$(CORTEX_M4F)/gen/banglejs2' \
	'-DEXTRA_CONF_FILE=$(subst $(space),;,$(addprefix $(abspath runtime/ports/zephyr/firmware)/,bluetooth.conf controller.conf banglejs2.conf))'
.PHONY: zephyr-banglejs2-archives zephyr-banglejs2-linked-ready
zephyr-banglejs2-archives: configure-cortex-m4f
	$(CMAKE) --build '$(BUILD)/runtime/cortex-m4f' --target smlmicro_watch smlm_watch_lines smlm_kinds \
	    smlm_zephyr_banglejs2_ready smlm_zephyr_banglejs2_on_dongle smlmicro_watch_stack_ir

zephyr-banglejs2-linked-ready: zephyr-banglejs2-archives
	$(call banglejs2_ready,ready)

zephyr-banglejs2-ready: zephyr-banglejs2-linked-ready
	$(call banglejs2_code,ready,1)
	$(call banglejs2_tree,ready)
	$(RUBY) runtime/ports/zephyr/own_services.rb --without-digest '$(BUILD)/zephyr/banglejs2_ready.elf'
	$(call zephyr_m4f_stack,$(BUILD)/zephyr/banglejs2_ready,--targets runtime/ports/zephyr/stack_targets_banglejs2.txt --targets runtime/ports/zephyr/stack_targets_bluetooth.txt,smlmicro_watch)

zephyr-banglejs2-ready-refused: zephyr-banglejs2-archives
	$(call banglejs2_ready,ready_refused) -DCONFIG_FLASH=y -DCONFIG_WATCHDOG=y \
	    '-DEXTRA_DTC_OVERLAY_FILE=$(abspath $(BANGLEJS2_APP)/seed_ready.overlay)'
	$(call banglejs2_code,ready_refused,1) > '$(BUILD)/zephyr/banglejs2_ready_refused.found' 2>&1 || true
	grep -F 'a write to the flash controller' '$(BUILD)/zephyr/banglejs2_ready_refused.found'
	grep -F 'the address of the watchdog stands at' '$(BUILD)/zephyr/banglejs2_ready_refused.found'
	$(call banglejs2_tree,ready_refused) 2>&1 | grep -F "psels has the button's pad"
	$(RUBY) runtime/ports/zephyr/own_services.rb '$(BUILD)/zephyr/banglejs2_ready_refused.elf' 2>&1 | \
	    grep -F 'no table_digest'

# The packages of the trial firmwares, $(BUILD)/zephyr/banglejs2_NAME.zip: the files that the
# watch's loader takes, each made by the tool that holds its firmware to the checks above.
# They need what make fetch-banglejs2 fetches.  And what the tool has to refuse, with an
# older file in the package's place, which has to go: a firmware that erases the
# configuration memory, one of Zephyr's without its devicetree, and one whose devicetree
# has another slow clock.  Nothing here loads anything anywhere.
banglejs2_package = $(RUBY) runtime/ports/zephyr/banglejs2_package.rb --objdump '$(dir $(CC))llvm-objdump' \
	--key '$(ESPRUINO)/$(ESPRUINO_KEY)' --maker '$(ESPRUINO_PACKAGES)/$(ESPRUINO_PACKAGE)' \
	--feeds $(2) '$(BUILD)/zephyr/banglejs2_$(1).elf'
banglejs2_no_package = touch '$(BUILD)/zephyr/banglejs2_refused.zip'; \
	$(call banglejs2_package,$(1),0) '$(BUILD)/zephyr/banglejs2_refused.zip' 2>&1 | grep -F $(2) && \
	test ! -e '$(BUILD)/zephyr/banglejs2_refused.zip'
.PHONY: zephyr-banglejs2-packages zephyr-banglejs2-package-refused zephyr-banglejs2-package-inputs \
	$(BANGLEJS2_TRIALS:%=zephyr-banglejs2-package-%)
zephyr-banglejs2-packages: $(BANGLEJS2_TRIALS:%=zephyr-banglejs2-package-%) zephyr-banglejs2-package-refused

zephyr-banglejs2-package-inputs:
	@test -e '$(ESPRUINO)/$(ESPRUINO_KEY)' -a -e '$(ESPRUINO_PACKAGES)/$(ESPRUINO_PACKAGE)' || { echo 'the packages for the Bangle.js 2: the maker'"'"'s published key and package have not been fetched into $(BUILD)/external: run make fetch-banglejs2 BUILD=$(BUILD) first, the one step that uses the network' >&2; exit 2; }

$(BANGLEJS2_TRIALS:%=zephyr-banglejs2-package-%): zephyr-banglejs2-package-%: \
		zephyr-banglejs2-package-inputs zephyr-banglejs2-linked-%
	$(call banglejs2_package,$*,$(if $(filter feeds,$*),1,0)) '$(BUILD)/zephyr/banglejs2_$*.zip'

zephyr-banglejs2-package-refused: zephyr-banglejs2-package-inputs zephyr-banglejs2-seed-erase_configuration \
		zephyr-banglejs2-linked-never_feeds zephyr-rehearsal-loads
	$(call banglejs2_no_package,seed_erase_configuration,'$(banglejs2_seed_erase_configuration)')
	rm -rf '$(BUILD)/zephyr/banglejs2_refused'
	cp -f '$(BUILD)/zephyr/banglejs2_never_feeds.elf' '$(BUILD)/zephyr/banglejs2_refused.elf'
	$(call banglejs2_no_package,refused,'it is linked with Zephyr and comes without its devicetree')
	mkdir -p '$(BUILD)/zephyr/banglejs2_refused/zephyr'
	sed 's/k32src = "rc"/k32src = "xtal"/' '$(BUILD)/zephyr/banglejs2_never_feeds/zephyr/zephyr.dts' \
	    > '$(BUILD)/zephyr/banglejs2_refused/zephyr/zephyr.dts'
	$(call banglejs2_no_package,refused,'the slow clock is "xtal"')
	$(call banglejs2_no_package,on_dongle_loads,"it is the watch's firmware for an nRF52840 Dongle")

# The rehearsal of the watch's way back on an nRF52840 Dongle: a file for the loader that
# the Dongle is delivered with, $(BUILD)/zephyr/rehearsal_CASE.hex, and one with the case's
# fault, rehearsal_CASE_seed.hex.  Each is made from its parts once they are checked.  And
# what that check has to refuse: a writer in a case that has none, a write of the slow
# clock's source, and in the first stage an erase of the configuration memory.
REHEARSAL_APP = runtime/ports/zephyr/firmware/banglejs2_rehearsal
REHEARSAL_CASES = hangs button flash clock
REHEARSAL_FILES = $(REHEARSAL_CASES) $(REHEARSAL_CASES:%=%_seed)
rehearsal_case = $(patsubst %_seed,%,$(1))
rehearsal_option = -DCONFIG_REHEARSAL_$(shell echo '$(call rehearsal_case,$(1))' | tr '[:lower:]' '[:upper:]')=y
rehearsal_first_stage = '$(ZEPHYR_GCC)/bin/arm-none-eabi-gcc' -mcpu=cortex-m4 -mthumb -Os -g \
	-std=gnu17 -ffreestanding -nostdlib -Wall -Wextra -Werror -DNRF52840_XXAA -DSMLM_BANGLEJS2_REHEARSAL \
	-I runtime/ports/zephyr/glue/boards -isystem '$(BANGLEJS2_HAL)' -isystem '$(BANGLEJS2_CMSIS)' \
	-ffunction-sections -Wl,--gc-sections -Wl,--fatal-warnings -T $(REHEARSAL_APP)/first_stage.ld \
	-o '$(BUILD)/zephyr/$(1).elf' $(REHEARSAL_APP)/first_stage.c
rehearsal_file = $(RUBY) runtime/ports/zephyr/banglejs2_rehearsal.rb --objdump '$(dir $(CC))llvm-objdump' \
	--case $(1) '$(BUILD)/zephyr/$(2).elf' '$(BUILD)/zephyr/rehearsal_$(3).elf'
.PHONY: zephyr-rehearsal zephyr-rehearsal-first-stage zephyr-rehearsal-refused $(REHEARSAL_FILES:%=zephyr-rehearsal-%)
zephyr-rehearsal: $(REHEARSAL_FILES:%=zephyr-rehearsal-%) zephyr-rehearsal-refused

zephyr-rehearsal-first-stage:
	mkdir -p '$(BUILD)/zephyr'
	$(call rehearsal_first_stage,rehearsal_first_stage)

$(REHEARSAL_FILES:%=zephyr-rehearsal-%): zephyr-rehearsal-%: zephyr-rehearsal-first-stage
	rm -f '$(BUILD)/zephyr/rehearsal_$*.hex'
	$(RUBY) tools/zephyr/build.rb --external '$(abspath $(BUILD))/external' \
	    --board banglejs2_rehearsal --app $(REHEARSAL_APP) --module runtime/ports/zephyr \
	    --out '$(abspath $(BUILD))/zephyr/rehearsal_$*' -- $(call rehearsal_option,$*) \
	    $(if $(filter clock%,$*),'-DEXTRA_CONF_FILE=$(abspath $(REHEARSAL_APP))/clock.conf') \
	    $(if $(filter %_seed,$*),-DCONFIG_REHEARSAL_SEED=y)
	$(RUBY) runtime/ports/zephyr/banglejs2_tree.rb '$(BUILD)/zephyr/rehearsal_$*/zephyr/zephyr.dts' 38
	$(call rehearsal_file,$(call rehearsal_case,$*),rehearsal_first_stage,$*) \
	    '$(BUILD)/zephyr/rehearsal_$*.hex' $(if $(filter %_seed,$*),--seed)

zephyr-rehearsal-refused: zephyr-rehearsal-flash zephyr-rehearsal-clock_seed
	$(call rehearsal_file,hangs,rehearsal_first_stage,flash) '$(BUILD)/zephyr/refused.hex' 2>&1 | \
	    grep -F 'smlm_rehearsal_erase_upper: the address of the flash controller'
	$(call rehearsal_file,clock,rehearsal_first_stage,clock_seed) '$(BUILD)/zephyr/refused.hex' 2>&1 | \
	    grep -F "nrfx_clock_lfclk_init: a write of the slow clock's source"
	$(call rehearsal_first_stage,refused_first_stage) $(BANGLEJS2_APP)/banglejs2_seeds.c \
	    runtime/ports/zephyr/glue/boards/banglejs2_feed.c -Wl,-u,seed_enable_writes -Wl,-u,seed_erase_configuration
	$(call rehearsal_file,hangs,refused_first_stage,flash) '$(BUILD)/zephyr/refused.hex' 2>&1 | \
	    grep -F 'seed_erase_configuration: a write to the flash controller at 4001E514'
	test ! -e '$(BUILD)/zephyr/refused.hex'

# The watch's ready-made firmware on the same board, for a load over Bluetooth with nobody
# near: $(BUILD)/zephyr/rehearsal_loads.hex.  It is linked as the watch's is, from the watch's
# sources and with the watch's options and devicetree, which are compared, and has a hand
# on the button and measures beside it.  Its first stage goes back to the Dongle's
# own loader where the starts load nothing.  Its seeds are rehearsal_loads_hangs.hex, which
# the watchdog has to end, rehearsal_loads_forgets.hex, which loses the count of the starts,
# rehearsal_loads_stays.hex, whose one start does not end, and rehearsal_loads_late.hex, whose
# controller has to be late.  Refused is an option of Zephyr's that is not the watch's.
ON_DONGLE = loads loads_hangs loads_forgets loads_stays loads_late
on_dongle = $(call banglejs2_ready,$(1)) -DSMLMICRO_BANGLEJS2_ON_DONGLE=ON
on_dongle_options = diff '$(BUILD)/zephyr/banglejs2_ready/zephyr/.config' '$(BUILD)/zephyr/banglejs2_$(1)/zephyr/.config'
.PHONY: $(ON_DONGLE:%=zephyr-rehearsal-%) zephyr-rehearsal-loads-first-stage zephyr-rehearsal-loads-refused
zephyr-rehearsal: $(ON_DONGLE:%=zephyr-rehearsal-%) zephyr-rehearsal-loads-refused
$(ON_DONGLE:%=zephyr-rehearsal-%): zephyr-rehearsal-%: zephyr-banglejs2-linked-ready zephyr-rehearsal-loads-first-stage
	rm -f '$(BUILD)/zephyr/rehearsal_$*.hex'
	$(call on_dongle,on_dongle_$*) -DSMLM_ON_DONGLE_SEED=$(patsubst loads%,%,$(subst _,,$*))
	$(call on_dongle_options,on_dongle_$*)
	diff '$(BUILD)/zephyr/banglejs2_ready/zephyr/zephyr.dts' '$(BUILD)/zephyr/banglejs2_on_dongle_$*/zephyr/zephyr.dts'
	$(call banglejs2_tree,on_dongle_$*)
	$(RUBY) runtime/ports/zephyr/banglejs2_rehearsal.rb --objdump '$(dir $(CC))llvm-objdump' --case loads \
	    '$(BUILD)/zephyr/rehearsal_loads_first_stage.elf' '$(BUILD)/zephyr/banglejs2_on_dongle_$*.elf' \
	    '$(BUILD)/zephyr/rehearsal_$*.hex'

zephyr-rehearsal-loads-first-stage:
	mkdir -p '$(BUILD)/zephyr'
	$(call rehearsal_first_stage,rehearsal_loads_first_stage) -DSMLM_BANGLEJS2_ON_DONGLE \
	    -Wl,--defsym=smlm_other_firmware=0x26000 -Wl,--defsym=smlm_other_stack=0x2002BFF0

zephyr-rehearsal-loads-refused: zephyr-banglejs2-linked-ready
	$(call on_dongle,on_dongle_cached) -DCONFIG_NRF_ENABLE_ICACHE=y
	$(call on_dongle_options,on_dongle_cached) | grep -F 'CONFIG_NRF_ENABLE_ICACHE=y'

zephyr-dongle-archives: configure-cortex-m4f
	$(CMAKE) --build '$(BUILD)/runtime/cortex-m4f' --target smlmicro smlm_kinds smlm_slot \
	    smlm_run_lines smlm_zephyr_dongle_ready $(DONGLE_PROGRAMS:%=smlm_zephyr_dongle_%) smlmicro_stack_ir

# The Zephyr port's cases on the same board, from the firmware that
# zephyr-nrf54l15 builds.
board-zephyr-nrf54l15: zephyr-nrf54l15 board-host-smlm
	mkdir -p '$(BOARD_LOGS)'
	$(RUBY) tools/board/zephyr_nrf54l15_suite.rb --config '$(NRF54L15_CONFIG)' \
	    --firmware '$(BUILD)/zephyr' \
	    --logs '$(BOARD_LOGS)' \
	    --smlm '$(abspath $(BUILD))/runtime/board-host/smlm'

# The cases of the ready-made firmware on the same board, whose programs smlm puts
# there over the serial port.  READY_LOADS is how often each size is loaded whole.
READY_LOADS ?= 3
.PHONY: board-nrf54l15-ready
board-nrf54l15-ready: zephyr-nrf54l15-ready board-host-smlm
	mkdir -p '$(BOARD_LOGS)'
	$(RUBY) tools/board/nrf54l15_ready_suite.rb --config '$(NRF54L15_CONFIG)' \
	    --firmware '$(BUILD)/zephyr' --logs '$(BOARD_LOGS)' \
	    --smlm '$(abspath $(BUILD))/runtime/board-host/smlm' \
	    --smlmc '$(abspath $(BUILD))/bin/smlmc' --images '$(dir $(APP_IMAGES))' \
	    --loads '$(READY_LOADS)'

# The board cases on the Alif DevKit that ALIF_HP_CONFIG names (probe,
# bridge, J-Link program, qualification record), over the port's firmware
# that check-alif-hp builds, with the runner's logs in BOARD_LOGS.  It
# starts no run on a board that needs a hand.
board-alif-hp: check-alif-hp board-host-smlm
	mkdir -p '$(BOARD_LOGS)'
	$(RUBY) tools/board/alif_hp_suite.rb --config '$(ALIF_HP_CONFIG)' \
	    --firmware '$(BUILD)/runtime/alif-hp/ports/alif-hp' \
	    --logs '$(BOARD_LOGS)' \
	    --smlm '$(abspath $(BUILD))/runtime/board-host/smlm'

# The board cases on the one RP2040 board attached to this host (a Mac), over
# the port's firmware that check-rp2040 builds, with the runner's transcripts
# in BOARD_LOGS.  RP2040_CONFIG names picotool for the runner, PICOTOOL for the
# firmware's files; no other RP2040 or RP2350 may
# be attached.  It starts no run on a board that needs a hand.  The cases of the
# ready-made firmware come last, and leave it on the board with no program.
board-rp2040: check-rp2040 firmware board-host-smlm
	mkdir -p '$(BOARD_LOGS)'
	$(RUBY) tools/board/rp2040_suite.rb --config '$(RP2040_CONFIG)' \
	    --firmware '$(BUILD)/runtime/rp2040/ports/rp2' \
	    --logs '$(BOARD_LOGS)' \
	    --smlm '$(abspath $(BUILD))/runtime/board-host/smlm'
	$(RUBY) tools/board/rp2040_ready_suite.rb --config '$(RP2040_CONFIG)' \
	    --firmware '$(BUILD)/runtime/rp2040/ports/rp2' \
	    --logs '$(BOARD_LOGS)' \
	    --smlm '$(abspath $(BUILD))/runtime/board-host/smlm' \
	    --images '$(dir $(APP_IMAGES))' \
	    --files '$(BUILD)/firmware' \
	    --slot '$(BUILD)/runtime/rp2040/gen/c/smlm_slot.h'
	$(call rp2040_load,kb2040)

# Cuts a Pico's power in the midst of writes and erases of its flash, CUTS times, by a
# Pico 2 that is wired to it (runtime/ports/rp2/cut/README.md), and says whether the flash
# then held what a memory for kept values has to.  RP2040_CONFIG and CUTTER_CONFIG are the
# runner's configurations of the two, each with its board's place; CUT_FLAGS=--loaded
# leaves out the loading, and --planted gives the Pico a firmware that has to be caught.
CUTS ?= 3000
cut-pico: build-rp2040 build-rp2350
	@test -n '$(CUTTER_CONFIG)' || { echo 'make cut-pico: set CUTTER_CONFIG to the configuration of the Pico 2 that cuts' >&2; exit 2; }
	mkdir -p '$(BOARD_LOGS)'
	$(RUBY) tools/board/cut_power.rb --pico '$(RP2040_CONFIG)' \
	    --cutter '$(CUTTER_CONFIG)' --cuts '$(CUTS)' --logs '$(BOARD_LOGS)' \
	    --firmware '$(BUILD)/runtime/rp2040/ports/rp2' \
	    --cutter-firmware '$(BUILD)/runtime/rp2350/ports/rp2' $(CUT_FLAGS)

# The slowest load of a full app slot under the watchdog of a board's ready-made
# firmware, three times, and under one of a shorter period, which must not live
# through it: last among the KB2040's cases, and by itself on the board
# RP2040_BOARD, kb2040 or pico, whose configuration may name a place.  The image is
# the program spin with the tables of messages that admission takes the longest for.
RP2040_BOARD ?= kb2040
LONGEST_LOAD = $(BUILD)/longest-load.img
rp2040_load = \
	$(RUBY) -I tools/strata/lib runtime/test/longest_load.rb '$(dir $(APP_IMAGES))spin.img' \
	    '$(LONGEST_LOAD)' '$(BUILD)/runtime/rp2040/gen/c/smlm_slot.h' && \
	'$(abspath $(BUILD))/bin/smlm-verify' app '$(LONGEST_LOAD)' && \
	$(RUBY) tools/board/rp2040_load_suite.rb --config '$(RP2040_CONFIG)' \
	    --firmware '$(BUILD)/runtime/rp2040/ports/rp2' --board $(1) \
	    --logs '$(BOARD_LOGS)' --smlm '$(abspath $(BUILD))/runtime/board-host/smlm' \
	    --image '$(LONGEST_LOAD)' --slot '$(BUILD)/runtime/rp2040/gen/c/smlm_slot.h'

board-rp2040-load: build-rp2040 board-host-smlm
	mkdir -p '$(BOARD_LOGS)'
	$(call rp2040_load,$(RP2040_BOARD))

# The range in which an RP2040 keeps rows, written by each of two test firmwares and then
# read and erased through the chip's loader by the commands that smlm makes: with no wire.
# What the range held is lost.
board-rp2040-rows: build-rp2040 board-host-smlm
	mkdir -p '$(BOARD_LOGS)'
	$(CMAKE) --build '$(BUILD)/runtime/board-host' --target rows_board
	$(RUBY) tools/board/rp2040_rows.rb --config '$(RP2040_CONFIG)' \
	    --firmware '$(BUILD)/runtime/rp2040/ports/rp2' --logs '$(BOARD_LOGS)' \
	    --rows-board '$(BUILD)/runtime/board-host/rows_board' \
	    --slot '$(BUILD)/runtime/rp2040/gen/c/smlm_slot.h'

# Cycles of compiled benchmark programs on a board, under each dispatch
# strategy: ROUNDS runs of each strategy's firmware, the strategies
# alternated, then a table (tools/board/programs.rb).  The strategies that the
# board's runtime takes a profile for run laid out by it and the others
# without one, so compare strategies with PROFILE=OFF.  measure-alif-hp runs
# on the Alif DevKit that ALIF_HP_CONFIG names, measure-nrf54l15 on the
# nRF54L15-PDK that NRF54L15_CONFIG names, and measure-rp2040 on the KB2040
# that RP2040_CONFIG names.  Each board's
# programs and their counts are its _PROGRAMS, each a directory of bench/; the
# nRF54L15's RAM holds a heap of 128 KiB and the RP2040's, which holds the
# runtime's code too, one of 96 KiB, both too small for what storage and splay
# keep alive.  In build directories of their own, so that no check builds any of
# it.
ALIF_HP_PROGRAMS ?= richards=1 bounce=1 list=1 permute=1 queens=1 towers=1 storage=1 binary-trees=10
NRF54L15_PROGRAMS ?= richards=1 bounce=1 list=1 permute=1 queens=1 towers=1 binary-trees=10
RP2040_PROGRAMS ?= $(NRF54L15_PROGRAMS)
ROUNDS ?= 5

# This host's runners of smlmc's images, beside smlmc itself: the bench
# counter, which gives a program's result and steps, and the engine runner,
# which loads an image as firmware does; and the writer of the blink test's
# images.
image-tools: stage-smlmc
	$(CMAKE) --build '$(BUILD)/runtime/plain' \
	    --target bench_counter engine_runner blink_images

# The profiles that a target's build lays the runtime out by
# (runtime/cmake/profile.cmake), one for each strategy that a target takes:
# the instrumented runners built for this host, and their runs over the tuning
# programs and the instruction set's own processes.  PROFILE=OFF builds the
# targets without one.
PROFILE ?= $(abspath $(BUILD))/profile
PROFILED = goto tail

runtime-profile: kinds-c image-tools
ifneq ($(PROFILE),OFF)
	$(CMAKE) --build '$(BUILD)/runtime/plain' \
	    --target $(PROFILED:%=profile_images_%) $(PROFILED:%=profile_steps_%)
	@mkdir -p '$(PROFILE)'
	$(RUBY) bench/profile.rb --smlmc '$(BUILD)/bin/smlmc' \
	    --build '$(BUILD)/runtime/plain' --out '$(PROFILE)' $(PROFILED)
endif

# The firmwares of the port $(1), whose targets are named $(2), over the
# programs $(3), configured with the flags $(4).  The toolchain file is the port's,
# or, of a port for several chips, that of its chip $(5).
define build_programs
	$(RUBY) bench/images.rb --smlmc '$(abspath $(BUILD))/bin/smlmc' \
	    --counter '$(BUILD)/runtime/plain/test/bench_counter' \
	    --out '$(BUILD)/programs/$(1)' $(3)
	$(CMAKE) -S runtime -B '$(BUILD)/runtime/$(1)-programs' -G Ninja \
	    -DCMAKE_BUILD_TYPE=RelWithDebInfo -DSMLM_PORT=$(1) \
	    '-DCMAKE_TOOLCHAIN_FILE=$(abspath runtime/ports/$(1)$(5:%=/%)/toolchain.cmake)' \
	    '-DSMLM_CMSIS=$(CMSIS)' $(4) \
	    '-DSMLM_BENCH_PROGRAMS=$(abspath $(BUILD))/programs/$(1)/programs.c' \
	    '-DSMLM_PROFILE=$(PROFILE)' \
	    '-DSMLM_RUBY:STRING=$(RUBY)' '-DSMLM_KINDS=$(KINDS_C)'
	$(CMAKE) --build '$(BUILD)/runtime/$(1)-programs' --target $(2)_programs
endef

# Their runs on the board configured by $(4).
define run_programs
	@test -n '$(4)' || { echo 'make $@: set ALIF_HP_CONFIG, NRF54L15_CONFIG or RP2040_CONFIG to the configuration of the board' >&2; exit 2; }
	mkdir -p '$(BOARD_LOGS)'
	$(RUBY) tools/board/programs.rb --board $(2) --config '$(4)' \
	    --firmware '$(BUILD)/runtime/$(1)-programs/ports/$(1)' \
	    --logs '$(BOARD_LOGS)' --rounds '$(ROUNDS)' \
	    $(foreach program,$(3),$(firstword $(subst =, ,$(program))))
endef

alif-hp-programs: image-tools runtime-profile
	$(call build_programs,alif-hp,alif_hp,$(ALIF_HP_PROGRAMS),'-DSMLM_ARM_RUNTIMES=$(ARM_TOOLCHAIN)/$(ARM_MULTILIB)')

measure-alif-hp: alif-hp-programs
	$(call run_programs,alif-hp,alif_hp,$(ALIF_HP_PROGRAMS),$(ALIF_HP_CONFIG))

nrf54l15-programs: image-tools runtime-profile
	$(call build_programs,nrf54l15,nrf54l15,$(NRF54L15_PROGRAMS),'-DSMLM_NRFX=$(NRFX)' '-DSMLM_ARM_RUNTIMES=$(ARM_TOOLCHAIN)/$(ARM_MULTILIB_NRF54L15)')

measure-nrf54l15: nrf54l15-programs
	$(call run_programs,nrf54l15,nrf54l15,$(NRF54L15_PROGRAMS),$(NRF54L15_CONFIG))

rp2040-programs: image-tools runtime-profile
	$(call build_programs,rp2,rp2040,$(RP2040_PROGRAMS),'-DSMLM_PICO_SDK=$(PICO_SDK)' '-DSMLM_TINYUSB=$(TINYUSB)' '-DSMLM_ARM_RUNTIMES=$(ARM_TOOLCHAIN)/$(ARM_MULTILIB_RP2040)',rp2040)

measure-rp2040: rp2040-programs
	$(call run_programs,rp2,rp2040,$(RP2040_PROGRAMS),$(RP2040_CONFIG))
