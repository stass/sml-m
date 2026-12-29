# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# Host cases of the RP2040 runner (rp2040.rb), with the host's list of USB
# devices, picotool and the console replaced by one stand-in board on a fake
# clock: a case per report the runner gives, the lists of devices it accepts
# and refuses, one board among several by its place, the chips and cores that a
# file is for, each command that fails or passes its deadline, and four seeded
# runners that the cases catch. The fuzz target's promises are checked over
# its seeds and committed findings.

require "minitest/autorun"
require "tmpdir"
require_relative "fuzz_rp2040"
require_relative "stand_in"

class TestRp2040 < Minitest::Test
  BUILD = "1a8460bb"
  READY = "ready #{BUILD} 00000001 0 #{RunFormat::TOKEN_PLACEHOLDER}\n"
  CONFIG = Rp2040::Config.new(picotool: "/usr/bin/picotool")
  EXECUTION = "1111111111111111"

  # The host with the board on it: what its list shows at each time. A load
  # starts the firmware, seen a second later; a reboot request or, at own
  # seconds from the load, the board itself brings BOOTSEL back.
  class Host
    ENUMERATED = "+-o IOUSBHostDevice@02100000  <class IOUSBHostDevice>\n    {\n      \"locationID\" = 5\n    }\n    \n"

    attr_reader :commands

    # own: seconds from a load to BOOTSEL with no request, or nil; answers:
    # a command's outcome in place of success; granted: whether a running
    # firmware grants the request; others: devices beside the board, by the
    # number of picotool's commands so far, each its product or that and where; before, products: what the board is
    # in each state before the first of them and after; at: the board's location; elsewhere:
    # what the lists show of devices at other places; witness: the record's bytes.
    def initialize(clock, state: :bootsel, own: nil, answers: {}, granted: true, starts: true, others: {}, witness: nil,
                   before: { bootsel: [3], running: [10] }, products: before, stale: false, leaves: 0,
                   at: 0, elsewhere: "")
      @leaves = leaves
      @at = at
      @elsewhere = elsewhere
      @clock = clock
      @stale = stale
      @session = 100
      @plan = [[0, state]]
      @own = own
      @answers = answers
      @granted = granted
      @starts = starts
      @others = others
      @before = before
      @products = products
      @witness = witness
      @commands = []
    end

    def call(argv, _seconds, inherit:)
      raise "no lock held" if inherit.empty? && argv[1] != "version" && argv != Rp2040Host::LIST

      return outcome(argv, argv == Rp2040Host::LIST ? list : console) if argv[0] == "ioreg"
      return outcome(argv, "picotool v2.3.1 (Darwin)\n", answer: @answers[:version]) if argv[1] == "version"

      @commands << argv[1..]
      name = argv[1].to_sym
      answer = name == :load && argv.include?("-x") ? @answers[:run] : @answers[name]
      act(name, argv) if answer.nil? || answer == :timeout
      outcome(argv, "", answer:)
    end

    # Whether the console has gone, which is when the firmware has.
    def running? = state == :running

    private

    def outcome(argv, output, answer: nil)
      ToolRun::Outcome.new(argv:, status: answer.is_a?(Integer) ? answer : (0 if answer.nil?), timed_out: answer == :timeout,
                           missing: answer == :missing, output: answer.is_a?(String) ? answer.b : output.b, truncated: false)
        .then { answer.is_a?(String) ? _1.with(status: 0) : _1 }
    end

    def act(name, argv)
      case name
      when :load then start if argv.include?("-x") && @starts
      when :reboot then plan(1, :bootsel) if @granted
      when :save then File.binwrite(argv[5], @witness)
      end
    end

    def start
      @plan = []
      @plan = [[0, :bootsel]] if @leaves.positive?
      plan(@leaves, :none)
      plan(1 + @leaves, :running)
      plan(@own, :bootsel) if @own
    end

    def plan(delay, state)
      @plan.reject! { _1[0] > @clock.now } if state == :bootsel && !delay.equal?(@own)
      @plan << [@clock.now + delay, state]
    end

    def state = @plan.select { _1[0] <= @clock.now }.last[1]

    # One attachment for each entry of the plan.
    def session = @session + (@plan.select { _1[0] <= @clock.now }.last[0] * 10).to_i

    def list
      products = (@commands.empty? ? @before : @products).fetch(state, []) + @others.fetch(@commands.size, [])
      products.each_with_index.map do |(product, at), i|
        Rp2040Fuzz.device(product, session: session + (i * 100_000), location: at || (@at + i))
      end.join + ended_attachment + @elsewhere
    end

    # For half a second the list still shows the attachment before, and a
    # device with no numbers yet.
    def ended_attachment
      since = @plan.select { _1[0] <= @clock.now }.last[0]
      @stale && since.positive? && @clock.now - since < 0.5 && state != :none ? Rp2040Fuzz.device(3, session: 1, location: 0) + ENUMERATED : ""
    end

    def console
      return @elsewhere unless state == :running

      "#{Rp2040Fuzz.device(@products[:running].first, session:, location: @at)}  | |  \"IOCalloutDevice\" = \"/dev/cu.usbmodem21101\"\n#{@elsewhere}"
    end
  end

  # The board's console, which goes away with the firmware.
  class Console < StandIn::Console
    def initialize(host, clock, **rest)
      super(clock, **rest)
      @host = host
    end

    def read(seconds) = @host.running? ? super : nil
  end

  def setup
    @dir = Dir.mktmpdir("rp2040-test")
    @locks = File.join(@dir, "locks")
    @elf = File.join(@dir, "case.elf")
    firmware([[0x1000_0000, 0x1000_0000, 0x400, 0x400], [0x2000_0000, 0x1000_0400, 0x20, 0x100]])
    File.write("#{@elf}.build", "#{BUILD}\n")
    @clock = StandIn::Clock.new
  end

  def teardown = FileUtils.rm_rf(@dir)

  # The ELF of these segments; image: the kind that a block at its front gives.
  def firmware(segments, image: nil, machine: ElfImage::ARM)
    contents = segments.map { |_, _, size, _| "\0" * size }
    contents[0][0x110, 8] = [0xFFFF_DED3, image].pack("V2") if image
    File.binwrite(@elf, StandIn.elf(segments, contents:, machine:))
  end

  def block(execution, **rest) = RunFormat.block(build: BUILD, execution:, reasons: "00000001", result: "passed", **rest)

  def run_board(start: READY, reply: method(:block), run_class: Rp2040::Run, open: nil, unasked: false, witness: false,
                config: CONFIG, target: nil, **host)
    @host = Host.new(@clock, **(witness ? { witness: record, own: 9 } : {}), **host)
    console = open || lambda do |path, tool:|
      assert_respond_to tool, :call
      assert_equal "/dev/cu.usbmodem21101", path
      Console.new(@host, @clock, start:, start_line: reply)
    end
    run_class.new(config:, target:, elf: @elf, logs: @dir, deadline: 10, unasked:, witness:, tool: @host.method(:call), console:, locks: @locks,
                  clock: @clock, random: -> { EXECUTION }, sleep: ->(s) { @clock.now += s }).call
  end

  def record(magic: 0x534D_5701) = [magic, 1, 1, 2, 3, 0x534D_5742, 2, 7, 0, 0].pack("V*")

  def ends(report) = [report.outcome, report.session.back, report.session.state]
  def commands = @host.commands.map(&:first)

  LOAD = ["load", "-v", "-x"].freeze
  ELF = ["-t", "elf"].freeze # whatever the file's name ends in
  REBOOT = ["reboot", "-u", "-f"].freeze
  THE_ONE = %w[--bus 0 --address 3].freeze

  # ---- results and the way back ----------------------------------------------

  def test_a_passing_run_is_asked_back
    r = run_board
    assert_equal %i[passed asked bootsel], ends(r)
    assert_equal [[*LOAD, @elf, *ELF, *THE_ONE], [*REBOOT, *THE_ONE]], @host.commands
    assert_equal EXECUTION, r.execution
    assert_match(/^way back: after the runner's request, \d+\.\d s after the load\nboard: in BOOTSEL$/, Rp2040.describe(r))
  end

  def test_a_list_that_is_not_settled
    assert_equal %i[passed asked bootsel], ends(run_board(stale: true))
    assert_equal %i[passed asked bootsel], ends(run_board(stale: true, state: :running))
  end

  def test_a_wrong_result_is_a_failure_and_the_board_comes_back
    assert_equal %i[failed asked bootsel], ends(run_board(reply: ->(e) { block(e, result: "failed", status: "00000001") }))
  end

  def test_a_hang_is_an_open_block_and_a_board_back_with_no_request
    r = run_board(reply: ->(e) { block(e).lines.first }, own: 9)
    assert_equal %i[interrupted unasked bootsel], ends(r)
    assert_equal %w[load], commands
  end

  def test_a_silent_firmware_is_asked_back_at_the_deadline
    assert_equal %i[no_block asked bootsel], ends(run_board(reply: nil))
    assert_equal %i[no_ready asked bootsel], ends(run_board(start: ""))
  end

  def test_a_run_that_was_to_come_back_alone
    r = run_board(unasked: true, own: 40)
    assert_equal %i[passed unasked bootsel], ends(r)
    assert_in_delta 40, r.session.back_seconds, 1
    late = run_board(unasked: true)
    assert_equal %i[passed asked bootsel], ends(late)
    asked = run_board(unasked: 20)
    assert_equal %i[passed asked bootsel], ends(asked)
    assert_operator asked.session.back_seconds, :<, 40
  end

  def test_a_board_that_does_not_come_back_needs_a_hand
    r = run_board(granted: false)
    assert_equal [:passed, nil, :needs_hand], ends(r)
    assert_match(/press BOOT and RST/, Rp2040.describe(r))
  end

  def test_a_firmware_that_never_starts_leaves_bootsel
    r = run_board(starts: false)
    assert_equal [:not_run, nil, :bootsel], ends(r)
    assert_match(/never started/, r.session.why)
    assert_equal [:not_run, :unasked, :bootsel], ends(run_board(own: 1))
  end

  def test_a_running_board_is_asked_into_bootsel_first
    assert_equal %i[passed asked bootsel], ends(run_board(state: :running))
    assert_equal %w[reboot load reboot], commands
    r = run_board(state: :running, granted: false)
    assert_equal [:not_run, nil, :needs_hand], ends(r)
    assert_equal %w[reboot], commands
  end

  # ---- the stream -------------------------------------------------------------

  def test_blocks_that_are_no_result
    { other_execution: ->(e) { block(e.tr("1", "2")) }, restart: ->(e) { block(e, body: [READY]) },
      other_build: ->(e) { block(e).sub(BUILD, "00000000") }, checksum: ->(e) { block(e).sub(/.\n\z/, "x\n") } }.each do |want, reply|
      got = run_board(reply:)
      refute got.passed?, want
      assert_equal want, got.outcome unless want == :checksum
    end
  end

  def test_another_builds_ready_line_starts_nothing
    r = run_board(start: READY.sub(BUILD, "00000000"))
    assert_equal :other_build, r.outcome
    assert_nil r.execution
  end

  # ---- commands that fail -----------------------------------------------------

  def test_a_request_past_its_deadline_is_said_and_the_board_seen
    r = run_board(answers: { reboot: :timeout })
    assert_equal %i[passed asked bootsel], ends(r)
    assert_match(/^command: picotool reboot was stopped at its deadline$/, Rp2040.describe(r))
  end

  def test_a_load_that_fails_sends_no_start_line
    r = run_board(answers: { run: 1 }, open: ->(_, **) { flunk "the console was opened" })
    assert_equal [:not_run, nil, :bootsel], ends(r)
    assert_equal ["the load failed", ["picotool load failed"]], [r.session.why, r.session.failed]
  end

  # A load past its deadline may have started the firmware all the same.
  def test_a_load_past_its_deadline_is_asked_back
    r = run_board(answers: { run: :timeout })
    assert_equal [:not_run, :asked, :bootsel], ends(r)
    assert_equal "the load failed", r.session.why
  end

  # The load fails as its reboot starts, while the list still shows BOOTSEL.
  def test_a_load_that_fails_and_starts_the_firmware
    r = run_board(answers: { run: :timeout }, leaves: 1)
    assert_equal [:not_run, :asked, :bootsel], ends(r)
  end

  def test_a_command_that_does_not_exit_leaves_a_board_nobody_may_drive
    r = run_board(open: ->(_, **) { raise ToolRun::Unreaped, "stty" })
    assert_equal :needs_hand, r.session.state
  end

  def test_a_board_another_run_holds
    BoardLocks.hold([Rp2040.lock(PLACE)], dir: @locks) do
      r = run_board(at: PLACE)
      assert_equal [:refused, []], [r.session.state, commands]
      assert_match(/lock on board-0-1\.1\.2$/, r.session.why)
      assert_equal %i[passed asked bootsel], ends(run_board(at: PLACE + 0x1000))
    end
  end

  # The board off the bus, and one of its kind elsewhere, which is another command's.
  def test_a_board_elsewhere_is_not_taken_for_it
    r = run_board(others: { 1 => [[3, PLACE]] }, reply: nil, products: { bootsel: [], running: [] })
    assert_equal [:unknown, %w[load]], [r.session.state, commands]
  end

  # The board gone, and another device of the vendor in its place.
  def test_no_request_goes_to_another_device
    r = run_board(own: 2, others: { 1 => [15] }, reply: nil, products: { bootsel: [], running: [10] })
    assert_equal [:unknown, %w[load]], [r.session.state, commands]
  end

  def test_a_console_that_does_not_open
    r = run_board(open: ->(_, **) { raise Errno::ENOENT, "gone" })
    assert_equal %i[not_run asked bootsel], ends(r)
    assert r.session.console
    refute run_board(own: 1).session.console
  end

  def test_picotool_missing_or_old
    [:missing, "picotool v2.3.0 (x)\n", "picotool\n", 1].each do |answer|
      r = run_board(answers: { version: answer })
      assert_equal :refused, r.session.state
      assert_match(/picotool is (missing|older)/, r.session.why)
      assert_empty commands
    end
  end

  # ---- selection --------------------------------------------------------------

  def test_the_board_must_be_the_one_device
    [[3], [10], [15], [12]].each do |other|
      r = run_board(others: { 0 => other })
      assert_equal [:refused, []], [r.session.state, commands]
    end
    r = run_board(state: :none, others: { 0 => [15] })
    assert_match(/0 in BOOTSEL, 0 running and 1 other/, r.session.why)
    assert_equal :refused, run_board(state: :none).session.state
  end

  def test_a_second_device_after_the_request_stops_the_run
    r = run_board(state: :running, others: { 1 => [3] })
    assert_equal [:unknown, %w[reboot]], [r.session.state, commands]
    late = run_board(others: { 1 => [15] })
    assert_equal [:unknown, %w[load]], [late.session.state, commands]
  end

  # The list is read whole or not at all.
  def test_a_list_that_cannot_be_read
    whole = Rp2040Fuzz.device(3)
    read = ->(text, **change) { Rp2040Host.devices(ToolRun::Outcome.new(argv: [], status: 0, timed_out: false, missing: false, output: text, truncated: false).with(**change), Rp2Chips::RP2040) }
    assert_equal [:bootsel], read.call(whole).map(&:state)
    assert_empty read.call("")
    assert_nil read.call(whole.sub("idVendor", "idVendors"))
    assert_nil read.call("stray\n#{whole}")
    assert_nil read.call(whole, truncated: true)
    assert_nil read.call(whole, status: 1)
    assert_equal 1, read.call(whole + Rp2040Fuzz.device(3, vendor: 1452, location: 1)).size
    assert_nil read.call(whole + Rp2040Fuzz.device(3, session: 8))
    assert_nil read.call(whole + Host::ENUMERATED)
  end

  def test_two_consoles_are_none
    line = "  | \"IOCalloutDevice\" = \"/dev/cu.usbmodem1\"\n"
    read = ->(text) { Rp2040Host.console(ToolRun::Outcome.new(argv: [], status: 0, timed_out: false, missing: false, output: text, truncated: false), Rp2Chips::RP2040) }
    assert_equal "/dev/cu.usbmodem1", read.call(Rp2040Fuzz.device(10) + line)
    # A macOS that draws the lines of the tree before a device's own properties.
    drawn = Rp2040Fuzz.device(10).gsub(/^ *"/) { "  |   \"" }
    assert_equal "/dev/cu.usbmodem1", read.call(drawn + line)
    assert_nil read.call(Rp2040Fuzz.device(10) + line + line)
    assert_nil read.call(Rp2040Fuzz.device(10) + line + Rp2040Fuzz.device(10))
    assert_nil read.call(Rp2040Fuzz.device(11) + line)
    assert_nil read.call(Rp2040Fuzz.device(10) + line.sub("usbmodem1", "../x"))
  end

  # ---- one board of several, by its place -----------------------------------------

  PLACE = 0x0011_2000 # 0-1.1.2
  RP2350 = { before: { bootsel: [15], running: [9] }, at: PLACE }.freeze
  # A board of the same chip that runs the same firmware, and one that the host
  # is still enumerating.
  NEIGHBORS = "#{Rp2040Fuzz.device(9, session: 5, location: 0x0011_3000, address: 9)}  | \"IOCalloutDevice\" = \"/dev/cu.usbmodem1\"\n" \
              "#{Host::ENUMERATED}".freeze
  AMONG_SEVERAL = { config: CONFIG.with(location: PLACE), elsewhere: NEIGHBORS, **RP2350 }.freeze

  def in_sram(image: Rp2Chips::RP2350_RISCV.image, machine: ElfImage::RISCV)
    firmware([[0x2000_1000, 0x2000_1000, 0x400, 0x400]], image:, machine:)
  end

  def in_flash = firmware([[0x1000_0000, 0x1000_0000, 0x400, 0x400]], image: Rp2Chips::RP2350_RISCV.image, machine: ElfImage::RISCV)

  def test_each_command_goes_to_the_board_at_the_place
    in_sram
    assert_equal %i[passed asked bootsel], ends(run_board(**AMONG_SEVERAL))
    assert_equal [[*LOAD, @elf, *ELF, *THE_ONE], [*REBOOT, *THE_ONE]], @host.commands
    assert_equal %i[passed asked bootsel], ends(run_board(**AMONG_SEVERAL, state: :running))
    assert_equal [[*REBOOT, *THE_ONE], [*LOAD, @elf, *ELF, *THE_ONE], [*REBOOT, *THE_ONE]], @host.commands
  end

  def test_no_board_at_the_place
    in_sram
    r = run_board(**AMONG_SEVERAL, state: :none)
    assert_equal [:refused, []], [r.session.state, commands]
    assert_match(/0 other devices of Raspberry Pi's at the place, not one RP2350 on its RISC-V cores/, r.session.why)
    assert_equal :refused, run_board(**AMONG_SEVERAL, config: CONFIG).session.state
  end

  # Leaves it to picotool which of the devices it takes.
  class NamesNoDevice < Rp2040::Run
    def run_tool(name, argv) = super(name, argv.take_while { _1 != "--bus" })
  end

  def test_a_seeded_command_that_names_no_device_is_caught
    in_sram
    run_board(run_class: NamesNoDevice, **AMONG_SEVERAL)
    assert_equal [*LOAD, @elf, *ELF], @host.commands.first
  end

  def test_the_lists_at_a_place
    read = ->(text, at: PLACE) { Rp2040Host.devices(ToolRun::Outcome.new(argv: [], status: 0, timed_out: false, missing: false, output: text, truncated: false), Rp2Chips::RP2350_ARM, at:) }
    here = Rp2040Fuzz.device(15, location: PLACE, address: 12)
    assert_equal [Rp2040Host::Device.new(state: :bootsel, session: 7, bus: 0, address: 12, location: PLACE)], read.call(NEIGHBORS + here)
    assert_equal [:other], read.call(Rp2040Fuzz.device(3, location: PLACE)).map(&:state)
    assert_empty read.call(NEIGHBORS)
    assert_nil read.call(here + here)
    assert_nil read.call(here + Host::ENUMERATED.sub("= 5", "= #{PLACE}"))
    assert_nil read.call(here + Host::ENUMERATED.sub("locationID", "other"))
    assert_nil read.call(NEIGHBORS + here, at: nil)
  end

  # ---- the chip and the cores that a file is for ----------------------------------

  def test_the_file_says_its_chip_and_cores
    assert_equal Rp2Chips::RP2040, Rp2Chips.of(@elf)
    in_sram
    assert_equal Rp2Chips::RP2350_RISCV, Rp2Chips.of(@elf)
    in_sram(image: Rp2Chips::RP2350_ARM.image, machine: ElfImage::ARM)
    assert_equal Rp2Chips::RP2350_ARM, Rp2Chips.of(@elf)
  end

  def refused(**options)
    r = run_board(**RP2350, **options)
    assert_equal [:refused, []], [r.session.state, commands]
    r.session.why
  end

  def test_files_that_do_not_fit
    in_sram(machine: ElfImage::ARM)
    assert_match(/for no chip of this runner's: machine 40, image 11010142/, refused)
    in_sram(image: nil)
    assert_match(/machine 243, no block/, refused)
    in_sram(machine: ElfImage::XTENSA)
    assert_match(/not an Arm or a RISC-V ELF/, refused)
    File.binwrite(@elf, StandIn.elf([[0x2000_1000, 0x2000_1000, 0x4000_0000, 0x4000_0000]]))
    assert_match(/pass the file's end/, refused)
    File.binwrite(@elf, StandIn.elf([]))
    assert_match(/loads nothing/, refused)
    in_sram
    assert_match(/is for an RP2350 on its RISC-V cores, and the case for an RP2350 on its Arm cores/, refused(target: Rp2Chips::RP2350_ARM))
  end

  def test_an_rp2350s_flash_is_written_only_where_the_configuration_allows_it
    in_flash
    assert_match(/no line "flash write"/, refused)
    assert_match(/no line "flash write"/, refused(config: CONFIG.with(location: PLACE)))
    assert_equal %i[passed asked bootsel], ends(run_board(**RP2350, config: CONFIG.with(location: PLACE, flash_allowed: true)))
    firmware([[0x1000_0000, 0x1000_0000, 0x400, 0x400], [0x2000_1000, 0x2000_1000, 4, 4]], image: Rp2Chips::RP2350_ARM.image)
    assert_match(/loaded into both/, refused(config: CONFIG.with(flash_allowed: true)))
  end

  # ---- the record -------------------------------------------------------------

  def test_a_firmware_with_no_console_leaves_its_record
    r = run_board(witness: true)
    assert_equal [:not_run, :unasked, :bootsel], ends(r)
    assert_equal Rp2040Host::Witness.new(starts: 1, progress: 2, sent_for: 2, value: 7), r.session.witness
    assert_equal ["load -v -o", "load -v -x", "save -r 0x20040000"], @host.commands.map { _1.first(3).join(" ") }
    assert_equal 0, Rp2040Host.witness(record(magic: 0)).starts
    assert_nil Rp2040Host.witness(record + "x")
  end

  def test_a_record_not_cleared_or_not_read
    r = run_board(witness: true, answers: { load: 1 })
    assert_equal ["the record in SRAM was not cleared", %w[load]], [r.session.why, commands]
    assert_match(/not read/, run_board(witness: true, answers: { save: 1 }).session.why)
  end

  # ---- refusals before the board ------------------------------------------------

  def test_config
    assert_equal "/usr/local/bin/picotool", Rp2040.config("picotool /usr/local/bin/picotool\n").picotool
    ["", "picotool picotool\n", "picotool /a b\n", "other /x\n", "picotool /a\npicotool /a\n",
     "place 0-1\n", "picotool /a\nplace 1\n", "picotool /a\nplace 0-1.16\n", "picotool /a\nplace 256-1\n",
     "picotool /a\nplace 0-1\nplace 0-1\n", "picotool /a\nplace 0-1\nflash erase\n",
     "picotool /a\nflash write\n"].each do |text|
      assert_raises(BoardRun::Refusal) { Rp2040.config(text) }
    end
  end

  def test_a_config_with_a_place_and_its_flash
    assert_equal [nil, false], Rp2040.config("picotool /a\n").then { [_1.location, _1.flash_allowed] }
    assert_equal [PLACE, true], Rp2040.config("picotool /a\nplace 0-1.1.2\nflash write\n").then { [_1.location, _1.flash_allowed] }
    { "20-2.3" => 0x1423_0000, "0-1.1.2" => PLACE, "1-10" => 0x01A0_0000 }.each do |place, location|
      assert_equal [location, place], [Rp2040Host.location(place), Rp2040Host.place(location)]
    end
  end

  def test_an_elf_outside_the_memories
    firmware([[0x0, 0x0, 0x400, 0x400]])
    assert_match(/outside flash and SRAM/, run_board.session.why)
  end

  # ---- seeded runners -----------------------------------------------------------

  # Counts the boards in BOOTSEL alone, so a running one beside goes unseen.
  class BootselOnly < Rp2040::Run
    def devices = super.select(&:bootsel?)
  end

  def test_a_seeded_count_of_bootsel_alone_is_caught
    r = run_board(run_class: BootselOnly, others: { 0 => [10] })
    refute_equal :refused, r.session.state
  end

  # Takes the one device there is, wherever it hangs.
  class AnyPlace < Rp2040::Run
    def the_board?(found) = found.size == 1
  end

  def test_a_seeded_run_that_forgets_its_place_is_caught
    r = run_board(run_class: AnyPlace, others: { 1 => [[3, PLACE]] }, reply: nil, products: { bootsel: [], running: [] })
    refute_equal :unknown, r.session.state
  end

  # Takes an unread list for a board that is away.
  class Hopeful < Rp2040::Run
    def wait_for_bootsel(_from, _seconds) = wait_for_device(0) { true } || true
  end

  def test_a_seeded_wait_that_believes_the_request_is_caught
    assert_equal %i[passed asked bootsel], ends(run_board(run_class: Hopeful, granted: false))
  end

  # Starts on any ready line.
  class AnyReady < Rp2040::Opening
    def initialize(build:, **rest) = super(build: "00000000", **rest)
  end

  def test_the_fuzz_target_catches_a_seeded_opening
    assert_raises(RunFuzz::Broken) { Rp2040Fuzz.check(Rp2040Fuzz.ready("00000000"), opening: AnyReady) }
  end

  def test_fuzz_promises_hold_over_seeds_and_findings
    inputs = Rp2040Fuzz.seeds + Dir[File.join(Rp2040Fuzz::FINDINGS, "*.bin")].map { File.binread(_1) }
    inputs.each { Rp2040Fuzz.check(_1) }
    assert_operator inputs.size, :>=, 11
  end
end
