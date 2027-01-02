# frozen_string_literal: true

# Tests of spec/slot: the app slot of a board's flash and the lines of the
# ready-made firmware's report.
#
#   ruby -I tools/strata/lib spec/slot/test_slot.rb
#
# TestLoader has the loader over a serial port, loader.dl, and TestText the
# lines of what a program says, text.dl.
#
# Every case asserts its complete list of findings. A forbidden sample is
# the specification with a few edits, refused by the rule it breaks and any
# other rule the same edit breaks, each listed.

require "minitest/autorun"
require "strata"
require "zlib"
require_relative "said_texts"

class TestSlot < Minitest::Test
  DIR = __dir__
  RULES = File.join(DIR, "slot.dl")
  CASES = %w[units reports rows_requests].map { File.join(DIR, "cases", "#{_1}.dl") }.freeze
  PROGRAM = Strata.program(files: [RULES])

  # The bindings that name what a finding is about, per constraint.
  KEYS = {
    header_gap: %i[n], slot_unaligned: %i[c], capacity_unaligned: %i[c], capacity_empty: %i[c],
    slot_past_flash: %i[c], slot_over_kept: %i[c n], slot_off_page: %i[c], mapped_chip_unknown: %i[c],
    board_flash_short: %i[n], board_words_long: %i[w], unit_not_blocks: %i[c], header_past_unit: %i[c], identity_over_start: %i[c], identity_past_unit: %i[c],
    slot_over_identity: %i[c], store_unaligned: %i[c], store_before_slot_end: %i[c], store_past_flash: %i[c], store_over_kept: %i[c],
    store_without_second_unit: %i[c], rows_without_range: %i[c], rows_over_store: %i[c], rows_over_kept: %i[c],
    rows_past_flash: %i[c],    rows_leave_flash: %i[c], request_differs: %i[r], state_differs: %i[u], state_not_one: %i[u], magic_reads_erased: [],
    present_past_flash: %i[u], whole_differs: %i[r],
    number_not_fixed: %i[f], state_word_long: %i[w], state_without_words: %i[f],
    tag_not_letters: %i[t], field_gap: %i[k p], text_not_last: %i[k], line_bound_short: %i[k],
    line_unreached: %i[k], line_never_closes: %i[k], opening_follows: %i[a], line_after_close: %i[b],
    repeat_unbounded: %i[k], repeat_without_bound: %i[k], state_unsaid: %i[s],
    state_line_out_of_place: %i[k], second_line_no_state: %i[k], unread_line_out_of_place: %i[k],
    unread_with_state: %i[b], identity_start_long: %i[f]
  }.freeze

  # The RP2040's rows, but for the figures that a sample changes.
  RP2040 = "flash_bytes: 2097152, erase_bytes: 4096,\n     erase: :command, write_bytes: 256, "
  # The RP2350's, which has no store's range behind its slot.
  RP2350 = "flash_bytes: 4194304, erase_bytes: 4096,\n     erase: :command, write_bytes: 256, "
  # The ESP32-S3's.
  ESP32S3 = "flash_bytes: 8388608, erase_bytes: 4096,\n     erase: :command, write_bytes: 256, "
  RP2040_STORE = "store_range(chip: :rp2040, "
  ROWS_RULE = /^rows_range\(chip: c, .*?\.\n/m
  RP2040_LINE = "identity_place(chip: :rp2040, start_bytes: 448, "

  # Each rule's sample: the edits of the specification that break it, and
  # everything the edits break.
  SAMPLES = {
    header_gap: [[["header_field(position: 4", "header_field(position: 5"]], [[:header_gap, :digest]]],
    slot_unaligned: [[["#{RP2350}slot_offset: 1048576", "#{RP2350}slot_offset: 1048577"]], [[:slot_unaligned, :rp2350]]],
    capacity_unaligned: [[["#{RP2040}slot_offset: 1048576, capacity: 262144)", "#{RP2040}slot_offset: 1048576, capacity: 262143)"]], [[:capacity_unaligned, :rp2040]]],
    capacity_empty: [[["#{RP2040}slot_offset: 1048576, capacity: 262144)", "#{RP2040}slot_offset: 1048576, capacity: 0)"]], [[:capacity_empty, :rp2040]]],
    slot_past_flash: [[["flash_bytes: 4194304", "flash_bytes: 1310720"]], [[:slot_past_flash, :rp2350]]],
    header_past_unit: [[["name: :digest, size: 32", "name: :digest, size: 5000"], ["size: 1..32", "size: 1..5000"]],
                       %i[esp32s3 nrf52833 nrf52840 nrf54l15 rp2040 rp2350].map { [:header_past_unit, _1] }],
    # A flash that ends one unit below the slot's end.
    slot_past_mapped_flash: [[["flash_bytes: 8388608", "flash_bytes: 1310720"]], [[:slot_past_flash, :esp32s3]]],
    # One erase unit past a page.
    slot_off_page: [[["#{ESP32S3}slot_offset: 1048576", "#{ESP32S3}slot_offset: 1052672"]], [[:slot_off_page, :esp32s3]]],
    # A board whose flash ends one unit below the least that the chip's row asks for.
    board_flash_short: [[["flash_bytes: 0x800000, mode", "flash_bytes: 0x7FF000, mode"]], [[:board_flash_short, :emulated]]],
    board_words_long: [[['words: "ESP32-S3 in QEMU"', "words: \"#{"E" * 49}\""]], [[:board_words_long, "E" * 49]]],
    mapped_chip_unknown: [[["mapped_flash(chip: :esp32s3,", "mapped_flash(chip: :esp32,"]], [[:mapped_chip_unknown, :esp32]]],
    # Over the first segment's header.
    identity_over_boot_header: [[["start_bytes: 32, identity_offset: 32", "start_bytes: 32, identity_offset: 24"]], [[:identity_over_start, :esp32s3]]],
    unit_not_blocks: [[["write_bytes: 16,", "write_bytes: 24,"]], [[:unit_not_blocks, :nrf54l15]]],
    slot_over_storage: [[["name: :storage, offset: 1523712", "name: :storage, offset: 1048576"]],
                        [[:slot_over_kept, :nrf54l15, :storage]]],
    slot_over_firmware: [[["name: :firmware, offset: 0, bytes: 794624", "name: :firmware, offset: 0, bytes: 794625"]],
                         [[:slot_over_kept, :nrf54l15, :firmware]]],
    identity_over_start: [[["#{RP2040_LINE}identity_offset: 512", "#{RP2040_LINE}identity_offset: 256"]], [[:identity_over_start, :rp2040]]],
    identity_past_unit: [[["#{RP2040_LINE}identity_offset: 512", "#{RP2040_LINE}identity_offset: 3969"]], [[:identity_past_unit, :rp2040]]],
    slot_over_identity: [[["#{RP2040}slot_offset: 1048576", "#{RP2040}slot_offset: 0"]], [[:slot_over_identity, :rp2040]]],
    store_unaligned: [[["#{RP2040_STORE}offset: 1314816", "#{RP2040_STORE}offset: 1314817"]], [[:store_unaligned, :rp2040], [:rows_leave_flash, :rp2040]]],
    # In the last unit of the slot.
    store_before_slot_end: [[["#{RP2040_STORE}offset: 1314816", "#{RP2040_STORE}offset: 1310720"]], [[:store_before_slot_end, :rp2040]]],
    # Its last unit begins where the smallest flash ends.
    store_past_flash: [[["#{RP2040_STORE}offset: 1314816", "#{RP2040_STORE}offset: 2035712"]],
                       %i[store_past_flash store_over_kept rows_without_range].map { [_1, :rp2040] }],
    # Over the first of the Bluetooth's units, at the end of the flash.
    store_over_kept: [[["#{RP2040_STORE}offset: 1314816", "#{RP2040_STORE}offset: 2027520"]],
                      %i[store_over_kept rows_without_range].map { [_1, :rp2040] }],
    store_without_second_unit: [[["#{RP2040_STORE}offset: 1314816, units: 16", "#{RP2040_STORE}offset: 1314816, units: 1"]],
                                [[:store_without_second_unit, :rp2040]]],
    # A chip whose store has no range.
    rows_without_range: [[["keeps_rows(chip: :rp2040).", "keeps_rows(chip: :rp2040).\nkeeps_rows(chip: :rp2350)."]],
                         [[:rows_without_range, :rp2350]]],
    # Ranges written by hand: one that shares the store's last unit, one that
    # reaches the first unit of the Bluetooth's, and one short of each end.
    rows_over_store: [[[ROWS_RULE, "rows_range(chip: :rp2040, offset: 1376256, units: 174).\n"]], [[:rows_over_store, :rp2040]]],
    rows_over_kept: [[[ROWS_RULE, "rows_range(chip: :rp2040, offset: 1380352, units: 174).\n"]], [[:rows_over_kept, :rp2040]]],
    rows_past_flash: [[[ROWS_RULE, "rows_range(chip: :rp2040, offset: 1380352, units: 176).\n"]],
                      %i[rows_over_kept rows_past_flash].map { [_1, :rp2040] }],
    # Faults of what the range is derived from.
    rows_to_the_flash_end: [[[/^behind_store\(chip: c, offset: o\) if .*?\.\n/, ""]], [[:rows_over_kept, :rp2040]]],
    rows_from_a_unit_before: [[["offset: o + n * e) if store_range", "offset: o + n * e - e) if store_range"]], [[:rows_over_store, :rp2040]]],
    rows_begin_late: [[[ROWS_RULE, "rows_range(chip: :rp2040, offset: 1384448, units: 172).\n"]], [[:rows_leave_flash, :rp2040]]],
    rows_end_early: [[[ROWS_RULE, "rows_range(chip: :rp2040, offset: 1380352, units: 172).\n"]], [[:rows_leave_flash, :rp2040]]],
    magic_reads_erased: [[["value: 0x744C6D73", "value: 0xFFFFFFFF"]], [[:magic_reads_erased]]],
    number_not_fixed: [[["alphabet: :hex, least: 8", "alphabet: :hex, least: 1"]], [[:number_not_fixed, :word]]],
    state_word_long: [[["app_state(name: :escalated)", "app_state(name: :escalated_stop)"]],
                      [[:state_word_long, "escalated_stop"]]],
    state_without_words: [[["form(name: :app_state,", "form(name: :mood, alphabet: :state, least: 1, most: 9).\nform(name: :app_state,"]],
                          [[:state_without_words, :mood]]],
    tag_not_letters: [[['tag: "more"', 'tag: "mo re"']], [[:tag_not_letters, "mo re"]]],
    tag_empty: [[['tag: "more"', 'tag: ""']], [[:tag_not_letters, ""]]],
    field_gap: [[["kind: :faulted, position: 2", "kind: :faulted, position: 3"]], [[:field_gap, :faulted, 3]]],
    text_not_last: [[["name: :version, form: :name", "name: :version, form: :text"]], [[:text_not_last, :identity]]],
    line_bound_short: [[["name: :line_bytes, value: 128", "name: :line_bytes, value: 100"]],
                       [[:line_bound_short, :identity]]],
    unread_line_out_of_place: [[["follow(from: :identity, to: :unfit).\n", ""]],
                               [[:unread_line_out_of_place, :unfit], [:line_unreached, :unfit]]],
    # A flash too small for the slot, and a program in it all the same.
    unread_with_state: [[["follow(from: :unfit, to: :close).", "follow(from: :unfit, to: :close).\nfollow(from: :unfit, to: :none)."]],
                        [[:unread_with_state, :none]]],
    line_unreached: [[["follow(from: :need, to: :holder).\n", ""]], [[:line_unreached, :holder]]],
    identity_start_long: [[["f > 9.", "f > 0."]], [[:identity_start_long, 2]]],
    line_never_closes: [[["follow(from: :more, to: :close).\n", ""]], [[:line_never_closes, :more]]],
    opening_follows: [[["follow(from: :more, to: :close).", "follow(from: :more, to: :close).\nfollow(from: :none, to: :identity)."]],
                      [[:opening_follows, :none], *%i[identity none].map { [:repeat_unbounded, _1] }]],
    line_after_close: [[["follow(from: :more, to: :close).", "follow(from: :more, to: :close).\nfollow(from: :close, to: :more)."]],
                       [[:line_after_close, :more], *%i[advertises close connected more outstanding rows silent started store].map { [:repeat_unbounded, _1] }]],
    repeat_unbounded: [[["repeated(kind: :name, bound: :report_names).\n", ""]], [[:repeat_unbounded, :name]]],
    repeat_without_bound: [[["bound: :report_names)", "bound: :names)"]], [[:repeat_without_bound, :name]]],
    state_unsaid: [[["state_line(state: :none, kind: :none).\n", ""]],
                   [[:state_unsaid, :none], [:second_line_no_state, :none]]],
    state_line_out_of_place: [[["state_line(state: :none, kind: :none)", "state_line(state: :none, kind: :more)"]],
                              [[:state_line_out_of_place, :more], [:second_line_no_state, :none]]],
    second_line_no_state: [[["follow(from: :more, to: :close).", "follow(from: :more, to: :close).\nfollow(from: :identity, to: :close)."]],
                           %i[close silent started].map { [:second_line_no_state, _1] }]
  }.freeze

  # Faults of the decision and of the order: the edit, and the cases that
  # then differ.
  CASE_FAULTS = {
    "  o >= s, o + b <= s + n * e," => ["  o + b <= s + n * e,", %i[store_erased store_read].map { [:request_differs, _1] }],
    "o + b <= s + n * e, (o - s)" => ["o <= s + n * e, (o - s)", %i[keys_erased keys_read].map { [:request_differs, _1] }],
    "(o - s) mod e = 0, b mod e = 0, b > 0" => ["b mod e = 0, b > 0", [[:request_differs, :half_units_erased]]],
    "b mod e = 0, b > 0" => ["b > 0", [[:request_differs, :page_read]]],
    "act: :erase), in_rows(request: r, units: 1)" => ["act: :erase), in_rows(request: r)", [[:request_differs, :two_units_erased]]],
    "of_app(kind: :app)." => ["of_app(kind: :app).\nof_app(kind: :none).", %i[rows_of_no_app store_of_no_app].map { [:whole_differs, _1] }],
    "capacity: k), n <= k.\n\nrelation decided" =>
      ["capacity: k), k > 0, n >= 0.\n\nrelation decided",
       [[:state_differs, :cut_write], [:present_past_flash, :cut_write], [:state_differs, :too_large]]],
    "unit_erased(unit: u) if unit(id: u, header_erased: 1, rest_erased: 1)" =>
      ["unit_erased(unit: u) if unit(id: u, header_erased: 1)", [[:state_differs, :erased_start]]],
    "decided(unit: u, state: :foreign) if unit(id: u), not unit_erased(unit: u), not" =>
      ["decided(unit: u, state: :foreign) if unit(id: u), not", [[:state_not_one, :erased]]],
    "follow(from: :damaged, to: :close)." =>
      ["follow(from: :damaged, to: :close).\nfollow(from: :damaged, to: :app).", [[:whole_differs, :damaged_runs]]],
    "follow(from: :name, to: :name).\n" => ["", [[:whole_differs, :name_unknown]]],
    "follow(from: :silent, to: :close)." =>
      ["follow(from: :silent, to: :close).\nfollow(from: :silent, to: :advertises).", [[:whole_differs, :silent_and_advertises]]]
  }.freeze

  def summary(finding)
    return finding.inspect unless finding.is_a?(Strata::Violation)

    [finding.label, *KEYS.fetch(finding.label).map { finding.bindings[_1] }]
  end

  def assert_findings(expected, database)
    found = database.check.findings.map { summary(_1) }.uniq
    assert_equal expected.sort_by(&:to_s), found.sort_by(&:to_s)
  end

  def edited(edits)
    edits.reduce(File.read(RULES)) do |text, (from, to)|
      raise "#{from.inspect} is not once in slot.dl" unless text.scan(from).size == 1

      text.sub(from) { to }
    end
  end

  def test_slot_has_no_findings = assert_findings([], PROGRAM.database)

  # The specification with each [from, to] edit, and the cases.
  def cases(edits = [])
    Strata.program(text: edited(edits)).database(files: CASES)
  end

  def test_cases = assert_findings([], cases)

  # Each whole report of a case that says nothing of a radio, with the line
  # that opens the radio's before its closing one.
  def radio_variants(model)
    radio = model.rows(:of_radio).map(&:kind)
    with_line(model, model.rows(:opens_radio).map(&:kind)) { |last| !radio.include?(last) }
  end

  # Each that ends with a line of the app's, with the store's line, and with the rows'.
  def kept_variants(model)
    app = model.rows(:of_app).map(&:kind)
    with_line(model, %i[store rows]) { |last| app.include?(last) }
  end

  # The whole reports whose last line but one the block takes, each with a line
  # of every one of kinds before its closing one.
  def with_line(model, kinds)
    model.rows(:report, whole: 1).map(&:id).product(kinds).flat_map do |id, kind|
      said = model.rows(:said, report: id).sort_by(&:at).map(&:kind)
      next [] unless yield said[-2]

      ["report(id: :#{id}_#{kind}, whole: 1).",
       *[*said[..-2], kind, said.last].map.with_index(1) { |line, at| "said(report: :#{id}_#{kind}, at: #{at}, kind: :#{line})." }]
    end.join("\n")
  end

  # A pair that no whole report holds would be an order that no case shows.
  def test_every_pair_is_used
    model = [method(:kept_variants), method(:radio_variants)].reduce(cases) { |all, variants| all.with(text: variants.call(all.check!)) }.check!
    whole = model.rows(:report, whole: 1).map(&:id)
    used = whole.flat_map { |id| model.rows(:said, report: id).sort_by(&:at).map(&:kind).each_cons(2).to_a }
    assert_equal model.rows(:follow).map { [_1.from, _1.to] }.sort, used.uniq.sort
  end

  # The names that a refusal or a fault may state are those of other
  # specifications, and each fits its field.
  def test_rule_and_fault_names_fit
    longest = PROGRAM.database.check!.rows(:form, name: :name).first.most
    names = Dir[File.join(DIR, "..", "{image,budget,isa}", "*.dl")].flat_map do |file|
      File.read(file).scan(/^(?:\w+_rule|fault)\((?:name|rule): :(\w+)/).flatten
    end
    assert_operator names.size, :>, 60
    assert_empty names.select { _1.size > longest }
  end

  def test_every_state_is_reached
    states = cases.check!.rows(:decided).map(&:state).uniq
    assert_equal %i[foreign none present], states.sort
  end

  SAMPLES.each do |name, (edits, findings)|
    define_method("test_refused_#{name}") do
      assert_findings findings, Strata.program(text: edited(edits)).database
    end
  end

  # The one layout of the ESP32-S3 also holds on a board with a larger flash and
  # either of the flash's modes.
  def test_a_larger_flash_fits
    %i[dio qio].each do |mode|
      row = "esp32s3_board(name: :larger, words: \"A larger board\", flash_bytes: 0x1000000, mode: :#{mode})."
      assert_findings [], PROGRAM.database.with(text: row)
    end
  end

  def test_case_faults
    CASE_FAULTS.each do |from, (to, findings)|
      assert_findings findings, cases([[from, to]])
    end
  end

  # Every rule of the specification has a sample or a case's fault.
  def test_every_rule_is_broken
    broken = SAMPLES.values.flat_map(&:last) + CASE_FAULTS.values.flat_map(&:last)
    declared = File.read(RULES).scan(/^forbid (\w+)/).flatten.uniq.map(&:to_sym)
    assert_equal declared.sort, broken.map(&:first).uniq.sort
    assert_equal declared.sort, KEYS.keys.sort
  end

  # The figures that both sides hold: the header's bytes and each chip's slot.
  def test_figures
    model = PROGRAM.database.check!
    offsets = model.rows(:field).to_h { [_1.name, [_1.offset, _1.size]] }
    assert_equal({ magic: [0, 4], format: [4, 4], length: [8, 4], digest: [12, 32] }, offsets)
    constants = model.rows(:constant).to_h { [_1.name, _1.value] }
    assert_equal [0xC2000, 0xC3000, 0x40000, 4096, 16],
                 constants.values_at(:nrf54l15_header_address, :nrf54l15_image_address, :nrf54l15_capacity,
                                     :nrf54l15_erase_bytes, :nrf54l15_write_bytes)
    assert_equal [0x20, 0x100000, 0x101000, 0x40000, 0x1000, 0x10000],
                 constants.values_at(:esp32s3_identity_address, :esp32s3_header_address, :esp32s3_image_address, :esp32s3_capacity,
                                     :esp32s3_erase_bytes, :esp32s3_page_bytes)
    assert_equal [0x10000200, 0x10100000, 0x10101000, 0x40000],
                 constants.values_at(:rp2040_identity_address, :rp2040_header_address, :rp2040_image_address, :rp2040_capacity)
    assert_equal [0x10141000, 16], constants.values_at(:rp2040_store_address, :rp2040_store_units)
    assert_equal [0x10151000, 173, 708_608], constants.values_at(:rp2040_rows_address, :rp2040_rows_units, :rp2040_rows_bytes)
    assert_equal [0x40000], model.rows(:slot_bound, name: :greatest_capacity).map(&:value)
  end
end

class TestLoader < Minitest::Test
  DIR = __dir__
  SLOT = File.read(File.join(DIR, "slot.dl"))
  LOADER = File.read(File.join(DIR, "loader.dl"))
  CASES = [File.join(DIR, "cases", "arrivals.dl")].freeze

  # The bindings that name what a finding is about, per constraint.
  KEYS = {
    serial_chip_unknown: %i[c], word_long: %i[w], shape_unknown: %i[l n], loader_field_gap: %i[l p],
    loader_text_not_last: %i[l], line_unchecked: %i[l], line_unnumbered: %i[l], loader_tag_not_letters: %i[t],
    tag_taken: %i[t], frame_bound_short: %i[l], answer_bound_short: %i[l], header_not_blocks: %i[c],
    data_not_blocks: %i[c], data_not_groups: [], deadline_short: %i[c],
    line_undecided: %i[s l], line_decided_twice: %i[s l], admits_an_answer: %i[l], request_not_admitted: %i[s],
    unasked_takes_frame: %i[l], data_without_begin: %i[s], end_before_last_byte: %i[s],
    verdict_differs: %i[a v], verdict_not_one: %i[a], report_line_longer: [], opens_as_another: %i[k],
    opens_without_board: %i[l], failure_keeps_transfer: %i[s], leads_nowhere: %i[s l], request_undecided: %i[m o],
    own_request_enters: [], start_not_one: %i[r k],
    mark_after_other_reset: %i[r k], load_mode_unasked: %i[r], watchdog_starts_normal: []
  }.freeze

  FOUND = %i[done load no_mark].freeze

  # As in TestSlot: each rule's sample, and everything its edits break.
  SAMPLES = {
    serial_chip_unknown: [[["serial_chip(chip: :nrf54l15, baud: 1000000).", "serial_chip(chip: :nrf54l15, baud: 1000000).\nserial_chip(chip: :nrf5340, baud: 1000000)."]],
                          [[:serial_chip_unknown, :nrf5340]]],
    word_long: [[["brought_by(name: :watchdog).", "brought_by(name: :watchdog_of_the_chip)."]],
                [[:word_long, "watchdog_of_the_chip"]]],
    shape_unknown: [[["name: :rule, shape: :refusal", "name: :rule, shape: :reason"]], [[:shape_unknown, :refuses, :rule]]],
    loader_field_gap: [[["line: :begin, position: 4", "line: :begin, position: 5"]], [[:loader_field_gap, :begin, 5]]],
    loader_text_not_last: [[["line: :begin, position: 3, name: :length, shape: :word",
                              "line: :begin, position: 3, name: :length, shape: :text"]], [[:loader_text_not_last, :begin]]],
    line_unchecked: [[["name: :check, shape: :word) if loader_line(name: l).",
                       "name: :check, shape: :word) if loader_line(name: l), l != :data."]], [[:line_unchecked, :data]]],
    line_unnumbered: [[["name: :number, shape: :word) if loader_line(name: l).",
                        "name: :number, shape: :word) if loader_line(name: l), l != :result."]], [[:line_unnumbered, :result]]],
    loader_tag_not_letters: [[['tag: "expects"', 'tag: "expects_"']], [[:loader_tag_not_letters, "expects_"]]],
    loader_tag_empty: [[['tag: "expects"', 'tag: ""']], [[:loader_tag_not_letters, ""]]],
    tag_taken: [[['tag: "publish"', 'tag: "end"']], [[:tag_taken, "end"]]],
    frame_bound_short: [[["name: :data_bytes, value: 384", "name: :data_bytes, value: 480"]], [[:frame_bound_short, :data]]],
    answer_bound_short: [[["name: :answer_line_bytes, value: 160", "name: :answer_line_bytes, value: 149"]],
                         [[:answer_bound_short, :opening]]],
    header_not_blocks: [[["w = (b + u - 1) / u * u", "w = b + u - u"]], [[:header_not_blocks, :nrf54l15]]],
    data_not_blocks: [[["name: :data_bytes, value: 384", "name: :data_bytes, value: 381"]], %i[nrf52833 nrf52840 nrf54l15].map { [:data_not_blocks, _1] }],
    data_not_groups: [[["name: :data_bytes, value: 384", "name: :data_bytes, value: 368"]], [[:data_not_groups]]],
    deadline_short: [[["name: :load_deadline_ms, value: 120000", "name: :load_deadline_ms, value: 7900"]],
                     %i[nrf52833 nrf52840 nrf54l15].map { [:deadline_short, _1] }],
    line_undecided: [[["refused_in(state: :asked, line: :data, rule: :no_begin).\n", ""]], [[:line_undecided, :asked, :data]]],
    line_decided_twice: [[["refused_in(state: :asked, line: :data", "refused_in(state: :asked, line: :clear, rule: :no_begin).\nrefused_in(state: :asked, line: :data"]],
                         [[:line_decided_twice, :asked, :clear]]],
    admits_an_answer: [[["admits(state: :receiving, line: :data).", "admits(state: :receiving, line: :data).\nadmits(state: :receiving, line: :expects)."]],
                       [[:admits_an_answer, :expects], [:leads_nowhere, :receiving, :expects]]],
    request_not_admitted: [[["admits(state: s, line: :request) if loader_state(name: s).",
                             "admits(state: s, line: :request) if loader_state(name: s, numbered: 1)."]],
                           [[:request_not_admitted, :unasked]]],
    unasked_takes_frame: [[["admits(state: s, line: :clear) if loader_state(name: s, numbered: 1).",
                            "admits(state: s, line: :clear) if loader_state(name: s)."]], [[:unasked_takes_frame, :clear]]],
    data_without_begin: [[["refused_in(state: :asked, line: :data, rule: :no_begin).", "admits(state: :asked, line: :data)."]],
                         [[:data_without_begin, :asked]]],
    end_before_last_byte: [[["refused_in(state: :receiving, line: :end, rule: :incomplete).", "admits(state: :receiving, line: :end)."]],
                           [[:end_before_last_byte, :receiving]]],
    report_line_longer: [[["name: :answer_line_bytes, value: 160", "name: :answer_line_bytes, value: 120"]],
                         [[:report_line_longer], *%i[opening result].map { [:answer_bound_short, _1] }]],
    opens_as_another: [[["opens_report(line: :result, as: :identity)", "opens_report(line: :result, as: :none)"]],
                       [[:opens_as_another, :none]]],
    opens_without_board: [[["opens_report(line: :result, as", "opens_report(line: :expects, as"]],
                          [[:opens_without_board, :expects]]],
    failure_keeps_transfer: [[["after_failure(state: :asked)", "after_failure(state: :complete)"]],
                             [[:failure_keeps_transfer, :complete]]],
    leads_nowhere: [[["leads(state: s, line: :end, to: :reset) if admits(state: s, line: :end).\n", ""]],
                    [[:leads_nowhere, :complete, :end]]],
    request_undecided: [[["request_outcome(mode: :normal, own: 1, outcome: :drop).", ""]], [[:request_undecided, :normal, 1]]],
    own_request_enters: [[["request_outcome(mode: :normal, own: 1, outcome: :drop).", "request_outcome(mode: :normal, own: 1, outcome: :enter)."]],
                         [[:own_request_enters]]],
    start_not_one: [[["not mark_taken(reason: r, mark: k), r != :watchdog.", "not mark_taken(reason: r, mark: k), r != :watchdog, r != :hand."]],
                    FOUND.map { [:start_not_one, :hand, _1] }],
    mark_after_other_reset: [[["mark_taken(reason: :software, mark: k) if", "mark_taken(reason: :power, mark: k) if mark_kind(name: k).\nmark_taken(reason: :software, mark: k) if"]],
                             %i[done load].map { [:mark_after_other_reset, :power, _1] }],
    load_mode_unasked: [[["r = :watchdog.\nstart(", "r != :software, r != :power, r != :hand.\nstart("],
                         ["not mark_taken(reason: r, mark: k), r != :watchdog.", "not mark_taken(reason: r, mark: k), r != :watchdog, r != :other."]],
                        [[:load_mode_unasked, :other]]],
    watchdog_starts_normal: [[["mode: :load, numbered: 0) if", "mode: :normal, numbered: 0) if"]], [[:watchdog_starts_normal]]]
  }.freeze

  # Faults of the judgment of a frame, and the cases that then differ.
  CASE_FAULTS = {
    "b > k." => ["b > k + 1.", [[:verdict_differs, :begin_too_long, :too_long]]],
    "h + b > n." => ["h + b > n + 1.", [[:verdict_differs, :data_one_past, :past_length]]],
    "o != h." => ["o > h.", [[:verdict_differs, :data_repeated, :offset]]],
    "h + b < n, chip" => ["h + b != n, chip", %i[data_one_past data_past_length].map { [:verdict_not_one, _1] }],
    "n != m." => ["n > m + 1.", [[:verdict_differs, :data_of_another, :dropped]]]
  }.freeze

  def program(edits = [])
    slot = edits.reduce(LOADER) do |text, (from, to)|
      raise "#{from.inspect} is not once in loader.dl" unless text.scan(from).size == 1

      text.sub(from) { to }
    end
    Strata.program(text: SLOT + slot)
  end

  def findings(database)
    database.check.findings.map do |finding|
      next finding.inspect unless finding.is_a?(Strata::Violation)

      [finding.label, *KEYS.fetch(finding.label).map { finding.bindings[_1] }]
    end.uniq.sort_by(&:to_s)
  end

  def model = program.database(files: CASES).check!

  def test_loader_has_no_findings = assert_empty(findings(program.database(files: CASES)))

  SAMPLES.each do |name, (edits, expected)|
    define_method("test_refused_#{name}") do
      assert_equal expected.sort_by(&:to_s), findings(program(edits).database)
    end
  end

  def test_case_faults
    CASE_FAULTS.each do |from, (to, expected)|
      assert_equal expected.sort_by(&:to_s), findings(program([[from, to]]).database(files: CASES))
    end
  end

  def test_every_rule_is_broken
    broken = (SAMPLES.values + CASE_FAULTS.values).flat_map(&:last)
    declared = LOADER.scan(/^forbid (\w+)/).flatten.uniq.map(&:to_sym)
    assert_equal declared.sort, broken.map(&:first).uniq.sort
    assert_equal declared.sort, KEYS.keys.sort
  end

  def test_every_verdict_and_state_has_a_case
    assert_equal model.rows(:verdict).map(&:name).sort - [:memory], model.rows(:judged).map(&:verdict).uniq.sort
    assert_equal %i[asked complete receiving unasked], model.rows(:arrives_in).map(&:state).uniq.sort
  end

  def test_starts
    starts = model.rows(:start).to_h { [[_1.reason, _1.mark], [_1.mode, _1.numbered]] }
    others = %i[power hand other].product(FOUND).to_h { [_1, [:normal, 0]] }
    watchdog = FOUND.to_h { [[:watchdog, _1], [:load, 0]] }
    assert_equal({ %i[software load] => [:load, 1], %i[software done] => [:normal, 1], %i[software no_mark] => [:normal, 0],
                   **others, **watchdog }, starts)
  end

  # The longest line of each kind, spelled out from its fields.
  def test_longest_lines
    texts = { word: "ffffffff", digest: "f" * 64, name: "v" * 48, text: "b" * 48, bytes: ["\xff" * 384].pack("m0"),
              brought_by: "w" * 16, refusal: "r" * 16 }
    model.rows(:loader_line).each do |line|
      fields = model.rows(:loader_field, line: line.name).sort_by(&:position)
      rest = [line.tag, *fields.drop(1).map { texts.fetch(_1.shape) }]
      text = [rest.first, format("%08x", Zlib.crc32(rest.join(" "))), *rest.drop(1)].join(" ")
      assert_equal model.rows(:loader_longest, line: line.name).first.bytes, "#{text}\n".bytesize, line.name
    end
  end

  def test_figures
    rates = model.rows(:constant).select { _1.name.end_with?("_console_baud") }
    assert_equal [[:nrf52833_console_baud, 115_200], [:nrf52840_console_baud, 115_200], [:nrf54l15_console_baud, 1_000_000]],
                 rates.map { [_1.name, _1.value] }
    longest = model.rows(:loader_longest).to_h { [_1.line, _1.bytes] }
    assert_equal({ request: 23, begin: 98, data: 545, end: 26, clear: 24, opening: 149, expects: 35, refuses: 43,
                   result: 132 }, longest)
    assert_equal [[:nrf52833, 44], [:nrf52840, 44], [:nrf54l15, 48]], model.rows(:header_write).map { [_1.chip, _1.bytes] }
    assert_equal [[:nrf52833, 204_160, 17_722], [:nrf52840, 396_140, 34_387], [:nrf54l15, 396_140, 3_961]],
                 model.rows(:load_wire).map { [_1.chip, _1.characters, _1.ms] }.sort
  end
end

class TestText < Minitest::Test
  DIR = __dir__
  FILES = [File.join(DIR, "..", "isa", "program_text.dl"), File.join(DIR, "slot.dl"), File.join(DIR, "loader.dl")].freeze
  TEXT = File.read(File.join(DIR, "text.dl"))
  CASES = %w[text_reports text_lines].map { File.join(DIR, "cases", "#{_1}.dl") }.freeze

  # The bindings that name what a finding is about, per constraint.
  KEYS = {
    text_unchecked: %i[k], text_unnumbered: %i[k], text_line_not_the_room: %i[b],
    plain_record_cut: %i[r], spelling_off_the_line: %i[v c], spelling_begins_another: %i[v w],
    request_byte_on_the_console: %i[v], request_byte_near_the_console: %i[c],
    shown_differs: %i[t], rest_believed: %i[l], text_line_over_its_record: %i[b], report_share_unstated: %i[k],
    words_differ: %i[l i], words_unexpected: %i[l i], text_unaccounted: %i[l],
    # Those of slot.dl that an edit of text.dl breaks.
    text_not_last: %i[k], field_gap: %i[k p], whole_differs: %i[r]
  }.freeze

  # As in TestSlot: each rule's sample, and everything its edits break.
  SAMPLES = {
    text_unchecked: [[["field_of(kind: :bare_count, position: 1, name: :check, form: :word)", "field_of(kind: :bare_count, position: 1, name: :sum, form: :word)"]],
                     [[:text_unchecked, :bare_count]]],
    text_unnumbered: [[["field_of(kind: :bare_count, position: 2, name: :number, form: :long_word)", "field_of(kind: :bare_count, position: 2, name: :number, form: :word)"]],
                      [[:text_unnumbered, :bare_count]]],
    text_line_not_the_room: [[["least: 1, most: 118", "least: 1, most: 117"]], [[:text_line_not_the_room, 158]]],
    plain_record_cut: [[["least: 1, most: 118", "least: 1, most: 100"]], [[:plain_record_cut, 99], [:text_line_not_the_room, 141]]],
    spelling_off_the_line: [[['"0123456789abcdef"', "\"0123456789abcde\u00e9\""]],
                            ((0..31).to_a + (127..255).to_a).select { _1 % 16 == 15 || _1 >= 240 }.map { [:spelling_off_the_line, _1, "\u00e9"] }],
    spelling_begins_another: [[["not named_escape(value: v).\nspelling(value: v, text: s) if named_escape(value: v, char: c)",
                                "v != 10.\nspelling(value: v, text: s) if named_escape(value: v, char: c), v = 10"]],
                              [0, *(1..9), *(11..31), *(127..255), 10].map { [:spelling_begins_another, 92, _1] }],
    request_byte_on_the_console: [[["request_byte(value: 149).", "request_byte(value: 10)."]],
                                  [[:request_byte_on_the_console, 10], [:request_byte_near_the_console, 42], [:request_byte_near_the_console, 74]]],
    request_byte_near_the_console: [[["request_byte(value: 149).", "request_byte(value: 21)."]],
                                    [[:request_byte_near_the_console, 53], [:request_byte_near_the_console, 85]]],
    text_line_over_its_record: [[["form(name: :long_word, alphabet: :hex, least: 16, most: 16)", "form(name: :long_word, alphabet: :hex, least: 24, most: 24)"],
                                 ["least: 1, most: 118", "least: 1, most: 110"]], [[:text_line_over_its_record, 159]]],
    report_share_unstated: [[["repeated(kind: :text, bound: :report_texts).", "repeated(kind: :text, bound: :report_texts).\nrepeated(kind: :app, bound: :report_texts)."]],
                            [[:report_share_unstated, :app]]],
    text_in_the_middle: [[["position: 3, name: :slot, form: :word", "position: 5, name: :slot, form: :word"]],
                         [[:field_gap, :text, 4], [:text_not_last, :text]]]
  }.freeze

  # Faults of the order, of the cut and of a reader, and the cases that then
  # differ. The texts are those of said_texts.rb.
  CASE_FAULTS = {
    "a record cut within a character" =>
      [["n > b, cut_falls(text: t, wanted: b, at: e).", "n > b, cut_falls(text: t, wanted: b), e = b."],
       %i[four_at_97 three_at_98 two_at_99 no_character four_that_begin_none ends_in_none].map { [:shown_differs, _1] }],
    "a search for a character one byte too far" =>
      [["looks_back(bytes: 3).", "looks_back(bytes: 3).\nlooks_back(bytes: 4)."],
       [%i[shown_differs four_that_begin_none], %i[shown_differs no_character]]],
    "a cut that never falls where it is wanted" =>
      [["looks_back(bytes: 0).\n", ""],
       %i[one_over starts_at_the_bound backslashes controls].map { [:shown_differs, _1] }],
    "a line of eight bytes more than its room" => [["a <= r, b <= w }", "a <= r, b <= w + 8 }"], %i[accents backslashes controls no_character].map { [:shown_differs, _1] }],
    "a report that says a fault first" =>
      [["follow(from: :text, to: :bare_count).\n", "follow(from: :text, to: :bare_count).\nfollow(from: :faulted, to: :text).\n"],
       [%i[whole_differs fault_above_the_text]]],
    "a reader that skips the check" =>
      [["heard(listener: l, at: i, sound: 1), i > 1.", "heard(listener: l, at: i), i > 1."],
       [[:words_unexpected, :cut_by_an_opening, 7], [:words_differ, :changed_on_the_wire, 4],
        [:words_differ, :joined_by_a_loss, 3], [:words_unexpected, :damaged_count, 3], [:words_unexpected, :damaged_count, 4],
        [:words_unexpected, :joined_by_a_loss, 2]]],
    "a reader that takes its first bytes for a line" =>
      [["heard(listener: l, at: i, sound: 1), i > 1.", "heard(listener: l, at: i, sound: 1)."],
       [[:rest_believed, :begins_in_a_text], [:rest_believed, :begins_in_a_text_that_spells_a_text],
        [:words_differ, :begins_in_a_text_that_spells_a_text, 2], [:words_unexpected, :begins_in_a_text_that_spells_a_text, 1]]],
    "a reader that takes a count for a text" =>
      [["number: n) if heard(listener: l, at: i, kind: :bare_count,", "number: n + 1) if heard(listener: l, at: i, kind: :bare_count,"],
       [*%i[changed_on_the_wire cut_by_an_opening damaged_count refused_as_the_last].map { [:text_unaccounted, _1] },
        [:words_unexpected, :from_the_start, 5]]],
    "a reader that forgets what it missed of a new start" =>
      [["lost: n, again: 1)", "lost: n - n, again: 1)"], [[:words_differ, :started_again_and_missed, 4]]]
  }.freeze

  def program(edits = [])
    text = edits.reduce(TEXT) do |rules, (from, to)|
      raise "#{from.inspect} is not once in text.dl" unless rules.scan(from).size == 1

      rules.sub(from) { to }
    end
    Strata.program(files: FILES, text:, name: "text.dl")
  end

  def cases(edits = []) = program(edits).database(files: CASES).with(text: SaidTexts.rows, name: "texts")

  def findings(database)
    database.check.findings.map do |finding|
      next finding.inspect unless finding.is_a?(Strata::Violation)

      [finding.label, *KEYS.fetch(finding.label).map { finding.bindings[_1] }]
    end.uniq.sort_by(&:to_s)
  end

  def model = @model ||= cases.check!

  def test_text_has_no_findings
    assert_empty findings(program.database)
    assert_empty findings(cases)
  end

  SAMPLES.each do |name, (edits, expected)|
    define_method("test_refused_#{name}") do
      assert_equal expected.sort_by(&:to_s), findings(program(edits).database)
    end
  end

  CASE_FAULTS.each do |name, (edit, expected)|
    define_method("test_#{name.tr(" ", "_")}") do
      assert_equal expected.sort_by(&:to_s), findings(cases([edit]))
    end
  end

  def test_every_rule_is_broken
    broken = (SAMPLES.values + CASE_FAULTS.values).flat_map(&:last).map(&:first).uniq
    declared = TEXT.scan(/^forbid (\w+)/).flatten.uniq.map(&:to_sym)
    assert_equal declared.sort, (broken & declared).sort
  end

  # Every pair that a text line stands in has a whole report.
  def test_every_pair_is_used
    whole = model.rows(:report, whole: 1).map(&:id)
    used = whole.flat_map { |id| model.rows(:said, report: id).sort_by(&:at).map(&:kind).each_cons(2).to_a }
    pairs = model.rows(:follow).map { [_1.from, _1.to] }.select { _1.intersect?(%i[text bare_count]) }
    assert_empty pairs - used
  end

  # Every byte has the spelling written here, all of them are printable, and a
  # line is read back as the bytes that it was made of.
  def test_spellings
    assert_equal (0..255).map { SaidTexts.spell(_1) }, model.rows(:spelling).sort_by(&:value).map(&:text)
    bytes = (0..255).to_a.reverse
    text = bytes.map { SaidTexts.spell(_1) }.join
    assert_match(/\A[ -~]*\z/, text)
    read = text.scan(/\\n|\\\\|\\x\h\h|[^\\]/).map { |s| s == "\\n" ? 10 : s == "\\\\" ? 92 : s.start_with?("\\x") ? s[2..].hex : s.ord }
    assert_equal bytes, read
  end

  # The longest lines, spelled out from their fields.
  def test_longest_lines
    { text: ["text", "0123456789abcdef", "00000001", "+#{"a" * 117}"], bare_count: ["count", "0123456789abcdef"] }.each do |kind, (tag, *fields)|
      line = [tag, format("%08x", Zlib.crc32([tag, *fields].join(" "))), *fields].join(" ")
      assert_equal model.fetch(:longest, kind:).bytes, "#{line}\n".bytesize, kind
    end
  end

  # The longest report: a newline, the line of a result, one line of each kind
  # that is said once, 64 processes that faulted with four callers each, and a
  # full queue of texts that are all escapes.
  def test_figures
    assert_equal 42, model.fetch(:constant, name: :report_texts).value
    once = %i[present app bare_count more store rows silent started advertises connected outstanding close].sum { model.fetch(:longest, kind: _1).bytes }
    process = %i[process faulted].sum { model.fetch(:longest, kind: _1).bytes } + (4 * model.fetch(:longest, kind: :caller).bytes)
    assert_equal 1 + 132 + once + (64 * process) + (4 * 512), model.rows(:longest_report).first.bytes
    assert_equal [[:nrf52833, 1240], [:nrf52840, 1240], [:nrf54l15, 143]], model.rows(:report_wire).map { [_1.chip, _1.ms] }.sort
    assert_equal({ request_byte: 149, request_line_bytes: 25, report_wire_ms: 1240 }, model.rows(:loader_bound).to_h { [_1.name, _1.value] })
  end
end

class TestRam < Minitest::Test
  DIR = __dir__
  FILES = %w[../isa/program_text.dl slot.dl loader.dl text.dl].map { File.join(DIR, _1) }.freeze
  RULES = %w[console_service.dl ram.dl].map { File.read(File.join(DIR, _1)) }.join.freeze
  CASES = [File.join(DIR, "cases", "ram_arrivals.dl")].freeze

  # The bindings that name what a finding is about, per constraint.
  KEYS = {
    link_end_undecided: %i[s], link_keeps_transfer: %i[t], ram_start_undecided: %i[k],
    load_start_unopened: %i[k], load_start_runs: %i[p], slot_read_without_load: %i[k], console_reads_outside_load: %i[k],
    unit_below_frame: %i[c], mark_missing: %i[c], mark_over_kept: %i[n], mark_over_slot: [], console_side_unnamed: %i[s], console_identifier_not_drawn: %i[n],
    # Those of the two other files that an edit here breaks.
    slot_over_kept: %i[n], verdict_differs: %i[a v]
  }.freeze

  # As in TestSlot: each rule's sample, and everything its edits break.
  SAMPLES = {
    unit_below_frame: [[["erase_bytes: 512", "erase_bytes: 256"]], [%i[unit_below_frame banglejs2]]],
    mark_missing: [[["ram_mark(chip: :banglejs2, offset: 180208).", ""]], [%i[mark_missing banglejs2]]],
    a_mark_that_the_loader_clears: [[["offset: 180208).", "offset: 32316)."], ["name: :firmware, offset: 0, bytes: 180208", "name: :firmware, offset: 0, bytes: 32000"]],
                                    [%i[mark_over_kept loader_data]]],
    mark_over_slot: [[["offset: 180208).", "offset: 180216)."]], [%i[mark_over_slot]]],
    link_end_undecided: [[["numbered: 1), after_failure", "numbered: 1, begun: 0), after_failure"]],
                         [%i[link_end_undecided receiving], %i[link_end_undecided complete]]],
    a_second_link_goes_on: [[["numbered: 1), after_failure(state: t).", "numbered: 1), t = s."]],
                            [%i[link_keeps_transfer receiving], %i[link_keeps_transfer complete]]],
    ram_start_undecided: [[["ram_start(mark: :no_mark, mode: :normal, numbered: 0, loads: :firmware).", ""]],
                          [%i[ram_start_undecided no_mark]]],
    a_failure_opens: [[["mark: :no_mark, mode: :normal, numbered: 0, loads: :firmware", "mark: :no_mark, mode: :load, numbered: 0, loads: :nothing"]],
                      [%i[load_start_unopened no_mark]]],
    load_start_runs: [[["mode: :load, numbered: 1, loads: :nothing", "mode: :load, numbered: 1, loads: :firmware"]],
                      [%i[load_start_runs firmware]]],
    the_slot_read_without_the_mark: [[["numbered: 0, loads: :firmware", "numbered: 0, loads: :slot"]],
                                     [%i[slot_read_without_load no_mark]]],
    the_row_in_the_normal_table: [[["console_serves(mark: :load, side: :to_board).", "console_serves(mark: k, side: :to_board) if ram_start(mark: k, numbered: 1)."]],
                                  [%i[console_reads_outside_load done]]],
    console_side_unnamed: [[[/^console_identifier\(name: :to_board.*$/, ""]], [%i[console_side_unnamed to_board]]],
    an_identifier_of_the_derived_kind: [[["d31f16725e9d48be", "d31f16725e9d58be"]], [%i[console_identifier_not_drawn service]]],
    an_identifier_cut: [[["aff0f1310bc9c494", "aff0f1310bc9c4"]], [%i[console_identifier_not_drawn service]]],
    a_slot_under_the_loaders_stack: [[["slot_offset: 180224", "slot_offset: 180736"]], [%i[slot_over_kept loader_stack]]]
  }.freeze

  # Faults that the cases show.
  CASE_FAULTS = {
    "a request that is obeyed" =>
      [["dropped(arrival: a) if arrival(id: a, chip: c, line: :request), ram_slot(chip: c).", ""],
       %i[request_of_a_stranger request_of_its_own].map { [:verdict_differs, _1, :dropped] }],
    "a memory of write blocks" => [["write_bytes: 1,", "write_bytes: 4,"], [%i[verdict_differs odd_bytes taken]]]
  }.freeze

  def program(edits = [])
    text = edits.reduce(RULES) do |rules, (from, to)|
      raise "#{from.inspect} is not once in the rules" unless rules.scan(from).size == 1

      rules.sub(from) { to }
    end
    Strata.program(files: FILES, text:, name: "ram.dl")
  end

  def findings(database)
    database.check.findings.map do |finding|
      next finding.inspect unless finding.is_a?(Strata::Violation)

      [finding.label, *KEYS.fetch(finding.label).map { finding.bindings[_1] }]
    end.uniq.sort_by(&:to_s)
  end

  def model = @model ||= program.database(files: CASES).check!

  def test_ram_has_no_findings
    assert_empty findings(program.database(files: CASES))
  end

  SAMPLES.each do |name, (edits, expected)|
    define_method("test_refused_#{name}") do
      assert_equal expected.sort_by(&:to_s), findings(program(edits).database)
    end
  end

  CASE_FAULTS.each do |name, (edit, expected)|
    define_method("test_#{name.tr(" ", "_")}") do
      assert_equal expected.sort_by(&:to_s), findings(program([edit]).database(files: CASES))
    end
  end

  def test_every_rule_is_broken
    declared = RULES.scan(/^forbid (\w+)/).flatten.uniq.map(&:to_sym)
    assert_equal declared.sort, (SAMPLES.values.flat_map(&:last).map(&:first).uniq & declared).sort
  end

  # Which program each start may run, by the mark and the slot's state.
  def test_programs
    loads = model.rows(:ram_program).map { [_1.mark, _1.state, _1.loads] }
    others = loads.select { |mark, _state, _loads| mark == :done }
    assert_equal [%i[done foreign firmware], %i[done none firmware], %i[done present slot]], others.sort
    assert_equal %i[load nothing no_mark firmware].each_slice(2).to_a.sort, (loads - others).map { |m, _s, l| [m, l] }.uniq.sort
    assert_equal [%i[done to_host], %i[load to_board], %i[load to_host]], model.rows(:console_serves).map { [_1.mark, _1.side] }.sort
  end

  def test_figures
    figures = model.rows(:constant).to_h { [_1.name, _1.value] }
    assert_equal [0x2002BFF0, 0x2002C000, 0x2002C200, 65_024],
                 %i[mark header image].map { figures.fetch(:"banglejs2_#{_1}_address") } << figures.fetch(:banglejs2_capacity)
  end
end
