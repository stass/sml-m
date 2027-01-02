# Agents' guide

Abbrevs: as [CLAUDE.md](../CLAUDE.md). Map, commands, traps, playbooks.
Keep current (CLAUDE.md "Keep the agents' guide current").

## Map

M0 in progress (repo + skeletons). Today:

* `Makefile` top-level entry; `make help`. Build output out of tree:
  `BUILD` (default `../microml-build`). New component -> own
  `check-<component>` target + its suites in `GATE`.
* The name: SML/M in text, comments and messages; `SML-M` where a device says it (USB, Bluetooth: macOS
  reads a slash in a device's name as a path); `smlm`, `smlmc`, `smlmicro` in programs, files, C, build options.
* `docs/brief-template.md`: brief form for every item handed over.
* `docs/optimizations.md`: how optimizations are found (recipes) + every one
  in the tree w/ measured gain, worst program, source; those not kept, w/ reason.
* `compiler/lib/sound`: `Wav` (file -> samples, every refusal of a file), `Sample_rate` (-> 16,000 a
  second), `Mu_law` (-> bytes); whole numbers alone. `Sound_table` (`lib/driver`) = `[sounds]` over
  them: `of_top` judges names + paths, `converted` reads through a `Libraries.reader`; bounds
  `Wav.max_bytes`, `most_samples`, `Slot.greatest_capacity` (generated from `spec/slot`, `slot_bound`).
  `Recorded_sounds` (`lib/typing`) = the structure `Sounds`: typed definitions, each the case `Recording of bytes`
  behind the signature of library `sound` around a `Bytes_value`; `Driver.app ~sounds`, `Driver.sounds` (in the
  image or not), printed by `Cli`. No shipped `sound` = table refused. Tests over a stand-in library + files as
  a list = `test/sound_project.ml`: `test_sounds.ml` (image, refusals, command), `sounds_are_read_in_place` in
  `app_differential.ml` (evaluator, heap w/o room for a copy). Tests of the reader `test/test_sound.ml` against
  the second converter `test/sound_reference/convert.rb` (with a FILE: that file's bytes),
  `test/fuzz_sound.ml` (corpus + hand-made files = `test/wav_files.ml`).
* `spec/budget/library.dl`: the key `libraries`, name form, bound -> generated
  OCaml `Library`. `Library_names` = the judged list of one project file (+ the
  text "which line to add"); `Libraries.read` = the walk from it over the two
  places (reader + shipped texts handed in, no I/O) -> `Infer.libraries`, each
  after those it names; `Infer.infer_library` elaborates one. Signatures live in
  `Env`, so an environment scopes them. Whose a source is = `Source_text.owner`
  of a span's file, never its name. New shipped library: `libraries/NAME/NAME.sml`
  + its line in `compiler/lib/libraries/dune`; its example `examples/`,
  its run against the fakes `runtime/test/device_apps/library_NAME.{sml,toml}`. One that sets
  outputs: what its waves are, a refused one + the ends = `end_to_end/libraries.rb`; its
  every value = a line of `library_waves.sml`, run on each port's arithmetic
  (`runtime/ports/PORT/runner_waves.h` -> `app_runner_waves_PORT`); its cost =
  `library_costs` in `app_differential.ml`; its page `docs/language/motors.md`.
  Four pins in an order (`stepper`) = `library_stepper.sml`, the coils against the rule in `libraries.rb` (`coils_of`); an
  output's end, of a pin too = the runner's line `left`; an app ended in a move = `library_stepper_stopped.toml`.
  Its example on the fakes = `desk.rb` (`desk.holds`; a seed = `library: {NAME => {from
  => to}}`, a changed copy in the project; the fake strip has 4 pixels + refuses once a frame);
  a part on I2C = `registers` + the runners' part at address 0x68 (`runtime/test/runner_sensor.{h,c}`: registers of an
  MPU6050 by its maker's map; the fates of the next exchanges = a write from register 0xF0 on), whose programs check
  themselves + fault (`library_registers.sml`, `library_mpu6050.sml`; seeds in `libraries.rb`, the example's in `desk.rb`);
  the wait for an exchange + the loop of a plain reading = `Registers.exchange`, `Registers.wait` (`screen` has its own wait);
  the same part at 0x3C and at 0x3D = a screen's chip by its sheet (model `runtime/ports/page/ssd1306.{h,c}`, one w/ the page's; `runner_screen.{h,c}` adds the test's bytes: what a person sees = 0xF1 + page + column, a power
  cut = 0xF2; a command that no table has = dark for good, a value that none has = dark until the
  command comes with one that fits), for `screen` (below);
  `ds3231` = the plain registers at 0x68, told the bytes of a time (`library_ds3231.sml`);
  `bme280` = the part at 0x76 (`runtime/test/runner_air.{h,c}`; counts + trimming values made up, wanted numbers = the sheet's formula in doubles);
  `joystick` = two analog inputs of the runner w/ stated readings (`runner_hands`; `hands:` of `libraries.rb` + `Desk#run`);
  `veml7700` = the part at 0x10 (`runtime/test/runner_light.{h,c}`);
  `lcd` = the part at 0x27 (`runtime/test/runner_lcd.{h,c}`: expander + display; the glass, a line = 0xF1 + its number; time
  between exchanges = `timed_sent` in `libraries.rb`; lines from the bytes sent = `character_lines` in `acts.rb`;
  programs `library_lcd{,_halves,_unanswered,_bus,_power}.sml`, parted since `app_differential` holds
  16,000,000 bytes of a run. Dearest run of a program w/ `Time.` in its text = `app_runner_collects 41 0 1 - 0`
  (fuel 41, clock + 1 at each reading, each reading printed): some 170 KB a print here; keep it below half);
  `lsm303agr` (a micro:bit's motion sensor; `start` drops one pull) = the part at 0x19 (`runtime/test/runner_motion.{h,c}`), for `examples/marble`
  on the desk too (`desk.rb`, the dot's places); a board's axes = design 36 "How the sensor lies";
  `compass` (the same part, its magnetometer too; what is learned = design 53 "The compass") = the parts at 0x19 + 0x1E
  (`runner_motion.{h,c}`, `runner_field.{h,c}`): a program states what both read by writing into their numbers
  (`library_compass.sml`, which turns a board in the earth's field), a run by `tilts:` of `Desk#run` w/ three pulls + three fields
  (`read_by_the_compass` in `desk.rb`, for `examples/needle`); page `docs/language/compass.md` in `parts.rb`;
  a said line of a library <= 100 bytes, else cut;
  its pure functions = `holds_and_catches`, a driver's answers by script = `acts_at_a_device`.
  Tests: `test_libraries.ml` (projects as lists of files:
  `App_fixture.libraries_of ~files ~shipped manifest`), files + links `smlmc.t`.
* Library `screen` (design 44): `libraries/screen/screen.sml` = pictures (a tree of tiles), `put` (eight
  rows of one into the driver's room, a copy a piece), `create`, `print`. Tests: `device_apps/library_screen.sml`
  (every dot of the runners' glass against `Screen.dot`), `library_screen_wires.sml` (cuts, failures), their
  seeds + the exchanges of a picture in `end_to_end/libraries.rb`; steps, allocations, a thousand graphs
  in a small process = `pictures_are_cheap` in `app_differential.ml`; page `docs/language/screens.md`;
  what a person reads on the examples' glass = `glasses` in `acts.rb`, by the file of `medium` (`examples/screen` = print,
  `examples/fan` = the checked functions).
  `Screen.create` + `print` (design 45): letters = the one word `printed`, the page = `page`; a dark screen = the page's last
  answer; a cut window = the first two bytes of the next (`drawPart`). What a chip does its own way = the functions in `Screen`. Tests:
  `library_screen_print.sml` (pages, cuts of the power behind each exchange = fate 7, failures, cut commands),
  `library_screen_waits.sml` (exchanges + tries counted in `libraries.rb`), two OLEDs (0x3C, 0x3D) + a color screen in one program = `library_screens.sml`, a thousand prints = `steps_of_prints` in
  `app_differential.ml`, no dots of `large` in its image = `fonts.rb`. Slow drawing: count pieces (looks at
  a tree's node, builds into the room), not steps: a field load is some 230 cycles of an M0+, a build
  1,300, another step 35.
  What the library knows of a glass = `mark` in the value `Screen`, set by `start`, `settled` (once in each chip's `draw`, behind
  what was sent) + `frame`, read by a color chip's `draw`; `(!mark)` is two words of the object (`Flat_refs`): pass the screen on, never the ref. What each call leaves =
  `library_color_screen_mark.sml` (seen by a show beside the glass) and `end_to_end/screens/known_screen.sml`, which needs one
  more function of the library: `libraries.rb` builds it with a changed copy (`ASKED`). What a screen takes of the heap =
  `screens_keep_two_words` in `app_differential.ml`.
  `Screen.frame` (design 46) = `persist` (print's tries) over `layEach` of `stripsOf` the glass (a run asks every thing of its area, so areas stay narrow), or `Shows follow` -> `update`: `changed` (the
  two lists' walk), `areaOf` + `including` (rectangles, joined), `layEach`. Every dot on both glasses = `end_to_end/screens/frames.sml`,
  `mixed_frames.sml` (evaluator too: `device_apps/library_frames.sml`) over `small_glass.sml`/`color_glass.sml` (the line GLASS), returns = `frame_times.sml`, design 46's game = `ball.sml`,
  the image of programs with no frame = `FRAMELESS` in `libraries.rb`; steps, bytes, exchanges + heaps of games = `costs_of_frames` + `costs_of_first_frames` in
  `app_differential.ml`. Bytes of a frameless program: the inliner copies `show` + `start` to each call, so put work in the chip's `draw`.
  Things over one another = `lay` (either chip): `covering` = which things lie at a place of a run and how far
  they stay the same, `pieceOf` = what to put for that; the chip hands its own put (`put`, `putDown`) and is handed `laid`
  beside the picture (`over`), NONE for a `show`; LEDs are handed no `laid` (below). The rectangle lies on the glass. Every dot against `Screen.dot` of things
  by chance = `end_to_end/screens/laid_*.sml` + `laid_things.sml` + the glasses, seeds = `things_lie_over_one_another`.
  `Screen.lines` (design 50) = `lighted` + `onward` (the lit bytes in order, in two lists that meet at the last dot; no array: a top-level
  value calls it) + `filled` (black in pieces). Every dot against a rule for one = `device_apps/library_lines.sml`; seeds, a ship at the
  top (`end_to_end/screens/ship.sml`), images without it = `lines_*` + `a_program_without_lines_pays_nothing` in `libraries.rb`; steps =
  `steps_of_lines` in `app_differential.ml`; the clock that `screens.md` prints = `desk.rb`.
* LEDs as screens (design 44): `Screen.grid`, `Screen.panel` = `leds` (`put` of a dot, `handOver` of all) in `screen.sml`; `way` in the
  value of a screen = rows of eight, any place, or `Whole` = put (`light`, which asks for a picture a run) + handed over once (`handOver`), by a `show`
  or by `finish` at a frame's end, on `Screen.grid` also where nothing changed. Tests: `leds_are_screens` (what the program
  `end_to_end/screens/leds.sml` says by the rule for a dot against what the LEDs were given), `a_scan_starts_again`,
  `a_ball_is_played_on_a_panel` in `libraries.rb`; the page's program in `desk.rb`; steps = `costs_of_frames`; evaluator = `device_apps/library_leds.sml`.
* Color of `screen`: `putDots` (down the columns of a picture, four dots a copy out of `fours`), `createColor` (a glass =
  data; `turn` -> the chip's order). A text in two colors = `Inked`, made by `colors`, which goes through a picture once;
  a plain text keeps `Cells` and its path. ST7789 = `st7789_model.{h,c}` (the chip's memory + commands); the runners' = `runner_color_screen.{h,c}` over it, an SPI part whose select is
  `SCREEN_CS` + the output `SCREEN_DC` as its line; what is seen = command 0xF1 + column + row, fates 0xF0, a power cut
  0xF2; room 256; dark for good or until a reset by what its header lists. Tests: `device_apps/library_color_screen.sml`
  (dots, turns), `_wires.sml` (cuts, failures, another part's turns), seeds, windows + waits = `colors_are_shown`,
  `a_color_screen_comes_back` in `libraries.rb`; steps = `steps_of_colors` in `app_differential.ml`.
* Fonts of the library `screen` = the library `spleen`: no `.sml` in the tree, made by
  `tools/gen/fonts.rb` from `libraries/spleen/*.bdf` (rule in `compiler/lib/libraries/dune`; text to
  read or to copy into a project: `DIR/compiler/default/compiler/lib/libraries/spleen.sml`; a font, a
  character more = its `FONTS`). Refusals of a font file: `tools/gen/test_fonts.rb` (`check-gen`);
  dots, box + image sizes: `compiler/test/end_to_end/fonts.rb` (its program: `fonts/` beside it; too long
  for the evaluator's 10,000,000 steps, which every program of `device_apps/` has to stay under). The signs of `small` are drawn in the
  generator (`SMALL_SIGNS`): its file has them empty. A library's notice stands between
  two lines of `=` in its source -> the archive's `NOTICE` (`notices.rb`).
* SPI (design 38, plan W1; on the RP2040's boards + the Pico 2: "SPI on RP2040 and RP2350" below): kind `Spi.device`
  (`basis/kinds/spi.toml`) = I2C's two operations over the bus unit (`ports/bus`), write then read; the
  controller moves the select, a required parameter of type `pad` w/ one holder.
  A transfer ends by itself: no deadline, abort, recovery or failed bus; the
  unit is used unchanged (`runtime/test/test_bus_finish.c`). `ports/bus/spi.h` = a controller's contract:
  `start`, a lock, `attach` (one part's select high, at its configuration), reports by
  `smlm_spi_report`; abort + alarm = `smlm_bus_no_abort`, `_no_alarm`; the unit = `SMLM_BUS_UNTIMED` (its clock
  stands still: no bound passes); a board's row = `SMLM_SPI_ENTRY`, its state a constant
  (`smlm_spi_bus_t`: room, fastest clock). A part = `smlm_spi_part_t` + its room, all in the
  place's storage; `client.part` = the select's entry in the board's table. Driver
  `spi_driver.c`; a further controller adds its functions to `arm-m/stack_targets.txt`. Cases every controller is
  held to: `runtime/test/spi_cases.{h,c}` over a `smlm_spi_t` of functions that play it
  (`clock`, `finish`, `fail`) + `spi_wire.{h,c}`, the lines as the parts see them: tell it
  each select + byte w/ its time in ns + the clock as set, it finds the breach (a select
  too early, two low, a wrong clock, a report before the select rose) + names it. `spi_parts.c` (`test_spi`) = the driver w/ a scripted controller, the generated
  fake, + the count of copies; `spi_load.c` (`test_spi_load`) = the bus in a board's table under
  the engine: no byte for a program w/o a part, a part's place, its line as the driver gets
  it. Seeds `test_spi_seed_*`. The runners' part: `runner_spi_scopes`, one per app (one pad);
  app `device_apps/spi`. The runners' part is a converter (MCP3008) while it is sent 0x18
  (`runner_streams.c`, `converter_outcomes`). Example = `examples/dial`, design 38's program; its
  page `docs/language/spi.md` holds the same program. It runs compiled in `end_to_end/desk.rb` and
  against the evaluator in `app_differential.ml` (its last argument, stopped by the host); its
  project file's requests = `test_device_table.ml` (dune sees `examples/` as data). `smlm IMAGE`
  on a computer refuses it (`need_kind_unknown`): no host has the bus. End policy `finish`. A turn that does not end = failure of the
  firmware -> the port's feed forces the reset. Open owner
  q: `spi_parts_unverified`.
* Timed pulses (design 43, plan W3; the entry `PULSES` on every RP2040 + RP2350 board, the micro:bit, the Dongle + the nRF54L15-PDK; libraries `hcsr04`, `dht22`, `dht11`): kind `Pulse.line`
  (`basis/kinds/pulse.toml`; without `trigger` a line pulses its own pad, one wire) over the
  bus unit as built. `Pulse.exchange (line, pulse, count)` = a call: one pulse of
  `pulse` us (<= 65,531), then up to `count` (<= 84) times back; `Pulse.answer` = a
  take of u16le microseconds, the line's pad low, high, low in turn from the pulse's
  start. A turn ends at `count` or 65,535 us by the recorder's own count: no deadline,
  no abort, `finish`; all of a turn settled before its report, in which the next may
  start. Pads `line` (pull up; pulled low or let go, read throughout; input + output
  entries, both among those a request may name) + `trigger` (driven high for the
  pulse; may be left out); both rules in design 13 + `spec/budget` (`kind_read`, `pad_optional`).
  Parts = libraries `hcsr04`, `dht22`, `dht11`, which take + drop an outcome left
  before their own exchange; a remote control's receiver and one wire are not carried
  (`pulse_left_out`). Driver = `ports/bus/pulse_driver.c`; `ports/bus/pulse.h` = a recorder's
  contract: `start`, a lock, `attach` (both pads at rest; `played` = the trigger or, without one, the line's own:
  no recorder is handed `SMLM_NONE`), one `smlm_pulse_report (unit, times)` per start or
  `SMLM_PULSE_LOST` (more than asked = lost); idle abort + alarm = `smlm_bus_no_abort`, `_no_alarm`; unit =
  `SMLM_BUS_UNTIMED`; a board's row = `SMLM_PULSE_ENTRY` (`_OF` w/ a larger place); a line = `smlm_pulse_line_t` w/ its room, all in the
  place. A new recorder adds its functions to `arm-m/stack_targets.txt`. Cases every recorder is held to:
  `runtime/test/pulse_cases.{h,c}` over a `smlm_pulse_t` (`play`, `finish`, `lose`) + `pulse_wire.{h,c}` = what
  each part plays (`plays`) + what the recorder does to the pads (`smlm_pulse_wire_set`; `_seen` = a wire that two
  sides pull low); each suite runs them in two `wirings`, the second w/ a line on its own pad. `pulse_lines.c` (`test_pulse`) = the driver w/
  a scripted recorder, the fake, the copies, a lying report; `pulse_load.c` (`test_pulse_load`) = the arena's bytes
  (both kinds' over `place_load.{h,c}`). Seeds `test_pulse_seed_*`. The runners' one line
  (`runner_pulse.{h,c}`) plays an HC-SR04 by a list of outcomes, round + round; its turn lasts 3 attempts; without
  a trigger it plays a sensor on one wire (`answers`; `device_apps/one_wire.sml` reads its raw replies); its
  pads = entries behind all others (`add_pads`), whatever pins the project file names. `hcsr04`: every
  outcome's distance = `device_apps/library_hcsr04.sml`, its seeds + the 60 ms in front of each pulse
  (`rests_before`) = `libraries.rb`; `examples/sonar` = design 43's program, in `desk.rb` + `app_differential`;
  page `docs/language/distance.md` (3.3 V wiring only, what no sheet states). `dht22` + `dht11` stand on `dht` (one decoder: windows,
  40 bits, sum, the waits): windows + lengths = `library_dht.sml`, no device; values, ranges, errors = `library_dht22.sml`, `library_dht11.sml`
  over `runner_pulse.c`'s `dht22_answers`, `dht11_answers` (readings for the model `ports/page/dht.c`, + what it has not: a late,
  cut or damaged answer; append, `one_wire.sml` counts the first seven);
  seeds = `an_answer_on_one_wire_is_read` in `libraries.rb`; the plain readings (design 45: `Dht11.celsius`, `fahrenheit`, `percent` over `Dht.wait`;
  `Mpu6050.acceleration`) = `library_*_plain.sml`, their lines + pauses `a_climate_is_read_plainly`, `a_motion_is_read_plainly`; rounding =
  `test_libraries.ml`; `examples/climate`; page `docs/language/climate.md` (nRF54L15-PDK = 1.8 V as
  delivered: set to 3.3 V before a part at 3.3 V).
  RP2: a PIO block of its own (PIO1 on the RP2040, PIO2 on the
  RP2350: `SMLM_CHIP_RECORDER_*`), never the color LEDs' PIO0. The recorder = `rp2/recorder.c`, the unit's driver as
  `spi.c` is (row macros `SMLM_RP2_RECORDER_*` in `recorder.h`; chip under it =
  `recorder_block.h`; 30 of 32 places). The block is set up once, at the first line's `attach` (runs from flash; a 3rd
  machine, never run, hands pads over); a start = two words, two pads, room + count. All that a start does not
  need goes in `attach`: SRAM is short on the RP2040. Board tests
  `rp2040_{recorder,recorder_wire,seed_short_pulse,seed_coarse,seed_drives_high,seed_turn_cut,seed_pulse_never_reports}` (`test_recorder.c`; only `_wire` needs a wire,
  GP0 to GP1: a sensor on a second pad; by hand, not in the suite; pads GP0, GP2, GP3 +
  the Pico's SPI; a line of figures per case; PIO0 samples
  both pads + plays the wire). The listener hands over `count` entries always (0xffff = no time) ->
  the channel ends by itself, no DMA abort. The same test on the RP2350: `smlm_rp2_recorder_tests` (`rp2/CMakeLists.txt`)
  -> `rp2350_sram_{recorder,recorder_wire,seed_..}` (Pico 2, from SRAM; both cores) + `rp2350_interstate75w_recorder`
  (`SMLM_RP2_RECORDER_PANEL`: panel refreshed all the while, line SDA, trigger SCL, no SPI); cases of `rp2350_suite.rb`.
  A trigger's pad has its input off on the RP2350 -> a test that reads it turns that on. A DMA channel that writes
  w/o end inside the 16 bytes of an atomic word (RP2350: one reservation granule) starves a RISC-V core's `amo*`: it
  hangs w/ no fault until the watchdog; give such a target 16 aligned bytes of its own. Host: `rp2_recorder` + `rp2_recorder_seed_*`
  (`test_recorder_turns.c`), and `rp2_recorder_cases` (`test_recorder_cases.c`: the kind's driver over
  this recorder, held to `pulse_cases.c`), over `recorder_model.c`, which executes the program's words: a new
  instruction needs its case there. A PIO instruction = macro of `rp2/state_machine.h` (no pioasm in
  the build; pico-sdk's `tools/pioasm` built by hand checks the words). RP2 driver w/ a DMA channel = a name
  in `rp2/dma_channels.h` (one enum, no numbers); one whose handler or channel uses the arena until it is
  done = its line in `DRIVER_LINES` (`rp2/clock.c`), else the port reads quiet under it, + in the list of
  `rp2350/test_strip_block.c` (QEMU). Names: the owner's answer
  (design 20). Open: `pulse_unmeasured` (a real part, the RP2350),
  `pulse_recorder_beside_a_radio` (Nordic's: what no board has shown),
  `pulse_parts_unverified`.
* RP2: what the units share = `rp2/unit_turn.{h,c}`: the lock (`smlm_rp2_unit_lock`) + when each turn began
  (`smlm_rp2_turn_begins`, `_ends`; `SMLM_RP2_TURN_STANDS_US` = 1 s); `smlm_rp2_feed` asks `smlm_rp2_turn_stands`
  -> forced reset. New driver whose turns end by themselves = a name in its enum. Host tests: + `unit_turn.c`,
  include `rp2/host` (stands in for `hardware/sync.h`).
* Libraries (design 37; plan L1): layers = kind / Basis / library
  (framework = a library handed functions). Library = dir `NAME/` w/ `NAME.sml`
  (+ `NAME.toml` holding `libraries = [...]` only), named by `libraries = [...]`
  in the project file; gives the one structure of its name (`servo` ->
  `Servo`), nothing else of it seen. Project's `NAME/NAME.sml` first, else the
  shipped text built into `smlmc` as the Basis's is (repo `libraries/`): no
  option, no line from `smlm run`; the listing names the place. Elaborated
  once, as a program is, against the Basis + the structures of its own line
  (signatures scoped w/ it). Processes + pins: always in the program's project
  file (library supplies the entry, `entry = "Grid.scan"`). Rules for a shipped
  library function: takes no mailbox, waits only by `Process.sleep` w/ no count
  of its own, drops no refusal of a kind (waits / answers /
  `General.unreachable`), one sentence on what its return means. First six w/
  their functions: design 37 "The libraries of 0.1"; `motor` = for a DRV8833.
  `Color` stays whole in the Basis (owner).
* `dune-project` + `dune` at repo root (`--root .`): one dune project so
  rules read `spec/` + `tools/` + `basis/`; `(dirs basis bench compiler libraries spec
  tools)` (allow-list: keeps `runtime/` + in-tree build dirs out),
  `basis/`, `bench/`, `libraries/` + `spec/` data only; root
  `dune` = the one flag set (env stanza).
* Time + tokens of registrations (ticks of a duration, late timer, receive
  with a deadline, token words): `spec/mailbox/timer.dl`, loaded alone; its
  tests in a second: `ruby -I tools/strata/lib spec/mailbox/test_mailbox.rb
  -n '/TestTimer/'`.
* Sends + receives that take several steps (two senders, a receiver that
  ends between steps): `spec/mailbox/walk.dl`, loaded alone; tests
  `-n '/TestWalk/'`. `mailbox.dl` has each as its last step.
* The cleanup of an ended process in units, beside sends, replies and due
  times that still name it, and the next process: `spec/mailbox/cleanup.dl`,
  loaded alone; tests `-n '/TestCleanup/'` (a second).
* A spawn in the runtime: `smlm_peers_spawn` (peers.c; walk, take, wait,
  commit), `spawns.{h,c}` = which slots of a class can be taken (tree of bits:
  taken = bit clear; set again by `smlm_peers_end`, unless retired),
  `slot.taken` = the slot whose cleanup a pending spawn waits for; the argument
  decoded before the first instruction = `smlm_peers_take_argument`, run by
  `take_argument` (engine.c) at `SMLM_ISA_ARGUMENT_STEP`; tests + seeds
  `test_spawns.c` (Q = 512: a cleanup is cut only by a turn that work nearly
  spends).
* A spawn: which slot, when it waits = `spec/lifecycle/spawns.dl` (tests in a
  second: `test_spawns.rb`); order of its outcomes = `spawn_outcome` in
  `spec/mailbox/mailbox.dl`; its turns, halts + monitors after an end =
  `spec/tla/Spawn.tla`; its row = SPAWN in spec/isa. What a monitor's word
  names, what the cleanup's search fires = `spec/mailbox/monitor.dl` (loaded w/
  mailbox.dl; its tests `-n '/monitor/'`).
* A monitor in the runtime: `smlm_peers_monitor` (peers.c; TIMER's walk,
  `enroll_step`; fires at once where the pair names no live process), told by the
  first units of the cleanup (`tell_watchers`: SMLM_SCHED_CLEANUP_WATCHES
  registration slots of the app each, numbered through its processes by
  `registrations_end`, set at load); one funnel for both =
  `smlm_registrations_tell` (registrations.c: only a monitor that waits for exactly
  that address). End kind = spec/isa `end_kind` (`SMLM_ISA_END_KIND_*`), made
  from the slot's kept `end`. Tests + seeds `test_monitors.c`; units of a
  cleanup in a fuel count = `CLEANUP_FUEL(own slots, all of the app)`.
* An enumeration whose members repeat another's (`end_kind` = the faults + two):
  `EnumSource repeats:` (tools/gen/tables.rb), so the other's OCaml
  constructors stay without a prefix.
* What a program says (design 39): figures `spec/isa/program_text.dl` (loaded by
  isa, image, budget, slot: add it to any new `files:` list of these programs);
  instruction LOG; image `app_text` + `text_feature`; console lines, cuts, reader,
  request byte `spec/slot/text.dl`, in NO generated table until the firmware
  writes them (add it to the slot row of `SOURCES`, tools/gen/tables.rb).
* The text queue in the runtime: `runtime/src/text_queue.c` alone knows its type
  (ring of `mailbox.c` + 3 counts, 48 bytes on a 32-bit core), placed by the load
  right before `smlm_peers_t` (`peers->speaks`); more than 65,536 slots refused
  (`SMLM_TEXT_SPEAKERS_MAX`, a record's sender has 16 bits); step = `meaning_log` (steps.h) ->
  `smlm_text_say`; host's take = `smlm_text_next/release/mark` (smlmicro.h), which
  no other source of `runtime/src` may name (chokepoint `text_queue`). Header bit
  -> `sections.speaks`, ring -> `app.text_ring_bytes`. Tests + seeds + counts
  `test_text_queue.c` (compiles queue + ring itself, `__builtin_memcpy` counted).
* `Log.line` in the evaluator: `Primitive.Log_line` -> effect `Say` -> `Says`
  (eval_types) -> `App_run.Said {text; cut}`, cut by `App_run.shown`; no queue there.
  In the compiler: form `Say` -> `Core_ir.Say` (a message step w/o a message) -> LOG over
  three adjacent scratch words. The queue: `Driver.text_ring` = emitted code holds LOG ->
  `Budget.text_queue_bytes` -> `Container.write ~text_ring_bytes` (feature bit + word
  behind the restarts), `Shared_heap.range`, comment line of the listing; tests
  `test_left_out.ml` ("queues"). Same event from the runtime = line `said` of the app
  runners: `recorded_text_queue.c` `#include`s `text_queue.c` w/ the ring's append
  renamed, so it sees the record + the runtime's own cut before the ring decides.
  Compared in `app_differential.ml` ("What processes say"; programs
  `App_programs.alternating` + texts about the bound) at every grant, collecting too,
  under `takes` 0/1/7.
* New `Core_ir.message_step`: the exhaustive matches name every site; the ones w/o a
  meaning of their own only list it (`grep -rn 'Cancel _' compiler/lib`).
* Vectors of a program whose image states a queue: `smlm_vector_t.speaks`; quotas
  for it `smlm_speaking_quotas` (runtime/test/least_quotas.h).
* Case that names message descriptors: `IsaSamples::DESCRIPTOR_CASES`; its
  vectors = `smlm_message_vectors`, each with a schema section
  (`isa_schemas`, tools/gen/vectors.rb).
* Restart of a process: decision + history + wait length = `runtime/src/restarts.c`
  (no clock, no timer, no app), called by `end_process` (engine.c); wait armed by
  the last cleanup unit, served by `smlm_peers_serve_timer` -> `smlm_peers_begin`;
  stack cleared by `clear_stack` units (`slot->starting` counts them), each of which
  first reads a fault's callers out of its words (`runtime/src/callers.c`); record per
  slot of a restarting class after the due times (`smlm_app_layout`). Due-time
  positions of a slot: registrations, its process's wait (a receive's deadline or
  a sleep; `smlm_slot_wait_entry`), then restart wait where the class restarts
  (`smlm_slot_restart_entry`): never write `timers_end - 1`. From an image in a
  test: `p.restarts` of `timed_programs.h`, `smlm_sample_restarting_app`. Test
  `test_restarts.c`; model `spec/lifecycle/restarts.dl`; example `examples/restart`,
  run in logical time by `apps.rb` `restart_example` (spawns + monitors:
  `examples/sparks`, `sparks_example`).
* Restart of a whole app (`on_fault = "restart-app"`): `end_process` halts it with
  `restarting` set; `leave_empty` (engine.c), called once for each slot by its halt
  tranche or its last cleanup unit, prepares the slot's next process + marks its
  ready bit in the app's spare words (`marks`); the last arms the app's wait at the
  asker's restart entry; `start_again` swaps the words (`smlm_sched_wake_marked`).
  So in a halted app a visited slot has `process != NULL` though its last one has
  ended: ask `has_ended`, `smlm_peer_live`, never the pointer. A new cause of a
  halt for good clears `restarting`. Tests `test_restarts.c` `test_app_*`,
  `test_devices.c` `test_app_restarts` (`SMLM_SAMPLE_RESTARTS_APP`), `apps.rb`
  `app_restart`.
* An app's processes as a step reaches them = `runtime/src/peers.h`
  (`smlm_peers_t`: slots w/ generation + `smlm_inbox_t`, slot of each service;
  `smlm_peer_at`, `smlm_peer_of_service` = the only way from a word to a
  process; `smlm_process_slot_end` = the only end (constant; owes
  `slot->cleanup` units), `smlm_peers_clean` = one unit of them (a registration
  slot w/ its due time, `SMLM_SCHED_CLEANUP_RECORDS` records, the object
  memory), called by engine.c `clean()` = a turn of a slot without a process;
  a new path into a process must test `slot->process`: an ended one keeps its
  inbox until the units reach it; what a new thing in a slot must do at an end
  = a unit here + a seed in `end_seeds` (`test_ends.c`); `peers.c` = a step of
  a send (`smlm_peers_send`: receiver found anew, walk, commit) and of a receive
  (`smlm_peers_receive`: head of the ring read anew, walk; origin + removal in
  the last), `smlm_peers_pending` = what prices a receive). The loader fills it,
  `smlm_process_block_start` a slot of it, `smlm_peers_begin` (peers.c) the next
  process, where `smlm_process_slot_can_begin` (relies on the cleanup); a
  process started without = alone (vectors, `differential_runner`). Test: `test_messages.c` (hand-built images,
  each dispatch strategy, seeds `test_messages_*_seed_*`); a send or a receive
  paused after each step, w/ what others do in between: `test_long_sends.c`,
  `test_long_receives.c` (its schema + shapes = words made w/ `SchemaTables::Writer`).
* Values of a device's parameters: one row of numbers wherever they stand (request,
  `smlm_binding_t`, record, `configure`); a string of bytes = its length in the
  row, its bytes in one run beside it (`strings`). In a request the high half
  `string_value` marks a length, the run follows the name (`smlm_request_of`,
  admission.c, judges the size). Settings (needs owned by the app): last
  entries of the table of needs, counted ahead of it under the header's feature
  bit `settings_feature`; policy names them by `SMLM_OWNER_APP`. A kind declares
  them by `type = "bytes"`, `setting = true`; no line of `[devices]` states a string. Writer: `Container` (`Text`, `~settings`); `smlm-inspect IMAGE` shows both, names in quotes. `need_count` =
  all needs, `smlm_class_needs` = those an instruction or a process has. In the
  record (bound.c) a device's strings follow its values in whole values
  (`smlm_held_values`, `smlm_held_strings`), and a row w/ `devices` 0 = a setting (`smlm_held_setting`).
  A unit's `check`: `smlm_units_fit`, after every need is bound. Tests
  `runtime/test/test_settings.c`; image writer `smlm_sample_settings_app`.
  A whole (`smlm_unit_t.whole`, 0 = part of none): `whole_differs` in the pass of `use_of`
  that looks for the identity, `one_whole` in `firmware_uses`. Tests + seeds
  `runtime/test/test_wholes.c`; an archive w/ `SMLM_BOUND_COUNTS_PASSES` calls the test at
  each pass over the record (`PASS` in bound.c), for a rule that is to cost none.
  A pad (`SMLM_SORT_PAD`): in a request its printed name, a string like any other;
  everywhere else the place of its entry in the board's table, no bytes in
  `strings`. `find_pads` (bound.c) looks names up, `contend` holds every thing that
  a device takes (its entry, its pads: `thing_at`) against what others take. Tests + seeds
  `runtime/test/test_pads.c`; fuzz: kind `PART` of `fuzz_container.c`.
  Declared by `type = "pad", end = "high"` (`Kind.pad_of`; that `Pin.output` has the
  end: `Kinds.with_product`), stated in a line by its name (`Device_table.stated_value`),
  its row of the kinds' C by `Kinds_c.sort_of`. `pull = "up"` beside `end` = the
  driver reads the pad too: `pad_breaks` finds the entry of `Pin.input` of the same
  name (policy must let a request name it) + holds the pull to its range; nothing of
  it is held or handed on. `optional = true` = a line may leave the pad out: a string
  of no bytes in the request (`Text ""`, `Device_table.request`), `SMLM_NONE` in a
  binding of policy + to the driver; `leaves_out` (bound.c) judges it by the firmware's
  kind, `pad_at` is null for it. Fuzz: kind `LINE` (its second pad). A test that copies a table of kinds
  (`test_devices.c`, `test_tables` of `test_pads.c`) re-points each such row to its copy,
  else every table is refused and its samples prove nothing.
* Devices (DEVICE): host's two tables = `smlm_config_t` `kinds` + `board`
  (smlmicro.h), kept by reference, checked whole at init
  (`smlm_device_tables_whole`, devices.c; `check_tables_apart`, engine.c).
  Policy's bindings: `check_policy` (before the image is read),
  `hand_devices` (loader.c: a device per need, from one read of the class's
  count, + its binding's parameters + end policy); `smlm_start` configures each
  held device once (`configure_devices`), `smlm_reset_devices` resets those alone. Held devices = `smlm_holding_t` in the process's block, in its slot
  (`smlm_process_slot_t.holding`): stays when a process ends;
  `smlm_process_block_start` writes the words 0 upward each time. Kinds of
  the needs = array in the app's tables, lent to `smlm_admit`
  (`sections.needs`), read by `smlm_code_need_kind`. Step + price =
  `call_device`, `operation_price` (steps.h), noinline, need (unit) + operation (byte after
  it) passed as one word. Tests: `test_devices.c` (each dispatch, seeds), tables +
  needs for others `sample_devices.h`, image writer
  `smlm_sample_devices_app`, needs changed inside a load
  `changed_classes.c`. A driver linked into a firmware -> its functions on
  `call_device:` in `stack_targets.txt`, its reset on `reset_tranche:`. A
  holder's end: one `reset` per device, a mandatory tranche each
  (`smlm_engine_mandatory` = the app's account); a restart in a test =
  `restart_limit` of `test_devices.c`'s app. Fuel of a run in
  which a process ends: `test/cleanup_fuel.h`.
* Scoped calls (OPEN, CALLC, CLOSE): admission keeps the three
  together (`closing_of`, admission.c); a mark of `smlm_regions_t` knows whose
  scope it is (`smlm_scope_*`, object.c), the device's row what is lent
  (`smlm_held_t.lent`, bounded by `lent_kept`, steps.h). Every read of an owner's bytes
  (LDW, LDBY, PUTV, a sent view) finds a loan through `owner_extent`
  (object_access.h; the rows = `smlm_objects_devices`), never on the short way. A
  fill's record = the writer's; the close of one tells the driver its count, or by
  `discard` that nothing is sent. A driver's functions = `smlm_scope_t`, `scopes` of its
  board entry (trap: a board whose kind has a fill needs all three). Tests: `test_scoped_*` in `runtime/test/test_devices.c`
  (`scoped_run` = one scoped call w/ parts before, in, after); reads =
  `test_lent.c`, fills = `test_fills.c`, both on the engine + drivers of `lending_bus.h`
  (two buses that overwrite what they took back, `run` of a hand-made program; every
  strategy + collect-always). A holder's ends
  inside them: `test_scoped_ends.c`, whose program asks its driver for each next
  step (`step_t`); the model's runs come from `tools/gen/device_traces.rb` (new
  run -> `DeviceRuns.tla`, its `.cfg`, a row of `run.sh`, `smlm_device_rows`) and
  are replayed over the shared bus below, an app for each slot of the model
  (`others_act` = the lines of host, hardware, clock, native code); a life ended
  at each step = `life`. An ALLOC
  collects nothing by itself: RESERVE before it does
* Watch of a device (WATCH) = `smlm_peers_watch` (TIMER's walk, `enroll_step`;
  the last step sets the watch + fires it), peers.c. Which device signaled +
  whose turn = `watches.c` (`owed` in the device's row, a walk from the one served last);
  row keeps process slot + registration slot (`smlm_held_t`), registration its
  device's word (`watched`), `unlink_source` = the one end of both. A driver
  signals: publish, `smlm_device_ready(&flag)`, ring the port's bell; flag =
  driver's word per place, named by the table entry's `.ready` (null = never
  signals), touched only in watches.c (`ready_flag` chokepoint). Source =
  `watch_source(e)`, last one; `serve_source` serves both of the engine's own;
  `smlm_engine_overruns`. Tests `test_watches.c`, over an archive of its own
  (`SMLM_WATCHES_INTERRUPTED`: a call between the steps of an observation):
  driver acts at every 3 points, model's runs replayed from
  `tools/gen/watch_traces.rb` (new run -> `smlm_watch_rows`). Clearing a flag
  late loses nothing (the attempt comes after); clearing one read as clear does.
* Timers of a process (TIMER, CANCEL) = `smlm_peers_timer` (a step of the
  message's walk, `pack_step` shared w/ the send; the last one takes the slot,
  arms, writes the token), `smlm_peers_cancel`, `smlm_peers_serve_timer` (all a
  tranche does; engine.c only charges it), peers.c; late arithmetic =
  `smlm_late` (ticks.h). A canceled marker at the head = receipt REMOVED: the
  receive's PC stays, price `receive_wait`. What a receipt means to the step = `received()`,
  inside the noinline `receive_to`/`receive_by`: a switch over receipts in the
  step itself costs the nRF54L15's switch loop its straight dispatch
  (`step_code_switch`), though no receive is in that loop, and a branch on it
  there costs the goto form payments (`step_code_goto`). Test: `test_own_timers.c` (tables, grants, dead
  markers, two apps, 20,000 random operations against a list); images + clock
  shared w/ `test_deadlines.c`, `test_replies.c`, `test_ends.c` = `timed_programs.h` (`host_t.step` moves the
  clock at each reading; `hosts_load` = several apps); both built by
  `smlm_deadline_test` + seeds in runtime/test/CMakeLists.txt.
* Reply targets (EXPECT, REPLY) = `smlm_peers_expect` (serial from
  `smlm_process_slot_t.serial`, which nothing sets back; address word = slot *
  `smlm_peers_t.registrations` + registration slot), `smlm_peers_reply` (walk as a
  timer's; target looked up in the last step alone), over
  `smlm_registrations_expect`/`_answer`/`_close`; a waiting target's serial lies
  where a pending one's arrival does. Self-reply is legal -> most cases of
  `test_replies.c` are one process; built + seeded beside `test_own_timers.c`.
  Traces: `registration_replay.rb` (steps X A N O B).
* A receive w/ a deadline (RECVBY) = `smlm_peers_receive_by` (peers.c: the
  receive, then the deadline only where the ring is empty; arms + removes its
  timer entry); SLEEP = `smlm_peers_sleep`, in the same entry, which every process
  slot has, a mailbox or not; DUE = `smlm_peers_instant`; a duration -> ticks only by
  `smlm_ticks` (`runtime/src/ticks.h`), an instant only by `smlm_instant`.
  Test: `test_deadlines.c`: hand-built images on a clock moved to each wake
  time, + the tables + ring steps of spec/mailbox (`smlm_timer_vectors.h`, by
  `tools/gen/timer_vectors.rb`).
* `compiler/`: all OCaml. `lib/tables/` = generated `Isa`, `Image`, `Trace`, `Codec` (+
  `*_types.mli`), lib `tables`, unwrapped: rule runs `gen.rb ocaml` into
  sandbox scratch dir, copies modules out. `lib/code/` (lib `code`,
  unwrapped, pure) = `Instruction` (opcode + the value of each operand of
  `operands opcode`, in the order written = order of the bytes; private,
  only `make` + `decode` build one; `value t operand`; `length` = the
  opcode's column; `layout` = each operand's place, read by `encode` and
  `decode`; decode checks the 3 encoding rules in rank order; new
  `Instruction.operand` -> exhaustive matches in `Asm`, `Dis`, `Emit`'s
  `made` callbacks, `test_code` value lists; code = plain `string`, bound
  `Image.max_code_bytes` checked by Dis, Asm, Code_sections), `Asm` (text -> code; syntax in design 8
  "Development loop"), `Dis` (code -> text; spelling in its header),
  `Code_sections` (one writer of code section + function table + root-map
  table, the bytes `smlm_admit` takes: functions (code + last slot + root
  maps by PC from entry) -> entries tile + map keys ascend by
  construction; key fields + entry size from `Image`; `Code_sections.t`
  private, made only by `write`),
  `Shape_section` (one writer of the shape section: per-kind `entry`
  carries only the fields spec/image `kind_uses` gives it, so unused
  fields are 0 by construction; entry x = shape ID x + builtins; equal
  bitmaps share words; no shape = no bytes; test `test_shape_section`
  states the words independently), `Schema_section` (one writer of the schema
  section, spec/image part 10: tables of the message descriptors + figures;
  `Schema_entries` (lib/emit) = `Descriptors` -> it, + `vectors` for
  `Layout.shapes ~messages`, `with_singletons` for `Constant_section.place`:
  shapes + singletons only a message names; `Driver.descriptors` = none until
  an operation takes a message; listing part `Message_listing`; read back by
  `tools/smlm-inspect` (`schema_text.h`, fuzz target `fuzz_schemas.c`; needs + settings
  `needs_text.h`, `fuzz_needs.c`; `--snapshot`: Snapshot, below);
  admitted by `runtime/src/schemas.c` (two forward passes at most: one counts the
  objects of a word for each four bytes, one every other at the table's greatest
  rate; same bound in spec/codec `counted_at` + `Codec_figures`; its pass record = `SMLM_SCHEMAS_SCRATCH_BYTES` of the
  working memory of a load whose image has the section); rules =
  spec/image `schema_rule`; held to spec/codec by
  `runtime/test/schema_admission.rb VERDICTS [COUNT [SEED]]` (VERDICTS =
  built `schema_verdicts`): cases, a forbidden sample per rule
  (`schema_samples.rb`: new rule -> sample there), random tables
  (`schema_hostile.rb`; 100 tables = 3 s of Strata), tables of vectors whose
  figures must not be below those of each vector's own rate
  (`schema_own_rates.rb`, by listing every choice), writer
  `schema_tables.rb`; fuzz target `fuzz_tables.c`, seeds `--seeds DIR`);
  walked by `runtime/src/codec.c` (`smlm_message_pack_first/next`: a step
  of the walk that checks + encodes into 256 bytes of the caller, at most
  `w->units` units (`spec/isa` constants `walk_*`, `walk_units.h`; counted in
  codec.c where the work is, checked by `pack_in_steps` of fuzz_messages.c); the place between two
  steps = `message_place.h`, kept in the bytes of a pending collection
  (`smlm_message_walk_keep/end`); a send gives it the mark stack,
  `smlm_objects_packing_room`, then `smlm_mailbox_append` copies + publishes;
  a test that wants the whole walk: `runtime/test/whole_walk.h`;
  elements of numbers + tags alone (`smlm_plain_bytes`) by `columns()`, a loop a
  field, here + in the decoder;
  table + limit only via `smlm_code_messages`; words of a table read through
  `codec_table.h`, shared w/ admission); `utf8.c` = RT's one UTF-8 judge
  (its rule = `characters` in basis/string.sml; the same digest in
  `test_utf8.c` + test_basis.ml `utf_8_digest`). Tested by
  `runtime/test/message_encoding.rb VERDICTS [TYPES [SEED]]` (built
  `message_verdicts`): spec/codec samples encoded, random types + values,
  words of them changed, against the encoder of `message_values.rb`; fuzz
  target `fuzz_messages.c`; seeds `SMLM_CODEC_SEED_*`, `SMLM_UTF8_SEED_*`);
  received by `runtime/src/message_decode.c` (`smlm_message_words` = the room to
  reserve, `smlm_message_decode_first/next` = a step of record in a ring's two
  pieces -> slots + objects, by the units of a send, its place
  `smlm_decode_place_t` kept by `smlm_decode_walk_keep`; steps never depend on
  where the ring ends) in a batch of the object memory (`smlm_batch_*` in object.h: add =
  finished object at the room's low end, open/close = constructor's object at
  its high end moved down when done, one publish; dropped = nothing to undo).
  Tested by `runtime/test/message_decoding.rb VERDICTS [TYPES [SEED]]` (built
  `record_verdicts`): spec samples, encodings of random values, each short one
  cut + changed at every byte, against its own `RecordReader`; re-encoded by
  `textless_codec.c`; fuzz target `fuzz_decode.c`; seeds `SMLM_DECODE_SEED_*`,
  `SMLM_OBJECT_SEED_BATCH_*`); the ring they lie in = `runtime/src/mailbox.c`
  (`offer` = room + place, `publish`, `head`, `remove`, `mark`; not `ring.c`, a
  producer's queue), tested by `test_mailbox.c` + `mailbox_replay.rb STEPS`
  (every step of spec/mailbox's scenarios on a ring; seeds
  `SMLM_MAILBOX_SEED_*`),
  `Image_word` (packing shared by the section writers), `Container`
  (one writer of header + directory + CRC around them: version 1
  values + layouts from `Image`; kinds 1-7 in ID order, sections packed
  4-aligned after the directory, no debug section, 0
  process classes; whole-image fixture = `spec/bytes/schemas_every.hex`,
  checked by `test/test_schema_section.ml`; quota section = message limit + shared heap's range
  (`shared_heap_bytes`, `least_heap_bytes`; always there, zeros where no class shares), then the class table (heap 0 = the shared one; `smlm_class_at` gives the share + `shares_heap`), the restarts, the needs of devices and their
  names (`smlm_need_at`; fixture `spec/bytes/devices_every.hex`): `quota_rule` in spec/image, judge
  `smlm_quotas_stated`, which gives the limit it judged; compiler's one source
  `Manifest.t.max_message_bytes`; C test w/ hand-made sections: `least_quotas.h`; `Driver.image` = bytes `smlmc build` writes).
  `bin/cli.ml` = argv -> answer (`output` = `Nothing` | `File` |
  `Image {sources; image; kinds; beside}`, stdout, stderr, exit status; reads
  only via the `read` it is handed), its table = every `smlmc` subcommand:
  `build [--listing LISTING] [--places PLACES] [--debug] [MANIFEST] SOURCE IMAGE`
  (options anywhere, once; PLACES = `lib/driver/project_places.ml`, lines of the
  project file by need (w/ `KEY=VALUE` of every parameter, defaults too) + class,
  read by `tools/smlm/places.c`), `asm SOURCE CODE`, `dis CODE`, stubs naming
  their plan item (exit 2); exit 0 done, 1 input refused, 2 cannot carry
  out (usage, no verdict), 3 internal error (incl. the verifier refusing
  smlmc's output); `bin/smlmc.ml` = executable edge, the only file I/O
  (Unix read w/ limit; output via `PATH.partial`, created w/ `O_EXCL`,
  renamed when closed; an `Image`'s partial (+ the listing's) written,
  the image partial judged by
  `smlm-verify` found beside the executable, links resolved
  (`Verifier.beside`), before
  any is renamed, all removed on refusal / no verdict / a failed rename;
  two of source (`stat`), outputs + partials (`lstat`) = one file (dev + inode;
  `named_twice`) refused, the source before anything is written; a
  stale partial named by role (`Cli.role`); a failed write = exit 1).
  `lib/driver/` (lib `driver`, pure; M4.6c) = `Driver.program Driver.chosen ~path text`; many builds of one program: `Driver.prepared`, then `Driver.build options` (`Driver.options` = `search` + `order` + `merging` + `arity` + `value_calls` + `switches` + `ranges` + `sinking` + `coalescing` + `bit_tests` + `closures` + `branches` + `additions` + `calls`, each w/ its off switch: `Compare_chain`, `Ssa_order`, `Emit_every`, `Keep_arity`, `Known_names`, `Keep_switches`, `Ignore_ranges`, `Keep_places`, `Keep_moves`, `Each_rule`, `Keep_closures` (`Give_code`, the choice, compiles the program w/ functions as code, made after the program as written passed every check: `first_build`, `with_functions_as_code`; `Driver.gives_code t` = that one was compiled; the listing's last part = its instances, + the refusal where it was given up), `Compare_then_branch`, `Load_constant`, `Keep_calls`; a program refused in or after match compilation is built again by one rule (`in_order`) over `Driver.choices_given_up`: all on, then w/o each alone, then the same w/o the first; first w/ its code + copies, as far as `repeats`, then as written w/ every call kept; new switch that can take slots or code = one entry at the FRONT (then every build of the compiler w/o it is still tried) + its off setting in `Driver.plainest` (every option named: compiler asks); `test_simpler_builds` holds the two together + has programs that fill a frame; `first_accepted` runs the builds (an app's `stack_bytes` is held inside: `classes`); all refused, or the `Work` of the program at its end = the refusal of the first as written; `decided` keeps the trees of a program for the builds after; combinator expansion has none: part of the core program)
  = source -> abstract `Driver.t` (`Driver.sections`; `Driver.listing`,
  made only on request, M4.9), every stage in order (Basis first, entry
  `main`, self tail call `Jump_to_entry`, `Heuristic` columns), each
  refusal `Refused` (program) or `Internal` (a validator /
  `Internal_error`); `Driver.max_path_bytes` bounds the source path.
  Kinds of device: `Kind.read` (`lib/kind/`, below `lib/basis/`, w/ `Toml_table`) = one TOML declaration ->
  canonical form (every list in name order, the words of a closed list as listed: place = the
  number of an operation / error case / parameter / end policy / word) +
  identification (`told` = the text digested: no range, default, identity, setting;
  what is not in it changes no identification); `Basis.kinds ()` = the release's;
  `Kinds` = those + a product's (`smlmc build --kinds FILE`, judged; the program is not told of
  them). Tests `test/test_kind.ml` (one change / one fault at a time),
  `test/fuzz_kind.ml`, random declarations `test/kind_gen.ml`.
  Every TOML text = `Toml_table.read ~path`; refusal = `FILE:LINE:COLUMN: ...`
  (line by parsing openings again, column = the key on it); a judge that needs
  more than the text (types, kinds) keeps the table and runs under
  `Toml_table.judged`. `[devices]` of a project file: `Device_table`, judged in
  `Driver.app` against the entries' devices + kinds -> each need's request; the
  key words `at`, `end` = `Kind.name_key`, `Kind.end_key`. Tests
  `test/test_device_table.ml` (each refusal by its whole text; hostile tables).
  `[bluetooth]`: `Bluetooth_lines` (`Manifest.read`: the lines alone, each held to
  `spec/bluetooth`) -> `Bluetooth_needs` (against what the entries take: requests, the
  setting, the listing's part); `Project_needs` = the one place that divides an app's devices
  among the tables (by kind name). `[store]`: `Store_lines` -> `Store_needs` (the key = `Sha1` of the
  project's name, `Toml_table.name_untrusted`, and the value's; held to `spec/store/cases/keys.dl` by
  `test/test_store_lines.ml`). `Taken_line` = what both share: a line against the fields that entries
  take, its refusals, a request by parameter names. Identifiers `Bluetooth_identifier` (over `Sha1`), the
  packet whose size is the fit `Bluetooth_advertisement`; both held to `spec/bluetooth/cases` by
  `test/test_bluetooth_lines.ml`, whose first argument is that directory. A new parameter of the
  two kinds = a case of `of_characteristic` / `of_advertisement` (missing: internal error on every
  build that has such a line). Whole program: `test/end_to_end/bluetooth/` (`Suite#bluetooth_built`).
  C of the kinds: `smlmc kinds [--kinds FILE]... DIRECTORY` (`Kinds_c.files`,
  pure; `Cli.kinds`; written all or none by `Smlmc.all_files`): a header per
  kind, `smlm_kinds.{h,c}` (the table), `smlm_kinds_fake.{h,c}` (adapters of
  the fake driver, `runtime/fake/`). A name = `constant` / `lower` ROLE parts,
  never written by hand; a new role or fixed word -> `fixed_words` in
  `fuzz_kind.ml`. Compiled + run: `test/end_to_end/kinds.rb` (fixtures +
  `firmware.c`, `radio.c` in `kinds/`; random ones from `test/kind_samples.ml`).
Field runs: `Field_runs.together` (`lib/emit/`), called by `Emit` over each stretch of written instructions: LDF/STF side by side on one base slot + shape, neighboring
  words in neighboring slots -> LDF2/LDF3/STF2/STF3 (one judgment of the object); off = `Emit.Fields_apart` (`Driver` `fields`).
  Runtime: one funnel for every count (`row_run`, `near_load_fields`, `heap_store_fields`; count = span of the row's A).
  Before them `Field_additions.together`: LDF, ADDOI, STF of one field in one slot, constant -128 to 127 -> ADDOF; off = `Emit.Add_apart` (`Driver` `field_sums`).
  After them `Move_pairs.together`: two MOV side by side -> MOV2 (second reads what the first wrote; price = both); off = `Emit.Moves_apart` (`Driver` `move_pairs`).
  Last `counting_and_branching` (`Emit`, over items, after jumps are straightened): ADDOI + JLT of its sum -> ADDJLT; test reached from elsewhere (loop head) stays,
  the step holds a copy; off = `Emit.Count_apart` (`Driver` `counts`). It fills the nRF54L15's loop RAM: 11,264 of 11,264 bytes (`nrf54l15_sections.ld`), next step in the loop needs room first.
  `bench_counter --starts` lists no addend.
  Traps: `test_emit.ml` listings are built with `Add_apart`, `Moves_apart`, `Count_apart` and `Fields_apart` unless `~fields`, `~counts`; a seed that counts LDF or STF does the same.
Depth of calls (`lib/emit/call_depth.ml`): from the emitted code (`flow` call/tail
  of the opcode table) + the closures of the image by type (`Ssa_check.closure_type`),
  for each function the most words of stack, its chain, or the call w/o bound.
  Read by `Driver.stack_of` (stack left out), `short_stack` (warning, `Driver.warnings`),
  `Project_listing.stack_origin`; exact for each kind of call: `end_to_end/stacks/*.sml`
  (+ one word less faults, `apps.rb` `derived_stacks`); `differential.exe` runs each program
  on its derived stack (`differential_runner -s WORDS`). New instruction that makes a frame
  = its `flow` in `spec/isa`, nothing here.
Merging equal functions (M5.11): `Emit.program search merging ...` builds each
function's `form` (emission's items before encoding; a call = `Call_named`,
callee unnumbered) once; key = text of layout (closure first, param + result
word kinds) + last slot + each item w/ its origin, callee spelled by
`Merging.callee` (`Self` / `Member` of a cycle / `Class`); `Merging.kept`
(Tarjan, callees first, one `Map` lookup per function) gives each function the
lowest of its class; IDs = place among functions emitted; `program.function_id`
feeds calls + `Shape_entries`. `duplicate_bytes` = code bytes of emitted
non-kept functions (0 merged; listing size part prints it). Trap: a function
called once is inlined, so merging tests call each instance twice and check
two instances exist. Tests: `test_emit.ml` "merging" (each key part + figure,
each test's comment names its seed).
  `Listing.text` = design 17 listing: `slots` (Slots_print), `code` (each
  function's bytes decoded by `Dis.instructions`, `Dis.line` text, after
  `;` the source chain `Place.chain`, each place `LOC in FUNCTION`, copies' calls after `inlined at`), `placement` (= placement
  report of design 5: one line per code-section PC holding an
  `Emit.func.allocation_sites` and/or `closure_sites` entry: the heap / a
  region described by its binder (`Core_name.region_described`: block,
  function passed it, while; never the listing name `r.N`, which may be
  invented) named by the program / checked, object bytes incl. header
  (`Layout.object_bytes`) or "length computed", closure kind, source
  chain), `size` (bytes per function,
  section words/entries/bytes, admission's working memory). Allocation sites recorded by emission
  (`Emit.allocation_site`) right before the step whose opcode the ISA
  prices `Creation`, checked there against the operation's placement
  (heap ALLOC/ALLOCN, region ALLOCR/ALLOCRN, checked TRYALLOCRN); not in
  the merging key (opcode decides class). Only way to get the report:
  `smlmc build --listing`. Goldens: test_cli "the placement report", "... names no invented
  region" (+ escaped-path case); merged class: test_emit "a merged class
  keeps one allocation site". Region binder (`Core_name.region_binder`:
  `Block name` / `Parameter` / `Loop`) set by lowering; Locality_diagnostic
  describes origins through the same function. Text, not an interface. Source map = per
  instruction `Emit.func.origins` (fn-relative PC, `Place.t` = span + function
  written in + `entered_at`, the call a copy was entered by; `lib/ssa/place.ml`;
  made in `Ssa_build.in_place` alone, carried by every later pass; copies marked
  by `Core_name.given_to_call`); `Driver.stop` = what a stop shows from its frames'
  PCs (the runner's `at PC...`); emission's one item writer
  `put ~at` takes the place (SSA instruction / block / switch span; a
  stub keeps its switch's); golden `switch_stub_listing` in test_cli. Listing raises
  `Internal_error` if a decoded PC has no origin (total by check;
  `test_emit` seeds a dropped origin + runs it over generated programs).
  Golden: `test_cli.ml` `sum_loop_listing`; e2e builds w/ `--listing`,
  compares listing bytes too. Debug section (source
  map, `--debug`; never in a default build) = spec/image part 11; writer
  `compiler/lib/code/debug_section.ml` over `Place.reached_by` (a place's
  call even where built in place; `Place.chain` = what a stop shows, less);
  one reader `tools/smlm/source_map.c`, words `fault_words.c` (host `smlm` +
  `smlm run` + the page's module; a board's faults + refusals `program_words.c`; of heaps `heap_words.c`, w/ the range a board's figure must be in),
  tests `test_source_map`, `test_heap_words`, seeds `SMLM_BOARD_SEED_*`, fuzz =
  `fuzz_board_text`'s fourth reader; lines vs the optimizer:
  `compiler/test/end_to_end/fault_lines.rb BIN WORK`. Callers of a fault:
  `smlm_health_callers` (kept over a restart; test `test_restarts` `test_callers_*`)
  -> report lines `caller`; place + callers of a LIVE process (idle engine: where it
  waits) = `smlm_health_place` (`test_place_of_a_wait`; read from its stack, nothing
  kept) -> `wait_say`. Devices an app holds (field, entry, values) = `smlm_health_device`
  (`bound.c`; `test_devices` `test_told_of`).
  Snapshot: layout = `spec/snapshot` (`smlm_snapshot.h`; the one source w/
  `decoders:` in `tables.rb`: `smlm_snapshot_get_*` beside `_put_*`); writer
  `runtime/src/snapshot.c` (own archive member; reads the engine by accessors
  only; `heap_use.c` beside it: a runtime object is linked whole, so an accessor
  only it needs goes there, not into `engine.c`), checksum `snapshot.h`; reader `tools/smlm-inspect/snapshot_text.c`
  (image by size + checksum of its code; places by `source_map.c`, a fault by
  `fault_words.c`). New field: spec, both sides, `SMLM_SNAPSHOT_BYTES`
  (`smlmicro.h`; static assert). Tests `test_snapshot` (engine),
  `test_snapshot_text` (text, every cut + bit), fuzz `fuzz_snapshot.c` (byte 0
  bit 0 = records resealed first, else nothing gets past the checksums); seeds
  `SMLM_SNAPSHOT_SEED_*`, `SMLM_INSPECT_SEED_*`.
  `host/` (lib `host`, the only compiler lib w/ I/O) = `Spawn.run` (the
  ONE way to run a program: argv, no shell parses it, no PATH lookup,
  explicit environment, stdin null,
  stdout + stderr one pipe bounded, deadline -> SIGKILL) + `Verifier`
  (`run` + pure `judge` of smlm-verify's three answers; printable ASCII
  only relayed). `test/test_host.ml` runs `test/spawn_stub.exe` (also
  copied as a refusing `smlm-verify` by the cram test).
  End-to-end: `make check C=end-to-end` stages `$BUILD/bin/{smlmc,
  smlm-verify}` (dune + the `plain` CMake build) and runs
  `compiler/test/end_to_end/run.rb`: each `*.sml` there built twice
  to `.smlb` images (+ listing), admitted (the RT container reader reads
  each, admission takes its code + functions + root maps), byte-identical;
  each image w/ >= 2 root-map entries also faulted by
  `end_to_end/root_map_fault.exe` (first two entries swapped, CRC redone,
  layout read from `Image` + the image's directory) and must be refused
  `map_keys_not_ascending, map entry 1`; >= 1 program must be faulted
  (`live_references.sml`: reservation, two continuations, ALLOCN). Dune
  tests can't reach the CMake build, so admission is tested only there.
  Differential (M4.8a): `make check C=differential` builds
  `test/differential.exe` (dune, not `@runtest`) + the RT plain build's
  `differential_runner{,_seeded,_seeded_nan}` (`runtime/test/differential_runner.c`,
  args FUNCTIONS CODE SHAPES CONSTANTS ROOT_MAPS ENTRY [COUNTS], section files as smlmc writes them;
  every run also counts instructions started per PC, must equal the first run's (else
  `disagree: ... instructions started at pc`); COUNTS = file of `PC COUNT` lines of the first run;
  builds of each program beside the choice: twelve off switches alone, `kept` (as
  written, every call kept), `many_copies` (copies at the `generous` figures, code
  within `Program_gen.figures`) and one of seven of
  `others_of` (among them `sequences`: neither family), by the text's
  digest (three more builds, not nine); the last three name `closures` +
  `calls`, whatever the defaults; a fault's place under each build vs a run as written, + w/ copies the
  calls around it (the same build w/ every call kept is made only where the run as written shows
  others): `compare_shown`, `stopping_programs`, `stopping_codes` (a given `fn`);
  closure counters = `closure_counts` in `differential.ml`: `Driver.closure_sites`
  (`Emit.closure_site` by code-section PC: built + captures, closure call, wrapper bounce) x
  those counts, captures as a histogram by capture count; wrapper = `Core_name.wrapped` (set by
  lowering's `push_code ~wraps` on the last `fn` of a function used as a value), bounce = its
  TAILCALL to that function; counting test `closure_counts_hold`;
  result line ends `fuel F loads L resolutions R tests T` = the run's window loads, owner
  resolutions, range tests (engine's `smlm_call_work_t`, summed over the run's calls; every
  mode + schedule must give the same, else `disagree`); harness: `run_vm_working` -> `work`
  record, `counted_run` -> (compiled, PC counts, work, returned words); counting tests of
  window loads `window_counts_hold` (figures = upper bounds; comparisons = started
  EQ/EQ64/LT/LTU/LT64/LTU64 by PC via `comparisons`);
  then once more collect-always, single steps, under the root-map check
  `runtime/test/shadow.{h,c}` (test-only shadow of stack-word kinds from each step's writes;
  a creation's reads = `smlm_code_creation_inputs` (admission's span rule), so a closure of
  no captures, `ALLOC rA,r0,s`, reads no slot (trap: its B, kept at zero, is no read, so
  slot 0 may hold a dead reference outside the map); cases + seed `test_object_seed_shadow_forgets` in `test_object.c`),
  stopgap `differential_runner_stopgap`; never staged in `$BUILD/bin`);
  2000 `Program_gen.generate ~floats:true ~objects` programs, `objects`
  drawn per program (seed 4808; w/ objects a top-level `val` calls no
  function, so w/o objects keeps build-time calls compared)
  + `written_programs` + `stress_programs` (churn loop of lists, vectors,
  arrays, refs, closures; a retained graph: tree kept in a local,
  array, ref + closure list across collections); written: (floats at NaN payloads, zeros, infinities,
  subnormals; w/ Basis, each <= 12 result words = a call's limit, else
  refused): evaluator (`Eval.program ~entry:main`, `main` from the env: `main ()` at run time,
  a program given a writer: `~writer:(Writer.make ~capacity)`, bytes from `Writer.contents`;
  `~basis:[]`; written: `Basis.declarations ()`) vs
  `Driver.program`, both `Emit.switch_search`es, both `Emit.block_order`s, both `Emit.merging`s + `Keep_arity` + `Known_names` of `value_calls` + `Keep_switches` + `Keep_moves` (each off switch run only where its `runner_input` differs: all five sections the runner gets, compared by `same_runner_input`, never `Driver.sections` alone (shape links + constant bytes would be missed); seed `rerun_decision_bites`; an off switch's no verdict (resource stop; its refusal fails) where the chosen build agreed = the program's no verdict, kind prefixed by the switch, in the 10% share; written programs fail on it; merged build's duplicate bytes must be 0, unmerged sum printed) -> runner `FUNCTIONS CODE SHAPES CONSTANTS ROOT_MAPS 0` (main = function 0; SHAPES empty when none).
  Words decoded by main's result type via a `Layout` the harness builds
  from the generator's datatypes (never lowering's constants); floats
  as bit patterns (`real` low word first), compared bit for bit;
  non-canonical word = failure; resource fault = stopped earlier;
  no-verdict kinds counted, run fails above 10%; QCheck shrinks a
  failure to its smallest program. Seeded runner must say modes
  disagree. Float programs (M4.13c, `test/float_programs.ml`): every
  `spec/isa/float_vectors.txt` line the Basis names an op for + bit-op,
  computed-twice, every other `Real`/`F32` member, each as `fun stepN`
  applied by a top-level `val` (build-time constant) and in `main`;
  evaluator + VM each vs the written pattern (not vs each other);
  overflow -> fault in main, build refusal at top level. Seeds: runner
  `_seeded_nan` (`SMLM_STEPS_SEED_NAN_TEST`, steps.h) and a Basis w/
  `F32.~` as `0.0 - x` (evaluator only), each caught by exactly its one
  expected failure line. Forged views (`forged_views_hold`): views the
  compiler never makes, run through compiled matchers by rewriting the
  one `LI` (not followed by `LIH`) that loads the top-level subject's
  length (`forged_input`; a program w/ zero or two such `LI`s fails, so
  pick an owner length no other `LI` loads); each forged run vs its
  `forged_end` (Bounds or a value), the well-formed program vs the
  evaluator first; each program needs one forged run ending unlike its
  well-formed run (proves the right `LI`). Seed: runner
  `_seeded_start_only` (archive `smlmicro_window_seed_start_only`,
  `SMLM_STEPS_SEED_START_ONLY`) must give each view w/ `starts_inside` a value.
  Only lengths forged (tracker `forged_view_offsets`). Ad hoc:
  `differential.exe [--workers N | --job NAME] RUNNER SEEDED NAN_SEEDED START_ONLY VECTORS
  MATH_VECTORS SHORTEST_VECTORS BIT_VECTORS TELEMETRY DIR [COUNT]`.
  Run in jobs (`jobs` in `differential.ml`: one per group of written programs, per
  pinned count, + one per 100 generated programs), each a worker process
  (`--job NAME`, own dir `DIR/NAME`, deadline `deadline_seconds`), `--workers` at a time (make:
  `DIFFERENTIAL_WORKERS=`; default a quarter of the cores, 1 to 8); reports printed in job order,
  counts summed (`Jobs`, `test/jobs.ml`: thread map, worker's closing lines; also
  used by `Smlnj_oracle`). A failed job is named, the others still run, so a pinned
  count that is off hides no result. New group = one line in `jobs`. One group alone: `--job closure-counts`.
  Counts = `tally KEY`, never a global ref (lost between workers). `check` prepares a program
  once (`Driver.prepared`) and makes every build of it (`Driver.build`): the front end +
  instantiation are most of a build. The runners link `smlm_test_base`, not `smlm_unit`, so they build w/o the vectors.
  SML/NJ oracle, level 1 (M4.14a-b, design 18): `test/smlnj_oracle.ml`
  (public bindings from `Infer.program`'s env minus `Initial`'s;
  classification check; `Primitive` structure written from
  `Initial.basis_environment`'s `Primitive` (substructures,
  compiler-made datatypes, no-value types as `unit`, build functions
  left out); SML/NJ via `Spawn`; framed answers by byte length,
  `read_answers` = only reader; untrusted text only via `shown`).
  SML files `test/smlnj/` (`shim.sml`: `NJ` = SML/NJ's own structures,
  sized types (`i32` = SML/NJ `int`, stand-ins `i8 i16 u16 f32`),
  `result`, `Shim` helpers; `oracle.sml`: fault mapping (`Domain` only
  via `Oracle.conversion`), printers (`Oracle.int` = `i32`: outside 32
  bits -> fault `Overflow`), `observe`; `classification`: `NAME VERDICT
  TEXT`; `pair_no_nan` = no NaN inputs (reads a float's sign/bits),
  `pair_small_ints` = ints a few units (an int is a count allocated); `pair_crossed_counts` = chosen
  counts + every combination of the arguments).
  Cases: `test/smlnj_inputs.ml` generates them from each paired
  binding's type (`Types.view`; type variables at `i32`; edges + draws
  from `seed` and the binding's name; callbacks via `Oracle.callback` +
  `Oracle.pick`; reals written as `Oracle.bits HEX`, printed by
  encoding; printers from the result type); a type it lacks samples or
  a printer for fails `test_smlnj` naming the binding. Load order:
  frame, shim, Primitive, oracle, `unbound.sml` (each unqualified
  classified name shadowed by `Oracle.Unbound`, so only the Basis can
  define it), `Basis_text.files`, `pairings.sml`, `cases.sml`; each file
  but `cases.sml` ends w/ a load mark (`Load_mark`), so SML/NJ stopping at a load error fails as
  `Not_loaded FILE`. `compare_parts` takes only `qualify`'s `qualified`:
  the cases in parts of `cases_per_part`, `runs_at_once` SML/NJ runs at
  a time (both + the per-part deadline in `smlnj_level1.ml`); a failing
  part is named (`part 2 of 6 (1500 cases, A to B)`), the others still
  report. Trap: SML/NJ compiles top-level declarations w/o a `;` between
  them as one unit; a large one costs far more than its parts.
  New Basis binding -> `test_smlnj` (in
  `@runtest`, no SML/NJ) names it until classified; a pairing's type is
  checked only by the SML/NJ run. Trap: change to `basis/` or to
  `Initial`'s `Primitive` -> run `make check-smlnj` (the stub loads
  anything).
  Run against SML/NJ: `dune build
  @compiler/test/smlnj` = `make check C=smlnj` (in `make gate`; `sml`
  from `$SML` or PATH, missing -> fails; not in `@runtest`). It also
  runs design 18's seeded faults on real SML/NJ (`smlnj_level1.ml`). `smlnj_stub.exe` (env `SMLNJ_STUB`) fakes
  failing SML/NJ (`MODE@BINDING` = only the run w/ a case of BINDING). Floor 2026.3 (`Smlnj_oracle.floor_version`, plan 2;
  older releases swap PackReal64's byte orders; 110.x < year-numbered).
  Host w/o a release at the floor (FreeBSD): `make gate
  SMLNJ_NOT_RUN='<reason>'` -> `check-smlnj: not run: <reason>` + gate
  summary `make gate: not run: check-smlnj: <reason>`; unset/blank/
  env-only (command line only counts) -> runs, missing/unqualified
  fails. Both paths: `make check-smlnj-status` (`test/smlnj_not_run.rb`,
  in `make gate`). Gate verdict = make's exit status. `test/test_cli.ml` =
  Alcotest + QCheck (fixed seed, fake reader; build refusals per stage); `test/test_code.ml` =
  programs of design 9 + spec/isa, one encoding, every first unit vs
  encoder-built oracle, refusals, asm errors, round-trip property;
  `test/fuzz_code.ml` = asm + dis fuzz targets; `test/fuzz_target.ml` = one
  target of a reader (`make soak`: `QCHECK_LONG=1`, 100x its count, other inputs by `SOAK_SEED`); a finding = a case of the reader's test;
  `test/negative/` = negative compile
  tests (`expect_error.sh` compiles each sample w/ the build's `ocamlc`
  against the `.cmi` dirs its dune rule lists: a new lib's samples need
  its dir added; needs `(* expect-error: TEXT *)` first line; OCaml
  wraps a type error over two lines, so TEXT = one line of it);
  `test/smlmc.t` = cram
  golden of binary (files, stdout, stderr, exit status).
  `lib/syntax/` (lib `syntax`, unwrapped, pure; M3.1) = FE reading:
  `Internal_error` (the compiler's one stop funnel for impossible states;
  here, the lowest lib, so every lib above reaches it; only the CLI
  catches `Stop`), `Span` (file + line + byte column from 1; `file` =
  `Source_text.path`, the path as given (Basis `basis/NAME`), one shared
  value per file (`pos_fname`); `describe` = `FILE:L:C`, path escaped;
  a test builds one w/ `Source_text.path "test.sml"`), `Infix` (the fixed infix set, its
  spellings + design 4 meanings), `Annotation` (the closed set `@noheap`, `@noalloc`,
  `@nosuspend`; names reserved), `Source_text` (string + char literal
  contents + source file paths, abstract: valid UTF-8 / one byte / any
  bytes; only text out = `escaped`/`escaped_character`/`escaped_path`,
  printable ASCII; raw print won't compile,
  `test/negative/print_*_literal.ml`, `print_source_path.ml`), `Ast` (type-only
  `ast.mli`: SML core w/o exceptions + structures + signatures
  (`Structure`: `Struct` body or `Alias` path, `ascription` = `:` or `:>` + signature; `Open`;
  `Signature`: top level only, by grammar), every node
  `{desc; span}`; `Fun` keeps its annotations; no name spells an infix identifier: `op +` =
  `Operator`, `op :: p` = `Pat_op_con`), `Lexer` (`lexer.mll`, ocamllex; quiet: answers
  `Token`/`Problem`, refusals of design 4 w/ replacement named, a
  qualified name ending in an infix identifier among them; `where`
  unsupported; `include S T` = two `Include_spec`s;
  `datatype t = datatype A.u` = `Datatype_replication(_spec)`;
  `*_types.mli` hold answer types; `@` + word = annotation only if the
  word names one, else the rule gives the word back and answers append;
  `val*` one token only w/o a symbolic char after `*`, else `val` + the
  rest given back (`val*?` = `val *?`); `exception`/`raise`/`handle`
  refused one each, text naming the replacement),
  `Parser` (`parser.mly`, Menhir
  `--table --strict`: a new unresolved conflict fails the build; header
  lists each precedence resolution; a `fun` clause guard =
  `exp_over(guard_infix_exp)`, the expression grammar w/o `=` in its
  infix chains, a distinct nonterminal so LALR keeps its states apart
  (trap: a `%prec` on `exp` instead leaks the reduce into every
  expression, and only `--canonical` hides it, at twice the tables);
  a guarded clause whose body opens w/ an operand of `=` refused
  (`Guard_equality`); `Pretty` parenthesizes guards + guarded bodies; reads design 4's refused core forms
  (rebound infix, infix-form clause, constructor `op`, `val ... and rec`,
  top-level expression; `val*` outside a `let`, w/ `and`, w/ `rec`) only
  to refuse them: action raises
  `Grammar_refusal.Refused`, `Parse.drive` turns it into the error; new
  refusal = constructor there + text in `Parse.refused_form_text` + case
  in `error_cases`), `Nesting` (depth bound), `Parse`
  (entry `program ~path text`, tests pass `~path:"test.sml"`, so
  goldens read `test.sml:L:C`; size bound 1 MiB, UTF-8 check, lexer + parser via Menhir's
  incremental API, nesting bound 1000; a syntax error at or right after
  an annotation = misplaced annotation, reported at it; `Unexpected`
  holds `Lexer.token_kind`, never the token, so `describe` can quote no
  source text: `test/negative/unexpected_*.ml`),
  `Syntax_help` (`error.help`, from the tokens of the text read once more after
  an error: open bracket or `let`/`struct`/`region` whose closing one the whole
  text lacks, the `in`, `then` or `else` that a phrase lacks (`lacking_words`), the `=` of a
  function (`missing_equals`), the `:` of a field (`lacks_colon`), a foreign comment around the error, a foreign spelling at it;
  whether an expression, pattern or type stood there = ask the grammar's state
  (`takes`, `Parse.takes`), never a list of the words before; matches on
  `spelling`, since a wildcard over `Parser.token` is fragile), `Other_language` (the one closed table of what C, Python,
  JavaScript spell otherwise + its texts; also `Unbound`'s; a new entry only
  where its text is true in every program that can meet it, + a golden in
  `test_first_mistakes.ml`),
  `Pretty` (tree -> text that parses back; every infix operand
  parenthesized), `Excerpt` (the source line of a place, marked: the one
  funnel for a source's text; Cli prints it after a diagnostic's one line,
  `Driver.refused.place`). Tests: `test/test_syntax.ml` (structure via Pretty,
  spans, corpus + QCheck round trip, exact diagnostics, size/depth
  bounds), `test/fuzz_syntax.ml` (parse fuzz target), helpers lib
  `syntax_testing` (`Strip`, `Ast_gen`, `Corpus`). Run just these:
  `opam exec -- dune build --root . --build-dir $BUILD/compiler
  @compiler/test/runtest` (dune reruns only changed tests). Trap: a
  grammar change -> rerun Menhir w/ `--explain` in a scratch dir to see
  a conflict's derivation; `.conflicts` never in tree.
  `lib/typing/` (lib `typing`, unwrapped, pure; M3.2a + b, M3.3) = HM
  inference (work bound: `Infer.written` alone elaborates an `Ast.ty`
  and charges it, `Infer.structure_at` alone walks a source path and charges
  it, `charge_specified` = a specification's names; a new form goes
  through them, never beside them; a declaration's path = `Qualified_name`,
  spelled only in a message):
  `Types` (abstract `t` read via `view`; mutable vars, level-based
  generalization; `unify`/`close`/`instantiate`/`apply` answer
  `Within`/`Beyond` (depth bound 2000, step budget 20M); `close`
  = the one place the value restriction acts; `describe` names vars
  `'a`.. per message (an overloaded var prints as its default), cuts
  large types; `tycon` = `Builtin` (`Integer I8..U64`, `I32` = int;
  `Float F32|F64`, `F64` = real; `integer_form` = bits + signedness, the
  one statement of an integer type: `integer_range`, match_check's value
  count + examples, scalar's width derive from it) or `Datatype` (stamp
  per declaration, `nullary_enum` = design 4's, one or more nullary
  constructors); overloads: `overloaded cx use` = var carrying its
  `use` (site `Overloaded` of an `Overload.t` = an operator's operation,
  `~` or `abs`; or an integer/word literal; + span), never generalized;
  `admitted` = the one table demand -> families; unify refuses a type a
  use does not admit (`Not_admitted`) or two vars no type admits both
  (`No_common_type`); a var w/ an `=` use keeps that `=` on its link so a
  later clash names it; selections: `pending_record` = var for a record
  type known to have some fields (`#lab`, `{x, ...}`), unify requires
  them of a record/tuple + merges two, never generalized (nor its field
  vars), solving it notes the selector on the link (`fixer`); every var
  made is logged per top-level dec: `settle_pending` (word lit -> u32,
  `/` -> real, else int; only-`=` -> `No_default`; pending record ->
  `Record_unknown`), `close_declaration` (rest -> unit); annotation
  type vars: `rigid cx name` = var nothing solves (an unbound var links to
  it; no overload, `=`, selection), generalized as any; `Unguarded` lists
  a dec's annotation tyvars outside nested `val`/`fun` (a `let`'s decs
  guard theirs); Infer `with_type_variables` binds the new ones + the
  ones listed after `val`/`fun` (a listed name rebinds an outer one, as
  SML/NJ) at the dec's inner level (scope `cx.type_variables`),
  `check_type_variables` refuses one its close left free in a bound
  name's type, not a wildcard's (`free_in`); `Record` view =
  closed, label order, labels 1..n become
  `Tuple` (`record`); no abbreviation type: a scheme = a type name's
  definition, `apply` expands it), `Value_var` (binder identity + span),
  `Constructor` (datatype + index; `of_builtin` = the one list of the
  initial datatypes' constructors (bool list option result);
  `of_datatype` = a declared datatype's, which `Types.constructors`
  carries; `redeclarable` = allow-list of what a `datatype` may declare
  again),
  regions: `region`/`at` reserved, `limit` a word only after
  `region r`, `at` binds as `:`; a name spelled `at`/`region` (value,
  constructor, type, label, structure) = syntax error at the word whose
  text names its use in regions + asks for another name (Parse's
  description of the unexpected token; tests: test_syntax); `parse` +
  `with` the same (`Parse_types.reserved_word`, one text each; `with`
  stands only in the parse form, `abstype` still refused at the lexer);
  `Done`/`Need`/`Bad` words only by place: `parse_arms` in `parser.mly`
  reads arms as `case` rules, `parse_form` (header) checks word,
  repeat, presence, shape (`Grammar_refusal.Parse_arm_*`, spelled once
  by `arm_word`); `Infer.infer_parse` types it (layout via
  `infer_bit_pattern`, layout binders + `Done` binder one scope; reason
  `Types.parse_failure`, compiler-made, stamp -4, bound as
  `Primitive.Parse` beside `Primitive.Buffer` in `Initial.build_structures`,
  opened by `basis/parse.sml`); `Typed_tree.Parse`, run by Eval
  (`parse_form`, by `Bit_match.parse`; the reason a `Types.parse_reason`), refused by Mono (`Bit_strings`); its reasons vs spec/bitsyntax
  `reason`: test_bit_layout "the reasons of parse"; trap: `o` is the infix
  compose operator, never a binder in a test; type
  `region` = `Types.region`, a
  constructorless datatype of reserved stamp, bound by name in Initial;
  `Region_check` (typing/) holds the rules on region names + types:
  Infer records each polymorphic use's type args (`cx.instances`) and,
  at a top-level dec's close after Decide, runs `Region_check.instance`
  on them and `Region_check.dec` on the decided dec. Trap: every walk of
  a `Types.t` during typing spends the budget (`Types.visit` inside
  Types; `Types.charge` + `Types.max_depth` outside, as Regular and
  Region_check do); an unbudgeted `Types.view` recursion hangs on a type
  doubled per declaration and sealed. A walk that must accept such a type
  remembers parts by physical identity (Regular, Region_check
  `recalled`). Typing reads an abstract type's representation only through
  `Types.revealed_head` or the budgeted `Types.apply`, never `reveal`. A
  type constraint
  ends an application: Infer (`constrained`) gives a constrained
  non-constructor application the form `Let { decs = []; body }`, so the
  spine walks (Lower `spine`, Mono `walk_head`, Region_check
  `application`) stop there + `(f x : t) y` applies the closure of
  `f x`; constraints elsewhere leave no node. Region limit = an
  ordinary expression (`Region_block.limit`), typed in the scope around
  the block (overload site `Types.Region_limit`: any integer/word type,
  default `int`, so a literal >= 2^31 needs `0w`/a written type); eval
  evaluates it for effects, ignores the value; Lower `lower_limit` ->
  `Core_ir.limit`: `Stated` count (literal or top-level name, clamped at
  build time by `count_of`) or `Computed` u32 operand (`counted`: tests
  < 0 -> 0, > 2^32-1 -> 2^32-1, else Convert); SSA `Enter_region` reads
  it (`Core_tree.limit_operands`), Select loads it into ENTER's scratch
  word; Core/SSA print `limit 4096` vs `limit computed x.5` (the memory
  report's constant/computed rule); region programs build from there on (test_cli
  `region limits`, `region programs pass lowering`; differential
  `region_programs` + `region_room` (VM-only: RegionLimit stops, a
  checked array's NONE); end_to_end `regions.sml`, `refused/region_array_escapes.sml`,
  `refused/region_vector_escapes.sml`, `refused/vector_of_local_values.sml`;
  the passes' own region handling = test_lower suite `regions`).
  `Array.newIn`/`tryNewIn` = primitives `arrayNewIn`/`arrayTryNewIn`
  -> core `New_array` w/ `array_placement` (`Placed` heap/region,
  `Checked` region; result = option datatype, checked in Core_check +
  Ssa_check) -> ALLOCN/ALLOCRN/TRYALLOCRN in Select; eval arrays carry
  `home` (origin) as ref cells carry `placed`, and so do eval vectors.
  `Vector.concat` = builder w/ body `vectorConcat`; its programs +
  `Array.copy`'s, the folds', `collate`'s = `test/vector_programs.ml`
  (one program per element kind), counts `vector_concat_counts_hold`,
  dropped root map `concat_root_seeds_caught` (differential).
  `Vector.fromListIn`/`tabulateIn` = builders w/ bodies
  `vectorFromListIn`/`vectorTabulateIn`, which take `arrayZeroedIn`
  (core `New_zeroed_array` placed `In` the innermost region -> ALLOCRN). Trap: a computation
  gaining a region operand gets a private payload in Core_ir, a maker
  w/ the authority, a case in `Core_ir.map_operands` and in Core_ir's
  region walk (`renamed_in`: a copied region block and a function built
  in place rename regions there), else Ssa_check's Region_stack fails. Mono: `region` spreads
  to no leaf, a function type passes one where its domain is `region` or
  a tuple w/ a `region` component (`passes_region` in mono.ml, also ORed
  over `Mono.signature`'s arguments). Lower never reads a region's source
  name: `cx.innermost` (`open_region`) is the innermost open region,
  every `at` / call names it (`Lower.innermost`, `passed_region`: a call
  passes it iff the callee's type passes one); `region_parameter`
  (in `push_code`, `lower_function`) = code takes one iff its signature
  passes one; `entered` = way into every new code body (fn, wrapper, loop, constant
  closure; clears enclosing regions); a loop gets a fresh region when one is open + takes it iff
  its body names it (`named` flag, read after the body); `construction`
  = one maker of `Construct`, refuses `at` on an image singleton / slot
  constructor (`Placement_without_object`); Write_back walks both (region name + the limit expression's names =
  reads, so a `fn` using one is not lifted); eval runs regions in the
  entry only (build time: Unsupported `Regions`): `Value.Region` = one
  entry of a block, every object carries `origin` (youngest region it
  reaches, `Value.origin`; a closure's = what its code names,
  `Eval.closure_origin`, names memoized per code in `run.code_names`),
  `Eval.unended` = block-result check -> stop `Region_ended`; ref
  contents, array slots, vector elements have private type
  `Value.global`, made only by function `Value.global` (via
  `Eval.stored`, every write site) -> stop `Region_stored` at the store,
  region still open; reads unchecked (nothing to check); a new
  write site that skips the check does not compile (negative test
  `unchecked_store.ml`); differential
  counts both stops as no verdict (tracker
  `differential_region_ended_verdict`); limit not enforced (no resource limits in eval);
  tests: test_eval suites `regions`, `regions at build time`;
  test_typing suite `regions`, test_cli `region limit names`,
  `local` marks: `Ast.Ty_local` (parser `marked_ty`, binds as a type
  constructor); `Types.Arrow` carries `domain_marks`/`range_marks`
  (`Types.marks`, abstract: uniform, per component in label order, or
  an open mark variable) beside the types, so only function types have
  marks; `Types.unify` (and `unify_position`: a parameter pattern or
  annotation vs its function's position) unifies the types + only notes
  the marks as an equation (`unify_marks`), so nothing about marks is
  known mid-declaration (a diagnostic printed then shows open marks
  unmarked); `Types.close_declaration` makes leftover type variables
  `unit` (an ungeneralized rigid var only after the marks: it stands for
  every type, so a clash at it, e.g. a seal's spec var, is kept), then
  `solve_marks` walks each equation along its final type:
  per component where a side has `Components`, else open variables
  joined (union-find on `mark_state`) + written marks = sightings, only
  where the type `borrows` (type variable counts; every non-enum
  datatype too, tracker `mark_borrow_predicate_datatypes`); an open
  variable is per component iff its own type (`open_marks cx own`,
  the position's type where the arrow was built) is a tuple/record,
  else one mark at every instance (trap: marks are not generalized, so
  a polymorphic `fn`'s uses share them); first clash in equation order
  refused, verdict order-free; unsighted marks unmarked (never
  generalized). Infer: written marks only via `position` (arrow sides,
  `fun` result annotation) + `infer_param` (`fn`/`fun` parameter
  patterns); `elaborate` refuses `local` elsewhere
  (`Local_not_at_position`); arrows inference builds use `open_arrow`,
  written/built-in ones `Types.arrow` (unmarked): an unmarked arrow
  where open marks belong refuses marked callees; tests: test_typing
  suite `marks`; post-typing view = `Types.revealed_view` (abstract type
  -> its representation; only it + `Types.reveal` read one; Mono, Lower,
  basis_bodies, Primitive's choice use it; typing uses `Types.view`,
  where an abstract type stays opaque); marks past typing: `Types.view` drops them, stages
  after typing read them only via `Types.function_marks` +
  `Types.marks_view` (open = `Plain`); Mono `spread_marked` spreads a
  position's marks over its leaves (whole mark -> every leaf, a type
  parameter's too; per component -> components' leaves) inside the
  one funnel `spread`, `Mono.signature ~arguments:n` = own positions
  of a function of n args (each arrow marks its argument, last arrow's
  result the results); core function type = `Core_type.function_type`
  (private record; only constructor forces `Plain` on a leaf that does
  not `Core_type.borrows` = scalars + enumeration datatypes, flag given
  at `Core_type.datatype ~enumeration`; never coarser than
  `Types.borrows`, else validation refuses what typing accepted), so
  `Core_type.equal` compares marks; `Core_ir.func.marks` /
  `Ssa_ir.func.marks` = own params + results (closure code: its type's
  via Lower `push_code ~signature`; `fun`: `binding.function_ty`; a
  `while` function: none); Core_check `marked_positions` (count
  mismatch = `Exact_leaves`) builds a closure's type; listings write
  `local`; tests: test_core `marks of function types`, test_lower
  `marks in the core program`,
  `Alcotest` writes `_build/` in the cwd: run from a scratch dir,
  `Typed_tree` (type-only: every node `{desc; ty; span}`; `program` =
  every top-level dec in build-time evaluation order, Basis first; a
  structure leaves no node, its body's decs stand in its place (alias:
  none; `:`/`:>` none: Infer.seal matches the env + gives the client one binding
  per spec, each value its own binder at the spec scheme; signatures =
  `cx.signatures` as written (`{written_in; specifications}`), top level
  only, checked once where declared w/ placeholder abstract types
  (`unrealized`), then re-elaborated at each ascription into a client view
  (`:>` abstract type = `Types.Abstract`, new stamp per ascription, equal
  only to itself; `:` = the structure's definition) + a realized view
  matching reads; a `realizer` gives each abstract type + datatype spec its
  definitions, by `path` of the `structure` specs around it (`seal` looks
  it up in the nested structure); `include` = the named signature's specs
  re-elaborated in its `written_in`, flattened, duplicates placed at the
  `include`; a `datatype` spec = the structure's own datatype realized,
  for the client that datatype under `:` and a new `Types.Abstract` under
  `:>` (as an abstract type) that `exports` its datatype, so a later
  signature's `datatype` spec is met by either (`Types.constructed_datatype`),
  constructors checked by name set (`listed_constructors`) + scheme
  (`match_constructor`), bound as `Constructor` at the client scheme;
  replication: a type name's `Env.type_meaning` = definition + the
  environment of the constructors its name brings (empty for an abbreviation or
  abstract type; never `::`), which `datatype t = datatype u` opens, shared, not
  copied (`replicated`; no typed node); its spec = that meaning in both views (`specify_replication`), met
  by type equality (`Not_the_datatype`) + the same constructors in scope; each spec charges the work bound by the names it declares, constructors
  + type parameters included (`names_written`, `specification_steps`), an
  `include` by the names it brings, each part of a written
  type one step (`elaborate`), so doubled signatures are refused in seconds;
  a `structure` spec keeps the scopes it names (`client_scope`, `realized_scope`);
  marks: every item of a structure body
  closes on its own (types + marks), except the marks of binders a value
  spec of the body's signature names (`cx.body`, `hold_binders` ->
  `Types.close_declaration ~held`, waiting marks flagged `waits`, joins
  carry it), let go after matching (`Types.release` in `infer_structure`)
  or when a later item rebinds the name; so a spec fixes marks its binder
  left open, a sibling's never; a clash at a spec's span over a `val`
  binder (`cx.fun_binders` tells `fun` binders apart, `cx.matched_values`)
  -> `Val_marks_not_matching` if the binder's own item fixed the mark,
  `Val_marks_fixed_before` (names `fixed_at` or an earlier close,
  `Types.marks_closed`) if not, else `Marks_differ`; a `fun` binder
  (`cx.fun_binders` maps it to its declared arguments) meets its spec
  modulo the marks of its own positions (`Types.open_positions` on the
  spine, nested function types still equal; a binder already
  `specified`, sealed again, meets by type equality), its marks checked by its
  summary in `Locality_check`; the client's binding is
  `Value_var.as_specified var ~specification` (same identity, carries
  the spec's type, read by `Value_var.specification`; only `seal` makes
  one) = the carrier of rule 8: Write_back keeps it (no alias
  resolution), Lower's `lower_call`/`lower_function_value` give that
  call `Core_ir.Call.contract` = Lower `contract`: the spec's marks at
  the use's instance (`Types.with_spine_marks ~from:spec`), never the
  use's own (seeded fault: test_cli `known function values`, sealed
  case), at the `fun`'s arity; a known function used as a value:
  `Infer.known_arguments` (a `fun` binder's arity via `cx.fun_binders`,
  a primitive's, or `cx.aliases`, filled by `note_aliases` with
  top-level `val h = f` of such a bare name, an alias of a sealed name
  left out; the alias's own definition is not opened, `infer_exp
  ~opened:false` at item level, so a `val` spec meets its marks by
  equality) -> its instance gets `Types.open_positions ~at` on the
  spine (ends early at an abstract result), so the expected type fixes those marks; a mark nothing meets
  takes the declared one at close (Types `cx.mark_defaults`, applied by
  `solve_marks` after the equations; waiting ones held until released), so `let val h = len in h s end` keeps `len`'s marks;
  the wrapper Lower builds for the use is held to the use's type by its
  summary; tests: test_cli `known function values`, test_mono
  `instances by type` (instance by type arguments, not marks),
  `Core_check` (`Exact_leaves`)
  requires one mark per argument and result of a callee w/o captures; a
  constructor meeting a `val` spec =
  `Env.Constructor_value` (a value; pattern naming it refused); `eqtype`
  -> Equality's Enumerated family, plain abstract `type` refuses `=`
  (`On_abstract`)); a `type` or an `open` leaves none either (typing expanded or
  resolved its names); the `Fun` node holds none; each `function_binding`
  of a `fun` group carries the group's (`annotations`, `[]` from `val rec`
  + Write_back);
  infix =
  operator applied to pair; `Operation of Primitive.t` (an operator's
  operation, `~`, `abs` at the type typing decided, a closed type per
  overload: `Primitive.overload`; or a named primitive of the structure
  `Primitive`); generic over undecided parts (`('operation, 'literal, 'label) exp_of`):
  Infer builds `Primitive.reference` + `Ast.literal` + `Ast.label` trees,
  `Decide.dec` rewrites each top-level dec once at its close
  (`close_top_dec`, after `settle_pending`; refuses a literal out of
  range or rounding to infinity) into the decided aliases (`exp`, `dec`,
  ...) every later stage reads (`Literal` = `Typed_tree.literal`: integer
  value w/ its type, float pattern; a field's `label` = its
  `Typed_tree.position` in its type's label order (`Types.field_positions`
  map once per record node, never a scan per field), `Record` fields in
  source order = evaluation order; Decide binds children in source
  order so the first refusal is the first in source; `Case.written` says
  whether the source wrote a `case` or a `val*` (only Match_check reads
  it, for its wording); `val*` = `Ast.Val_star {pattern; definition;
  rest}`, `rest` = what follows it in its `let` (parser's `let_scope`),
  typed as written by `Infer.infer_val_star` (diagnostics name `val*`:
  `Result.fromOption` for an option, `Result.mapErr` for another error
  type) into `case e of Ok p => rest | Err x => Err x`, `Constructor.ok`
  / `err`, never the names in scope; no later stage has a `val*` case);
  a new decision =
  a parameter + a case in `Decide`, never a consumer re-deriving it
  from `ty`; `@ ^ o
  before :=` = `Var` of the Basis's own binder; `Select` = `#lab e` (an unapplied `#lab` = `Fn` of
  `fn r => #lab r`); `Pat_record` of a `...` pattern lists some fields; an
  annotation leaves no node; decs keep `generalized` vars, the only vars
  left in the tree; `Datatype` keeps constructors + schemes for M3.4),
  `Env` (value, type + structure name spaces; a structure = the env its
  body made; `find_structure` walks a path; `Opened` binding = what
  `open` adds, merged map by map; `size` = its cost), `Initial` (what the compiler declares: integer + float types
  incl. aliases word byte i32 f64, char string unit ref, datatypes bool
  list option result as `Builtin` w/ false true nil :: NONE SOME Ok Err,
  `~` + `abs` (entry `Primitive (Overloaded _)`, shadowable), nothing of
  the Basis (its types live in `basis/`); `primitive_scheme` = a named
  primitive's type; `basis_environment` = `environment` + structure
  `Primitive` (every `Primitive.all` member), the Basis's env only, so a
  program naming it gets "there is no structure"; a datatype may
  redeclare option/result constructors, not bool/list's), `Primitive`
  (the one closed set: `Overloaded of Overload.t | Named of named`; `all`,
  `name` (`quotI32`, `i32ToU8Option`, `u64ToU8Truncate`, `boundsFault`,
  `equalF64`, `f32ToBits`, `i64ToF32`, `f64ToI32Floor`); each stage states
  its fact by a total match: type `Initial.primitive_scheme` / `Infer`,
  value + build-time flag `Eval` (`named_result`, `at_build_time`),
  core computations `Primitive_lowering.form` (lower lib; each form
  carries the decided operand type, `Lower` builds them, reading an
  operand's leaves only for a `Constructor_equality`'s instance;
  `Equal_unit` vs `Equal_constructor` decided in typing); instructions = back end's, M4.6; float primitives ->
  `Float_primitive`, never built: Mono refuses the float first); new
  primitive -> add a
  constructor, the build names every stage that must state it;
  `test/negative_fact/missing_fact.sh` compiles `Primitive_lowering`
  against `primitive.mli` w/ one member more, must fail; its dune rule
  lists each lib `primitive.mli` reads, `exact` for `Float_rounding`), `Equality`
  (names why `=` refuses a type; Types decides), `Regular` (design 6
  regularity of one `datatype ... and ...`: graph of parameter passes,
  refused iff a grown pass is on a cycle (Tarjan); walks each physically
  shared part once (abbreviations share args: `int p p ... p` = n parts,
  2^n tree nodes; `visited` = counting test); Infer calls it per
  declaration, so eval + compiler refuse alike; Mono's cap still bounds
  regular datatypes that multiply instances), `Type_error` (problems +
  text; never source text), `Unbound` (a name w/o meaning, any name space:
  near names by `Near_name`'s strict rule, structures that have it, `Other_language`,
  a declaration further down (`or_declared`), the types of a structure named for a
  type (`structure_for_type`)),
  `Clash` (two types that differ: which value of a tuple, how many a function
  takes, a function w/o its argument, how the expected one is written, the
  functions in scope that make it, found by type; what was applied, named in the
  text by `Clash.place` = `Application_argument`'s `Clash.applied`; the scope = `cx.around`, set by
  `item_sequence`), `Infer` (entry `program ~basis` -> `closed`
  = typed tree + env the program leaves (required;
  `Basis.declarations ()`): Basis decs elaborated first, program in the
  env they leave; `cx.fixed` = where an operator's Basis function is
  looked up (env the Basis leaves; inside the Basis, the env before the
  current top-level item), absent -> `Undeclared_basis_function`;
  `infer_item` = an item of a program's or structure's dec sequence, each
  closed alone by `close_top_dec`; a structure-level `local` = one item,
  may declare structures, walked unclosed by `walk_item`; `structure`
  inside `let` (or a `local` there) refused;
  qualified names via `qualifying`; `open_structure` charges the
  structure's size to the work bound (`Types.charge`); one exception;
  `new_binder` = the one way a value name gets a binder, refuses
  constructor names + a capital in a pattern (`~in_pattern`; `Capital_binder`; of a name alone
  `infer_pat_name` says first `Unbound.of_pattern`, w/ the near constructor); `elaborate` = type expressions (abbreviation scope
  = names bound before, so no cycle); `infer_datatype` declares a group's
  datatypes before elaborating constructors; `datatype` in `let` as at
  top level, no escape check (identity = stamp); a selection's record
  type settles at declaration close (`infer_selection`,
  `infer_selector`, `infer_pat_record`);
  `operation_type` + `literal_type` make overloaded vars; `close_top_dec`
  closes a top-level dec: defaults, literal ranges (`check_literal`),
  visible bindings (`check_visible`, descends via `Env.bindings` into a
  structure the same dec declared (`cx.declared`, by identity), each
  once, charging search + size; hidden `local` binders unchecked),
  `Types.close_declaration`; a float literal = overload site
  `Float_literal` (floats only, default real), checked at close by
  `Float_literal.round`, infinity -> `Float_literal_infinite`;
  unsupported constructs refused by name),
  `Match_check` (M3.4; entry `program` over Infer's typed tree, a
  separate pass the elaboration stage runs after Infer: exhaustiveness +
  redundancy of every `case`, `fn`, `fun` clause set, `val rec`, `val`
  pattern; Maranget usefulness over simplified patterns, example value in
  the diagnostic; a guarded row may fail, so it stays out of the cover
  (exhaustive w/o it) and out of the rows later ones are checked
  against; passes visiting each expression of a rule or clause take
  `Typed_tree_walk.rule_exps`/`clause_exps` (guard, then body); literal domains: char 256 values, int 2^32, string
  unbounded;
  redundant rule + refutable `val` = errors (tracker
  `match_refusal_readings`; open review items `match_check_followups`:
  no caller yet); answers every refusal in source order (error list;
  walk order = source order: match, subject, then each rule's
  redundancy + body; `Driver.Refused` = list of lines, `smlmc build`
  prints each; every other stage stops at its first); bounds
  `max_depth` 100k + `max_steps` 20M + `max_refusals` 100 per program,
  a bound ends the walk, its refusal last;
  answer types in `match_check_types.mli`; a datatype's
  constructors read from the datatype (`Constructor.of_datatype`), never
  from a dec met in the walk). Tests:
  `test/test_bit_layout.ml` (bit syntax: `Bit_layout_check`, the pure verdicts on a layout (pairings, including the word, real and char literal terms the grammar passes on, formats, binders, pins, size names, `max` constants, size literals outside `int`, static checks) given its form, subject and the types in scope, run over every pattern and builder of `spec/bitsyntax/cases`, which `test/bit_layouts/render.rb` writes to `bit_layouts.txt` with the spec's complete findings; findings must be equal, and every form/format/term pairing equal to the spec's table; a mismatch names the case, layout and rule; grammar refusals of formats, sizes and terms in `test/test_syntax.ml`; the same walk runs every layout through the whole front end after the Basis (`front_end_layouts`, `Basis_fixture.closed`: constants as top-level `val`s, variables as parameters, an unknown subject as an inner function's parameter, a builder as the argument of its destination's build function, `form builder DEST` with DEST the spec's `destination`, all four present) and compares the findings `Type_error.Bit_layout` carries). Typing of a build (`Infer.infer_build`, `infer_builder`): a build function is an `Env.Build` entry (`Build_form.destination`, closed set = spec `destination`), not a value, bound in `Initial.build_structures` as `Primitive.Bytes`/`Bits`/`Buffer`, which `basis/bytes.sml`, `bits.sml`, `buffer.sml` open, so `open`, aliases and shadowing work as for any name; `infer_exp` checks an `Apply` whose head names one before ordinary application; any other use = `Build_function_misused` (also a signature value met by one), a builder elsewhere = `Stray_builder`; terms unify with `Bit_layout_check.field_type`, the layout check reads an open name as unknown, an open size name becomes `int`; typed node `Build` (destination with its place, `build_segment`s; walk helpers `Typed_tree_walk.build_exps`/`build_operands`/`build_size_vars`/`map_build`); the region goes through `Region_check.argument` (innermost); `Types.writer` and `Types.build_error` are compiler-made datatypes like `region` (`Types.is_output`); Mono refuses a build and those types as `Unsupported Builds`, Eval runs a build by `Bit_build` (`lib/eval/bit_build.ml`: evaluate, check, write) and stops a build into a writer as `Unsupported Writer_builds`. Typing of a bit pattern (`Infer.infer_bit_pattern`): the layout check runs with the names in scope (`layout_lookup`: each value's type, and a constant = a top-level `val x = <integer literal>`, `cx.constants`), then each binder takes `Bit_layout_check.field_type` (the one source of the width-to-type rule); the pattern's type = an overloaded variable (`Types.Bit_subject`, family `Binary`, no default: `Bit_subject_open`); a pattern w/ a `bytes` field is judged against its subject once the patterns met it (`check_subjects` via `checked_bindings`, so a `bits` subject gets the layout check's diagnostic); typed tree `Pat_bits` = `{ fields; schedule }` (names resolved to binders; `schedule` = `Bit_layout_check.schedule`, given only for an accepted layout: each field's checks presence/content/size/start/end w/ `Static` or `Due_at` field + static widths; the one derivation of which checks a layout has and when, read by `Bit_match` (which follows it: no derivation of its own, static checks not rerun) and `Bit_rule`; sizes = `Bit_size.t` w/ the one size evaluator `Bit_size.value` over a name -> value function, typing's constants or eval's scope; `test_bit_layout` compares every accepted pattern's schedule w/ the spec's `has_check` + `due`); match check: a bit pattern = `Head_bits` (`Bit_test.read`: lengths admitted, `Exactly`/`At_least` in bits, + its tests; `Bit_test.within` = the spec's same-test relation, linear: formats compared once to the first difference, tests looked up by field), a bit column judged by `useful_bits` (one candidate length per class, only the vector's tests passing), example `<<_:bytes(n)>>`/`<<_:bits(n)>>`, `tested` note when only tests miss it; `test_match_check` replays the spec's matches (`render.rb SPEC matches` -> `bit_matches.txt`) w/ complete verdicts; Mono refuses `bytes`/`bits` as `Unsupported Bit_strings`,
  `test/test_typing.ml` (types per binder, exact diagnostics, bounds
  literal ranges, incl. doubling abbreviations, operator meanings, no open var in any typed tree, QCheck over
  `Ast_gen`), `test/test_match_check.ml` (accepted matches, exact
  diagnostics w/ examples, char domain, bounds, QCheck).
  `lib/exact/` (lib `exact`, unwrapped, pure; below typing) = exact
  numbers: `Exact` (integers of any size, digits base 2^15; floor
  div/mod, shifts, bit length), `Float_pattern` (a float = format +
  bits; the formats `Types.float_format` re-exports), `Float_literal`
  (the compiler's own decimal conversion, design 4 Alternatives: exact
  fraction, digits past 800 -> sticky 1, restoring division over the
  quotient's bits; `round format text` -> pattern or `None` =
  infinity) over `Float_rounding` (exact fraction -> pattern, once,
  ties to even; `of_integer` (so `i64` -> `f32` never passes binary64);
  `to_integer` by `Floor | Ceiling | Truncate | Nearest`, `None` for
  NaN/infinity). Tests `test/test_float_literal.ml` (hand vectors, own
  decoder round trip + midpoints, binary64 vs host `float_of_string`);
  conversions via `test/test_basis.ml` float suites.
  The one arithmetic of scalar types (design 8; constant folding to
  share it): `lib/typing/integer_arithmetic.ml` (in lib `typing`, below
  eval + lowering, so typing's static bit sizes share it; design 4 integer ops: exact result, then width
  + signedness from `Types.integer_form`, range from `integer_range`:
  signed -> `Overflow` outside range, unsigned -> modulo 2^w; zero divisor -> `Divide_by_zero`; min mod ~1
  = 0; `literal` range check). `lib/scalar/` (lib `scalar`, unwrapped,
  pure; M3.6): `Float_arithmetic` (design 4 + 9 float
  ops on `Float_pattern`; the one module computing w/ OCaml `float`:
  step = one binary64 op, `f32` rounded once more by
  `Int32.bits_of_float` (exact for + - * / [L5]), NaN result ->
  `canonical_nan` before reading bits; `~`/`abs` on the sign bit
  only; `holds` = IEEE ordering, NaN -> false; `equal` = `Real.==`
  (OCaml `=` on `float`, never `Float.equal`, which makes NaN equal to
  itself); `convert` between formats). Tests
  `test/test_float_arithmetic.ml` (hand vectors per op + sign ops +
  ordering, exact-rational oracle: binary search over patterns w/
  `Exact`, both formats). Trap: x86-64's own NaN for 0/0 is negative
  (`FFF8...`), arm64's positive: a canonicalization bug shows on one
  host only, so the vectors hold both kinds of NaN operand.
  `lib/eval/` (lib `eval`, unwrapped, pure; M3.6) = reference
  evaluator over Infer's + Match_check's typed tree: `Value` (type-only;
  `Record` = fields as an `iarray` by position, no labels; tuple =
  record, unit = empty; `Value_text` shows every record as a tuple; bool/list = constructors; a float = `Float` pattern,
  shown `Real.fromBits 0wx...`, computed by `Float_arithmetic` at the
  format typing gives; functions = `Closure`,
  `Recursive` (fun group re-bound at each call, curried args
  collected), constructor/operation values; `Ref` = a mutable
  `cell` record, identity = the record; `ref v` = `Ref`, never
  `Constructed`; `Array` = a `slots` record, identity = the record;
  `Vector` = an `iarray`, built whole by the evaluator's own
  `fromList`/`tabulate` primitives, never through an array), `Binder_map`
  (scopes by `Value_var`), `Value_text` (SML notation, explicit work
  list), `Eval_types` (answers), `Eval` (entry `program`: top-level decs
  in order at build time -> every top-level binding, `local` hidden parts
  included (the final scope, binder order) + first stop w/ span +
  declaration span; `?entry:VAR` (the binder `Env.find environment
  "main"` gives: visibility is Env's answer, never Eval's) then applies it to `()` at
  run time (`run.build_time = false`: refs + arrays run), result in
  `outcome.entry`; one exception `Stop_at` caught per top-level dec;
  stops: `Fault`,
  `Unsupported` (`State_at_build_time OPERATION`: the operation
  `at_build_time` names in its `State` verdict (the allow-list: every
  primitive `Runs` or is `State`), or `ref v`'s "creating a ref"; a function may sit in
  data: a use of a top-level value holding one is refused by `Mono`,
  which refuses every function-typed leaf, so `Lower`'s constant
  conversion never sees a function), `Too_deep` past `max_depth` 100k open
  evaluations (tail positions open none: tracker `eval_nesting_bound`),
  `Step_bound` past `step_bound` 10M steps, one budget for the whole
  program, Basis included (design 8); `charge run span n` takes steps,
  outcome `steps` = taken; `program ?step_bound` for tests;
  impossible states -> `Internal_error`, never a value). No CLI
  subcommand. Traps: a tail position evaluated inside an exception
  handler keeps its host frame, and the depth count no longer bounds
  the host stack; a new construct or operation whose work grows with a
  size in the program (group, arguments, bytes) must
  `charge` per element, else steps no longer bound time + memory
  (counting test: test_eval "steps", <= 400 B allocated/step); a test
  over 10M steps passes `~step_bound`. End to end:
  `compiler/test/end_to_end/refused/*.sml` (first line `(* refused:
  TEXT *)`) refused within run.rb's 60 s deadline. Tests: `test/test_eval.ml`
  (value per binder, faults at width edges w/ spans, evaluation order
  via which fault stops first, refusals, depth, `@` under a user
  `List`).
  `basis/` (M3.7) = the Basis in SM: `general.sml` (`order`, `General`
  compose + first), `option.sml`, `result.sml`, `list.sml`,
  `list_pair.sml` (`ListPair`; one loop per plain/`Eq` pair, flag
  `exact`),
  `integer.sml` (Int/I32 I8 I16 I64 U8..U64: compare min max sign,
  conversions incl. toLarge truncate, fromLarge toBits fromBits (signed
  only), quot rem (signed), bit ops + named shifts (unsigned), `~` `abs`), `char.sml`
  (`Char`), `real.sml` (`IEEEReal` = `real_order` alone, `Real`/`F64`,
  `F32`: constants as `fromBits` patterns (`nan` = `0.0 / 0.0`), `==` primitive, `!=`
  isNan isFinite signBit compareReal min max in SM, conversions =
  primitives, `F32.fromReal`/`toLarge` between formats; top-level
  `real floor ceil trunc round`; no top-level `not` yet), `array.sml`
  (`Array.array fromList tabulate sub update length` = primitives,
  `fromList tabulate` w/ bodies; rest of ARRAY in SM), `vector.sml`
  (`Vector.fromList tabulate fromListIn tabulateIn sub length` = primitives, top-level
  `vector`; rest of VECTOR in SM; neither has `maxLen` (typing refuses
  `Vector.maxLen`: `Unbound_vector_max_len`); `collate` of each states
  SML's type by an annotation (`compare : 'a * 'a -> order`), as
  `List.collate` does; Array tests = differential program (compiled vs
  eval) + SML/NJ classification row (expected values), since build-time
  eval refuses arrays); trap: `vector.sml` loads before `array.sml`
  (order in `compiler/lib/basis/dune`), since `Array.vector` + `copyVec`
  use `Vector`). **Builder bodies**: a primitive whose
  `Primitive_lowering.form` is `Body NAME` is compiled as the Basis `fun`
  NAME (in a `local`, e.g. `vectorFromList` in `vector.sml`), never run by
  eval; `Basis_bodies.resolve` (lower/, run by `Write_back.program`)
  finds it in `Infer.closed.basis` + checks its scheme;
  `Write_back.primitive_use` = the one funnel: every use of such a
  primitive (applied, as a value, via alias) becomes a `Var` of the
  body's binder, so Mono + Lower never meet it. Body-only primitives
  (`Primitive.body_only`: `arrayZeroed`, `arrayZeroedIn`, `freeze`; core
  `New_zeroed_array`, `Freeze`; `bytesReserve`, `bytesReserveIn`, `bytesCopy`,
  `bytesSeal`, `bytesSealIn`; core `Build_step`) have no eval value (`No_value` -> internal
  error), shim `Shim.bodyOnly`; `Body_only_check` (typing/, run in
  `Infer.infer_program` after the Basis) fails the build when a visible
  name reaches one. Selection: `New_zeroed_array` = ALLOCN (ALLOCRN in a region) w/ a zero
  constant per element word (no zero in the root map), `Freeze` = the
  array's reference copied to the result + FREEZE A = result, vector
  shape; `Vector.sub`/`length` = `Read_element`/`Length` (LDE/LEN).
  Trap: the pipeline inlines a function called once with one
  continuation (the image gets the same), so a test_slots body test
  calls the builder twice (`zeroed_array_text`). Seeded tests: `test_lower.ml`
  builder tests; differential vector programs (seed: body writing from
  the last index down disagrees). Refused Basis
  name = binding left out + its own `Type_error` problem raised in
  `Infer.infer_name` on the unbound name, keyed on spelling (tracker
  `refused_basis_name_by_spelling`): `U8.fromLarge` ->
  `Unbound_from_large` naming `truncate`; `Real`/`F64`/`F32` `.compare`,
  `.sign` -> `Unbound_float_name` naming `compareReal`, `.fromLarge` ->
  naming `F32.fromReal`; `Time.now` -> `Unbound_time_now`; `print` -> `Unbound_print`; an operator after
  `Time.` is the lexer's (`Parse.time_replacement`).
  `lib/basis/` (lib `basis`) embeds it: `Embed` (build exe) writes
  `Basis_text` from the files the dune rule lists, in that order (= the
  elaboration order; new file -> list it there); `Basis.declarations ()`
  parses once, each file under its name `basis/NAME`; an `Infer.basis` = `items` +
  `own_kinds` (tests: `{ basis with items = ... }`, `Infer.kindless items`). `Kinds_text` = the
  declarations of `basis/kinds/*.toml`, embedded alike (new file -> list it
  there). Native operations = `val name = Primitive.member` in
  Basis source (`char.sml`, `integer.sml`); a fault = apply
  `Primitive.boundsFault ()` (`List.nth` take drop hd tl last,
  `Option.valOf`); `General.unreachable` = `Primitive.unreachableFault`
  bound, not wrapped, so its FAULT lands at the use's line.
  Bytes: `bytes.sml` (loads before `string.sml`, whose `compare` is `Bytes.compare`), `bits.sml` = SM over
  `bytesLength`, `bytesRead*`, `bytesSlice`, their `bits*` twins + `bitsSub` (one lowering for
  both views, `Primitive_lowering.View_read`/`View_slice`/`View_length` by `Core_ir.view_type`);
  bodies `bytesFromList`/`bytesFromChars` (`u8 list` + `char list` are two list instances, so no
  `Same_leaves` between them), `bytesCopyHeap`, `bytesCopyIn`, `bytesConcatWith`, `bytesFromWords` (up
  to 24 bytes from three u64, for integers' texts) over the open build + `bytesPutU8`, `bytesPutChar`,
  `bytesPutLast1`-`8` (body-only, core `Build_step (Put ...)`, PUT/PUT64; no arithmetic while open:
  compute before the reserve). Programs: `test/bytes_programs.ml`, `test/text_programs.ml` (each states truths: `check`),
  `test/color_programs.ml` (`basis/color.sml`; seeds = `color_seeds` in
  `differential.ml`, by `seeded_basis`);
  their truths are the only oracle of Basis code SML/NJ does not pair (`Bits`): evaluator + VM run one source.
  Texts: `string.sml` (STRING but the escape texts; top-level `size substring str concat implode
  explode`; integers' `toString`/`fromString` in `integer.sml`, which loads before it) = SM over the primitives `stringToBytes`,
  `stringOfBytes` (unchecked: only after `fromBytes`'s validation or a cut
  tested at both ends), `bytesLength`, `bytesReadU8`/`U32` (big-endian, by byte index),
  `bytesSlice`; `Char.contains` reads bytes, since `char.sml` loads
  first. Trap: no `<<...>>` in the Basis outside build functions' names:
  SML/NJ loads these files as written (shim: `bytes` = `Word8Vector`).
  Trap: a line added above a faulting line of `char.sml` moves the place
  `test_basis` "positions" states.
  Tests with the
  Basis: `test/basis_fixture.ml` (`infer`, `program_part`,
  `program_bindings` drop the Basis's decs/bindings, counted from the
  Basis alone); `test/test_basis.ml` (type of every Basis binder, value
  of every function). Trap: a test bound that counts typing work over
  the whole program shifts with every Basis edit; such a test passes
  `~basis:[]` (`open_bound`).
  `lib/core/` (lib `core`, unwrapped, pure; M4.3a) = core IR (design 8
  "Core IR", design 5's core program): `Core_type` (leaf types: integer,
  bool, char, datatype instance = abstract identity w/ span; no tuple,
  unit or type variable representable), `Core_name` (vars carry their
  leaf type + binder span; funcs; regions (`Core_name.region`, a name,
  no value, no type; made only w/ `Core_name.authority`); one supply
  (`Core_name.program_names ()` = supply + authority; only the driver
  calls it, lowering alone gets the authority: build check `make
  check-region-authority`, tools/check/region_authority.rb, word search
  over compiler/lib w/ planted-caller test; tests outside lib make their
  own), numbers in creation order -> listings deterministic; identity = the value (`same_var`), never
  the number: two supplies collide), `Core_ir` (types + region operand
  makers: placements private, made only w/ the authority (`Core_ir.heap`,
  `in_region`, `checked`; `placed` wraps one lowering made); negative
  compile tests `test/negative/make_*.ml`; constants =
  scalars + `Constructed` (a datatype value, e.g. a top-level value),
  `Char` = `Source_text.character`; operands,
  bindings `{defined; computation; span}`, computations `Operation`
  (`Infix.operation` at a scalar leaf) / `Integer_operation` (quot, rem,
  andb/orb/xorb, shifts by a u32 count) / `Convert` (integer <-> integer
  faulting Overflow, char <-> u8) / `Fault f` (`Core_ir.fault` =
  generated `Isa.fault`; Basis gives `Bounds`; defines any leaves,
  never gives them) / `Load_window {owner; offset; width; displacement}`
  (LDW: u32 to 32 bits, u64 above = `Core_ir.window_integer`; faults
  Bounds; width + displacement limits = `Isa.window_bits_max`,
  `window_displacement_max`, judged in `Core_check.scalar_signature`) /
  `Reverse_bytes {at; count; operand}` (REV/REV64; u32 2..4, u64 2..8);
  only hand-built tests make either (test_core, test_select,
  test_emit "window loads and byte reversals"; select: base copied to
  2 scratch words, `Select.Bit_window` = LDW's B + trailing window,
  emitted by `Emit.write_step`) / `Call` (direct) / `Construct` /
  `Match` (leaf patterns, rules in order; `if`/`andalso` = match on bool)
  / `Decide` (after match compilation: `joins` = rule bodies w/ the
  pattern vars as parameters, `tree` = `Switch` on one leaf (value or
  constructor cases, fields `var option` = read only if used, default) or
  `Jump` to a join by index) / `Region_block {region; limit; body}`
  (body = `Core_tree.Region_body`: gives the leaves, never in tail
  position); `placement` (`Heap` | `In region`) on `Construct`,
  `New_ref`, `Fn`; `region : Core_name.region option` on `Call`,
  `Call_with_environment`, `Call_value`; `func.region` = at most one
  region parameter; `Core_type.function_type.passes_region` (closure
  type of code w/ a region passes one; printed `(region * ...)`),
  blocks, flat list of closed functions, datatype declarations).
  Passes after validation carry region fields unchanged or refuse w/
  Internal_error: Arity_raising never clones code w/ a region nor
  removes a call passing one; Combinator_expansion keeps such calls and
  `fn ... at r`; neither clones nor expands code that takes or opens a
  region (tracker `region_code_not_cloned`); operations holding a region
  operand (`Call`, `Call_with_environment`, `Call_value`, `Fn`,
  `Construct`, `New_ref`, `New_array`, `New_zeroed_array`,
  `Region_block`) have private payload records: readable + matchable,
  made only by Core_ir's makers (authority, so only Lower and tests),
  rebuilt only by `Core_ir.map_operands` / `map_sub_blocks` (region kept;
  `map_sub_blocks` takes a `binding list -> binding list`: a pass never
  writes a region block's result (rule + join bodies are plain records), negative test `split_region_block`; only Lower
  writes results, w/ the authority: `Core_ir.rewrite_sub_blocks`,
  `Core_ir.with_body`, also handed to `Combinator_expansion.program`),
  `direct_call` / `direct_call_with_environment` (Call_value made direct,
  its region kept: Combinator_expansion, Known_closures) and
  `call_passing_none` (Arity_raising); negative compile tests
  `write_passed_region`, `move_placement`, `make_construct`,
  `open_region`. `Core_ir.func` private too: region parameter set only by
  `Core_ir.func` (authority; tests hold one too); a pass makes a
  function only by `Core_ir.clone` (Arity_raising: new name, fresh
  parameters, body by `copy_block`, result the copy's; refuses code
  taking a region) and changes bindings/captures only via
  `Core_ir.updated ?bindings` (region + result kept); negative tests
  `forge_func_region`, `build_function_result` (clone takes no body). Regions change only
  by the two operations that walk the code themselves (no renaming value
  exported, no caller-built body): `copy_block` (Match_compile's guard
  copy, `Core_ir.clone`'s body: Core_ir copies the structure,
  decisions included, a fresh variable per binder and a fresh region per
  region block via `Core_name.region_copy`, which only Core_ir may call,
  build check; caller gives only `~free` (what stands for a variable read
  from outside) + a per-node/operand step; negative tests
  `split_region_copy`, `rename_inside_copy`) and `body_in_place` (Ssa_build: callee's body
  w/ its region parameter -> the region its call passes). Trap: emission's
  `destination` is `None` for an operation that allocates nothing (never
  a forged heap placement),
  `Core_check` (the one checker = design 5 validation; named invariants
  `One_definition`, `Scope`, `Declared`, `Operand_type`,
  `Operation_type`, `Exact_leaves`, `Constant_range`, `Total_switch`,
  `Known_closure`, `One_entry`, `Region_scope` (region named = open
  here: own region parameter or an enclosing `Region_block`),
  `Innermost_region`, `Region_passing` (call passes a region iff callee /
  function type takes one); scope = record of vars + open regions,
  innermost first; tests: test_core suite `regions`; first failure w/
  span + reason; abstract `Core_check.t` = only way to a validated
  program, negative test `test/negative/unchecked_core_program.ml`),
  `Core_print` (listing text, prints refused programs too; not read
  back), `Match_compile` (M4.4, design 8 "Match compilation": validated
  program + the program's `Core_name.supply` -> every `Match` a `Decide`;
  a guarded rule -> tree node `Guard {guard; pass; fail}`, `fail` = tree
  of the rows after it, nothing retested; a rule's guard = `{test; gives}`:
  test results in bool + one leaf per `gives` (scalars only, checked),
  in scope in the rule body / the tree Guard's `pass` alone; join params
  = pattern vars @ gives; tree `Step {step; gives; next}` = leaves for
  its one subtree (a load, a cut, a position); a view's length leaf takes
  `Pat_length {bound = Exactly|At_least; subject = Bytes_view|Bits_view}`:
  made from `Pat_bits` by `Bit_rule`; never a switch, first row's pattern = a tree `Test {test; pass; fail}` (one bool, gives
  none; `Guard` = a copy of a rule's guard only),
  each column keeps `lengths` (least, most, excluded) and every row's
  length pattern decided by arithmetic (`decide`; bytes = multiples of
  8); trap: a test that knew less leaves a path no row covers = the
  "rules miss a value" internal error; the guard block copied w/
  fresh variables on each path (`guard_copy`; copies outside the work
  count, tracker `guard_copies_code_size`); passes looking into every
  block of a function reach guards via `Core_tree.sub_blocks`/`Core_ir.map_sub_blocks`;
  Maranget clause matrix; `Heuristic` / `Leftmost` = off switch; refuses
  a match whose design-8 count (row cells built + jump arguments) passes
  `~limit` (`max_work` in a build; tests pass another to read a match's
  count); `decision` = the fallback: a match outside guard copies compiles its rules'
  blocks once, then its tree by `Every_field`, then by `Late_fields` (tests shared) against
  `max_growth` x the first count (<= `limit`), `Too_large` there = the first tree; each from the
  rules as written, count from 0 (guards' own matches included: they share the count, so have no
  choice of their own); no bit pattern + no guard = one build; `Driver.compiled` builds a program
  a later stage refuses w/ sharing again by `Each_rule`; trap: any other per-step charge makes the count disagree w/
  design 8 (work count test); coverage never re-decided: empty row set =
  `Internal_error`); each cell also counts in the build's `Work`, whose end =
  `Program_too_large` at the match that took the most. Tests:
  `test/test_core.ml` (one program using every form, printed exactly;
  each invariant broken once), `test/test_match_compile.ml` (listings,
  checker samples for decisions, generator property both modes: first
  match vs tree on sampled values w/ a test-local oracle, counting
  checks; property "length patterns select as first match" over random
  exact/lower-bound rows, some guarded, over `bytes` + `bits`). Oracle
  trap: a tree `Guard` that gives nothing + compares a subject length
  leaf (`length_leaves`) w/ a constant is the pass's own length test,
  run by its comparison (`length_comparison`); any other is a rule's
  guard copy w/ a random outcome; length leaves sampled at each named
  length +/- one unit (byte for `bytes`), never a length the type
  lacks. Limit: views only as match subjects; a view in a constructor
  payload fails loudly (tracker `bit_match_oracle_nested_views`). Function values, captures, objects, floats, marks, regions +
  the `option` marker each join w/ their feature + checker rule.
  Shared facts for later IRs: `Core_check.operand_and_result_types`
  (operand + result types of operation / integer operation / conversion:
  one statement, both checkers judge by it), `Core_check.role` (a
  function's one entry: `Closure` where a `Fn`, a known capture or a
  `Call_with_environment` names it, else `Direct`; derived once by the
  checker, kept in `Core_check.t`, which refuses a plain `Call` / entry of
  closure code by it; the target SSA conversion reads it from `t`, never
  re-derives it), `Core_print.names` +
  `operand` / `constant` / `computation` (one spelling in every listing).
  `Layout` (lib `core`; M4.5b) = design 6 "Representation of
  datatypes" over a program's `Core_ir.datatype_declaration`s in any
  order (`exemption` field = declaration exempt from step 1, and from
  step 3's walk through refs or not (`Exempt_outside_refs`), set by
  `Mono.exemption` from the generic constructor types; nothing by name):
  step 1 boxes non-exempt members of cyclic Tarjan SCCs (`on_cycle
  Payloads`); step 3 boxes members of a cycle that passes through a
  `ref` (`Payloads_and_refs`; never an array, vector, function) whose
  payload has two words or more, as `Node of u32 * node ref`: linked, spec
  case `linked`, programs `Ref_programs.linked`, `refused/linked_node_*`;
  then each instance on demand (memoized) from its payloads' words; a step-1-boxed
  instance's null constructor by occupancy (`occupancy`), never by
  expanding its payloads (they may hold it); linear;
  `words` / `count` = frame words of a leaf (`Scalar`, `Reference`,
  `Nullable_reference`); `Nullable {null}` / `Boxed {null; _}` name the
  null constructor, `null_constructor` (one source: Select.is_null,
  Emit.nonzero, placements, constants) asks it. Trap: never infer null
  from payload leaves (`Empty of z`, `z = Z`, is nullary). Boxed
  objects (M5.3a): `expansion` per constructor number; `program` returns
  `Error too_large` past 256 payload words, Mono refuses it as
  `Object_too_large` at the declaration. Shapes (M5.3c2a; one source
  for the dump + shape emission): `shapes t program` = every shape
  (boxed constructors other than null, then refs/arrays/vectors the
  core program names, via `Leaf_uses.iter`, closed under elements +
  each vector's array), numbered: `Layout.shapes` is abstract, the one
  subject -> shape ID map (`shape_list` in ID order from
  `Image.builtin_shapes`, `shape_id`, `shape_of_id`); never rebuild it.
  `Error too_large_object` (`Ref_cell` at where the program names the
  ref type, `Closure_captures` at the closure code's span; text
  `describe_too_large_object`) for a ref cell or closure past 256
  payload words (`first_too_large`); the driver refuses it right after
  Call_limits.
  Answers per shape:
  `description` (`Bitmap` words / `Element` (`Packed` `One_byte` |
  `Two_bytes` | `Run` words) / `Named_array` (array's shape ID)), `bitmap`, `object_bytes`, `count_word`,
  `element_slots`, `capacity`; per constructor `number_role`,
  `singleton`. Trap: never restate a bound object.dl gives (use
  `Image.*`). Tests: `test/layout_facts/` (dune runtest: `dump.exe`
  lowers each `*.sml` there w/ Basis to core, `Layout_facts` (beside
  it, test-only; instances `d<i>`, constructors `d<i>_<k>`, objects
  `o<i>`, elements of 2+ leaves products `p<i>`, no labels, closures
  `c<i>` w/ `capture` rows read from the code's captured parameters
  (not Layout's words), every function type the one `reference` `fn`) prints
  Layout's answers, `check.rb` runs spec/layout (object.dl, then
  layout.dl) over the dumped declarations, results must equal derived
  rows minus the built-in shapes' (`builtin_shape`); add a program there
  for a new layout case; name an object type w/o operating on it
  (`fun u (x : u8 array) = 1` called on `any ()`); `obj` = 4-word boxed
  datatype). Same programs = shape-section admission test: `shape_image.exe`
  (beside, shares `Program_shapes` w/ the dump) writes each one's image
  (shapes + one `RET` function, every closure linked to it) + a `.faulted.img` (vectors name
  themselves); `admitted.rb` (in `make check-end-to-end`) writes twice,
  compares bytes, needs smlm-verify `admitted` / `refused:
  vector_names_no_array`. `Shape_entries` (lib/emit) = Layout shapes ->
  `Shape_section.entry`;
  `test/test_layout.ml` (vectors restated by hand: tracker
  `layout_vectors_not_generated`).
  `Sendable` (lib/lower; answers in `Sendable_types`) = which types a
  message can have, w/ the codec table: `check mono place span ty ~limit`
  (closed type + message limit in bytes) -> `Sendable.t` (private record:
  `program`, source `ty` w/ seals + labels, `span`, `limit`, `table`, `figures`) or
  `error` (`ty`, `span`, `refusal`: `Holds {part; place}`, place = steps
  from the type; else a figure past its `Codec.*` bound w/ the
  constructors reaching it); `describe` = diagnostic w/o the span. One
  walk (`expand`) checks and builds the table. Reads the type, not leaves:
  `string` / `bits` / `bytes` share leaves (`bits` refused). A vector whose
  element has no entry (`unit vector`) = `Empty_element`; admission's rule
  for the same table = `empty_run`.
  `Crossing.check : Sendable.t -> (unit, error) result` (lib/lower) = whether
  that type may go to another app: refuses addresses, abstract types
  (`Types.view`, seals kept), datatypes w/ a type parameter no payload
  mentions (`Mono.constructor_schemes`), datatypes behind `:>` (tracker
  `sealed_datatype_on_route`). No caller until routes compile (a
  manifest's `route` is refused). Tests `test/test_crossing.ml`.
  `Codec_table` = runs of entries (`Fixed`, `Byte_string`, `Vector`,
  `Datatype`); no entry for a type w/o wire bytes or a flat datatype of one
  constructor; layouts all from `Layout` (`placement`, `null_constructor`,
  `number_role`, `words`, `expansion`, `element`), shapes named by subject:
  a box / singleton is of `Constructor (Boxed's datatype, its number)`, a
  vector of `Object (Vector elements)`; `text` = identity. `Codec_figures` =
  the figures from the table: heaviest choice of constructors under a
  linear weight, one walk at the rate of a word for each four bytes and one at the
  greatest rate of the other elements (`words_at_own_rates` = a walk per `growth`, for
  the diagnostic alone), never by listing choices (spec/codec lists them). `Descriptors` = an
  app's descriptors numbered by content: `number messages`, `descriptors`,
  `number_of`; every message of one program under one limit. Bounded by
  `Codec.form_nodes` / `form_levels` and, an element, `table_slots`.
  Payload types can outgrow a settled type (`Mono.leaves_within` =
  `None`), refused. Traps: new runtime-only type (token, handle) =
  datatype w/o constructors, as `Types.region`, else the check reads
  through it; an address type = `Types.builtin` (`Pid`; two `u32` leaves in
  `Mono.spread_constructed`; `=` = `Primitive_lowering.Address_equality`) + its leaf in `expand` (`service`, `replyTo` not
  there yet). Caller = `App_messages` (lib/lower; run by Driver between Mono
  and Lower): `check mono ~limit` = every message operation the entries reach
  (`Mono.messages`), one refusal per operation + type w/ its path, else the
  `descriptors` and `descriptor_at` (type of the message as the text has it,
  at a `Mono.place`); `default_limit` until the manifest states one. New
  message operation = its case in `Primitive.message_type`, nothing else to
  register. A variable a message reaches (`Message_variables`: whole-program
  spread from the operations through every use) is keyed in Mono by its
  `Closed_type` beside its leaves (`argument.sent_as`), every other by leaves
  alone; listings show such an argument as the type. Steps on
  mailboxes = `Core_ir.message_step` (send, receive, own address, address of a
  service; SSA, slots and emission carry it as one computation); `Lower.program
  ~processes` = the messages + the classes with a service, by number; a build
  with functions as code has its own (`App_messages.check` again: a descriptor names
  the program's own datatype instances). A
  receive defines its message, then `Core_ir.origin_leaves`. The class's mailbox
  = `Driver.ring_of` (key `mailbox_bytes`: in a started class unused until an
  operation names the type; key `registrations` = a marker each beside the largest record, in
  `Driver.ring_of` + C `smlm_mailbox_fits`; a spawned class (`start = 0`) also has
  the descriptor of its argument, `Mono.met = Argument` -> `App_messages.argument`,
  whose record the same ring holds, with a mailbox or without one).
  Goldens: `test_message_steps`. `Process.spawn (NAME, x)` = `Env.Spawn`, no value:
  `Infer.infer_spawn` types it by the function NAME finds (`Primitive.Spawn {entry}`);
  which class that is = by the function's binder, never by spelling: refusals w/ the lines
  for the project file `driver/spawns.ml`, number `Mono.spawned_class`; an entry w/ an
  argument other than unit = `Process_entry.Spawned_process`. Tests `test_spawns`; programs
  that run: `end_to_end/apps.rb` (`spawning`). `Process.monitor` = `Primitive.Process_monitor`,
  by the pattern of `Process_watch` but counted as a registration (`Primitive.registers`) ->
  `Core_ir.Monitor` -> MONITOR; its origin =
  `Types.origin_argument` (`endKind` = spec/isa `end_kind`, spelled by `Types.spelled`); programs
  that run: `apps.rb` `programs_that_monitor`. A mailbox = `Types.builtin`
  `Mailbox`: no leaf (`Mono.spread_constructed`), no expression makes one,
  `Sendable` refuses it, so no region or locality rule names it. Tests:
  `test/codec_facts/` (runtest: `dump.exe` = figures of `cases.sml` at
  several limits, tables of the same types + of `Type_gen`'s random types
  as spec/codec facts (`Table_facts`); `check.rb` states the figures in
  spec/codec's cases, compares the tables' texts w/ the cases', and wants
  no finding on any table; new spec case = function of the descriptor's
  name in `cases.sml`; more random types: `dump.exe generated SEED COUNT`),
  `test/test_sendable.ml` (refusals, places, diagnostics, bounds;
  `Message_types` settles a program from its functions' argument types),
  `test/test_descriptors.ml` (sharing, numbering, misuse),
  `test/test_messages.ml` (whole programs: diagnostics of the build, aliases,
  forwarders, descriptors over two builds).
* **Entries of process classes, services** (M8.3e): `Process_entry` (lib/typing)
  = the one lookup + shape check of an entry (`find`: `Infer.app` settles by it,
  `Mono.program` roots by it, `Driver.entry_refusal` writes a class's refusal: what
  is wrong = `Process_entry.fault`, what to write, by the forms of the class =
  `driver/entry_refusal.ml`); a started class's entry may take its argument alone =
  `Process {message = None}`, no mailbox;
  free messages / result -> unit there (`settled`), so `t.ty` is closed and a
  root is a use of the entry at it (`Mono.root_key`); free elsewhere = refused;
  `Infer.app ~services` = a program that reads `Services.NAME`: one awaited
  variable a class (`Types.fresh_awaited`, never defaulted at a close), fixed at
  the service's first use (`note_service`), by the entry if declared before it;
  each service is an ordinary `Value` binder, its definition the primitive
  `Primitive.Service` before the program's items (`service_definitions`),
  `Value.Process (Class _)` in the evaluator, resolved by `App_run` at each send; a mailbox's messages reach `App_messages` as `Mono.met =
  Mailbox`, checked, not numbered; a spawned class's argument as `Argument`,
  numbered. Test: `test/test_process_classes.ml`;
  `mailboxes_unused` in `test/end_to_end/apps.rb`.
* **Processes in the evaluator** (M8.4a): `App_run` (lib/eval) = an app under a
  schedule (`run`: a list of choices, one act each: send, receive, return or
  fault) + `compare` (a recorded run vs evaluated: `Agrees`,
  `Agrees_as_prefix`, `Differs`, `Undecided`). `act` = the one transition.
  `Eval.process` = one process up to its next act: `Eval` performs an effect
  at a send/receive (`send`, `receive`, handled by `progress` alone), so the
  walk stays direct; each waiting process is
  resumed once or `abandon`ed (its stack leaks otherwise) -> replay by a
  fresh `run`, never by keeping a state. `Message_codec` = value <-> bytes by the
  receiver's mailbox type, on purpose not by `Codec_table`; a mailbox holds
  bytes, so nothing is shared. Slots by class order, the started classes first (`seats`), generation 0, services
  by class order. Source text -> app: `test/app_fixture.ml` (lib
  `app_testing`). Tests: `test/test_app_run.ml` (`every_run` = all
  interleavings). Trap: the message check is `Driver`'s; `App_run` stops
  with an internal error on an unsendable value.
  Time (M8.4b): logical; a schedule = `Turn` (a process acts), `Observe clock`,
  `Fire {process; token}` (a due timer served); `Sleeps {wake}` = nothing before
  that clock value; ticks at `app ~tick_hz` (tests: 1,000 Hz). `Logical_time` =
  the arithmetic, `Mailbox` = ring + registration slots + tokens, both pure and
  held to `spec/mailbox` by `test/test_mailbox.ml` over `mailbox_facts.txt`
  (`mailbox_facts/render.rb`: 70 s, once per change of the spec). All orders of
  a send, a timer, a deadline: `every_order` in `test_app_run.ml`.
  Chance: `Random.below` (basis/random.sml) = `Primitive.randomDraw` = `Core_ir.Draw_number`
  = CHANCE (71), a step outside the loop -> `smlm_peers_chance` -> `smlm_chance_draw`
  (runtime/src/chance.c). Number = f(start, app, slot, generation, count of draws); method +
  vectors `spec/isa/chance.dl`, `chance_cases.dl` (a program apart from isa.dl; tables
  `smlm_chance.h`, module `Chance`). Start = `smlm_port_t.chance`, recorded in `init`; posix =
  getentropy; boards: a firmware that runs programs reads its chip once + hands the word to
  `smlm_rp2_init_in` / `smlm_zephyr_init`, a test firmware states 0 (as nrf54l15, alif-hp, an547
  always do). rp2 = `chance.c` (count of reads, 5 ms bound, all alike = none) over each chip's
  `chance_block.h` (RP2040 ring oscillator bit, RP2350 TRNG block raw), host test `rp2_chance`
  over `chance_model.h`; Zephyr = `glue/chance.c` over the devicetree's `zephyr,entropy`, option
  `CONFIG_SMLMICRO_CHANCE` (tests' prj.conf turn it off), nRF54L15 = the generator itself
  (`glue/boards/nrf54l15_chance.c`: the driver waits unbounded), host test `zephyr_chance`, on the board
  case `chance` of `nrf54l15_ready_suite.rb` (seed: `SMLM_ZEPHYR_SEED_CHANCE_UNHEARD`); new
  board of Zephyr's: driver needs `get_entropy_isr`, else the start is stated, + its name in the
  firmware's `stack_targets_*.txt` (`smlm_zephyr_chance: ...`). Eval: `Draws` (`App_run.app ~chance ~number`; tests' default
  0, as the app runners'): no act, no effect. A draw nobody reads is still made. Tests:
  `runtime/test/test_chance.c`, `compiler/test/test_chance.ml`.
  Ends (M8.4c): each ended process owes `Clean`; a class w/ `restarts` also
  `Start` (first instruction; time alive counts from it) + `Begin` once the wait is
  over; a spent allowance or `Restart_app` -> `Halt` for each live process in slot order,
  before anything else; a restart of the app then waits from the last `Clean` on and is one
  choice, `Restart` (event `Restarted`, all slots); `Stop` = the host's. `App_run.owed` = the one list of these steps, what `Schedule_ended.owed`
  gives. `Restart_rule` = history + wait, pure, held to `spec/lifecycle/restarts.dl` by
  `test/test_restart_rule.ml` over `restart_facts.txt`. Tests:
  `test/test_app_restart.ml`; elsewhere `App_fixture.run_out` adds the cleanups.
  Spawns, monitors: acts `Took_slot` (the walk ended at a slot in its cleanup: the spawn's
  until it commits; `live.taken`), `Spawned`, `Monitored`, `Received_end`; `NoSlot`, the slot
  + the generation are derived, never taken from the record. A spawned process owes `Start`
  = its argument is out of its mailbox (`HeapLimit` before that is the one resource fault
  it can have); an ended one owes `Tell` for each monitor on it before `Clean`
  (`App_run.untold`). Tests `ends_and_starts` in `test_app_run.ml`; compiled:
  `App_programs.spawns`, `of_walkthrough` (docs/design/19's programs; `walked` = classes +
  `shows` by heading; all of them are built w/ their project files in `apps.rb`,
  `walkthrough_built`). A spawned class there states its ring: the harness knows no default.
  `basis/process.sml` holds `Time` + `Process` (one hidden structure knows what
  a duration + an instant are); `receiveUntil` = a loop nested in the function, not
  the function calling itself w/ `take`, so that `take` becomes code (test_message_steps
  "a wait and its loop by hand"). SML/NJ's shim gives the primitives looser types, so a
  comparison here needs its operand annotated (`instant : u64`). The primitives (`timeDue`,
  `processReceive{,From}{,In,By}` = one `Primitive.Process_receive {form; origin}`,
  `processSendAfter`, `processSendEvery`, `processCancel`) type + evaluate + compile.
  Compiled (M8.7d): `timeDue` = `Core_ir.Instant_after` = DUE; `processReceiveBy`
  = `Receive_by` = RECVBY; `processSleep` (instant in ticks) = `Core_ir.Sleep` = SLEEP
  = `smlm_peers_sleep`, and `Process.sleep` = two of them, the first until a clock
  reading later than the call; `Lower.lower_receive_by`: an option w/ its number in
  its own slots (Flat, Enumeration) = the step's span itself (`Whole_option`);
  one that is a reference (Nullable, Boxed) is made on the fall-through after
  one test (`Beside_message`), its object in the RESERVE before the wait
  (`Reservations.counts ~before ~after`, only for RECVBY). Token = 0 until reply
  targets. `receiveFrom*` = the same rows: the origin's three words are the value of
  the datatype `Types.origin` as they stand (constructor order = `Isa.origin_kind`'s
  numbers, words after the tag = its record in label order: `peers.c` writes them so),
  one leaf that `Lower.origin_of_message` adds to the message's; w/o it, three unread
  `u32`. A new kind: `spec/isa`, `Types.origin_argument`, `Core_ir.origin_payloads`,
  `Eval.origin_of`, `peers.c`. `processSendAfter`/`Every` = `Core_ir.Timer` = TIMER: duration, a word
  that says whether it repeats, message = one run from the token's slot
  (`Select.message_step`, shared w/ the sends); `processCancel` = `Cancel` = CANCEL.
  `processWatch` = `Core_ir.Watch` = WATCH, the same w/ the device's word for the
  duration. Key `registrations` left out (`Driver.ring_of`): the default where an
  operation registers the class's message type (`Mono.met` `Registration` ->
  `App_messages.Used {registers}`), + one for each device of the class of a kind that
  is watched w/ that type (`Watch {kind}` -> `watched`); by type, so a class that only
  shares it states 0; stated below the watches = a warning (`few_registrations`).
  Evaluator: `Mailbox.watch`/`.signal`; a signal = `App_run.Signal`, an input of the
  schedule (runner's line `signaled S G DEVICE TOKEN`, `recorded_serve_watch`); a
  fake's signal = `runner_devices.c` (`Probe.drop`; a strip after a refusal); program
  `device_apps/watches.sml`.
  Lent memory (take, take_prefix, fill) in the evaluator: `Eval.call_in_scope` = two
  acts, `Opened` (supplied: `Lends BYTES` for a take, `Lends_room N` for a fill,
  `Answers` w/ a case's number = declined; nothing = no bytes, no room) and `Closed
  {commit}` (what the driver gets; answers nothing), the callback between them in a
  region of its own (`Eval.within_region`, scope `Lent_by`); a count outside what was
  lent = `Bounds`, no `Closed`; a device lent already can only decline
  (`Already_lent`). A long operation = a fill, a `Signal`, a take. Tests +
  kinds `Stream`/`I2c`: `test/test_lent_bytes.ml` (`App_fixture.app ~kinds`). A
  runner's record has both acts as the lines `opened` + `closed`
  (`runtime/test/runner_streams.h`: a reader, a writer, a part on an I2C bus, a tag of the tests, each w/
  a fixed script); programs: `App_programs.lent` (`~parts` = the fields that need an address).
  A step that places operands at a run of results = `Slots.place_run
  ~shared`.
* Scoped calls in the core program: `Core_ir.Scoped_call` = status, word, leaves of
  the callback's results. `Core_check` `Scoped_interface` = the three properties of the
  callback's type + what the form lends (a mark dropped in `Initial.device_operation`
  = compiler error, never a user's diagnostic); `Locality_facts` prints `scoped` +
  a native named after the operation (dots -> `_`); `Effect_summary` gives it
  `Region_allocation` and refuses every waiting closure code of the callback's type
  (`Callback_of`, at the function; tests: `test_devices.ml` "a callback that ...").
* Scoped calls behind the core program: `Compute (Scoped_call _)` = one SSA instruction,
  last of its block, whose switch on the status alone leads to what the callback
  returned (`Ssa_check.returned_where`; elsewhere = a dominance failure;
  `Ssa_operands.scoped_call` = the call + its results). `Select.call_window` = callback +
  arguments, `call_results` + `call_slots` = where results come back, for every call;
  `Slots_ir.Scoped_call` = record, device's slot, slot the refusal's word is copied to;
  `Emit.scoped_call` = OPEN, CALLC, root map, CLOSE, copy. Tests: `test_scoped_calls.ml`
  (hand-made programs + faults of both checkers).
* Reply targets in the compiler (`Reply` in `basis/process.sml`): types
  `Types.Reply_to` (leaves u32 word, u64 serial) + `reply_token` (own type, one u32
  leaf; `=` on both token types = `Equal_integer U32` via `Primitive.kind`);
  core steps `Expect`, `Reply`; `Receive_by {closes}` = the token RECVBY closes
  with; `Reply.receiveBy` = receive form `Closing_target`. Evaluator:
  `Mailbox.expect`/`answer`/`close`, held to spec/mailbox by `test_mailbox.ml`;
  acts `Expected`, `Replied`, `Received_answer`. Apps: `App_programs.replies`.
* **Compiled apps vs the evaluator** (M8.6e; `make check-differential`):
  `test/app_differential.ml` builds each app (`Driver.app`), runs its image on
  `runtime/test/app_runner_{switch,goto,tail,collects}` (`runs`: grants, single
  steps), reads the acts back as `App_run.event`s + wants `App_run.compare` =
  `Agrees`; the apps of `runtime/test/apps/` + `runtime/test/device_apps/` (take a device; the app test has no board's table, so the boards run `blink` in the blink test alone, `probe` on hosts) (`NAME.sml` + `.toml`; run on a still
  clock too, so none may look at the clock until a time comes; also the
  ports' app test, QEMU + boards, through `arm-m/app_images.rb`, and the runtime's
  profile) are among them: each process returns the unit, `wrong` faults, so a new
  one needs no list. A `mailbox_bytes` or `registrations` that a manifest leaves out is taken from the
  build for the evaluator (`as_built`, `Driver.process_classes`), as the image has it: with 0 in its
  place a watch faults `Quota` in the evaluator alone. `settled` = slots whose acts must be equal in every run; `shows` =
  what some run must reach; `mailboxes_hold` judges `Full`, which `compare`
  takes as given. Time: the runner's clock moves by PACE a reading (4th argument)
  and to the next wake when nothing runs (`engine_run_on`, also `engine_runner`);
  lines `clock N`, `S G instant N`, `S G gave_up`, `S G slept`; of timers `S G registered TOKEN DUE`,
  `S G canceled TOKEN`, of replies `S G expected WORD SERIAL TOKEN`, `S G reply WORD SERIAL
  ANSWER`, `S G answer TOKEN BYTES`, `fired S G TOKEN COUNT` (`smlm_peers_serve_timer`), `S G tick
  TOKEN MISSED BYTES`, `S G removed`; of spawns + monitors `S G takes SLOT`, `S G spawned CLASS ...`,
  `S G monitored S G TOKEN`, `told S G TOKEN KIND`, `S G ended TOKEN KIND BYTES`; of ends `S G cleaned COUNT [TICKS]` (after every end),
  `S G begun`, `S G started` (class that restarts, or a spawned process has its argument), `S G halted`, of the app `restarted DUE S G ...`
  (`recorded_restart`) + `stopped` (5th argument STOP = clock value, `-` for none; 6th TAKES = runs from one take of the app's texts to the next; `stopped_runs`); a program that leaves a repeating timer to a
  process that never ends is `cut`, which fails: cancel it or return; a program w/ "Time." in its text
  runs `paced_runs` too, and `orders` names the order of answer, deadline and turn.
  The programs of `docs/language/waiting.md` run too: `App_programs.of_note` joins
  the `sml` blocks under each `##` heading; `noted` holds the classes + `shows` of
  each heading, so a new program there needs a row (else the check fails).
  Add a program = `App_programs.written`; a message type =
  `kinds`; random messages over the echo shape = `App_gen` (seed + count at the
  end of `app_differential.ml`). By hand: `app_runner_switch x.img FUEL OPTIONS`
  (lines stated in `app_runner.c`). Recorder = `runtime/test/app_record.c`, between
  the steps + `peers.c`: `recorded_interp.c`/`recorded_engine.c`/`recorded_text_queue.c` `#include` the
  runtime's source w/ the calls renamed, so any strategy or stress archive
  records unchanged. Seeds: `app_runner_seed_*` (`SMLM_PEERS_SEED_*`,
  `SMLM_CODEC_SEED_*`; `SMLM_RECORD_SEED_*` = planted in `recorded_*.c`, no
  runtime source changed). Programs that restart = `App_programs.restarts`; one must
  end `quiet`: its allowance spent or its last process waiting. A string that is no UTF-8: a changed image,
  `text_sent_unchecked` in `end_to_end/apps.rb`.
* Devices: `Device_kind` = facts of a declaration (`Kind` reads the text into
  it); `Kind_structure.declaration` = the made structure as an `Ast` declaration,
  whose helper names no program can write; `Initial.kinds_primitives` binds the
  raw operations (`Primitive.Device_operation`, typed by `Device_kind.answers`:
  words, status first) + types (`Types.Device`, `Types.Kind NAME`); `Infer.app
  ~kinds` types them after the Basis, but for a structure with `basis = true` in
  its declaration (a kind of the release only): made before the Basis's items, in
  their environment alone (`made_structures`, infer.ml), so `basis/NAME.sml`
  declares `structure NAME` over the made one of that name + a program has only
  that. `Infer.basis` holds such kinds, `own_kinds`; `~kinds` = the build's, whose own
  ones add nothing. `Process_entry.form` = the devices of an
  entry, with a mailbox or alone, `Mono.needs` = the image's needs; `Core_ir.Device_call` -> `DEVICE`.
  Runners' devices: `runtime/test/runner_devices.c`, kinds of tests
  `App_fixture.kinds` (a changed declaration = new identification bytes there). Bluetooth's =
  `runtime/test/runner_bluetooth.{h,c}`: the image's requests bind them (settings too), over the
  store of `ports/bluetooth/`, w/ a phone that writes a fixed list, a step behind each `read` or
  `count` (greatest length, none, one byte, two at once); program `device_apps/phone.sml`; or writes what
  `app_runner`'s last argument, PHONE, says, each where the app waits for nothing else (`-`: nothing).
  Kept values' = `runtime/test/runner_store.{h,c}`: the entries of `ports/store/` over a range that
  `app_runner`'s argument STORE keeps in a file from run to run; several starts over one
  file = `kept_over_starts` in `app_differential.ml` (each start: project name, file, program, what
  it must do), with the game that design 42 prints, the lamp of `compiler/test/kept_values/`, and the
  seeds `without_names` + `keeping_no_color`; the calibration there, stopped around + within its write,
  and a process that faults beside one = `ends_are_of_one_calibration`. A unit's check knows an entry by
  the release's row of its kind, and a runner's table of kinds has copies: `runner_show_entry`. Whose
  process a device's line names = `runner_generation`, from the slots that the record names.
  What a call of an operation costs: `app_runner_counts` prints `started PC COUNT` for each
  instruction, over all processes and restarts (`counted_interp.c`; an instruction in steps
  counts once, by a record of each process), and `cost_of` in `app_differential.ml` takes the
  difference of two counts of calls in every build of `Off_switches` (`test/off_switches.ml`, the
  off switches of both differential tests; a new option goes there).
  Built alone (`--target app_runner_counts`), `counted_interp.c` compiles for some 15 minutes; bytes on a
  bus = its `closed DEVICE N sent HEX` lines, two pairs of lines an exchange.
* `Locality_facts` (lib/core; M6.5c) = the validated core program as
  spec/locality's facts (`print layout checked`: text, one flat row per
  line; the schema's relations, plain OCaml `Row`, no generator: only
  OCaml writes the facts, Strata reads them as the oracle). One pass,
  nested blocks via `Core_tree.sub_blocks`, every computation matched
  exhaustively; tail = `One_continuation.passes_position`; boxed vs flat
  vs singleton = `Layout.placement`; symbols `f/v/r/c/s/t<k>` by first
  naming (region symbol = its block's id), natives `<primitive>_<type>`
  (`Primitive.name`: `deref`, `array`, `arrayZeroed(In)`, `freeze`,
  `arraySub`/`vectorSub`, `arrayUpdate`, `arrayLength`/`vectorLength`,
  by the object's leaf type) at the marks typing states on the
  primitive's type (`Initial.primitive_scheme`, read by `primitive_marks`;
  a region component has no operand; the print states no mark of its
  own). Trap: a mark there is part of the public type (`!` is
  `local 'a ref -> 'a`), so it changes typing too; a borrowing
  constant = a fresh `standalone` value per use (+ `closure` row for a
  closure object, so `call_env` holds its code); a `Call` w/ a
  `contract` = a `direct` call of `<code>_<type>` (`fn` +
  `ascribed(fn, code, type)`, type from the operands + contract, printed
  once beside the natives, `through_type`); `Decide` refused (core
  program only). Test `test/test_locality_facts.ml` (`FACTS=path` appends
  each print, for working out a new case). Check a print by hand: load
  `spec/locality/locality.dl` + the text into `Strata.program(...).database`
  and read `check.findings`. In-tree run: `test/locality_facts/` (dune
  runtest, so `make check-compiler`): `dump.exe` writes the print of each
  program of `test/layout_facts` and `test/end_to_end` (entered at `main`)
  and of each source case of spec/locality, `check.rb` extracts a case's
  source from its leading comment (`#` + 3 spaces; `DRIVERS` appends a
  `main` where a case needs one), loads each print into locality.dl and
  requires no integrity finding (the `forbid`s of the integrity section,
  Dangling, Duplicate; a rule violation is a reject case's verdict). Every
  case is built or deferred, nothing skipped: compiled, its findings equal
  by `shape` (label, numeric bindings, each name as the order of its first
  binding: compiler ids differ) to the spec's
  on the case's own facts; or refused by the front end w/ the diagnostic
  of its one rule (`FRONT_END`: region_not_innermost); or in `DEFERRED`
  w/ the item bringing what it uses. Kinds a case may name (`Tx.send` a fill,
  `Rx.withFrame` a take): `dump.ml`; a device = `General.unreachable ()` in the
  driver. `VIEW_ORIGIN` = cases whose facts give
  `Bytes.copyIn` a second origin, the view (tracker
  `locality_cases_copy_origin`). A deferred
  case the front end accepts fails the run: its item landed, so add a
  `DRIVERS` entry and drop the entry. A later stage stopping a case, a case
  w/ no `main`, or a `DRIVERS` entry that prints nothing fails the run.
  Seeded faults: a relation name, a removed `fn`, `param` and `direct`
  row, a mark changed in a callback's type; a deferred case left out, a built case named deferred, a built
  reject case's findings dropped. A case using `bytes` only as a type
  declares `type bytes = u8 vector` in its program. A new case needs a
  `main` (`DRIVERS`) or a `DEFERRED` entry. Trap: a region component of an
  argument tuple takes no position number (spec/locality README A1, as the
  core IR has no leaf for it): `f (r, xs)` has `xs` at position 1 in
  facts and findings. A builder w/ a body (`Vector.fromList`) never reaches
  `Locality_facts` as a primitive (Write_back makes every use, under any
  name, a use of the body; Lower refuses a `Body` primitive), so its marks
  in `Initial` never judge a call; verdicts of the name forms pinned in test_cli "a builder
  under every name"; `programs/vector_from_list_names.sml` pins only
  print/spec agreement (a print by marks would agree too).
  `Locality_check` (lib/core; M6.5d1) = the locality checker: `check rows`
  over `Locality_facts.rows` (`Row.t` is private: only the printer builds
  rows, so print and checker read one set) -> `findings` + `evaluations`;
  `verdict layout checked` = facts + check on a `Core_check.t` -> `Ok
  accepted` (token for `Ssa_check.captures`) or `Error (facts, findings)`.
  Provenance per function memoized on demand (`provenance_in`), summaries
  (`retains`, `retains_env`, `borrows` per result) by a worklist in DFS
  postorder of "reads the summary of" (callees + closure codes built);
  a grown summary requeues its readers. Retaining operations (heap part,
  heap/retaining region closure capture, store, retained argument) = one
  enumeration `sinks`: each value w/ the finding a strict origin of it
  makes; `summarize` reads the values, `violations` the findings (new
  operation -> add it there only; test_locality_facts "retention" pins
  direct + through-a-caller per operation). Calls of natives / through a
  value read through type marks (`target`). Code built at a type (a
  closure's `fn`): `fn_use_result_borrows` in `violations`
  (`built_at_type`), from the final summary vs the closure's type; a
  retained marked parameter shows in the body (the code carries the
  type's marks). Ascription: an `ascribed` fn is called through its type
  (`p.through_type`), and its code is held to the type (`ascribed_at_type`:
  `fn_use_retains_local_param` + `result_borrows`). Tail-call build error
  (`region_never_left`, M6.7a) = `never_left`, called from `check` beside
  `violations`: shape only (`tail` rows, `last_blocks` memoized), no
  provenance; spec `reaches(g, f)` = g, f in one strongly connected
  component of direct calls (`components`, Tarjan; linear). Its
  `accept_` program holds one function per condition, so each seeded off
  fails the run. Not checked:
  scoped interfaces. Driver (`locality_checked` in `driver.ml`, M6.7b):
  `Locality_facts.facts` (rows + `source` of each symbol, recorded by
  `mint` as the walk names it: never a second walk or table) ->
  `check` -> `Locality_diagnostic.diagnostics` (span at the retaining
  operation + text; places in the same file as `L:C`, others via
  `Span.describe`; no source names: Lower makes temporaries `t`, `arg`)
  -> `refuse_each`; runs after core validation, before the region
  refusal, so `local` marks w/o regions are checked. A finding field the
  spec's constraint does not bind (`store` of `local_in_mutable_field`)
  stays out of `text`. Goldens: `locality_diagnostics` in
  `test/test_cli.ml`; end to end `local_marks.sml` +
  `refused/local_parameter_kept.sml`. Programs not
  named `accept_L`/`reject_L` in `programs/` join the agreement run only.
  No innermost rule: `Core_check` (`Innermost_region`) refuses it on every
  program `rows` accepts (`Core_check.t`), so a check there is unreachable
  (spec/locality finding C1; cross-checked by `VALIDATED` in check.rb).
  A finding's `text` = `label name: value, ...` in the spec constraint's
  variable order; `labels` = what it reports. Agreement: `dump.exe` also
  writes `NAME.findings` and `facts/labels`; `check.rb` requires them equal
  to Strata's violations of those labels on every print (spec cases mostly
  skip: no `bytes` etc. in the Basis). Rule pairs: each label `L` needs
  `test/locality_facts/programs/accept_L.sml` (no finding) +
  `reject_L.sml` (findings of `L` only; `pair_problems`), so with
  agreement a rule off fails the run (seeded by patching a rule's emission
  out). A new rule in `labels` fails the run until its pair exists.
  `VALIDATED` (`region_not_innermost`): a violation on any print = an
  integrity finding (validation let a site through). Counting tests ("check" group of
  `test/test_locality_facts.ml`): `evaluations`, and `visits` (memo misses
  of provenance) on a chain of shared operands.
  `lib/ssa/` (lib `ssa`, unwrapped, pure; M4.5a) = design 8 "SSA and
  slots": `Ssa_ir` (type-only: blocks w/ parameters, block 0 = entry,
  instructions = core leaf computations, terminators jump / switch /
  return / tail call (direct, w/ environment, through a value) / fault;
  `func.role` = `Direct` | `Closure {captures}`: captures read from the
  closure on entry, before block 0, so no jump may target block 0 of
  closure code, `One_entry`; `Fn` / `Call_value` /
  `Call_with_environment` = instructions; `Ssa_build` raises an internal
  error on a plain call of closure code; regions erased: an instruction's
  `operation` = `Compute` | `Enter_region {region; limit}` |
  `Leave_region {region}`, terminator `Exit {target; arguments}` (private
  `Ssa_region` payloads, made only from a core `Region_block`; an exit's
  arguments have no mapper, only `relabel`; only Ssa_build names
  `Ssa_region.exit`, `make check-region-authority`), `func.region` (its region parameter); a
  placement / passed region = the innermost open; Ssa_build builds a block
  as Enter, body ending in `Exit`s, then an exit block whose params (new
  names, from the program's `Core_name.supply`, so `Ssa_build.program self
  names checked`) take the body's leaves and whose first instruction =
  Leave giving its block's params as the region block's own leaves
  (`defined`); `Ssa_check` `Exits`: only `Exit`s enter a Leave-headed
  block, an `Exit` enters only one; so a call ending a region body is no
  tail call; Trivial_parameters never removes an exit block's params or a
  value an `Exit` passes (it cannot rewrite the `Exit`), and has a function built in place's region parameter
  stand for the region its call passes (`Core_ir.body_in_place`)), `Ssa_check` (only way to a validated SSA
  program; `check captures program`: `captures` = `Ssa_check.captures a`
  of `a : Locality_check.accepted`, the abstract token only
  `Locality_check.verdict layout checked` makes (wraps the very
  `Core_check.t` it checked; `Locality_check.program a` gives it back;
  driver `locality_checked`; test pipelines run the verdict too; a
  `Core_check.t` won't type: `test/negative/captures_of_any_core_program.ml`),
  so every `Fn` / constant closure names code the verdict read as
  closure code (a lifted local fun = direct code, not in the map),
  w/ its captures equal to that fn's list in count + type, else
  `Contents`; closure code a pass makes after the verdict is refused, so
  a pass creating one carries its source fn's list; recheck of a pass's
  output: `captures_held t`; a program w/o closures: `no_captures`;
  dominators by Cooper-Harvey-Kennedy; reachability first;
  `Region_stack` = a stack of region names per block (`region_stacks`,
  function's region at the bottom, `region_step`; `entered_once`: each
  region entered at one instruction, never the region param), same stack on every
  edge, exit / placement / passed region = the top, call region iff the
  callee takes one, no borrowing value used after its region is left,
  stack = base at return / tail call; every instruction reads its operands
  in the scope before it + defines in the scope after `region_step`, so an
  exit's results = new values outside the region; a pass needs no rule for
  exits: they are operands like any other),
  `Ssa_print`, `Ssa_build` (decision-form `Core_check.t` -> SSA; tail
  calls selected while walking; `Jump_to_entry` / `Tail_call` = off
  switch for self tail calls; every function `One_continuation` (in
  `lib/core`; graph of calls + continuation sites, dominators from
  `Dominators`, shared w/ `Ssa_check`) calls `In_place` is contified:
  built as blocks of its host where the walk first reaches a call of
  it, every call of it a jump to its entry, no SSA function of its own,
  no off switch (a `while` is no special case); `Unreached` not built;
  verdict derived twice, never recorded (no mark on `Core_ir.func`):
  here + `Call_limits`; trap: a test whose `main` calls `f` once sees
  `f` built in `main`: give `f` two callers that continue differently
  (`f 3 + f 4`); a block another may go to once it ends (continuation,
  guard's pass/fail tree, join point reached only past a guard) =
  `Lazy.t`, reserved when first reached, so code that never ends (a
  fault) names no successor + `Ssa_check`'s reachability holds; join
  points reached through no guard (`sure_joins`) reserved first, in join
  order (keeps block layout); at the end, per function,
  `Trivial_parameters.removed` removes every
  trivial block parameter (Braun et al.; work list, chains resolved;
  entry + switch targets never), so an unchanged loop variable
  or a join passed one operand is no parameter; no `Ssa_check` invariant
  for it: every SSA pass editing edges/operands reruns
  `Trivial_parameters.removed` on its result), `Switch_folding` (takes
  `Ssa_check.t`, returns `Ssa_check.check` of its output: driver +
  `Ssa_pipeline` check construction, fold, check again; `Keep_switches`
  returns the first verdict; a jump of an int/bool/char/datatype
  constant (a case that takes no leaf) into a block that only switches on its one parameter, read
  once, goes to the case (each such block's cases indexed once in a map),
  unreachable blocks dropped + renumbered, then trivial parameters
  removed, and a jump to a block that runs nothing, entered by it alone, replaced by
  that block's terminator (`ended`: what puts `not (a < b)` and its switch in
  one block for `Branch_fusion`; blocks that run something stay apart: one
  block = one RESERVE); a switch on a
  `<=`/`>=`/`<>` read once tests `>`/`<`/`=`, cases exchanged, never at a
  float; off switch `Keep_switches` = `Driver.options.switches`; this is
  what removes a contified `not`; `test_emit` "what switch folding leaves
  alone", differential pinned "switch folding through an entry and a loop
  header"), `Known_lengths` (before ranges: a `Length` read once, moved before its loop, or constant; not out of a loop whose call may come back, nor in a function w/ a build open across blocks; trap: a closure's captures are defined in no block; off switch `Read_each_time` = `Driver.options.lengths`; tests `test_known_lengths`, counting test `known_lengths_hold`), `Known_ranges` (after folding, same verdict-in/verdict-out;
  `Ignore_ranges` = `Driver.options.ranges`; the one place that knows what an
  integer can be: `Interval` = interval of an operation's exact results,
  comparisons decided + operands refined on a branch's edge; `Counters` = a loop parameter's range from what each edge passes +
  the bounds it never passes (an equality with one -> an ordering, so `Emit.block_order` writes the test last; trap: the bound must be
  defined above the header; off switch `ranges = Ranges_without_counters`; programs: `Loop_programs.counted`); `Known_ranges` =
  one walk in reverse postorder (`instruction`), a result that is always one number ->
  that constant (`constants`; not a conversion's: costs a wide load), i64 -> int where every reader
  can (`Narrowing`), unread harmless code dropped (`live`). So
  `Bit_fields`, `Bit_parse`, `Build_plan` write every test + extension and ask no
  bound; new bound = a case of `Interval`, never of a caller. Its conversions
  that every value survives = misfit `Always_fits` (listing `fit@`), no step.
  Trap: a test program whose arguments are constants is folded once inlined:
  take them from a loop or an array (a `ref` read after its own write is the value written). Tests: `test_interval` (every small
  interval), differential `Range_programs`, `Constant_programs` (every power of two under each division, products then divided, fixed-point scaling to the ends of `int`, every type)), `Local_refs` (after switch folding, before ranges: a ref only read +
  written by its function -> values + block parameters; `Keep_refs` = `Driver.options.refs`; stays an object: any
  other use, placed in a region, written in a region opened after it, read for an exit; its parameters
  come first in a block, else slot assignment moves them each pass; tests `test_local_refs`,
  differential `Ref_programs`), `Constant_objects` (after value
  numbering, before `Sinking`: a heap construction of constants alone -> a constant object of the
  image, equal ones shared; `Build_each` = `Driver.options.constructions`; trap: a test that counts
  allocations or loads of objects written with literals must turn it off; `test_constant_objects`),
  `Dead_values` (unread parameters, ref reads, heap constructions; run by it + `Sinking`),
  `Value_numbering` (after ranges, same
  verdict-in/verdict-out; `Compute_again` = `Driver.options.repeats`; facts carried down the
  dominator tree, renames as it goes; what a call or a path between may write =
  `Written_places`, by class of `Separate_objects` (whole program, found per pass: what flows together =
  one class, by allocation line; `By_type_alone` = `Driver.options.objects`; a pass that makes a name for a ref
  calls `Written_places.like`; a new operation that moves a reference = its case there, else a miscompile);
  trap: `tidied`
  (`Switch_folding`) after it, never keep a fact with a value over a `Leave_region`; tests
  `test_value_numbering`, differential `Repeat_programs`), `Forwarding` (after `Flat_refs`, before `Sinking`: ref leaves + flat refs
  followed back over each path; a join takes the value as its FIRST parameter, else slots move it each time; a load only
  on the way into a loop whose first round reads it; `Read_after_joins` = `Driver.options.forwarding`; blocks on edges =
  `Edge_blocks`, shared w/ `Sinking`; tests `test_forwarding`, differential `Forwarding_programs`), `Sinking` (after them, same verdict-in/verdict-out;
  `Keep_places` = `Driver.options.sinking`; each payload leaf a
  constructor case's edge loads from an object -> `Ssa_ir.Load_field` at the
  head of its block (the only maker of `Load_field`, which `Ssa_check`
  `Built` holds to a constructor known to have built the object), then that and
  all `harmless` work (no fault, no allocation, no read of a ref or element)
  -> the first need per path (`route`), a join taking a parameter
  (`names_past`), an edge from a branch to a join a block of its own
  (`with_edge_blocks`); never past a collecting instruction (`may_collect`:
  a call only where its callee, or what that calls, may) where an operand
  is not live otherwise, nor a region's entry / leave; trap: two
  graphs: where a value is READ below = every named edge, whether an operand is
  KEPT = edges the code takes (`Liveness.of_blocks`, as root maps); mixing them
  puts a load inside a region or past a call; tests `test_sinking`,
  differential `Sinking_programs`;
  `Ssa_pipeline.compiled` defaults to `Keep_places`, the driver to `Sink`),
  `Flat_refs` (before `Sinking`; whole program; `Keep_objects` =
  `Driver.options.flat_refs`): a ref only ever read + written through its
  object -> its contents in the payload; gives a new `Layout.t` too
  (`Layout.with_flat_ref`: same representation, payload + shape kind
  `cell` change), so shapes and everything after it take THAT layout; makes
  `Read_flat` / `Write_flat`, never `Load_field`, whose leaf no program
  changes; trap: after `Sinking` a ref can pass a join and stays an object; tests `test_flat_refs`, differential `Ref_programs.held`),
  `Loops` (natural loops from `Dominators`: header + `holds` + `each_pass`, a loop inside another in both; test `test_loops`),
  `Held_bounds` (after `Branch_fusion`, before `Slots`: a loop that goes on while
  `x >= c` / `x > c` holds `c - 1` / `c` in a last header parameter (listing name `bound`), test
  `bound < x`, so `Tests_last` applies; a header that is block 0 goes behind a new entry; not
  where the constant takes two loads, a non-jump enters, or the loop calls; off switch
  `Keep_tests` = `Driver.options.loop_tests`; counting test `held_bound_counts_hold`; the
  parameter is trivial: never run `Trivial_parameters` after it),
  `Loop_constants` (last before `Slots`: a constant a loop's passes read = a header
  parameter named `held`, loaded once; tried by `Slots.func` + `Static_steps.blocks`, kept where the weighted
  steps are fewer and, for a constant of some passes, no block of the loop takes more; at most 8 load steps a loop, those of every pass first, then of some passes; 64 tries for each choice of the entry, 16 of them for constants of some passes; not in the fields of a build
  or message, not in a loop whose call may come back, `Recursion`; off switch `Load_at_uses` = `Driver.options.loop_constants`; counting test
  `held_constant_counts_hold`, programs `Held_constant_programs`; trap: a counting test of
  another pass in a loop w/ constants needs it off), `Loop_entry` (constant into a loop, a new entry block),
  `Static_steps` (steps of a function's text, before + after slots),
  `Liveness` (shared by `Slots` + `Sinking`; `Slots_check` has its own),
  `Ssa_operands` (reads of a terminator, substitution of operands). Tests:
  `test/test_ssa.ml` (hand-built
  program + each invariant broken once, a loop listing, `while` in place
  / nested / continuing / in tail, trivial parameters (match join,
  constant into a loop, a hand-built chain against label order),
  generator both modes w/ instruction counts + no trivial parameter left,
  in construction's output and folded;
  generator makes no `while`, but nested decisions chain against label
  order; `held_exn text` = name supply, verdict's captures, validated
  SSA, for seeding a capture mismatch and rechecking). Trap: running a
  test exe from the tree
  writes `_build/_tests` there; run via dune w/ `--build-dir`. Trap:
  test_ssa's pipeline has no Basis: a program using `!` passes
  `~basis:(parse_exn "val ! = Primitive.deref")`.
  Slot assignment (same lib; M4.5c): `Slots_ir` (type-only, mirrors the
  SSA program by position: per func frame size, `values` = first slot of
  each value of >= 1 word, per instruction `Compute {exchanged; reservation;
  moves; scratch; step_roots}` (`reservation` = an allocation's payload +
  header words, w/ the root map live on entry; from
  `Select.reserved`; emission groups them (`Emit.grouped` +
  `Reservations.counts`): one RESERVE per straight-line group of a block's
  allocations, before its first, w/ that one's root map; a group ends at a
  call or a step whose generated `balance_effect` is `Ends`, + splits past
  RESERVE's u16 count; counting tests `test_emit` "reservation";
  `step_roots` = root map of a step that collects,
  `Select.collects` = the opcode's generated `collection_point` column,
  never a list of opcodes) /
  `Call {record; moves; roots}`, per terminator the moves of a jump /
  return span / tail-call span, `Switch {scratch}`), `Slots.program` (Layout + `Ssa_check.t`
  -> slots or `refusal` {func; reason}: `Frame_full` (first slot past 256
  stops it: bounded search; one exception `Refused`, caught in `program`),
  `Slots.describe`; `Slots.written_width` = words a two-address op writes
  (a 64-bit compare or 64-bit fit writes a pair; takes a
  `Select.selection`); 12-word call
  limits = `Internal_error`), `Slots_check` (only way to `Slots_check.t`;
  own liveness by walking up from uses, simulates every move list on
  symbolic slots; invariants named), `Slots_print` (listing w/ `v@slot`).
  Algorithm: liveness dataflow; greedy lowest free run per definition in
  reverse postorder, preferences first (two-address first operand,
  parameter slot, call window, span word); `Exit` = a jump to Slots; a
  leave's results each prefer the slot of the block parameter they rename
  where it dies (`place_leave`; `Slots_check.leave_placement`), so a leave
  moves nothing in the common case (counting test "nested region leaves
  move nothing"); record slot = above everything
  live across the call; coalescing (`Slots.coalescing`, off switch
  `Keep_moves` = `Driver.options.coalescing`): a case parameter in its
  payload's own words where the subject dies (`payload_slot`; emission
  writes no move for a word in place), a run of operands on slots they are
  in (`place_operands`, before the result; only where
  `Select.keeps_scratch`; hints `Run_word`, `with_room`), a commutative
  operation's operands exchanged (`exchanged`, kept in
  `Slots_ir.Compute.form`, which also says `Constant_added` = `ADDOI`,
  `Select.added_constant`; read the selection w/ `Select.assigned`,
  never `Select.computation`, once slots exist); a function whose frame
  overflows under it = assigned w/ `Keep_moves`. Parallel moves via
  `sequential` (one temporary). Trap: a move list handed to `placement` must keep the
  in-place (self) moves, or the temporary can land on a word in place;
  the temporary is sought only when a cycle needs one.
  `Branch_fusion` (last SSA pass, driver runs it before `Slots.program`):
  comparison + bool switch of one block, result read once
  (`Switch_folding.read_once`), `Select.fuses` -> terminator
  `Compare_branch`; row, operands, which outcome branches = `Select.branch`.
  Liveness, root maps, checker see operands as terminator reads, no special
  case. Runs after `Sinking`: a load may stand between comparison and
  switch. Frame overflow under either family -> the driver's retry (test
  `crowded_frames_compile`). Tests: `test_select` (rows, edges of the fields), `test_slots`
  (operands live to the branch; an `ADDOI` result across a call = lowest
  place, `cx.crossing`), `test_emit` `one_step_branches`,
  `test/row_programs.ml` + counting test `row_counts_hold` +
  `full_frames_compile` in differential. Trap: a `Driver.options` default
  flipped in a scratch export = the way to build a compiler w/ a family on
  (`smlmc` has no option for it).
  `Select` (same lib) = the one instruction selection, shared w/ emission:
  `Select.computation` -> `Selected t` / `By_convention` (call); a placed
  allocation = ALLOCR under a Named shape (no RESERVE, no collection
  point), `Enter_region` = `ENTER rA` w/ the u32 limit loaded into one
  scratch word (`Select.entered`), `Leave_region` = `LEAVE`.
  `t.parts` = operands placed one after another
  at the result (`Select.first` = shareable first part, `Select.placed` =
  their words), the `scratch` constants, and steps whose B comes from
  the opcode's role in generated `Isa` (`Value` slot, `Scratch` offset,
  `Result_word` = result's own word, `Immediate`, also LI's constant);
  `Select.commutative` = the one list of commutative opcodes (constant
  exchanged into A: loaded into the result, no scratch). Conversions:
  design 9 sequences (`fit` by source signedness, 64-bit fit places the
  pair, widening `MOV`+`SAR 31` or `LI 0` on word 1). Flat / enum /
  nullable `Construct`, and a boxed datatype's null constructor (`[]`,
  `Leaf`: the null word) = parts only (tag = u32 constant of
  the constructor's number, payload, u32 zero fill). Boxed constructor w/
  payload = payload parts at the result + one `ALLOC` step (B = A =
  `Result_word 0`), `t.creates` = its shape's `Layout.subject` (emission
  maps it to an ID via `Layout.shapes`, passed to `Emit.program`); a
  boxed constant other than null = a reference to a constant object
  Lower writes (`Core_ir.Construction`), placed like any constant word.
  Where a constructor's value lies = `Layout.placement` only
  (`In_slots` / `Object_built` / `Image_singleton`; a payload of no word,
  `C of unit` or `C of u` w/ `datatype u = U`, = singleton); Lower,
  Select (`construction`, `payload_source`) and Emit (`tag_words`) read
  it, never decide it. Every constant construction goes through
  `Lower.constructed_constant`; a run-time construction of a singleton
  (`C ()`, `map C`) = its constant object (`Lower.construction`). A
  singleton object = `Core_ir.Singleton constructor`, header alone; its
  payload's one value is never spelled out (it doubles per nesting level
  of `C of t * t`); emission refuses a shape giving it payload words.
  Views (`bytes`, `bits`): `Mono.view_leaves` = three core leaves,
  `Core_type.Owner` (one reference word, built-in shape, no shape of its
  own) + bit offset + bit length (`int`); calls, tuples, records,
  payloads, closures carry them as any leaves. Top-level view =
  `Lower.view_constants`: owner = `Core_ir.Byte_string` object (type
  `Owner`, one per evaluator owner by identity, `Owner_bytes`), written
  by `Constant_section` (built-in byte-string shape, count word, bytes,
  zero pad); offset/length = `int` constants. `Lower.with_leaves` pairs
  a value's atoms w/ leaves (a view = 3). Bit patterns:
  `Lower.lower_pat` binds the subject's 3 leaves; the length leaf's
  pattern = `Core_ir.Pat_bits` (`lower_bits`): typing's layout
  (`Bit_pattern.t`, fields + schedule, apart from `Typed_tree`: trap:
  `Core_ir`'s interface must not reach `Primitive`, else
  `test/negative_fact` fails w/ "inconsistent assumptions"; its `Value_var` names = the same-test identities, so only
  `Bit_test.read layout` says lengths / tests, never a copy) + per field
  what the core program names: `Value` var, `View {offset; length}` vars
  (none at start 0 / static or whole length: read in scope), `Pinned`
  operand, `No_leaf` (skip, literal, binder no guard or body reads) +
  the constants its sizes name. New operand / binder position in a
  pattern: `Core_ir.map_bits`, `bit_operands`, `bound_by_bits`.
  Texts: `string` = the leaves of a `bytes` from `Mono.spread_constructed`
  on, nothing after Mono knows the type. Literal = `Lower.literal_constants`
  = the evaluator's own `Bit_string.of_text` (owner = the literal's
  `Source_text.t`, never copied: a literal's evaluation is O(1)); object
  source `Owner_bytes`, `Bit_string.same_owner` = one object per distinct
  literal text, by identity for a build. Literal pattern =
  `Text_pattern.layout` (typing/: one `u8` literal field a byte), lowered
  as any bit pattern (`lower_view_pattern`); match check + eval keep the
  literal. Reads by index, slices = `Lower.within` (index from 0 to last,
  else Bounds) + `bit_position`. Eval: `Value.String {bits; home}`, a
  `Bit_string` as `bytes`; `Bit_string.of_text`/`to_text`. Operators at
  `string` = overloads w/ a body (`Primitive.text_comparisons` ->
  `Primitive_lowering.form` -> `stringEqual` ... in basis/string.sml, found
  by `Basis_bodies`); `stringEqual` asks `stringSamePlace` first (one owner + one start = one text;
  may be false for equal ones, the evaluator's always is: a use must come to one answer either way); `=` / `<>` w/ a short literal operand = a match on it
  (`Write_back.match_on_literal`). `^` = `String.append` = primitive
  `String_append` -> `Append_views`, one build (no body: SML/NJ loads the
  Basis file, reads no builder). `String.concat` = `Bytes.concatHeap` of
  `stringsToBytes` (`Same_leaves`, no computation: a `string list` and a
  `bytes list` are one instance of `list`). A Basis function over texts = `fun`, never a
  `val` alias of a primitive with `local` marks: `foldl (op ^)` needs an
  unmarked type. Tests:
  differential `String_programs` (written, every fault, generated compares +
  literal matches), `string_counts_hold` (no allocation, loads up to the
  first difference); `test_basis` "against OCaml" (UTF-8 forms, order):
  the differential alone cannot catch a wrong Basis function, both sides
  run it.
  Bit tests of a match (`Match_compile.bit_tests`, driver option
  `bit_tests`): `Shared` (chosen) = the tree makes loads and content
  checks of the static fields; `Each_rule` = off switch, every rule its
  own. Shared: matrix cell `Bits` + column `view` = `core/bit_column.ml`
  (pure: what a row still tests, windows / cuts / positions the path has,
  `plan` = windows to load, `runs` = candidates, `decided` = rows after
  an outcome); `Match_compile` emits: `with_window` (load step),
  `with_field` (cut step), `with_values` (what a guard or jump reads),
  `contents_test` (literal run -> switch, pin in it -> `Test`). Which
  fields / contents are one = `Bit_test.shared_fields`, `same_content`,
  `excludes` only. Late fields (after a width read from input, not the
  rest) = the rule's guard, `Bit_rule.rule names Late_fields`. Trap:
  only rows through the first untested unguarded one are `live` when a
  load is planned; a load needs presence from the path's lengths.
  Tests: `test_match_compile` "contents of bit patterns select as first
  match" (random rows, both switches; oracle `bits_match` reads bits one
  by one; `loads_twice`), "a limit that admits each rule's own tests admits shared ones" +
  "past the limit with bit tests shared" (fallback + ratio; `compiled_by` tells it from sharing by the
  listing of the off switch; `compare_programs` accepts either form per match: one program can
  mix them), `test_emit` "shared bit tests at most double the code" + "sharing bit tests refuses
  no program" (functions near a branch's reach), differential `shared_counts_hold`.
  Bit code of a rule (`Each_rule`, and `Shared`'s late fields) = `core/bit_rule.ml`,
  `Bit_rule.rule`, called by `Match_compile.decision` for one rule and every match
  inside its guard, before the match's tree (so a guard's copy counts the code of the
  bit patterns inside it toward the limit; `~body` = the rule's block already compiled;
  `Bit_rule.program` = a whole program so, for tests; what loads, cuts and compares
  = `core/bit_code.ml`): `Pat_bits` -> `Pat_length` (wildcard at 0); `Bit_test.tested`
  false + no source guard -> loads + cuts start the body (no guard: a
  guard there leaves a `false` subtree no row covers); else the rule's
  guard walks every field (`take_fields`, CPS: each `check` a `Match` on
  a bool whose `false` block = `failure.failed`), then the source guard
  (copied, reads replaced), and gives the body the pattern's variables
  it reads (`read_by`). Tests that read that code before the trees call
  `Bit_rule.program names Every_field` (`test_lower.lower_bits`).
  Walk: `place` (anchor = `i64` after a width read from
  input, + constant delta); sizes in `i64`, every name/op result range-
  checked to `int`, divisor tested, `max` + `>= 0` (`size_value`); a
  start check (`land 7`) where the schedule says due; no end check
  (presence implies it); windows from `Bit_windows.divide` (greedy, <=
  64 bits, no width read from input inside), each `Load_window` at its
  last field after its end is compared w/ the length (static prefix:
  the length pattern did); `cut_field` (shift, reversal for `le`,
  low-bits conversion or mask/sign shifts); runs of adjacent literal/
  pin fields one equality (`compare_run`, pins range-tested first,
  `fits`); views made last, after the exact-end or rest-start compare.
  Tests
  `test_lower` "cuts of bit patterns", "a guard gives its body the cuts
  it made", "a bit pattern names what its fields give" (printer +
  checker), "loads of integer fields"; `test_match_compile` "the loop
  over bytes"; differential `view_programs` + `Bit_programs` (written
  matches, every spec/bitsyntax parse input as a whole value grouped by
  layout, telemetry frames + every prefix, each its own owner).
  `parse` = `Lower.lower_parse`: a core `Decide` made at lowering (the one
  before match compilation; `Locality_facts` reads its jumps), joins = the
  arms, tree = `core/bit_parse.ml` (`Bit_parse.tree`). `take` = input that
  reaches the known extent (compares the length only on reaching a field not
  yet `present`; whole windows; joined runs, `blame` finds the failed one);
  `short` = input that ends inside it (only fields that decide `Need` / `Bad`).
  `unfit` = an end check still owed, `longest` = extent's static bound, which
  drops it. Pieces shared with `Bit_rule` = `core/bit_fields.ml`; what a check
  makes = the `Bit_code.cx`: `guarding` (match in a guard), `testing` (`Test`
  of a tree), `unchecked`. Never-refused layouts: tests over every prefix
  `Bit_programs.*_parses`, `parse_form_programs`; counts
  `parse_counts_hold` (differential). Reason constants =
  `Constructor.of_parse_reason`.
  Builds: `Lower.lower_build` = operands + sizes (`lower_size`, checked
  `int` arithmetic), then `lower/build_plan.ml` (`Build_plan.plan`: the
  checks field by field, the last sum = the length, then `Reverse_bytes`
  for `le`), then core `Build` = reserve + writes + seal as ONE
  computation (also one SSA instruction, so no pass can part it;
  `Core_check.build_fault` = its shape, both checkers, invariant
  `Whole_build`: a build of integers only has the constant sum as length,
  any other a computed one the runtime proves). Fields: `Integer_bits`,
  `Copied` (view leaves), `Zeros`. Order of faults: size `Bounds`, start
  `Bounds`, end `Overflow` (= the checked addition, no test), value; whole
  bytes = the reserve's own test, before its room, never compiled;
  constant widths wait in `state.start.constant` until `settled` (before a
  check that faults with `Bounds`). Trap: a size can be constant only here
  (`let val n = 3`, an evaluated top-level `val`), so a constant that fails
  its check compiles and faults; static = `build_segment.static_width`,
  typing's.
  `Select` = the only place that spells BUILD/BUILDR, PUT/PUT64, PUTV,
  PUTZ, SEAL (`reserve_step`, `copy_step`, `seal_step`: one each for `build`
  and concatenation); copied views = scratch triples, first in the run, so
  slot assignment lays the run over the view's own slots where it can
  (`place_operands`); their owners are in the reserve's root map
  (`Select.scratch_references`). A size's names are uses w/o an expression:
  walk `Typed_tree_walk.build_size_vars` wherever variables are collected
  (`Captures`, `Write_back`, `Eval`). Refused by `Mono.build_refusal`:
  `Writers`, `Build_too_long` (every width static). Tests: `test_lower`
  "the order of a build", "builds refused"; `test_ssa` whole builds;
  `test_slots` the owner missing from the map; differential
  `Build_programs` (written, runs, spec/bitsyntax, generated from seeds;
  the runner stops at every fuel count and collects at every reserve) +
  `build_counts_hold`, `run_build_counts_hold`. A failed check must beat a
  full region: only `checked_before_room` shows it, since agreement w/
  the evaluator lets an earlier RegionLimit pass.
  Concatenation (`Bytes.concatHeap`/`concatIn`) = bodies `bytesConcatHeap`/`bytesConcatIn`
  (basis/bytes.sml): core `Build_step` = `Reserve` | `Copy` (PUTV) | `Put` (PUT/PUT64) | `Seal`,
  computations; what keeps the open build whole = `Ssa_check.Open_build` (while open only
  `Load_field` + `Copy` + `Put`, no whole `Build`, no end of function; extend `Ssa_check.build_part`
  to let a body do more). Trap: the loop of copies must be a function of its own body (one
  continuation -> built in place); shared by two bodies it is a call inside the build ->
  compiler error. Eval: `Eval.joined_bytes`, shared w/ `^`; counts `concat_counts_hold`,
  dropped root map `concat_root_seeds_caught` (differential), `test_ssa`
  `build_programs`/`build_forbidden`.
  Refs (core `New_ref` / `Read_ref` / `Write_ref`, one leaf each, lowered
  from `ref` / `!` / `:=` in `Lower`): `New_ref` = a boxed
  construction of the cell's shape (`ref ()` = ALLOC of B = 0);
  `t.fields` = `Select.field` list, one per word, run after the steps:
  `Load {word}` = LDF into the result's word, `Store {from}` = STF from
  the value's slot or its constant's scratch word; B = the ref's slot.
  `Write_ref` = the one computation defining no leaf: `Slots.compute` +
  `Slots_check.compute_placement` place only its scratch (`placed` = 0).
  A field result must avoid the ref's slot (`place_results` avoids
  operands; `Operand_overlap`). Trap: `:=` is a Basis function, so a
  test program using it is typed w/ the Basis (`Ssa_pipeline.typed
  ~basis:true`, `test_slots` `forbidden_fields`). The `ref` pattern is
  still refused (`Ref_pattern`).
  Arrays (core `New_array` / `Read_element` / `Write_element` /
  `Length`, from `Array.array` / `sub` / `update` / `length` in
  `Lower`; leaves checked by `Core_check.element_leaves`): `New_array` =
  ALLOCN, its parts placed from the result's slot (length at B, initial
  leaves from B + 1, reference written at A = B); `Length` = LEN. `Read_element` / `Write_element` read
  array + index in own slots (`Select.Element_at`: ref at B, index in the slot
  that the byte after the trailing unit names; a constant = scratch word; off switch
  `elements = Copy_operands`, form `Element_copied`); one word -> LDEW/STEW, two -> LDED/STED, packed byte ->
  LDEB/STEB, two packed bytes -> LDEH (LDEHS where signed, no SEXT)/STEH, whose index is a slot + a signed byte (`addend`;
  folded by `Known_ranges.addressed`, off switch `addresses = Constants_apart`), a byte of `bytes` at a known byte index -> LDBY (`Select.element_rows`; no table read; a row's form = spec/isa `states_element`,
  C `smlm_stated_element`); STE's element of one leaf is read from its value's own slots, the leaves of
  any other copied after the index; `Select.step` operands are
  `second` values: `Result_word n` (result's word n) or `Scratch n`
  (scratch word n), so a step may name scratch as A. An element of no
  word (unit) has A = `Immediate 0` (admission wants it). An element
  read is the one computation defining several leaves: `Slots.place_run`
  puts them in one run in leaf order (`Slots_check` `Result_run`).
  `Select.shape` = `Allocated` (ALLOC, reserved) or `Named` (ALLOCN,
  LDE, STE, LEN: shape operand only, no reservation; ALLOCN collects:
  `step_roots` = live across + `Select.placed_references` (copied
  initial element from B + 1), checked by `Slots_check` `Root_maps`). Tests: `test_lower` (lowering),
  `test_slots` `forbidden_elements` (Basis-typed), differential array
  programs (packed u8 / i8 / i16, unit, 6 reals, Bounds faults).
  `Select.switch` (subject's type + representation only) =
  `Compare` (one scratch run where keys are loaded: scalar, enum word, flat tag word), `Branch`
  (bool, nullable, boxed w/ null + one other), `Static` (one
  constructor), `Tag` (boxed w/ more: JNZ on null first if any, `TAG`
  into scratch word 0, keys in word 1). One test of a key =
  `Select.key_test` (`Apart` load + compare + JNZ, `Fused` load + `JEQ`/`JLT`,
  `Held` `JEQI`/`JLTI`, no load: `Slots_ir.Switch.branches` says which
  family; an ordering `Held` branches on NOT above, so emission swaps the
  halves); no scratch word where every key is held. A constant subject = `Static`:
  emission takes a constant object's case + payload from
  `Constant_section.construction`. `Select.payload_source` = where a case's payload comes from:
  subject words (moves) or `Fields` (LDF per word, emission's
  `case_edge_of`). Constants = `Compute` moves w/ `Constant_word`
  sources, checked by `Slots_check.compute_placement` like a call's
  window. `Slots.keep_words`: what each free slot still holds of a run the
  block loaded, so a later run skips those moves (`run_moves`); `Slots_check`
  walks the block for the same (`kept_after`, `holding`): change both.
  `rooms`: slots beside a placed run operand, left to the other operand where
  that takes no slot above `top`. Counting moves of a program: `bench/starts.rb`.
  Tests: `test/test_slots.ml` (listings, move + frame counts, each
  invariant broken once, generator both self-call modes, refusal at 257
  slots, reservations). Generator programs go through `Slots_check`.
  Differential
  written programs: lists, a tree, boxed w/o null; a seeded LDF word
  index must be caught (`field_seed_caught`).
  Function values: `function_value_programs` (each form of
  making/calling one; value calls in tail position of a let-bound fun;
  closures kept in a ref + a list; a 20000-deep tail call through a value, which
  would overflow the runner's stack if not a tail call and
  stays under its fuel cap); seeds: `field_seed_caught` on
  `seeded_closure_text` (a capture read from the other word) and
  `closure_shape_seed_caught` (shape section rewritten w/ the closure's
  payload one word short: admission must refuse w/
  `field_outside_shape`). `test_emit`
  `closure_operands` (each closure shape's link = the one function
  loading under it, LDFs from slot 0, indices in order) +
  `closure_allocations` (static ALLOC counts per function; a loop must
  be called twice or it is a loop in place in its caller).
  Constant-operand counting tests (loads, copies, scratch words) +
  forbidden samples for loads; the 256 sample is `x - i` (each value +
  one scratch word). `test/test_select.ml` = Select's hand table (every
  conversion pair both misfits, constructors, operations, switches) on
  Core_ir built directly w/ `Layout.program` over hand declarations.
  Trap: counting tests can't see which constant a load writes (a
  dropped tag hides behind the zero fill): pin a listing or a table row.
  `lib/emit/` (lib `emit`, unwrapped, pure; M4.6b) = design 8 "SSA and
  slots" "Emission": `Constant_section` (one writer of the constant
  section: `place layout shapes objects` gives each core constant object
  (`Core_ir.program.objects`, id order, contents reference only earlier
  ids: a vector's `Elements` or a constructor's `Construction`, its
  payload words as many as its shape's bitmap states) its offset, or
  refuses `Too_large`; `reference` = image reference word;
  `Emit.constant_bytes` writes header + count word + packed bytes or run
  words; test `the constant section` in `test_emit` states the words;
  objects Lower writes from evaluator vectors + boxed values, w/ sharing: `test_lower`
  `top-level table`, `constant sharing`, `i8 table`, `boxed constants`);
  `Emit.program search layout shapes constants checked` -> `Code_sections.func
  list` (function ID = place in the SSA program; a `Fault` terminator =
  `FAULT n`, n = `(Isa.fault_info f).number`) or a refusal
  (`Branch_out_of_reach`: delta past
  16 bits, no long form; `Too_many_functions`, checked
  before any ID is encoded; code past a section = `Code_sections.write` +
  `describe`). Review residuals: tracker `emit_review_residuals`. A branch to a jump goes past it (`straightened`; `Jump_as_written` = `Driver.options.jumps`). Block order `Emit.block_order` (`Tests_last` = the choice: `Chained` + `into_tests_last`: a loop header that leaves its loop by falling (`goes_on_to` outside `Loops.holds`) is gone on to only from inside the loop, so it lands after the loop, entered by a JMP; never block 0; counting test `loop_test_counts_hold`, programs `Loop_programs`; `Chained`: from the entry, each block followed by the one its code goes on to (`goes_on_to`: jump target, known case, branch zero case, compare default; none for a compare w/o default) while unplaced, so a bool branch = one JNZ falling into its zero case; off switch `Ssa_order`; counting test `block_order_counts_hold`); jump to
  the block written next elided; a branched constructor case that moves payload words
  goes through a stub after the blocks; a compare switch w/o default
  doesn't compare its last case; jumps through a jump-only block (a match
  leaf jumping to its clause's body) are not threaded: the chain places
  each before its target, so it costs nothing (measured, tracker
  `jump_threading` dropped); a compare switch searches its sorted keys (runs > 3 split by LT/LTU against the lower half's last key, `Upper` label; off switch `Compare_chain`). Items + labels, then two passes (lengths
  never depend on a delta). Root maps: item `Root_map slots` (zero
  length, like a label) put before `RESERVE` + before a step whose opcode
  has `collection_point`, after `CALL` (continuation); `code` keys each by
  the next instruction's PC; a continuation at a collection point takes
  the collection point's map (continuation's below its record must be within
  it, else internal error; a union would list a dead result slot), drops empty ones.
  `test_emit` `map_points` checks every map stands at a collection point
  or right after a call (generator property + `root_maps_at_points`). Tests: `test/test_emit.ml` (hand
  listings: sum loop both self-call modes, call chain, value switch, flat
  construct + switch, conversions, `FAULT` from SSA built by hand (no
  source reaches a fault: Slots refuses Basis lists);
  branch-out-of-reach refusal via 12,000
  bindings; generator both modes: emitted twice same, decoded back,
  branches on starts, no run-off). `test/ssa_pipeline.ml` (lib
  `ssa_testing`) = source -> validated SSA, shared w/ `test_slots`.
  Trap: the generator test can't see a dropped move (no semantics until
  M4.8); listings catch it. Admission of emitted code: `smlmc build
  [--listing P.lst] P.sml P.smlb` w/ `smlm-verify` beside it (`make check
  C=end-to-end` stages both in `$BUILD/bin`).
  Functions as code: `Mono.with_code names figures ~expanded written` =
  the program settled again from `written` (a `Mono.t`), keys w/ the code
  given; `Code_parameter` (which parameters take code, read from one
  function's text), `Captures` (what each fun, `fn`, `while` captures, read
  from text, shared by Mono + Lower), `Mono.decide` (the one place a call
  gives code or is declined: a figure, or a call standing in its callee; `written_function` = what counts: a `fn`, or a
  known function named w/ arguments missing), `Mono.given` / `declined`; Lower binds
  a variable in scope to `Operands` or `Code` (`bound`): code is applied
  (`lower_code_call`) or taken by nested code as the values it holds
  (`capture_parameters`, `pass_captures`), any other read =
  `read_operands`' internal error; a given function lowers to no operand
  (`fn_code`, `lower_function_value`), what it holds is kept (`hold`) until its
  call passes it after the arguments (`held_for` in `lower_call`; innermost call first),
  the instance drops its leaf (`given_parameters`); test
  `test/test_functions_as_code.ml` (keys as `FUNCTION FILE:LINE:COL`; reads
  the tuning programs of `bench/`, a data dir of the dune project).
  A parameter passed on by name, in its own place, in a full self call takes
  code too (`Code_parameter.passed_on`; `Mono.pass_on`: same instance, no
  decision); costs the same as a nested helper that applies it: write either.
  Trap: a parameter handed to another function (top-level helper, `List.app
  (walk f)`), or left out of a self call that passes another such parameter on,
  takes none; every Basis function takes code (test case `basis`,
  exceptions listed there w/ reasons).
  `lib/lower/` (lib `lower`, unwrapped, pure; M4.3b) = design 8
  "Monomorphization": `Mono.program names written entries` (entries =
  `Ast.long_name list`) first checks every entry, in order, before any
  walk (looked up in `Write_back.environment written`, the env the same
  elaboration left; top-level `fun`, group quantifies nothing, type
  `unit -> t`: stopgap `interim_unit_entry`; refusal = `Entry
  entry_error`, a walk's = `Walk walk_error`), then settles
  every instance reached from the entries before lowering (registry pass
  over all decs: funs, datatypes, vars of polymorphic local vals w/ the
  `code` (function + innermost `while`) they stand in, each fun group +
  val w/ `nested_in` = innermost fun or polymorphic val around it
  (`within`) -> work list:
  pending datatype instances (payloads spread), then pending value
  instances (definition walked), before next function instance (clauses
  walked, every exp/pat type spread)). Unreached code (Basis or program)
  never walked, never refused. `place` = `Function_place` (function
  body) | `Value_place` (value definition) = the one specialization
  context: its assignment = its parent place's + its own vars; every
  question (collect + Lower's `leaves`/`callee`/`value_instances`/
  `value_used`/`constant`) takes it; Lower's `cx` has no function
  instance (trap: asking at the enclosing function's place loses the
  value's vars = "a type variable with no instance"). Function key =
  binder + number of the place its group is declared in
  (`declaration_place`: walk up from the use's place) + leaf sequence per
  group var; value key = val's first var + number of the place its val
  is declared in + leaves per generalized var (one numbering over all
  kinds; same leaves = one instance; var a use's type doesn't fix =
  unit), so a fun/val nested in a value's definition is made once per
  value instance. Use of a polymorphic val from other `code` (nested
  fun, `while`) refused `Captured_polymorphic_value`. One funnel `spread`
  = `counted` (cut walk: 256 leaves per type + per datatype argument;
  4,096 nodes, a type var = the nodes of the structure it stands for,
  objects + function types included: `assigned.nodes`, computed once by
  saturating `structure_nodes` in `zip_assignment`, the one maker of
  assignment entries) then spread; mode `Make`
  (collect, refuses via `refuse`, path from `from` node) vs `Find`
  (lowering's `leaves`/`callee`/`value_used`: lookup only, miss =
  `Internal_error`). Cap `max_instances` 4,096 datatype +
  function + value together; refusal = counts per kind + 3 declarations
  w/ most instances. Size of the program: `lib/core/work.ml` (`Work`) = one
  count of steps for the whole build (`limit` 2^23; code node 16, in a build made again 8, type node 1):
  `counted`/`spread_node` + `Constant_key` here, `spend` in Match_compile, each build
  after a refused one in `Driver.built`'s `run` (`Work.again`); end =
  `Too_large` here, `Program_too_large` there; in the driver the program w/ functions
  as code is given up (its count dropped), retries skip to the first as written, then the plainest (own count, a warning).
  New stage or pass that makes code from few lines -> spend there. Largest real
  program ~220,000 steps (hostile corpus: <= ~13 s, 300 MB). `test_work` = hostile sources, each held to the bytes it
  allocates: a new quadratic text or walk shows there. Every `Walk` error has `path` entry -> instance.
  Datatypes listed in dependency order (DFS, explicit stack). Function
  position of `Apply` never spread (call/constructor/operation); any
  other function-typed node refused `Unsupported Function_type`.
  `Mono.describe` = listing for tests (values last). `Mono.layout` =
  `Layout.program` over the declarations, computed once at the end of
  `Mono.program`. Tests:
  `test/test_mono.ml` (programs typed w/ the Basis, or a test Basis via
  `~basis`; entries, exact listings, value instances, bounds at and past
  via written-out wide values, cap via nested datatype, lookups make
  nothing). Trap: a typed tree's annotation can't name a type variable
  yet, so polymorphic test programs rely on inference; an entry whose
  result holds a variable, as `'a list`, is refused (use `#2 (f x)` etc.).
  `Write_back` (same lib) = design 8 "Top-level values" write-back:
  `Write_back.program closed` (an `Infer.closed`) runs `Eval.program`
  itself -> `Ok Write_back.t` (abstract: tree + the values evaluated
  from it + the env its elaboration left) or `Error
  stopped` (stops the build); in the tree every use of a top-level binder
  whose value is a primitive (`val toInt = Primitive.u8ToI32`, the app's
  own aliases too) is `Operation p`, and every use of one whose value is
  another top-level `fun` (`val not = Bool.not`, chains too) is `Var` of
  that fun (direct call; first-class use = closure of the fun); one whose
  value is a constructor is `Con c`. A top-level `val f = fn rules`
  (variable pattern, definition directly a `fn`; also in a `local`,
  each of `val ... and ...`) becomes `Fun` group of its own, clauses = the
  rules, before `Eval.program` runs (`Write_back.functions_of_fns`, top
  level only: a local `val f = fn` stays a known closure), so the
  evaluator gives `f` + its aliases `Recursive { name = f }`. Inside any
  other top-level val's definition (run only by eval), every `fn` reading
  only top-level binders + its own is lifted (`lift_exp`) into a `Fun`
  group of its own, binder `fn` from `Infer.closed.binders` (the tree's
  supply), declared before the val, `generalized` = the type vars of the
  declarations around it; so a function value with an empty environment
  in a value is a top-level fun / constructor / primitive:
  `Write_back.function_use t func` = the expression it stands for (one
  funnel; primitive via `primitive_use`, so a builder = its body), `None`
  = no constant form (partial application, local fun, fn reading a
  let's or function's binder, fn made by a function at build time; the
  owner's 0.1 refusal of captured values = design 20 "Top-level
  closures", the two empty-environment kinds = tracker
  `function_values_in_top_level_values`): refused by Lower's
  `Function_constant`, whose text names them + proposes a top-level fun. A
  `local`'s hidden part is listed and written back as a visible one is.
  The one way in: `Mono.program names
  written entries` takes only a `Write_back.t` and entry names, so no
  caller can skip the write-back, pair values w/ another tree, or pass an
  entry binder of another elaboration (binder ids are numbered per
  elaboration); `Infer.closed` is `private` (only `Infer.program` makes
  one), so no tree + env of two elaborations (negative compile tests
  `test/negative/unwritten_tree.ml`, `mixed_elaboration.ml`). Other values stay `Var` (constants:
  stopgap below).
  `Lower` (same lib; M4.3c) = design 8 "Lowering": `Lower.program expansion mono`
  (names from `Mono.supply`, values from `Mono.values`) ->
  unchecked `Core_ir.program`; caller runs `Core_check` (failure =
  compiler bug).
  Pass 1 `scope_of`: tally each instantiated binding's text (uses, calls,
  binds, nested funs) -> `binder_types` (every value bound inside a
  function = local; else top-level -> evaluator's value as constants) +
  `captures` fixpoint (own uses + callees' captures - own binds). Pass 2
  per instance: env = source var -> operand list (simple patterns bind
  w/o a match: no copies); a polymorphic val's definition lowered once
  per `Mono.value_instances` (at `Mono.value_place`), its vars in
  `instance_env` keyed (var, `Mono.value_number`); `builder` collects bindings of the current
  block; params = own leaves then captures in binder order; `while` ->
  extra func `while.N` after its instance, a plain recursive function
  (no mark); `Core_ir.func.captured` names the enclosing variable each
  added parameter stands for. Limits of a call not here: `Call_limits`
  (`lib/core`, driver runs it on the checked core program before any
  pass): per `Own` function at its declaration, own + captured argument
  words <= 12, result words <= 12, in `Layout` words; `In_place` +
  `Unreached` have no verdict; same walk, first: every array/vector
  type anywhere (`Leaf_uses`, `lib/core`: payloads at the datatype,
  results at the function, each var at its definition) has element
  words <= `Image.element_words`, nested ones through refs/arrays/
  vectors. A `Call_value` whose callee type's parameter or result
  words exceed 12 is never refused: `Lower.unreachable_value_calls`
  (last step of `Lower.program`, judged by `Call_limits.value_call_fits`)
  makes it `Fault Unreachable`, since every closure of that type is
  refused at its code; trap: it must run after `Combinator_expansion`,
  which copies a combinator's body into its caller and drops the `fn`
  given to it, else the fault lands in a path that runs and `main`
  faults (test_lower `dead value call`). `over_limits` = the
  functions the check refuses (Arity_raising judges its output by it).
  Then `Layout.shapes` (driver): a ref cell or a closure over
  256 payload words -> `Layout.too_large_object` refusal (closure at
  its code's span; test `end_to_end/refused/closure_too_large.sml`).
  Function values compile through emission. Function values in
  top-level values: Mono's `constant_atom` walks every used top-level
  value against the use's `Types.t` at its place (not leaves: they lose
  how a type splits among type vars, `'a * 'b -> 'b * 'a` at
  (int*int, int) vs (int, int*int) = same leaves, two instances;
  `payload_type` = `Types.apply` of a constructor's scheme), once per
  `Constant_key` (object by `Value` stamp, type w/ each var's leaves) in
  `Constant_table`, each reference charged vs `Mono.max_constant_nodes`
  (`Too_many_constants`, before Lower's own budget). Result = closed
  `Mono.constant` atoms: `Data` (no function inside: Lower's
  `value_constant` by leaves, shared per layout), `Function` w/ a
  `function_constant` (`Calls` = callee instance Mono made + use + place
  `at`; `Applies` = constructor/primitive use + `at`; `None` = no constant
  form), `Construction`/`Elements` w/ `number` (holds functions: one
  object per walked type). Lower: `Mono.constant` at the use ->
  `held_constants`; `constant_closure` builds the code at `at` (cx place
  swapped, never the using instance's), in a scratch block (one `Fn`
  capturing nothing, dropped), `Closure code` via `object_for`, keyed
  `Function_code` (callee instance) / `Evaluated` (`Value` stamp, per
  leaf); holders keyed `Holding number`. Identity of eval objects =
  `stamp` (constructed, vector, function value; run counter, eval.ml
  `stamp`; globals true/false/nil/NONE 0-3); tables hash the stamp,
  never structure; scalars skip `Constant_table`. Regression programs: differential
  "... two splits of the same layout", "... two polymorphic local values".
  Applying such a constant = `Call_value` w/ a constant callee. Capture
  records: only `Lower.captures` makes them; a value of no leaf (unit,
  incl. a unit argument held by a partial application) gets none, so "no
  `captured` records" = "`Fn` passes no operand" in every pass;
  `Core_check.split_parameters` refuses a record of no leaf. Constant closures: every `Fn`
  whose code captures nothing -> `Lower.constant_closures` (last step of
  `Lower.program`, after `Known_closures`) makes it the one constant
  object of contents `Core_ir.Closure code` (via `object_for`, a header
  alone) and rewrites the var's uses to it (Lower's own `rewrite`, which
  writes results under the authority);
  `Core_tree.bindings` = every nested binding); so a call through it is
  `Call_with_environment` w/ a constant env, a known capture may receive
  it (`Core_check.closure_code ~closure_object`), closure code may be
  named only by an object (`Core_check.roles` reads objects;
  `One_continuation` roots every closure code by role; `Arity_raising`
  takes a body of no binding resulting in a constant closure as a builder). Lowering: a use as a value = closure of the `fn` of the
  first missing arg (`lower_function_value`), constructor/primitive =
  `lower_one_argument_value`; lowering marks no capture known and emits
  every application of a value as `Call_value`, w/ `applied` =
  `Known_name` (a `fn` applied where it stands, or a name `val`-bound
  directly to a `fn`: `Lower.applied_head`, from `tally_dec`'s
  `known_names`) or `Function_value` (anything else, a local alias of a
  known function incl.; Core_print: `call known` / `call value`);
  `Known_closures` (compiler/lib/core) derives known captures as a
  fixpoint over the whole program, solved once: `Known_closures.program`
  (end of `Lower.program`, before validation) marks captures + makes
  only `Known_name` calls `Call_with_environment`, so the locality facts
  read every other call through its type. After the verdicts the driver
  runs `Known_closures.direct_calls value_calls validated` (before
  `Arity_raising`): no fixpoint; reads the identities `Core_check.t`
  carries (`Core_check.known_closure`: `Fn` vars, known captured params,
  constant closures); `All` = every call, a constant callee incl.;
  emitted code = as if all were direct; off switch = `Driver.options`
  field `value_calls`, `Known_names` there: the calls the source makes
  through a function value stay `CALLC`. Test
  `reads_validated_marks` (test_known_closures: unmarked validated
  program -> call stays through a value).
  Trap: test pipelines (test/ssa_pipeline.ml, test_ssa.ml,
  test_arity_raising.ml) repeat the driver's stages, so a
  new driver step must be added there too (a polymorphic
  local `val` is lowered once per value instance, each w/ its own
  instances of the funs nested in its definition, so each sees closures
  of one code). Before it, `Combinator_expansion`
  (compiler/lib/core; `Lower.program expansion mono`, `expansion` =
  `Combinator_expansion.of_checked checked`: every Basis fun the
  structures `Option` + `Result` bind in `Infer.closed.basis_environment`
  (the env the Basis leaves), matched by binder: an alias expands, a
  program's own `structure Option`, before or after a use, neither hides
  the Basis's nor expands)
  replaces each plain `Call` of one by its body, renamed, recursively
  (a callee already open stays a call); a copied
  match drops subjects only named in every rule (clausal params); then a
  `Fn` var used once, as a combinator arg, only applied after expansion,
  its code named by no other `Fn` -> no `Fn`, each `Call_value` a plain
  `Call code (args @ captures)`. No off switch: part of the core program
  locality, effects + `Call_limits` judge. Counting
  test `test/test_combinator_expansion.ml` (closures + combinator calls
  of `f`; shadowing cases). `Arity_raising` (compiler/lib/core; driver runs it
  on the checked core program after `Call_limits` and `Known_closures`
  per `value_calls`; returns its own `Core_check` verdict of the kept
  attempt, `Keep_arity` = its input checked, so the driver validates
  nothing again; counting test `validations counted` in
  test_arity_raising: 3 `Core_check.checks_run` per build): a func whose whole body is one `Fn` of code `g` (= `fun f a =
  fn b => ...`, `val f = fn a => fn b => ...`) + a `Call f` whose
  answer's one use is a `Call_value` callee -> both become one plain
  `Call g'` (value args @ the Fn's captures w/ f's params := call's
  args); `g'` = clone of `g` as direct code (same params + `captured`
  records, body copied w/ new vars), made once per code, only when a
  rewritten call names it; chains (`f a b c`) raise through. Verdict
  kept by judging the whole output: `Call_limits.over_limits` on it (a
  clone = second entry to every function below it, so an oversized
  in-place callee at any depth can turn Own); codes whose clones reach
  one declined, pass redone; nothing to decline -> input kept. `f` + `g` stay (value uses). Off switch
  `Keep_arity` = field `arity`; differential reruns it (a refusal there
  fails). `value_calls` (see `Known_closures` above): differential
  reruns it; test_emit `alias_calls_kept`. Counting test `test/test_arity_raising.ml`. `Core_tree.uses`
  = operands a block reads (+ whether a `Call_value` callee).
  Inlining (`lib/core/inlining.ml`; driver `Inlining.program options.calls` after
  `Arity_raising`, before `Match_compile`): `Keep_calls` (input returned) |
  `Copy_calls {small; spread; loops; heads}` (the choice, at `chosen_figures` 8, 288, 128, 128, from the tuning group; `loops` = limit for a self tail loop, whose own calls are no sites, `loop_calls`; `heads` = limit of first tests). No splice: a chosen
  call names a fresh copy, `Ssa_build` builds it in place since it has one call. Steps: cut to
  live functions (`live_only`; roots = entries + closures of constant objects, objects never
  dropped: numbers = places), `One_continuation.derive`, its `parent` -> groups,
  `Components.of_successors` (Tarjan, callee first), one walk: `finish` gives a function's
  sites their copies (`Core_ir.map_bodies` skips a match's guards), then `judge` sizes its group.
  Runs twice: before `Match_compile`, and on its output, where each copy of a guard is a
  `Core_tree.Tree_block` and its calls are sites (`report.in_guards` = what the first run left);
  uncopied, the callee stays a function (`One_continuation`: root edge but for `given_to_call`).
  Size = `own_nodes` summed over `group`. Output cut again, `Core_check` +
  `Call_limits.over_limits` = []; a failure = Internal_error. Shapes: recomputed for the build
  w/ copies (a cut closure code has no function ID).
  Builds: `Driver.builds` = one list (copies; calls kept; also w/o the two families; also `Each_rule`), tried by
  `first_accepted`; refusal shown = first build w/ calls kept; the manifest's frame check
  (`classes`) runs inside a build. A new check that can refuse goes there too.
  First tests (`Inlining.with_first_tests options.first_tests`, right after; `Test_in_callee` |
  `Test_at_call figures`): `split` makes each arm that enters code a function
  (`Core_ir.arm_as_function`), the head left is copied per call. Which: `tree_recursive`, no
  `One_continuation.is_loop`, all names plain calls. Listing shows arms + heads under the
  function's own name; the `inlining` part does not report them. Tests: group "first tests" of
  `test_inlining.ml`; differential builds `both`, `many_copies`.
  Listing part `inlining` (sizes, sites, copied/kept, why a build w/ copies was refused) only
  when the pass ran. A stop in a copy names the call it was entered by (`Place`).
  Tests: `test/test_inlining.ml` (input via `Ssa_pipeline.raised`; `everything` = figures that
  copy all), differential builds `many_copies` + `copies_of_sequences` (`generous` figures: more copies than the rule's own) + `copied_calls_hold` (executed
  `CALL`s) + written "calls of small functions".
  Effect summaries (`lib/core/effect_summary.ml`): `program layout
  checked` on the very `Core_check.t` the locality verdict reads (driver
  `effects_held` in `lowered`, after `Call_limits`, before
  `Known_closures`, `Arity_raising`, `Match_compile` and every other
  optimization, so no off switch changes a verdict; a function built in
  place in SSA is still a function, checked + named in paths). Walks each function's `Core_tree.bindings` once (own
  allocations: `Fn`, `New_ref`, arrays, a `Construct` only where
  `Layout.placement` = `Object_built`; kind from placement: `Heap` vs
  region; `Region_block`/`Decide`/`Match` = no effect, their nested
  bindings walked). `lib/core/function_values.ml` says what each function
  value can be (links: `Fn` -> its code; param <- args of its calls;
  captured param <- captures of the `Fn`s; pattern / match result / region
  result <- operand; anything else = every closure code of the type, the
  value of kind `Anything`) + which values a function calls (`called`,
  `route` = calls to where it is entered, a lazy `Seq`: a chain can double
  with each function, so nothing may list one whole) + the calls by name
  (`named_calls`). Then one graph of facts (`Alone` f = whatever it is
  given; `Closed` c = with its captures; `Given` f = with what the program
  gives its params; `Held` v), settled per kind by `Shortest_derivation`
  (Dijkstra, a derivation may use 2 facts): so `List.app` has an effect only
  in callers whose own argument has it; `witness` = the reasons followed, `most_calls` calls at most, then `...`
  and the function that runs the operation.
  `check layout checked` holds each function's own `Core_ir.func.annotations`
  to `Given` + each code a scoped call can be given (`held`) to `Waiting`
  (summarizes only if one annotation or scoped call; a new computation that
  calls a function value must be added to `Function_values.binding`, or the
  summaries are unsound; one that only defines a value is safe: unknown
  origin). No annotation or scoped call = no work. Annotations:
  `@noheap` forbids heap, `@noalloc` heap + region,
  `@nosuspend` a receive or sleep; `describe` = `f is
  annotated @noheap, but f -> g -> the constructor Node allocates on the
  heap at FILE:L:C`, refused at the annotation. Annotation path: parser
  `Ast.Fun.annotations` -> Infer (`source_annotations`, every function of
  the group) -> `Typed_tree.function_binding.annotations` -> Mono instance
  -> `Lower.lower_function` puts them on each instance's `Core_ir.func`
  (closure code, loops: `[]`; `Arity_raising.clone` copies its code's).
  Traps: a new pass making a `Core_ir.func` by record literal must say
  whose annotations it carries; a wrapper code named for its known
  function shows twice in a path (`apply -> boxed -> boxed`); a curried
  full application is judged as written (`@noheap fun main () = add 1 2`
  over `fun add a = fn b => ...` refused under every switch, `fun add a b`
  accepted). Seed: `effects_held` on `decided` makes test_cli's "effect
  verdict and arity" fail. Tests:
  `test/fuzz_effects.ml` (random core programs run by a small machine: who
  waited has a witness, each path hop is possible, nothing waits that the
  by-type rule accepts; a failure prints the program's number),
  `test/test_devices.ml` (functions given to functions, in a callback +
  under `@nosuspend`),
  `test/test_effects.ml` (hand-built core programs; source programs via
  `Ssa_pipeline.accepted`), `test_cli` (verdict under chosen, Keep_arity, Known_names),
  `end_to_end/refused/effect_*.sml` (CLI goldens), differential "effect
  annotations held" (runs).
  `Core_type.Ref`/`Array`/`Vector` carry the held leaves, `Function`
  its parameter + result leaves; `Layout` =
  one `Reference` word; step 1 does not look through them, step 3 through a
  `ref` alone. Tests: no
  object op compiles, so a test names the type at `make ()` of `fun make
  () = make ()` (test_lower `wide_elements`). Refusals (`Refused` ->
  Error): `Constant_too_large` (the top-level values
  used make past 65,536 constants; an object's contents count once, each
  reference one more: tracker
  `lowering_value_constants_stopgap`), `Ref_pattern` (a `ref`
  pattern); a top-level vector = constant
  object (one evaluator vector at one type = one object;
  a value of a boxed datatype other than null = one `Construction` object
  per evaluator value, a singleton one per constructor per type;
  no ref/array reaches a top-level value: eval stops at creating one);
  anything Mono refused = `Internal_error`. Diagnostic names via `Types.printed_name`.
  Tests: `test/test_lower.ml` (each program + `with_main call` = entry
  `fun main () = call` appended (line numbers kept); goldens per
  construct, refusals at/past bound, counting: Construct count =
  constructions written, a polymorphic val's times its instances,
  generator property 2000 programs from their `main`: lowers + checks +
  same twice + counting; primitives through Basis names: `checked_exn
  ~basis:true` elaborates after the Basis (`Basis_fixture.closed`), only
  reached Basis code is listed; `option_conversions` runs every integer
  pair's option conversion at the bounds against
  `Integer_arithmetic.fits`). Regenerating goldens: `LISTINGS=FILE` makes
  `check_listing` append each actual listing to FILE; review, then paste.
  Trap: Alcotest writes `_build/_tests` into the cwd: run test exes from
  the log dir, not the tree.
  Well-typed programs: `test/program_gen.ml` (lib `program_testing`,
  M3.8) = type-directed QCheck generator of first-order programs
  (`generate ~floats`; `program` = `~floats:false`, used by the lowering
  tests, draws exactly as w/o floats; `~floats:true` adds `real`/`f32`
  literals, `+ - * /`, `~`, `abs`, ordering, catch-all covers only)
  (all widths, bool, tuples, enums + non-recursive datatypes, `if`,
  `let`, `case` w/ exhaustive non-redundant covers, local + recursive
  `fun`, faulting arithmetic; `~objects:true` (differential +
  test_program_gen; other callers pass `false`, draws unchanged):
  `List`/`Ref`/`Array`/`Vector`/`Arrow` types + datatypes carrying them,
  built (`[..]`, `::`, `ref`,
  `Array.array`, `Vector.fromList`, `fn` closing over scope, non-fueled
  `fun` as value) + read back (`[]`/`::` covers, `!`, `sub`, `length`,
  application, `:=`/`Array.update` of a variable before an expression;
  lengths mostly 1..3, indices mostly 0/1, so some `sub`/`update` fault,
  most read on); curried non-fueled `fun`, signature `result` = the
  arrow: `curried_fn_gen` `fun f p = fn l => e` (body one `fn`: what
  `Arity_raising` raises when called fully), `curried_clause_gen`
  `fun f p l` (lowered as one 2-arg function; exercises partial
  application + value wrappers), called fully (`Full_call`), on its
  first group, or as a value; loops given functions (2/3 of the programs
  w/ objects, `cx.loops_left`): `basis_loop_gen`, own top-level `h<n>` =
  `loop_item_gen` (`iteration_gen` nested `fun`/`while`, adapter; a call of
  itself, `loop_calling_itself_gen`, that passes its functions on (named
  `p<n>`), exchanges them or gives new ones, in tail position or not; a kept
  parameter = a value, `'a` carried, region), calls =
  `loop_calls_gen` (1, 2 or `versions` + 1 of one loop; values + ref `cell`
  declared first), what is given = `given_gen` (`fn`; local `k..` named w/ 0..3
  arguments given, its last missing; function in scope; `Code_holding`: holds
  exactly `leaves` or `leaves` + 1 leaves, drawn only where they fit the words of
  a call, `leaves_held_gen`); figures = `Program_gen.figures` (shipped `leaves`,
  few `versions`), which `many_copies` builds within (every other build = the
  shipped ones);
  observed via `reading_gen` (each read variable decides it) + `looping_main_gen` (result = what the
  calls left); alternatives behind `weighted_choice` (trap: a generator of
  expressions built eagerly in a `oneof` list costs exponential time);
  a loop's `binder_ty` is `Loop_ty`; `let` of a curried function value
  (`Let_curried`: `fn` of `fn` = a known closure, which the pass leaves;
  a curried `fun` as value; first group applied) applied
  (`Value_application`); `main` takes such a function's range half the
  time (else full calls are rare); regions (objects only): `Region_block`
  (limit from `region_limits`, all far above a block's needs; scratch of
  the runner 4096 B still bounds them -> RegionLimit = no verdict),
  `Let_placed` (`::`/`ref`/`fn` `at q`, a constructor only w/ a payload of
  two 64-bit scalars (`placeable_constructors`), `Array.newIn`,
  `Vector.fromListIn`), `Region_loop` (`while` placing a few times),
  `fun f (q : region, ...)` called w/ innermost region (`callable`,
  `region_arguments`; never a value, never curried). Locality by
  construction: placed values bound only in `cx.locals`, read only as a
  reader's object (`subject_gen`, `case` on a local -> binders local);
  `fn`/`fun` bodies: `closure_cx` (no region innermost: nothing placed in
  a region opened outside the body, only in a block it opens; heap
  closure drops locals; `~placed:true` = `fn ... at q`: captures that may
  borrow become locals, local functions out of scope). Probe what the
  check accepts: `smlmc build F.sml OUT` ("cannot run smlm-verify" =
  passed the front end + locality). Generated program refused by the
  build = failure (`check ~refusal:Refusal_fails`), not no verdict;
  evaluator `Region_ended`/`Region_stored` (`Region_stop`) on a program
  the build compiles = failure, any program; `differential` prints how
  many use a region + their off-switch reruns, + the programs that give
  code by kind (`code_kinds`, read from `Driver.instances`), failing below
  `least_programs_with_code`, + its stops in a copy / in a given `fn` (both
  counts: the `many_copies` build only).
  Trap: QCheck2
  `let*`/`and+` split the random state even over `Gen.return`, so a draw added only w/ objects
  must sit in a branch the no-objects path never enters;
  names the Basis -> type it after the Basis; top-level `val` +
  `main` result types reach no object (`allowed No_objects`), so results
  stay words; top-level `val` bodies build no object + call no top-level
  function
  w/ objects on (build-time evaluation refuses ref/array; trap: a callee
  body may build one); ref/array elements have no function type, so no closure
  reaches itself through a cell); answers `Ast.program` + intended type
  of each top-level binder. Termination: recursion only through a fuel
  param (literal 0..3 at calls). Traps: a non-`int` literal needs a
  constraint unless its context fixes the type (`cx.typed_by_context`:
  set at annotations, call + constructor args, function bodies; cleared
  at `let` + top-level `val` definitions, `case` subjects, comparison +
  equality operands), else it
  defaults to `int`; binder names carry the walk depth, so none
  shadows. `test/test_program_gen.ml` = round trip, intended types,
  match check, Eval answers values or a `Fault` (never `Unsupported`/
  `Too_deep`/exception), same answer twice (seed 38, 2000 each, over
  `~floats:true`, once w/o objects + once w/), and floats drawn in a
  fixed sample.
  Float text: `basis/real.sml`'s `local` = tables, `digitsOf` (Ryu, one conversion for both formats,
  scalars only), `rounded`, the writer from the end (`put`, state of 8 words: a function takes at
  most 12), `number` (one layout; every form = suffix + `number`), `textIn`; `StringCvt.realfmt` in
  `string_cvt.sml`. Tests: `test/float_texts.ml` (programs), `test_float_text` (evaluator:
  `shortest.txt` + `generate.rb wide`, written by dune), `check_powers.rb` (tables exact), `check-differential`, `check-smlnj`
  (`Oracle.fmt` respells SML/NJ's `1.2E~3`).
  `basis/math.sml` = `Math` at `real` (msun by redesign): constants +
  tables first, as bit patterns, code after; `sin`/`cos` past 2^20 pi/2
  reduce in `reduceLarge` (integer columns of 2/pi digits; the one
  allocating path). Basis order: `vector.sml`, `array.sml`, `math.sml`
  (its tables are `Vector`s), `real.sml`; `math.sml` before `real.sml` (SML's
  `Real` contains `Math`, as SML/NJ + MLton build Math on primitives):
  math's hidden local defines the few `Real` members it uses from
  `Primitive`; `Real` holds `structure Math = Math`, `F32` its own
  `Math` (each f32 function = real one on widened args, rounded once,
  `fromReal`); each structure declared once. Trap: a Basis file before
  `real.sml` has no `Real`, `real`, `floor`. `test/math_vectors.ml`
  (lib `math_testing`) = `math.txt` read as calls + bound + evaluator's
  bits; `test/test_math.ml` = every `real` line, then every `f32` line,
  through the evaluator, one program of top-level vals per type, each
  within its bound; differential.exe (arg MATH_VECTORS) = same vectors as
  float programs whose expected bits are the evaluator's (build's
  top-level value + VM's call in main), then VM fuel per Math call
  (`math_calls`, call less identity step; typical calls bounded =
  counting test; figures: tracker `math_call_fuel`). Runner fuel:
  `run_vm_spending`. test_math reads `float_reference/math.txt` from cwd
  (dune runtest copies it; a bare `test_math.exe` needs the file beside
  it). Seed check: change a
  `twoOverPiDigits` entry -> large `sin`/`cos` lines fail. Cost of a
  call in evaluator steps = `outcome.steps` of `val v = CALL` less that
  of `val v = 0` (figures: tracker `math_call_fuel`). Trap: test_basis's
  binder list names nested binders by full path (`F32.Math.sin`); the
  check compares the part after the name's last dot.
  Float reference vectors (M5.10a, `test/float_reference/`):
  `math.txt` (sin cos atan2 exp ln pow, real + f32: `ARGS RESULT LOW
  HIGH`; RESULT correctly rounded; accept = same sign bit as LOW/HIGH +
  magnitude bits in [LOW, HIGH]; exact lines LOW = HIGH = RESULT, NaN =
  canonical; never count floats: endpoints already at exact value's
  ulp) + `shortest.txt` (shortest digits,
  SML toDecimal form) = committed fixtures, spec-independent; regenerate
  `ruby compiler/test/float_reference/generate.rb math|shortest > FILE`
  (needs bundled gem `bigdecimal`; seconds; deterministic). Oracle =
  exact Rational, BigMath at two precisions as an interval, or
  directed-rounding bounds (integral pow); grow until every value of the
  interval gives the same line; shortest real also vs Ruby's `Float#to_s`. Never edit by hand;
  SML/NJ pairs no `Math` function (SML fixes no bits).
* The write of a value of bits, for the steps of a build:
  `runtime/src/bit_write.{h,c}`: `smlm_bit_write_begin/_integer/_copy/_zeros/_end` over figures only
  (size, position, bulk progress, unfinished byte), storage passed at each
  call; every size tested before a byte moves, a refused call changes
  nothing; bulk chunks of `SMLM_BULK_CHUNK_BITS` (spec/isa `bulk_chunk`,
  words) from the operation's first bit; the caller clears the start bits.
  Tests `test_bit_write.c` (a model of one bit at a time), seeds
  `SMLM_BIT_WRITE_SEED_*` -> `test_bit_write_seed_*`.
* `runtime/` C RT, CMake: `include/smlmicro.h` = design 14 interface
  (gate-owned types incomplete, comment names gate); `src/` RT
  (freestanding; `defs.h` private defs; `units.h` = unit types of RT
  interfaces (`smlm_code_units_t` code units: PCs + lengths, `smlm_words_t`,
  `smlm_function_id_t`, `smlm_fuel_t`; bytes plain; wrap w/ `smlm_code_units()` etc., read
  `.raw`; c-style "Values that must not be mixed"); header: codes =
  `uint32_t` typedefs + anonymous enum constants (no enum type crosses),
  C99-form layout asserts `SMLM_LAYOUT_CHECK` (new interface struct -> add
  its size + offsets; no target-dependent padding, explicit `unused`
  member instead); `engine.{h,c}` = M2.1 engine core: `smlm_required`,
  `smlm_size_arenas` (each arena for the host's class set; the one home of
  "no FAST -> NORMAL holds FAST's share"; hosts never re-add), `smlm_init` (pure checks in design 14 table order, then one write: engine
  struct at NORMAL base + zeroed app table + scheduler books table +
  queue rings),
  `smlm_run` = `smlm_sched_run` w/ engine as env (observe = clock ->
  period, then `smlm_ring_admit` per queue in order; poll = ENDED/STOP/DEADLINE; call = `smlm_interpret` on slot's
  process, lent `stop_reader()` (the address of `stop_flag` +, w/ a port
  `poll(spent)`, `tell_port()`; the engine's poll goes through it too), scheduler.h contract
  checked + trap; a stopped call -> `stop_found()` (reason + trace record,
  no second load) + `SMLM_SCHED_STOPPED`, on which the scheduler returns
  STOP at once, turn saved; first hand-out arms alarm,
  return disarms; wake 0 iff `smlm_sched_runnable`; mandatory queue =
  `e->mandatory`: halts under way (`halting` = first such app slot, its
  `visited` slots), then ended holders in order of their ends, linked by
  `smlm_held_t.next` of their first rows; `do_mandatory` its call,
  `halt_tranche` + `reset_tranche` its units, `pay_mandatory` their account +
  record; `end_process` = the one end of a process, by its step or a visit),
  `smlm_stop` -> `halt()` (sets `smlm_peers_t.halted`, constant; the one change
  a policy's halt makes too), path into a process -> only via
  `smlm_peer_live()` (peers.h: live + app not halted), `smlm_start` wakes started processes of apps not stopped (cannot
  fail), `smlm_request_stop`; internal `smlm_engine_layout(cfg, limit, ...)` =
  the one size computation (limit = target SIZE_MAX; tests pass
  `UINT32_MAX` to check 32-bit arithmetic), `smlm_engine_load(e, demand,
  fill, ctx)` = the one reservation funnel (design 14 "Reservation"):
  demand {fast, normal, scratch} checked whole vs each class's room (its
  configured share, not the arena), taken cleared (FAST w/o arena ->
  NORMAL, scratch last; `fast_bytes` 0 -> `place()` of the loader puts FAST
  classes in NORMAL, on its share: `smlm_engine_has_fast()`), `fill` runs, failure -> marks restored + no
  slot, success -> scratch given back + slot holds `smlm_admitted_t`
  (code, process slots, ready words, count; the count + ready words go to
  the scheduler by `smlm_sched_give_slots`); no other reserver; an app's
  processes = the slots of its image's process classes (`smlm_class_t`,
  `admission.h`: `start`, `slots`, `memory`), numbered started classes first,
  in table order, then the spawned ones' empty slots, which the scheduler
  reaches one spawn at a time (count = highest slot that has held a process,
  `smlm_sched_reach`; `peers->started` = the started classes' slots); `smlm_app_layout` +
  `smlm_app_layout_class` = the one layout of their slot table, ready words
  + a run of `slots` blocks per class (NORMAL or FAST, as the class names;
  O(classes)), walked by `loader.c` `place()`; each block laid out by
  `process_block.{h,c}` (records, stack, object memory; pure, < 2^31 bytes)
  started at load; slot (`smlm_process_slot_t`) = process (NULL once ended),
  stack, end; `smlm_engine_processes(e, slot)`,
  `smlm_engine_ended(e, slot, process, &call, &stack)` = how tests read
  the result (stopgap, `host_learns_app_end`); test `test_run.c`; `smlm_engine_app(e, slot)`; `smlm_init` checks copies of cfg,
  port, descriptors (stored = checked); `loader.c` = M2.4b `smlm_load`:
  image outside arenas -> container -> no policy, only sections
  `smlm_loads_section()` offers (else UNSUPPORTED), class table -> funnel w/ admission (app role)
  as fill; code borrowed from image (no copy); `*out` not
  written (G8a); test `test_load.c` (images: `smlm_sample_program`,
  `smlm_sample_app` w/ classes in `container_samples.c`); `ring.{h,c}` = a queue's ring (design 14 "The
  queues"): shared words published/released/lost (C11 atomics, no RMW in
  a handler) + engine-only `admitted`; index arithmetic = pure inline
  `smlm_ring_has_room`/`_slot`/`_admissible` in ring.h (CBMC harness
  `test/cbmc/ring_indices.c` in `make check-cbmc`, seeds
  `SMLM_RING_SEED_FULL_LATE` / `_MASK_CAPACITY`); `smlm_ring_post` (producer),
  `smlm_ring_admit` (observation only: one acquire load of published),
  `smlm_ring_take` (engine consumer; no caller in RT until G8b serves a
  queue), `smlm_ring_lost`; rings after the books in NORMAL,
  `smlm_engine_ring(e, q)`; `smlm_event_t` = stopgap {kind, value}
  (`event_record_stopgap`); seeds `SMLM_RING_SEED_*` -> `test_ring_seed_*`
  (test/CMakeLists.txt); other unoffered calls return
  `SMLM_ERR_UNSUPPORTED` or stay undefined; `scheduler.h`, `sched.c` (header not `sched.h`:
  `src/` is on hosts' include paths, where glibc's `<spawn.h>` would read it for
  the system's) = M2.2a/M2.3
  trap: cycles of a scheduler change on the nRF54L15: bytes put before all
  code keep scheduler + interpreter at one distance, + that distance alone
  moves a turn's end by 400 cycles; also move `sched.c`'s code alone;
  scheduler: static pure `decide(s, left, polled, mandatory)` -> `plan_t` =
  everything up to the next answer or observation or the end of a turn (END,
  alone; else [PASS] [POLL] then ASK, IDLE, GRANT or [ROUND] [DISPATCH]
  HAND_OUT); `apply` = the one function that carries a plan out, round and
  dispatch only with their call; `smlm_sched_run` = alternates the two via
  `smlm_sched_env_t` (worker `call(smlm_sched_worker_t)`: kind
  SLOT (app, slot), SOURCE, MANDATORY; `observe` -> whether a later period was
  entered, decided by the engine's `smlm_period_advance` alone; `poll`;
  `mandatory` = whether the mandatory queue has work, read once a decision;
  optional `step` told every step before it is applied); workers made ready only by
  `smlm_sched_wake{,_source}` (host between runs; engine from a unit or
  observation), unready only by own WAITING answer; mandatory
  queue first, paid from `left` alone, no book/cursor; service turns lent
  from `smlm_sched_service_t` allowance, alternate w/ app turns
  (`last_kind`); a hand-out = all the worker may spend (min of credit +
  left; mandatory: left), so a turn lies in one call; several turns of one call
  = `smlm_sched_next_turn` (the engine's `next_turn`, lent to the interpreter as
  `smlm_turns_t` beside the stop flag; asked for by `interpret()` when a strategy
  returns out of fuel): ends the turn + begins the next iff `alone()` = the slot
  is the one ready worker (`ready_count`, kept by `set_ready`/`clear_ready` only), else the call ends + the loop decides; off:
  `smlm_engine_set_turns_in_place(e, false)`, always off in single-step mode;
  a call begun beside another worker is lent no turns (`smlm_sched_may_go_on`);
  the profile build's `engine_runner` runs an image both ways, else the profile
  takes the loop for cold code and two busy apps pay;
  `test_next_turn` = both ways over random worlds, one log; a new kind of
  worker or reason to stop -> `alone()` + model's `AloneAsked`; the scheduler knows no POLL,
  the worker polls inside its call (`fuel_window.h`) + answers STOPPED ->
  RETURN_STOP at once, nothing judged or observed; a waited worker's turn judged (`judge_turn`: PASS only if the next
  holder's unit fits, else END) once the mandatory queue is empty; a cost holds only for `cost_of`;
  books lent at dispatch, returned at END; only a call that spent fuel
  moves cursors; driven by `smlm_run`;
  tests: `test_sched` (spec/sched oracle, apps only), `test_sched_counted` = it
  over a scheduler that counts its work (`SMLM_SCHED_COUNTED`,
  `smlm_sched_work`), `test_sched_service`
  (synthetic engine "rig": slots w/ devices, a halt, mandatory queue, sources; rig
  checks overtaking, books moved by a tranche, hand-outs, pass counts),
  `test_processes` = several real processes of an app + of two apps, each
  ending as alone (end, stack, fuel by the trace) at every grant + stop,
  every program of spec/isa's process vectors as one app, refused loads,
  block limits; its `test_processes_short_turns` = the same file over an
  engine w/ `SMLM_ENGINE_TURN` 32, replaying real processes against the
  states of spec/sched `cases/uncapped_*.dl`, `test_processes_collects` =
  over the archive that collects at every collection point; the loader's walk
  = `test_several_classes`, `test_classes_of_slots` (test_run),
  `test_slots_times_block`, `test_fast_share` (test_load) +
  `test_given_heap.c` (the heap a load gives sharing classes: `loader.c`
  `settle()` = search over `lay_out()` + `smlm_engine_holds()`, the funnel's own
  test; result `given_heap_bytes` in `smlm_app_health`; a demand asked w/o an
  engine = at the share; trap: arenas go in units of `SMLM_ARENA_ALIGN`, heaps in
  words, so several heaps have one demand; trap: `smlm_load` -> `smlm_engine_load`
  -> `admit_into` -> `smlm_admit` = the deepest stack path of the ready-made
  firmwares, + `SMLM_CHIP_READY_STACK` = their greatest bound: what runs before or after
  admission stays out of those frames (`judge_image`, `start_processes`, never
  inlined); read `rp2040_ready.stack` after a change to a frame there) +
  `changed_classes.c`; seeds `test_processes_{process_block,engine}_seed_*`,
  `test_{run,load}_{loader,process_block}_seed_*`;
  worker doubles pay by `double_fuel.h` (window, own poll, STOPPED; written
  apart from `fuel_window.h` on purpose); `test_turn` = whole turns under the
  engine (polls vs the rule computed from a single-step run, a stop at every
  fuel count, every grant size, a deadline inside a call), `test_turn_loads` = the same file over
  an engine whose stop-flag loads are counted (`stop_loads.h`),
  `test_sched_replay` (G2 model's exported traces step by step; the
  runtime build runs the trace rows of spec/tla/run.sh, so it needs a JVM
  + `TLA_TOOLS_JAR`; cached rows copy their stored trace; data from
  tools/gen/sched_traces.rb; map in
  spec/tla/README.md "The replay");
  seeded faults `SMLM_SCHED_SEED_*` compiled only into
  `test_sched_seed_*` (seed list in runtime/test/CMakeLists.txt names the
  test file + case), each passing only if its test reports its failure,
  and running only that case (unit case by argv; spec example by
  `SMLM_SCHED_SEED_EXAMPLE`); a `test_sched` example walk stops at its
  first finding;
  `object.{h,c}` = M5.1d1 object memory of a process: `smlm_objects_t`
  (complete only in `object_access.h`, the object memory's own header:
  only object.c + interp.c (via steps.h) define
  `SMLM_OBJECT_ACCESS`/`SMLM_INTERPRETER` first (build check
  `object_access_chokepoint`); negative compile seeds
  `frontier_moved`, `objects_outside_access`; host tests use object.h) over a caller-lent block (`smlm_block_layout_t`:
  heap, scratch, a start map each, none holding word 0) + the constants
  of the code it is made for (`smlm_code_constants(code)`, read-only;
  `smlm_objects_init` takes no table beside the code); headers
  `smlm_header_make/_size/_shape`; the one allocation interface
  `smlm_create_begin/_step/_abandon` (size from count, room in one
  checked add, `SMLM_ISA_CREATION_CHUNK` (spec/isa `creation_chunk`) words a
  step, frontier moves on the last; begin + step take the `smlm_owner_t`
  (kind + PC) that began it, a step of another owner writes nothing:
  `SMLM_CREATE_NOT_OWNER`, ALLOC faults Bounds; tests begin as `TEST_OWNER`);
  the open build (`build_t` in `smlm_objects_t`, state of the process, no
  pending operation) `smlm_build_begin/_integer/_copy/_zeros/_seal/_open` over
  `bit_write.h`: begin names the space (heap = collection point,
  `HANDS_BUILD`: the finishing step opens it), the rest act on what is
  open; `clear_starts` = start bits of each word a write stores into.
  Refusals, two predicates in `object_access.h`: `moves_refused` (pending
  or build open; first test of every request that moves a frontier or
  mark: create, build, collection, ENTER, LEAVE; new such request -> ask
  it first) vs `changes_refused` (collection only; every object write).
  Rows B0-B4 (`meaning_jeq`, `jlt`, `jeqi`, `jlti`, `addoi` in steps.h):
  JEQ/JLT A,B,s; JEQI/JLTI A,n,s (n 0-255, unsigned field); ADDOI A,B,k
  (k = unit read signed by `smlm_signed_unit`, asm + disasm print it as the
  unsigned unit: -1 = 65535). New conditional row -> its `branch_test` fact
  in spec/isa. Any change of what the
  generated tables are made from (rows, prices, constants, fields) ->
  spec/image's test fails + prints the `instruction_set` fact to state
  (next minor version + table digest) in spec/image/image.dl; then
  `spec/bytes/empty_image.hex`, `schemas_every.hex`, `devices_every.hex` (byte 5 + CRC). A layout
  a load reads changed -> next minor version by hand, same digest. Step meaning changed behind
  the same columns: raise by hand.
  Any such change of the tables (MAXSTEP, `poll`, `turn_size` in
  spec/isa/fuel.dl too, loaded before isa.dl, sched.dl + budget.dl), or a price
  or step size of engine work (sched.dl, section `figures`) ->
  spec/image's test also fails + prints the `cost_profile` fact to state
  (next number + digest; a trace holds it + no minor version) in image.dl; a
  charge changed behind the same rows (a walk's units in C, `cleanup_units`):
  raise by hand; then bytes 22-23 of the hex + CRC, `cost_profile=`
  in `runtime/ports/scripted/schedules/*.sched`, the literals
  of `test_isa` + `test_budget`. Tests that mean the shipped turn read
  `SMLM_ISA_TURN_SIZE`; spec/sched cases, `test_sched`, `test_schedules`, the
  models + the admission fuzzer keep a turn of 128 on purpose (four windows).
  Rows 50-54 (`begin_build`, `put_integer` in steps.h): BUILD A,s (heap,
  collection point) / BUILDR A,s (region): A = count in BITS, s = built-in
  shape ID (0 bytes, 1 bits); PUT / PUT64 A,n: n = width LESS ONE; SEAL A:
  view in 3 slots, one row for both spaces. Rows 55-56, a chunk a step:
  PUTV A = copy of the view in 3 slots, PUTZ A = as many zeros as slot A
  counts (bits); `meaning_putv/_putz` + `bulk_step` over
  `smlm_build_copy/_zeros`: between chunks pending as
  `SMLM_PENDING_BULK_WRITE` w/ the first chunk's offset + length
  (`bulk_t`), PC stays; owner word read from the slot + resolved again
  each chunk (`copy_source`, which counts it, over `smlm_string_bits`;
  not `window_owner`: a second user changes LDW's code). No
  admission or verifier rule on their order: a misplaced step faults
  Bounds as it runs.
  Rows 57-58: BUILDW A,B,s = reserve in a writer (B = its number, a pair; refused: A = `append_outcome`, on at s),
  TRUNCW A,B lowers its count; both over `smlm_append_*`/`smlm_writer_*` (object.h). A writer =
  a scope (`smlm_writer_open`) whose record in the scratch holds number (first 0) + count; its room = the
  row of its device (a test's own `smlm_held_t`, `smlm_objects_devices`); SEAL of an append = 3 zeros.
  Compiled: core `Build` with place `Appended_to writer` (writer = one leaf, `Core_type.Writer`: two scalar words, borrows) gives one u32 leaf, the outcome;
  `Lower.outcome_result` makes the `result` of it and of a send; emission's `Past` label = the refusal edge.
  Tested by `differential.exe --job writer-programs` (`writer_programs.ml` stated, `writer_gen.ml` random): the runner's
  `-w BYTES` lends a block to ENTRY; trap: `main` may not take a writer, so `with_start` adds a `start` the runner enters.
  Tests `test_build.c` (interface + hand-made programs: every strategy,
  pause, collect-always), seeds `create_under_build`,
  `build_starts_kept`, `seal_short`, `source_kept`, `start_only`,
  `last_short`, `chunk_unpaid`, `resolve_twice`; the one resolver `smlm_resolve` w/ `smlm_access_t` per design 6
  "One resolver" row: inline in `object_access.h` as `resolve_word`
  (near spaces inline = `reach_t near[2]` by the word's image bit: heap +
  constant section, one range test `placed_in` -> `place_t`, start map
  `starts`; `smlm_resolve_far` = scratch, + a constant section at an odd
  address by bytes, out of line in object.c; `smlm_resolve` = it out of line for tests);
  LOAD/STORE accept by one shape compare (admission proved the operand's
  kind + writability: rule `shape_not_accepted`), TAG/CALL/FREEZE/KERNEL
  via `smlm_accepts_described` (describes); field load/store inline
  there too (`near_load_field`/`heap_store_field`: `holds_shape`, no size
  test: admission bounds the field by the shape; answer
  `NEAR_FAR`, or no object memory -> the LDF/STF meaning answers
  `SMLM_STEP_COLD`), as are TAG (`near_load_tag`), an ALLOC or ALLOCN one step
  makes whole (`create_whole`, `create_array_whole`: header + payload fit a
  chunk, room there, nothing pending, no stress) + a RESERVE w/ its room there
  (`reserved_at_once`), any other step of the four = its cold leg, + ALLOCN's
  every step under switch + goto (`runs_apart`); every other
  creation step = one call of `create_at` (steps.h, noinline, takes values):
  the array made whole there too, a region row's object by
  `smlm_create_in_region` (object.c: only it
  changes the region state), else `create_in`; trap: such work inline, or
  `collection_point` inline, puts the fuel window on the stack in
  `switch_outside` on the M33 (`step_code_switch`; goto uses the same function
  where `SMLM_LOOP_IN_RAM` puts its loop in RAM: nRF54L15, sections
  `.smlm_loop` + `.smlm_loop_table`; trap: a firmware's own code sections must be named to the
  stack bound (`smlm_stack_bound CODE`), + a linker symbol that lies where code starts (`BOUNDARIES`)), + so does an address of the
  hot state or a fifth argument; registers left: tracker
  `step_code_one_payment_short`; a step size off (`LDF takes 37, stated 35`)
  after a new opcode may be any step's fault: replace each step's body by a
  `fault` in a copy + compile interp.c alone w/ that archive's command to find it; every way writes elements by
  `put_run` + heads the object by `map_words`; an array row's price = a whole
  chunk w/o reading its shape (`creates_array`); element
  load/store under tail calls the same way (`near_load_element`/
  `heap_store_element` over `load_element`/`store_element`, which the exported
  `smlm_object_element_load`/`_store` = LDE/STE's cold leg share; the bound =
  `holds_element`; a payload's bytes + words = `payload_of`/`payload_at`;
  width + slots = `smlm_element_form_t`, read once a step w/ the price by
  `smlm_shapes_element`, kept in `o->element`); switch + goto run LDE/STE
  wholly in the cold leg (`runs_apart`: inline, they take registers from the
  hot state and slow every other step), but the rows
  that state their form (`row_element`, a constant: LDEW, LDED, LDEB + stores) in
  the loop; the near legs read `r->call->near`, never NULL (`no_objects` for a
  process w/o object memory: every word is far), not `objects`; trap: a
  new cold leg = one entry of `COLD_OPCODES` (steps.h), else tail calls trap
  on it; each entry folds the opcode's row (searching it at run time took
  about 300 instructions a step); `smlm_layout_t` (steps.h)
  says where the cold leg `cold_meaning` runs: switch + goto in place in
  `take_step`, tail-call in its own step function `tail_cold`
  (`cold_step`), so the hot tail LDF/STF/LDE/STE functions
  make no call; the cold leg calls `smlm_{load,store}_field_far`
  in object.c, which answer as `load_resolved_field`/`store_resolved_field`; exported out of line
  as `smlm_object_load`/`_store`; steps read the object memory as
  `r->call->objects`, a copy of `process->objects` among the call's constants (read in place); the inline store trusts its caller's
  admitted shape operand (tracker `admitted_shape_operand_type`), the
  exported ones judge the shape; LEN still
  tests `table`/`element` on its description); `smlm_object_load`/`_store`/`_tag`/`_length`,
  `smlm_freeze` each take
  the reference word + resolve it in the same call (`smlm_object_t` =
  report only; nothing reads/writes through one: seed
  `store_through_report`). Every object write (store, element store,
  freeze) = `put_word` on a `writable_t` (object_access.h), made
  only by `writable_of` from `resolve_word` (heap + scratch; an image
  object refused by its space) and, for the
  collection's update, by `collected` from a header the scratch walk
  checked or the bitmap marks (never a constant), so no
  write reaches a constant (compile seed `write_through_report` includes
  object.c; seeded fault `write_image`); image path = `smlm_resolve` only,
  for the reading accesses (`reaches_image`); bitmap bits `smlm_code_shape_bitmap(code, id,
  index)` (admission.h, total). Object-header bounds = `object_header_*`
  (`SMLM_IMAGE_OBJECT_HEADER_*`), never `SMLM_IMAGE_HEADER_*`, which
  `container_chokepoint` reserves for container.c. Tests
  `test_object.c`; fuzz target `fuzz_shapes` (shape + constant sections +
  root-map table, start map, verifier, objects, root-map lookup; input
  framed: u16 shape bytes, u16 constant bytes, shapes, constants, root
  maps = the rest; `smlm_fuzz_shapes_frame`; seeds = shape + constant +
  root-map vectors, `smlm_shape_vectors[]` + `smlm_constant_vectors[]` +
  `smlm_root_map_vectors[]` of the generated admission vectors, which only
  test_admission + test_fuzz_shapes read;
  spec/isa programs w/ a shape table (`shape` facts) = `smlm_shaped_programs[]`,
  section laid out by `vectors.rb` `isa_shapes`, read by test_admission,
  test_verifier, test_smlm_verify + the admission fuzz seeds;
  `smlm_vector_named` finds both arrays). A process reaches
  its object memory via `smlm_start_t.objects` (NULL = no object: RESERVE k>0 + ALLOC fault HeapLimit, every other
  object-family step faults Bounds); steps TAG/LDF/STF/LEN in `steps.h`
  call the `smlm_object_*` functions, never the resolver's parts.
  Collection points (RESERVE, ALLOCN's first step; never ALLOC/ALLOCRN)
  = `room_at_collection_point` (steps.h) -> `smlm_heap_make_room(objects,
  &smlm_frames_t, words)` (object.c, the one collector funnel;
  `smlm_collection_begin(objects, frames, words, &decided)` +
  `smlm_collection_step(objects, units, &used, &ended)` until true;
  ALLOCN's words from `smlm_create_words`). Collection state =
  `collection_t` in `smlm_objects_t` (stage + cursors + a copy of the
  frames taken at begin, so no step walks other frames than marking
  checked; reset when it ends). While the pending operation is a
  collection (`pending.owner.kind`) only the collector changes the object
  memory. One predicate, `collection_pending`
  (object_access.h, inline; out of line = `smlm_collection_pending` for
  callers seeing `smlm_objects_t` opaque): the pricing of a step asks it inline
  (pending -> its phase's price), and `changes_refused` (built on it) refuses `smlm_create_begin` (BUSY), `writable_of` (every
  store, element store, freeze) and `smlm_region_enter`/`_leave` (via
  `smlm_regions_t.bound`, set by `smlm_objects_bind`); a new mutating
  entry asks it first; seed `change_mid_collection`, test
  `test_collection_refuses_changes`. Per-step view `collector_t`; one unit =
  `collect_unit` over `stage_t` (declared order = run order, `next_stage`):
  mark (clear, top frame, frame slots, scratch, walk; fill of an object's
  bits + trace = own units), compute (`compute_unit`, a bitmap word),
  update (`STAGE_UPDATE_*`: reuses marking's `top_frame`/`frame_unit`/
  `scratch_unit`/`field_unit`, `updating()` picks the visitor; heap by
  `marked_from`), slide (`slide_unit`: header read and the first chunk, then a chunk per
  unit; move saved in `move`/`moved`, destination = heap frontier).
  Update visitors total: `destination` (no resolver), `update_field` via
  `collected()` (second `writable_t` maker). Golden heap of the run to
  completion: test_object `COLLECTED` (`slicing_fixture`). Collector working memory = layout fields
  `mark_at`/`blocks_at`/`mark_stack_at`/`mark_stack_entries` (>= 1 with a
  heap; every hand-made layout in tests names them). Frames walked from
  `smlm_frames_t` (frame.h: stack, words, top base, PC); record decode
  `smlm_frame_record_read` (RET + collector); top bound =
  `smlm_code_function_at(pc).last_slot + 1`, suspended = record slot.
  Stress: `smlm_objects_collect_always`; counts `smlm_objects_collections`.
  Scratch roots = `begin_scratch` + `scratch_unit`: walk by header from the
  scratch's start to its frontier (= innermost region's bump), so every
  open region, none left; tests `test_collect_region_reference`,
  `_nested_regions`, `_region_left`, `test_collect_always_regions`
  (hand-assembled ENTER/ALLOCR/LEAVE programs, `two_function_fixture` +
  `map_at` at each RESERVE, at most 4 entries).
  Older asserted in marking, every build: `mark(c, word, below)`, a
  scratch target must lie below `below` (frame slot NONE, heap holder 0,
  scratch holder: writable 0, else its header; `scratch_unit` keeps it in
  `collection_t.below`), else Bounds; test `test_collect_older`, seed
  `no_older`.
  Seeds `no_scratch_walk`, `innermost_only`, `no_older`, `top_frame_only`,
  `destination_past`, `no_walk`, `fill_dropped`,
  `move_dropped`, `header_reread`, `stretch_one`, `chunk_one`,
  `whole_payload` (test_object `test_collect_*`; units-bounded fixture
  `SPAN`/`SPAN_PAST` = cells one stretch past their reference, + 1 word). Collector figures (payload stretch, move chunk, each
  phase's units + price) = `smlm_sched.h`, generated by tools/gen/gen.rb
  from spec/sched's section `collector` (read alone: rest of sched.dl
  checks only w/ a case); C only (`Source#languages`), no OCaml consumer.
  RESERVE/ALLOC: `smlm_heap_has_room`; ALLOC's pending construction =
  the object memory's one creation (`smlm_creation_pending`), PC stays at the
  ALLOC until the last chunk; each step priced by spec/isa kind `:creation`
  (cost + object words w/ header, up to the chunk: `smlm_shapes_creation_words`
  in `shape_table.h`, `smlm_code_creation_words` by the code); spec/isa column `resumes`: the
  step moves its own PC (`moves_to_next()`). ALLOCN (computed length, array shapes only): same
  path (`create_in` by `create_at` in steps.h: count from slot B, element from
  B + 1, a packed element = one slot whose low bits fill it,
  `packed_fill` in object.c); every step = cost + whole chunk (array =>
  `smlm_code_creation_words` gives the chunk); collection point =>
  balance `:ends`; its span in the frame = admission `creation_inputs`
  (spec/isa `inputs`, 1 + element slots; seed `no_length_slot`).
  ALLOCRN (0x37) = ALLOCN into the scratch: RegionLimit past the
  ceiling, no collection point, balance `:passes`. ALLOCR (0x3B) = ALLOC
  into the scratch; TRYALLOCRN (0x3C) = ALLOCRN checked (`tryNewIn`):
  where ALLOCRN faults RegionLimit it writes null (NONE) to A and moves
  on (`no_room` in steps.h, `checked` arg of `create_in`). Region rows =
  spec/isa `region_creation` (listed facts); balance `:takes` only for
  `heap_fixed_payload`. Debug profile (`SMLM_PROFILE_DEBUG`, no CMake
  option yet: test archive `smlmicro_profile_debug` only): LEAVE writes
  `SMLM_REGION_POISON` over the released words (`poison_released`);
  other builds touch no word. Tests `test_object_profile_debug` + seed
  `profile_debug_seed_poison_short` (runtime/test/CMakeLists.txt).
  Region state (bump, ceiling, marks) = `smlm_regions_t` in object.c
  (opaque; process holds its storage, `smlm_objects_bind` links it): the
  bump offset IS the scratch frontier (`frontier()`), ENTER/LEAVE =
  `smlm_region_enter`/`_leave` (`smlm_region_outcome_t`: REFUSED = Bounds,
  LIMIT = RegionLimit), so LEAVE frees the region's objects.
  ENTER A reads its limit (u32 bytes, any value; the new ceiling is
  clamped to the room left, no wrap) from slot A, no trailing unit: a
  limit is loaded first (LI, + LIH from 2^16 up). test_object.c's
  `emit_enter(p, limit)` loads it into `LIMIT_SLOT` (15), so a program
  that enters a region keeps slot 15 free; a zero slot = limit 0.
  Ceiling clamped to the scratch at bind; an unbound scratch has no room
  (test fixtures bind one; seed `scratch_end`).
  Element width = ONE function, `smlm_element_slots` (admission.h: a
  packed element 1, else the run); every span, price + step reads it.
  LDE/STE (A = element, B = ref, byte after the trailing unit = index's slot): `smlm_object_element_load`
  / `_store` in object.c (resolve exact shape, store via `writable_of`,
  then `element_at`: index < count from `element_count`, which LEN
  shares; seed `no_element_bound`; every size = its count's, so no size
  test); a vector's element = its array's
  (admission.c `code_element_shape`; layout of any shape =
  `smlm_shapes_describe` (inline in `shape_table.h` over the by-value shape
  table `smlm_shapes_t` from `smlm_code_shapes`; header opened only by
  admission.c (`SMLM_ADMISSION`, build check `shape_table_chokepoint`),
  object.c + interp.c; seed `shapes_outside_owners`; everyone else
  `smlm_code_describe` = it over a code, out of line) + size from count
  `smlm_element_size`, the one copy
  admission, verifier + object.c read; the object memory holds its code
  + that table, set together by object.c `use_code`, so its descriptions
  make no call); price kind `:element` = cost +
  `smlm_code_element_words`; A's span = admission `shape_operand_breach`
  (seed `no_element_rule`). Element bound = spec/layout `element_words`
  (12); spec/image `shape_too_large` refuses a longer array run; spec/isa
  `element_above_maxstep` keeps cost + bound <= MAXSTEP. spec/isa
  `packed(shape:, width:)` makes vectors.rb lay out a packed array.
  FREEZE A,s (3A; A = ref, s = vector shape): `meaning_freeze` ->
  `smlm_freeze` (object.c), resolver access `SMLM_ACCESS_FREEZE` = exactly
  the array shape s names, never the image (seed `freeze_any_object`);
  admission only the generic allow-list (`accepts` vector; spec/isa rule
  `freeze_of_unnamed_array`). Frozen object in step tests: test_object.c
  `fault_objects`.
  CALLC A / TAILCALLC A,B (23/24; closure in A + 1 / A, no trailing unit):
  `meaning_callc` / `meaning_tailcallc` -> `closure_callee` (steps.h),
  resolver access `SMLM_ACCESS_CALL` = any closure shape, image included
  (seed `call_any_object`); function = closure shape's link. Operand role
  `:record_closure` (record slot + closure slot). Two-function step tests
  (callee = function 0, CLOSURE's link): test_object.c `begin_calls` +
  `calls_fixture` + `run_function(.., entry 1)`; constant closure at
  constant word 9.
  Balance = spec/isa `balance_effect` (enum
  `balance_action`, generated as opcode column `balance_effect` by
  tables.rb's `JoinColumn`) + verifier rule `allocation_exceeds_reservation`
  (`verifier_breach`/`verified`), in C `runtime/src/verifier.{h,c}`
  `smlm_verify_code` (admitted code + scratch of one bit/unit: edge targets
  marked first via `smlm_branches`, then one walk per function); vectors
  carry `.verified`/`.breach` (vectors.rb `verifier_verdict`), checked by
  test_verifier (seed `verifier|skip_target`) + test_smlm_verify; the
  admission fuzz target runs it on admitted code. Constant references:
  `smlm_verify_code` first runs `constant_reference_not_start`
  (verifier.c `references_start`: every bitmap-marked word of every
  constant null or an image reference to a header whose start bit is set;
  breach = `SMLM_BREACH_CONSTANT` w/ byte offset; seed
  `verifier|any_image_word`); vectors `smlm_constant_vectors[]` (vectors.rb
  `image_constants`, from spec/image constant samples) read by
  test_admission, test_verifier, test_smlm_verify, test_fuzz_shapes. Whole
  image -> verdict w/ rule + place: `runtime/src/judge.{h,c}` `smlm_judge` (container,
  `smlm_admit`, `smlm_verify_code`; caller's scratch, enough =
  `SMLM_VERIFY_SCRATCH_BYTES(size)`), behind public `smlm_verify`, smlm-verify, smlm, the
  page's board; `test_judge` runs every sample of `forbidden_samples.{h,c}` (each vector +
  container sample as an image, w/ role + wanted verdict); new vector table -> its `tables[]`.
  Step tests over created objects:
  `test_object.c` `test_step_*`;
  `admission.{h,c}` = M1.1
  decoder `smlm_admit`: role + function table + code section + shape
  section (`shapes`, may be empty) + constant section (`constants`, may be
  empty; `constants_admitted` + `constant_breach`, a walk by header sizes,
  seed `admission|extent_one_past`) + root-map table (`root_maps`, may be
  empty; `root_maps_admitted` after the functions: whole 8-byte entries,
  keys strictly ascending; refusal `SMLM_REFUSAL_ROOT_MAP` w/ entry index;
  lookup `smlm_code_root_bits(code, pc, window, bound)` = binary search, bits at or above the frame bound never returned; layout +
  rules spec/image part 6, vectors `image_root_maps` in vectors.rb) as
  bytes, + caller-lent start map
  (`starts`, `smlm_admission_start_words()`, else `SMLM_STARTS_TOO_SMALL`;
  written by `derive_starts` only once admitted) ->
  admitted code (`smlm_code_t`, complete only in `admission.c`, written
  into caller's `smlm_code_storage_t`) or one `smlm_refusal_t` (form rule
  of `smlm_image.h` w/ optional function, shape rule w/ optional shape
  ID (one pass, `shapes_admitted`), constant rule w/ optional byte offset,
  or `smlm_isa.h` reason w/
  function + PC); queries `smlm_code_*` (role, length, functions,
  `smlm_code_shape` (out of line: `smlm_shapes_find`) + `_bitmap` over the
  admitted table; no
  instruction query: tests read instructions via `test/instr.h`),
  `smlm_code_copy` (copy of admitted code, for a process),
  `smlm_code_bytes` (code section, for the interpreter), `smlm_code_functions`
  (function table: bytes + count, copied into the call's constants; every
  function word read by `smlm_function_word_at` in `load.h`, ID below the count
  = the caller's test, `function_word()` in steps.h for the call steps);
  `smlm_price_with(op, o, words)` (admission.h) = the one price function (cost, + B
  for `:table_plus_count`, + the caller's words for `:creation`, `:element`,
  `:operation`;
  `smlm_price(code, op, o)` = it w/ the words read by the code) of a step's charge
  + the need a call reports; its `switch` names every pricing kind;
  all always inlined: called in a loop of every step they looked the opcode's
  row up at run time, 4x the instructions a step; `load.h` = how the
  runtime reads admitted code: `smlm_load_le` (function + image words), and
  one reader of an instruction, admission's `decode()` + the interpreter's:
  `smlm_opcode_at(code, pc)`, `smlm_operands_at(at, row, o)` (operand
  bytes at the places of `smlm_isa.h`; a field w/o a role = 0;
  precondition: `row->length` bytes lie in the code; `o->trailing` = where
  the trailing kind begins), `smlm_trailing_unit(o)` (one halfword
  load where the core loads it unaligned), `smlm_trailing_byte(o)`
  (the byte after it), the end = PC + `row->length`, and the one
  branch-target calculation `smlm_branch_target(pc, unit)`, from the
  branch's first byte (`branch_lands()` bounds it to the function;
  `JNZ`/`JMP` steps jump there unchecked; never sign-extend a delta or
  count an operand's place elsewhere; tests w/o a row:
  `smlm_test_operands_at`, `test/instr.h`). A copy of a whole opcode row
  (`smlm_isa_opcode_info_t`) = code for each opcode (5 KiB in `decode()`):
  keep a struct of the columns read, as `smlm_row_t` in admission.c.
  Admission's scratch =
  `smlm_admission_scratch_bytes(&sections)`: the map of the longest function,
  from the function table;
  `interp.{h,c}` + `steps.h` = process
  (`smlm_process_t`, complete only in `steps.h` + `interp.c`, in
  caller's `smlm_process_storage_t` + a
  stack of `uint32_t` words) + M1 start `smlm_process_start` (`smlm_start_outcome_t`: started or
  the first generated `smlm_isa_class_rule_t` a request breaks,
  `entry_function_missing`, `entry_frame_exceeds_stack`); the window
  load's owner function `window_owner()` in `steps.h` = `owner_extent()` (`object_access.h`: resolver w/ `SMLM_ACCESS_OWNER`, a byte/bit
  string's payload bytes + extent in bits, heap via block words:
  little-endian core asserted; nothing w/o object memory). Tests reach
  bytes only as a program's constants or a heap string: spec/isa
  `byte_string`/`string_byte` (a program's byte string constants, owner =
  header's image reference) -> vectors' `constants` + `starts`; test object
  memory = `runtime/test/memory.h` (`smlm_memory_lend` the start map,
  `smlm_memory_open` for code w/ constants, `smlm_memory_string` a heap
  string), used by `test_schedules.c` + `test_process.c`; LDW's short way (1, 2, 4 whole
  bytes of a byte string in heap or image) = `near_load_bytes()`, reads a subset of what
  `owner_extent()` gives: change both; the rest in `cold_ldw()`: `window_bits()` = one resolution
  + one range test, then one load for 8/16/32/64 bits at a byte's start
  (`whole_bytes()`), else `gather_bits()` out of line, the window unit's fields via
  `smlm_window_width()` etc. in `load.h`; matrix over real owners +
  REV/REV64 table: `runtime/test/test_window.c`, own fixture, one program
  per window; seeds `test_window_seed_resolve_twice`, `_start_only`, `_range_byte_short`,
  `_bytes_exchanged`; of the short way `_bytes_one_past`, `_bytes_of_any`, `_bytes_wrap`)
  + `smlm_interpret` (process + `smlm_fuel_t` quantum + `smlm_stop_reader_t`
  lent for the call (`poll(ctx, spent by the call)`; no engine:
  `smlm_unstopped`, `unstopped.h`; tests: `smlm_polls_t` in `support.h`
  records each poll's fuel + can stop) ->
  `smlm_call_t`: result, its payload, fuel left; no work counts: only
  `smlm_interpret_by()` reports them, as `smlm_call_work_t` (64-bit
  counts: fuel work + window work `window_loads`, `owner_resolutions`,
  `range_tests`, `bytes_read`, last load's `first_byte`/`last_byte`/
  `last_reads`, by `count_window_load()` etc.), counted only where `interp.c` derives
  `SMLM_COUNT_WORK` from `SMLM_EVERY_DISPATCH`; same build: `smlm_pc_counts_t`
  buffer (one `uint64_t` per code unit, caller's, NULL = none) of instructions started per PC,
  `count_start()`: counts a paid step unless `resuming`, which `count_resumption()`
  sets after a step of a `resumes` opcode that left its PC short of the next instruction; case
  `test_counts_resumed_once`, so `test_object` is a counting test); `steps.h` (`#error` unless the includer
  defines `SMLM_INTERPRETER`, which only `interp.c` does;
  only runtime source that may name an opcode) = one
  meaning `meaning_<mnemonic>(r, o, end)` per instruction (type
  `smlm_meaning_t`; `end` = PC past it; checks + commit only, names no
  opcode; answers `SMLM_STEP_GO_ON` when it commits + goes on (moves
  the PC itself only where `moves_to_next()` is false), `YIELDED` or `ENDED`) run through
  the one `take_step(layout, op, meaning, ...)` (`charge()` of `smlm_price()`,
  then the meaning, then `step_end()`, the one place a step that goes on
  moves its PC); a strategy passes `op` +
  `meaning_##name` from one generated list entry, so the interpreter's
  part of a new instruction = one meaning (rest: CLAUDE.md "New
  instruction family"); trap: a new pricing kind fails
  `-Wswitch-enum` in `smlm_price_with()`, which must learn it; the call family (`meaning_call`, `meaning_tailcall`,
  `meaning_ret`): the frame base is process state (`base`, written back
  with the PC; `smlm_process_base()`), the hot `slots` pointer is
  `stack + base`, a CALL checks `room()` (stack words from the base)
  before it writes the record (`A << SMLM_ISA_RECORD_PC_BITS | end`), a
  RET with `slots == stack` ends the process, else reads the record at
  `slots[-1]` (the one word outside the frame a step reads);
  `callee()` finds k through `smlm_code_function()` (out of line); test
  harness: vector points carry stack words + base (`word_count`,
  `base`), a process vector its `stack_words`; `test_schedules.c`
  gives other processes the frame + `SPARE_WORDS` and keeps tail calls
  out of straight-line random programs (self tail calls loop);
  a count's range top is derived (MAXSTEP - cost; row states
  0): admission's `immediate_high()`, test oracles `instr.c`,
  `test_schedules.c` `draw_field()` + `pending_cost()`, `fuzz_admission.c`;
  all always
  inlined (`[[gnu::always_inline]]`, a GNU attribute; c-style note
  under "C23 used"; meanings reached through a constant pointer, so
  out of line at -O0 only); `fuel_window.h` = the fuel of a call, its one owner:
  window (at most POLL, the `window` of `smlm_hot_t`) + reserve (in
  `smlm_home_t`), ops open/fill, `smlm_fuel_window_pay()`,
  `_draw()`, `_left()`, `_draw_is_plain()`; charging = by step alone, nothing
  paid ahead: `charge()` pays the step's price from the window before its
  meaning, else `draw()` (SMLM_STEP_DRAW: the
  window does not hold the pending step's price: out of fuel w/o a
  poll, or poll -> stopped, or a new window, from which the step is paid
  like any other), `draw_in_place()` (tail calls
  only: the draw inside the step function where it calls nothing, then the
  step pays + runs; else `tail_draw`. No table pointer in RAM: the stack
  bound follows constant tables only); seeds `SMLM_FUEL_WINDOW_SEED_{DRAW_PAYS,
  DROP_REST, FAILED_PAID, NO_POLL, POLL_TOO_DEAR, STOP_PAID, WIDE}` + `SMLM_STEPS_SEED_POLL_AGAIN` =
  `test_schedules_seed_*`, `test_object_seed_*`; `stop_poll.h` = one poll:
  the flag's only load, after its observer (engine: `tell_port`, only w/ a
  port `poll()`) is told; an unobserved call takes another path through a
  draw, so test both; + `step_end()` (moves the PC of a step that goes on:
  `moves_to_next()` = flow `:seq` + not `resumes`) shared
  by every strategy;
  `interp.c` = the dispatch strategies (design 9 "Dispatch
  strategies"), each `<s>_call(home)` running a call to its end; under
  switch the loop holds only the steps of spec/isa `loop_step`, any other
  runs in `switch_outside()`: a new row stands outside by default, + joins the
  list only with a board measurement (whole tuning set, code moved by
  several distances, cycles AND misses); clang's load PRE is off for
  an archive of switch alone (`SMLM_SWITCH_OPTIONS`, dispatch.cmake); each
  selects by the opcode byte alone and reads no other byte before the opcode is
  known (the last instruction may be one byte); `take_step()` reads the
  operands of the constant `op` itself (`read_operands()` -> load.h
  `smlm_operands_at()`: one byte load each at a constant distance from
  `r->at`; `o->trailing` = the address of the trailing bytes, never an offset,
  so no reader can count it from another base),
  before `charge()` or after it as `pays_first()` says
  (tail calls + `smlm_price_ignores_operands()`, admission.h; the opcodes
  priced through operands and one-function strategies read first); the PC in
  the hot state = `r->at`, the address of the instruction's first byte;
  `pc_of(r, place)` for the few that store a PC (CALL's record, pending
  owners); the code base, stack + stack end = call constants in the home;
  `row_price()` takes no operands; seeds of that path
  `SMLM_STEPS_SEED_{PC_UNPAID,OTHER_ROW,COLD_PAYS,READS_AHEAD}` (the last in
  sanitizer builds only), `SMLM_ADMISSION_SEED_COUNT_IGNORED`: `switch_call` (switch from generated
  `SMLM_ISA_OPCODE_LIST`; a case for all 256 bytes drops clang's range check
  before the jump, but was slower on the nRF54L15),
  `goto_call` (one function, one label table `steps` from
  `SMLM_ISA_OPCODE_BY_NUMBER`, 256 entries, non-opcodes trap), `tail_call`
  (one step function `tail_step_<mnemonic>` per opcode
  ending in `[[clang::musttail]]` through `tail_steps`; slots, place of the PC,
  fuel, the table's address in arguments (r0-r3 on 32-bit Arm: r12 alone stays
  free, so a step of two scratch registers, as MOV, pushes `{r7, lr}`; still
  fewer cycles than the two instructions that build the address: Alif -1.4%,
  though the nRF54L15's tail build, not its default, +2.4%); a step names the
  table only where the convention has no such register; `[[clang::preserve_none]]` where `dispatch.cmake`'s second
  compile of `dispatch_tail_probe.c` finds it (x86-64, arm64; build definition
  `SMLM_TAIL_PRESERVE_NONE`, a compile of `interp.c` by hand must pass it);
  32-bit Arm: `[[clang::swiftcall]]`, home
  in r10 (third compile of the probe; `SMLM_TAIL_SWIFT`, by hand too; clang
  makes that musttail only when optimizing, so the probes build as
  `CMAKE_BUILD_TYPE` does; a Debug device build = the window on the stack);
  `tail_call()` `noinline`: clang on arm64 (seen w/ 22, 23) loses a caller's
  base pointer across such a call; `interp.c` built w/
  `-momit-leaf-frame-pointer` (`SMLM_TAIL_OPTIONS`): a step that calls nothing
  sets up no frame, so a stack walked by frame pointers misses `tail_call()`;
  whole only from `-g` info: freestanding objects have no `.eh_frame`); hot state `smlm_hot_t` (steps.h) = what steps change +
  const `call` pointer to the call's constants (`smlm_call_constants_t`:
  process, objects, function table), which live as a const member of `smlm_home_t`
  in `interpret()`'s frame and are read in place, never copied; every
  strategy ends through `write_back()`; one compile seed per const qualifier
  (`step_writes_call_constants`, `step_rebinds_call_constants`,
  `step_writes_code`, `strategy_writes_call_constants`); build compiles the one CMake option
  `SMLM_DISPATCH` (switch|goto|tail; `cmake/dispatch.cmake`: probes
  `dispatch_<s>_probe.c`, refuses an unoffered one; default: the
  `SMLM_DISPATCH_DEFAULT` of the platform's toolchain file (tail on the Alif
  HP, goto on the nRF54L15 + RP2040), else tail where the compiler has `preserve_none` (every host), else switch; the cache holds only a strategy chosen by hand) names as `smlm_interpret`; archives made by
  `smlm_runtime_archive()`: `smlmicro` = what ships (one strategy, no
  counters; firmware, `smlm-verify`, tests naming no strategy),
  test-only `smlmicro_counting` (`SMLM_EVERY_DISPATCH`: all three +
  `smlm_interpret_by()`, which also writes the fuel work; linked only by
  targets naming a strategy or reaching one via `smlm_support`:
  `counting_tests` in `test/CMakeLists.txt`; each source naming one also
  defines `SMLM_EVERY_DISPATCH`, list at its end), plain build adds
  `smlmicro_<s>` per other offered strategy for the link check)
  + readers `smlm_process_*`; tests
  reach `src/*.h`); `ports/posix/` = POSIX port (M2.5a; design 21), lib
  `smlm_posix`, plain C11 + pthreads (host glue, built `-std=c11`), header
  `smlm_posix.h` (lifetime: create, `trace_to`, `smlm_posix_init` =
  `smlm_init` + alarm thread, one per port; loop `smlm_posix_run` = clear +
  `smlm_run` + flush, then `idle`; final `flush`, `quiet`, `destroy`; the
  port owns the order: `trace_to` after init EINVAL, run w/o engine EINVAL,
  run after a schedule departure ECANCELED; `smlm_posix_port` only in
  `port_test.h` + built only into lib `smlm_posix_testing`
  (`SMLM_POSIX_TESTING`), for the port's tests, so no host makes an engine
  outside `smlm_posix_init`; direct `smlm_run` = stated residual); one wait
  primitive = bell (atomic flag + own non-blocking pipe; ring
  signal-safe); real time = boottime-class clock in ns + alarm thread
  (stores armed time, rings; thread CASes it to NEVER, then
  `smlm_request_stop`); logical time = `smlm_posix_intake_t` array
  (OBSERVE/POST/STOP), departures -> stop + `schedule_status`; trace sink
  = buffer + `flush` from host loop, reserve = `SMLM_TRACE_SINK_RESERVE`
  (`smlmicro.h`; writer asserts = spec/trace overflow size; port sees no generated header); tests `ports/posix/test/test_posix.c`,
  seeds `SMLM_POSIX_SEED_{ALARM_NEVER,ALARM_EARLY,CHANCE_STATED}` (tests match the failing case
  + check by regex, plain
  build only); trap: a firing = one stop request, every `smlm_run` return
  consumes it (STOP or not) -> test arming alarm outside a run re-arms
  before each run (`run_until_stop`), else a firing landing between a
  run's poll + return is lost; third runtime build `tsan` (`SMLM_TSAN=ON`:
  port suite alone under TSan; `test/` not added); `sanitizer_env` set in
  `runtime/CMakeLists.txt` for every sanitized dir; `cmake/warnings.cmake` =
  the warning set (c-style "Compiler warnings"; list `SMLM_WARNINGS`, plain
  flags, for negative compile tests); `CMakeLists.txt` runs
  `gen.rb c` into `<build>/gen/c` (custom command, inputs globbed;
  interface lib `smlm_tables` carries include dir + dependency; Ruby
  required for every build); `test/` hosted: `support.{h,c}` (lib
  `smlm_support`, shared by suites + fuzz target: strategy list
  `smlm_strategies[3]` + `smlm_strategy_name()`, answer + saved-state
  comparisons, `smlm_watched_interpret()` = the one way tests call the
  interpreter: CPU-time watchdog aborts a call after 1-2 s, naming
  what/seed/strategy/call) + `strategies.{h,c}` (same lib;
  `smlm_strategies_main()` takes two case lists: each-strategy list run
  under all three, once list run once under the first; `smlm_strategy()` = the
  strategy being run) + `instr.{h,c}` (lib `smlm_unit`, names no strategy,
  links no RT archive: each executable links its own;
  `smlm_test_instr_at()` = an admitted instruction read via
  `smlm_operands_at` + generated tables, for tests + fuzz target) +
  `unit.{h,c}` runner (same lib; + `smlm_unit_alloc()`: exact zeroed
  allocation, stops on out of memory) + `vectors.{h,c}` (same lib:
  `smlm_vector_named()`, `smlm_process_vector_named()`,
  `smlm_vector_is()` = whether a hand-written program is a vector's code,
  `smlm_vector_yield_app()`; a bad name stops the test), each
  `test_*.c` = one executable + CTest test (globbed; sanitizer build
  defines `SMLM_SANITIZED` for cases left to the plain build; `test_isa.c`
  = a failed lookup of `smlm_isa.h` leaves its output; `test_admission.c`
  = every vector of generated `smlm_admission_vectors.h` + bounds
  (2^24 bytes plain build only), scratch, odd address;
  `test_process.c` = start of every process of generated
  `smlm_process_vectors.h`, its calls + saved state under every schedule
  of `spec/isa`, every `smlm_start_vectors` start (refusal = spec's
  first `class_rule`), the two start rules; calls run under each strategy, start
  rules + seeded failure once (`strategies.h`; `lend()`);
  `test_schedules.c` = M1.4: design 9's fuel contract under quanta
  (single step + table costs, below-cost calls,
  random programs under random quanta vs a single-step reference
  process, window loads w/ other operands (`test_window_operands`) incl. short object +
  owner word 0, hostile owner (random base + window vs a bit-by-bit
  expectation);
  expected-call tables = `case_run_t`); `lineup_t` = one process per strategy
  under the same
  quanta + one reference under the single-step
  schedule; `lineup_call()` checks every call (answer = first process's,
  state = reference's at the fuel spent, fuel work + polls = what
  `smlm_work_model_t` (`support.h`) derives from the reference's steps,
  exact; `run_with_stops()` stops call i at its first poll past
  `stops[i]`; four seeds of eight collect at every collection point),
  `pending_cost()` = the one price of a pending step (a collection's phase
  first), a failure = `breach_t` (promise + strategy named); random
  programs, expected-call cases, hostile owner =
  lineups, run once; one-process tests run under each strategy; seeded
  failures = edited programs or adapters (`interp_t`) around
  `smlm_watched_interpret`, never runtime options; code admitted only by
  `open_process()`; the counting test (one check per step that runs, one
  more where the window does not hold the pending step, the draws);
  random tests = seeds 1-2000, failure prints its seed + strategy,
  `SMLM_SEED=<n>` reruns one, `SMLM_SEED=<a>-<b>` a range: `make soak`),
  `fuzz_collector.{h,c}` (fuzz target of the collector: input = 8 bytes of
  header (hostile, heap that moves, lent bytes, sizes, schedule) + the bytes
  that `collector_program.{h,c}` makes a program from. Well typed program: one
  slot per reference type, must be admitted, never faults Bounds, ends as in a
  heap that never collects (`compare`: same objects behind the last frame).
  Hostile: forged words, any instruction, other bits in maps, shapes,
  constants; NOPs over what admission refuses. New reference type or statement:
  `shapes[]` + `collector_field` / a function in `plain[]`. Archive
  `smlmicro_differential` (stress collect), so not a `test_*.c`:
  gate = ctest `fuzz_collector_replay` + `_seed_*` (three planted faults, each
  found by the corpus `collector_seeds.h` alone); findings `fuzz/collector/`),
  `fuzz_admission.{h,c}` (fuzz target, `LLVMFuzzerTestOneInput`; input
  format (header byte 3 = shape section bytes) + schedule in header; admits, then runs function 0 under the
  input's quanta, one process per strategy side by side
  (compared call by call), then one reference process
  given their fuel in as few calls as its
  yields allow (cross-schedule check);
  promises it aborts on listed atop the `.c`) + `test_fuzz_admission.c`
  (seed corpus `fuzz_seeds.{h,c}` = vectors + shaped programs
  (`smlm_fuzz_seed_vector`) w/ one schedule, reaching
  every call result; `fuzz_admission_seeds.c` writes it out for soak;
  replays `fuzz/admission/` findings), `header_alone.c` (header compiles
  alone: RT flags as C23; tests `header_c99_*`, `header_c11_*` as C99 +
  C11 `-Wpedantic` w/ clang + first gcc found, for hosts on older
  toolchains),
  `test_container.c` (container reader `src/container.{h,c}`: one
  forbidden sample per rule in `container_samples.{h,c}`, described as
  header values + records, encoded w/ CRC; empty base = M0.6 fixture
  `spec/bytes/empty_image.hex`, compared byte for byte; replays
  `fuzz/container/`), `fuzz_container.{h,c}` (fuzz target: input = image
  bytes, loaded + run + judged: verdict vs load; seeds = the samples + the apps of
  `exchange_samples.{h,c}`, which reach SEND SENDS RECV RECVR, written by
  `fuzz_container_seeds.c`),
  `test_trace_reader.c` (trace reader `src/trace_reader.{h,c}`; both
  readers + text printer = lib `smlm_trace_readers` (host + device), not in the
  device archive `smlmicro`; a target reading traces links it: every
  vector of `smlm_trace_vectors.h` (type `trace_vectors.h`) gives the
  model's reading + refusal; fixture `spec/bytes/trace_base.hex`; replays
  `fuzz/trace/`), `test_trace_text.c` (text form, spec/trace Part 3:
  text reader `smlm_trace_text_next()` in `src/trace_reader.c` frames a
  line (skips comment `#` + empty lines, judged w/ the next record line;
  `smlm_trace_offset()` = where reading stands, for callers locating a
  refused line), `src/trace_text.{h,c}` parses it into the binary record, then the
  same `take()`/`judge()` as binary (no second copy of the checks; the two
  text-only refusals = candidate flags at their ranks); printer
  `smlm_trace_text_print()` = inverse, snprintf-style length; field table
  `smlm_trace_text_field()` + `smlm_trace_text_code()` generated from
  `text_field`/`field_form`/`enum_value` (tools/gen/c.rb, checked by
  test_gen). Vectors `smlm_trace_text_vectors` (trace_vectors.rb: lines
  spelled from the model, length checked vs `line_bytes`; bad lines from
  `BREAKS`, given to the model as `bad_line`); binary -> text -> binary
  round trip over every binary vector. Reader struct holds a 64 KiB record
  buffer: host use (smlm), keep off small stacks),
  `fuzz_trace.{h,c}` (fuzz target: input read binary + text, each as
  trace + as schedule; accepted records round-trip through the printer;
  seeds = binary + text vectors, written by `fuzz_trace_seeds.c`; soak
  name `trace`),
  `test_trace_writer.c` (trace writer `src/trace_writer.{h,c}`: write a
  record only by `SMLM_TRACE_WRITE(w, kind, fuel, ...)`, which asks
  `smlm_trace_has_reader()` once + evaluates the rest only for a reader;
  chokepoint `trace_record` refuses `smlm_trace_build_*` elsewhere; one
  function per closed kind, payload from the generated
  `smlm_trace_<layout>_fields_t` + `smlm_trace_put_<layout>`, overflow
  after the first refusal; a scripted run of every closed kind read back
  by the reader field by field; seeds `SMLM_TRACE_WRITER_SEED_{WIDTH,
  OFFSET,GO_ON,FIRST}`, built from the two sources, match the failing case by
  regex; trap: a member of `smlm_config_t`/`smlm_result_t` the writer
  copies goes through `COPY_MEMBER`, whose width assert ties smlmicro.h to
  spec/trace, and a new member fails the sum asserts until copied),
  engine's trace (`src/engine.c`: the one caller of the writer; host calls
  init/start/run + result/return, intakes in `observe`/`admit`/`poll`,
  decisions from `smlm_sched_env_t.decided` (`smlm_sched_decision_t`,
  reported by `sched.c` after applying, `NULL` for a run whose trace has
  no reader; `REPORT()` there builds none then); counting test
  `unread_records.c` = `test_unread_records`: engine.c compiled w/
  `smlm_sched_run` renamed + the test's own counting writer, no sink -> 0
  records, 0 decisions, same steps; its two seeds; period record
  inside `observe`, so it precedes admits, when `smlm_period_advance()`
  (`src/period.h`: keeps the period's end, divides only past it;
  `test_period.c` vs the division, CBMC `period.c`, seeds
  `SMLM_PERIOD_SEED_{END_LATE,ONE_STEP}`) enters one;
  source of timers = `runtime/src/timers.{h,c}` (due times by app + entry,
  played off in pairs; `smlm_timers_set` = arm, replace, remove; no clock),
  served by engine.c `serve_timers` (source number = `config.queues`), armed
  by a step through `smlm_peers_arm_deadline`/`_remove_deadline` alone (they
  settle whether the source is ready); entries of a slot =
  `smlm_class_timers`: its registrations', then its wait's, a mailbox or not; registration
  slots = `runtime/src/registrations.{h,c}` (token, firing, merge, dead marker,
  lowest free slot; no clock, no wake), at the end of the process's block, 32
  bytes + the app's message limit in whole words each, reached as
  `slot->inbox->registrations`; age of the oldest live item of a mailbox, for
  the health interface = `smlm_engine_oldest_item` (slots, then the first
  message behind the markers); replay of spec/mailbox =
  `registration_replay.rb` + `registration_steps.c`, `test_registrations.c` +
  seeds; tests
  `test_timers.c` + seeds, `test_timers_timers_counted` counts matches;
  `port.poll(ctx, spent)` before each stop-flag read; `env.step` = tests'
  per-step view, not the trace; tests `test_run.c` `test_trace_*`,
  `test_poll_requests_stop`; `test_run_worker_double` = the same file over
  engine.c built to call `smlm_worker_double()` for the interpreter, + the
  case of a worker stopped by its own poll; what a poll reaches =
  `poll_point_t` (flag, port, run's spent), never the engine or a process;
  trap: `smlm_load` runs the image in place, so a test keeps its bytes until
  the engine is gone; seeds `SMLM_ENGINE_SEED_{NO_VERDICT,
  PERIOD_LATE}` = `test_run_seed_*` over a seeded archive; trap: a test
  sink must keep `SMLM_TRACE_SINK_RESERVE` or a cut trace reads refused),
  `chokepoint_check.rb RULE` (build check `container_chokepoint`: any
  `.c`/`.h`/`.inc`/`.def` of the tree outside `runtime/test/`, other than
  `src/container.c` (must exist), naming
  `SMLM_IMAGE_HEADER_*` or `SMLM_IMAGE_DIRECTORY_RECORD_*`; tests exempt:
  they write images; `image_storage_chokepoint`: any source but the hosts
  named there calling `smlm_load`/`smlm_ready_load`, files `test_*` exempt: a
  new host says first in design 14 what could write its image's storage;
  `object_access_chokepoint`: any C source or build
  file but object.c + interp.c defining `SMLM_OBJECT_ACCESS`/
  `SMLM_INTERPRETER` (`#define`, `-D`, CMake definitions), tests
  included; `shape_table_chokepoint`: same for `SMLM_ADMISSION` but
  admission.c; `counter_chokepoint`: any C source naming the GRTC's MODE/
  SYSCOUNTEREN/clear/stop or RRAMC CONFIG/WEN but nrf54l15/counter.c;
  `window_chokepoint`: naming `window_only`/`reserve_only`, filling a window
  but `fuel_window.h`; `stop_poll_chokepoint`: calling `smlm_stop_poll()` but
  `fuel_window.h` + engine.c; `stop_load_chokepoint`: reading a reader's
  `flag_only` but `stop_poll.h`, there once; `window_open_chokepoint`:
  opening one but interp.c; `stop_flag_chokepoint`: naming
  `->stop_flag` but engine.c, there exactly 3 times (store, reader, exchange); seeds `chokepoint_seeds/`),
  `link_check.rb` (link rules `static_state`, `unprefixed_global`,
  `unlisted_import` (imports beyond `link_imports.c`'s: the toolchain's
  own for float-free code; no float helper/libm/libc) + `link_seeds/`
  breaking one each; test `link_check_<s>` per offered
  strategy on its shipping archive: `smlmicro` or `smlmicro_<s>`, never
  the counting one), `opcode_names.rb` (build check
  `opcode_named`: opcode enumerator or `meaning_<mnemonic>` outside
  `src/steps.h`; seed `source_seeds/`),
  `dispatch_not_offered_refused` (configure w/ `SMLM_DISPATCH=threaded`,
  no strategy, must fail naming strategy + platform; a known strategy
  refused is not testable on a host), `expect_compile_error.cmake` +
  `compile_seeds/` (negative compile tests: a compile command run on a
  seed must fail w/ a substring; one seed per opaque type:
  `code_declared.c` = admitted code made outside admission,
  `process_declared.c` = a process made outside the interpreter,
  `steps_outside_interpreter.c` = `steps.h`
  included elsewhere, `start_*_as_*.c`, `function_id_as_pc.c`, `*fuel*.c` =
  units
  mixed, run w/ `SMLM_WARNINGS` (its `-Wmissing-braces` refuses a bare
  integer in an initializer)).
* Collector cost on a board: probe `gcbench.c` + `fit.py` (cycles per live object, slot, reference, moved word,
  heap word, per phase) in `records:measurements/2026-12-25-collector-cost@b3e84a0`. Synthetic heaps alone
  mislead: include heaps of trees and time binary-trees by turns before believing a gain. Bounds of a unit:
  `test_collect_units_bounded`, `test_collect_sparse`; seeds `whole_bitmap`, `run_skips`.

* `docs/design/` design: one file per section, `NN-name.md` (section 11 = `11-fuel-and-scheduling.md`); `README.md` = sections 1-3 + index. Open the section's file, not the whole directory.
  20 = risks, gates table, decisions, open qs; 18 = what each spec covers +
  lags; Appendix A = changes per draft.
* `docs/implementation-plan.md` plan: "The first release" first (0.1 = hobbyists;
  fully supported vs experimental boards; the 12 items left, each w/ rows,
  tracker items, proof, what waits; a row is in 0.1 iff an item names it or it
  is built, else its group head says "After 0.1"; start nothing else), 3
  milestones, 4 work items (gates table first), 5 working method, 6 decisions
  + inputs needed, 7 after 0.1. Each of the 12 = criterion `0.1: ...` in
  `docs/track/release.dl` (milestone M10): a blocker `serves` it, so
  `tools/track` "holds up M10" = what is left in the tracker.
* Records repo `microml-records` (beside checkout; not in tree):
  `reviews/` external reviews (round 1-3), later measurement data;
  point-in-time; cite `records:PATH@COMMIT`.
* `bench/README.md` = the one list of the benchmark set (tiers, sources,
  pins, licenses, status, C versions); criteria + porting rules in design
  16 "Benchmark set"; suite pins + hashes = appendix C P1-P14. Tuning vs
  held-out group per program (table read by `run.rb`): never profile, trace
  or disassemble a held-out one; no speed figure of one alone.
* `docs/track/` tracker facts; areas `gates`, `spec`, `boards`,
  `performance`, `runtime`, `project`; `release.dl` = criteria + tag names.
* `spec/<name>/`: `isa` (instruction table + word fields; operand roles
  (`operand`: reads, writes, immediate) on each opcode row as `a`, `b`, an
  immediate's range as `low`/`high`, `faults` for an opcode that states its
  own commit; admission's `field_breach()` reads these and names no
  opcode; new instruction = row + meaning, no admission case, unless its
  span or trailing unit is derived: a new trailing kind = a case in
  `decode()`'s switch (admission.c), `instr` + a decode relation in
  isa.dl, `Instruction` operands (OCaml) + asm/dis; a span derived from
  the unit (`:window_out`) = a clause beside `slot_out_of_frame` in isa.dl,
  admission.c and `dest` in the run; packed unit fields = an enum relation
  (`window_field`) added to tools/gen/tables.rb's isa Source; admission by
  function w/ refusals as rows, run of a process derived once, calls under
  finite schedules; G1; integers: `signed` reads a slot signed, results
  via `wraps` (mod 2^32) or `checked` (signed range, else Overflow); 64-bit
  forms on pairs: Strata ints stop below 2^64, so results are `pair_result`
  (low word + high digit; products by digits of 2^32 in `product`), never
  a value >= 2^64; 0/1/-1/min/max vectors: table `spec/isa/integer_vectors.rb`
  (reference results from section 4), cases `edges`, `pair_edges`; a
  family's ranges in `family_range`; floats (80-AF): `float_op` names each
  row's format + operation, `float_row_unlike_its_operation` ties its roles
  (`write_pair` = a real square root's A); conversions into a float
  (`float_conversion`; mnemonics F2D D2F I2F I2D L2F L2D UL2F UL2D, Arm ABI
  style) have spans from `conversion_words` (A at its format's width, B at
  its source's); conversions to integers (`integer_conversion`; F2I D2I
  F2L D2L + rounding letter M P Z N) through `conversion_words` too;
  rounding to an integral value (`integral_rounding`; FRI + M P Z N,
  suffix 64 for real; roles of a square root; shares `integer_part` +
  `integer_up` with the conversions via `rounded_operand`, writes through
  `float_rounded` at e = 0, so a zero keeps its sign);
  comparisons and conversions computed in DL (into a float by the one
  rounding `float_rounded`: n * 2^e, n < 2^64, into either format; to an
  integer by `integer_part` + `integer_up`, Overflow a computed fault),
  arithmetic results = `float_result` facts (Strata ints < 2^64), the
  hand vectors of `spec/isa/float_vectors.txt` (one source: test_isa.rb
  via `float_vectors.rb`, evaluator test reads the file, runtime via
  process vectors); case `float_vectors` has no file: `IsaSamples.database`
  gives it `FloatVectors.case_text` (prices from the rules, bytes from
  `spec/isa/instruction_layout.rb` = the one Ruby writer of an instruction's
  bytes, its length, its branch's target, from the model's rows; test_isa.rb
  holds it against the decoder's rules over the program cases; a case states
  each instruction as one `code` fact, its bytes in listing order; `IsaSamples`
  edits one by its byte: `[:recode, at, "05 00 FA FF"]`, `[:cut, at]`; spans from the operand roles; programs of 16 functions, each a
  fuzz seed under `fuzz_admission.h`'s bounds; a vector whose result is
  `overflow` = last step of a function of its own, its process faults); a float step on operands no
  fact covers has no outcome (add the vector); C steps: union pun, NaN
  canonical by one integer test (`set_f32`, `set_f64`), conversions from
  i64/u64 = RT's own `float_of_integer`, to i64 = `i64_of_float` (never a
  C cast), to an integral value = `integral_of_float` on the pattern (no
  libm), to i32 = range test (NaN fails it) before C's cast, flags
  `-ffp-contract=off -fno-math-errno` in `SMLM_FREESTANDING`; language faults = `fault` (design 4
  list, keyed by `number`: C enum value = FAULT's immediate; OCaml
  `Isa.fault`, design-4 spelling via `Core_print.fault_name`); `FAULT n`
  (0x70) range stated in its row, tied to the numbers by
  `fault_range_not_the_faults`: a new fault = a `fault` row + FAULT's
  `high`; vector cases = one process per
  function, a faulting function still ends in HALT (`runs_off_end`); run
  of a process stops at fuel 96 (`explore`): a vector function fits in it; a
  program case joins `samples.rb` `PROGRAM_CASES` -> runtime admission +
  process vectors + fuzz seeds (fuzz input's function table cap
  `SMLM_FUZZ_MAX_TABLE` = 63 functions)),
  `image` (container), `layout` (datatype representation), `locality`
  (provenance, verdicts), `mailbox` (record ring + markers: state = ring
  text, 3 chars a record; a decision a variant replaces is its own small
  relation behind `not replaced(rule:)`; the mechanism takes no aggregate
  or negation over states, else Strata refuses the stratification; replies,
  timeouts, monitors not yet modeled),
  `lifecycle` (slot + app states, restart rule, halt traversal, start change;
  state exploration, one variant per constraint; scenarios = full scripts,
  test asserts the step each ends at; README Findings = design 12 gaps),
  `ownership` (device: client of the unit, span, reset = end of a holder;
  total step table + 20-state exploration, no bounds, no cases), `sched`
  (turn/round/period accounting), `budget` (manifests, routes, ledger),
  `trace` (replay trace: header, kind codes, payload widths, derived
  offsets/lengths; reader grammar, limits, refusals by rank, readings;
  `load` payload open until G8a; cases = decoded records, refusal cases
  derived from `cases/base.dl` by text edits in the test),
  `codec` (message codec, design 12: wire leaves `leaf` (bytes, slots),
  `number` extension (sign/zero/pattern: floats never canonicalized), tag
  widths; `text` + `judged`: UTF-8 of a sample's strings, checked by the
  sizing walk, never by a decode; canonical form (only types that cross a
  route) as `node`/`child` trees, `form_too_large` (4,096 nodes, 32 levels);
  its bytes `form_bytes` in hex (`form_code` = the byte that begins a node:
  none for an address), `form_too_long` (16,384: Strata strings stop at
  64 KiB), `name_unprintable`; `endpoint` = one form + one descriptor
  (`describes` derived: 0..n forms per descriptor), a `route` names two,
  `binding` = equal bytes; descriptor
  table = runs of entries, `datatype_entry` states its `layout` (s/r/n),
  a `shape` its constructor's `tag`, each `alternative` its unused count, `end_mark` its `leaves`
  (inline/object); `writes` = what the codec writes per constructor, C1 =
  `alternative_slots_differ` + `slot_kind_differs`, H1 = `owner`/`leaves`
  vs `end_action_differs`; `destination` = owner + offset of every entry;
  `table_text` = table rendered, one descriptor per text (numbering by
  content); receive `span` from the root run, not the recorded figure; bounds 9 + 13
  checked by `destination_bound_differs`; refusal samples = text edits of a
  case in the test; broken variants `broken_c1.dl`, `broken_h1.dl`).
  `spec/bytes/` = byte fixtures for decoders, not a spec (telemetry frames
  of design 7, empty 116-byte container, `trace_base.hex` = trace of
  `spec/trace/cases/base.dl`, decoded in `test_bytes.rb` from design 17's
  header words + spec/trace's kind codes and field types, never via
  tools/gen; `constants_every.hex` = constant section of spec/image
  sample `every_constant`, decoded by header walk vs its facts;
  `root_maps_every.hex` = root-map table of sample `every_window`, decoded
  by key split vs `root_map_slot`; `schemas_every.hex` = whole image w/ every
  word of a codec table, written by `test_schema_section.ml`, decoded by
  `schema_decoder.rb` (section bytes -> spec/codec facts; strict: `Refused`),
  which `compiler/test/codec_facts/sections.rb` also runs over the cases' and
  generated tables + planted faults); hex
  text, form in its README;
  `test_bytes.rb` runs under `make spec` / `make check C=spec/bytes`.
* `spec/tla/`: `run.sh` runner; `Sched.tla` scheduler model + `SchedPair.tla`
  pair module + `Window.tla` one call's windows, polls + stops +
  `DeviceSource.tla` order of the devices' service source (README
  "The scheduler model") + `Spawn.tla` spawns of one app in turns (README
  "The spawn module"); `Device.tla` ownership of devices (unit, scopes,
  resets, engine given up) + `Watch.tla` signals; `DeviceRuns.tla`,
  `WatchRuns.tla` scripted executions over `Execution.tla` (README "The
  device model"; new execution = script + `.cfg` + `run.sh` row);
  `Loader.tla` load over a serial port; `Store.tla` values kept without
  power: range, cuts, whose entries stay (README "The store model");
  `Rows.tla` log of rows: writer, reader, cut clears (README "The rows
  model"); `Memory.tla` flash under both, its three rules as constants;
  `export_trace.rb` writes exported traces (build outputs,
  `$(BUILD)/tla-traces/<config>.trace`, format in README "Exported traces";
  the engine's tests read them).
* `tools/strata/`, `tools/strata-track/`: imported, `ORIGIN.md` each;
  `tools/track` = tracker command.
* `spec/layout/object.dl`: object header, limits, shape kinds, built-in
  shapes + string elements, image reference bit, count word place
  (shared by `layout` + `image` programs, loaded before each; the
  generator reaches them through `spec/image`).
* `spec/isa/code_unit.dl`: trailing-unit size + PC width (the facts both
  specs share; a cross-spec fact goes here), loaded first by both `isa`
  and `image` programs (tests, `tools/gen` `Source#uses`); load it too
  when building either program by hand.
* `tools/gen/`: table generator. `tables.rb` reads `spec/isa` +
  `spec/image` models (`SOURCES`: which relations are constants,
  enumerations, layouts; columns + types from declarations; an
  enumeration's info = its relation's own columns, so a fact every member
  needs is a column, never a side relation). Trap: an OCaml constructor
  shared by two enumerations of one spec gets its enumeration's prefix in
  both (`Word_field_entry`), so a new member can rename another
  enumeration's constructors and break compiler code: pick member names
  no other enumeration of the spec uses; a column named for an OCaml
  keyword (`mutable`) does not compile. `c.rb` ->
  `smlm_isa.h`, `smlm_image.h`; `c_ops.rb` -> `smlm_ops.h`, the
  instructions of hand-written test programs (playbook "Write a test
  program by hand"); `c_loop.rb` -> `smlm_loop.h`, the Arm ports' timed loop
  as constant data; `ocaml.rb` -> `isa{_types.mli,.mli,.ml}`,
  `image{...}`; `gen.rb` CLI + owned-dir writer; `test_gen.rb` compiles +
  runs outputs vs model; spec/trace source = `layouts: :indexed`
  (numbered fields, offsets from the spec's `offset`; uses `spec/budget/policy.dl`
  + `spec/image/entry.dl`) + `kind` `of_layouts:` (info gains fixed_bytes,
  carries) + `policy_list_name` (code, `most`: the reader's list bounds) +
  `constant` `ceiling_figures` -> `smlm_trace.h`, OCaml `Trace`; `enum_value` -> each
  field's codes (`SMLM_TRACE_<LAYOUT>_<FIELD>_<NAME>`, OCaml ints); only
  :indexed specs get encoders (`Tables.encoders`: a fields struct + put
  function per layout; test_gen checks the bytes vs the model); field meanings must pass
  `Gen.plain` (no apostrophe); `trace_vectors.rb DIR` ->
  `smlm_trace_vectors.h` (spec/trace cases written_in :binary + edits of each
  record, cut, limits; model judges each, findings -> edit dropped; fails
  unless every refusal rule but `text_only` + every reading reached; own
  encoder from `field`/`scalar`, not tables.rb; ~8 s); `vectors.rb DIR` ->
  `smlm_admission_vectors.h` (programs of `spec/isa/samples.rb`, images of `spec/image/samples.rb`,
  each w/ the verdict its model derives) + `smlm_process_vectors.h`
  (processes of `spec/isa` cases that start, w/ every point of the run,
  the end's payload, the schedules + the `call`/`final` rows of each run;
  `smlm_start_vectors`: every process of admitted code w/o argument
  words, started or its first `class_rule`; argument words -> no
  vector: RT start takes none); `timer_vectors.rb DIR` ->
  `smlm_timer_vectors.h` (`spec/mailbox/timer.dl`: instants, late timers,
  receives with a deadline; `mailbox.dl`: such a receive's steps on a ring;
  `test_timers`, `test_deadlines`); `chance_vectors.rb DIR` ->
  `smlm_chance_vectors.h` (`spec/isa/chance_cases.dl`; `test_chance`); `sched_vectors.rb DIR` ->
  `smlm_sched_vectors.h` (every `spec/sched` case w/ processes, listed in
  its CASES, + `cap_sweep` per cap: config + every `reach` state
  projected on scheduler state + ghosts `l`, `q`, `ex`, sorted
  numerically; ~1 min; only `test_sched` links it; harness keeps ghost
  `u` for collector steps, ends a saved turn's worker on `:kill` cases
  (next unit answers ENDED); G2 trace replay not yet: `sched_g2_trace_replay`;
  `test_sched` runs each example under seeded event schedules, both
  modes; ready masks + ghosts come from the harness's own record of its
  events, so a scheduler ignoring an event misses; checks each hand-out
  vs POLL, credit, grant left, poll before it, single-step = cost; fails on a state
  outside the set);
  RT test build runs it. Outputs
  only in build trees (RT + compiler builds run it themselves), never
  committed. Every C enumeration has `<TYPE>_LIST(X)` (X(enumerator,
  name)): spell a member's spec name from it, never by hand; byte-keyed
  ones also `<TYPE>_BY_<KEY>(X, NONE)`.
* `tools/smlm/smlm.c`: `smlm IMAGE...` (M2.5b; design 21), real time;
  `smlm --schedule F [--trace F] [--limit-{bytes,
  records,line,memory,fuel,loads} N]` = logical time (M2.5c3d), no images
  (load waits for G8a), trace + limits only w/ a schedule
  (`smlm_real_time_trace`). Logical time: `tools/smlm/schedule.{h,c}`
  reads the schedule (form from first byte: `SMLM_TRACE_KIND_INIT` ->
  binary, else text) w/ the RT readers (`trace_reader.h`, schedule
  mode; smlm includes `src/`) into a plan whole (two walks: count, fill)
  = init's config + port (tick_hz, chance) + arena classes, calls (start, run w/ fuel +
  deadline), `smlm_posix_intake_t` + each one's record sequence;
  load/stop_app -> unsupported at the accepted record (`take()`; no loader
  to call); `follow()` checks after
  each call port took exactly its intakes; exits 0 followed, refused
  (rule + record no., never line text), diverged
  (`HOST_EXIT_DIVERGED`), trace partial (`HOST_EXIT_PARTIAL`: sink
  refused a record, `smlm_posix_trace_partial()`; replaces 0 only; design
  21 "Ending in logical time"). Exit numbers only in `host_loop.h`:
  smlm's own outcomes in a band below 124 (`HOST_EXIT_BAND`; timeout/env own 124-127),
  exit-route values below it pass through (`host_exit_status()`, design
  21 "Exit statuses"); never write a status numeral elsewhere. Limit defaults = `LIMIT_*` in smlm.c. Hosted C over `smlmicro.h` + POSIX
  port + `src/engine.h` (`smlm_load_demand()`, the loader's own statement
  of a load's room from the image's sections, sizes the config's shares). Built by the RT CMake as
  `$BUILD/runtime/<plain|sanitize>/smlm`. Order: hold closed fds 0-2 on
  `/dev/null`; read each file via `section_read` under min(`image_cap`,
  total left of 256 MiB) + 1; judge w/ `image_judge` (role app); one NORMAL
  arena (NORMAL + FAST figures); create real port, `smlm_posix_init`,
  `smlm_load` each, `smlm_start`, catch SIGINT/SIGTERM, loop. Exit 0 idle
  (`SMLM_RUN_IDLE`, wake `SMLM_NEVER`) w/ no process left (`process_left`; one left =
  goes on until a signal, said once: `say_waits`, trap: a test program whose server
  waits never ends, make it return or give it a deadline; e2e `ends.rb BIN WORK`),
  `HOST_EXIT_FAILED` + a line naming
  the fault when a process faulted (`idle_status`), 1 `SMLM_RUN_ENDED`, 2 refused (usage,
  file, verifier, load, setup; one `smlm: PATH: why` line), first signal ->
  default action, everything released, re-raised; second signal -> dies at
  once. `run()` acquires into a `held_t`, returns the status; `main()` then
  calls `release()` once (signals, port, arena, images = reverse of
  acquisition) on every path; nothing held in statics,
  so LSan (Linux only; no Linux route here: tracker
  `linux_leak_check_run`) sees no leak.
  Loop = `tools/smlm/host_loop.{h,c}` (lib `smlm_host_loop`): pure
  `host_loop_next(result, signaled)` + applying loop; handler state is
  smlm's statics (host program, not RT). Test
  `tools/smlm/test/test_smlm.c` (built in `runtime/CMakeLists.txt`, not
  TSan): decision table, in-process signal end, forked second signal,
  spawned smlm on images from `smlm_sample_image()` + a sparse file one
  byte past `image_cap()`; schedules end to end (`INIT_LINE`, trace read
  back + printed as text, binary form via `binary_of`, run twice =
  same bytes). Seeds `test_smlm_seed_{no_image_bound,raw_path,
  idle_wake_ends,status_only}` (`SMLM_SMLM_SEED_*` in smlm.c / host_loop.c; each builds
  its own `smlm_seed_*` + test from source, `SMLM_BINARY` = the seeded
  smlm) pass only on their case's FAIL line.
* `tools/smlm-verify/smlm-verify.c`: verifier host tool, hosted C, built
  by the RT CMake (not when cross-compiling) as
  `$BUILD/runtime/<plain|sanitize>/smlm-verify`. `smlm-verify ROLE
  IMAGE` (ROLE `app`|`test`); judging = the runtime's `smlm_judge`
  (`runtime/src/judge.c`), its malloc in
  `tools/smlm-verify/verdict.{h,c}`, the words in `verdict_words.{h,c}` (`verdict_say` to a
  sink; the page's too) (lib `smlm_verdict`, shared w/ smlm):
  `smlm_container_read` (container
  rule -> `refused: NAME`, NAME = `SMLM_CONTAINER_*` lower-cased, written
  in verdict_words.c's one exhaustive switch: the reader exports no names) then
  `smlm_admit` on the code, function + shape sections, then
  `smlm_verify_code` on the admitted code (breach -> `refused:
  allocation_exceeds_reservation, function F, pc P`; verdict field
  `unverified`), no rule of its own; debug section unjudged (tracker
  `smlm_verify_reads_sections`). Test images: `smlm_sample_image(code,
  table, shapes)` (container_samples.h). Reads the file
  only up to `image_cap()` (both section caps, one unit/word past each
  bound, plus 64 KiB for header, directory, padding, reader-less sections;
  aligned, plus 1 byte): a longer file is refused by the reader's total
  rule, an over-long section by admission's size rule; exit 0 `admitted`,
  1 `refused: RULE[, function F][, pc P]` (spec names), 2 diagnostic on
  stderr, no verdict. Files read by
  `tools/smlm-verify/section_file.{h,c}` (lib `smlm_section_file`), the
  host tools' one file reader, shared w/ the differential runner (section
  files) and the bench runner (images). Paths reach stderr only via
  `put_untrusted()` (`file_sink.h`) = `sink_untrusted()` (`untrusted_text.{h,c}`: the ONE
  funnel of the host tools; words that the page says too are freestanding, write to a `sink_t`
  (`sink.h`: `sink_text`, `sink_numbered`), `file_sink(FILE *)` = a stream as one; takes
  bytes + a count, `untrusted_string()` for a C string; shows UTF-8 as itself, escapes controls,
  overrides, invisible characters, no-UTF-8; table = Unicode's Default_Ignorable_Code_Point;
  test `test_text_words`, `said_text_*` = it can't be bypassed). Parses no image
  bytes itself, so no fuzz target of its own: `fuzz_container` +
  `fuzz_admission` cover what it reads. Test
  `runtime/test/test_smlm_verify.c` spawns it on every vector written as
  an image (`smlm_sample_image()`, `container_samples.h`) + bad files.
  smlmc runs it on every image it writes
  (`compiler/host/verifier.ml`).

## Commands

Run from repo root.

* `make spec` = every spec + every model row marked `always` + `tools/track`;
  `make spec-deep` adds `SPEC_DEEP=1` (model rows marked `deep`). One: `make check C=spec/<name>`,
  `make check C=tla` or `C=tla/<filter>`. Direct commands below.

* One spec: `ruby -I tools/strata/lib spec/<name>/test_<name>.rb`; one
  test: add `-n test_name`.
* Models: `spec/tla/run.sh [filter]` (`deep` rows only w/ `SPEC_DEEP=1`);
  cache of met expectations in `TLA_CACHE_DIR` (`make` exports
  `$(BUILD)/tla-cache`, shared w/ runtime builds' trace export; key = every
  input incl. every `.tla` in dir, jar SHA-256 + runner's check script; no
  `TLA_CACHE_DIR` = no cache; row `CACHED` = not run by this run, totals
  count it apart); `TLA_NO_CACHE=1` reruns all; logs in `TLA_LOG_DIR`
  (`make`: `$(BUILD)/tla-logs`); `TLA_JOBS` checks at once; jar via
  `TLA_TOOLS_JAR` (required, no default); needs Ruby; TLA+ tools >= 1.8.0
  (plan 2: URL + SHA-256), older
  refused by banner (e.g. a 1.7.4 Toolbox jar). Trace rows (kind
  `scenario`/`fault`/`loop`/`owes`) run `-workers 1 -fp 7 -lncheck final`
  (same trace every run) and write to `TLA_TRACE_DIR` (`make` sets
  `$(BUILD)/tla-traces`). Trap: `Init'` and `UNCHANGED B!vars`
  through an `INSTANCE ... WITH` fail at run time (list the variables).
  Trap: row `TOOL` = TLC threw an exception: no verdict, never pass or
  model FAIL. Log shows which: fault in TLC or a model error TLC could
  not handle (fix model).
* Compiler: `make check C=compiler` = `RUBY=ruby dune build --root .
  --build-dir $BUILD/compiler @default @runtest`; binary
  `$BUILD/compiler/default/compiler/bin/smlmc.exe` (hand assembly:
  `smlmc.exe asm prog.s prog.bin`, `smlmc.exe dis prog.bin`; `build`
  needs `smlm-verify` beside it: use `$BUILD/bin/smlmc` after `make check
  C=end-to-end`); generated modules
  `$BUILD/compiler/default/compiler/lib/tables/`. Needs opam env: `eval
  $(opam env)` first, or `DUNE='opam exec -- dune'`.
* AN547 port (`runtime/ports/an547/`, README there = files, toolchain,
  cited sources): `make check C=qemu BUILD=DIR CC=<clang>
  ARM_TOOLCHAIN=<ATfE root>` = runtime + port for the M55
  (`toolchain.cmake`, `-DSMLM_PORT=an547`) under `DIR/runtime/an547`,
  each `test_*.c` firmware under QEMU (`qemu_run.rb`, log
  `ports/an547/<name>.log`, status = guest's semihosting exit; 124
  timeout, 125 QEMU killed), link check on the M55 archive
  (`runtime/test/link_check.cmake`, shared w/ host tests). One run:
  `ruby runtime/ports/an547/qemu_run.rb --timeout 30 ELF`. Linked
  helpers + their archive: `ELF.map`. Clock/alarm = system counter +
  timer 0 (`clock.c`), idle wake = timer 1, doorbell + idle in `idle.c`;
  timer 2 = firmware's device: a firmware enabling it defines
  `smlm_an547_device_irq` (weak default = unexpected-exception fault).
  Engine on this port only via `smlm_an547_init` (refuses unless quiet:
  timers 0-2 + every NVIC line off; stores engine for the handlers,
  then enables alarm IRQ). Handlers post via `smlm_an547_post` (null
  engine -> false), never hold the engine. `smlm_an547_quiesce` = all
  timers + lines off, then forget engine; reset calls it masked first.
  Warm-reset test: `.noinit` keeps state, re-enter reset by `msr msp`
  + `bx` (`test_reset.c`). Trap (`test_clock.c`): same lost-firing race
  as the POSIX port's -> a case polling w/ zero-fuel runs arms before
  every poll; QEMU gives no step-to-step bound -> a setting to be
  replaced/disarmed is armed masked up to its replacement (else its time
  can pass first and fire). Stress a firmware: many parallel
  `qemu_run.rb` runs + CPU hogs. Tests reading engine internals: add
  `src` + `smlm_tables` to the firmware (`CMakeLists.txt`, an547_post).
  Scripted logical-time mode (shared: `runtime/ports/scripted/scripted.c`
  + `scripted.h`, `smlm_scripted`; port-neutral, reaches its port only via
  `smlm_scripted_{record,say,arena,init,quiesce}`, which each port defines in its
  `scripted_port.c` (the HP core in `test_script.c`); `record` + `say` render the port's own line forms
  (AN547: "trace HEX" + raw text lines; the boards: untagged trace + `out`
  lines in the run format's block);
  the AN547 port lib compiles `scripted.c`, the nRF54L15 its own
  `smlm_nrf54l15_scripted` lib; design 15
  "Logical time on the bare-metal ports"): firmware links a schedule
  (either form) by C23 `#embed` (`test_script.c`, macro
  `SMLM_<PORT>_SCHEDULE`); reads it whole first
  (refusal -> "schedule: refused at record N: RULE", status 2), then
  replays streaming, one record held; diverged = status 4. Line bound:
  `SMLM_RUN_RECORD_BYTES` (spec/run) vs `SMLM_TRACE_FIXED_RECORD_BYTES`
  (spec/trace) asserted in `ports/scripted/run_records.h`; board case
  `nrf54l15_trace_line`. Board firmwares `{nrf54l15,alif_hp}_script_{follow,
  malformed,ring_full,diverge,load,seed_changed}` (names + seed = follow w/
  first observe clock 3 -> 4: `ports/scripted/schedules.cmake`); `make board`'s scripted cases
  (`tools/board/scripted_replay.rb`, `SCRIPTS` = each schedule's ends)
  compare each block's trace w/ smlm's (see nRF54L15 runner below).
  Engine via `smlm_<port>_init_scripted`. Add a case:
  `ports/scripted/schedules/NAME.sched`, its name in `schedules.cmake` and
  `SCRIPTS`, + `smlm_an547_script(NAME fw-status
  smlm-status)` in `CMakeLists.txt`; `script_check.rb` runs QEMU + host
  `smlm --schedule` (built by `check-qemu` in `BUILD/runtime/an547-host`,
  passed as `SMLM_HOST_SMLM`) and compares traces byte for byte. Shared
  w/ smlm (`runtime/src/trace_reader.h`): `smlm_trace_either_*` (form by
  first byte), `smlm_trace_init_config`, `smlm_trace_refusal_name`; a load
  record -> unsupported in `check()` (scripted.c); readers lib `smlm_trace_readers`
  built for the device too (not in the RT archive). ATfE ships as a macOS `.dmg`:
  `hdiutil attach` is refused in the agent sandbox; `7zz x` extracts it
  (3 symlink errors for clang++ etc. are harmless: only `lib/` used).
* Armv6-M build (`runtime/ports/rp2/`): `make check
  C=rp2040 BUILD=DIR CC=<clang> ARM_TOOLCHAIN=<ATfE root>` (`C=rp2` = it +
  `C=rp2350`) -> RT archive
  for `-mcpu=cortex-m0plus -mfloat-abi=soft` (toolchain file = the chip's,
  `rp2/rp2040/toolchain.cmake`, over the core's `ports/cortex-m0plus/options.cmake`;
  `-DSMLM_PORT=rp2`) under `DIR/runtime/rp2040` + link check
  (switch, goto; musttail probe crashes clang's back end -> unoffered) +
  `shared_words_need_port`. `options.cmake` sets two core facts as RT
  options: `SMLM_CORE_SQRT` `none` (own square roots, `src/soft_sqrt.h`; host twin
  `test_process_own_sqrt`, `test_soft_sqrt`) + `SMLM_PORT_SHARED_WORDS`
  (assertion in `src/defs.h`: lock-free xor port-supplied
  `__atomic_load_4/store_4/exchange_4`; link check admits those three via
  `link_imports.c`, seed `link_seeds/atomic_update.c`). Float helpers
  admitted = `float_helpers.txt` lines marked `qualified` (`unused_helper`
  refuses a stale line, `unqualified_helper` an `unqualified` one; seed
  test marks the first unqualified). Qualification run: one mechanism for
  every M-profile port, `runtime/ports/arm-m/` (not a port):
  `smlm_qualify_float_helpers(MACHINE MEMORY MULTILIB)` in
  `qualify_float_helpers.cmake` builds `qualify_float_helpers.c` (walk, calls by the
  generated `smlm_helper_*` names) + `qualify_m_profile.c` (firmware; RISC-V's = `riscv32/test_float_helpers.c`) w/ the
  port's flags, linked by the core's MEMORY script (here `cortex-m0plus/microbit.ld`:
  QEMU `microbit`, Cortex-M0, 256 KB flash, 16 KB RAM; QEMU's only Armv6-M
  machine) + shared `qualify_float_helpers.ld` (sections), w/ the
  multilib's `libclang_rt.builtins.a` (Makefile passes
  `SMLM_ARM_RUNTIMES`); applies each listed helper to its step's float
  vectors from `tools/gen/float_helper_vectors.rb` (step -> helper map;
  FLT/FLE also give fcmpgt/fcmpge swapped; overflow vectors dropped = the
  step's range test; NaN result = any NaN, step canonicalizes; enum = all
  24 operations, their helpers' names by the list's ABI, rows only for listed ones); prints a line per listed
  helper, exits 0; CTest `qemu_qualify_float_helpers` +
  `..._seed_flush` (subnormals flushed, must exit 1), `..._seed_fault` (exit
  2). The vectors through the RT's own steps on a board:
  `arm-m/test_float_steps.c` (`float_steps.cmake`; processes generated by
  `tools/gen/float_step_vectors.rb`, some 35 s; cases on the RP2040 + the nRF54L15). A linked
  RP2040 firmware's helpers must come from the qualified library
  (`firmware_check.rb`, `helper_origin`, from the link's map). Qualified line =
  `COUNT vectors, TEST`; generator refuses a wrong COUNT and a listed
  helper w/o vectors. A new RT float operation on this build -> new
  `__aeabi_` import -> add to list + to the generator's step map (and its libgcc name) + the
  walk's switch, mark qualified w/ count. Edge class missing for a
  helper -> add hand-worked vectors to `spec/isa/float_vectors.txt` (all
  its readers rerun: `test_isa.rb -n /float/`, evaluator, process
  vectors, differential). Generic QEMU runner:
  `an547/qemu_run.rb --machine NAME`; a seed: `--expect-status` + `--expect-text`, both held
  (CTest's `PASS_REGULAR_EXPRESSION` ignores the status). Unaligned multi-byte access:
  `-Wcast-align` refuses byte->word casts; through `void *` only UBSan
  (sanitize build) or the M0+ itself catches it.
* `memcpy`, `memmove`, `memset` by words (`runtime/ports/arm-m/memory.c`),
  linked ahead of libc.a by a port whose multilib is a `_size` one (byte
  loops): the nRF54L15, the RP2350 (in `smlm_rp2_engine`; libc.a comes with the start's library,
  so behind it; link check `memory_origin` in `firmware_check.rb`). A large struct initializer on a step path = a
  `memset` call: assign the fields instead. Host test `memory_by_words_*`.
* M-profile ports' shared tests (`runtime/ports/arm-m/port_test.h` = the
  contract both ways, `port_test.c` report lines, `test_loop.c` doorbell +
  idle + host loop, `test_post.c` posting): each port gives its side in
  `port_test_<port>.c` (its functions, a device that interrupts, the
  sources an init must refuse, its firmware's entry) -> firmware
  `{an547,nrf54l15,alif_hp}_{loop,post,app}`. A
  change there -> `make check C=qemu`, both boards' builds, and both board
  suites. HP device = SysTick (own table via
  `SMLM_ALIF_HP_NOT_SYSTICK_VECTORS`).
* **A board's table** (`smlm_board_t` of `smlmicro.h`: entries `smlm_device_t`,
  units, pin count; `smlm_device_tables_whole`, devices.c, checks it whole at
  init) = one file `runtime/ports/<port>/board_<name>.c` defining `smlm_board`;
  a firmware links one. The one driver of `Pin.output` = `ports/pins/pin_driver.c`
  over two functions of the port, `smlm_pin_release` + `smlm_pin_drive`
  (`<port>/pin.c`, which says how it numbers pins); its state for a pin = the
  number itself (`SMLM_NUMBER_STATE`, `smlm_number_of`, pins.h), so pin 0's is NULL and
  no memory is kept; same for `Analog.input` + a PWM output's entry. `SMLM_PINS`
  (pins.h) sizes the inputs' ready flags;
  a port short of RAM sets it (RP2040: 30, in its CMakeLists.txt).
  `Pin.input`: `ports/pins/input_driver.c` over `smlm_input_claim`,
  `smlm_input_level`, `smlm_input_ask` + `smlm_input_forget` (contract in
  `input.h`): a read asks the port for the other level; the port's handler takes
  the asking back, calls `smlm_input_changed`, rings the doorbell. Host test
  `runtime/test/input_pin.c` (the pin changes at any point of the driver's calls);
  RP2040: `rp2/input.c` (latched edges of the bank, IRQ 13; never its levels: one that is
  over leaves no pin to end), registers in `input_block.h`, host test `rp2_input_bank_*`
  (`test_input_bank.c` over `input_model.h`: counts entries), board test
  `rp2040_input` (`test_input.c`: the pad drives itself through its own output).
  nRF54L15: `nrf54l15/input.c` (sense + latch + GPIOTE port event, lines
  GPIOTE30_0 = P0, GPIOTE20_0 = P1; P2 = no interrupt, entry w/ `NULL` flag).
  Alif: `alif-hp/input.c` (one NVIC line a pin, 179 + pin; asked = line enabled;
  polarity register kept in RAM since an APB read = 70 cycles). Both boards' test
  = `arm-m/test_input.c` over `test_input.h` (`<port>/test_input_pad.c` puts a pad at
  a level: an Alif output reads as its data register + raises no interrupt, so
  there a pull holds it), program `device_apps/<port>/button.toml` + `ready/button.sml`,
  firmware `{alif_hp,nrf54l15}_input`, `_seed_input_unrung`. An entry's pull range =
  the pulls that move that pad on that board: check w/ the case `pulls` before
  listing a pin. Alif port 15 (joystick) = 32 kHz APB, 65,000+ cycles a read.
  Zephyr: `zephyr/pins.c` (both kinds; a PWM channel's pad -> `pwm.c`) over
  `glue/pins.c` (GPIO interface; ports = `zephyr,user` `ports` of the board's overlay,
  32 numbers each; one callback a port, whose mask = the claimed pins). Host test
  `zephyr_pins` (`host/test_pins.c` over `host/fake_gpio.h`); board case `pins`
  (`test_plain_pins.c`; `firmware/pads.c` = a pad's own output as the button at it;
  program = `device_apps/ready/button.sml` w/ `device_apps/pdk/button.toml`). Traps:
  the nRF54L15's P2 has no pin interrupt (entries with no ready flag); its other ports
  need `latch-detect` in the overlay (erratum 114);
  `gpio_pin_configure` on an input takes its trigger but leaves its sense on, so a test
  turns the output on in the register; GPIO_DISCONNECTED leaves alone a pin that
  Zephyr's driver never configured.
  A table of a host build takes its inputs from `posix/pin.c`.
  `Pwm.output` alike: `ports/pins/pwm_driver.c` over `smlm_pwm_release`,
  `smlm_pwm_level` + `smlm_pwm_wave` (contract in `pwm.h`; host tests script the
  three: `runtime/test/pad_kinds.c`, or `unused_pads.c`). Unit of an entry = pad
  first, then its counter; RP2040's pin numbers past the GPIOs (slices, generators) =
  `rp2/board.h`. RP2040: `rp2/pwm.c` (a new period is loaded by the wrap's
  handler while the slice's level is 0), registers in `pwm_block.h`, counts in
  `pwm_wave.h` by the chip's clock (`SMLM_CHIP_CLOCK_HZ`, `chip.h`; pure, host tests
  `rp2040_pwm_wave_*`, `rp2350_pwm_wave_*`); an output's state = its place
  (`smlm_rp2_output_t`, `rp2/board.h`), host test `rp2040_pwm_places_*`
  (`test_pwm_places.c` over `pwm_model.h`: guards, an engine given up w/ loads due, two engines in turn on one slice's pads;
  also `rp2350_*`, `rp2350b_*` = the chip's two packages). Order of a load's writes
  (`pwm_block_load`) + quiesce, over registers as memory, on QEMU: `rp2350/test_pwm_block.c`; each
  write there needs its own `pwm_hw->`, which the test hooks.
  Board test `rp2040_pwm`, `rp2350_sram_pwm` (Pico 2, both modes) (`test_pwm.c`, rows `smlm_rp2_pwm_tests`; what its seeds
  fail at, for both suites: `BoardSuite::WAVE_FAILURES`; a pad at rest has its input off on RP2350 -> test turns it on):
  ends read by the converter on GP27; cycles of either core = `cycle_count.h`; a PIO state
  machine + DMA hand over the length of every high + low time of a pad, 2 cycles
  a step, nothing wired; another slice cannot count the pad: a GPIO reaches its
  own slice alone.
  Zephyr: `zephyr/pwm.c` (when a call may be made; both kinds of a pad; state = the
  channel's, outlives an engine, so in no place) over
  `glue/pwm.c` (`pwm_set_cycles`, the shared work queue); pads + sense
  (`smlm_zephyr_lit_low`) = `zephyr/<board>/board.h`, rounding =
  `zephyr/pwm_counter.h`, table = `board.c` there, units =
  `zephyr,user` `pwms` of the board's overlay in the same order (asserted in
  `glue/boards/`). A unit without IDLEOUT (nRF52840) stops for a level: the glue
  keeps it running by its next channel, which no pad may have
  (`CONFIG_SMLMICRO_PWM_SECOND_CHANNEL`). Host test
  `zephyr_pwm`, over the Dongle's table `zephyr_dongle_pwm` (`host/test_pwm.c` over
  `host/fake_pwm.h`, which fails on a call that would wait); board case `lights` (`test_lights.c`; `firmware/pad.c`: GPIOTE
  -> DPPI -> a timer's capture of every edge of LED1 on its own input, by a channel
  that stays on: an edge within 2 us of its enabling, alone, is captured up to two steps early; programs =
  `runtime/test/device_apps/led1/`, project files naming LED1). A firmware has the
  outputs only w/ `CONFIG_PWM` (`firmware/table.conf`, w/ `CONFIG_SMLMICRO_PINS` for the plain pins), which brings the kernel's
  `sysworkq` thread. The micro:bit's waves are another driver, over the registers, w/o `CONFIG_PWM`: `zephyr/waves.c`
  (state of a unit, a pad plain while no wave is on it) over `glue/boards/nrf_waves.c` (`CONFIG_SMLMICRO_WAVES`, units =
  `wave-units` of the overlay's `zephyr,user`); rows `SMLM_MICROBIT_WAVES`, unit of a pad `SMLM_ZEPHYR_PWM_OUTPUT_OF` in
  `microbit/board.h`; host test `zephyr_waves` (`host/test_waves.c`, its model of the unit, `host/fake_waves.h`; a test that
  only links the table: `host/no_waves.c`). Traps of Zephyr's: its driver spins on a start after a stop until
  the old period ends, for good in a handler that keeps the unit's own interrupt out;
  a pulse of the period or more leaves the unit's period as it is. Two entries at once, or
  one line w/ its values, against a table: `runtime/test/load_two.h` (`smlm_load_two`, `smlm_load_needs`).
  `Analog.input`: `ports/pins/analog_driver.c` (both scales = one function,
  `smlm_analog_scaled`) over `smlm_analog_claim`, `smlm_analog_count` (told which scale is
  asked for) + `smlm_analog_greatest`; a board's file has the voltage of the greatest count,
  `smlm_analog_full_scale`. Of the micro:bit: `zephyr/glue/boards/nrf_saadc.c` (registers, polled, a reference for each
  scale; `CONFIG_SMLMICRO_VOLTAGES`, w/o Zephyr's `ADC`), rows `SMLM_MICROBIT_VOLTAGES`, host test `zephyr_voltages`. RP2040 + RP2350: `rp2/analog.c`, a counted wait, one look, each word
  w/ the temperature sensor's bias (`ON_BITS`); `smlm_rp2_converted` tells a failed conversion from a count
  of 0; registers on QEMU: `rp2350/test_analog_block.c`.
  Board test `rp2040_analog` (`test_analog.c`): the pads drive their own rails; on a Pico
  `rp2040_analog_pico`, from A1 on (A0 = a kit's knob), w/ the margin of its rippling supply; on a Pico 2
  `rp2350_sram_{analog,seed_analog_*}` (`smlm_rp2_analog_tests`). Cycles of either core: `rp2/cycle_count.h`.
  Trap: one read of a Pico W's high rail may be over 1% low (PFM regulator, light load): no driver fault.
  Zephyr: `zephyr/analog.c` over `glue/analog.c` (`adc_read_async`, a counted
  `k_busy_wait`, one look; never the plain `adc_read`: it sleeps w/o a bound); channels
  = `zephyr,user` `io-channels` of the overlay, held to `nrf54l15/board.h` by
  `glue/boards/nrf54l15.c`; `CONFIG_SMLMICRO_ANALOG` in `table.conf`. Host test
  `zephyr_analog` (`host/fake_adc.h`); board cases `analog`, `radio_analog`,
  `seed_input` (`test_analog.c`; `firmware/converter.c`: the supply inside the chip,
  the converter's interrupt off, an interrupt probe). Trap: the nRF54L15's converter
  makes 10 bits of one look; 12 asked for come in steps of 4 and never reach 4095.
  A compiled program to its end on the board: `test_to_end.h`; a call's cycles held to
  its price: `test_costs.h`.
  `Temperature.sensor`: `ports/pins/temperature_driver.c` over `smlm_temperature_claim`,
  `smlm_temperature_measure` (`SMLM_TEMPERATURE_NONE` = no answer in time). RP2040 + RP2350:
  `rp2/temperature.c` on the converter's driver, row `SMLM_RP2_TEMPERATURE_ENTRY` of `board_pico.c` +
  `rp2350/board_pico2.c`; arithmetic: `test_pad_kinds_*`; board: the turns of `test_analog.c`. A host test that
  links a Pico's table links `temperature_driver.c` too, w/ `rp2/temperature.c` or `unused_pads.c` behind it.
  Zephyr:
  `glue/temperature.c` (own thread at priority 13 makes Zephyr's unbounded
  `sensor_sample_fetch`; the read = `k_sem_give`, counted `k_busy_wait`, one look). The
  thread + its stack = the place (`SMLM_ZEPHYR_TEMPERATURE_PLACE`, `<board>/board.h`,
  asserted in the glue); configure makes it, the port's quiesce ends it; an archive
  gets it by `smlm_zephyr_with_temperature` (`archives.cmake`), whose definition makes
  `port.c` wait. Alias `die-temp0`, `CONFIG_SMLMICRO_TEMPERATURE`;
  `glue/boards/nrf_crystal.c` holds the crystal from boot (w/o it each fetch starts it,
  0.6 ms). Host test `zephyr_temperature` (both boards' tables, `host/fake_sensor.h`);
  tests that link a table and read none: `host/no_temperature.c`, `host/no_pads.c`. Board
  cases `temperature`, `radio_temperature` (`firmware/thermometer.c`).
* Pads looked at at a fixed pace (a knob, a remote's receiver; no kind uses it yet, only the
  measurement links it): `ports/pins/looks.c`, contract + every figure in `looks.h` (125 us
  apart, 20 ms of rest, 12 pads); port = `smlm_looks_port_t`. Host test
  `runtime/test/test_looks.c` over `looks_model.h` (a chip w/ levels, one w/ latched
  edges; late handlers), seeds `test_looks_seed_*`.
  What they cost: `ports/pins/measure_looks.c` (stretches held against one w/ nothing
  listened to, share = passes that the thread loses), board parts
  `rp2/measure_looks_board.c` -> `rp2040_looks`, `rp2350_interstate75w_looks` (panel on;
  by `tools/board/rp2040.rb --deadline 900`, 9 min), `zephyr/firmware/looks` -> `make
  zephyr-microbit_looks{,_radio}` (text at 115200, read by hand). No wire: the first pad's
  pull changes. Trap: while Zephyr's kernel calls its timers `k_uptime_ticks` stands at the
  tick each was set to, so by it no handler is ever late; read the chip's count
  (`z_nrf_rtc_timer_read`). Counting moves the share by up to 5 % of the processor itself: the looks'
  share is that of the stretches "not counted".
* **Streams** (`Stream.reader`, `Stream.writer`, `basis/kinds/stream.toml`; design 13
  "A stream"): `runtime/test/stream_cases.{h,c}` = what every driver of either is held
  to, freestanding, over its `smlm_device_t` + a `smlm_stream_t` of functions that play
  its hardware (`renew`, `settle`, `stop`, `arrive` / `send`; each done + published on
  return) + what it can do (`waits` = its source holds back, else loses; `stops`);
  answers 0 or the failed line. A new driver: write a `smlm_stream_t`, run its table.
  `lose` = the hardware itself loses a byte, null where the test cannot play that.
  A new case or helper that calls the driver: also its lines in
  `runtime/ports/arm-m/stack_targets.txt`, else `check-qemu` refuses it (`undeclared_target`).
* **Quiet of a unit** (design 14 "Quiet arenas are not quiet drivers"): a handler that reports
  rings the doorbell behind all it did, signaled or not; `runtime/test/host_waits.h` = the host
  that gave its engine up and reads quiet once per ring: use it in every driver's
  host test where a unit becomes quiet (seeds `*_quiet_unrung`).
* `fake_stream.c` = a reader and a writer over the generated fake: each function writes the next script
  step; its `SEED_*` = one fault each (`test_stream_seed_N`). `streams.c`: the cases +
  the traces of `WatchRuns` with real scoped calls (`test_stream`). A test's own kind
  may not be named `Stream`: a structure of the release is taken.
* **A serial line** (a UART's reader + writer): `runtime/ports/serial/serial.{h,c}`, one
  driver for every port, over a `smlm_serial_uart_t` (`listen`, `discard`,
  `open`, `start`, `stop`, `lock`, `unlock`); handlers report by `smlm_serial_arrived` / `_missed` / `_sent`, one
  `_sent` per `start`. An entry: state = a `smlm_serial_half_t` (the UART, the room's bytes), storage =
  `SMLM_SERIAL_STORAGE(reader or writer, room)` = the half's struct + its room. The binding's
  `baud` -> `listen(reader, baud)`, `open(writer, baud)`; `admits` = the speeds that the chip
  makes; each half its own unit, both w/ the UART as `whole` (the load then holds the two to one
  speed, no check in a port). A stream that is no wire admits
  `SMLM_KINDS_DEFAULT_Stream_reader_baud` alone. Host: `runtime/test/serial_line.c` (`test_serial_line`, seeds
  `SMLM_SERIAL_SEED`). New port: copy `ports/an547/serial.c` + `test_serial.c`
  (`qemu_an547_serial`: UART1 cabled to UART2, `qemu_run.rb --cable`; a case decides
  when a byte leaves -> its NVIC line opened for one interrupt at a time; the program
  `runtime/test/device_apps/serial/echo.sml`); run `smlm_line_cases` (`stream_cases.h`: one half's
  holder ends amid the other's bytes, one of them still in the UART: `reach`) beside the reader's + the writer's cases. Traps: ports are freestanding, no
  `string.h` (`__builtin_memmove`); functions of a test that a driver calls by pointer
  need names of their own in `arm-m/stack_targets.txt`, which knows names alone; a
  seed's `PASS_REGULAR_EXPRESSION` = `FAIL.*case`, since a passing case prints its
  name too; a closure inside a callback that captures a writer or lent bytes goes in a
  region (`(fn ...) at r`, limit in bytes: too small = the process's fault); QEMU asks
  a disabled receiver again only at a read of its data register: enable, then drain.
* **Bluetooth + Temperature** (`Bluetooth.characteristic`, `Bluetooth.advertisement`,
  `Temperature.sensor`; design 31, 29): `basis/kinds/{bluetooth,temperature}.toml`;
  Bluetooth's structure = the Basis's own, `basis/bluetooth.sml` over the made one:
  what it does not pass on no program names. Bounds = `spec/bluetooth`'s, held by
  `test_kind.ml`. Another kind of the Basis's own: `basis = true` + a file of `basis/`,
  its bindings in `test_basis.ml` + `smlnj/classification` (as `added`: SML/NJ does
  not load that file), its hidden names in `test_devices.ml`.
  The desk's table (`posix/board_desk.c`) has `TEMPERATURE`, `NEOPIXEL` (a strip) +
  `BLUETOOTH` (both kinds, one unit), all w/o a pin: the thermometer + the strip = the generated
  fake, which a test scripts, the strip's in the storage of its place;
  `BLUETOOTH` = the store + the advertised data of `ports/bluetooth/`, no script: a test
  plays the phone + the radio (`posix/desk.h`; `runtime/test/desk.c`). Who links the table
  links these (`smlm_desk_devices`, `runtime/test/CMakeLists.txt`). An entry of either kind on
  a board = the functions + tables of `ports/bluetooth/bluetooth_devices.h` over the store;
  the entry's `ready` = one array, a flag per place, not a member of each state.
  **To add a kind of the release:** `basis/kinds/NAME.toml`, listed in
  `compiler/lib/basis/dune`; its identification in `test_kind.ml` (printed by the
  failing test), its header in `test_cli.ml`; a fake of it in
  `runtime/test/runner_devices.c` + an app in `runtime/test/device_apps/`; the
  driver's functions in `arm-m/stack_targets.txt`.
  **To add a board:** (1) fetch the maker's schematic + pinout into the sources
  volume, version + SHA-256 in appendix C; (2) write `board_<name>.c` from
  another's: a `ROW(id, "printed", pin)` for each contact that reaches no part
  of the board but a pull, a translator or an LED, under each name printed or on
  the pinout (one pad, two names = two rows); console pins = a unit with
  `.firmware = 1`; the comment names every pin left out + why; (3) add its row in
  `runtime/test/CMakeLists.txt` (`test_blink_<name>`, `test_pins_<name>`: any
  board's table over this host's pins, seconds); (4) a new port: `pin.c`,
  `test_pin.c` (level, driven, spoil) and firmware `blink` + `pins`; (5) a second
  reader gets the document + the table alone and compares pin by pin (look at the
  silkscreen artwork, not only at the pinout: the KB2040 prints `7` for D7; both
  are text of the maker's `.brd`, layers 172 + 173, and the nets of the `.sch`).
  RP2040: rows shared by its boards (strips, own color LED, a BOOT button on a GPIO)
  = `rp2/board.h` (+ the chip's name, `SMLM_RP2_BOARD_ON`); the table's row in `smlm_pad_kinds_test` too. The Pico's and the
  Pico W's tables are one (`board_pico.c`, the LED's entries last), chosen at the
  start by `which_pico.c`; a test takes the W's by `smlm_board=smlm_board_pico_w`. The Pico 2's
  (`rp2350/board_pico2.c`) is made from the same lists, `rp2/pico_contacts.h`, but for the serial lines'.
  Tests: `arm-m/test_blink.c` (images `runtime/test/blink_images.c`, written by
  `make app-images`), `arm-m/test_pins.c` (each entry high alone, nothing may be
  wired) -> firmware `{nrf54l15,alif_hp,rp2040}_{blink,pins}`,
  `rp2040_pins_{pico,pico_w,feather_dvi}` built only.
  A driver's functions -> `stack_targets.txt` (`call_device`, `open_scope` + `close_scope` for a take, `reset_tranche`,
  `configure_devices`, `smlm_reset_devices`); seed `*_seed_stack_driver_unnamed`.
  Traps: a device's state is `void *`, so not const (-Wcast-qual; a strip's place, which
  nobody writes, goes through `uintptr_t` and lies in flash); end policies
  count from 1 (`SMLM_KINDS_END_*`): a zeroed `smlm_binding_t` or request states
  none = refused; what a driver keeps for one place = the entry's `storage`, in the arena, and
  nowhere else: w/o it the entry's places share `state`; a direct
  `device->reset` in a firmware is one more indirect call for the bound.
* **A bus shared by its clients** (design 13's transaction unit):
  `ports/bus/bus.{h,c}`, one for every port + bus. A bus driver = `smlm_bus_driver_t`:
  `start`, `abort`, one `smlm_bus_report` for each start (w/ the time), never from inside `start` or
  `abort`; the port adds `alarm` (its handler calls `smlm_bus_expired` w/ the time)
  + `lock`/`unlock` (every context, not handlers alone). Two bounds of the board:
  `answer_bound` >= clients x (`turn_bound` + an abort), or a silent part starves its
  neighbor (`test_silent_part`). A device's state = `smlm_bus_client_t`, one for each place
  of the entry, whose functions a kind's scopes call: `lend_room`, `accept` (w/ the
  time), `discard`, `lend_reply`, `taken`, `reset`; answers = `SMLM_BUS_*`, which
  the kind maps to its cases (I2C's = `ports/bus/i2c_driver.c`). Native code = a client w/ `told`. States + names =
  `spec/ownership`, whose every step, opening + move of the queue `runtime/test/test_bus.c`
  checks (`tools/gen/bus_vectors.rb`); new state or event: spec first. The unit knows only the
  clients of its queue (`first`, linked by `next`): `join` at an acceptance, `leave` at the
  report or what ends a wait; the first is the one at the hardware, an empty queue = quiet. A controller whose
  every transfer ends by itself (`abort` + `alarm` do nothing, bounds above any wait) =
  `test_bus_finish.c`, which moves a transfer byte by byte. Seeds = `SMLM_BUS_SEED_*`.
* **The advertisement** (design 31): `ports/bluetooth/packets.{h,c}` = the one calculation of
  both packets (`smlm_advertisement_lay`: `smlm_advertisement_lines_t`, what the bindings state, + the data;
  a count above `SMLM_BLUETOOTH_PACKET_BYTES` = does not fit, so a check measures w/ it too);
  `ports/bluetooth/advertisement.{h,c}` = what is wanted, handed over, outstanding, + the pause
  after a refusal. Engine side: `lend_room`, `accept`, `discard`, `reset`. The driver's thread:
  `take` -> hand to the stack -> `ended`, until `take` answers null; then wait for `wake` or
  `*again` (ms). The port's side =
  `ports/bluetooth/bluetooth_port.h` (lock, unlock, wake), one for all of that directory. The caller supplies the default name.
  Vectors = every case of `spec/bluetooth/cases` (`tools/gen/advertisement_vectors.rb`);
  `runtime/test/test_advertisement.c` interrupts at every lock + every step of an update.
  Seeds = `SMLM_ADVERTISEMENT_SEED_*`.
* **The board's own check of the radio** (design 31, "The board judges the whole"):
  `ports/bluetooth/check.{h,c}` = `smlm_bluetooth_check`, the `check` of the unit whose
  entries are the two kinds, on every port: a board's table names it
  (`[RADIO] = { .check = smlm_bluetooth_check }`, as `posix/board_desk.c`) and links
  `check.c`, `identifier.c`, `packets.c`. Answers = `check_rule` numbers of `spec/bluetooth`,
  one `case` each in `breaks`; `identifier.h` = whether an identifier has a short form, one
  home. Vectors = every case + every `REFUSED`, `SEVERAL`, `ADMITTED` board of `spec/bluetooth/samples.rb` w/ the
  specification's verdict (`tools/gen/bluetooth_check_vectors.rb`, types
  `runtime/test/bluetooth_bindings.h`). `runtime/test/bluetooth_check.c` makes images of
  them, loads them over the desk's table; fuzz target `fuzz_bluetooth_check`; seeds
  `SMLM_BLUETOOTH_CHECK_SEED_*` (`WITHOUT=n` = rule n not asked).
* **I2C under Zephyr** (nRF52: design 36 "The I2C buses"; ESP32-S3: design 33 "The I2C controllers"): `ports/zephyr/i2c.c`
  (a board's buses, `i2c_buses.h` = their rows in its table; count + room in the board's `board.h`; `SMLM_ZEPHYR_I2C` in the
  archive's definitions, `CONFIG_SMLMICRO_I2C` in the firmware's) over `glue/i2c_alarm.c` (kernel's part) +
  `glue/boards/{nrf_twim,esp32s3_i2c}.c`, the one file at the controller's registers; controllers = `buses` of `zephyr,user`,
  each `reserved` in the devicetree. Host tests `zephyr_i2c_buses`, `zephyr_esp32s3_i2c`: glue + driver over
  `host/i2c_model.{h,c}` (wires, clock, lock) + the chip's `host/{twim,esp32s3_i2c}_model.c` w/ the kind's cases; seeds
  `SMLM_ZEPHYR_SEED_*`, `SMLM_ESP32S3_SEED_OWN_BOUND`. Another chip: its glue, a fake of the vendor's calls, a model, one
  `smlm_zephyr_i2c_tests` line. A test that links the micro:bit's table w/o a transfer: `host/no_buses.c`; `test_microbit.c` plays the
  sensor for `examples/marble` (registers, no settings: those = `runner_motion.c`). Board test `test_i2c_board.c` + `firmware/i2c` (micro:bit): `make zephyr-microbit_sensor_bus`  -> `$(BUILD)/zephyr/microbit_sensor_bus.hex`: 200 reads of the accelerometer stopped at every step, each engine given  up; host twin `zephyr_i2c_board` (sensor played in `host/i2c_board.c` by `i2c_model_plays`; `unstopped` = no stop is made).* **A serial line under Zephyr on an nRF52** (design 36 "The serial line"): `ports/zephyr/serial_line.c` (port side; `serial_pads.h` =
  the rows of a board's table, `SMLM_ZEPHYR_SERIAL` in the archive's definitions, `CONFIG_SMLMICRO_SERIAL` in the firmware's) over
  `glue/boards/nrf_uarte.c`, the one file at the registers of the UARTE + its two timers; which ones = `line`, `line-timers` of
  `zephyr,user`, each `reserved` (timers 0, 1 = the radio's controller, in no devicetree; micro:bit's console: UARTE0 + timer 2). A
  byte is counted (`RXDRDY`) before it is in RAM; ring position untrusted behind an error. Host test `zephyr_serial_line`: glue + driver over
  `host/uarte_model.{h,c}`; `uarte_model_amid` = bytes that come while the handler works; seeds `SMLM_ZEPHYR_SEED_*`. A test
  that links such a board's table: `host/no_line.c`. Board test `test_line_board.c` + `firmware/serial`: `make zephyr-serial-lines` ->
  `$(BUILD)/zephyr/{microbit,dongle}_serial_*.hex`, no runner; text on the console, 115200 baud. The
  same program runs over the model first: host test `zephyr_line_board` (three minutes a run on a board: a lap of the ring,
  1,000 holders restarted, 200 engines given up; not beside the radio). A new board test of this kind: `test_says.h`,
  `test_quiet.h` (engine given up: doorbell for the quiet, memory marked), its twin's console `host/board_says.c` + idle
  `host/board_idle.c`. Trap: Zephyr's idle ends by the doorbell alone + takes it, so a second idle asks nothing (RP2's does).
  The Dongle's goes back to its loader w/o a hand (`firmware/to_loader.c`): its port at 1200 baud, or 15 minutes.
  Trap: a console over Zephyr's USB drops what is said faster than 64 bytes a ms unless its node has `hw-flow-control`.
  A pad that an enabled peripheral has by `PSEL` takes its
  direction + output from it, not from `PIN_CNF.DIR` / `OUT`: a test moves such a pad by its pull resistors.
* **A speed list in a board's table**: `range_counts` beside `admits` of `smlm_device_t`, null = one range each; ranges of one
  parameter ascend, share no value (`ranges_whole`, `devices.c`).
* **A serial line on RP2040 and RP2350** (design 23 "A serial line"): port side `ports/rp2/uart.c` over
  `uart_block.h` (registers; host model `uart_model.{h,c}` in its place), entries + units
  `serial_pads.h` (`SERIAL_WRITERS` / `SERIAL_READERS` of a `board_*.c`; a pad in the wrong list does
  not compile). One switch enables both queues + empties both: after `uart_block_begin` never write
  `UARTLCR_H`; empty by reading, stop by handing on no more. No interrupt says that a
  transfer is out: the busy flag is looked at by a time in the shared alarm
  (`shared_alarm.c`, timer alarm 3: a driver joins with a `smlm_rp2_user_t` of its own storage as
  it is configured, called at its time + as the port quiesces). `clock.c`, `shared_alarm.c`, `startup.c` never
  name one of these drivers: a name there links it into every firmware (`rp2*_ready_without_KIND.elf.memory` refuses). `smlm_rp2_quiesce` ends reception; a transfer turns the
  UART's line off at its end, `smlm_rp2_quiet` waits for it. Host test `rp2_uart`
  (seeds `rp2_uart_seed_*`); board firmwares `rp2040_serial_line` (UART's own loop, no
  wire; a minute: holders restarted + engines given up at every step of a room; its seeds
  `rp2040_seed_queue_kept`, `rp2040_seed_quiet_unrung` have to fail), `rp2040_serial_wire` (GP0 to GP1; its seed `rp2040_seed_pad_falls` has to fail there); the same for a Pico 2 from SRAM on both cores: `rp2350_sram_*`,
  + `rp2350_sram_serial_wire_second` (GP2 to GP3); pads' registers on QEMU: `rp2350/test_uart_block.c`. Example `examples/gps`; its parser on a desk: `desk.rb`.
* **SPI on RP2040 and RP2350** (design 23 "Devices", 35): controller `ports/rp2/spi.c` (one bus per firmware) over
  `spi_block.h` (PL022, its two channels of `dma_channels.h`, line `DMA_IRQ_1`; host model `spi_model.{h,c}` in its place), pads +
  entry + figures `spi_pads.h`; a `board_*.c` lists its bus once, `SPI_BUS(ROW)` (clock, out, in; a pad in the
  wrong role does not compile). Two moves of the DMA per exchange, an interrupt each. A part's
  `rate` holds its divisors behind the attach. `smlm_rp2_spi_stands`, asked by `smlm_rp2_feed` = the check
  of a turn a second old. Host test `rp2_spi_bus` (model's DMA prompt, then 3 us late; seeds `rp2_spi_bus_seed_*`). Board
  firmwares `rp2040_spi_bus` (no wire: samples the pads by a state machine), `rp2040_spi_wire` (GP19 to GP16),
  `rp2040_seed_turn_never_reports`. The driver sends zeros while it reads, so a loop or a wire shows
  zeros and an open in pad ones. A source that several kinds link (`bus.c`) is `firmware`'s in `driver_data.txt`.
  A controller's driver that a `board_*.c` names (I2C, UART, SPI) = also a host library of it + its model, linked by
  `smlm_rp2_on_host` (`runtime/test/CMakeLists.txt`): else the host tests of that table do not link. Such a test
  that attaches a part resets the model first (`spi_model_reset`).
* **SPI on Nordic's chips under Zephyr** (design 30 "An SPI bus", 24, 32, 36): turns
  `ports/zephyr/spi.c`, controller `glue/boards/nrf_spim.c` (registers through Nordic's HAL, not Zephyr's
  SPI interface; `CONFIG_SMLMICRO_SPI`; property `spi-bus` of `zephyr,user`, that node `reserved`), entry +
  pads + unit `spi_bus.h` (pads and clocks in `board.h`), archives
  `smlm_zephyr_with_spi`. SPIM3 on the micro:bit, SPIM2 on the Dongle, SPIM21 on the PDK (its number is UARTE21's
  and TWIM21's too). A turn = one interrupt that starts it, one per way. `smlm_zephyr_spi_stands`, asked by `serve.c`'s
  `feed` = the check of a turn a second old. `smlm_zephyr_spi_check` = the unit's check: a select on a PWM channel's
  pad (words: `tools/smlm/program_words.c`). Host tests `zephyr_spi_bus_nrf52`, `_nrf54l15` over `host/spi_model.c`
  (time, lock, handler, selects) + `host/spim_model.c` (Nordic's registers), seeds `zephyr_spi_bus_seed_*` (`TURN_NEVER_REPORTS` = also for a firmware, to see the watchdog's reset); static
  data in `driver_data/BOARD.txt`; without
  `SMLM_ZEPHYR_SPI` a board's table has no bus; a host test of the table with it calls `smlm_zephyr_without_spi`. Board test
  `test_spi_board.c` + `firmware/spi`: `make zephyr-spi-boards` -> `zephyr/{microbit,dongle}_spi_{bus,radio}.hex`,
  `zephyr/nrf54l15_spi_bus.elf`: every speed and mode as lines on the console, a verdict per run, no runner; finds a
  wire from data out to data in by itself; its host twin `zephyr_spi_board_*`. Lines of both board tests: `test_says.h`.
* **SPI on the ESP32-S3** (design 33 "The SPI controller"): the same `spi.c`, controller `glue/boards/esp32s3_spi.c`:
  SPI2 (`spi-bus = <&spi2>`, `reserved`) + pair 0 of the DMA (node `dma` stays disabled), registers through the LL
  functions of `hal_espressif`, pads through the matrix (40 MHz at most). Model `host/esp32s3_spi_model.c` behind
  `host/fake_esp32s3_spi.h` (`SMLM_FAKE_ESP32S3_SPI`), tests `zephyr_spi_bus_esp32s3`, `zephyr_esp32s3_spi_*`. Trap: the
  end of the wire is not the last bytes in memory: the DMA tells of those (seed `WIRE_IS_MEMORY`). That chip's GPIO
  driver enables an output before its level: `glue/pins.c` sets the level first (`zephyr_pins_esp32s3`).
* **A board's own speaker** (`SPEAKER`): `ports/zephyr/speaker.{h,c}` = port of the sound driver (`ports/pins/samples.c`) for
  each board, over one player: `speaker_i2s.c` (T-Deck) or `speaker_wave.c` (micro:bit). A board = `SMLM_ZEPHYR_SPEAKER_REST`
  + `_SILENT_RUNS` in `board.h`, `SMLM_ZEPHYR_SPEAKER_ENTRY` + a unit in `board.c`, `smlm_zephyr_with_speaker(ARCHIVE i2s|wave)`,
  `CONFIG_SMLMICRO_SPEAKER`, `stack_targets_speaker.txt`.
* **The micro:bit's sounds** (design 36 "Sounds, sample by sample"): glue `glue/boards/nrf_lists.c` = the two sequences of PWM2,
  on the interrupt of `nrf_waves.c`. Trap: a list repeats unless a shortcut stops the unit at its end, and the last value
  then lasts one period of its two. Trap: with `LOOPSDONE_SEQSTART0` at each pair of lists (`LOOP` = 1) the same is lost each 16 ms.
  Model + cases `host/test_lists.c` (`zephyr_lists`, seeds in `host/speaker_seeds.rb`).
* **The T-Deck's speaker** (design 41 "The speaker", 33 "The I2S transmitter"): `speaker_i2s.c` holds each level to the board's `SMLM_ZEPHYR_SPEAKER_MOST`, a quarter of full scale
  (`tdeck/board.h`: pads, zeros too); glue `glue/boards/esp32s3_i2s.c` = unit I2S0 (`speaker = <&i2s0>`, `reserved`) + channel 1 out of
  the DMA, which the SPI glue starts (Kconfig `SMLMICRO_SPEAKER` needs `SMLMICRO_SPI`); archive `smlm_zephyr_with_speaker`.
  Ring of 3 runs, 2 pieces each, the body's owner mark = the run's, given + taken back by the processor; a missing mark = halt = silence. Trap: the DMA
  may fetch a descriptor while the one before it is sent, so a mark is looked at early: hence the short tail. Trap: Zephyr's
  `barrier_dmem_fence_full` compiles to nothing on this chip: `atomic_thread_fence` (`memw`) in what a DMA reads. Model
  `host/esp32s3_i2s_model.{h,c}` behind `host/fake_esp32s3_i2s.h` (`SMLM_FAKE_ESP32S3_I2S`), tests `zephyr_speaker`, seeds
  `host/speaker_seeds.rb`; a program over the table = `host/test_tdeck_speaker.c` on `device_apps/tdeck/tone.sml`, by `make app-images`.
* **Timed pulses on Nordic's chips** (design 43; tracker `pulse_recorder_beside_a_radio`): `ports/zephyr/recorder.{h,c}` = a turn (asked,
  sampled, reported; `smlm_zephyr_recorder_{quiet,stands,check}`), glue `glue/boards/nrf_recorder.c` = PWM unit + SPI controller of the
  board's `zephyr,user` properties `pulse-player`, `pulse-sampler`; Kconfig `SMLMICRO_PULSES`; archive `smlm_zephyr_with_pulses`
  (`archives.cmake`). A board = both, its nodes `reserved`, `SMLM_ZEPHYR_PULSE_CLOCK` + `smlm_zephyr_pulse_reaches` in its `board.h`, the
  recorder's two macros in `board.c`, its lines in `driver_data/`. A line's place = `smlm_zephyr_timed_line_t` (room, then 4,100
  bytes of samples). Samples -> times = `pulse_samples.c` (`zephyr_pulse_samples`). `KNOWN` in the glue = the sample at which a pulse
  begins, by the board test's first times. Host tests `zephyr_recorder_{nrf52,nrf54l15}` (`pulse_cases.c` over
  `host/recorder_model.{h,c}` = both blocks + their pads, behind `host/fake_recorder.h`), seeds `zephyr_recorder_seed_*`; a table's
  test w/o the recorder = `smlm_zephyr_without_pulses`.
  Board test `test_pulse_board.c` over `test_pulse_pad.h` (`firmware/pulse/pulse_pad.c` = timer + the PWM unit that is the part,
  `pulse_radio.c` = advertises + takes one connection): `make zephyr-pulse-boards` ->
  `zephyr/{microbit,dongle}_pulses{,_radio}.hex`, `zephyr/nrf54l15_pulses{,_radio}.elf`; no wire, no runner, text at 115200, a verdict per
  run. Its host twin `zephyr_pulse_board{,_far,_late,_seed_pulse_short}`. Hold a connection from the Mac:
  `blew -o kv exec 'connect -n "SML-M pulse"; scan -w'` (macOS hides 2a05 from `blew sub`). Traps of the chips: a GPIOTE channel in
  event mode or a controller's data in on a pad takes the program's drive from it, a PWM unit's or a controller's data out stays; a
  controller's data out is low whenever its unit is on + no transfer runs; a controller without a pad for its clock never ends on the
  nRF52833, works on the nRF54L15; its first sample = some us behind START, and a pulse begins at one sample or the next
  (`smlm_pulse_samples_first`). DWT's counter reads 0 on the nRF54L15: times by a timer.
* Messages between boards (design 53): data, repeats, room =
  `ports/bluetooth/messages.{h,c}` (bytes of `spec/bluetooth`, case `messages`; ctest `test_radio_message`, source
  `runtime/test/radio_messages.c`; soak's `fuzz_radio_message`); the driver's part `zephyr/messages.c` +
  `zephyr/board_messages.h`, run by the radio's thread in `bluetooth.c`; glue `glue/messages.c`. Kind `Packet.messages`
  (`basis/kinds/packet.toml`): its one device `ports/bluetooth/messages_device.{h,c}` (rooms both ways in the arena, lent in place;
  ctest `test_messages_device`), library `libraries/radio`, fake = the runners' other board (`runtime/test/runner_radio.{h,c}`: a
  parrot; `strangers`, `burst`), `library_radio.sml`, `messages_are_sent_and_heard` of `libraries.rb`, page
  `docs/language/radio.md`. Kind `Packet.voice` = the same device + driver w/ `is_voice` (forms w/ `voice: 1` in the spec), a second
  place in `held[]`; a block's number + part = the program's; the sender's turns + pace = `whose_turn`, `next_of_voice`. Library
  `libraries/voice` (who hears puts a message together: `gather`, `joined`), fake `runtime/test/runner_voice.{h,c}` (a parrot that
  loses blocks; message 0 = orders for a stranger's packets), `library_voice{,_any}.sml`, `voices_are_sent_and_heard` +
  `any_voice_is_within_its_bounds` of `libraries.rb`, page `docs/language/voice.md`; for two boards `board_programs/voice_sends` +
  `voice_counts` (silent); `parrot` (a Dongle; five ways: whole, every tenth block missing in one round or both, ten in a row, behind a stranger;
  SW1 = the next way, a number by `Radio` = that one) + `asks_the_parrot` (goes through them, silent, counts what comes back). Example
  `voice_messages` (`desk.rb`: pictures + blocks; `voice.md` prints it); for a T-Deck
  `voice_messages_tdeck` (`desk.rb`: the words in order, and the glass says "Listening" from before the microphone's first call to its rest). Bound of
  listening = `ports/bluetooth/time_kept.{h,c}` (a debt of time; ctest `test_time_kept`, `zephyr_time_kept`), fed by Zephyr's tracing calls in
  `glue/time_kept.c` (`messages.conf` sets CONFIG_TRACING_USER); its numbers = `spec/bluetooth` `kept_*`. Entry `RADIO` =
  `board_radio.h`, in the firmwares built with `messages.conf` (Makefile `ZEPHYR_MESSAGES_CONF`), stack targets
  `stack_targets_messages.txt`; host tests of the rest of the driver have `host/messages_script.c`. Archive
  `smlm_zephyr_with_messages`; Kconfig `SMLMICRO_MESSAGES`; options `firmware/messages.conf` (the host's), + `controller.conf` +
  `controller_messages.conf` for Zephyr's own controller (any Nordic board) or `vendor_controller.conf` for Espressif's (T-Deck), + `firmware/messages_small.conf`
  where RAM is short (micro:bit). Host test `zephyr_board_messages` (`host/test_board_messages.c`, a scripted radio).
  Board test `test_messages.c` over `test_message_pad.h` (`firmware/messages/`): `make zephyr-messages-boards` ->
  `zephyr/{microbit,dongle}_messages.hex`, `zephyr/nrf54l15_messages.elf`, `zephyr/dongle_flood.hex`; text at 115200, single
  bytes typed are commands (`?` lists them), a line a second w/ counts + what was kept from the engine's thread
  (`lost`, `piece`, `row`, `fifty`). `dongle_flood` (`firmware/flood/flood.c`) = a stranger's advertisements w/o a pause, by
  the chip's radio alone: whole, damaged, cut. Trap: w/ Zephyr's `BT_EXT_ADV` a plain advertiser that is silent refuses
  an update w/ `EINVAL`, not `EAGAIN`. Trap: a scan whose window = its interval reserves the whole of it in the controller's ticker, so
  a start finds no turn within its 100 ms; `SMLMICRO_MESSAGES` selects `BT_CTLR_SCAN_UNRESERVED`, `glue/messages.c` refuses to build w/o.
* **I2C on RP2040 and RP2350** (design 23 "Devices", 35 "The boards' tables"): controller `ports/rp2/i2c.c` (one bus per firmware),
  registers behind `i2c_block.h`, the same on both chips but for the lines' numbers; `i2c_model.{h,c}` = the block on a host (same include guard, forced in w/ `-include`), so
  `rp2_i2c_bus` runs the kind's conformance cases; seeds `SMLM_RP2_SEED_*`. Pairs of pads: `i2c_pads.h` +
  a board's table (the entry's state = the pair's data pad, `SMLM_RP2_BUS_PIN` = the unit's pseudo-pin). Times on the wire = the two counts of `i2c_block.h`,
  one pair for each speed; read back by the board tests `rp2040_i2c_times`, `_400` (`test_i2c_times.c`: 8 ns samples of both pads, a state machine that
  acknowledges by the data pad's output override; nothing wired; an engine before it on GP8/GP9, whose pads must stay still). Other
  packages: `rp2350_i2c_bus`, `rp2350b_i2c_bus`. A controller, UART or PWM slice reaches every pad that selects it -> each driver's
  `free_pads` at configuration (`i2c.c`, `uart.c`, `pwm.c`); SPI has one set of pads per board's file, PIO a pad per machine. Trap of any PIO sampler: empty its queue before the DMA
  channel starts, else a capture begins w/ the last one's words + shows levels that never were.
* **Interrupt priorities on RP2040 and RP2350**: one table, `ports/rp2/priorities.c`, over the chip's line numbers
  (handlers' places: `SMLM_CHIP_LINE_VECTORS` in each `chip_start.h`); startup sets all lines from it,
  `stack_bound.rb --priorities` reads it from the ELF (one priority = only its deepest handler counts). New line ->
  a row there, never a set in a driver. A set of lines = `smlm_core_lines_t` (RP2350: lines past 31, I2C's 36 + 37).
  Seeds for both chips: `smlm_rp2_handler_seeds`. Constant left in flash + read by a handler -> `flash_in_handler`
  (`once_code.rb`; an address = a literal word or, on the M33, `movw` + `movt`: `StackBound.addresses` reads both).
* **USB keyboard, media keys, mouse, gamepad** (`ports/usb/`, design 47; no driver, in no firmware yet): `reports.h` = layout of each
  kind's report; `gestures.{h,c}` = accepted -> press -> release, one state for all kinds, every function a pure step; port calls
  `smlm_usb_hand` behind each. `descriptors.{h,c}` = report descriptor + HID interface for a set of kinds (none -> the board's own bytes).
  New field: `reports.h`, both sources, `rows` in `runtime/test/test_usb_descriptors.c` (usages as numbers there, on purpose);
  `runtime/test/hid_reader.{h,c}` = any descriptor -> its fields, shares nothing w/ them. New step or state: the played computer +
  `take()` in `test_usb_gestures.c`, which walks every reachable state (307,263 for all four kinds, 4 s). Seeds `SMLM_USB_SEED_*`.
* **TinyUSB's tables** have `SMLM_RP2_ENDPOINTS` places (`control.h`; both libraries' bounds in
  `sdk/tusb_config.h`); another endpoint -> raise it there; `console.c` asserts.
* **I2C** (`I2c.device`, `basis/kinds/i2c.toml`; design 13 "An exchange on I2C"):
  `ports/bus/i2c.h` = a controller's contract; the one driver `i2c_driver.c` =
  operations -> the bus's functions, `SMLM_BUS_*` -> cases. A port adds
  its controller (`smlm_bus_driver_t`; reports `SMLM_I2C_NO_ANSWER` / `SMLM_I2C_FAILED`) +
  `smlm_i2c_now` + a configure over `smlm_i2c_configure`; an entry = one for a bus, a place for each part, its state =
  constants that say which bus, storage = `SMLM_I2C_STORAGE(room)` = `smlm_bus_client_t`
  + the room behind it, reset = `smlm_bus_reset`, `part` = the address, set by the
  binding. A bus's clock = the least `speed` of its bound parts: one word of the port, brought down by `smlm_i2c_configure`, handed to the
  controller at each transfer, 0 again at the engine's end (`smlm_rp2_bus_ends`, `smlm_zephyr_i2c_quiesce`); an entry's speeds =
  `SMLM_I2C_ADMITS` + `smlm_i2c_both_speeds` / `smlm_i2c_slow_alone`; tests: `smlm_i2c_clocks` (`i2c_engine.h`). A driver keeps no address of a client: the transfer's is its bus's `first`. `runtime/test/i2c_cases.{h,c}` = what every controller is held to, over a
  `smlm_i2c_t` of functions that play the wire of two parts (`at_work`, `finish`,
  `wait`, `settle`, `hold_data` where the bus has lines; freestanding); `i2c_parts.c` runs them over the driver w/ a
  controller of the test and over the generated fake (`test_i2c`); each `renew` of
  every such test = the engine given up + another in the other of two arenas, the one left overwritten and
  checked (`i2c_engine.{h,c}`); seeds
  `test_i2c_seed_*` = `SMLM_I2C_SEED_*`, some `SMLM_BUS_SEED_*`, `TEST_I2C_SEED_*`. `I2c.Exchange.Unavailable`: declared, answered by no
  driver yet (tracker `bus_that_never_reports`).
* **The radio driver** (Zephyr; design 31, 30): `ports/zephyr/bluetooth.{h,c}` over
  `glue/bluetooth.c`. A board's table takes `SMLM_BLUETOOTH_CHARACTERISTIC_ENTRY(unit)` +
  `SMLM_BLUETOOTH_ADVERTISEMENT_ENTRY(unit)`, only w/ the unit's check beside them: `zephyr/board_radio.h`, by
  `SMLM_ZEPHYR_BLUETOOTH`, which `smlm_zephyr_with_bluetooth(ARCHIVE)` (`archives.cmake`) defines + adds the
  driver; firmware: `smlm_bluetooth_start()` after `smlm_start()`, before the first run. The thread `smlmicro_bluetooth` (just above the engine's) runs
  `smlm_zephyr_bluetooth_main` = the only caller of Zephyr's host; the default name is made there, since
  the address is known only after `bt_enable`. Lock = the scheduler held (one core, no meta-IRQ
  threads: build check). Whether to start or to update = Zephyr's `-EAGAIN`, no flag of ours.
  Always the identity option: else a broadcaster gets a new address per start. Firmware option
  `CONFIG_SMLMICRO_BLUETOOTH` (`firmware/bluetooth.conf`).
  All that a device keeps = its place (`smlm_bluetooth_characteristic_t`,
  `smlm_bluetooth_advertisement_t`); the driver has the two pointers `stated`. The rows that Zephyr
  reads by itself = `rows` in the place, opaque, `SMLM_ZEPHYR_ROWS_BYTES` (`smlm_zephyr.h`), equal to
  the glue's `struct characteristic` by a build assertion: a changed Zephyr struct fails there.
  The link: configure puts each characteristic into the list `stated.table` (order =
  `spec/bluetooth`'s `stands_before`); the thread: `serve_table` (glue `add` = one
  `bt_gatt_service_register` per characteristic, a service w/ several = several runs in a row; before
  `bt_enable`; one refused = the radio stays off), then per wake `send_debts`,
  `update_advertising` (none while `phone.connected`: from `connected` to Zephyr's `recycled`).
  A phone's callbacks (Zephyr's threads) -> `smlm_zephyr_bluetooth_{read,write,listens}` -> the
  store; what a phone is answered = `smlm_bluetooth_answer_lookup`'s `code`, never the enum's number.
  Trap: `bt_gatt_notify` waits for a phone without a bound in every thread but the system's work queue ->
  the glue's `tell` runs it there, `smlm_bluetooth_tell` pauses + tries again until the port's quiesce.
  Trap: Zephyr's subscription notice names no connection -> `CONFIG_BT_MAX_CONN=1`, a build check.
  Host tests `host/test_bluetooth.c` (advertising), `host/test_bluetooth_link.c` (table, requests,
  telling, a phone that comes + leaves, links w/ values Bluetooth does not allow) (ctest
  `zephyr_bluetooth`, `zephyr_bluetooth_link`; what a fake phone asks of its link: `chosen`) over
  `host/radio_script.{h,c}` + `host/fake_bluetooth.h`: the driver's thread is a host thread that
  takes turns w/ the test, Zephyr's threads run within `phone_*`; `meanwhile` = what they do at the
  driver's nth unlock; a process per case, `BIN test_NAME`; seeds `zephyr_bluetooth_*`.
  Its end: `smlm_zephyr_quiesce()` -> `smlm_bluetooth_quiesce()` asks, the driver's thread `retire`s
  (glue `disable`: `bring_to_rest`, `bt_disable`, wait for the connection's storage, then an own item through the
  system work queue = behind Zephyr's `recycled` call, table back), `smlm_zephyr_quiet()`
  tells; then the devices can be bound + the radio started again (host case `test_given_up`).
  Trap: Zephyr's controller takes any supervision timeout at a connection, 0 = none, and
  `bt_conn_disconnect` waits by it too -> glue `is_allowed` judges it, the driver's thread
  ends + starts the host (`link_is_disallowed`).
  Configuration: options on/off = lists in `zephyr/CMakeLists.txt`, nine of them turned the other way by `make
  zephyr-nrf54l15-bluetooth` (a new one that Kconfig can turn alone: add `turned_X` to the Makefile); Zephyr's own services in the linked ELF vs `spec/bluetooth`'s `kept`:
  `zephyr/own_services.rb ELF`. For a report: `smlm_bluetooth_{started,advertises,connected,...}` ->
  `smlm_ready_report_radio`. Indirect calls: `stack_targets_bluetooth.txt`.
  Board case `advertises` (`test_advertises.c`: no receiver needed; threads, quiet, second engine, full table,
  400 ends at moments spread over the controller's first event; seed `advertises_closes_at_once`: fault 0x24).
  Trap: `bt_disable` alone faults (pc in `hci_driver_close`, `udf`) where a radio event began < 1.65 ms before: its
  one-shot ticker (id 0, `TICKER_ID_LLL_PREEMPT`) is still listed -> `ticker_deinit` = -EBUSY. Which of `ll_deinit`'s
  calls failed: the record's xPSR (C clear = `ticker_deinit`'s compare, C set = the clock's). Which ticker: the byte
  at `_instance` + 0x18 (`llvm-nm` the ELF, `probe-rs read` before any reset), 0 = this one.
* **Color LEDs** (`ColorLed.strip`, `basis/kinds/color_led.toml`): the one driver
  `ports/pins/color_led.{h,c}` over four functions that each generator names
  (`smlm_color_led_functions_t`: store, off, start, darken; their names + callers in
  `arm-m/stack_targets.txt`), the port's `smlm_color_led_ring`, and one report from its handler,
  `smlm_color_led_ended`; signals its watch (`refused` -> `tell`) once the frame is the
  program's, only after a refused set or show; `color_led.h` has the contract, the timing constants and
  the board's rows (`SMLM_COLOR_LED_UNIT`, `SMLM_COLOR_LED_ENTRY`: a unit = pad +
  the generator's own pin number). Tests: `runtime/test/test_color_led.c` compiles
  the driver in with its atomic words instrumented, so that a frame ends before any
  access; port = `color_led_script.{h,c}`, which a host build of a board's table
  with such an LED links too; seeds = edits of the driver's text
  (`color_led_seeds.rb`). Rename an operation: the toml, the driver's table and the
  test's `set`/`show`. Orders of colors = the toml's list + `wire_of`'s shifts; `default` =
  the entry's usual one (`SMLM_COLOR_LED_ENTRY`'s `usual`), resolved in the configuration.
  Trap: a word's number = its place in the toml's list (not alphabetical) and an entry
  admits a run of it, so where a word stands decides what entries can admit; a word added
  or moved -> new identification (`test_kind.ml`), and old images are refused.
  HUB75 panel of 64x32 = such a strip: `ports/pins/hub75.{h,c}` = its generator's
  functions over a chip's block, nine `smlm_hub75_block_*` of `ports/pins/hub75_block.h`,
  and the port's form of a list, `hub75_list.h` (RP2350: `ports/rp2/rp2350/`; on a host
  the linked one, `runtime/test/hub75_linked/`); two frames, the order of the 65 transfers = `plane_at`,
  a row's light = `FIRST_LIT`, `LIT`. Frames + lists = the panel's place
  (`smlm_hub75_place_t`, built at the configuration); the firmware keeps `smlm_hub75_t`, whose
  `sent` = the place whose list the block sends, null from the holder's end or the quiesce on. The chip's handler -> `smlm_hub75_interrupted`; whoever
  runs the engine asks `smlm_hub75_look`; fatal hook = `smlm_hub75_dark`; the port's quiesce ->
  `smlm_hub75_quiesce` (stop + the end of a show that awaited its proof); board:
  `SMLM_HUB75_PANEL`, `SMLM_HUB75_ENTRY`. Tests: `runtime/test/test_hub75.c` over
  `hub75_stand_in.{h,c}` with one of two DMAs (`hub75_linked.c`, `test_hub75`;
  `hub75_channels.c`, `test_hub75_channels`; panel that shifts, latches and adds up
  light by the `wires` of its panel); seeds `hub75_seeds.rb`. A new source with textual seeds: a table handed to
  `runtime/test/seeded_source.rb`.
  RP2040: `rp2/color_led.c` = a PIO0 machine + the DMA channel of its number
  per generator, program ours, interrupt PIO0_IRQ_<machine> on only while a frame is
  out (= `smlm_rp2_quiet` false; `init` refuses); a board declares one with
  `SMLM_RP2_GENERATOR(name, machine, pixels)` (`rp2/generator.h`) + a pin
  number past the GPIOs for it; the one that every pad can take is `strip_generator`
  (`SMLM_RP2_STRIP_*` in `board.h`). The frame lies in the strip's place, in the arena
  (`smlm_rp2_place_t`: the generator's address, which finds it for every call, the head, a word
  a pixel); a generator's `out` = the place whose frame is out, null with none; a generator
  declares `NAME_{pixels,place_bytes,pixel_bytes}`, which the entry's `.storage` takes. The place over the port's
  code + `clock.c` on QEMU: `rp2350/test_strip_block.c`. A new pulse time: the `enum` of cycles, held by a
  static assertion. Board test = `test_color_led.c`, both chips (`smlm_rp2_color_led_tests` in
  `rp2/CMakeLists.txt`): PIO1 samples the pad at each cycle, so it needs no wire and nobody to
  look. Its strip = the board's own LED of one pixel, else 2 pixels on GP15 (refused when a part
  holds the pad): `rp2040_color_led` (KB2040), `rp2040_pico_color_led`, `rp2350_sram_color_led`;
  `_seed_{fast_pulses,short_latch}` of each. Programs `device_apps/ready/{racing,rainbow,restarting}.sml`,
  which the Makefile builds for that strip too (`app-images/edge_strip/`). Cycles on either
  core: `rp2/cycle_count.h`.
  **To add a kind of device:** toml in `basis/kinds/` + its line in
  `compiler/lib/basis/dune`, `Makefile` `kinds-c` (the header's copy) and
  `compiler/test/test_cli.ml` (`released`), its identification in
  `compiler/test/test_kind.ml` (`release`), its device in
  `compiler/test/end_to_end/kinds/firmware.c`, its `kind` row in `spec/page/page.dl` + its case in
  `runtime/ports/page/bench.c`, its noun in `tools/smlm/program_words.c`; its fake is generated. A program of it
  against the evaluator: `runtime/test/device_apps/NAME.{sml,toml}`, which must end,
  and the kind in `runtime/test/runner_devices.c`, whose devices print each call
  (`rainbow` for `ColorLed.strip`).
* **Recorded speech, its codec** (design 53): `ports/pins/speech.h` = all that a driver knows (figures `SMLM_SPEECH_A_SECOND`,
  `_BLOCK_SAMPLES`, `_BLOCK_BYTES`; `smlm_speech_encode`, `_samples`, `_decode`; a state each way); `speech.c` = IMA ADPCM in the
  WAV form 0x11; library `smlm_speech` (freestanding; the two drivers of `Samples` have its source, `smlm_samples_{output,input}_sources` of `runtime/CMakeLists.txt`). Another codec = another `speech.c` + types there. Form + tables = `spec/speech` ->
  `smlm_speech.h` (arrays: `Source` `rows:` -> `SMLM_SPEECH_<RELATION>_ROW`, C alone). Vectors by programs of others =
  `spec/speech/vectors.txt` -> `tools/gen/speech_vectors.rb`. Tests: `runtime/test/speech_blocks.c` (`test_speech`), seeds
  `speech_seeds.rb`, `fuzz_speech` (`make soak`; findings `test/fuzz/speech/`), instructions a block = `ports/arm-m/speech_work.c`
  (`qemu_speech_work` of `make check-cortex-m4f`: QEMU's clock counts instructions; bounds stated there).
* **The denser codec of speech**, GSM 06.10 (design 53): `ports/pins/speech_gsm.{h,c}`, library `smlm_speech_gsm` (freestanding; both drivers of `Samples` have its source). Coded
  frame by frame (160 levels; a block = 33 or 65 bytes, its length = which codec made it: `spec/speech` `length_of_two_codecs`), a frame in `SMLM_SPEECH_GSM_PARTS` parts, of which the driver does `PARTS_A_RUN` behind each run. Whole frames + blocks for tests = `runtime/test/speech_gsm_whole.h`. Built for size at every level by
  a pragma in the source, its hot loops unrolled. Expected bytes + digests by libgsm = `runtime/test/speech_gsm_made.h`, of the sounds computed in `speech_gsm_sounds.h` (another sound
  -> run libgsm in its WAV form over that header outside the tree, write the file anew). Tests `speech_gsm_blocks.c` (`test_speech_gsm`), seeds
  `speech_gsm_seeds.rb`, `fuzz_speech_gsm`; instructions a frame, a part, the longest handler of a recording, a block handed to a speaker = `speech_work.c` too.
* **Sound** (`Samples.output`, `basis/kinds/samples.toml`, design 49): the one driver
  `ports/pins/samples.{h,c}`; `samples.h` = a port's contract (`smlm_samples_port_t`: `silent_runs`,
  `open`, `stopped`, `start`, `stop`, `lock`, `unlock`; one `smlm_samples_ended (output)` per start), a board's
  row = `SMLM_SAMPLES_ENTRY`. The T-Deck has it (next entry). App runner: `runtime/test/runner_sound.{h,c}` = this driver over hardware that plays by the runner's clock (one a image; time passes at clock readings only; a wait for its watch alone never ends). Everything is in the place,
  `smlm_samples_output_t`: 8 blocks of 512, 2 runs of 128 levels that `start` rewrites as I2S frames in
  place. A run is made + handed over at once, by the close that begins a sound or by the report, so
  `playing > 0` = not at rest. Rest = level 0: a PWM port needs a level of rest first (L5.5). Loudness =
  the library's alone. Tests: `runtime/test/samples_output.c` (`test_samples`; scripted hardware that compares each played run with what it was
  handed + stops by itself when it has none; `test_at_random` against a list), seeds `samples_seeds.rb`, `samples_load.c` (`test_samples_load`) = arena.
  Library `libraries/sound` (effects alone: no `Recording` case yet -> `[sounds]` refused w/ `Library_without_recordings`): a sound = pieces
  `{from, to, count}`, a place in it = a record handed from block to block by a `ref` (a fill's callback returns no value); samples only
  `0wxAF`, `0wx2F`, `0wxFF`. Tests: `libraries.rb` (`effects_are_played` = each sample against `wave`, `an_effect_takes_few_steps`,
  `sounds/again` = restart), `library_sound.sml`, `sound_costs` in `app_differential.ml`; page `sounds.md` in `parts.rb`.
* **Microphone** (`Samples.input`, same toml, design 13 "An input of samples" + 53): the one driver `ports/pins/samples_input.{h,c}`; the
  header = a port's contract (`smlm_samples_source_t`: `settling_runs`, `least_decibels`, `open`, `start`, `stop`, `lock`,
  `unlock`). Rate = `SMLM_SAMPLES_HEARD_A_SECOND` alone; run of 8 ms, timers, sums follow. **Every run enters at
  `smlm_samples_heard`**, under the lock: a new use of samples (a recorded block) = one more consumer there, never another way in. Tests:
  `runtime/test/samples_input.c` (`test_samples_input`), seeds `samples_input_seeds.rb`. App runner:
  `runtime/test/runner_microphone.{h,c}` (a clap each second, by the clock's readings). Library `libraries/microphone`, `library_microphone.sml`,
  `claps_are_heard` of `libraries.rb`; page `docs/language/microphone.md` in `parts.rb`.
* **Recorded speech** (design 53 "Recorded speech"): `record` + `take` of that driver; level of a voice = `ports/pins/voice.{h,c}` (half the rate by
  the filter `half_band.{h,c}`, which `samples.c` has for the way back; < 350 Hz weakened; made a run late, so that the factor comes first; a factor <= the port's `greatest_factor` = `SMLM_ZEPHYR_MICROPHONE_FACTOR` of `microbit/board.h`; hiss taken out by four bands, learned below the port's `most_hiss` = `SMLM_ZEPHYR_MICROPHONE_HISS`, which each Zephyr board with a microphone states: counts rms of a quiet room, white, before the filters, + ~1 dB; 0 = recordings bit for bit as heard); a port tells lost runs by `smlm_samples_missed`, and
  its stop may come inside its own report. Played by `sendRecorded` of `samples.c`: samples by the law are made at the close, in the block's own room; which codec = the block's length; `speaks` = a GSM block goes on from the last one. Gaps: counted in `samples.c`, answered by `over`, said by `Sound.play`. Libraries:
  `Microphone.record{,While}`, `Sound.ofBlocks` / `Sound.blocks` (a sound = pieces `Wave` | `Speech` of a list of blocks). Tests:
  `runtime/test/samples_record.c` (`test_samples_record`) + `samples_record_seeds.rb`; `recordings_are_played` of `libraries.rb` (`library_record.sml`);
  `recording_costs` in `app_differential.ml`; page `docs/language/recording.md`; example `say_again`. Seconds that fit, a line of `smlm run` =
  `tools/smlm/recording_words.{h,c}` (test `test_recording_words`).
  The micro:bit's port: `zephyr/microphone.{h,c}` (source + entry) over `zephyr/glue/boards/nrf_microphone.c` (the converter's own timer, 8 samples to a
  level averaged by the chip, END -> START by a PPI channel; a mark in the last level of a handed run tells a handler that is a run late, and it begins anew);
  board facts = `SMLM_ZEPHYR_MICROPHONE_*` in `microbit/board.h`; `CONFIG_SMLMICRO_MICROPHONE`. Each input of the converter = a pin
  (`SMLM_ZEPHYR_FIRST_ANALOG + n`): a voltage has its own, the microphone all eight, hence their refusal together. Host test `zephyr_microphone`
  (`host/test_microphone.c`, model `host/fake_microphone.h`); a test that links the micro:bit's table w/o it: `host/no_microphone.c`.
  The T-Deck's (design 33 "The receiver", 41 "The microphones"): the same `zephyr/microphone.{h,c}` over `glue/boards/esp32s3_microphone.c` = unit I2S1
  (`microphone = <&i2s1>`, `reserved`) + channel 1 into the DMA, which writes the driver's two runs itself; clock + pads shared w/ the speaker's glue in
  `esp32s3_i2s.h`; the converter ES7210 = `tdeck/converter.c`, its registers over the pads of the bus `INTERNAL` by hand, off in the board's start and on as an engine
  opens, then the bus is claimed back. Host test `zephyr_tdeck_microphone` (`host/test_esp32s3_microphone.c`; `host/esp32s3_microphone_model.{h,c}` behind
  `host/fake_esp32s3_microphone.h`, `SMLM_FAKE_ESP32S3_MICROPHONE`; seeds `host/microphone_seeds.rb`); a test that links the T-Deck's table w/o it:
  `smlm_tdeck_without_microphone`. Recorded speech is softer by a port's `softer` (`samples.h`; case `test_softer`).
  Trap: a faked vendor function has the vendor's order of arguments only if it was copied: `gpio_ll_set_input_signal_matrix_source` takes the signal and then the pad, `..._output_...`
  the pad and then the signal; both are numbers, so neither compiler nor host test objects. Compare a fake's prototypes w/ the pinned headers.
* **Touch** (`Touch.pad`, `basis/kinds/touch.toml`, design 13 + 53): the driver `ports/pins/touch_driver.c`; `touch_port.h` = a port's contract
  (`smlm_touch_rest`, `pull`, `let_go`, `is_up`, `is_ready`, `take_turns`; `smlm_touch_pins[4]` = a turn for each pad), `touch.h` = the row macros. **No look is timed by the
  processor**: its counters stand in sleep, and its handlers come late beside the radio. The micro:bit's port =
  `zephyr/glue/boards/nrf_touch.c` (the turns) over `nrf_rise.{h,c}` (the one timer): RTC2 stopped by the pad's own edge (a GPIOTE channel, a wire of the PPI); RTC tasks take effect up to 1.5 steps
  late, so the counter is never cleared, only compared. `CONFIG_SMLMICRO_TOUCH`; a test that links the micro:bit's table w/o it: `host/no_touch.c`.
  Tests: `test_touch_pads` (`runtime/test/touch_pads.c`, a made-up port: hum, late turns, drift) + `touch_pads_seeds.rb`; `zephyr_touch`
  (`host/test_touch.c`, model of the chip `host/fake_touch.h`; what may be together) + `touch_seeds.rb`. A finger of the app runner = the hand of a
  button (`HANDS`). Board program `board_programs/touches.sml`; page `docs/language/touch.md` in `parts.rb`.
* **Light by LEDs** (`Light.row`, `basis/kinds/light.toml`, design 13 + 36 + 53): driver `ports/pins/light_driver.c`; `light_port.h` = a port's contract
  (`smlm_light_begin`, `is_over`, `forget`); `light.h` = the row macros, a unit of its own beside the output's on the same pad. The micro:bit's port is in
  `nrf_rise.c`: it takes the timer from a touch at once (that look counts for nothing) and keeps it for 16.6 ms at most; the counter runs before the row is let go of, else a
  bright row's edge may be lost = dark for light. Columns high + other rows low = the caller's (`Grid.scanWithLight`). Tests: `zephyr_touch` (both, also together), seeds `touch_seeds.rb`
  (`timer|...` = a fault in `nrf_rise.c`); `night_light` in `desk.rb` (`Acts#lights`, `#dark_times`: pads while it measures, how long a row is dark); apps
  `device_apps/library_light{,_none}`. The runner's room = the hand on the row (0 to 255 a measurement). Page `docs/language/light-level.md` in `parts.rb`.
* Games: `examples/catch`, `snake`, `gaps` (one button + buzzer; its pitches = calls of the PWM output), `rocks` (four buttons + buzzer), `wall` + `roll`, page `docs/language/games.md`. The last blocks of `desk.rb` play them and every
  program that the page prints, from its text (`page_programs.rb`: `programs_of` = each whole program w/ its project file; `diff` = a change of `catch`), so
  a new program there needs its play. `lay_out` = a page's program as an example (the row of pitches in `tones.md`). Hands = `HANDS` of `app_runner` (`runner_hands`): looks let go + held by
  turns, one look a frame. `seen` = the glass at each wait; an apple's place follows from the runner's stated start of chance.
  Whole pictures = `end_to_end/pictures/NAME.txt`, held by `Pictures.against(NAME, ROWS)`: ROWS from `Glass#dots`,
  `Acts#led_pictures` (25 LEDs over `Grid.scan`; the first column's + row's device numbers) or `Acts#panel_pictures`
  (a panel at `HUB75`: as many pixels as its line states, a draw w/o a wait behind `show` is found out; any other
  strip of the runner has 4 pixels). New or changed picture: the failure prints the file's text; look at it, then store it.
  A game's one picture = its glass at a stated frame (`pictured` in `desk.rb`), which the page's list shows as `docs/language/pictures/games/NAME.svg`
  (`drawn.rb` makes the text). `end_to_end/games.rb` (in `make check-end-to-end`; alone: `ruby compiler/test/end_to_end/games.rb examples
  docs/design/50-first-games.md docs/language/games.md WORK`, 1 s) holds the list of design 50 ("The six"), `examples/` (a game = a call of `Screen.frame`),
  the page's list + the SVG files to one another. New game = a name in the design, a row on the page, a picture in `desk.rb`; changed picture: the
  right SVG is in WORK: look, then copy it.
  `catch` + `snake` print in the page byte for byte: change both; `gaps`, `rocks`, `bends`, `wall` + `roll` are only linked there.
  `rocks`: a change of a speed, a shape or the order of its draws of chance ends its long play (`VOYAGE`) elsewhere: the hands are sought anew
  (each shot: so many looks of turning + waiting that hit, by a copy of the rules), then the picture; `crowd` = the cost with eleven rocks.
  `snake_leds` = `snake` on the micro:bit's 25 LEDs over `Grid.scan`, a directory of its own (`smlm run` refuses two project files in one): a rule changed in one -> both.
  Its play reads `Acts#led_pictures`, the blinking apple = the LED lit in one picture and dark in the next (`crawls_on`); steps there include the scan's.
  `roll` = micro:bit, LEDs, tilt: `Desk#run`'s `tilts:` = `TILTS` of `app_runner` (`runner_motion_tilts`): each a count of measurements +
  the pulls along x + y in thousandths of g; none stated = the sensor's six fixed pulls, as `marble` + `libraries.rb` have them.
  `bends` = the road by `Screen.lines`, whole in each frame (no car above the horizon: it would join eight more rows to the
  rectangle that is sent). A change of the program moves the crash: its hands `STEERS` are then found anew.
  `wall` = T-Deck, color, trackball (a step = a level that changed since the last look; `HANDS` counts of 1): `Acts#color_glasses`
  reads the bytes at `SCREEN_CS` w/ the level of `SCREEN_DC` as `ColorGlass#rows` for `Pictures.against`; it takes the T-Deck's set-up alone.
  Its sounds = `Acts#sounds (device)` (each from its cut on), named by `NOISES` (length + first half wave of each note), held to the bricks
  that go on the glass: a changed pitch or length in `noise` changes that table.
  Cost of a frame there = the difference of two runs (`Desk#play`, `dear`): a whole glass is 153,600 bytes.
* Examples for a reader who does not know the language: `examples/NAME/NAME.{sml,toml}`,
  a project each (`smlm run` in its directory); `examples_built` in
  `compiler/test/end_to_end/apps.rb` builds every one. Six of Bluetooth are the blocks of
  design 31, byte for byte: change both. `end_to_end/desk.rb` holds them equal, runs them
  and `rgb_lamp` (a light of three PWM pins; `docs/dongle.md` follows it, also the image of the
  Dongle's host test) on `app_runner_switch` + judges its lines; a seed = one change of a
  program's text. `heart` = the micro:bit V2's 25 LEDs by the library `grid` (picture = a datatype over a u32, the message
  itself, whose other case is the question for the light; entry `Grid.scan` = the process `screen`; its opaque type as a mailbox's message is
  accepted since the program, not the library, names the service; an
  operation that only the library names uses the class's mailbox too: `App_messages.mailbox`
  compares types w/ their seals opened, app `runtime/test/apps/sealed`). `desk.rb` runs it w/ `pace: 1`
  (the clock moves at each reading, else a program that computes stops it) + a stream of pictures =
  one change of its text (w/o the text HELLO!, which 17,000 lines of the run pass); a text of
  `Grid.scroll` = `moved(*rows)` there, its pictures one after another; host test
  `zephyr_microbit HEART.img ARENA_BYTES heart` (in `make app-images`) runs the image over the
  board's table + judges what the pads show, the text first. A library's
  entry that never returns: `library_grid.toml` ends the app by `on_exit = "restart"` past its limit.
* **Needs bound at load** (`runtime/src/bound.c` = the record of rows, a list
  through the apps' reservations, + the judgment; `loader.c` `bind_needs` asks need by
  need): a row's room = `smlm_engine_lend` (front of what NORMAL has left, no mark moves;
  `smlm_engine_load` keeps it, traps unless `demand.rows` = all that was lent;
  `smlm_engine_refused` ends the lending); `smlm_binding_bytes(entry, values)` = row + the place's
  storage (`smlm_place_bytes`), which a host that sizes `normal_bytes` adds to `smlm_load_demand`; `slot->held[word]` = a table of row addresses among the app's tables, as rows differ
  in size. Refused for a row = `SMLM_ERR_MEMORY` + `SMLM_RULE_ROW_FINDS_NO_ROOM`. Policy's binding, else
  the image's request where `smlm_policy_t.entries` lets it (`SMLM_EVERY_ENTRY`
  = the ready-made firmware's). Refusal = `smlm_health`'s `refusal`; its line =
  `smlm_refusal_put` (`refusal_text.c`, the one escape of an image's names).
  **A place's storage**: the entry states it (`.storage = { .fixed, .each, .counted }`,
  `counted` = the parameter's place in its kind), `loader.c`
  `add_storage` adds it behind the app's tables, before the text queue, `smlm_places_store` hands it out (traps unless the
  walk ends where the layout does); no room = rule `storage_finds_no_room` w/ the need of the
  largest place + `bytes` (`smlm_storage_refused`), the slot report's line `takes`, `smlm`'s words
  `say_device_memory` (`tools/smlm/program_words.c`); the driver gets it
  zeroed at `configure(state, ready, storage, ...)` and as `state` in every other call, `reset(state,
  end)` too. A fake plays in it (`smlm_fake_configure` copies the entry's there). Tests + seeds
  `runtime/test/test_places.c`; a room behind its ended holder = `test_scoped_ends.c`.
  Tests `runtime/test/test_requests.c`. A request written for a test: C
  `smlm_sample_need_t.asked`; SM `[devices]` in the project file (`make
  app-images`: `arm-m/blink_asked.rb` builds `device_apps/blink.sml` once per
  pin of `PINS` x end policy + entry of `ENDS`, D77 = a pin of no board; run by
  `test_blink.c` on the boards and at once on the host as `test_blink_asked`,
  so every check with `app-images` goes from the project file to the pin; likewise
  `test_pico_programs_{pico,pico2}` (`runtime/test/pico_programs.c`): a fade, a knob, a strip + the chip's temperature with
  the lines of `device_apps/pico/`, over both boards' tables + each chip's arithmetic of waves;
  the other host builds of that test have none). A new `blink` board: its pin
  in `PINS`. A new policy or way of ending: `ENDS` + `test_asked_images`.
* **smlm-verify and kinds**: `--kinds FILE`, FILE = `smlm_kinds.table` that
  `smlmc kinds DIR` writes (layout in spec/image, reader
  `tools/smlm-verify/kinds_file.c`); `smlmc build` writes it beside the partial
  image, hands it over and removes it. Without it an image with a need =
  `need_kind_unknown`.
* **C of the kinds** (`make kinds-c` -> `BUILD/kinds-c/smlm_kinds.{h,c}`,
  `smlm_kind_*.h`): a prerequisite of every make target that configures the
  runtime; by hand pass `-DSMLM_KINDS=DIR` (`smlmc kinds DIR`), else
  `smlm_need_kinds` stops the host tests and the boards' builds.
* **Runtime laid out by a profile** (`runtime/cmake/profile.cmake`): toolchain
  file names strategies in `SMLM_PROFILED` (nRF54L15 goto, Alif HP tail);
  their archives get `-fprofile-instr-use=<SMLM_PROFILE>/<strategy>.profdata`,
  clang's stale-profile warnings as errors, function sections (lld orders by
  weighed calls). `make runtime-profile` (before every device build; ~4 s a
  strategy + the counting runners once) = `bench/profile.rb`: tuning programs
  + the apps of `runtime/test/apps/` (`profile_images_<s>` = `engine_runner.c`) + `spec/isa`'s processes without
  a fault (`profile_steps_<s>`, `profile_steps.c`) over
  `smlmicro_profiling_<s>` -> `BUILD/profile/<s>.profdata`, the same bytes on
  every host. `make ... PROFILE=OFF` = without, slower. Stale-profile seeds +
  refusals: `test/profile_check.cmake`. New runtime `.c` nothing in the
  profile reaches -> "no profile data available for file": have a program or
  a spec process reach it, else `smlm_never_profiled`. Block counts must not
  depend on addresses (branch on a pointer's order -> another profile each
  run, or another on an arm64 than on an x86-64 Mac, and so other firmware; compare
  `llvm-profdata show --all-functions --counts` of both). Archive symbols `llvm.*` = call
  weights, no imports.
* App test on the ports (`arm-m/test_app.c`, over `port_test.h`): compiled
  images through `smlm_load` + engine. `make app-images` (`app_images.rb`):
  `PROGRAMS` of bench/, `bench/list/classes.toml` (started + spawned class, FAST)
  + `bench/binary-trees/small_heap.toml` ->
  `BUILD/app-images/app_images.c` (`#embed`s, host's word by
  `engine_runner`), passed as `-DSMLM_APP_IMAGES`; add a program = a row
  there (first row = the quickest: refused images + the app beside the
  fault run it again). Shares = the images' demand exactly (`smlm_load_demand`); a
  refused load must leave the engine's tables' CRC as it was (they hold
  every mark, room and slot). A refused load that keeps its marks: host
  seed `test_engine_seed_keep_marks` (`SMLM_ENGINE_SEED_KEEP_MARKS`), after
  which `take()` refuses rather than pass the arena's end. Prints per program image/fast/
  normal bytes, load + run ticks. Arena = the port's `smlm_port_test_init` (HP: 128 KiB
  `.bss` in `test_support.c`; nRF54L15: all RAM past the stacks). Seeds `*_app_seed_{wrong_word,no_start,
  room_enough}`.
  A port w/o it: `port_test_<port>.c` as for loop/post, link
  `smlm_run_lines`, a suite `CASES` line, `app-images` before its check.
* HP park image: its bytes = what a set-up board holds in MRAM (70 bytes,
  SHA-256 160e17d7...881b); a change to `park.c` or its link that alters
  them makes the setup check refuse every board until its setup is redone.
* HP stack bound: `<firmware>.stack` of every firmware but the park
  image and the two probes (vector table made as they run) in the port's
  build dir (`smlm_alif_hp_stack_bound`, over arm-m/stack_bound.cmake; seed
  `alif_hp_frame_seed_deep`). It needs one vector table an image
  (`smlm_alif_hp_vectors`: a test defines its own, else the library's
  `vectors.c`), `.rodata` apart from `.data` (a table in a writable section
  is no constant), and `-fstack-size-section` in toolchain.cmake (changed
  flags need a fresh build dir). New call through a pointer ->
  `arm-m/stack_targets.txt`. A tail step function or a function of its
  cycle that calls through a pointer -> `unproven_tail_cycle` or every table
  entry `undeclared_target`: put the call in a noinline function outside the
  cycle (`tail_poll()`). `C=qemu` builds switch only; `C=nrf54l15` +
  `C=alif-hp` bound the tail builds, so run them after a change of interp.c.
* Fault record of the board ports (`runtime/ports/arm-m/fault.{h,c}`):
  `smlm_hard_fault` = every unserved exception's vector, moves to the fault
  stack, lines `fault NAME HHHHHHHH`, `pc` or `fault frame missing`, then
  the firmware's `smlm_fault_lines` (weak, none), result `faulted`. Port
  gives `fault_port.h` (CMSIS header + 4 linker symbols) and
  `smlm_fault_begin/_say/_end` (nRF54L15 `startup.c`, HP `run.c`, whose
  record needs the console programmed by `run_begin`). Provoked faults:
  `fault_cases.c` (`SMLM_FAULT_CASE_{undefined,outside,stack_limit}`), seeds
  `SMLM_FAULT_SEED_*`. nRF54L15's device line without a handler =
  `PROVIDE` in its sections script (a branch stub would count the record's
  path on the main stack's bound). HP `run_begin(&run, build)`: the run must
  outlive its block, the record ends it through that pointer. State the
  record reads is `.noinit`, cleared by startup's first step (`run_none`).
* Alif DevKit HP build (`runtime/ports/alif-hp/`, Cortex-M55-HP of the
  E3 part): `make check C=alif-hp BUILD=DIR CC=<clang> ARM_TOOLCHAIN=<ATfE
  root>` (needs CMSIS-Core from `make fetch`). Runtime archive w/
  `-mcpu=cortex-m55+nomve -mfloat-abi=hard` (`toolchain.cmake`; no MVE
  in runtime/port objects, startup still opens CP10/CP11) + link check
  (no float helper admitted); multilib
  `armv8.1m.main_hard_fpdp_nomve_unaligned`. Port header `alif_hp.h` =
  the CMSIS device header (core config from the ID registers, NVIC 480
  lines + 8 prio bits from the E3 manual 2.1.1; port's IRQs UART4 128, timer 377);
  `alif_hp_port.h` = port interface (`smlm_alif_hp_firmware`, the
  firmware's entry). Link `-T alif_hp.ld` (ITCM 0/256K, DTCM
  0x2000_0000/1M; no MRAM region) + `-T alif_hp_sections.ld` (vectors at
  0, code + DTCM load image in ITCM; rodata + data one copied range in
  DTCM; bss; 8K stack). Firmware: `alif_hp_park` (`park.c`: own vectors,
  `cpsid i` + `b .`, every system exception into the same loop; no
  startup) and `alif_hp_skeleton` (`startup.c` reset path + `skeleton.c`
  record at DTCM `smlm_alif_hp_skeleton`: `SKEL`, copied word, CPACR,
  CCR, FPSCR). Test firmware links `smlm_alif_hp_run_plain`: `run.c` (run
  frame: `smlm_alif_hp_run_begin/_out/_end`, token field
  `smlm_alif_hp_load_token`, reset status word), `console.c` (UART4 +
  registers in `uart4.h`; waits bounded by the clock's counter),
  `receive.c` (pure decision on the runner's line; host tests + fuzz in
  the port's `host_tests.cmake`); UTIMER registers in `utimer.h` alone.
  Engine's timer = `timer.c`/`timer.h` (form the time, settle the one
  compare; delta/`d_post`/horizon figures, overridden only by seeds),
  over three channel calls `test_timer.c` models on the host:
  `ctest -R alif_hp_timer` in `BUILD/runtime/plain`. Clock on
  the board: `utimer.c` (channel 0 driver), `clock.c` (clock, alarm,
  compare's handler, `smlm_alif_hp_init`, `_post`, `_quiesce` (the clock
  keeps running), doorbell, idle). Startup leaves
  interrupts masked, timer + UART stopped; firmware calls
  `smlm_alif_hp_clock_start(TIME)` before `run_begin` (else no ready
  line), then unmasks. Port seeds = library variants `smlm_alif_hp_seed_*`
  (`PORT` of `smlm_alif_hp_test_firmware`); test firmwares share
  `test_support.c`, own `smlm_alif_hp_vectors` from `vectors.h`; `.noinit` outlives
  a re-entered reset path. Memory regions (`startup.c` `set_regions`, the
  MPU's one writer by `chokepoint_check.rb mpu`, first after MSPLIM + mask): registers
  0x1A00_0000-0x1AFF_FFFF Device-nGnRE XN, MRAM 0x8000_0000-0x82FF_FFFF
  read-only XN, default map behind them (`PRIVDEFENA`), on in HardFault/
  NMI too (`HFNMIENA`). A store to MRAM = HardFault w/ CFSR 0x82 + MMFAR;
  a register block of the default map's Normal ranges elsewhere (OSPI/AES
  at 0x8300_0000) needs its own region. Never CMSIS `ARM_MPU_Enable`: it
  also enables MemManage. Board case `test_regions.c` (TT + the region's
  words; stores to MRAM only behind TT's not-writable; its HardFault
  handler steps over one 4-byte instruction, a pattern for other fault
  probes). Frame firmware:
  `alif_hp_frame` = the frame alone
  (`test_frame.c`), `alif_hp_frame_seed_*` its seeds. Token place in the
  `.bin`: symbol - `smlm_alif_hp_data_start` + `smlm_alif_hp_data_load`.
  UART traps: a UART reset (SRR) while its serial clock is stopped stays
  in reset, all registers read 0; UART4 needed a cold boot (38.4 MHz is
  gated off at reset: use the bus clock); an idle UART's register clock
  stops after a character time, reads then return the last value read
  (0x60 everywhere): `PCLK_FORCE` in 0x4902_F000. TX is low from a cold
  boot until routed: the bridge reads a zero byte. A hand-run bench sends
  the start line only after JLinkExe has exited, else the exit clears
  TRCENA under the test. Each firmware gets `<name>.bin` (objcopy) beside
  the ELF. Build
  checks: the `mpu` chokepoint (seeds `chokepoint_seeds/mpu/`) and
  `include_check.rb` (every header in `ninja -t deps` of every target not
  named `alif_hp_seed_*` lies under runtime include/src/test, the port
  dir, CMSIS-Core, the clang resource dir or `gen/`; seed
  `alif_hp_seed_pack_include`, a stand-in `soc.h` the build writes).
  Every debugger step drives J-Link: bring-up probes, the setup check,
  the runner (design 25). JLinkExe from an argv, `-USB <probe serial>`
  (select the probe by serial), `-ExitOnError 1` (one command file = one
  connect attempt, which may still pulse more than once), `-JLinkScriptFile
  runtime/ports/alif-hp/hp_setup.jlinkscript` (the port's own: one AP map
  entry, the HP's AP by address 0x00200000; InitTarget checks DPIDR + that
  AP's IDR/BASE and fails the connect otherwise; SetupTarget clears PPU-HP
  PTCR bit 0 by RMW, logs PTCR before/after, skips the write when bit 0 is
  clear. HP + HE APs identify alike: only the address tells them apart, and
  the log line "User specified AP map and usage" shows the map was used;
  a refusal = failed connect = J-Link pin reset). Until the qualification
  records it, loads by hand + attended only (tracker
  `alif_setup_file_stopgap`). The owner's script it replaces
  (`~/alif-tools-e7/JLink/m55-hp_setup.jlinkscript`) may be copied/cited
  (design 20). Script language: no preprocessor, no `!`, `/`, `%`, `++`,
  `?:`; globals w/ initializers OK (SEGGER J-Link_Script_Files). Trap: a failed connect
  may cold-boot the whole chip (J-Link connects under reset by itself;
  `InhibitConnectRetries` does not stop it; owner accepted it, design
  20 "Connects on the Alif bench"): report it as "the chip may have been
  reset", at most one more attempt, never loop on a stuck board. Trap:
  the HP = the access port at 0x0020_0000 (HE 0x0030_0000); a device
  name, an AP index and a connect that succeeded identify nothing (HE-only
  boot table + a script of ours: the HP device name attached to the HE). Trap: J-Link
  `loadbin` and `r` reset the HP (AIRCR.SYSRESETREQ w/ the setup file;
  core reset, ITCM kept).
  Bring-up probes (test set, never shipped; record in DTCM, saved by
  `savebin` at the record symbol's address from `llvm-nm -S`):
  `alif_hp_probe_clock` (`probe_clock.c`: system counter via
  REFCLK_CNT_BASE0 0x1A23_0000, line 67) and `alif_hp_probe_utimer`
  (`probe_utimer.c`: UTIMER channel 0 at 0x4800_1000, compare A =
  request 0 = line 377). Results: records
  `measurements/2026-12-21-alif-devkit-bringup-probes.md@84f97a9` + its dir (our
  command files, transcripts, `lock_probe.rb`). Facts: system counter
  reads 0 (count + frequency) under the park boot entry; UTIMER counts
  at the core's rate (~400 MHz), equality compare (a passed compare
  never fires), `d_post` 0, read-write-read span <= 72 ticks. Load w/
  one fixed J-Link command file (probes + the runner's load): pad the image w/ zeros to 256 KB, `loadbin`
  a fixed path at 0, `savebin` 0x0 0x40000, `r`, `go`, `exit`; compare
  the whole file. Trap: a J-Link session's exit turns DEMCR.TRCENA off
  (CYCCNT stops in the running firmware; the next connect turns it on):
  set it after the debugger is gone. Trap: zsh does not split `$VAR`
  into words: drive JLinkExe from a Ruby argv (scratch helper), not a
  shell variable.
* Alif DevKit runner (`tools/board/alif_hp.rb`, macOS): `make board
  ALIF_HP_CONFIG=FILE BUILD=... CC=... ARM_TOOLCHAIN=...` = check-alif-hp,
  then this board's cases (`alif_hp_suite.rb`, some 4 min); by hand `ruby tools/board/alif_hp.rb --config
  FILE --elf ELF [--elf ELF ...] --logs DIR [--deadline S]` (`ELF.build` =
  build id beside it; stops at a board that needs a hand). Config, outside the tree, 4 lines: `probe SERIAL` (decimal, no
  leading zero), `bridge usbmodemNNN` (the device name less its channel
  digit: `/dev/cu.usbmodem2203` -> `usbmodem220`; the runner opens channel 3
  alone, never the Secure Enclave's), `jlink /PATH/JLinkExe`,
  `qualification /PATH`. Qualification file = lines `release V10.14`,
  `probe-firmware TEXT` (as J-Link prints after `Firmware: `), `setup-file
  SHA256`, and `failed-connect`, `address`, `check-before-write`, `pulse`,
  each `shown` (records, qualification-3 directory). New J-Link release,
  probe firmware or setup file -> new qualification, new file, and the forms
  in `tools/board/jlink.rb` (`CLEAN_LOAD`, `FAILED_CONNECT`) against its
  transcripts.
  `JLink` = the one start of J-Link software (`check-jlink-starts`; add a
  command file + method there, never a second start) + `JLink::Reading`
  (clean / unreachable / neither, by whole-output forms: `{name}` = a piece
  or block of varying text; any new line J-Link prints -> not clean ->
  "needs a hand", so look at the `.debugger.log` first). Locks: `flock` on
  `~/.smlm-board/{probe,bridge}-NAME` (`BoardLocks`), inherited by every
  subprocess. Logs per run: `<elf>-<UTC>.log` (console, steps) and
  `.debugger.log` (all J-Link printed; never in the report).
  Recovery: load read `unreachable` (alone) -> one pulse (`JLink::PULSE`,
  cold boot), one more load; then "needs a hand". Content of the probe's
  lock file = the begun mark: set before each debugger process, cleared
  once the report is out and the debugger was seen to exit; "an earlier
  command left no report, ..." = a runner was killed or interrupted in a
  load; one report names it, then it is gone.
  Shared by the board runners: `board_run.rb` (config lines, refusal, logs,
  report, options), `conversation.rb` (line splitting, opening, block),
  `serial_console.rb`, `elf_image.rb`, `tool_run.rb` (`inherit:`, `chdir:`;
  returns once the tool's whole process group is gone), `stand_in.rb` (host
  cases: clock, console, ELF builder), `RunFuzz.campaign`. Shared by this
  board's commands: `alif_hp_command.rb` (config, qualification, refusals,
  locks, begun mark, one debugger process, logs), host cases'
  `alif_hp_host.rb`. Host cases `test_alif_hp.rb`,
  `test_alif_hp_setup_check.rb`, `test_alif_hp_suite.rb`; fuzz `fuzz_alif_hp.rb`; transcripts
  `tools/board/transcripts/`.
  Suites: `board_suite.rb` = consoles that damage a start line, report
  parts, checks + seeds shared by the boards' suites; new case = a line in
  the board's `CASES` + firmware by `smlm_alif_hp_test_firmware`
  (`runtime/ports/alif-hp/CMakeLists.txt`). `OtherStart` = a runner whose
  load has other commands for its reset (seeds of `test_start.c`'s pair:
  `alif_hp_start`, `alif_hp_start_moved`, tables w/ other stack + entry).
  J-Link Commander: `wreg MSP, 0x..` (comma; `R13` refused), `setpc 0x..`.
  Attended recovery case (qualification of a new setup): a person writes
  a boot table w/ no HP entry, cold-boots, runs one ELF -> "needs a hand"
  after one pulse, both loads "may have been reset"; then the setup
  playbook, setup check, one run -> clean, no pulse.
* Cortex-M33 build (`runtime/ports/nrf54l15/`):
  `make check C=nrf54l15 BUILD=DIR CC=<clang> ARM_TOOLCHAIN=<ATfE root>`
  -> RT archive for `-mcpu=cortex-m33 -mfpu=fpv5-sp-d16
  -mfloat-abi=hard` (`toolchain.cmake` over `ports/cortex-m33/options.cmake`) under
  `DIR/runtime/nrf54l15` +
  link check under all three strategies (musttail builds here; the port
  refuses a configure offering fewer). Core fact `SMLM_CORE_SQRT` `single` (FPU w/o
  double precision): FSQRT64 = own `smlm_soft_sqrt64`, FSQRT stays
  `vsqrt.f32` (`none`: both own, also for an FPU w/o the instruction, as the ESP32-S3's).
  Core's part, for every port or chip w/ an M33 = `ports/cortex-m33/`: `core.cmake`
  (dispatch strategies, link check, step code, qualification); stack limit + FPU
  modes at the start = `arm-m/mainline.h`.
  `float_helpers.txt` = the 13 `__aeabi_d*`/`f2d`/`i2d` real helpers;
  qualified on QEMU `mps2-an505` (Cortex-M33 w/ SP FPU, Secure; `an505.ld`:
  code at 0x10000000 where VTOR_S points, stack in SRAM 0x30000000) by
  the shared firmware, which enables CP10/CP11 when `__ARM_FP`: the
  hard-fp multilib's helpers move operands through FPU registers.
* nRF54L15 firmware (`check-nrf54l15`, needs `make fetch` for nrfx +
  CMSIS-Core): `test_boot.c` (one ELF per `SMLM_NRF54L15_CASE_<name>`:
  pass, restart, early_reset, watchdog, fault, fault_outside, stack_limit,
  trace_line, dma, upper_ram;
  seeds `nrf54l15_seed_{frame_range,frame_own_stack,line_unchecked,
  no_stack_limit,ram_lost}`) over `smlm_nrf54l15_<variant>` (startup.c, console.c,
  run.c, nrfx `system_nrf54l.c` w/ `-w`; vendor include dirs PRIVATE to it;
  a variant per seeded fault). Run frame (run.c): `run_begin(build)` arms
  the one RX DMA of `SMLM_RUN_RUNNER_LINE_BYTES` into .bss, writes ready,
  waits for RX END (no flush/match/AMOUNT), stops RX, reads it by
  `smlm_run_take`; reset -> ack, `console_drain` (TX STOP -> TXSTOPPED),
  SYSRESETREQ; start -> begin line (opens block CRC); else `refused`,
  WFI for good. `run_end(result, status)` -> end line. Fault record ends
  w/ the firmware's `smlm_nrf54l15_fault_lines()` then `end ... faulted`
  while a block is open. Every byte `smlm_nrf54l15_write` sends while a
  block is open is added to its CRC. Block state (mark, execution,
  CRC-32, check = CRC-32 of mark + execution + CRC) lives in console.c's
  volatile `.noinit` struct, read once per decision (`block_read`): marks
  OPEN and REENTERING (set by `smlm_nrf54l15_block_reenter()` as the last
  step before a test re-enters reset). Startup calls
  `smlm_nrf54l15_block_boot(reasons)` where it reads RESETREAS: keeps
  (as OPEN) only REENTERING w/ reasons 0, else closes. Trap: RESETREAS
  is 0 after power-on and brownout too, and RAM may survive a brownout,
  so "no reason" alone never keeps a block. `smlm_nrf54l15_block_open()`
  is the second life's test. Link: `-T nrf54l15.ld` (MEMORY) + `-T nrf54l15_sections.ld`
  (placement + ASSERTs) + `--orphan-handling=error` (every non-alloc
  section, `.symtab` etc. included, must be named in the script). Seed test
  `nrf54l15_seed_key_push` builds the EXCLUDE_FROM_ALL target w/
  `seed_key_push.ld` and expects the ASSERT text. Lines made by the shared
  writer (`smlm_run_make_*`); console.c sends them + keeps the block.
* nRF54L15 time + host loop: `clock.c` (GRTC counter via
  `SYSCOUNTER[GRTC_IRQ_GROUP]` = 2, masked active-request read; alarm =
  CC[1] on GRTC_2 IRQ; engine pointer; `post`; `init`/`init_scripted`/
  `quiesce`), `counter.c` (the counter's one start: MODE + START; build
  check `counter_chokepoint`), `test_device.c` + `test_device.h` (test-only
  device = CC[3] on GRTC_1; own library, linked only into test firmwares), `idle.c` (doorbell; wake =
  CC[2] on GRTC_3, armed only inside the masked WFI), `nrf54l15_grtc.h`
  (port-private channel/IRQ/INTEN names, `TIMEOUT > WAKETIME + 1`),
  `grtc.h` (pure: halves -> count w/ overflow/busy; time -> compare halves
  or disarm at >= 2^52), `dma.h` (pure: EasyDMA range wholly in the
  linked RAM, checked before any register write; console.c's
  `receive_arm` + `transmit` its only callers). Host tests
  `nrf54l15_{grtc,dma}_{plain,SEED_*}` (`smlm_nrf54l15_host_test`) from
  `ports/nrf54l15/host_tests.cmake`, which `runtime/CMakeLists.txt` globs
  as `ports/*/host_tests.cmake` in the host build (check-runtime). Board
  firmware `test_port.c` (`clock`, `quiet`; seeds
  `nrf54l15_seed_{high_first,cut_time,keep_receive}`), linked w/ `smlmicro` +
  `smlm_tables`. Trap: a test that arms a passed time in a loop hides the
  high-half-first seed (the second arming enables the first's low half):
  arm once over a prior future value. Trap: a test ending w/ a time still
  armed leaves a stop the next test's first poll takes: disarm, then poll once. Startup quiesce order: GRTC off,
  UARTE stopped, NVIC ICER, then ICPR (a still-driven line re-pends).
  `quiet` (Startup quiescence): first life pends the device compare
  under the mask, arms RX into `.noinit`, starts a TX w/ PSEL.TXD
  disconnected (drain first; its bytes never reach the block),
  `block_reenter`, branches to `smlm_nrf54l15_reset` w/ MSP = stack top; second life (block open)
  checks the `.noinit` handler count, `grtc_quiet`, `lines_quiet`,
  RX AMOUNT 0, then clears ERRORSRC + RXDRDY, writes `out quiet send`,
  waits 1 s of GRTC time for the runner's bytes, wants no OVERRUN, no
  RXDRDY, buffer unwritten; then an engine. Seed `keep_receive`: quiesce
  calls `console_drain` (TX only), AMOUNT 0x20, OVERRUN, RXDRDY. The
  runner must send bytes after `quiet send` (scratch runner mode
  `quiet`; the in-tree runner does not yet). Trap: the disabled UARTE
  ends EasyDMA either way; only the receiver's FIFO shows a running RX.
* PDK board commands (probe `1366:1069:SERIAL`, as `probe-rs list` prints it, `--chip nRF54L15`;
  auto-detect fails; a J-Link firmware update can change the
  probe's USB product id, so select the probe by serial number): `probe-rs download --chip nRF54L15 --probe P FW.elf`
  then `probe-rs verify ...` then `probe-rs reset ...`, each under
  `gtimeout -k 10`. Traps (tracker `nrf54l15_download_verify`): `verify`
  exits 0 on "Verification failed: contents do not match": read its text;
  probe-rs 0.32.0's default download writes 1-2 wrong words on every new
  image (issue 3775): download with `--disable-double-buffering`, accept only
  verify's "Verification successful" text (J-Link loadfile is the fallback);
  `download --verify` is not trusted. Run frame cases by hand:
  play the runner's flow w/ `RunFormat.line(:reset|:start, ...)` and read
  the bytes after the start line w/ `RunFormat::Reader`. Console =
  `/dev/cu.usbmodemSERIAL3` (serial port 1; ...401 silent), 115200
  raw; opening asserts DTR; open it before the reset. A capture opened
  right after a load can lose bytes; the next boot reads whole. probe-rs
  `reset` = SYSRESETREQ: ready line reasons `00000040`; lockup `00000080`.
  FICR: `probe-rs read --chip nRF54L15 --probe P b32 0x00FFC300 12`
  (INFO: CONFIGID, DEVICEID[2], UUID[4], PART, VARIANT, PACKAGE, RAM KB,
  RRAM KB). Board case `dma`: runner sends `0123456789abcdef` after
  `out dma send` (scratch mode `dma`); fed nothing -> `failed 00000004`
  at its 2 s deadline. `upper_ram`: run twice, second w/o load; second
  must report `kept N` = first's `wrote N` (pattern 0x20030000 to
  0x2003FDFF, above the link; survives SYSRESETREQ + a load). Never
  touch the KB2040's port. Trap (fault path): w/o the FPCCR.LSPACT clear
  before lowering MSPLIM, fault_outside locked up after its first record
  line (reboot loop, reasons `00000080`); cause open (tracker
  `nrf54l15_boot_review_residuals`).
* Zephyr builds: `make fetch-zephyr BUILD=DIR` once (Zephyr v4.5.0, six
  modules, Arm GNU toolchain, Python packages into `BUILD/external`; pins =
  `tools/zephyr/inputs.rb` + `python-packages.txt`), then `make zephyr-app
  BUILD=DIR [ZEPHYR_APP=zephyr:samples/hello_world|DIR]` = `tools/zephyr/
  build.rb`: cmake + ninja as subprocesses (900 s each), offline, no west,
  of the caller's environment only PATH, HOME,
  TMPDIR, locale; OUT is wiped when board, pins or arguments change -> `BUILD/zephyr/<app>.elf` (+ `.build`) that
  the nRF54L15 runner takes, log `<app>.log`. Refuses by name w/o inputs.
  Never in `make gate` (only `tools/zephyr/test_build.rb`, in check-runner).
  Needs python3.13 or 3.14 on PATH. Traps: this toolchain has no picolibc, so
  Zephyr takes its minimal C library w/ a heap of 0: crypto needs
  `CONFIG_COMMON_LIBC_MALLOC_ARENA_SIZE`, else pairing setup faults at boot;
  a debugger that halts the core while the radio runs (probe-rs verify after a
  load) makes the controller stop w/ a kernel oops, gone after the runner's
  reset. A start that opened Bluetooth takes 7 times as long for each flash
  write to its end, advertising or not.
* ESP32-S3's core: `make check C=esp32s3 BUILD=DIR` (needs `fetch-esp32s3`, below; without it "not run"
  + the reason) builds the archive with Espressif's clang (`-mcpu=esp32s3`, windowed ABI, `runtime/ports/esp32s3/`)
  under switch + goto, link check on each; `tail` refused by name (`dispatch_tail_refused`). No port of its own:
  its firmware is Zephyr's, its archives `zephyr/archives.cmake`'s. Float helpers = libgcc's names (`float_helpers.txt`), given by the chip's ROM at the
  firmware's link, qualified by the Zephyr port's case `float` there (says the ROM's revision). No profile:
  that clang does not read the profiles of a later one (tracker `esp32_s3_runtime_without_profile`).
  Its tests `esp32s3_seed_stack_<fault>` = the stack bound's Xtensa reader over `seed_stack.S`.
* Hazard3 (32-bit RISC-V, no FPU; no board): core dir `runtime/ports/hazard3/` = `options.cmake`
  (flags, for toolchain files), `core.cmake` (link check, compiler-rt's helpers from LLVM's source =
  `smlm_hazard3_builtins`), `memory.c` (by aligned words), `guard.h` (the locked PMP region below the stack);
  its machine under QEMU = `runtime/ports/riscv32/`. `make fetch-riscv32 BUILD=DIR` once (LLVM's
  source for compiler-rt's helpers; 180 MB to download, its builtins alone unpacked), then `make check C=riscv32
  BUILD=DIR`: the archive under all three strategies + link check; on QEMU's `virt` machine
  the ports' shared app test + the float vectors under each strategy, each helper by itself (`virt_float_helpers`), loop, post, the
  engine's alarm, the scripted schedules, the stack's guard (a locked PMP region), + every firmware's stack bound w/ its seeds. Not fetched -> "not run" + the
  reason. Traps: QEMU carries out a misaligned load or store, the core faults on it, so a pass says nothing about
  alignment (tracker `riscv32_alignment_unseen`); a region w/o the lock bit does not hold in machine mode; `mie`'s
  timer bit has to be on for `wfi` to end; a test of an interrupt inside a turn needs `-icount`, since the host
  delivers it later than the turn ends. More of QEMU's options for one machine: `--argument=` of `qemu_run.rb` +
  `script_check.rb`.
* Size report of the runtime: `make runtime-sizes BUILD=DIR` = `tools/size/archives.rb`: bytes of each archive by
  port + strategy, w/ the interpreter's part, of the device builds configured in DIR (`runtime_archives.txt`,
  written by `link_check.cmake`), each brought up to date first; a port not configured there is named so.
* T-Deck (first ESP32-S3 board; design 41; user page `docs/t-deck.md`): own Zephyr board `zephyr/boards/tdeck/`
  (Zephyr's `t_deck` drives pads by its drivers before our start), `zephyr/tdeck/{board.h,board.c,start.c}` =
  pads, table (firmware's pads = one `.firmware` unit; `INTERNAL` = the keyboard's I2C bus), start
  `smlm_zephyr_start_parts` (called by `rom_ready.c`; test + seeds `zephyr_tdeck*`). Programs over the keyboard's bus
  w/ a played keyboard (rounds of its scan, one key held): `zephyr_tdeck_keyboard`, images `test/device_apps/tdeck/` +
  `examples/keyboard`, run by `make app-images`; library `keyboard` over the runners' part (its register 0 = the key) =
  `device_apps/library_keyboard.sml` (checked) + `library_keyboard_plain.sml` (`Keyboard.key`), seeds in `libraries.rb`, cost in `app_differential.ml`; page `docs/language/keyboard.md`,
  whose programs are `tdeck/keys.sml`, `examples/keyboard`, `tdeck/seconds.sml`.
  Screen = `SCREEN_CS` (a part's select alone: its unit's check refuses any binding of its own), `SCREEN_DC`,
  `BACKLIGHT`, each with its one `end`; `picture` over start + table + SPI model + `st7789_model`, every select read
  at each byte = `host/test_tdeck_screen.c` + seeds, run there too; a third argument writes what is seen as a PPM.
  Trackball = 5 inputs over the port's `pins.c` + `glue/pins.c`;
  `examples/trackball` over the table + a hand on the ball = `host/test_trackball.c`, run by `make app-images`;
  its image binds the inputs in the emulator (`tdeck_trackball`). `make zephyr-tdeck` = `zephyr-esp32s3/tdeck` + `tdeck_emulated` (console on
  the UART) + `tdeck_{busy,masked,halted}` (fail 20 s after a start, board only); `make firmware-esp32s3` ->
  `firmware-esp32s3/smlmicro-*-t-deck.bin` (`tools/board/firmware_flash.rb`: whole flash from 0 through the slot's
  header unit, for `esptool write-flash 0` or `smlm install`, + `SHA256SUMS`, `MAPS`; `make archive` takes the directory);
  the three that fail = `make firmware-esp32s3-watchdog-test`, a directory of its own, in no archive; `make tdeck-rom` = its emulator cases, in `check-zephyr-esp32s3`. Next
  board w/ the chip: a row in `spec/slot`, the same four. Facts from the maker's
  repo at the commit of appendix C H96 (schematic = one PDF sheet; find a net w/ `pdftotext -bbox`, then
  crop w/ `pdftoppm -r 600 -x -y -W -H`; pins `examples/UnitTest/utilities.h`; keyboard protocol
  `examples/Keyboard_ESP32C3`). Traps: on macOS the port leaves the bus ~0.24 s after 1 reset in 100, back 0.25 s later (a script opens it again);
  `esptool --before no-reset --after hard-reset` leaves the chip in its loader (a command w/ the default `--before` starts it); BOOT = trackball press; pad 10 is one input of the parts' supply
  switch, net `TP_EN` another (supply can be up before firmware); pad 46 (keyboard line, 4.7k to the
  parts' supply) read high at RST or switch-on = no USB loader, the lines' reset does not read it; no
  select of the SPI bus has a resistor: start drives 9, 12 + 39 high, whoever is bound; pad 42 takes pulses as
  steps of the light, so no PWM there; card socket empty; I2C room must stay < 41 bytes (keyboard's update frame); `lora` listens, never sends;
  first day reads + copies the flash before any write; a Pro is another board.
* **The T-Deck's Bluetooth** (design 33 "The radio's controller", 41 "Bluetooth"): the drivers of every board w/ messages over Espressif's
  controller. Libraries = `libraries` of the set `ESP32S3` (`inputs.rb`), handed by `build.rb` as `SMLMICRO_VENDOR_LIBRARIES` to
  `ports/zephyr/vendor_libraries.cmake`, which makes the module's targets `esp_blob_*` before the module does (the 4 for Wi-Fi = nothing);
  own `Kconfig` says that they are there. Address `glue/boards/esp32s3_radio.c`; interrupts' ends by `--wrap` in `glue/time_kept.c`
  (`zephyr_time_kept_xtensa`; the outermost interrupt alone, by the core's `nested`). Host test of the address `zephyr_esp32s3_radio`. What the libraries have of eFuses + names that say flash = `radio_code_esp32s3.txt` (`esp32s3_code.rb`, words
  `efuse`, `memory`). Traps: no radio in the emulator, the controller faults in `r_rf_em_init`: no case there names `RADIO`, and the report of the T-Deck's file says `silent`; the controller's heap =
  the kernel's (28.5 KB at most of it seen), raise `boards/tdeck/Kconfig` before blaming it; binutils says assertion failures on stderr at each `objdump -d`.
* ESP32-S3 (no board): `make fetch-esp32s3 BUILD=DIR` once (Zephyr v4.5.1 +
  `hal_espressif`, Espressif's GCC, clang, QEMU, esptool, mbedtls + the radio's three libraries; 0.75 GB to download, 4 GB
  unpacked; set `ESP32S3` of `tools/zephyr/inputs.rb`), then `make zephyr-esp32s3
  BUILD=DIR` = (1) `zephyr-esp32s3-greeting` = `tools/zephyr/esp32s3.rb`: Zephyr's hello_world built
  (`build.rb --inputs esp32s3`) + run in the emulator until its greeting, 60 s
  -> `BUILD/zephyr-esp32s3/hello_world.{log,serial}`; (2) the Zephyr port's cases
  (`ZEPHYR_ESP32S3_CASES`; one build: `zephyr-esp32s3-app`) through
  `tools/board/zephyr_esp32s3_suite.rb`, expectations = the nRF54L15's suite but for its own (`own`) + `NOT_RUN` (no protection, no stack limit), logs
  `BUILD/zephyr-esp32s3/logs`. Engine thread's stack: `zephyr_<ZEPHYR_ESP32S3_BOUNDED>.elf.stack`, ~20 s each
  (Xtensa code by GNU objdump, one run for each place that its listing lost step at; ROM routines from the emulator's
  image, `--rom`), targets of the chip's drivers in `zephyr/stack_targets_esp32s3.txt`. No limit in hardware: the
  lowest `SMLM_ZEPHYR_STACK_HEADROOM` bytes stay free of the bound, `smlm_zephyr_stack_check` (glue/xtensa) looks
  at them before each feed of the watchdog; cases `headroom`, `seed_headroom`. Instruction cache (32 KB) + kernel clock
  (1 MHz) = defaults in `zephyr/Kconfig`, asserted in `glue/boards/esp32s3_ready.c`. Slow on this chip but fast in the
  emulator -> suspect code read from flash (no cache in the emulator): legs on the board as `legs256.sml` + `run.rb` of
  records `measurements/2026-12-31-drawing-on-a-t-deck/programs`.
  Ready-made firmware (one mode, the ROM is the loader; no radio's driver = no
  `SMLM_ZEPHYR_BLUETOOTH`, `serve.c` then has none): `make zephyr-esp32s3-ready_rom BUILD=DIR` ->
  `zephyr-esp32s3/ready_rom/zephyr/zephyr.bin` = flash from 0; `zephyr-esp32s3-ready` = it, the firmwares that
  answer in the chip's place or have a fault (`ESP32S3_READY`, sources `firmware/ready/xtensa/seed_*.c` by
  `--wrap`), options refused by name (`ESP32S3_TURNED`), its stack's bound, and `esp32s3_code.rb` on the ELF
  (`test_esp32s3_code.rb`): code that reaches flash, an eFuse, the second USB controller or a sleep only by
  name on `start_code_esp32s3.txt`; new Zephyr -> read the findings against the vendor's source, then the list.
  Code: `rom_ready.c` (main), `esp32s3/chip_start.c` (pure decisions, `zephyr_chip_start` on the host),
  `glue/boards/esp32s3_ready.c` (mapping, reset reason, watchdog), `glue/uart.c` (`SMLM_ZEPHYR_ROM_LOADER`: sends
  only), `glue/identity.ld` (identity line = the image's first data). Trap: `zephyr_ld_options` drops an option
  that its trial link refuses, without a word: `-T FILE` goes by `zephyr_link_libraries`. ~15 min of builds at `-j3`, 4 of runs. The emulator's clock = the host's, its timer's
  interrupts up to ms late: a port test takes its allowance from `SMLM_ZEPHYR_TEST_LATER_US`,
  `_PENDING_US` (CMake option `SMLM_ZEPHYR_HOST_CLOCK`, for the emulator alone: never in an archive for a board); a tick there = 100 us, so a time "32 us ahead" is one tick and may pass before the next line reads the clock: test by a reading behind the call (`alarm_ahead`, test_clock.c); `seed_window` holds its window open there, so only a board + mps2 show that the sweep finds a short one; `-icount` does not help (interrupts 100 ticks + more late). In the gate as
  `check-zephyr-esp32s3`: not fetched, or a host w/o the vendor's builds
  (FreeBSD) -> "not run: REASON", repeated in the gate's summary. Emulator from
  Ruby: `ZephyrEsp32s3::Emulator` (a `Machine`, `tools/board/machine.rb`: any
  emulator whose stdio = the board's serial port). Traps: on a Mac the emulator is linked to
  SDL2, which the fetch brings (wheel `pysdl2-dll`; `DYLD_LIBRARY_PATH`), + to
  Homebrew's pixman + libgcrypt; the ROM's "SHA-256 comparison failed" at each
  start = an image w/o digest, as Zephyr makes it. Zephyr's build calls
  `esptool` by name: `tools/zephyr/esptool/` leads its PATH.
* nRF54L15 console at 1,000,000 baud (design 28, "The rate"; the test firmware
  stays at 115200): Zephyr's async UART API, not `uart_irq_*`, which loses bytes
  beside the radio; start the receiver again on `UART_RX_DISABLED`, since each
  change of the port's rate gives framing errors, + 20 ms behind a `UART_RX_STOPPED` that no
  `UART_RX_DISABLED` followed (case `noise`, 7 storms of 30; the board then talks + hears nothing). Host: `console_open_port`
  (`tools/smlm/console.c`) sets it on each system; by hand on macOS, whose
  `termios` + `stty` refuse the rate, `ioctl` `IOSSIOSPEED` behind the raw
  settings; send nothing for 10 ms behind the opening. Probe firmware + host
  scripts (lines, flash, cuts, resets, pads):
  records:measurements/2026-12-25-serial-loader-on-the-nrf54l15/scripts@7bceb90.
* Cortex-M4 with its FPU (`runtime/ports/cortex-m4f/`, a core's build, no board):
  `make check C=cortex-m4f` (needs ARM_TOOLCHAIN + QEMU, no fetch): archive,
  link check, step sizes, float helpers on `mps2-an386`. Its Zephyr archives:
  `zephyr/archives.cmake`, as the nRF54L15's.
* micro:bit V2: `make zephyr-microbit BUILD=DIR` (needs fetch-zephyr, ARM_TOOLCHAIN) ->
  `BUILD/zephyr/microbit_ready.hex` (arena 82 KiB, its one place `zephyr/microbit/ready_arena.cmake`,
  which the page's board + `board_takes_microbit` read too: processes that state no heap share less, from about
  six processes on they state heaps under the least heap); user page `docs/microbit.md`.
  Table `zephyr/microbit/`, start + asserts `zephyr/glue/boards/nrf52833.c`, reset reasons
  shared w/ the Dongle `glue/boards/nrf52_start.h`, conf + overlay
  `firmware/ready/boards/bbc_microbit_v2_nrf52833.*`, archives
  `cortex-m4f/app.cmake` (`smlm_zephyr_m4f_ready`). How large an arena is, on every Nordic board:
  design 30, "Arenas". Zephyr's file for the board
  leaves `ARM_MPU` off + names sensors' drivers: both set in ours. A pad that needs the chip's
  greater drive strength: `strong-gpios` of the overlay's `zephyr,user` (`glue/pins.c`). Host tests: ctest
  `zephyr_microbit` (table), `zephyr_ready_microbit` (in `make app-images`).
  Flash driver's lines of the stack bound: `stack_targets_flash_{nvmc,rram}.txt`, by chip.
  Traps from a Mac: the board starts again at each last closing of its port, so hold one opening to
  watch one start or a load mode that a stopped `smlm` leaves; OpenOCD now and then fails to erase
  ("Failed to erase reg"), run it again. The PDK's ready-made cases over OpenOCD, storms on its line, a
  Zephyr central that finds a board by its name: records:measurements/2026-12-31-the-console-of-a-microbit-and-a-peer@db83780.
* Bangle.js 2: `make zephyr-banglejs2 BUILD=DIR` (needs fetch-zephyr; one: `-smallest`, `-never_feeds`,
  `-feeds`, `-seed-NAME`, `-refused`) -> trial firmwares w/o the engine: `BUILD/zephyr/banglejs2_{smallest,never_feeds,feeds}.elf`.
  Packages for the watch's loader: `make zephyr-banglejs2-packages BUILD=DIR` (needs fetch-banglejs2 too; one:
  `-package-NAME`) -> `BUILD/zephyr/banglejs2_NAME.zip`, by `zephyr/banglejs2_package.rb` (runs both checks itself,
  makes one kind of package, reads it back; `stored_zip.rb`; test `test_banglejs2_package.rb` in `check-runner`,
  fuzz `fuzz_banglejs2_package.rb` in `make soak`);
  another file each run, since a signature is, so record its SHA-256 with a load. Never print or copy the key.
  Loaded only once the owner is asked, in the plan's order: J1.5b's cases on the Dongle come before the
  watch. Board of our
  own `zephyr/boards/banglejs2/` (`board_root` of `zephyr/module.yml`), nothing from Zephyr's file for
  another board; slow clock = `k32src` of its `&lfclk` (the Kconfig choice `K32SRC_*` is dead w/ the
  driver of v4.5.0 and falls back to the crystal w/o an error). First code of every start
  `glue/boards/banglejs2_start.c` (Zephyr's `soc_early_reset_hook`, selected by the board), the one
  feeder of the loader's watchdog `banglejs2_feed.c`, the start of the slow clock `banglejs2_clock.c`
  (nothing writes the clock's source; replaces nrfx's `nrfx_clock_lfclk_start`, whose file is compiled behind
  `banglejs2_clock_driver.h`, `-include`), all three in every firmware of the board; ctest
  `zephyr_banglejs2` over `host/fake_banglejs2.h`. Checks of each linked file + resolved devicetree:
  `zephyr/banglejs2_{code,tree}.rb`; a new trial firmware or the ready-made one runs both. Programs +
  seeds `zephyr/firmware/banglejs2/`.
  Ready-made firmware: `make zephyr-banglejs2-ready BUILD=DIR` -> `BUILD/zephyr/banglejs2_ready.elf`, held to both
  checks, its own services (`own_services.rb --without-digest`) + the stack bound; `-ready-refused` = its
  seeds (Zephyr's flash + watchdog drivers, a unit on the button's pad); `-linked-ready` = no check, for a package.
  Table `zephyr/banglejs2/` (names BTN, VIBRATE, BACKLIGHT, CHARGING, BATTERY, TEMPERATURE; ctest
  `zephyr_banglejs2_table`), devicetree + arena (what the link leaves: a RAM overflow = lower it)
  `firmware/ready/boards/banglejs2_nrf52840.*`, held to the table by `glue/boards/banglejs2_parts.c`; its own program
  `runtime/test/device_apps/banglejs2/buzz.sml`.
  Room: 232 KiB. It links `libsmlmicro_watch` + `libsmlm_watch_lines` (`cortex-m4f/app.cmake`)
  for `libsmlmicro` + `libsmlm_slot` + `libsmlm_run_lines`, its port archive built `-Oz`, over `firmware/bluetooth.conf`
  + `firmware/controller.conf` + `firmware/banglejs2.conf` in that order (`EXTRA_CONF_FILE`, behind a board's own `.conf`). Too large: sum
  `zephyr.map` by archive; a file grown by unwind tables (`.ARM.exidx`) = `CONFIG_ARCH_STACKWALK` on. `-Oz` keeps small
  functions apart that take a callback: each indirect call wants its line in `stack_targets_banglejs2.txt`.
  Rehearsal of its way back on an nRF52840 Dongle: `make zephyr-rehearsal BUILD=DIR` (one:
  `-hangs`, `-button`, `-flash`, `-clock`, each also `_seed`) -> `BUILD/zephyr/rehearsal_NAME.hex` for
  Nordic's Programmer = first stage at 0x1000 (stands for the maker's loader) + firmware at 0x2000
  over the same first code, feeder + clock start with the Dongle's pads (`SMLM_BANGLEJS2_REHEARSAL`);
  board `zephyr/boards/banglejs2_rehearsal/`, code `zephyr/firmware/banglejs2_rehearsal/`, file made
  only behind `zephyr/banglejs2_rehearsal.rb` (no use of the flash controller but two unused pages of
  the flash case: the Dongle's loader is its only way back). Run, by a person:
  `ruby tools/board/banglejs2_rehearsal.rb --firmware BUILD/zephyr --record FILE [--cases LIST]`; it
  says what to press + see; test beside it. A file's number at 0x1FFC is in each line of the firmware's. Zephyr's own Dongle board file writes the configuration
  memory (`board.c`): never use it for such a file.
  The watch's own ready-made firmware on the Dongle: `make zephyr-rehearsal-loads` (seeds `-loads_hangs`,
  `-loads_forgets`, `-loads_stays`, `-loads_late`) -> `BUILD/zephyr/rehearsal_loads.hex`: same engine archive, `.config` (held equal by `diff`) + range
  as `zephyr-banglejs2-ready`; `SMLM_BANGLEJS2_ON_DONGLE` moves the motor's pad alone; beside it
  `zephyr/firmware/banglejs2_dongle/`: `hand.c` holds the button by itself (8 s into the firmware's own
  program, 30 s into a loaded one), `measures.c` = `--wrap` over the controller's lateness checks, the read
  of the converter, the fault record; its `measured` lines go over the console, which `smlm` skips: read them
  from `smlm-bluetooth`'s output (a program of that name beside `smlm` that copies it to a file). It shares the watch's
  232 KiB, so nothing there may pull a library function in that the watch's firmware has not (`snprintk` = 3.8 KB). No USB: seen by
  Bluetooth only; back in Nordic's loader by itself after 8 starts w/o a loaded program (~9 min; first
  stage), so wait for it, never cut the power. A peer named `Bangle.js XXXX` nearby = a real watch: not ours to connect to.
  Ready-made firmware: glue = `CONFIG_SMLMICRO_SLOT_IN_RAM` (the board's) -> `glue/boards/banglejs2_ready.c`
  (slot + mark in the devicetree's `slot_ram`, `mark_ram`, outside the linked RAM; the feeder; a start by
  the mark alone; motor, random number) in place of `flash.c`, `slot.c`, `watchdog.c`; which program a
  start runs = `zephyr/ram_start.c`; the firmware's own = `app_image.h`; the hold of the button + buzzes =
  `zephyr/hand.c` (its pass IS the feed in a normal start); the console = `zephyr/radio_console.c`, two
  characteristics ahead of the program's in the radio driver's table (`zephyr/bluetooth.c`,
  `console_rows()`), the one that takes bytes in a load start alone; end of a link -> `ready.c`
  (`smlm_ready_link_ended`: drops what is unread) -> `smlm_loader_link_ended`. Tests: ctest
  `zephyr_banglejs2_ready` (glue, start), `zephyr_watch` = the whole firmware, one process a start
  (`host/test_watch.c`: a script for hand + computer over `radio_script.c`; w/ images: `host/test_ready.rb`,
  `make app-images`), `test_button_loader` + soak's `fuzz_button_loader` (a zero byte = a link's end).
* nRF52840 Dongle: `make zephyr-dongle BUILD=DIR` (needs fetch-zephyr,
  ARM_TOOLCHAIN) -> `BUILD/zephyr/dongle_blink.hex` (LD1) + `dongle_colors.hex`
  (LD2 fades; one: `zephyr-dongle-colors`), to load with Nordic's
  Programmer over the board's USB (press RESET first: LD2 pulses red); range
  checked before the file is put there by `tools/zephyr/hex_range.rb`. Code `zephyr/app.c` (one program, no
  console), table `zephyr/nrf52840dongle/`, project `zephyr/firmware/app/`
  (`flashes.c` = red flashes: 1 refused, 2 ended, 3 firmware failed). Its programs
  (`DONGLE_PROGRAMS`): `runtime/test/device_apps/dongle/`. Arena:
  `CONFIG_SMLMICRO_ARENA_BYTES`; heaps that are not stated share what is left of it.
  Host test `host/test_app.c` (ctest `zephyr_dongle`: table; with the images: in
  `make app-images`).
  Ready-made firmware (programs over its own USB; user page `docs/dongle.md`): `make
  zephyr-dongle-ready` -> `BUILD/zephyr/dongle_ready.hex`; loop + both modes
  `zephyr/ready.c`, its glue `smlm_zephyr_ready.h` = `glue/{slot,usb,watchdog}.c` +
  `glue/boards/nrf52840.c` (why the board started, the one restart); normal mode
  `zephyr/serve.c` (engine, radio, report), start decision + load mode `ready.c`, the only
  caller of the slot's writer (rule `zephyr_slot`); project
  `zephyr/firmware/ready/`; new indirect call on the engine thread ->
  `stack_targets_ready.txt`. Has the radio (`firmware/bluetooth.conf` + its `controller.conf` + `smlm_bluetooth_start()` in
  `smlm_ready_serve`, never in `load`).
  Same firmware on the nRF54L15-PDK: `make zephyr-nrf54l15-ready` ->
  `BUILD/zephyr/nrf54l15_ready.hex` (w/ the slot's empty header unit,
  `tools/zephyr/empty_slot.rb`), install: `probe-rs download --binary-format hex` + `probe-rs
  reset`; its glue `glue/uart.c` (`CONFIG_SMLMICRO_READY_UART`; ctest `zephyr_uart`),
  `glue/boards/nrf54l15.c`, chip figures `glue/chip_slot.h`, `stack_targets_ready_uart.txt`. Cases:
  `make board-nrf54l15-ready NRF54L15_CONFIG=` (`tools/board/nrf54l15_ready_suite.rb`, log
  `nrf54l15_ready.log`; one: `--cases`), among them `nrf54l15_ready_{busy,halted,asserts}` = firmwares
  that must come back in the load mode. Such firmwares for the three Nordic boards: `make
  zephyr-ready-fails`, one: `make zephyr-microbit_ready_busy`; ways:
  `firmware/ready/arm/seed_fails.c`. Traps: a conf file's `BT_CTLR_ASSERT_OVERHEAD_START=n` is
  ignored with a warning w/o `BT_CTLR_ADVANCED_FEATURES=y`; the J-Link gives a newly opened port bytes
  from before, so drop the first (`smlm`: `KEPT_MS`, `serial_board.c`), + loses some of the board's
  while probe-rs works, so judge a report by a later one or a line's check (tracker
  `debug_chip_loses_console_bytes`); the runner's
  `SerialConsole` has the port for itself (`TIOCEXCL`), so close it before starting `smlm`; `probe-rs verify` of the ELF fails on a good board,
  verify the `.hex`; `probe-rs reset --connect-under-reset` = the reset pin, exits 1
  and has reset; its watchdog runs on through a soft reset, into the next
  firmware: the board suites outlast it in a first run (`watchdog_ended?`); the runner by
  hand (`nrf54l15.rb`) says `watchdog_running` once and passes 8 s later. Host test `host/test_ready.c` (one process per start; w/
  its seeds: `host/test_ready.rb`, in `make app-images`); `glue/usb.c` over a fake class:
  `host/test_usb.c` (ctest `zephyr_usb`). Its loader w/o the button: port at 1200 baud
  (`stty -f /dev/cu.usbmodemNNNN 1200`) -> `smlm_zephyr_open_loader` in the board's
  glue. Trap: Nordic's loader
  compares its firmware's CRC at each start, so nothing in the file's range may
  ever be written; RESET = that loader, not a restart.
* The Zephyr port's cases on a Cortex-M4 without a board: `make -j5 zephyr-qemu`
  (`ZEPHYR_QEMU_CASES`; one build: `zephyr-qemu-clock`; suite
  `tools/board/zephyr_qemu_suite.rb`, logs `BUILD/zephyr-qemu/logs`). Its kernel
  ticks 32,768 times a second, as the Dongle's: a test must not take
  a millisecond for whole ticks (`smlm_zephyr_ticks_of`).
* Zephyr port (`runtime/ports/zephyr/`): `make zephyr-nrf54l15 BUILD=DIR`
  (needs fetch + fetch-zephyr, ARM_TOOLCHAIN) -> `BUILD/zephyr/zephyr_<case>.elf`
  (`ZEPHYR_CASES`; one: `zephyr-nrf54l15-app`; ~1 min each; a failed build leaves
  the older ELF; arena 64 KiB by default, 128 for `app`, no room for that beside a script); `make
  board-zephyr-nrf54l15` runs them all through `tools/board/
  zephyr_nrf54l15_suite.rb` (expectations + seeds there). Halves:
  `glue/` (Zephyr's GCC; the only files w/ Zephyr headers, `glue/boards/` the
  only w/ device headers: rules `zephyr`, `zephyr_device` of
  `chokepoint_check.rb`) and the rest (runtime's clang; `run.c` run format +
  fault record, `test_zephyr.c` cases, `archives.cmake` included by the
  nRF54L15's CMakeLists). Between them `smlm_zephyr.h`: no enum type there
  (1 byte for GCC, 4 for clang). Time + waiting = `glue/clock.c` (clock, alarm =
  one `k_timer` at an absolute tick, doorbell = `k_sem` of 1, idle = its take);
  engine side = `port.c` + `smlm_zephyr_port.h` (`smlm_zephyr_init`,
  `_init_scripted`, `_post` = post + ring, `_quiesce`, `_quiet`). On a host:
  test `zephyr_clock` = `glue/clock.c` over `host/fake_kernel.h`. Module = `zephyr/module.yml`, `Kconfig`,
  `CMakeLists.txt` (options it needs, refused by name). By architecture, one directory by
  Zephyr's name each (`arm`, `xtensa`), never a condition: `glue/ARCH/` (`core.cmake` = its own options +
  sources, `core.c` = float modes + the words of a fault, contract `glue/zephyr_core.h`),
  `firmware/ARCH/` (`core.c`, `registers.c`, seeds of its own; `firmware/test_core.h`); what a test has of its own
  for a core = `test_float_CORE.c`, `test_undefined_esp32s3.c`, by `SMLM_ZEPHYR_CORE` of the core's build. Application =
  `firmware/` (prj.conf, 192 KB overlay). Engine: `smlm_zephyr_main` on
  thread `smlmicro`, priority 14 of 15. New thread in the firmware -> its list
  in `test_zephyr.c`. Fault record: reason 2 = stack overrun (kernel's
  K_ERR_STACK_CHK_FAIL), then no frame. Tests to `arm-m/port_test.h`'s contract
  run over `port_test_zephyr.c`; what publishes in them = `firmware/source.c`
  (`test_source.h`: kernel timer's handler or a thread, mask, us clock). Trap:
  `cpsid i` on a Zephyr thread, then a kernel wait = corrupt scheduler; mask w/
  `irq_lock` (so `test_loop.c` is not run there, `test_wake.c` is). Seeds that
  replace a port function: `firmware/seed_<name>.c` defines `__wrap_<function>`,
  the link has `--wrap`. Ticks' lateness + sleep share, both nRF54L15 ports:
  `arm-m/test_tick.c`, images of `runtime/test/device_apps/ticks/tick.sml`
  (`nrf54l15_tick`, `zephyr_tick`); fails when ticks take over a period too long.
  Kernel tick there = 1 us (`firmware/boards/*.conf`); tests state times by
  `smlm_zephyr_ticks_of(US)`. Trap: at one cycle a tick no reading is free of an edge.
  Radio: a case `radio_<name>` = the same test in a firmware w/ `firmware/radio.conf` +
  `radio.c` (Zephyr's host + open controller; advertises "SML-M test", empty accept list ->
  answers nobody), run again until 10 s on air; `test_radio.c` waits for the first packet and
  fails when packets stop (`radio: packets`, `latest us` = the controller's interrupt from a
  packet's end to its own deadline check, `allows us` = that deadline, from its headers).
  Bluetooth needs the settings, `CONFIG_COMMON_LIBC_MALLOC_ARENA_SIZE` (2 KB is enough here).
  A missed deadline = fault reason 3 (kernel oops). Case that measures w/o the radio first:
  `SMLM_ZEPHYR_TEST_STARTS_RADIO`. Flash: firmware's range = `slot0_partition` of `firmware/boards/`'s
  overlay, `glue/flash.c` = the ranges are apart, `zephyr-nrf54l15-flash` = its seeds,
  `zephyr/slot_writer.rb ELF` = a ready-made firmware's one writer of flash (seed `zephyr-nrf54l15-writers`), rule
  `zephyr_flash` = no source of the port names the flash interface. Figures: `radio_stop`
  (stops, lengthening; limits at its top), `radio_masked`; `zephyr-nrf54l15-programs` also makes
  `radio_programs` (cycles before and beside the radio), `zephyr-nrf54l15-hours` an hour of sleeps
  with and without erratum 38's write. Trap: DWT's counter is lost in a sleep; start it again.
  Trap: `probe-rs reset` (and every probe-rs command that attaches) holds the core for tens of
  ms at its attach and again at its end, right behind the reset -> a radio that is on = the
  controller's oops, reason 3. Before the reset: the record of the firmware before, cut off, so
  the ready line begins with a newline. Behind it: the new firmware stands in the fault with no
  ready line (RESETREAS still 0x40), so a test firmware's radio goes on only at
  `smlm_zephyr_on_air`, never at boot; `on_air` fails when it was on already.
  Trap: a Zephyr firmware's `.build` = digest of its file's name, the same in every build of a
  case; tell two builds apart by the ELF's SHA-256.
  Floats: case `float` (`test_float.c`; pass = `arm-m/float_steps.c`; what
  disturbs = `firmware/source.c` + `registers.c`). Engine thread's stack:
  `thread_stack.rb` (rules of `arm-m/stack_bound.rb` over what `engine_thread`
  reaches; kernel's pointer calls -> `zephyr/stack_targets.txt`) writes
  `zephyr_<app|float|lights|pins>.elf.stack`; every port test says `stack: deepest`. What a core's code says (frames,
  calls, held addresses) = a reader per core, `CODES` in `thread_stack.rb`: `arm_code.rb` (over the
  functions of `arm-m/thumb_code.rb`), `xtensa_code.rb`; another core = one more class with `functions`,
  `recorded`, `frames`, `flows` (`StackBound::Flow`), `addresses` (`StackBound::Address`),
  `interrupted_bytes`, + its `Elf::Machine` in `stack_elf.rb`. A shared-file change that
  renames a target: `zephyr-nrf54l15-unnamed` is its seed. Cycles of the tuning programs:
  `make zephyr-nrf54l15-programs`, then the runner on `zephyr_programs.elf` and, for
  bare metal, `runtime/nrf54l15-programs/ports/nrf54l15/nrf54l15_programs_goto.elf`.
  nRF54L15 start: `glue/boards/nrf54l15_start.c` = Zephyr's `soc_reset_hook` (calls
  `SystemInit`), one more reset behind each soft one + lockup, mark in GPREGRET,
  another firmware's failure dropped from the record (the nRF52's record:
  `glue/boards/nrf52_start.h`, ctest `zephyr_nrf52_start`); ctest
  `zephyr_nrf54l15_start` (+ seeds) over `host/fake_nrf54l15_start.h`; board case `starts`
  (`firmware/starts.c` counts by `--wrap`; its "last life" is garbage right after a load;
  seed `starts_once`).
  Trap: a debugger's reset-and-halt sees two starts.
* nRF54L15 runner (`tools/board/nrf54l15.rb`, one run; `--config FILE
  --elf ELF --logs DIR [--deadline S]`, default 20 s from the reset):
  config = three lines `probe VID:PID:SERIAL`, `device <16 hex>` (FICR
  DEVICEID[0] then [1], read as `b32 0x00FFC304 2`; this PDK
  `d17205cdfd39d464`), `console /dev/NAME`; keep it outside the tree
  (Mac: `/Volumes/Optaine/smlmicro-scratch/n13/nrf54l15.conf`). Build id =
  `ELF.build` (CMake's `file(GENERATE)` beside each firmware). Flow:
  refusals (probe-rs >= 0.32.0, probe in `probe-rs list`, console exists,
  logs outside tree, ELF PT_LOADs in RRAM/RAM) -> `read` identity
  (mismatch/none = needs a hand, nothing programmed) -> open console ->
  `verify` (held image = no load) else `download --disable-double-buffering`
  + `verify` text (also after a failed download: the verify's text alone
  gives verified/failed/unknown) -> `reset` -> console only. `Opening` (console before
  start: reset line on the first ready of the build, start only on the
  first ready after the matching ack w/ `00000040` + watchdog 0) ->
  `RunFormat::Reader` after start; no result -> keeps capturing to the
  deadline so later ready lines show (watchdog's reset). Report = result /
  board showed (boot lines) / session (ready, refused, needs a hand;
  programming verified/failed/unknown; load attempted). Transcript
  (escaped) `DIR/<elf>-<UTC time, ns>.log`, never overwritten; one not
  written only warns. A console or tool failure from the load on =
  needs a hand, keeping programming + load attempted; a console that
  will not open = refused. A refused line before the reset line is an
  earlier boot's and ends nothing. probe-rs output read only by
  `ProbeRs` (`tools/board/probe_rs.rb`, exact line forms, bounded);
  subprocesses by `ToolRun.run` (`tools/board/tool_run.rb`: argv, stdin
  closed, deadline, TERM then KILL to the group, reaped; also when the
  caller is interrupted; raises `ToolRun::Unreaped` if KILL does not end
  it). Host cases
  `tools/board/test_nrf54l15.rb` (stand-in probe-rs + fake firmware on a
  fake clock; in `make check-runner`); fuzz `fuzz_nrf54l15.rb` (Opening +
  ProbeRs; `make soak`; findings `tools/board/fuzz/nrf54l15/`). Board
  cases `tools/board/nrf54l15_suite.rb` = `make board
  NRF54L15_CONFIG=FILE ARM_TOOLCHAIN=...` (BOARD_LOGS default
  `$(BUILD)/board`); lockup case `nrf54l15_lockup` (FAULTMASK + UDF)
  accepts a restart reporting `00000080` or an unended block
  (`interrupted`), and says which. The firmware's line cases run the
  runner over `BoardSuite::Replacing`, a console that damages one
  runner line (truncated, CRC-32 digit changed, damaged line + good one,
  stale bytes first; the reset line swapped for a start line on the
  watchdog firmware); seed `nrf54l15_seed_line_unchecked` must pass the
  wrong CRC-32 case's run. Checks take `(report, Context)` (earlier
  reports by case name, ELF, smlm, logs); a seed's check =
  `seed(check of the case it seeds)`. Cases needing runner bytes in the
  block (`dma`, `quiet` + its seed) run over `Answering`, which writes
  `ANSWER` once on the firmware's `out dma send` / `out quiet send`.
  Fault case: `fault pc` vs the ELF's address of global label
  `smlm_fault_undefined` (`ElfImage#address`), checks shared in
  `board_suite.rb` (`fault`, `frame_outside`, `stack_limit`); upper RAM: second run's `kept`
  must equal first run's `wrote`. Scripted cases: block's untagged lines
  hex-packed vs `smlm --schedule F --trace T` (smlm built by `make board`
  in `BUILD/runtime/board-host`), compared whole (init build id 0 in both:
  tracker `an547_script_build_id`); only from a block w/ a result. A report
  keeps every line up to the one that decided the reading (the rest: log
  only); its text prints the first `PRINTED_LINES` of a kind + how many
  more. Host
  cases of these checks: `tools/board/test_nrf54l15_suite.rb`
  (`make check-runner`).
* Board measurements (M-profile): shared `runtime/ports/arm-m/measure.h` =
  `measure.c` (cycle counter, windows, stack paint/mark, `window NAME TICKS
  CYCLES` / `figure NAME UNIT SAMPLES PER MIN MAX SUM` lines, hex) +
  `measure_loop.{h,c}` (figures `loop_<placement>`: `loop_rram`, `loop_ram`, `loop_itcm`, `loop_dtcm`; interpreter over the generated `smlm_loop.h` (`tools/gen/c_loop.rb`: program there, bytes by `COps.loop`) via
  `smlm_admit` / `smlm_process_start` / `smlm_interpret`: no image loads);
  pure check `measure_window.h` (host test `measure_window_*`,
  `arm-m/host_tests.cmake`). Port gives `measure_port.h` (CMSIS device
  header, cycles per tick, slack, stack limit, inline `now`) and, in its
  `test_figures.c`, `smlm_measure_edge/_write/_give_up`. Seeds =
  `SMLM_MEASURE_SEED_{COUNTER_PAUSED,CYCDISS,UNPAINTED}`. Suites:
  `tools/board/measurements.rb` (`measured(BOARD, NAMES)` wants exactly
  those records in order + prints them decimal; `loops(PLACEMENTS)`,
  `refused_window`, `refused`; host cases `test_measurements.rb`); new record
  -> add "KIND NAME" to the board suite's `COSTS`/`DISPATCH`. No window may
  hold a sleep.
* nRF54L15 measurements: `test_figures.c` (cases `costs`, `dispatch` x3
  strategies = `nrf54l15_dispatch_{switch,goto,tail}`), windows between
  GRTC edges. Seeds `nrf54l15_seed_{counter_paused,cycdiss,half_speed,unpainted}`.
  Port libs `smlm_nrf54l15_{goto,tail}` link `smlmicro_<strategy>`,
  stack-bounded w/ that archive's IR. A window may part from the clock by
  a tick + 50 ppm (`SMLM_MEASURE_DRIFT_PPM`; ~5 ppm seen between the two
  crystals).
* Alif HP measurements: `runtime/ports/alif-hp/test_figures.c` (cases
  `costs`, `dispatch` x3 strategies = `alif_hp_dispatch_{switch,goto,tail}`,
  port libs `smlm_alif_hp_{goto,tail}`), seeds
  `alif_hp_costs_seed_{counter_paused,half_rate}`. Clock ticks once a cycle
  from the same source: a window shows the counter ran, never the rate (that
  = case "clock rate"). `costs` wraps the port's timer handler by the
  linker's `--wrap`. Bytecode in ITCM = its bytes in the load image startup
  copied. PMU events: counter 0 + chained counter 1, one event a call;
  never reset or enable the PMU's cycle counter, it is the DWT's.
* Cycles of single rows and of the timers' tranche on a board, and from a due
  time to the waiter's first instruction: firmwares outside the tree, in place
  of the app test, over a copy of it (`--wrap` of `smlm_interpret` and
  `smlm_peers_serve_timer`):
  `records:measurements/2026-12-24-timers-on-boards/scripts@703d463`
  (`programs.rb`, `cmake.py`, `build.sh`, `run1.sh`, `table.rb`). Trap: the
  RP2040 keeps images in flash only from a file named `app_images.c`, or data in section `.images`.
  With goto and images in the slot: `records:measurements/2026-12-31-longest-load-and-steps-on-a-pico/scripts@7e309b8`,
  whose `steps_ready.c` steps any image in the app slot (`images.rb`). Trap: such a call gets the reader
  `smlm_unstopped`, else the interpreter takes its next turn from the engine, which traps.
* The slowest image to load (tables of messages, each constructor a box of the widest flat datatype):
  `runtime/test/longest_load.rb` writes it; `make board-rp2040-load RP2040_BOARD=pico RP2040_CONFIG=FILE`
  = three loads + the seed of a short watchdog period (`tools/board/rp2040_load_suite.rb`; also last in
  `make board-rp2040`). Its time: `timed-firmware.patch` there = the ready-made firmware that leaves it in the witness.
* Compiled programs on a board, cycles per step under each strategy:
  `make fetch` once, then `make measure-alif-hp ALIF_HP_CONFIG=FILE` or
  `make measure-nrf54l15 NRF54L15_CONFIG=FILE` or
  `make measure-rp2040 RP2040_CONFIG=FILE`, w/ `BUILD=... CC=...
  ARM_TOOLCHAIN=... DUNE=...` (`ROUNDS=5`, some 10 min; reports + tables
  to stdout). Legs: `image-tools` (smlmc, `bench_counter` = `bench_runner.c`
  over `smlmicro_counting`, adds "steps N", w/ `--starts` lists the code);
  `bench/images.rb` (images +
  `BUILD/programs/PORT/programs.c`, `#embed`, result + steps from the
  host's run, result = the benchmark's check value); target
  `{alif_hp,nrf54l15,rp2040}_programs` in `BUILD/runtime/PORT-programs` (PORT = `e8`, `nrf54l15`, `rp2`; CMake
  `SMLM_BENCH_PROGRAMS`, never set by a check): one ELF per strategy, all
  programs in it, stack-bounded; `tools/board/programs.rb --board` (rounds,
  strategies alternated), tables `program_figures.rb`. Firmware part
  `arm-m/measure_programs.{h,c}` (figures `PROGRAM_turn`, `PROGRAM_whole`, `PROGRAM_collections`, `PROGRAM_fuel`): the board gives `smlm_measure_event_*`
  (Alif: PMU; nRF54L15: the RRAM cache's counters; RP2040: the flash cache's), its cycle
  counter (`measure_dwt.{h,c}` = DWT; RP2040: SysTick carried on to 32 bits in its
  `test_figures.c`, so a call may not outlast 2^24 cycles: `SMLM_MEASURE_WHOLE`),
  `smlm_measure_between_calls` (RP2040: watchdog fed there),
  `smlm_measure_programs(PORT HEAP PROCESS)` (`arm-m/programs.cmake`) + a
  `programs` case in its `test_figures.c`; the board's suite gives `BOARD`, `STRATEGIES`, `EVENTS`,
  `plain_case`, `on_board`. Programs + counts = `ALIF_HP_PROGRAMS`,
  `NRF54L15_PROGRAMS`, `RP2040_PROGRAMS` (`NAME=COUNT`; only binary-trees collects; its fuel depends on the heap: a host figure to compare
  w/ needs `RUNNER_HEAP_WORDS` of the board's size). A program that does not
  return its word fails the run: `value fuel_spent` (hex), then `the program faulted: FAULT`, or
  `value returned` + `value expected` + `the program returned another value`, or `the program did
  not return: RESULT`; `heap_limit` = the board's heap is too small: the host's counter built w/
  that heap stops w/ the same fault after the same fuel. A run of
  other steps than the first's is refused. Trap: on the nRF54L15 figures
  move by some percent w/ the link's layout (code in RRAM behind a small
  cache): compare strategies over several layouts: an object holding one
  `.text.pad` section of flags `axR` and N zero bytes, linked first by
  `-DCMAKE_EXE_LINKER_FLAGS=pad.o` in a build dir of its own, one run each
  (`programs.rb --rounds 1`). Object memory's block:
  `runtime/test/object_block.h`, shared w/ `runner_start.c`.
* nRF54L15 recovery (by a person at the board, never the runner): when
  runs end "needs a hand: no device identifier read" after a power cycle
  (debug closed by an image) or the probe reaches no chip, with nothing
  in the PDK's debug-out connector: `probe-rs erase --allow-erase-all
  --chip nRF54L15 --probe 1366:1069:SERIAL` (the configured probe
  only; never the Alif's `1366:1020:SERIAL`). It destroys the whole
  RRAM (every firmware and anything stored there) and the UICR (any
  protection or configuration a firmware wrote); its exact scope on
  Engineering B is unverified. probe-rs's unlock reports success w/o
  erasing when the access port is open, so its exit status proves
  nothing: recovery counts only when the next run identifies the
  configured chip and verifies a load.
* Pinned external inputs: `make fetch BUILD=DIR` = only networked step;
  `tools/fetch/fetch.rb URL SHA256 DIR` (HTTPS only, <= 5 redirects, 256
  MiB cap, one 600 s deadline, no retry, gzip or xz; tar reads the hashed bytes from
  the open file; per-run temp dir `.fetch-*` beside DIR; unpacks w/o top
  dir into `BUILD/external/<name>-<sha256>`, refusing a DIR not named
  after the pin; existing dir = done). Pins (version + SHA-256) = Makefile
  variables (`PICO_SDK_VERSION`, `PICO_SDK_SHA256`), the build's one home;
  plan 2 table + design appendix C restate them as the dependency record
  (change all three together). `test_fetch.rb` (seeds: wrong hash, 6th
  redirect, redirect to HTTP, body past cap) runs before each fetch + in
  `check-rp2040`. Per BUILD dir: a fresh BUILD needs `make
  fetch` again, else `check-rp2040` (so `make gate`) refuses w/ the
  command to run. Add an input: variables + a fetch line + plan 2 row.
* One port, several chips (`runtime/ports/rp2/`): the toolchain file names the
  chip (`SMLM_CHIP`) + its core (`SMLM_CORE`). Port's files name neither; they ask
  * `chip.h` (pads, analog, PWM counters; no register: host tests compile a
    board's table with it), `chip_registers.h` (`SMLM_CHIP_TIMER`, `SMLM_CHIP_*_LINE`:
    what pico-sdk names differently per chip), `chip_start.h` (startup.c alone:
    arming, loader, clocks, lines of the vector table), `start_record.h` (reset
    reason; RP2040's witness), `chip.cmake` (memory map, `smlm_chip_image`):
    in `ports/rp2/<chip>/`, same names per chip;
  * `core.h` (interrupt lines, exceptions of the vector table, stack guard),
    `core.cmake` (float helpers + qualification, link check), `options.cmake`:
    in `ports/<core>/`.
  * names: `smlm_rp2_` / `SMLM_RP2_` = the port's, for what both chips build (a
    seed macro `SMLM_RP2_SEED_<SEED>` even where one chip alone has the seed, one
    composer); `rp2040` stays in what one chip alone builds (its directory, test
    firmwares, PWM + analog drivers, witness) and in targets naming the chip.
  RP2350 (`make check C=rp2350`, needs what `C=rp2040` does; build + QEMU, no board):
  * one map template `rp2350.ld.in`, two scripts of it: image in flash, or in SRAM
    (target property `SMLM_IN_SRAM`). `.stack` = region of its own, else lld joins it to
    the vector table in one segment and the SRAM file begins with zeros;
  * its firmwares: `rp2350/firmwares.cmake` (`rp2350_sram_CASE`, `CASE` = facts, nested, hang.., for a board whose flash
    stays unwritten, `rp2350_interstate75w_CASE` in flash with the panel dark from phase
    1); cases in `test_start.c`, fault record = `arm-m/fault.c`, written w/ interrupts
    masked (`smlm_core_serves_none` -> the console's write polls USB + feeds nothing, so
    the watchdog bounds a record that nobody takes); seeds that only the watchdog ends:
    `rp2350_sram_seed_early_fault`, `rp2350_sram_seed_no_counter`;
  * a ready-made firmware over another start (panel dark): `SMLM_READY_ENGINE` before
    `smlm_rp2_ready`. `SMLM_READY_PANEL` = the Interstate's table w/ `HUB75`; each feed of
    the watchdog = a look (`smlm_rp2350_panel_feeds`, by `smlm_chip_feeds`): test build
    `rp2350_ready_interstate75w_panel_test`;
    file: `make firmware-rp2350-panel-test`, never in a release (`rp2350_panel_lit_in_the_loader`);
  * panel of the Interstate 75 W: lines + the row that clears its latches = `rp2350/panel_lines.h`
    (startup sends it before the watchdog rule's decision, `SMLM_RP2350_PANEL`); block =
    `rp2350/hub75_block.[ch]` (PIO1, DMA channels 2 + 3; a list = 65 planes + a link that writes
    the reading channel's place); `rp2350_interstate75w_picture[_hang]` = `test_panel.c`, one
    fixed picture; runner's deadline >= 120 s; `rp2350_interstate75w_generators` = panel +
    color LED through the drivers, no engine; `rp2350_interstate75w_given_up` =
    `test_given_up.c`, engines given up while a show awaits its proof; `test_hub75_block.c` =
    the block's own code, and `clock.c` + the drivers, over two channels modeled on QEMU (its
    loops, a stop at every step, the port's quiesce), macros `hw_set_bits` redefined after
    pico-sdk's headers, static storage in the machine's SSRAM (`test_block.ld`); a board's
    panel = `SMLM_RP2350_OWN_PANEL` (`rp2350/panel.h`: + its handler + `smlm_rp2_panel_stop`
    for the quiesce), the block has `smlm_rp2_panel_rests` for quiet; defaults for none:
    `chip_start.h`, `startup.c`;
  * `image_definition.rb arm|riscv ELF` = our reading of the ROM's block; `test_chip.c` on
    `mps2-an505` = maps of both packages + order of the arming's writes, register macros
    redefined to a look at a stand-in in RAM;
  * a reset that the firmware makes: behind `smlm_chip_before_reset` (`chip_start.h`: interrupts
    masked, pads' blocks out of reset, panel dark, every other pad at rest), at two places of
    `startup.c` alone, the forced reset + the marked start's way into the loader; a third, or a
    name that resets the chip anywhere else in the port: `test_resets.rb` refuses it. Pads at each
    way in = `test_forced_reset.c` on `mps2-an505`; firmware that leaves them as they were:
    `SMLM_RP2_SEED_PADS_LEFT`. On the Pico 2 = `test_pad_left.c`, pairs of `rp2350_suite.rb --image
    sram`: `pad_{held,held_hang,isolated_hang}` leaves pad 26 high, `behind_*` right after it reads
    the pad in its start (`SMLM_RP2_LOOK_AT_PADS`), low w/ the ready-made firmware of the same
    cores in the flash. `rp2350_ready_seed_pads_left.elf` there instead = what a hang leaves: then
    `behind_pad_isolated_hang` must fail, high (the control: again after a change to the hook or
    the start); write the ready-made one back. The reset uses no stack, a fault may have none left: `reset_stackless` of
    `firmware_check.rb`;
  * traps: ROM's reboot uses a coprocessor -> CPACR untouched until the start's decision;
    include `pico.h` before pico-sdk's `platform_defs.h`, else the package reads as the larger;
    a call of an absent weak function links as `bl` to the next instruction (the stack
    bound takes it as nothing); USB product 0x0009, loader 0x000f;
  * RISC-V mode: `make check C=rp2350-riscv` (same + `make fetch-riscv32`; in the
    make that fetches: `make fetch-riscv32 riscv32 rp2350-riscv`, since a `check-` target looks for
    the source as make starts and says "not run" with exit 0), files `make
    firmware-rp2350-riscv`; `rp2350/toolchain_riscv.cmake`, core = `hazard3/core.h` (controller:
    lines by windows of 16, priorities turned over, core serves the highest number first) +
    `hazard3/trap.S` (reset = the image's first bytes, in `.vectors`; until phase 3 every trap forces
    the reset; table of traps + interrupts' entry in SRAM; lines' handlers = `smlm_rp2_vectors`, in
    `.rodata`). Same cases as the Arm cores' but for the faults (`hazard3/fault_cases.c`, record
    `fault.c`, on the main stack from its top; an overrun's firmware has no bound, its `_stack`
    test wants the refusal), no `picture`/`generators`, nothing on QEMU (no machine w/ this
    controller). What differs by core: `core.h`, or `#ifdef __riscv` in a test. An absent weak
    function links as a call to itself: test its address first. C-library headers for pico-sdk =
    the Arm toolchain's (`SMLM_C_HEADERS`);
    guard = `hazard3/guard.h`; a region's address read back: compare w/ `smlm_hazard3_region_is`,
    never `==` (chip of revision A2 gives the two low bits as 0 while on, QEMU + datasheet as 1);
    seeds `SMLM_HAZARD3_SEED_GUARD_ELSEWHERE`/`_HALF`, on QEMU `test_guard.c`;
  * file: `firmware_file.rb --chip rp2350[-riscv]`, or `picotool uf2 convert X.elf X.uf2 --family
    rp2350-arm-s` (`rp2350-riscv`); then `rp2350_installation.rb` before an A2 board's flash is written.
  A board's file names its chip: `SMLM_RP2_BOARD_ON(RP2040);`, refused on another
  (`rp2040_other_chip_refused`). A move of code between them: `static inline` in the
  header, functions in the old order -> same bytes; compare loaded bytes
  (`llvm-objcopy -O binary`) of every ELF against the base's, never `cmp` of ELFs
  (debug info has lines + paths). A moved toolchain file: delete `DIR/runtime/<port>`,
  CMake keeps the old path.
* RP2350 by hand, from SRAM: `picotool load -x X.elf`, nothing goes to flash when every
  load address is SRAM's. Traps: watchdog armed before anything that could hang, else a
  hang needs a hand; switching a hub's port may not cut a board's power; the converter's reset
  waits for its clock; on Hazard3 the ROM's table holds jumps, so its lookup is
  0x7dfa, not 0x7df8; an image w/o a stated heap wants 100 KB of the engine's memory;
  no console: `picotool info -d` shows the reboot's second parameter.
* RP2040 firmware (`runtime/ports/rp2/`, in `check-rp2040`, build only):
  `startup.c` (3 phases: flash-resident watchdog rule + crystal, copy to
  SRAM, then SDK clocks/PLL + MPU guard), `rp2040.ld` (stage 2, vectors,
  `.boot` in flash; stack at SRAM start; `.witness` = `chip_start.h`'s
  `smlm_rp2040_witness` at 0x20040000), `test_seeds.c` (one ELF per
  `SMLM_RP2040_CASE_<name>`; probes `clocks`, `flash_probe`), pico-sdk
  `clocks.c` + `pll.c` compiled from the fetched tree. Seed startups =
  port-library variants `smlm_rp2_<seed>` (`SMLM_RP2_SEED_<SEED>`:
  `early_hang`, `guard_off`, `boot_call`). Link check `firmware_check.rb`
  per ELF but those of `smlm_rp2_ready_for_check` (`no_flash_routine`, `boot_calls`) + the shared stack bound
  (`smlm_rp2_bound`, over arm-m/stack_bound.cmake; `<firmware>.stack`;
  w/ a second argument = a test that wants that refusal); refused firmware
  + expected finding listed in CMakeLists.txt; `rp2040_overrun`,
  `rp2040_overrun_above`, `rp2040_flash_probe` are refused yet run on the
  board. Armv6-M in the bound: 36-byte exception frame, `add pc, rN` = a
  switch, `bl` into its own function = a long jump, thunks followed by the
  address they pop.
* Erase + write of the RP2040's two kept ranges (store, rows; a caller names one + a unit's number): `runtime/ports/rp2/flash.{h,c}` over the chip's
  `rp2040/flash_block.h` (ROM routines, stage 2 from a copy); host tests `rp2_flash_range*`
  (`test_flash_range.c` over `flash_model.{h,c}`, flash = memory); board firmwares `rp2040_flash`,
  `rp2040_flash_rows` (`test_flash.c`, one range each). A firmware links them only w/ CMake property `SMLM_WRITES_FLASH`
  (`smlm_rp2_writes_flash`), else link check says `no_flash_routine`; w/ it `flash_span` wants the
  span + all it calls in SRAM. Ranges = `store_range`, `rows_range` in `spec/slot`.
* Rows' range through the loader: `tools/smlm/picotool.c` `picotool_read_rows` / `picotool_erase_rows`,
  both over `rows_range`, the one place w/ its addresses (seed `rows_beyond`). On a board: `make
  board-rp2040-rows RP2040_CONFIG=F BOARD_LOGS=DIR` = `tools/board/rp2040_rows.rb` (runs each of two
  test firmwares, then reads + erases w/ the commands of `tools/smlm/test/rows_board.c`, and holds the
  slot, the keys' units + what the firmware leaves alone of the store's range to what they were); host test `rows_board_check`.
* Kept values on a Pico: `runtime/ports/rp2/keep.{h,c}` carries out what `store_range.h` names;
  `ready.c` runs the engine through its `smlm_rp2_keep_run`, if built w/ `SMLM_READY_KEEPS` (the Pico's
  firmware; `smlm_rp2_may_keep` links it all). Its room, over 1 KB = `smlm_rp2_kept`, a pointer: `keep_arena.c` takes it
  from the arena for an image w/ a kept value (null for any other). Host test `rp2_keep` (`test_keep.c`), board firmware
  `rp2040_keep` (`test_keep_board.c`: nothing wired, overwrites the range, 20 s, says spans + stack).
  Rows beside values: `keep_rows.{h,c}` (`smlm_rp2_keep_rows_begin` / `_next` / `_run`) in `keep.h`'s place, each
  op on its writer's range; host test `rp2_keep_rows`, board firmware `rp2040_rows` (`test_rows_board.c`: fills
  the rows' range; `board-rp2040-rows` reads it back + judges it). No ready-made firmware has it yet.
  A driver's bound that a handler settles counts no time of a span: take `smlm_rp2_served_us` +
  `smlm_rp2_alarm_for` (`unit_turn.h`) for it, never `smlm_rp2_now_us`.
* An image unreadable between runs: engine suites `test_*_over_span` (`runtime/test/over_span.c`:
  the engine's functions that may look at an image, each w/ mprotect around it; another that comes to
  read one is added there + to `smlm_engine_own`, and no host may call it in an operation).
* Power cut in an operation on a Pico's flash: `runtime/ports/rp2/cut/` (README = wiring, risks,
  what a count means): `cut_pico.c` (RP2040, in flash, serial line only), `cut_board.c` (Pico 2, in
  SRAM, USB + line), hardware in `pico_block.h` / `board_block.h`. Host side `tools/board/cut_power.rb`
  (rig + run), `cut_plan.rb` (which op, when), `cut_account.rb` (rules); test `test_cut_power.rb`
  (`check-runner`). `rp2_cut_rig` in the host suite = that program over both firmwares as they are,
  on a played supply + flash (`test_rig.{c,rb}`). Run: `make cut-pico RP2040_CONFIG=F CUTTER_CONFIG=F
  CUTS=N BOARD_LOGS=DIR`, both configs w/ a `place` line; log = JSON lines; `CUT_FLAGS=--planted` =
  seed firmware, must end in `BREACH confined`; exit 2 = rig trouble or too few cuts half done. `uhubctl` cuts no
  power at the owner's hub.
* RP2040 engine (`runtime/ports/rp2/`): `clock.c` (raw 64-bit timer; the
  engine's alarm; `init`/`init_scripted`/`quiesce`/`quiet`/`post`),
  `idle.c` (doorbell, idle; feeds the watchdog, sleeps <= 1 s), `timer.h`
  (alarm 0 engine, 1 wake, 2 test device; arm/off/reached = the one way to
  an alarm: arming pends the IRQ itself for a passed time, the handler
  compares the whole count), `cortex-m0plus/shared_words.c` (`__atomic_{load,store,
  exchange}_4`; a test needing another atomic: write it as load + store).
  Library `smlm_rp2_engine`, seeds `passed_unseen`, `lap_unseen`,
  `sleep_unbounded` (ends in BOOTSEL w/o a result), `exchange_unmasked`. Link: images +
  schedules (`.images`, app_images.c) and the code that no engine run and no
  interrupt reaches, but by USB's seldom answers (list derived by the build), stay in flash; arena = SRAM left after
  `.bss`, floor `SMLM_ARENA_BYTES` (128 KiB; ready-made 163; scripted 32: the mode holds 64
  KB of records). Trap: the boot ROM leaves IRQs 6, 15, 16 pending, so
  "quiet" reads enabled lines + the alarms', never all of ISPR. Firmware:
  `rp2040_{loop,post,app}` (arm-m tests over `port_test_rp2.c`),
  `rp2040_clock` (+ a 20 s idle), `rp2040_script_*`, seeds
  `rp2040_seed_*`, `rp2040_app_seed_*`. The watchdog is fed by the idle, by
  console writes and `smlm_rp2_feed()` (a test loop's pass), never by
  `smlm_run`: one grant of > 8 s resets.
* RP2040 USB console (`runtime/ports/rp2/console.c`; frame of a run
  `run.c`; firmware `rp2040_console` from `test_console.c`): TinyUSB from
  `make fetch` (`SMLM_TINYUSB`), config `sdk/tusb_config.h`; all interfaces
  behind the port's one class driver. Host's control requests bounded
  in `control.h` (host test `rp2_control_*` in `check-runtime`), applied
  in `__wrap_dcd_event_handler`: TinyUSB copies by the packet's length and
  ignores a request's direction, so a new request w/ data from the host is
  admitted there first. Its
  work runs in the USB handler; thread mode enters TinyUSB only w/ that IRQ
  masked (`irq_set_enabled`), so add calls only in `console.c`. BOOTSEL
  request = forced watchdog reset (the mark rule does the rest). Calls
  through a pointer: `arm-m/stack_targets.txt`. Linker script takes no orphan section. On
  the host: `ioreg -r -c IOUSBHostDevice -n SML-M -l`
  -> `IOCalloutDevice`; ready line comes when the console is opened; leave
  w/ `picotool reboot -u -f`.
* What runs from flash on the RP2040 is derived, never declared:
  `arm-m/once_code.rb` (`smlm_once_code`, in stack_bound.cmake) reads
  `rp2040_ready_in_ram.elf` + its map and writes
  `ports/rp2/once/ready/once_{code,constants}.ld` in the build dir, which `rp2040.ld`
  includes in `.load`, `.load_constants`: the functions of our archives and of the
  firmware's own objects (`ready.c`) that neither
  `smlm_run`, the idle nor a handler reaches (but `smlm_trace_*`: `SPARED`), and the
  constants no running code holds the address of (what a board's table alone holds, as a kind's `calls`, `scopes`, `ends`,
  too: `--constants .load_constants`). A board's table (`board_*.c`) lies in flash by
  name in `rp2040.ld` (`devices`, `units`, their literals): keep those names in a new one. New running code needs nothing.
  `running_from_flash` of the stack bound (w/ the call path) = a firmware runs
  what the ready-made one does not: add that function to
  `smlm_rp2_running` (roots of the list; must be linked in the ready-made
  one); `once_in_ram` (tests
  `once_code_rp2040_*`) = the list missed a function. Arena of a firmware:
  `llvm-nm X.elf | grep arena_`. Code between
  two runs (`pass` of ready.c, the report) may lie in flash; code between two polls
  may not. `SELDOM smlm_rp2_usb:...` (`smlm_rp2_usb_asked`, rp2/CMakeLists.txt) = what TinyUSB does only as a
  host sets the device up or opens the console, + what only that reaches: in flash too, though a
  handler enters it; on any other way it is running code. "function X is not linked" from
  once_code.rb = TinyUSB or the compiler has it no more: find what took its place. Runtime = profile of goto (`make runtime-profile` first), `-Os` but
  interp.c. "leave the arena less than its floor" at link: running code grew;
  `SMLM_ARENA_BYTES` in `smlm_rp2_ready`. Its stack = `SMLM_CHIP_READY_STACK`
  (`CHIP/chip.cmake`), = the greatest bound of the ready-made firmwares + their
  variants (`X.stack`), so a deeper frame = `stack_below_bound`: look first for
  frames that no moment needs together, then raise it. RP2350: a list for each ready-made
  firmware (`smlm_rp2350_ready`: `rp2350_NAME_in_ram.elf` -> `once/NAME/`, property
  `SMLM_ONCE_LIST`), as its boards have different drivers; every other firmware takes
  `SMLM_CHIP_ONCE_LIST`. The stack bound counts one handler of each priority; a line
  left out of `priorities.c` has the engine alarm's, and the bound may not show it.
  A seed that must go deeper (`smlm_rp2_ready_overfull`) gets as its stack the bound of its
  unseeded twin, `CHIP_ready_unseeded.stack`, never `SMLM_CHIP_READY_STACK`.
* The RP2040's ready-made firmwares copy only their program's drivers (`rp2/drivers.h`: one row at
  the arena's end, `.drivers` in `rp2040.ld`). What lies in which kind's part is derived
  (`rp2/driver_code.rb`) for each board from links `rp2040_BOARD_to_KIND` (`BOARD` = `ready`,
  `ready_pico`, `ready_feather_dvi`), each with one kind more -> `once/BOARD_row/driver_code.ld`,
  `driver_kinds.ld`. A new kind: rows in `rp2/board_without.c` + its name in `smlm_rp2040_row`,
  small and common ones first; left out, its code just stays in SRAM. Another RP2040 board: a call
  of `smlm_rp2_ready_taking_drivers` w/ that row; an RP2350 one: the `.drivers` section and the kinds'
  table in `rp2350.ld.in` too, for its RISC-V cores `.drivers` in `CODE`, and first the weak
  `smlm_rp2_panel_*` called by a pointer or the panel left out of `ROW` (`reaches_row` says so). Per-kind bytes left: `rp2040_BOARD.elf.memory`.
* Where a ready-made firmware's RAM goes: `runtime/ports/readymade/memory_figures.rb`, a build
  step (`smlm_memory_figures`, `memory_figures.cmake`; Zephyr boards: `memory_figures` in the
  Makefile) that prints + writes `<fw>.elf.memory`: bytes outside the arena, by kind; the
  engine's tables; what is left to a program. The last two = the firmware's own
  `smlm_ready_config` run on QEMU's `mps3-an547` (`start_figures.c`, linked to the ELF's
  symbols; any Arm board's ELF loads there, <= 512 KB of flash, <= 512 KB of SRAM in use).
  `driver_data: X.c keeps N bytes` / `unlisted_data` = a source's static data changed, or is
  new; `unplaced` = RAM for data that no source of the map has (an aligned section's gap, room
  made in a linker script). A room for one device belongs in the program's arena; else edit the line in
  `ports/rp2/CHIP/driver_data.txt` or `ports/zephyr/driver_data/BOARD.txt`. A kind left
  out: `rp2040_ready_without_KIND` (`rp2/board_without.c`; a new kind: its rows there + its
  name in `smlm_rp2_figures_without`; a constant of a `board_*.c` that its driver reads: a line
  `board_*.c:NAME` of its kind). The Pico 2 alike: `rp2350_ready_without_KIND`. Seeds
  `{rp2040,rp2350}_ready_seed_static_room`. By hand:
  `ninja rp2040_ready_memory`. The code column is not held. `above its floor` = how much the
  firmware may still grow before "leave the arena less than its floor".
* KB2040 runner (`tools/board/rp2040.rb`, one run; macOS): `make board
  RP2040_CONFIG=FILE BUILD=DIR ...` = `check-rp2040`, then
  `rp2040_suite.rb` (some 6 min; stops at a board that needs a
  hand). FILE: one line `picotool /usr/local/bin/picotool`. By hand:
  `ruby tools/board/rp2040.rb --config FILE --elf
  DIR/runtime/rp2040/ports/rp2/rp2040_X.elf --logs DIR [--deadline S]`.
  Exactly one device w/ USB vendor 0x2e8a may be attached (a Pico debug
  probe counts too), unless FILE has a line `place 0-1.1.2` (USB place as `smlm` prints it):
  then the board = what hangs there, `picotool` gets `--bus`/`--address`, others may be attached
  and are left alone (the suites' `smlm` gets it as `--board`); runs hold `BoardLocks`' `board-PLACE`, `smlm`'s lock too, and are for that place alone from then on. Back = BOOTSEL under another `sessionID` of `ioreg`: a
  fault returns before the host drops the device. Readers of
  `ioreg`/`picotool`/witness: `rp2040_host.rb`; fuzz target
  `fuzz_rp2040.rb`; host tests `test_rp2040.rb` (one stand-in for USB list +
  picotool + console), `test_rp2040_suite.rb`. Witness (0x20040000, 10 LE
  words, `Rp2040Host::FIELDS`) = what a firmware w/o console leaves; clear w/
  `picotool load -o`, read w/ `picotool save -r 0x20040000 0x20040028 F`.
  New case: firmware in the port's CMakeLists.txt + a line in `CASES`.
  What an app built to the default memory reserves + the time of its load:
  `rp2040_default_memory.elf` (`arm-m/test_default_memory.c`, also
  `qemu_an547_default_memory`); it needs the figure in `spec/budget` lowered when a
  record of the runtime grows past the smallest arena.
  A shared test's loop that works for long calls `smlm_port_test_pass()`
  before each piece: the RP2040 feeds its watchdog there, never inside a run.
  Boot ROM version: `picotool save -r 0x0 0x20 rom.bin`, byte 0x13 (owner's
  board: 3 = B2; source pinned at pico-bootrom-rp2040 tag b2).
* RP2350 on a board: same runner; chip + cores by the ELF's own word (`rp2_chips.rb`: machine +
  the block at the image's front). Cases of the start, both modes:
  `ruby tools/board/rp2350_suite.rb --config FILE --firmware
  DIR/runtime/rp2350[-riscv]/ports/rp2 --logs DIR --image sram|interstate75w [--only facts]`;
  the files say which mode's cases run, a file of the other mode is refused. `sram` writes no
  flash; a file in flash is refused unless FILE has the lines `place ...` + `flash write` (never for
  a Pico 2 whose flash stays as it is; the place is a socket: another board in it = that board's
  flash written). A Pico 2 w/ a firmware for its other cores in the flash does not come back to
  its loader: put `rp2350_ready_pico2.elf` of the same build there (empty flash: untried). Host tests `test_rp2350_suite.rb`. New case: `rp2350/firmwares.cmake`
  + a line in `CASES`.
* RP2040 stage 2 (in `check-rp2040`): pico-sdk's
  `boot_stage2/compile_time_choice.S` (board header picks W25Q080)
  assembled by CC, linked by the SDK's `boot_stage2.ld` (refuses > 252
  bytes), `llvm-objcopy` beside CC -> `stage2_code.bin`;
  `runtime/ports/rp2/rp2040/stage2.rb` pads + appends CRC-32/MPEG-2 ->
  `stage2_block.bin` (build output). SDK headers want two CMake-generated
  files: `pico/config_autogen.h` = chip's `rp2040/sdk/` (board header),
  `pico/version.h` = `configure_file` of SDK's `version.h.in` w/ the
  version read (as data) from the fetched tree's `pico_sdk_version.cmake`. Test `stage2` (`test_stage2.rb BLOCK`): CRC check
  value, fixture `stage2_w25q080.hex` reproduced, seeded bit flips, built
  block == fixture byte for byte. Fixture = `.boot2` of Raspberry Pi's
  debugprobe v2.3.1 `debugprobe_on_pico.elf` (provenance + BSD-3 text in
  its header); a pin change that alters the stage 2 -> new fixture from a
  pico-sdk-built release of that version, never from our own output.
* RT: `make check C=runtime BUILD=DIR` = builds `plain` (RelWithDebInfo
  + link check) + `sanitize` (ASan + UBSan, strict options set in
  `runtime/test/CMakeLists.txt`) under `DIR/runtime/`; one build: `make
  check-runtime-plain`; one case: `DIR/runtime/plain/test/test_judge
  CASE`; other compiler: `CC=` a clang >= 20 on a fresh build dir (C23,
  clang only: configure refuses gcc, upstream clang < 20 + any clang
  failing `runtime/cmake/c23_probe.c`; c-style.md "Language and
  compiler"); generated
  headers `DIR/runtime/<build>/gen/c/`.
* Board run format (every board's console lines): `spec/run` = one
  source (tags, fields + forms, CRC-32 params, bounds, reader's reasons
  + ranks). C: `smlm_run.h` via `gen.rb c` (`smlm_tables`); CRC-32 +
  runner-line reader port-neutral in `runtime/src/run_line.c`
  (`smlm_run_lines`, freestanding; `smlm_run_take` over exactly
  `SMLM_RUN_RUNNER_LINE_BYTES`; host test `test_run_line`, libFuzzer
  `fuzz_run_line` in `make soak`, findings `runtime/test/fuzz/run_line/`);
  the line writer too, `runtime/src/run_write.c` (`smlm_run_make_<kind>`
  fills an `smlm_run_text_t`; the port sends it; a line missing a field
  of its kind is refused, so a field the spec gains fails `test_run_line`
  until the writer gives it). Ready line ends w/ the load token; boards
  whose runner loads none write `SMLM_RUN_TOKEN_PLACEHOLDER`
  (Ruby `RunFormat::TOKEN_PLACEHOLDER`). Ruby: `tools/board/run_format.rb` loads
  the checked model at require (no generated Ruby): `parse`, `line`,
  `block`, `Reader` (`feed`/`finish` -> `Reading`; bounded: one line,
  block + run bytes; first reason by rank decides). Board text ->
  `TargetText` (`tools/board/target_text.rb`), shown only via
  `escaped`. Vectors = spec cases as bytes (`run_vectors.rb`, line
  lengths checked vs model `arrived`). `make check-runner` = reader
  tests + fuzz promises over seeds + committed findings
  (`tools/board/fuzz/run_format/`). New line kind/field: edit
  `spec/run/run.dl` + a case; Ruby follows; a new form needs a
  matcher in `RunFormat::FORMS` (load fails otherwise).
* Values kept without power: `spec/store/store.dl`, read over
  `spec/slot/slot.dl` (the range) = one source (snapshot bytes, key
  derivation, bounds, erases + pace). C `smlm_store.h` (`SMLM_STORE_*`,
  `smlm_store_put_head`, `_get_entry`), OCaml `Store`. Its relations share
  one name space w/ slot.dl: a clash = "declared twice" at load. A chip's
  range: its row in `spec/slot` `store_range` + its erases in `unit_erases`.
  One snapshot as bytes: `spec/store/cases/example.dl`. What a slot shares w/ a
  page of rows (256 bytes, fill, check, widths, offsets from the order of fields)
  = `spec/store/kept_page.dl`, loaded below both. C: `runtime/src/kept_page.{h,c}` (library
  `smlm_kept_page`: erased, whole, seal) under both; the tests' own check `test/kept_bytes.c`.
* Log of rows: `spec/rows/rows.dl` over the same two files (head + rows page,
  names, `page_rows` by columns, due). C `smlm_rows.h` (`SMLM_ROWS_*`), OCaml
  `Rows`. Pages as bytes for a reader + a writer: `spec/rows/cases/heads.dl`,
  `rows.dl`. Range (derived: store's end to the Bluetooth keys) + what may be
  asked of the loader there (`rows_request`) + report line `rows`: `spec/slot`.
* Store, the kinds: `basis/kinds/store.toml` (`Store.number`, `Store.bytes`; the Basis's own, `basis/store.sml`
  over them); the entries `STORE` of any board =
  `runtime/ports/store/store_devices.{h,c}` (`smlm_store_devices_t`, one a board;
  `SMLM_STORE_NUMBER_ENTRY` + `SMLM_STORE_BYTES_ENTRY` = their rows, one unit; a port: `_open` before
  `smlm_start`, `_next` + `smlm_store_ended` until the state leaves READING, then `_next` w/ the time before each `smlm_run`), its unit's check
  `store_check.{h,c}`. Tests `test_store_devices` (hand-assembled images, seeds
  `_seed_without_RULE`, `_first_bytes`, `_in_place`, `_key_claimed`; values by key; edits of a line; counts). The desk (`posix/board_desk.c`) has it with no memory
  behind it: nothing is kept on the computer. 12 devices a process (`greatest_needs`), so 17 numbers
  need two processes.
* Store, runtime (library `smlm_store`, freestanding, no effect): `runtime/src/store.c` = one snapshot
  (`smlm_store_read` judges, `smlm_store_hand` = a value's entry, `smlm_store_set`,
  `smlm_store_make` = a save's sequence; the host's file uses these alone);
  `runtime/src/store_range.c` = a board's range (`smlm_store_begin`, then loop: `smlm_store_next`
  names an operation, `range_op.h`, the port does it, `smlm_store_ended` tells how; the loop sleeps
  until `smlm_store_wake`); `runtime/src/store_times.c` = when a save begins (rest, latest,
  allowance; pace 0 = writes not counted, for the host's file). A port answers
  a write as succeeded only once it has read back as written. Tests: `test_store` (bytes, slots of
  `cases/slots.dl` by `tools/gen/store_vectors.rb`, counts over a range of a board's size),
  `test_store_times` (logical time, over `test/store_board.c`),
  `test_store_cut` (every order of events of `Store.tla` over `Memory.tla`'s memory,
  `test/range_memory.c`, a range of 2 or 3 units of 2 slots by `SMLM_TEST_RANGE_UNITS`, `_SLOTS`; a failure prints the
  property's name in the model + the events), seeds `SMLM_STORE_SEED_*` = the model's faults; fuzz `fuzz_store`.
  Reader (library `smlm_rows`, freestanding, no effect): `runtime/src/rows.c`. Units in use of a
  copy or of flash in place = `smlm_rows_units_used`; the
  fetch, over a copy = `smlm_rows_walk`, loop `smlm_rows_next_table`, in it `smlm_rows_next_row`
  (start counted per table, time, rows missing before it), + `smlm_rows_passed_over`. A page alone:
  `smlm_kept_page_is_whole`, `smlm_rows_read_head`, `smlm_rows_read_rows`. Writer (same library):
  `runtime/src/rows_log.c`, in the store's shape: `smlm_rows_log_begin`, then loop `smlm_rows_log_next`
  (the start's reads from the range's end, then erase, head, page when due) / `_ended` / `_wake`;
  `smlm_rows_log_add` = a row, answers taken / waiting / full / failed. Tests: `test_rows` (pages of
  `spec/rows/cases` by `tools/gen/rows_vectors.rb`, ranges by `test/rows_bytes.h`), `test_rows_pass`
  (what a start's pass reads), `test_rows_log` (logical time, a Pico's range), `test_rows_cut` (every
  order of events of `Rows.tla`, as `test_store_cut`), seeds `SMLM_ROWS_SEED_*`; fuzz `fuzz_rows`, findings `runtime/test/fuzz/rows/`.
* Store + log of rows in one loop (library `smlm_range_turn`): `runtime/src/range_turn.c`, same shape:
  `smlm_range_turn_next` (in turn while both are due, one out at a time; answer = `owner`, whose range, + `op`) /
  `_ended` / `_wake` (the earlier). Only one of the two in the firmware: call `smlm_store_*` or
  `smlm_rows_log_*` themselves. Tests: `test_range_turn` (logical time, each operation at the sheet's
  longest; order as a string, `E W` store, `e w` rows), seeds `SMLM_RANGE_SEED_*`.
* App slot (ready-made firmware + `smlm`): `spec/slot` = one source
  (header, place + capacity per chip, identity line + its flash place,
  report lines + their order). C: `smlm_slot.h` via `gen.rb c`:
  `SMLM_SLOT_RP2040_*` addresses, `smlm_slot_put_header` = the header's
  one writer. Readers, library `smlm_slot` (freestanding):
  `runtime/src/slot_header.c` (`smlm_slot_read_header` over the whole
  erase unit -> none/foreign/present), `runtime/src/slot_report.c`
  (`smlm_slot_reader_take`, a byte at a time -> whole report;
  `smlm_slot_read_identity`, flash bytes). Host test `test_slot` +
  `test_slot_seed_*`; fuzz target `fuzz_slot` (first byte picks the
  reader), findings `runtime/test/fuzz/slot/`. New line kind/field: edit
  `spec/slot/slot.dl` (`line_kind`, `field_of`, `follow`), then
  `state_line()` in the reader and the writer in `fuzz_slot.c`; a change
  of place, capacity, header or of a line both sides must know raises `format` (tests
  spell the identity line's number out). No member named `count` in a table: its macro is
  the enum's size (`gen.rb` refuses). ESP32-S3: slot's place =
  the chip's (`chip`, `mapped_flash`), flash's size + mode = its board's row, `esp32s3_board`, found by
  the identity line's name (a new board = a row there; the emulated one has the first). Flash range of
  kept values behind the slot: `store_range` (no generated table has it). The Bangle.js 2's slot in
  RAM, its starts, the button's hold + its console's Bluetooth identifiers: `spec/slot/ram.dl` +
  `console_service.dl` (kept from images by `spec/bluetooth/console.dl`), rendered w/ the tables of the
  two other files by `gen.rb banglejs2 DIR` into that board's OWN `smlm_slot.h` (build: `gen/banglejs2/`, w/ an
  `smlm_bluetooth.h` from `console.dl`, as the compiler's tables: both refuse the console's identifiers;
  numbers of `brought_by` differ from `gen/c/`'s). Every source of its firmware that reads the slot's
  tables: that directory BEFORE `gen/c` + library `smlm_banglejs2_slot` in place of `smlm_slot`, which
  also brings `SMLM_ZEPHYR_SLOT_IN_RAM` + the watchdog's period. The loader over a
  serial port (request, frames, answers, states, mark, deadline):
  `spec/slot/loader.dl`, read with `slot.dl`, rendered into the same
  `smlm_slot.h`. Its lines, both ways, one reader + writer for board and
  computer: `runtime/src/loader_line.{h,c}` (`smlm_loader_line_read`,
  `_write`; a new field = `number_of()`/`read_field()`/`put_field()`). States,
  refusals, starts = test data only: `tools/gen/loader_vectors.rb DIR` ->
  `smlm_loader_vectors.h` (the spec judges every line in every state). A
  report opened by a `result` line: `smlm_slot_report_t.number`. Model:
  `spec/tla/Loader.tla`.
  A firmware's radio: kinds `silent`, `started`, `advertises`, `connected`,
  `outstanding` (`of_radio`), before the closing line; read into
  `smlm_slot_report_t.radio`.
  Of an app w/ kept values: `store STATE PACE` (saves, waited, failed, unread; seconds), behind the
  processes. Writer = `smlm_ready_report_store`, by the store's `state` + `times.waited`; reader -> `.store`;
  sentences = `say_store` in `board_say_changes` (`tools/smlm/program_words.c`), the one way in for all that a
  report says anew of a program. Store -> report -> words in one test: `tools/smlm/test/test_kept_words.c`.
  What a program says (`Log.line`), on the console: `spec/slot/text.dl` (part of the same
  `smlm_slot.h`): `text CHECK NUMBER SLOT =TEXT` (`+` = cut) and `count CHECK NUMBER`, in a
  report between `app` and the processes and anywhere between two reports; check =
  `runtime/src/checked_line.h`, one for these and the loader's lines. Writer = the
  ready-made firmware's `report.c`: `put_spelled` = the one encoder, `kept_line` in a report,
  `fresh_line` between two, release in `smlm_ready_report_took`; no static RAM of its own
  (`told` shares the process's room). Reader: `smlm_slot_reader_take` -> `READING_SAID` +
  `reader.said` (any bytes, not text for a terminal); it counts no line before the first
  newline it read, so a test's stream starts w/ `\n`. Request for the loader = byte 0x95
  (`SMLM_SLOT_REQUEST_BYTE`) ahead of `load`, under the check. Ruby's own reader, for the
  board suites: `tools/board/program_text.rb`. In `smlm run`: `board_console.c` = the one
  reader of the console for all steps of a command (`board_t.stream`; `board_take` hands each
  text to the host's `says()` whoever reads the byte; `board_listen` = the next report); whose
  a text is = `is_ours` (digest + the command's number while one is due); never a second
  `smlm_slot_reader_t` or a close + open between two steps. Counting + words = `text_words.{h,c}`
  (loss, another start, speaker by the image's classes: started ones first); words' way out =
  `output.{h,c}` (waits, reads nothing meanwhile, `now_ms` leaves that time out). At the desk:
  `desk.speech` (a program that says N lines w/ its queue); by hand in `test_board`
  `test_stay_texts`; in the emulator case `speaks` w/ `ready/talk.sml`. Wait for a report =
  `BOARD_LISTEN_MS`, from `SMLM_SLOT_REPORT_WIRE_MS`. Tests: `test_text_lines` (compiles
  `report.c` itself; spellings + cuts against `tools/gen/text_vectors.rb` of
  `spec/slot/said_texts.rb`; echoes against the request's reader), `test_ready_text`
  (engine + programs of `speaking_programs.h`, shared w/ `test_text_queue.c`), seeds
  `<test>_<seed>`; fuzz `fuzz_slot` (4th reader repairs the checks), `fuzz_serial_board`.
  A console that sees no opening: `smlm_zephyr_usb_repeat_ms` (UART) ->
  `smlm_ready_report_repeat`, counted from a report's end.
* Bluetooth for programs: `spec/bluetooth/bluetooth.dl` = one source of kept
  identifiers, derivation (namespace + text), check rules + numbers, both
  packets' layout, table order, phone's answers, bounds. Rendered (C + OCaml):
  `smlm_bluetooth.h`, module `Bluetooth` (`tables.rb` Source `:bluetooth`;
  text constants are strings in both). A case = one board; packets or rows for
  a new combination: write a case, read `packet_of` / `table_row` /
  `verdict` of the checked model. Identifiers in an image: 16 bytes as
  written, high first; on the air low first. New check rule: `check_rule` +
  `breaks` + a `REFUSED` sample in `spec/bluetooth/samples.rb` (every clause needs one), then its
  `case` in `ports/bluetooth/check.c`, which does not compile without, + a seed row. Run
  `ruby -I tools/strata/lib spec/bluetooth/test_bluetooth.rb` (10 s).
  A characteristic's state (value, first value, writes, debt, lent span) =
  `ports/bluetooth/characteristic.{h,c}`, one for every port, nothing of the radio stack:
  the program's side (`lend_value`/`returned`, `lend_room`/`replace`/`discard`, `count`,
  `reset`), the phone's (`phone_read`, `phone_write`, `phone_listens` w/ a link's number),
  the driver's thread's (`take_debt` -> its own copy). The port gives
  `smlm_bluetooth_{lock,unlock,wake,ring}`; one effect = one stretch under the lock, port calls
  after it; the script hides the state while the lock is free (a test looks at `guarded`). Test `runtime/test/test_characteristic.c`: `test_interrupted` runs each action
  at each step of each other context's (a new function = an `action_t`) and compares with
  one before + one after; `test_copies`; port = `characteristic_script.{h,c}`; answers =
  `spec/bluetooth/cases/requests.dl` by `tools/gen/phone_vectors.rb`; seeds = edits of the
  source (`characteristic_seeds.rb`). Fuzz target `fuzz_characteristic` in `make soak`,
  findings `runtime/test/fuzz/characteristic/`.
* `smlm new NAME` (a first project): `tools/smlm/new_project.{h,c}` writes
  `NAME/NAME.sml` + `NAME/NAME.toml`, the bytes of
  `examples/blink/blink.{sml,toml}` put in by `#embed` (a change of
  them rebuilds smlm). Test `compiler/test/end_to_end/new_project.rb`
  (end-to-end): files, refusals, `smlm run`'s build, the pin's changes from
  `app_runner_switch`'s `called` lines (its clock counts ms, so a pause
  of 250 shows as 252). The guide
  a newcomer follows, `docs/guide/` (what its test does: next bullet), quotes messages of
  `board_words.c`, `program_words.c`, `new_project.c` and smlmc: change
  one -> `guide.rb` fails, change the page. `docs/dongle.md` + `docs/nrf54l15.md` quote `bluetooth_words.c`
  too, and the size + identifiers of `examples/rgb_lamp`, `examples/lamp`
  (`smlmc build --listing`).
* The guide (`docs/guide/`): `compiler/test/end_to_end/guide.rb` (in `make check-end-to-end`)
  follows its pages in order in a home of its own: runs each `sh` line, writes each file,
  holds each `text` block to what the last command shows. Block words (`sml FILE`, `sml from`
  / `to`, bare `sml` = a passage as it stands, `text`, `text glass`) = the script's head
  comment; a block with another word fails. `smlm` there = `smlm_on_a_desk` (`smlm.c` +
  `tools/smlm/test/desk_command.c` for `board_command.c`): the board of `serial_desk.h`,
  named Raspberry Pi Pico, which says what `app_runner_switch` had the same program say. What
  a program must DO = one lambda per `smlm run` in `PROMISES`; new page or run -> add one;
  a new device or pin -> `DEVICES`. The runner's button is pressed a second time there
  (`PRESSES`, for `app_runner`'s last argument, HANDS). Not checked: the picotool step, a message in
  running text. A page whose
  program does not fit the runners' parts: change the numbers the page prints, not the runner.
* The page about `smlm` (`docs/smlm.md`): `compiler/test/end_to_end/smlm_page.rb` (in `make
  check-end-to-end`; alone: `ruby compiler/test/end_to_end/smlm_page.rb BUILD/bin-no-boards
  BUILD/runtime/plain/smlm_on_a_desk docs/smlm.md runtime/ports/scripted/schedules
  BUILD/runtime/plain/gen/c/smlm_slot.h WORK`, 30 s) types
  each `sh` block, holds all it prints to the `text` block behind it (none = prints nothing) and the
  line `Exit status: N` (none = 0). New command, option or status of `smlm` or `smlmc build`,
  or a changed message -> it fails until the page has it: a block that types it + a row under "You
  type". No stand-in takes `smlm install`: what it says of a board = rows of messages. `followed.rb` = what it shares w/ `guide.rb`.
* The language reference (`docs/language/the-language.md`, `numbers.md`, `text.md`, `many-values.md`, `bytes.md`,
  `processes.md`, `project-file.md`, `standard-ml.md`, `every-device.md`, `libraries.md`; contents = `README.md`):
  `compiler/test/end_to_end/reference.rb` (in `make check-end-to-end`; alone: `ruby
  compiler/test/end_to_end/reference.rb BIN .../test/app_runner_switch docs/language WORK`, 2 min)
  builds + runs each `sml` block, which is a whole program, and holds the `text` block behind it to
  what it says, or to the whole message where `smlmc` refuses it. A `toml` block = the project file of
  the next program alone, for one w/ a part (`runner_devices.c` has them) or several processes: `text` = the
  lines of the first, which has to return once. Tables: the head says what a row is
  (`TABLES`: value, stop, refusal + replacement, type; a row w/ `fun main` in it = a whole program,
  needed where only what a program uses is checked: marks, regions, top-level functions); a head "With `Int`, `I8` or `U8` | It gives
  | ..." = each row is tried w/ each structure named, in the place of the first. A
  vector's value = `vector [...]`, an array's `Array.fromList [...]`, a step's `()`; `self` in a row = main's
  mailbox of `int`. "Answer | What it says" = patterns that together match every answer; "The line that holds
  when you write none" = a `[[process]]` line that builds the same image as none; a head w/ "in this file",
  "of this file" or "The whole line" = lines tried in the `toml` block printed last, w/ its program.
  "In the rows | Its line in the project file | Its type" = the devices of the rows below; each row gets those
  that it names. A key, a default or a refusal changed in the reader of the project file -> `project-file.md`;
  a kind of `basis/kinds` or a board's table changed -> `every-device.md` (its **Boards** lines are not checked). A table with
  another head fails, and so does a block or a table that is indented. A new page = an entry in
  `SEEDS`, w/ its seeded faults. A changed message of smlmc or of `fault_words.c` -> change
  the page. Not checked: running text; try its claims by hand (bytes an element of `many-values.md` = the
  largest count that runs under two values of `heap_space_bytes`).
* The pages for a programmer (`docs/language/for-programmers.md` + the chapters `docs/language/N-NAME.md`): `compiler/test/end_to_end/chapters.rb`
  (in `make check-end-to-end`; alone: `ruby compiler/test/end_to_end/chapters.rb BIN .../test/app_runner_switch docs/language WORK`, 1 min) holds every `text`
  to what its program says, to the compiler's whole message (`smlmc build:` ...) or to what `smlm` says of a stop (`FILE.sml:N: the process ...`). A change
  is shown as `sml from` + `sml to`, or `sml without` (lines taken out; `toml` the same), is tried on the program above it, and its `text` stands behind; changes that
  only the words of the page name + what the lights do -> `WATCHED` there. `python` = not run by any test: run it by hand (`from machine import ...` needs a stand-in), both sides have to say the same.
  A new chapter = the file, its row in `web/build/guide.ts` w/ `board:`, in `docs/language/README.md`, its `WATCHED`, plays + pictures as any tutorial.
  On the site `python` + the `sml` right behind it stand side by side (`pre.before` in `guide.css`): lines of 57 signs at most.
* `compiler/test/end_to_end/named.rb` (in `make check-end-to-end`; alone: `ruby
  compiler/test/end_to_end/named.rb BUILD/compiler/default/compiler/test/structure_names.exe docs/language`,
  1 s): `no page names X.f` = a new function of `basis/`, a kind or a library: a row on its page,
  or in `libraries.md`; `README.md does not lead to P` = a new page: a row in the contents. `libraries.md does not list L` = a new
  library: a row in its list. A row for
  several structures ("With `Int`, `I8` ..." = `several.rb`) names each; a program alone does not. A row w/
  a library's structure builds w/ that library in its project file.
* The pages about parts (`docs/language/`, but for `games.md`, `waiting.md`, the pages for a programmer + the reference):
  `compiler/test/end_to_end/parts.rb` (in `make check-end-to-end`; alone: `ruby
  compiler/test/end_to_end/parts.rb SMLMC .../test/app_runner_switch docs/language examples WORK`, 10 s)
  builds each program of a page (an `sml` block w/ `fun main`) w/ the project file that a reader finds
  for it (`programs_of` in `page_programs.rb`: the `toml` above it in its section, else below it there,
  else the last of the sections above), runs it on the runner's parts and holds it to its play. A new
  program = a play in `PLAYS`, at its place (`says`, `shows`, `example`, `refused`, `does`); a page with a
  program and w/o plays fails. A page has to print the whole project file: a line that only its text
  names fails the build. A block `sml soil/soil.sml` (or `toml ...`) = a library's whole file: it stands in the
  project of each program of the page, and one that `libraries/` has must equal it: change a library shown
  in `writing-a-library.md` (`mpu6050`, `registers`) -> copy its file there. `Desk` (`on_a_desk.rb`) = builds + runs, shared w/ `desk.rb`. Not checked:
  a passage that is no whole program, + the value of a pin, `pull`, `order`, `speed`, `end`
  (tracker `passages_of_part_pages`). A detector of motion on the desk (`examples/visitor`) = `COMES` in `desk.rb`, hands of `app_runner`
  whose first count is 0, so that the pin is low at the first look.
* The pins on a board's page (`docs/pico.md`, `docs/pico2.md`, `docs/microbit.md`, `docs/t-deck.md`; `make check-pins`, part of `check-web`, 1.5 min; needs Node): its two tables +
  `docs/pictures/BOARD_pins*.svg` are made from the board's table in C: `board_entries_BOARD` (`runtime/test/board_entries.c`)
  prints it -> `web/build/pins.ts` derives each pin's facts -> `web/build/pinout.ts` writes tables, pictures + the site's
  cards. Table in C or a drawing changed -> the check names the wanted files in `$BUILD/pins/wanted`: copy them in. Trap: not in
  `make gate`, so after a change of a Pico's table run it by hand. Places, supplies,
  drawing = `web/build/pins_BOARD.ts` (`pins_pico.ts` both Picos; shared pieces `pinned.ts`): `Contact` = a contact or a part of the board (`ways`, `takes` =
  the table's names it is for), `ways` in `pinout.ts` = the lines of any pin. Another board: such a file, a row in `edges` (`pinout.ts`), what prints its table +
  loads over it (`smlm_board_entries` + `smlm_pico_program` in `runtime/test/CMakeLists.txt`; a board of the Zephyr port: its name in the last `foreach` of
  `runtime/ports/zephyr/host_tests.cmake`), its names in `ENTRIES_OF` + `check-pins` (Makefile), the maker's pinout + sentences in `web/test/pins.mjs`.
* What a page offers to a board with a table on the host (`make check-end-to-end`; alone: `ruby compiler/test/end_to_end/board_pages.rb SMLMC
  .../test/board_takes_BOARD examples WORK PAGE|PROJECT.toml...`, 2 s): each program that `docs/pico.md`, `docs/microbit.md`, `docs/t-deck.md`, `docs/dongle.md`, `docs/nrf54l15.md`, and for the Pico 2
  `docs/pico2.md`, `every-device.md` + `temperature.md` print, and each example that a page has copied (`cp -R examples/NAME`, w/ the project file printed behind
  it), is loaded over that board's table on the host by `board_takes_BOARD IMAGE...` (`runtime/test/board_takes.c`), since
  `smlmc` takes any pin; so is an output on each `GPn` + `LED` that their text names. Its seed = `"GP99"` for the first
  contact of each. The takers of the micro:bit, the Dongle + the PDK have the radio (`host/no_radio.c`), as their firmware; the micro:bit's, the
  least memory, loads in its firmware's own arena (`too little memory`), the others in 256 KiB. A
  program w/ `RADIO` or `[bluetooth]` is judged by the board's real table, only there. Its seed = `board_takes_BOARD_seed_messages_in_radio`:
  the radio's unit has a check, which refuses every program once another kind's entry stands in that unit. More programs =
  `compiler/test/end_to_end/board_programs/`. Left out elsewhere: programs w/ `[bluetooth]`. `rule N` =
  `SMLM_RULE_*` of `smlmicro.h`. Another board:
  what loads over its table, as for its pins above.
* Trap: `smlm run` on a board shows the program's first lines and ends, which is no stall: later lines = `cat` of the port
  (`/dev/cu.usbmodem*`).
* `smlm run [IMAGE]`, `smlm stop` (a board's app slot; both take `--board WHICH`): `smlm.c`
  `run_board()` -> `make_program()` (image read + judged; w/o IMAGE the
  current directory's project: `project.{h,c}` finds the one `NAME.toml` +
  `NAME.sml`, runs the `smlmc` beside smlm (`own_path.c`), else PATH's, reads its
  `--places` by `places.c`), then `tools/smlm/`:
  `board.{h,c}` = the steps over `board_host_t` (list, tool, console,
  clock), one end per outcome (`board_end_t`), `stay()` = listening to a
  project's program, sends nothing; `board_words.c` = every message but
  `program_words.c` = what a report says of the program in the project
  file's words (refusals, faults; rule names shared w/ the firmware:
  `runtime/src/slot_rules.h`); `bluetooth_words.{h,c}` = what the image asks of the radio (its
  name) + the words for the report's radio; `board.c` `hear_radio()` waits `RADIO_MS` for it,
  opening the console anew for each look, before `stay()` listens and behind the host's
  `ended()`; tests `test_bluetooth_words`, `test_serial_board` `test_radio_*` (`desk.radio` =
  the states one after another); `board_command.c` = this computer
  (signals; temporary directory); `board_lock.{h,c}` = a lock for each board,
  `~/.smlm-board/board-PLACE` (`board-watch` for every watch), the name shared w/
  `tools/board/rp2040.rb` `lock()`; taken by `claim_all()` of `board_find.c` before a board is
  opened, the others' given back by `keep()`; `picotool.{h,c}` = the one builder of
  `picotool` commands (range inside the slot, `--bus --address` of the one
  device) + readers of its output; `tool_run.{h,c}` = any run of another
  program (argv, deadline, its group killed; a bare name = the program beside smlm,
  `program_beside()` of `own_path.c`, else `PATH`'s); `console.{h,c}` = serial:
  the RP2040's read only, or a port at its board's rate;
  `usb_devices_{macos,linux,freebsd}.c` = the list (IOKit, sysfs, sysctl
  `dev.umass|umodem.N`; `usb_text.c` reads the last).
  A chip on USB = `board_chip_t` (`board_chip_of`, `board_find.c`: products, drive).
  Which board: `board_find.{h,c}` = lists + listens on every port, names
  (`board_seen_t` in the outcome), `--board`, the choice; `board_ask.{h,c}` = the
  question at a terminal (`test_board_tools` `test_ask`, a pseudo-terminal). From then on the
  board = what is at its USB place (`usb_device_t.place`, `serial_port_t.place`;
  `at_place`, `serial_board_attached`), what it was chosen by compared w/
  the loader's name before the first change (`board_is_confirmed`, every way to load). A new way to attach a board joins `gather()`; a USB product number
  that is no board -> `add_other()`. While the person thinks `watch()` looks whether the
  boards are the listed ones still. Tests w/ several: `test_board` `lay_several`,
  `test_serial_board` `test_several`.
  Board on a serial port (nRF54L15; nRF52840 Dongle, whose port `leaves` w/ each
  reset: `come_back`, `wait_for_name`): `serial_board.{h,c}` =
  request, frames, starting over, over `board_host_t`'s port calls
  (`board_work.h` = the command shared w/ `board.c` + `board_console.c`; `stay()` is common);
  a rate without a case in `speed_of` (`console.c`) is refused on Linux
  (`test_port_rate` opens at the nRF54L15 bridge's rate: a bridge w/ another
  rate joins it). A pseudo-terminal takes 1,000,000 baud on macOS + Linux; FreeBSD's answers
  success and stays at 115,200;
  `board_lines.{h,c}` = reader of single lines (who the board is, the
  loader's answers); `serial_ports.{h,c}` = the table of bridges (new
  debug chip = one row, w/ its source, never a serial number; the rate = the
  chip's `serial_chip` row in `spec/slot/loader.dl`) + the pick of
  a device's n-th port; the lists: `usb_devices_*.c` `serial_ports_list`.
  Test `test_serial_board` (seeds `test_serial_board_seed_*`) over
  `test/serial_desk.{h,c}`: the load mode's real code (`port_loader.c` a port's boards,
  `watch_loader.c` the watch: one source, two table choices) behind two timed
  wires that lose, damage, echo, cut (prints the computed time of a load);
  a test that opens many files for words uses `fmemopen`, not `tmpfile`: each
  `tmpfile` waits while others write to a ZFS pool, and the ctest timeout then
  looks like a hang;
  fuzz target `fuzz_serial_board` (whole command over a port's bytes),
  findings `runtime/test/fuzz/serial_board/`.
  Bangle.js 2 over Bluetooth (`smlm run --board bangle`, macOS only): `board_find.c` `find_watch`
  (only w/ a part of `SMLM_SLOT_RAM_BOARD` that fits no attached board) -> `watch_port.{h,c}` starts
  `smlm-bluetooth` beside `smlm`, a socket for its stdin + stdout = the command's port; its exit status =
  `watch_end.h`; words `watch_words.c`; `serial_board.c`: number from the opening line w/ `button`, no
  request. `smlm` compiles against the watch's `smlm_slot.h` (`smlm_banglejs2_slot`), which has every
  board's words. Helper `tools/smlm-bluetooth/`: `watch_link.c` = decisions, any host (`test_watch_link`);
  `central.c` = CoreBluetooth by `objc_msgSend`, a new call or callback also in its two tables
  (`test_central` over stand-in classes; `test_central_names` holds the names to the framework, uses no
  radio). At the desk: `desk_lay_watch`. No test may start the helper: macOS asks the person.
  Board through an ESP32-S3's ROM loader (`serial_bridge_of_rom` in `serial_ports.c`, any chip of
  the family: beside another board `smlm` asks, so a board suite names its own w/ `--board`; its port is listed, never listened to: opening can reset the chip): `rom_board.{h,c}` = the command, one open port from the first erase on
  + report only behind the loader's last answer; `rom_command.{h,c}` = the ONE source of every byte sent (erases +
  writes from the slot's row, registers by a named operation, negative test `rom_register_by_*_refused`);
  `rom_answer.{h,c}` = frames read; `rom_words.c` = its words. `smlm install [--board W] BOARD [FILE]` =
  `install_command.{h,c}` (arguments, paths, words) over `firmware_file.{h,c}` (file judged by `SHA256SUMS` beside it +
  the board's row; a new board needs its row alone;
  fuzz target `fuzz_firmware_file`, findings `runtime/test/fuzz/firmware_file/`) -> `board_install()` -> `rom_board_install()`, commands from
  `rom_command_install()` alone (whole file, first unit last); in the emulator cases `INSTALLS` of the suite below, over
  `tdeck_emulated`; compared w/ flash by the ROM's MD5 (`compare()`, `rom_command_digest()`, `md5.{h,c}`; seed `any_digest`);
  one whole installation there = 44 s, 8 s on a T-Deck; bound of the whole = `INSTALL_MS` (`talk_t.ends`). A failed command starts the chip only through `leave()`, by what `see_firmware()` saw of the first unit's last page (`board_outcome_t.firmware`; seed `cut_unseen`, emulator case `install_ends_early`). On a board never reset a chip w/ an erased or partial first unit w/o a hand at BOOT;
  ended by kill it stays in its loader, which the lines enter again. Host call `set_lines` (DTR, RTS). Seam:
  `write_board()` in `board.c`. Tests: `test_rom_board` (modeled loader, seeds `test_rom_board_seed_*`), fuzz target
  `fuzz_rom_board` (whole command), findings `runtime/test/fuzz/rom_board/`; against the real ROM in the emulator
  `make esp32s3-rom BUILD=DIR`, w/ the ready-made firmware in that flash `make esp32s3-rom-ready` (both in
  `check-zephyr-esp32s3`; `rom_in_emulator.c` starts the emulator anew for each
  reset, `tools/board/esp32s3_rom_suite.rb`; a load takes 3 s + 8 s of waiting for a report that no firmware there
  gives; w/ the firmware a load + its report take ~5 s). The emulator keeps nothing written to the RTC block's registers
  (their values: `test_load` + the fuzz target). A board beside a silent known port is asked for (`is_doubtful`).
  Version (`0.1-dev` until the release) = `SMLM_RELEASE` in `runtime/CMakeLists.txt`,
  the one place: `smlm`'s words, each firmware's identity line, and from that line the
  names of the files to drag, derive from it. A release takes `-dev` off there; the pages
  quote it (`git grep -n '0\.1-dev' docs`), change them in the same commit;
  the commit after it sets the next version, w/ `-dev`. New
  end: `board_end_t`, `board_say()`, a case in `test_board`. Tests:
  `test_board` (modeled flash, firmware + `picotool`; seeds
  `test_board_seed_*`), `test_project` (files, places, each refusal's whole
  text from report lines; `test_project_seed_*`),
  `compiler/test/end_to_end/board_run.rb` (real smlmc, no board),
  `test_board_tools` (real processes, a
  pseudo-terminal, `runtime/src/sha256.c`), fuzz target
  `fuzz_board_text` (also the places). No test may run the built `smlm run`/`stop`/`install`:
  it lists the host's real boards and opens the serial port of each J-Link
  OB in the table to listen. Tests spawn `smlm_no_boards`
  (`test/no_usb_devices.c` in place of the lists; end-to-end:
  `BUILD/bin-no-boards/`). By hand on a desk w/ boards in use: same trap. Images for a board are judged by the boards' kinds
  (`smlm_kinds`); this host's own runs have none.
* Ready-made firmware (runs the app slot's program; reports on the
  console): board-neutral `runtime/ports/readymade/`: `start.{h,c}` = slot's
  bytes -> image or none, engine sized to the arena, policy "any entry";
  `report.{h,c}` = the report's lines, piece by piece, one snapshot each
  (`smlm_ready_report_next`/`_took`/`_wake`). Board loaded over its serial
  port, no RP2040 code: `restart.{h,c}` = mode of a start
  (`smlm_restart_choose`), the mark's one writer, normal mode's request
  reader (`smlm_request_reader_take`, for the UART handler);
  `loader.{h,c}` = load mode over a `smlm_loader_port_t` the port fills
  (`smlm_loader_begin`, then `smlm_loader_pass` per loop pass;
  `smlm_loader_result_line` = what to hand `smlm_ready_report_begin` as
  identity after a `done` mark). Host: `runtime/test/loader_board.{h,c}` =
  a port that records + judges each write; `test_loader` + `test_loader_seed_*`,
  `test_restart_seed_*`; fuzz target `fuzz_loader`, findings
  `runtime/test/fuzz/loader/`. RP2040 main:
  `runtime/ports/rp2/ready.c`; one firmware per board =
  `smlm_rp2_ready_taking_drivers(NAME TABLE MORE BOARD ROW)` in the port's CMakeLists.txt
  (`rp2040_ready`, `rp2040_ready_pico`; `_watched` counts D7's changes in
  the witness). A feed w/o run deadline = `SMLM_NEVER`. Link check
  (`firmware_check.rb`, last argument = `smlm_slot.h`): below the slot,
  identity line at its place, the slot header's unit erased (`.slot_header`
  in `rp2040.ld`), no console input, no waiting writer; any
  other firmware w/ `smlm_ready_start` is refused. App's state for a host:
  `smlm_health_app`, `smlm_health_process` (`faults` = ends by a fault in the slot,
  also of processes that others have followed there; `end` = the last alone). Host tests `test_ready_start`,
  `test_ready_report[_pico]`, seeds `*_seed_*`. Board cases:
  `tools/board/rp2040_ready_suite.rb` (last part of `make board
  RP2040_CONFIG=`; programs `runtime/test/device_apps/ready/`, built by
  `make app-images`); leaves the slot empty. New board: its table, a
  `smlm_rp2_ready_taking_drivers` line (RP2350: `smlm_rp2350_ready`), a `test_ready_report_*` over the table, its name
  among its chip's in `CHIPS` of `tools/board/firmware_file.rb` + its ELF under
  `firmware` or `firmware-rp2350` in the Makefile.
* The archive a person downloads (design 21 "The archive"; macOS only so far): `make fetch
  fetch-zephyr fetch-esp32s3 fetch-riscv32 fetch-archive`, once `make archive-ocaml`, then `make archive` (else as `make firmware`) ->
  `DIR/archive/smlmicro-COMMIT-macos-MACHINE.tar.gz`; a changed tree says `+changes`.
  `tools/archive/archive.rb` = what goes in (`TREE`; firmware = the directories of
  `ARCHIVE_FIRMWARE` in the Makefile, each w/ `MAPS`: file, tab, linker's map); `findings.rb` =
  what refuses it (this machine's paths, also in UF2 + HEX; the day of a firmware's build, which
  `SOURCE_DATE_EPOCH` in `tools/zephyr/build.rb` keeps out; foreign libraries, a later macOS,
  dead links, a page's firmware file that is not there); `parts.rb` = others' parts + licenses
  (`ALL`; `PAGE` = what the site alone has); `packages.rb` = OCaml packages by `dune describe
  workspace`; `places.rb` = where sources + license texts are (installed package's `LICENSE`).
  Which firmware has a part is derived: `linked.rb` (map -> objects w/ bytes -> `ninja -t deps`
  -> sources + headers) + `source_notices.rb` (SPDX name + holders, or the whole notice) ->
  `firmware_parts.rb`; a file the build made + no `built/` pattern has -> its rule's inputs.
  A module's path in a firmware (`names this machine`: an `assert` of the module's) = the prefix map in
  `runtime/ports/zephyr/firmware/ready/CMakeLists.txt`.
  `X is made from Y, which has no notice here` -> row or
  `from:` pattern in `parts.rb`; a license outside `FirmwareParts::TAKEN` / `GRANTS` -> ask first.
  `notices.rb`; `tar_file.rb` = same files, same bytes; seeds `test_archive.rb`
  (`check-runner`). `make check-archive` = it unpacked, in an empty environment: after a
  change of what it holds or of how programs find each other, + before a release; not in the
  gate. Trap: it tries `smlm run` w/o a board only on a computer w/ nothing on its USB,
  since the real `smlm` would load whatever board is there; else it prints `not run`.
  Oldest macOS = `ARCHIVE_MACOS`. `make archive-ocaml` = OCaml + packages (`ARCHIVE_PACKAGES`)
  from source for it (network; opam) below `ARCHIVE_OPAM` (default `$BUILD/archive-opam`), a root
  per macOS + versions; a path outside BUILD outlives it: pass it to `make archive` too. The
  caller's switch builds only what runs in the build. Checked per linked object: `mac_map.rb` reads
  ld's map of each program (`--program PATH=FILE,MAP`), `Findings.objects` asks `otool -l`. `X, a
  part of bin/smlmc, was built for macOS N` -> build X for `ARCHIVE_MACOS`, never raise it. Trap:
  a map is written only when its program is linked; one deleted by hand -> delete the program too.
  Trap: a page under `docs/language/` or of a board that links outside the archive fails `make archive`.
  A new board: its file into one of those directories, a row in `docs/download.md`, a page in `TREE`.
* Linux device rule: `make linux-device-rule` -> `DIR/archive/60-smlmicro.rules`
  (`tools/archive/device_rule.rb` reads `tools/smlm/usb_devices.h` + `serial_ports.c`; a new
  USB product for `picotool` = a name in its `PICOTOOLS`). Untried on Linux.
* HEX files under a person's names: `make firmware-zephyr` -> `DIR/firmware-zephyr/smlmicro-RELEASE-
  {microbit,nrf52840-dongle,nrf54l15-pdk}.hex` (`tools/board/firmware_hex.rb`:
  name from the ELF's identity line + which build it is).
* Files to drag onto a board: `make firmware BUILD=DIR` (inputs as
  `check-rp2040`; `PICOTOOL=` if not on `PATH`) ->
  `DIR/firmware/smlmicro-RELEASE-{kb2040,pico,feather-rp2040-dvi}.uf2`.
  `tools/board/firmware_file.rb` runs `picotool uf2 convert`, reads the
  result back, then names it; test w/ seeds `test_firmware_file.rb`
  (`check-runner`). Loader erases by block number (16 = one sector), so a
  file w/ a gap needs whole sectors. Board case: `rp2040_ready_suite.rb`
  loads the file w/ `picotool`; the drive RPI-RP2 does not mount on the
  Mac the board hangs on (its mount is refused).
  RP2350: `make firmware-rp2350 BUILD=DIR` -> `DIR/firmware-rp2350/`, each file also
  through `rp2350_installation.rb`.
* RP2350 revision A2 hangs on some lists of blocks in flash, BOOT held too:
  `tools/board/rp2350_rom_search.rb` = model of its ROM's search (rules by
  ROM file + line in its head); `ruby tools/board/rp2350_installation.rb
  FILE.uf2 [EARLIER.uf2 ...]` = every cut state of an installation over it,
  exit 1 on a hang or a file the ROM does not take. Run on every new RP2350 firmware file before an A2
  board's flash is written. Tests `test_rp2350_{rom_search,installation}.rb`
  (`check-runner`); flash contents in `rp2350_flash_cases.rb`.
* Soak: `make soak CC=<clang w/ libFuzzer> BUILD=DIR` (Mac: Homebrew
  `/usr/local/opt/llvm/bin/clang`; FreeBSD: `clang23`; Apple clang
  refused at configure; CC change -> remove `DIR/runtime/soak`).
  Fuzzing build `DIR/runtime/soak` (`SMLM_FUZZER=ON`: sanitizer build,
  all objects `-fsanitize=fuzzer-no-link`, libFuzzer binaries
  `test/fuzz_admission`, `test/fuzz_container`, `test/fuzz_shapes`; a port's own, as
  `fuzz_alif_hp_receive`, is built + added to the run by its `host_tests.cmake`: `SMLM_PORT_FUZZ`);
  CMake target `soak` runs
  `runtime/test/soak.rb`, per target (`--fuzz NAME:FUZZER:SEEDS`): seeds
  afresh -> `test/soak/NAME/seeds/`, libFuzzer `SOAK_TIME` s (default
  600) w/ grown corpus `test/soak/NAME/corpus/`; then
  `test_schedules` over `SOAK_SEEDS` seeds (default 100000) from the
  seed. Each program's stdout + stderr -> a file, not a pipe
  (`test/soak/NAME/seeds.log`, `NAME/fuzz.log`, `test/soak/schedules.log`),
  echoed when it ends: follow a run w/ `tail -f`; rewritten each run.
  Reader test: `runtime/test/test_soak.rb` (ctest `soak_reader`). Seed = `SOAK_SEED` or random, printed first w/ rerun command.
  Targets run one after another; for hours side by side on a big host: `soak.rb` once per `--fuzz`, each w/
  its own `--dir` + `SOAK_SEED`, env + arguments = the `soak` command of `DIR/runtime/soak/build.ninja`.
  Then the run reader's Ruby fuzz target (`tools/board/fuzz_run_format.rb`,
  seeded mutation, not coverage-guided) for `SOAK_TIME` s; findings ->
  `DIR/soak/run_format/findings/`, commit by hand to
  `tools/board/fuzz/run_format/`.
  Exit 1 on finding, failure, missing summary, deadline hit. Finding ->
  `test/soak/NAME/findings/`, report prints replay + minimize commands
  (w/ the run's ASan + UBSan options); one run per DIR at a time;
  minimize, fix, commit minimized file to `runtime/test/fuzz/NAME/`
  (gate replays it) w/ fix, by hand. Trap: a target's `require` abort
  in the soak log's stack may name another function than the one whose
  `require` failed (identical-code folding); trust the printed
  `<target>: <promise>` line, replay to confirm. `-minimize_crash`
  may not shrink a fuel-schedule input: hand-cut it (header, table,
  schedule, code). Schedules failure -> rerun
  `SMLM_SEED=<seed>`, pin as regression.
* CBMC (M2.9): `make check C=cbmc BUILD=DIR` (in `make gate`) =
  `runtime/test/cbmc/run.rb DIR/cbmc`: refuses cbmc < 6.6.0 (`CBMC=`
  another); each harness must verify, each seeded fault must fail on the
  property it names (`CHECKS` in run.rb), logs `DIR/cbmc/<name>.log`.
  Harness `#include`s the `.c` under check (statics reachable), havocs
  state under the invariant, proves one step keeps it (induction, not a
  long run: whole-run harness timed out at 15 min). One harness by hand:
  `cbmc --c23 --unsigned-overflow-check --unwinding-assertions --unwind 4
  -I runtime/src -I runtime/include runtime/test/cbmc/sched_books.c
  [-D SEED]` (ring_indices.c, period.c alike). Pure
  arithmetic only (no heap, no interleavings).
* Generated tables: each build regenerates its own on spec, generator or
  Strata change (above); by hand `ruby tools/gen/gen.rb c|ocaml DIR` (DIR
  owned, marked by its `.gitignore`: other files deleted; refuses a
  non-empty DIR w/o the mark). Tests: `make check C=gen` (needs `cc`,
  `ocamlopt`; scratch in `$(BUILD)/tmp`).
* Tracker: `tools/track`, `--all`, `--tag NAME`, `ID`.
* Speed ideas: claim names its platforms (host, a board, a core); verdict
  settles only the platform measured. Host or QEMU evidence never confirms
  or refutes a board claim: board part stays open (`:inconclusive`, or an
  idea of its own) naming the board run owed. Claim naming no platform ->
  read as the platform of its evidence; name it when next touched.
* External review: CLAUDE.md "External review" command; background,
  `< /dev/null`, log outside tree; ~15-40 min at `max`.

## Traps

* RP2040 BOOTSEL reads only SRAM, ROM, flash (PICOBOOT): no peripheral
  register (watchdog reason, scratch) is readable from the host; firmware
  copies what it needs into the witness bank. A fault returns to BOOTSEL
  faster than macOS shows the device leave: judge by the witness, not by
  seeing it go.
* A seed that hangs before the mark check on every start (or any startup
  hang before arming) leaves the KB2040 looping with no USB: only BOOT+RST
  by hand recovers it. Gate every seeded hang on an unmarked start.
* CircuitPython on the KB2040 (vendor 0x239a) has no reset interface:
  `picotool reboot -f -u` fails; `stty -f /dev/cu.usbmodemNNNN 1200` (the
  1200-baud touch) sends it to BOOTSEL.
* C23 `#embed` searches `--embed-dir=`, not `-I`; size-check the array
  (`stage2_block.c` asserts 256 bytes).
* pico-sdk C needs `PICO_RP2040=1` etc. (the SDK's CMake passes them; the
  chip's `sdk/pico/config_autogen.h` defines them) and a C library's
  `assert.h`/`sys/cdefs.h` (from ATfE's `arm-none-eabi/include`).
* A comment edit in `basis/*.sml` must keep the file's line count:
  tests pin source positions in Basis files. Reflow within a paragraph.
* `make check-comments` (in `make gate`; tools/check/comment_references.rb)
  fails on a design, section, plan, gate or `docs/` reference in a
  comment of our sources. Fix: state the rule in the comment. Allowed: a
  line naming the Definition of Standard ML, "section N units/bytes/words"
  (an image section), and a line marked `doc-reference-ok` (an image's
  numbered sections, an external manual). Its test builds fixtures from
  split words so they are not findings themselves.
* What was tried on a real board = `docs/tried.md`, the one list: boards w/ their firmware files, `examples/`, `libraries/`,
  other parts; each w/ `records:PATH@COMMIT` or "not tried". `make check-tried` (in `make gate`, 2 s; `RECORDS=` = the records repo, beside the
  main checkout; without it the gate says that no record was looked up; tools/check/tried.rb) holds the README, `docs/download.md`, `docs/guide/README.md`, a board's own page + `web/index.html` to
  its words: column "Tried on a board", column "Seen on a board" (a project, by its link to an example; "Not yet"), paragraph `**Tried on the BOARD:**`, the web page's list. New example or library -> a row
  there. A run on a board -> record committed first, then its row (name, board, what was seen, record), then the texts that the
  check prints, word for word. Tried = a record shows it w/ every part it needs joined, and the program that ran is the one in the tree (changed since = "an earlier form", written anew = not tried: `git diff` from the record's commit); a page never says more: change the list or lower the page. A new
  firmware file -> its board's row, else `make archive` refuses it (`Findings.unlisted`).
  With nobody at the board: what is wired = every pin read as an input w/ `pull = "down"`, then `"up"` (12 devices a
  process at most), before any program that drives one; high or low both times = a part holds it (not on an RP2350 of revision A2, whose pull-down holds nothing low). Traps: a running
  RP2040 of ours tells `picotool` no serial number: `--bus`/`--address`; `smlm run &` in a script ignores
  Ctrl-C (a shell's background job), so reset INT to its default before the start; fetch the logs and compare
  digests before the copy on the board's computer is deleted.
* `make check-ascii` (in `make gate`; tools/check/ascii_sources.rb) fails
  on a byte above 0x7f in our sources, printing FILE:LINE:COLUMN and the
  byte. Fix: write ASCII (an escape like `\u00A7` where a character is
  needed). Not scanned: Markdown, ORIGIN.md dirs, files under a `fuzz` dir.
* RT code: no `<string.h>` (`-nostdlibinc`): `__builtin_memset` etc.;
  casting `uint8_t *` arena bytes to a struct pointer trips
  `-Wcast-align`: go through `void *` (alignment = `SMLM_ARENA_ALIGN`,
  `static_assert` on the struct). Tests: `SMLM_CHECK_EQ` compares as
  `intmax_t`: `size_t`/`uint64_t` values -> `SMLM_CHECK(a == b)`.
* Strata's Ruby API moves between revisions (finding classes: `Dangling`
  has `columns`, not `column`). After re-importing: all spec suites +
  `tools/track`, fix test helpers, new `ORIGIN.md`.
* Strata checks a closed-domain constant in an atom, not in a comparison
  (`st != :absnt` builds, never matches): write the atom form where a typo
  would hide.
* Strata rows are `Data`: `row.name` or `row.to_h.fetch(:name)`, no
  `row[:name]`. Column types: `program[:rel].columns` (`Interval`,
  `Domain`, or `:integer`/`:string`/`:symbol`). `model.rows` order =
  sorted by values, not statement order.
* Ruby: `def f(x) = x in Pat` parses as `(def ...) in Pat`; parenthesize
  the pattern test.
* A `Dangling`/`Missing`/`Duplicate` finding skips the constraints over
  the affected rows: a broken case shows the declaration finding alone.
* `LIVENESS:<P>` matches only `Temporal property <P> was violated.`, and
  the row's config lists exactly one `PROPERTY` (`<P>`).
* Design line numbers in reviews (`D<n>`) = the draft reviewed; locate by
  content.
* macOS `grep` has no `-P`; non-ASCII check: `LC_ALL=C grep -n
  '[^[:print:][:space:]]'`.
* `codex exec` in background w/o `< /dev/null` waits on stdin forever.
* developer.arm.com answers 403 to a scripted fetch; Arm's PDFs come from
  `documentation-service.arm.com/static/<id>` (Cortex-M55 TRM: design
  appendix C, H1).
* FP lowering is not what the C says: a C cast float <-> 64-bit int =
  `__aeabi_` call on a hard-float M55, x87 code on i386 even w/ SSE
  flags; `__builtin_sqrt` = libm call w/o `-fno-math-errno`. Check by
  `clang -S` w/ `-target thumbv8.1m.main-none-eabihf -mcpu=cortex-m55
  -mfloat-abi=hard` and `-target i386-linux-gnu -msse2 -mfpmath=sse`
  (design 9 "Every implementation gives these results").
* 32-bit host build `host32` (`-m32`, RelWithDebInfo) joins
  `RUNTIME_BUILDS` on x86-64 Linux + FreeBSD only (macOS runs no
  32-bit program; p620 has it). CMake detects `__i386__`
  (`SMLM_X86_32`) -> `-msse2 -mfpmath=sse` + x87 seeds: refusals
  `float_x87_refused`, `float_sse_without_sse2_refused`;
  `test_process_seed_{x87,cast}` (`SMLM_STEPS_SEED_*`, steps.h) pass
  only on a failing float vector; x87 precision control set by
  `SMLM_TEST_X87_PRECISION` (53 for the real run). `-mno-sse` needs
  `-mfpmath=387` beside it, `-mfpmath=387` alone errs w/ SSE on.
  Cross-check on a Mac: `clang --target=i386-unknown-linux-gnu`
  compiles RT sources (freestanding); Apple `/usr/bin/ar` drops ELF
  members silently (use `llvm-ar`).
* `dune` on PATH w/o opam env = Homebrew's; sees not all opam packages
  (`Library "qcheck-alcotest" not found`). Fix: opam env, not install.
* `dune` w/o `--build-dir` writes `_build` in tree (ignored, but wrong
  place); w/o `--root .` it picks the outermost `dune-project` above the
  cwd (an agent worktree under `.claude/worktrees/` = main checkout's;
  likely editor tooling too): go through `make check C=compiler`.
* dune reruns the table rule on content change only (`touch` of a spec
  does nothing); CMake/Ninja on mtime (`touch` reruns `gen.rb`, restat
  then recompiles nothing). A spec error from the dune rule names the
  copy under `$BUILD/compiler/default/spec/`: edit `spec/`.
* Symbol checks on Mach-O: `nm` letters lie (zero-init global = `S`,
  same as const tables); read sections from `objdump -t`. Columns shared
  by GNU (ELF) + LLVM (ELF, Mach-O) objdump; GNU objdump on Mach-O
  differs -> `link_check.rb` refuses it. ELF thread-locals have no `O`
  kind. Sanitizer builds add writable data: link check runs on `plain`
  only. macOS ASan has no LeakSanitizer.
* RT flags (`SMLM_FREESTANDING`) hide libc headers (`-nostdlibinc`):
  `-ffreestanding` alone does not. Compiler headers stay visible
  (`<stdckdint.h>`, `unreachable()` in `<stddef.h>`). They also hold
  `-fno-strict-aliasing` (c-style.md): a new build of RT sources (a
  port's) takes the whole set; nothing fails w/o it.
* `runtime/` CMake builds tests only w/ `SMLM_HOST_TESTS=ON` (Makefile
  sets it); a test binary run by hand gets no `ASAN_OPTIONS` (CTest sets
  them).

* Fuel payment + dispatch as compiled (Thumb-2 ports: an547, alif-hp,
  nrf54l15): `runtime/ports/arm-m/step_code.rb` (`step_code.cmake`; tests
  `step_code_<strategy>`, optimized builds only): >= 1 `subs` + `blo` (or IT
  blocks on `hs` up to the jump to the next step: NOP) w/ the window in a register
  per opcode, no price compared and then subtracted, no
  call for an opcode's row or price (the generated lookup is always inline: Espressif's clang leaves
  the call otherwise, an engine 3x the size), on each strategy's archive; nrf54l15's switch loop: next opcode's load falls
  through to `tbh`. Fails for switch/goto -> usually the hot state's address
  went to a function compiled out of line, which puts slots, PC and window in
  memory for every step (slot base + PC + window loaded from adjacent `[sp,
  #..]` in each step; look for the `bl` handed that frame offset): pass the
  function what it needs, or always inline it. For tail -> the swiftcall
  probe failed (`smlm_tail_swift_builds` in `CMakeCache.txt`).
  goto's sizes grown by 3-4 at once -> the steps move the PC between two
  registers again, which the asm statement of `GOTO_NEXT` prevents (the one
  inline assembly of `src/` + `include/`: test `inline_asm_chokepoint`).
  Step size: machine instructions of MOV, ADDOI, JNZ (taken), LDF, entry to
  the jump to the next step, +-1 of `SMLM_STEP_SIZES_<strategy>` in
  `runtime/ports/an547/CMakeLists.txt`; seeds `step_size_seed_<strategy>`. A
  step grew or shrank on purpose -> state the count the test prints, same
  commit. Shortest way that writes a slot / reads the delta, no call; a run
  agrees (QEMU `-accel tcg,one-insn-per-tb=on -d exec,nochain -dfilter
  <switch_call range>`: one line per instruction).
  Core w/o a borrow flag (Xtensa, RISC-V): toolchain file sets
  `SMLM_NO_BORROW_FLAG`, payment = compare + subtract; host twin
  `test_process_own_sqrt`.
* Stack bound (bare-metal firmwares): rules `runtime/ports/arm-m/stack_bound.rb`
  (ELF reader `stack_elf.rb`; what a core's code says = a reader per core, by `--mcpu`:
  `thumb_code.rb`, `hazard3/riscv_code.rb`, both w/ `functions`, `frames`, `flows`,
  `findings`, `addresses`, `entries`, `exception_frame`, `entry_findings`),
  wired by `stack_bound.cmake` (`smlm_stack_bound(<fw> MCPU VECTORS STACK
  [SWITCH] [IR <target>...] [SEED])`) as a build step writing
  `<fw>.stack` beside the ELF (written only on success, so a refused
  firmware is rechecked); reads
  `.stack_sizes` (`-fstack-size-section`, set in the ports'
  `toolchain.cmake`), `llvm-objdump --mcpu=` (without `--mcpu` FP
  instructions decode as `<unknown>`, refused as `undecoded_code`), the
  vector table, and `<target>_stack_ir` (a target's sources as text IR;
  `IR`: the runtime archive linked, default `smlmicro`) for musttail +
  constant tables. Rules: `recursion`, `unproven_tail_cycle`,
  `undeclared_indirect`, `undeclared_target`, `unknown_goto_targets`,
  `label_without_goto`, `ambiguous_caller`, `missing_stack_record`,
  `unknown_stack_write`, `undecoded_code`, `branch_into_function`,
  `stack_below_bound`. Seeds `nrf54l15_seed_stack_<rule>` (ctest builds
  `<seed>_stack`, expects the rule); of dispatch
  `nrf54l15_seed_steps_<fault>` (`arm-m/seed_steps.c`: a tail + a goto
  interpreter; `none` accepted); the same on RISC-V `virt_seed_{stack,steps}_<fault>`. No
  firmware needed: `ruby runtime/ports/arm-m/test_stack_bound.rb`.
* Stack bound, RISC-V (`hazard3/riscv_code.rb`; its seeds `riscv32_seed_code_<fault>` =
  `riscv32/seed_code.S`, bound of `none` known): walks every way w/ the stack's height; most
  taken = frame, >= the `.stack_sizes` record (`misread_frame`); a jump out w/ frame held is
  refused, but after `la sp` (= a call). `jr` = switch, goto or tail call alike: a constant
  table that a relocation names tells, else reader says `:either`, `told_apart` asks the IR of
  the function's own source file -> give `IR` every target w/ a switch (`undeclared_indirect`
  otherwise). Only a handler ends in `mret` (`wrong_return`). Asm entry: `.type @function` + `.size`,
  `la sp` first on every way, no `.word` inside, ends in a jump or return, every address by a
  relocation (another section or `.option relax`), no `mepc` write, `mstatus` only cleared + put
  back from the register it was read to.
  Nested priorities: `INTERRUPTS <entry>,<table>` names the one entry that lets
  a higher priority in, `hazard3/trap.S`, held instruction by instruction to `InterruptsEntry#form`
  (`other_entry`: change both; only the frame's size is free; seeds `riscv32_seed_entry_<fault>` =
  `riscv32/seed_entry.S`); its frame + the deepest handler count once per priority of `PRIORITIES`,
  which it needs; nothing a trap reaches writes `mtvec` or the controller's priorities + thresholds; the entry's handlers = plain functions, every other trap = the exception's. Traps = a table of >= 12 `j`; exception's handler =
  a stack of its own (`SWITCH`) or none. Never
  link `--relax-gp`: lld writes its own relocation kinds 256.. cut to 8 bits, so a
  gp-relative address reads as kind 0, none (`__global_pointer$` is refused); kinds 2, 3 = an
  address within 2 KB of 0, as an undefined weak symbol's.
* Stack bound, dispatch strategies: every one followed. Tail: a function
  whose every pointer call in the IR loads from a constant table, which the
  linked function addresses, or from a parameter it was handed such a table in
  (32-bit Arm's steps), reaches the functions the linked table holds. A
  parameter holds what every call that may reach the function passes there
  (`handed_tables`, a fixpoint over the IR), trusted only w/ every call known
  (`every_call_known?`): function `internal`, one linked function of its name,
  one name in the image, no target file line names it, each branch to it in the
  disassembly from a function whose IR names it + shows all its calls. Anything else passed, an altered address too, or a call not
  known -> `undeclared_indirect` (seeds `altered_table`, `declared_step`,
  `aliased_step`, `branched_step`); a table stored, held in data, handed to assembly or an
  unknown call, or an entry read out of it -> no dispatch table,
  `undeclared_target` (`kept_table`, `assembly_table`,
  `unknown_call`, `entry_read`)
  (no `stack_targets.txt` line; inline asm in it -> needs one, and in a
  step's cycle is refused); a cycle of `bx` passes only when every IR
  call that can close it is musttail, `blx` in it = `recursion`. Goto:
  `mov pc, rN` stays in its function (no frame) and needs label words of
  that function in the image (`ABS32` on a section symbol). Another
  strategy's bound: configure w/ `-DSMLM_DISPATCH=switch|goto|tail`.
* Stack bound traps: a new call through a pointer, or inlining moving one,
  fails with `undeclared_indirect` naming the function: add its line to
  `runtime/ports/arm-m/stack_targets.txt` with every target. A linker
  script with `--orphan-handling=error` must place `.stack_sizes`. The
  nRF54L15's stack sizes (`nrf54l15_sections.ld`) are the largest bound
  rounded up to 512 bytes; when a bound passes its stack, raise the size.
  Trap (`undeclared_target`): an address is taken only where a relocation
  of a loaded section, outside the vector table + the dispatch tables
  (which only their dispatchers address),
  names a function symbol (`ABS32`, `REL32`,
  `TARGET1`, `THM_MOVW_ABS_NC`, `THM_MOVT_ABS`; `THM_CALL`, `THM_JUMP24`,
  `THM_JUMP19` are calls), so `smlm_stack_bound` links with
  `-Wl,--emit-relocs` (kept in unloaded `.rel.*` sections; the loaded
  bytes are unchanged). Never scan bytes for addresses: a `.rodata`
  switch table word (`0x00010201`) and a pair of Thumb halfwords
  (`ldr.w r0, [r9]` = `0x0000f8d9`) each equaled a function's address.
  Refused (exit 2, plain message): an ELF w/o relocation sections for a
  loaded section, RELA, a loaded (dynamic) relocation table, a relocation
  kind in neither set (add it to `ADDRESS_KINDS` or `BRANCH_KINDS` w/ a
  comment naming it), code named by a section symbol or label other than
  a label's address in a word. Not seen:
  an `adr`/`add pc` address an assembler resolves in its own section.
* Stack bound exception frame: 172 bytes = `PushStack` (Armv8-M
  ARM DDI0553 B.z, E2.1.335, p. 2061: 0x20 + 0x48 FP caller + 0x40 FP
  callee with FPCCR_S.TS, frame pointer aligned down to 8; PDF SHA-256
  468594b2...7a72).
* Nordic documents as PDF w/o sign-in: `docs.nordicsemi.com/api/khub/maps`
  lists title + map id; `.../maps/ID/attachments` lists editions (name, id);
  `.../maps/ID/attachments/AID/content` = the file. Reset tables: read the
  page as a picture, `pdftotext` shifts the columns. Alif: datasheet +
  DevKit guide open at `alifsemi.com/download/CODE`, reference manuals
  (`AHRM...`) redirect to `/no-access/` w/ status 200.

* **In a page (design 51).** `runtime/ports/page/` = the drawn board: `page.h` = the
  module's functions (all it exports; clock = all it imports), `page.c` the port,
  `board_pico.c` its table (contacts = `ports/rp2/pico_contacts.h`, the one list that
  `rp2/board_pico.c` is made from too, rows of `rp2/board.h`). Parts: `place.c` = the one rule (pure; tests = `spec/page/cases/parts.dl` via `tools/gen/page_vectors.rb`),
  `bench.c` = devices of the program from `smlm_health_device`, `light.c` = light + buzzer
  from the pin's wave, `i2c_pair.c` = the port's side of `bus/i2c.h` + which part is at an
  address (an exchange takes no time), `ssd1306.c` = a screen's chip, `hand.c` = button + potentiometer + the port's side of `input.h` /
  `analog.h`, `strip.c` = color LEDs from the bytes on their line, `led_line.c` = that line: the
  generator that the rows of `rp2/board.h` name, whose frame ends at the first run behind its
  time (`smlm_page_led_line_serve`), `dht.c` = a DHT11's + DHT22's answer (pure; the runners'
  `runner_pulse.c` has it too), `pulses.c` = the recorder that the rows of `rp2/recorder.h` name + the
  sensors on its lines: a turn ends on the page's clock (`smlm_page_pulses_due`), reported by the
  first run behind it (`smlm_page_pulses_serve`). `clockwork.h` = what goes on by the page's clock between two runs (`serve`, `due`, `end`): one list in each `board_NAME.c`, which `page.c` goes through. The micro:bit's: `microphone.c` (a quiet room, a clap, a made-up voice while a
  recording is taken: `greeting.c`, from formulas), `loudspeaker.c` (its levels go to the page, `web/sound.ts` plays them; opened by Run alone), `air.c` = texts + voices of the radio, answered by `parrot.c` (the runners of `voice` + `radio` have it too). `panel.c` = a HUB75 panel's LEDs from the driver's list of transfers (pure), `panel_line.c` = the block of `pins/hub75_block.h` that the page has, `matrix.c` = LEDs on rows + columns of pins, told a round at a time (pure). A drawn board = its own module: `board_NAME.c` (table by the board's own `*_contacts.h`) + `PAGE_BOARDS` (`Makefile`) + a row in `page.cmake` (chip's dir, pins, arena's file, lists' dir) + `board` in `spec/page` + a row in `web/build/boards.ts` w/ its drawing + a picture (`Picture` of `web/picture.ts`; only parts of its own -> `own_parts.ts`) in `PICTURES` of `web/player.ts`. New part: model in its own file + entry in `board_NAME.c` + driver in
  `page.cmake` + case in `test_parts.c` w/ a seed (`host_tests.cmake`) + an example in
  `check_page.rb`. A chip's model is shared w/ the runner (design 51, "Parts"). Same C natively:
  `test_page` (board w/ programs), `test_parts` (models + rule), `test_page_pulses` (the line), `test_page_talk` (the made-up voice + the parrot), `page_runner_BOARD IMAGE FUEL RUNS
  [PROJECT [LIBRARIES [T:DEVICE:WHAT:VALUE]...]]` (PROJECT = the toml's name in a line + what
  `smlmc build --places` wrote, `-` for none; LIBRARIES = bits `1 << code` of `library`, a hand
  sets WHAT = code of `takes`). `page_words.c` = `smlm`'s words (`tools/smlm/program_words.c`,
  `places.c`) by the firmware's report (`readymade/report.c` -> `slot_report.c`). `make page-module` ->
  `$(BUILD)/runtime/page/ports/page/page_BOARD.wasm`; `make check-web` = it against
  `page_runner_BOARD` in Node (`check_page.rb`; natively alone in `check-end-to-end`), and every
  forbidden sample in it (`page_forbidden.c` writes them w/ the words wanted,
  `web/test/page_forbidden.mjs` compares; `page_pico_test_role.wasm` judges in role `test`). Needs
  `wasm-ld` (Homebrew `lld`), Node, `make fetch-web` once per BUILD. Sizes + times:
  `node web/test/measure_module.mjs MODULE IMAGE`. New export -> `page.h` +
  the list in `web/test/check_module.mjs`. Traps: `switch` = fastest dispatch there; 128-bit
  products call `__multi3` (compiler-rt); clang links wasm by `-fuse-ld=PATH`, ignores
  `--ld-path`; `smlm IMAGE` on a host
  has no board's table (`need_kind_unknown` for blink), and `app_runner_*` reads none
  either.
* **What the page and its workers say** = `spec/page/page.dl` (parts + what places each, what each
  shows + takes, start answers, messages, link). C: `smlm_page.h` via `gen.rb c`
  (`smlm_tables`; `page.h` includes it). TypeScript: `ruby tools/gen/gen.rb typescript DIR` ->
  `page_tables.ts`: `constants`, a type + object per table, `partByCode`, `RunMessage`...,
  `ToBoard`/`FromBoard`, `ToCompiler`/`FromCompiler`; Node reads it as it is. New message or
  field: `message`, `answer`, `field` (+ `of`, `many`, `most`), an exchange in
  `cases/exchanges.dl`; `test_page.rb` also steps every conversation of 6 messages; a new constraint needs a broken variant in `test_page.rb` (it checks).
  New kind of device in `basis/kinds` -> a `kind` row, new library w/ `type ... = Pulse.line` ->
  a `library` row (the test fails until then); a library that makes another part of a kind
  that has one (`tone`) -> a `library` row too, and the test's list. A table that a
  field chooses from must be in `PAGE_MESSAGES` (`tools/gen/tables.rb`) or the generator refuses.
* **The page itself** = `web/`; `make web` -> `$(BUILD)/page-site`, static files only (once `make fetch-web`).
  Look at it: `python3 -m http.server -d $BUILD/page-site 8000`, any file server (a `file:` address loads no module or worker).
  `index.html` (`{{NAME}}` = a part that the build puts in), `page.css` (the look), `board.css` (that of the boards), `held.ts` (a plain script before the first control: keeps presses until the page's code hears them, says so where it never comes), `page.ts` (the landing page: list, link, figures),
  `player.ts` (what runs programs in any page: wiring of editors, Run, board, console; `Page`, `Player` = its interface; its markup = `playerOf` in `build/player.ts`, its programs = what has a `.program` there; `begins` = a program runs when chosen, or by its Run; a page w/ it: `page.ts`, `tutorial.ts`), `workers.ts` (made, ended),
  `bench_words.ts` (the parts' names), `pointer.ts` (a line + its part marked together), `seat.ts` (which board is drawn + its worker, ended w/ it), `runs.ts` (page's side of the conversation: run numbers, one `ask` at a frame; a board that answered once and is silent for
  `MOST_SILENT_SECONDS` -> `silent`), `desk.ts` (each program's two texts: shipped, visitor's, put back), `editor.ts` (a clear
  `textarea` over the same text drawn; marks, bars for signs unseen), `paint.ts` (text -> pieces by line, shared w/ `build/paint.ts`),
  `texts.ts` (localStorage; a program's name -> its files'), `link.ts` (two texts <-> the address after `#`; every bound of a link), `sharing.ts` (its button,
  field, what is said of a link), `opening.ts` (the address followed, at load + at `hashchange`; the refusals' sentences), `builder.ts` (page's side of the compiler's conversation: one build at a time, a new worker after
  `too_deep`, an error or `MOST_SECONDS`) <-> `compiler_worker.ts` -> `compile.ts` (one build -> `built`/`failed` w/ marks) -> `compiler.ts`, `board.ts` (worker's
  side: loop, clock, pause; `Around` = its clock, timers, answers, so a test gives its own),
  `board_worker.ts` (the same on a real worker), `picture.ts` (what every board's picture has; colors), `pico.ts` (its parts on the bench + their wires), `own_parts.ts` (a board w/ only parts of its own), `interstate75w.ts` + `wall.ts` + `led_wall.ts` (that board, where all lies, its LEDs on a canvas), `microbit.ts` + `face.ts` (that board, where all lies), `pointing.ts` (what a pointer is on, for every picture),
  `wiring.ts` (where all lies, unit 0.1 inch; a wire's way; shared w/ the build), `hands.ts` (two buttons by pointer, key or the board's letter; turn, sliders),
  `programs.ts` (the last example asked for comes, each fetched once),
  `teller.ts` (for a screen reader: `#shows` = each part now, `#voice` = what is new, paced; `console.ts` tells it all that it prints),
  `text.ts` (the one funnel for foreign text; the build refuses `innerHTML` + its like), `console.ts`, `marks.ts`, `figures.ts` (the three figures below). `web/build/site.ts` = the build: `drawing_BOARD.ts`
  the pictures (`shapes.ts`), `release.ts` what is said of the release + the links to the repository (from `SMLM_RELEASE` alone), `examples.ts` the list of examples (tab, sentences), `boards.ts` the boards: contacts compared w/ each one's header, TypeScript -> JavaScript,
  `origins.ts` refuses a file that names another site (in `index.html` an `https:` link too, but `<a href>` to the repository, `{{source}}`). Tests in `make check-web`:
  `web/test/conversation.mjs` (both sides + the real module on a clock of its own; each example under
  a hand against `page_runner_BOARD`, the native board),
  `web/test/site.mjs` (seeded faults of the build), `web/test/editing.mjs` (texts, marks, the compiler's worker in a thread:
  `web/test/compiler.mjs`; needs `BUILD/page-site` alone),
  `web/test/link.mjs` (a fragment for each case of `spec/page/cases/links.dl`; fuzz `web/test/fuzz_link.mjs`, longer in `make soak`
  where Node is; needs `BUILD/page-site` alone), `web/test/keys_and_voice.mjs` (the editor's keys, what is said and how often; the same need); `web/test/seeded.mjs` = a site's module w/ a fault.
  `web/test/browsers.mjs` = the wiring of `player.ts` + `page.ts`, in 3 engines at 1440 + 390 wide, ~1 min
  (once `make fetch-browsers`; `SITE=... PLAYWRIGHT=BUILD/external/playwright-core-* node --test --test-force-exit web/test/browsers.mjs`; missing engine -> skipped, "not run"):
  `internet.mjs` = the one server a browser reaches (proxy; lists files asked + strange requests), `visitor.mjs` = keys, pointer, `until`; `PAGE` lies below a path, `/sml-m/`, as at the repository's static pages; `holdBack(file)` = a slow connection; `change(file, fault)`; new drive -> `DRIVES`. A Mac's WebKit = `webkit_view.js` (JXA, `osascript`): real NSEvents to a `WKWebView`
  off screen, needs nobody logged in; Playwright's WebKit does (`applicationDidFinishLaunching` never comes else). Traps there: no display -> no `requestAnimationFrame` (timer stands in); a view in no window is
  `hidden`, so the board pauses; a text focused by Tab has its caret at the start in WebKit, at the end elsewhere;
  a stream's answer is no longer the click's own work there, so no copy after it (`sharing.ts`); a second load comes from the cache, so files are counted in a fresh visitor; a page that still scrolls moves under a click. `budget.mjs` = bytes by gzip (`site.mjs`). The site's build runs the page's compiler over every example: another image than `smlmc`'s -> "stale".
  A place of a diagnostic = numbers beside the text, never read out of it: `Cli.outcome.places` (`Toml_table.refused` for a project file), `sink_about` in
  `smlm`'s words -> `words_about` of the module. An example's project file for its drawn board (`board` in `examples.ts`) =
  `web/examples/NAME.toml`, its program = `examples/NAME/NAME.sml`; `make page-parts` builds each such file.
  Others' notices: `make page-notices` = `tools/archive/site_notices.rb` -> `notices.txt` in the site: `page_BOARD.map` + dune's
  packages + the pinned sources of `wasm_of_ocaml`'s runtime, against `parts.rb`; `has no notice here` / `terms that are not
  known here` -> a row there (`grants:` = the source's own words). `test_site_notices.rb` (`check-web`) leaves each part out.
  Trap: never run it, its test or `archive.rb` on a BUILD that is building: `ninja -t deps` cuts `.ninja_deps` at a half-written
  record (`does not say what X.obj was made from` -> delete `.ninja_deps` there, build again).
  Trap: another `js_of_ocaml` in the switch -> `JS_OF_OCAML_VERSION` + `ZSTD_VERSION` + hashes in the Makefile w/ it.
  New example -> that file, a row of `web/build/examples.ts`, its hands in `conversation.mjs`; lines <= 77
  letters (75 in a program of more than 12 lines) or the page scrolls them sideways. New part in the
  picture -> a place in `wiring.ts` (a wire for each contact), a drawing in `drawing_pico.ts`, a word in
  `WORDS` (`bench_words.ts`), its reading in `reads` (`board.ts`), how it shows in `pico.ts` + in words in `WORDS` (`teller.ts`) (tested on
  `web/test/elements.mjs`, stand-ins for a browser's elements). Traps: the policy allows no inline
  style or script (set SVG attributes, not `style=`); a tap can be shorter than a program's look at a button
  (`SHORTEST_PRESS_MS`); a fault names its process only w/ the places that `run` carries; a timer of 0 ms waits ~4 ms once
  nested, so work due at once goes through a `MessageChannel`.
* **The guide on the site** = the files of `docs/` in the list `web/build/guide.ts`, a row each: `file`, `at` (address below the site's, `section/words/`, stays once published), `title`, `description`.
  New page -> the file + its row + a link to it from another page (else "no page leads to"); every `.md` of `docs/guide` + `docs/language` has a row. Opening pages: `docs/README.md` (`learn/`),
  `docs/language/for-programmers.md`, `docs/boards.md`, `docs/tutorials.md`, `docs/language/README.md` (`reference/`).
  A link names a file, relative, as on GitHub (`web/index.html`: from `docs/` on); no page -> the repository. `markdown.ts` = the reader, few forms, refuses others w/ `FILE:LINE`
  (no italics, no HTML, no quotation, no rule, no bare address; `` ` `` for a word meant as such); `pages.ts` = links, anchors as GitHub's, bar, `sitemap.xml`, `CNAME`; `letters.ts` = the name's shapes, both templates;
  `web/guide.html` + `guide.css` (over `page.css`); `refusal.ts` = the build's one way to fail. The site's address: `ADDRESS` in `release.ts` alone. Tests: `web/test/guide.mjs` (needs `BUILD/page-site` alone), a drive in `browsers.mjs`.
* **A tutorial w/ the board in its page**: `docs/tutorials/NAME.md` + its row w/ `board:`. A step = a `##` section w/ one block `` ```sml FILE.sml `` (the whole program);
  its project file = the last `` ```toml FILE.toml `` up to there (say it again only where it changes). Nothing else is written for the site. `web/build/steps.ts` reads them, `step_images.ts` has `smlmc` build each (`make page-parts`;
  a step that does not build is said w/ `FILE:LINE`), the site builds them again w/ the page's compiler (other bytes -> "stale"). A program's name = `ADDRESS/N/FILE`, under which the reader's text is kept: a step put in between moves the later ones' names.
  New step -> its play in `web/test/plays.mjs` (rows `[MS, does | sees | hears | pictured, ...]` in the order of time; `hears` = whether the speaker played in the 100 ms before; a panel `sees` `{ panel: { "35 16": WHITE } }`, LEDs by column + row; the micro:bit's LEDs `{ col1: ["00100", ...] }`, five rows, 1 = lit, by the first of their pins), a picture `![what is to be seen](pictures/NAME-N.svg)` in its section, `web/test/tutorials.mjs` (needs `BUILD/page-site` + `bin/smlmc`), which
  fails w/ the right picture in `BUILD/page-site-check/tutorials/`: look at it, copy it to `docs/tutorials/pictures/`. `drawn.mjs` = the picture, from the page's own drawing of each board (`BOARDS` in `tutorials.mjs`) over stand-ins + the rules of `web/board.css` (the look of every drawn board).
  The panel of the Interstate 75 W is a canvas in the page (`web/led_wall.ts`), so there its LEDs are shapes of the SVG, in the same lights. `meeting.mjs` = both sides of a run on a clock of the test's own, shared w/ `conversation.mjs`. A change of the Pico's drawing or of its rules makes every picture stale.
  On the site a step = its program (the block in the text is the editor), Run, its board, what it says: markup `stepIn` in `build/player.ts`, put there by `pages.ts` (`blockIn`); look = `.try`, `.place` in `guide.css`. The picture `NAME-N.svg` of the section stands in the board's place, wherever the text has it;
  from it `kindOf` tells `high` + the sliders' room (`one-slider`, `two-sliders`, `one-clap`: a new part that is moved by a slider or a button -> there). A `toml` block is the editor of the first step that has it; later steps have the file folded (`details.project`). One `#stage` (the board) a page: `web/tutorial.ts` puts it into the step that has started. `.refused` on a `.try` = its Run ran nothing: the words stand on Run; `--covered` = what both take of the window's foot, which the page's `scroll-padding` keeps clear.
  A step w/ a screen: its picture is what holds the glass's words (`sees` compares numbers alone), so `pictured` comes after what the hand did.
  A page on a part = the same, address `tutorials/parts/NAME/`. The hub `raspberry-pi-pico-projects.md`: a new project or tutorial -> a row there; its column "Seen on a board" is held to `docs/tried.md` by the row's link to `examples/NAME/`.
* **The published page** is <https://sml-m.org/>, GitHub's static pages by the file `CNAME` of the site (<https://stass.github.io/sml-m/> leads on to it), up before the release by the owner's word (what it was
  built from: tracker `page_hosting_and_address`). It does not follow `master`: each publication replaces the
  files of branch `gh-pages` w/ those of a checked build (`make check-web`). The owner reports that it works on mobile,
  w/o saying which phone or examples; the trial by hand of step 4 is still owed.
* **The day of the release: the page.** The owner does it, or says to. The page of the release leads to it, so the release comes first.
  1. `SMLM_RELEASE` in `runtime/CMakeLists.txt` -> `0.1`. The page follows by itself (`make web`): head, download, links to tag `v0.1`.
     The Markdown pages do not: `git grep -n -e '0\.1-dev' -e 'no download' -e 'nothing released' -- README.md docs` finds what they say; read README's "Status" too.
     Commit; tag that commit `v0.1` (`web/build/release.ts` expects `v` + the version); push `master` + the tag.
  2. In a clean checkout of the tag `make archive`, on an arm64 Mac + on an x86-64 one (an untidy tree puts `+changes` in the name).
     On GitHub a release of tag `v0.1` w/ both archives + their SHA-256. The page links to `releases/tag/v0.1`, and the guide's
     first page asks for the file's address and its 64 digits, so both stand there.
  3. In the same checkout, a fresh `BUILD`: `make fetch-web fetch-browsers`, `make check-web`. Never from later sources: `-dev` says "Nothing is released yet".
  4. See it below a path: `mkdir -p T && cp -R BUILD/page-site T/sml-m && python3 -m http.server -d T 8000`, then
     `http://localhost:8000/sml-m/` w/ the slash. By hand in Safari, Chrome, Firefox + on a phone: each example, one game.
  5. Branch `gh-pages` of the repository = the files of `page-site` at its root + an empty `.nojekyll` (GitHub then serves the files as they are),
     nothing else; push it. Settings, Pages: Source "Deploy from a branch", `gh-pages`, `/(root)`.
     Address: `https://sml-m.org/`; the site's `CNAME` stays among the files, else the domain is lost.
  6. There: the first example blinks, a shared link opens in another browser, every link of the foot + "SML/M 0.1" leads somewhere.
     A later change of address breaks the links that people shared, unless the old one stays.
  7. The next commit takes the next `-dev` version.
  A later version of the released page = steps 3 to 6 from its own tag, the whole branch replaced.
* **The compiler in a page** = `compiler/page/` (bytecode of `Cli.run`, dune profile
  `page` alone) -> `make page-compiler` (`wasm_of_ocaml`) -> `web/compiler.ts`
  (typed; the answer for a stack that ended). `make check-page-compiler` (in `make
  check-web`, never in `make gate`): `tools/check/page_compiler.rb` builds every
  program of the tree and 200 of `Program_gen` (`compiler/test/generated_programs.ml`, fixed seed; texts in
  `$BUILD/page-compiler/compared/generated`) with it and with `smlmc`, same status, words, bytes (~60 s), after
  `Checked_int`'s cases run in WebAssembly;
  times in `$BUILD/page-compiler/compared/runner.out`. Needs a switch with
  `js_of_ocaml` + `wasm_of_ocaml` + `qcheck-core` (`DUNE=`, `WASM_OF_OCAML=` with `opam exec
  --switch=...`), Binaryen, Node (`NODE=`). Traps: `int` = 31 bits there and so
  everywhere in the compiler (`lib/checked_int`, [OCaml guide](ocaml-style.md)): a
  build that says "more than the 31 bits" = find it with `OCAMLRUNPARAM=b` in a test,
  widen the type; a literal too wide fails only `make page-compiler`; the stack's end
  is a JS `RangeError` that no OCaml handler sees, and the module is dead after it (a
  second `import` gives the same one: end the worker); a walk over blocks, functions,
  instructions -> a list, `Depth_first` or `Components`, never recursion or
  `List.fold_right`. To see who recurses: build with `--debug-info`, raise
  `Error.stackTraceLimit`, print the `RangeError`'s stack.

## Playbooks

* **Write a test program by hand (C).** `runtime/test/assembly.h` (linked by
  `smlm_test_base` + `smlm_unit`): `smlm_asm_t p = { .size = 0 };`, one call
  per instruction, `smlm_op_ldf(&p, a, b, shape, index)`; bytes = `p.bytes`,
  count = `smlm_asm_finish(&p)` (deltas are written there, not before).
  Never count units: `smlm_asm_here(&p)` = label at the next instruction,
  `smlm_asm_label` + `smlm_asm_place` = a target further on,
  `smlm_asm_pc(&p, label)` = the PC to expect or a function's entry,
  `smlm_asm_next_pc(&p)` = that of the next instruction (a root map's). A
  label holds its program's address: do not copy a program that has labels.
  Slots 0-255; LDW takes the width
  itself. Declarations come before statements (a warning is an error): a
  label and what is made from it (function table, root maps, sections) are
  declared first, assigned after the calls. Malformed on purpose: `smlm_asm_malformed_place(&p,
  label, units)` = a branch target before PC 0. isa/yield as an app
  returning a value: `smlm_vector_yield_app` (vectors.h). Mistake (wide operand, label w/o place or of another program) aborts w/ message; number
  as label or missing operand does not compile. Functions =
  `smlm_ops.h`, generated by `tools/gen/c_ops.rb` from `spec/isa`, the one
  place with the layout. An opcode chosen at run time: `if` over the
  functions (test_object.c `emit_element`), a table of them
  (`test_step_array_of_each_length`), or, an opcode as a value,
  `smlm_op_any` (test_schedules.c `random_program`; none that names a shape
  or descriptor). A vector w/ one operand changed: write its program w/ that
  operand a parameter, check the copy w/ `smlm_vector_is(name, &p)`
  (test_process.c `write_regions`). Example with functions + root maps:
  test_object.c `turns_fixture`. Encoder's own tests: `test_assembly.c`.
* **Add a spec case.** Facts in `spec/<name>/cases/`, or an edit of a base
  case where the suite derives cases: `budget` (`BROKEN` table in
  `test_budget.rb`: `set`/`drop`/`add` text beside expected findings),
  `image` (`derived` helper over `cases/base.dl`; form-rule images in
  `samples.rb` `FORMS`), `isa` (one-edit derivations of base programs,
  named in `samples.rb` `SAMPLES`: `recode`/`cut`/`reslot`/`rerole`/
  `text`; a refused program has no finding, assert its `refusal` rows +
  `first_refusal`; a new program case file -> `PROGRAM_CASES`). Samples
  + program cases become RT admission vectors automatically. Test asserts the complete findings list. Trap: Strata
  skips relations downstream of a finding (R50), so expected findings
  stop at the first unclean node.
* **Add a core IR place holding a block** (a computation, rule, join or
  tree field with nested code). List it in `Core_tree.sub_blocks` +
  `Core_ir.map_sub_blocks` (role `Guard` or `Body`); operands it reads in
  `Core_tree.own_uses` + `Core_ir.map_operands` (Core_ir rebuilds every
  computation: only it may rebuild a sealed one). Every walk into nested blocks
  (`bindings`, `uses`, `rewrite`, `Core_check.roles`, `One_continuation`,
  `Known_closures`, `Arity_raising`, `Combinator_expansion.direct`,
  `Match_compile`) follows. Still per kind, by design, so check each
  by hand (a new constructor fails to compile there; a new field only
  where the record is built whole): `Core_check`'s scope + typing,
  `Core_print`, `Ssa_build`'s translation, the renaming copies
  (`Arity_raising.copy`, `Combinator_expansion.block`,
  `Match_compile.guard_copy`), `Leaf_uses` (program order fixes
  Layout's object-type numbering).
* **Add a Basis function that takes a function.** Only apply it: `fun app f
  xs = let fun loop [] = () | loop (x :: rest) = (f x; loop rest) in loop
  xs end`, never `f` as an argument of the function itself or a helper; to
  reuse another Basis loop give it a `fn` that applies `f` (`Array.app`
  through `appi`: one more call per element where no code is given).
  Another name for one = `val`, not a `fun` that hands `f` on. Else
  test_functions_as_code's `basis` case names it; an exception goes in
  its list w/ the reason. Then its row in test_basis (type, values) +
  test_smlnj's classification; a line moved in `basis/` moves the places
  test_basis states.
* **Add a constraint.** `forbid` + a case/variant that fires only it +
  README row; state-machine spec: a `variant_*.dl` rules file.
* **Add a model.** `<Module>.tla` + `<Module>.cfg` (PASS) +
  `<Module>_broken_<what>.cfg` (each fails w/ one named property) + rows
  in `run.sh` `CHECKS`.
* **File tracker work.** Search first; `docs/track/AREA/ID.dl` = one item
  block; run `tools/track`; same commit as the work.
* **Close a gate.** Decisions in the subsystem's design file (alternatives
  considered; design 20 lists what the gate settles), model + cases where
  needed, specs aligned once, one external review, owner accepts, tracker
  item closed w/ note. `docs/gates/` notes are legacy: each is folded into
  its subsystem file, then deleted.
* **Set up an Alif DevKit for test runs** (once per board, attended; a
  person runs it, never a tool of ours). Alif's Security Toolkit is run
  as Alif's own program from its own directory outside every repo; none
  of its files, configs, generated packages or output enter a repo or a
  record. Start from a cold boot of a board under the factory boot table
  or the park image (no engine reads MRAM); any other state is out of
  scope (tracker `alif_setup_unknown_board_state`). Inputs: the park
  image `alif_hp_park.bin` from `make check C=alif-hp` (under
  `DIR/runtime/alif-hp/ports/alif-hp/`), its SHA-256 written down.
  1. In the toolkit's own settings, set its serial port to the board's
     Secure Enclave UART, the first channel of the board's USB bridge
     (the host's local notes name its device; the console is the
     second). Check: the toolkit's read-only device query answers and
     names part `AE302F80F55D5LE` and life-cycle state DM. Its first
     command after the Enclave sat idle may get no answer; the next
     works.
  2. Write, in the toolkit's application boot-table configuration, one
     entry and nothing else: the image file `alif_hp_park.bin` (a copy
     whose SHA-256 is the one written down), loaded to 0x5000_0000 (the
     HP ITCM's global address, E3 manual Table 9-1), booted on the
     M55-HP, unsigned. Check: no other image entry, and the device
     configuration is the toolkit's default.
  3. Before writing, the person confirms that the write replaces the
     whole application boot table: every entry now on the board goes,
     its application device configuration included, which this toolkit
     cannot build again. The board's earlier package is backed up
     outside every repo if it may be wanted.
  4. Generate the boot table with the toolkit's table generator, then
     write it with the toolkit's MRAM writer, over the Secure Enclave
     UART. Nothing else is written: no life-cycle, key, OTP or Secure
     Enclave update.
  5. Cold-boot the board (power cycle, or one J16 reset pulse). Check:
     the toolkit's boot-table read lists the one entry, loaded and
     booted on the M55-HP.
  6. Setup check: `ruby tools/board/alif_hp_setup_check.rb --config FILE
     --park DIR/runtime/alif-hp/ports/alif-hp/alif_hp_park.bin --logs LOGS`
     (config = the runner's), run after a cold boot and before any run: a
     run's load replaces the park image in ITCM until the next cold boot.
     Exit 0 + "set up" = the bytes in ITCM are the park image. "not set
     up" right after a cold boot -> repeat from step 1; after a run ->
     cold-boot and check again, write nothing. "no verdict" = its connect
     failed or read not clean; the chip may have been reset: read the log
     it names.
* **Build an app and run it on the engine**: `smlmc build bench/X/app.toml
  bench/X/X.sml x.img` (manifest = `compiler/lib/driver/manifest.ml` over `lib/kind/toml_table.ml` (the one TOML reader: bound, refusals w/ line), otoml:
  every key may be left out (empty file = one class `main`; no file = `Manifest.none`, the same image, refusals say there is no file); defaults = `class_default` in
  `spec/budget/budget.dl` -> generated `Budget`, `smlm_budget.h`; ring + registrations left out: settled in
  `Driver.ring_of`; heap left out: `Shared_heap` (`range`: equal share of `default_memory_bytes` for every slot that states none, after every other size, w/ the least heap; the image marks it, so the load settles it; a program
  built with no project file has 84,480 to 89,084 bytes, so a test that needs a small heap states it; the bench + differential runners give 4 MiB whatever the image says); refusal for a key left out: `Toml_table.refuse_without`; listing's first part = `project_listing.ml`, its
  tables copy into the file; tests `test/test_left_out.ml`, `apps.rb` `smallest_project_file`, `programs_that_need_the_share`; writes the class table + the table of restarts,
  whose image `smlm_load` refuses as unsupported;
  a new key = `app_keys`/`process_keys` there, leaving `idle_*_keys`, refusals via `refuse_key`, which finds the line), `smlm x.img` (exit 0, or 123 + the fault);
  `$BUILD/runtime/plain/test/engine_runner x.img FUEL OPTIONS` prints what the
  process returned (exit 4 + the reason once a run spends nothing); `bench/images.rb`
  + `bench/run.rb` build w/o a project file, so on the default sizes, and `bench_runner_*`
  runs `main` on its own memory, not the class's; `engine_runner_collects` = archive w/
  `SMLM_STRESS_COLLECT`, a collection at every point, each ending by moving the
  whole heap (`shift_heap()` in `object.c`; room beside the heap =
  `SMLM_SHIFT_ROOM`, layout field `heap_shift`), so a stale address never names
  its object; fuel + results as w/o it. The macro changes the layout structs:
  archives built w/ it define it for their users too (`INTERFACE`), and such a
  test compiles the test support itself (`differential_runner`), never links
  `smlm_support`; a mix fails to link (`smlm_objects_init` has another name). Test `test_object_moves` + seeds `*_kept`. Test:
  `compiler/test/end_to_end/apps.rb` (`make check-end-to-end`); QEMU +
  both boards: `arm-m/test_app.c`. Trap: a sanitizer-built `smlm-verify` beside `smlmc`
  fails every build (it writes to stderr).
* **Run a benchmark on the bench runner** (stopgap `bench_runner_stopgap`,
  until `smlm` starts a process w/ an object memory; design 16 "Host
  performance"). `runtime/test/bench_runner.c`, one binary per strategy
  `$BUILD/runtime/plain/test/bench_runner_{switch,goto,tail}` (archives
  `smlmicro_bench_<s>` = smlmicro's definitions, that strategy; never staged
  in `$BUILD/bin`). Start code (admission + verifier + fixed stack, scratch,
  4 MiB heap + refusal lines) shared w/ the differential runner:
  `runtime/test/runner_start.{h,c}`; image -> admission's sections:
  `smlm_image_sections()` (`src/admission.h`), also loader + smlm-verify.
  Steps: `make check-end-to-end BUILD=...` (or its first lines) stages
  `$BUILD/bin/smlmc` beside `smlm-verify`; trap: `smlmc build` refuses
  ("cannot run smlm-verify from smlmc's directory") when run from dune's
  build dir. Then `smlmc build bench/tak/tak.sml tak.img`;
  `gtimeout -k 10 900 $BUILD/runtime/plain/test/bench_runner_goto tak.img`
  -> one line `returned 00000016 fuel F heap_bytes 4194304 collections C
  objects_allocated uncounted` (exit 0, also for `faulted NAME`/`halted W`
  in place of `returned`: trap, a time counts only from `returned` w/ the
  check value; 2 refused: `refused at container: rule N` or runner_start's
  lines; 4 usage). Entry = function 0 (main). Collection on,
  `TURN_SIZE` per call, 64-bit fuel, no cap, no clock: the harness times the
  process + compares the value w/ the C version's (`bench/<b>/<b>.c`, count
  as its one argument, exit 2 on a bad count). Numbers = interim,
  interpreter only.
* **Count each instruction's starts** (`bench/starts.rb`; tuning programs
  only, a held-out name is refused): `make image-tools BUILD=...`, then
  `ruby bench/starts.rb $BUILD OUT [NAME...]` (all: under a minute on the
  Mac, most of it Tak) -> `OUT/NAME.starts`, a line `PC MNEMONIC A B IMM
  FIELD STARTS` per instruction of the image (absent operand 0, 0 starts
  listed too), written only when the check value is right and the
  starts add up to the run's steps. For a tool: `BenchStarts.count`.
  By hand: `$BUILD/runtime/plain/test/bench_counter --starts IMG`, also for a
  program that faults (never a held-out one). Each program runs at
  its smallest count. Tests: ctest
  `bench_counter_starts` + two seeds over `starts.img`
  (`bench_runner_images.c`), `bench/test_run.rb`. Timing builds: the runner's
  object without debug info must stay the same (`-g0`, `cmp`).
* **Rank instruction patterns** (`tools/isa-search/`; tuning programs only):
  `make image-tools BUILD=...`, then `ruby tools/isa-search/isa_search.rb
  $BUILD OUT [NAME...]` (all: under a minute, most of it Tak) -> `OUT/report.md`,
  the 20 runs of 2-3 consecutive instructions sharing slots that could remove
  the most starts (mean over programs; a bound; rows overlap, never add up).
  Report -> records repo, never read by a build. `patterns.rb` = what a pattern
  is (operand roles from `spec/isa`'s checked model: least span only, so words
  of an allocation, wide element or call's arguments past the first are unseen;
  branch targets from `instruction_layout.rb`),
  `words.rb` = an opcode in words, `isa_search.rb` = rows + report. The head
  names HEAD, not what $BUILD holds: rerun `image-tools` first.
  Tests: `make check C=isa-search`. Not in a report: what a set of rows saves
  together -> rerun w/ the compiler's switch on.
* **Find work that need not run** (`tools/avoidable-work/`; tuning programs
  only; after a batch of compiler or instruction changes):
  `make avoidable-work BUILD=... OUT=DIR [BEFORE=EARLIER_DIR]` (half a minute
  after the builds) -> `DIR/report.md`: share of steps in five overlapping
  classes (dead, known, settled, tested, constant), the ten places of
  each, + the change since EARLIER_DIR; `DIR/classes.tsv` = what a later
  BEFORE reads. Both -> records repo, `measurements/`. Some programs only:
  `ruby tools/avoidable-work/avoidable_work.rb $BUILD OUT [--before DIR] NAME...`.
  Classes are decided in `runtime/test/step_trace.c` (hook: `started` of
  `smlm_pc_counts_t`, counting build only); a new opcode = one word in its
  `effect_of()`, else the tracer does not compile. "a slot does not hold the
  value that was traced" = an opcode has the wrong effect there. By hand:
  `$BUILD/runtime/plain/test/bench_tracer --starts IMG` = `bench_counter`'s
  listing + a count per class; places: `traced_build.exe build SML IMG` ->
  `IMG.places`. Tests: `make check C=avoidable-work` (hand-counted images of
  `traced_images.c`, one seeded tracer per class, a pass off). `tak`
  is longer than a trace holds, so left out.
* **Bound an emission change by executed instructions before building it.**
  Per-PC counts (`bench/starts.rb`; the scripts named here read `PC COUNT`:
  `awk '{print $1, $7}'`) joined w/ `smlmc build --listing` (PCs
  global, `function N name: entry PC`) give what a change to jumps could remove: e.g.
  `records:measurements/2026-12-20-jump-threading-mac/threadable.rb` (JMPs
  a branch targets, JMP to JMP) and `measure.rb` there (per-iteration
  counts, interleaved timing);
  `records:measurements/2026-12-20-loop-rotation-mac/backjumps.rb` lists
  each executed backward JMP w/ the test it jumps to + that test's JNZ
  polarity. Traps: under `Chained` (the default `Tests_last` enters a loop
  by a forward JMP) every executed JMP on the five
  benchmarks is backward, but not every one is a loop back edge (a
  payload stub jumps back too); no JZ, so a loop whose top test exits on
  nonzero cannot be rotated w/o an extra instruction. A loop's test is not always
  its head: a first test known to hold is folded, `ADDJLT` goes past one, so
  jumps to the test stop looking like back edges; find loops as cycles, not by
  dominance (a fifth of these jumps is missed otherwise).
* **Run the runtime suites on arm64 Linux from an x86-64 host** (scripts +
  Dockerfiles: `records:measurements/2026-12-21-leaf-steps-no-frame-pointer/`).
  Plain builds: arm64 Ubuntu container (docker runs it through qemu-user
  binfmt; name `--platform` on every `pull`/`run`: a pull moves the local tag
  to the other architecture), `cmake -S runtime -DSMLM_HOST_TESTS=ON` + `ctest`
  as in `check-runtime`. Emulated clang + Ruby are far too slow: mount an x86-64
  root and run its clang w/ `--target=aarch64-linux-gnu` + the arm64
  `-resource-dir`, its Ruby as is; copy `tla/traces` from a finished host build
  over `spec/tla/run.sh`'s work. Sanitizer builds: compile in the container,
  run in `qemu-system-aarch64 -M virt` (container's file system as ext4 disk,
  distribution kernel): ASan does not start under qemu-user (`AddrIsInMem`
  check fails). ASan at `-O2` = `-DCMAKE_C_FLAGS_DEBUG='-g -O2'`: `-O0` hides the
  base-pointer trap above. Check `smlm_tail_preserve_none_builds` =
  `TRUE` in `CMakeCache.txt`. clang 20 to 22 need minutes per `interp.c`
  (tracker `interpreter_compile_slow_before_clang_23`). No macOS arm64 run.
* **Check the benchmark programs' results**: `make check
  C=bench-programs` (`bench/check.rb`: evaluator, image, C version vs
  `ORIGIN.md`'s check value, smallest count, no times; both groups). One
  program, once built: `ruby bench/check.rb $BUILD $CC NAME` (logs in
  `$BUILD/bench-check/NAME/`). `main`'s value by the evaluator:
  `$BUILD/compiler/default/compiler/test/evaluate.exe P.sml` (no step
  bound: give a deadline).
* **Add a benchmark program**: directory + `ORIGIN.md` (w/ `Harness:` line)
  + entry in `PROGRAMS` (`bench/run.rb`) + status in `bench/README.md`;
  its group = already drawn there, else its family's, else drawn by that
  section's rule. Size: smallest count < 2 s in the evaluator; larger
  source -> smaller port, checked once at the source's own size
  (`ORIGIN.md`), or, size kept, smaller arguments for the check only
  (`SMALLER`, `bench/check.rb`: Tak). A source shared by programs = a library
  dir (`library:` in `PROGRAMS`: `bench/components`, its `.sml` put ahead of the
  program's by `BenchRun.counted_source`, its `.h` included by the C version):
  a diagnostic's line counts from the library's first; by hand
  `cat bench/components/components.sml bench/rows/rows.sml > x.sml`.
* **Add, replace, remove or reject an optimization** (compiler, instruction,
  interpreter, scheduler, collector): same commit edits its row in
  `docs/optimizations.md` (plain words, mean, best, worst program, how found,
  record; not kept -> part 3 w/ a reason that can expire); recipes for the next
  one there, part 1. Open ideas = tracker, never there.
* **Time the benchmark set on a host** (`bench/run.rb`; tuning group unless
  `--group tuning,held-out`; held-out = whole group, any
  `--metric`, means only): after the steps above plus `cmake --build $BUILD/runtime/plain --target
  bench_runner_switch bench_runner_goto bench_runner_tail`, on the Mac
  `ruby bench/run.rb --build $BUILD --out OUT --clang
  /usr/local/opt/llvm/bin/clang --wasi-sysroot
  /usr/local/opt/wasi-libc/share/wasi-sysroot --wasm-ld
  /usr/local/bin/wasm-ld --wamr-bin T/bin --awfy
  /Volumes/Optaine/smlmicro-sources/bench/dl/awfy-8443f81.tar.gz --lua
  /usr/local/opt/lua@5.4/bin/lua < /dev/null` (`T` = baselines dir below;
  `--awfy` optional (w/o it the AWFY ports = unsupported); `--rounds N`
  default 5, `--min-seconds S` default 1, `--timeout SECS` per run,
  `--only a,b`, `--impls a,b`, `--probe-build P`, `--metric
  wall|instructions|cycles`, `--cpu N`, `--pmc-instructions EV`,
  `--pmc-cycles EV`, `--bg DIR`, `--erl`/`--erlc`/`--ocamlc`/`--ocamlrun
  PATH`; trap: `--wasi-sysroot` + `--wamr-bin` are required
  even for an SML/M-only `--impls`: pass empty dirs). `--bg` = dir of
  Benchmarks Game program pages (`BG_PAGES` in `run.rb`: file name +
  SHA-256; fetched to `/Volumes/Optaine/smlmicro-sources/bench/bg/`):
  binary-trees' Erlang program under BEAM (`beam`; record the install's
  flavor, `erlang:system_info(emu_flavor)`: an install has one, and
  `-emu_flavor` names only that one) + OCaml program as bytecode
  (`ocamlrun`); source = page's first
  `<pre>`, value = sum of its `check:` lines. Reader tests: `make check
  C=bench` (`bench/test_run.rb`). Reports value per unit
  of work by difference: (t(large) - t(small)) / (W(large) - W(small)), so
  startup + image load cancel; a non-positive difference in any measure = failed; unit +
  check value = the `- Harness:` line
  of `bench/<b>/ORIGIN.md` (format: `bench/README.md` Layout; never a copy
  in `run.rb`). Iteration benchmarks: counts 1 and a power of two found by
  doubling per implementation (t(N) - t(1) >= min-seconds); binary-trees:
  every implementation at the line's two sizes. Warm-up at count 1 (binary-trees: at both sizes) first
  (trap: on macOS a new executable's first launch takes about 0.3 s, so
  w/o it the doubling stops early). Probes run at their plain runner's
  counts; a probe build identical to the plain one is refused. Rounds run
  every implementation in turn (small, large), median over rounds + spread
  (max/min). **Counter mode** (`--metric instructions` or `cycles`):
  rounds run under the host's counter tool, user-mode instructions +
  cycles both recorded, tables add IPC; FreeBSD `pmcstat -p EV -p EV -o F
  --` (events from `pmccontrol -L`; p620 AMD Zen 3: `ex_ret_instr,usr`,
  `ls_not_halted_cyc,usr`; a run past the 5 s print interval writes
  several count lines, each incremental: the reader sums them), Linux `perf stat -x , -e
  instructions:u,cycles:u` (untested), macOS = every cell unsupported.
  Trap: pmcstat exits 0 whatever its command did, so exit status comes
  from the uncounted warm-up/calibration runs at the same counts. `--cpu`
  = `cpuset -l` / `taskset -c`; on p620 run under `~/bin/heavy`, which
  confines to CPUs 64-127, so pin inside that range. Each invocation
  gets its own `$BUILD/bench-run/run-*/` (artifacts, one SML/M image
  per count, run logs); writes only `OUT/table.md` + `OUT/results.json`,
  rewritten after each benchmark
  (OUT outside the tree: records repo). Statuses: ok, failed, timed out,
  unsupported (missing tool, input, counter tool or AWFY port). AWFY archive SHA-256
  checked before unpacking; QuickJS runs AWFY's JS through a CommonJS shim
  in `run.rb`. **Layout probe**: `clang -O2 -c bench/layout_pad.c -o
  P/layout_pad.o`, configure `P/runtime/plain` as for BUILD plus
  `-DCMAKE_EXE_LINKER_FLAGS=P/layout_pad.o` (CMake puts it ahead of the
  objects: every function moves, 0x850 bytes on the Mac), build the three
  `bench_runner_*`, pass `--probe-build P`: `smlmicro-<s>-probe` columns +
  a noise-floor table (probe / plain median). Script that does both
  builds + a sweep:
  `records:measurements/2026-12-21-host-bench-mac/scripts/@b985046`;
  p620 setup + counter sweep:
  `records:measurements/2026-12-21-host-bench-p620-counters-2/scripts/@8c01085`
  (ports, setup, sweep, report).
* **Update imported Strata/strata-track.** Both together: `git archive`
  of the paths `ORIGIN.md` lists, replace dir, rerun all specs +
  `tools/track`, rewrite both `ORIGIN.md` (revision, archive SHA-256,
  per-file SHA-256), one commit.
* **Benchmark baselines.** Tools live outside the tree in
  `/Volumes/Optaine/smlmicro-tools/bench/` (`T` below); `T/VERSIONS.txt` =
  versions, sources, SHA-256 (plan 2, speed-baseline rows). Homebrew:
  `brew install wasm3 luajit quickjs lua@5.4 wasi-libc` (Lua: keg-only
  `/usr/local/opt/lua@5.4/bin/lua`). WAMR 2.4.6: unpack the pinned release
  source to `T/wamr/src` (SHA in the plan), then per variant
  `cmake -S T/wamr/src/product-mini/platforms/darwin -B T/wamr/build-fast -G Ninja
  -DCMAKE_C_COMPILER=/usr/local/opt/llvm/bin/clang -DCMAKE_BUILD_TYPE=Release
  -DWAMR_BUILD_FAST_INTERP=1 -DWAMR_BUILD_AOT=1 -DWAMR_BUILD_JIT=0
  -DWAMR_BUILD_FAST_JIT=0` and `ninja -C T/wamr/build-fast`; the classic
  variant is `build-classic` with `-DWAMR_BUILD_FAST_INTERP=0`; copies are
  `T/bin/iwasm-fast`, `T/bin/iwasm-classic`, `T/bin/wamrc` (release asset,
  SHA in the plan; a source build needs LLVM 18). Per program `fib.c`:
  native `clang -O2 -o fib fib.c` (llvm 23 clang); wasm `clang
  --target=wasm32-wasip1 --sysroot=/usr/local/opt/wasi-libc/share/wasi-sysroot
  -O2 -fuse-ld=/usr/local/bin/wasm-ld -o fib.wasm fib.c`; runs `wasm3
  fib.wasm`, `T/bin/iwasm-fast fib.wasm`, `T/bin/iwasm-classic fib.wasm`;
  AOT `T/bin/wamrc --size-level=0 -o fib.aot fib.wasm` then `T/bin/iwasm-fast
  fib.aot` (the default size level fails to load on macOS x86-64:
  relocation truncated). Context: `lua fib.lua`, `luajit -joff fib.lua`,
  `qjs fib.js`, `ocamlc -o fib.byte fib.ml && ocamlrun fib.byte`. A result
  records each tool's revision (design 16); no fetched source enters the
  tree. On p620 the same pins are built there (traps: WAMR's `freebsd`
  platform lacks darwin's reference-types default, so pass
  `-DWAMR_BUILD_REF_TYPES=1` or every clang 23 module is refused, and it
  forces software bound checks; clang23's wasm32 builtins come from port
  `devel/wasi-compiler-rt23`, so `--clang /usr/local/bin/clang23` builds
  wasm directly; engines from ports `lang/lua55`, `lang/luajit`,
  `lang/quickjs`; QuickJS-ng from its release source, as the port
  conflicts with `lang/quickjs` (both install `qjs`); BEAM =
  `/usr/local/lib/erlang29` (JIT flavor only); OCaml from the opam switch;
  no wasm3 (port 0.5.0 refuses clang 23 modules; 0.9.0 does not build
  there as is) and no wamrc: tracker `p620_bench_missing_engines`).
