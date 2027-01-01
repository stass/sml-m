# frozen_string_literal: true

# Tests of spec/store: the bytes of a snapshot, a value's key, and the bounds
# of the values that a board keeps without power.
#
#   ruby -I tools/strata/lib spec/store/test_store.rb
#
# Every case asserts its complete list of findings. A forbidden sample is the
# specification or a case with edits, and lists every finding that they make.

require "minitest/autorun"
require "digest"
require "zlib"
require "strata"

class TestStore < Minitest::Test
  ROOT = File.expand_path("../..", __dir__)
  RULES = %w[spec/slot/slot.dl spec/store/kept_page.dl spec/store/store.dl].map { File.read(File.join(ROOT, _1)) }.join.freeze
  CASES = Dir[File.join(__dir__, "cases", "*.dl")].sort.map { File.read(_1) }.join.freeze

  # The binding that names what a finding is about.
  KEYS = {
    position_left_out: :p, check_not_first: :a, count_past_its_field: :f, whole_differs: :s, entry_past_the_slot: :s,
    length_unstated: :s, number_of_another_width: :v, values_past_the_slot: :p, values_within_the_slot: :p,
    unit_not_pages: :c, page_not_blocks: :c, range_without_erases: :c, erases_without_range: :c, pace_wears_out: :p,
    pace_past_the_least: :p, pace_not_steps: :p, turn_runs_out: :w
  }.freeze

  PACE_RULE = /^pace\(chip: c, ms: p\) if\n.*?\.\n/m
  RANGE = "store_range(chip: :rp2040, offset: 1314816, units: 16).\n"
  SLOT = "kept_constant(name: :page_bytes, value: 256)"
  ERASES = "unit_erases(chip: :rp2040, erases: 100000).\n"

  # Samples with edits of the specification, without the cases.
  SAMPLES = {
    "a pace written by hand" => [[[PACE_RULE, "pace(chip: :rp2040, ms: 4000)."]], [[:pace_wears_out, 4000]]],
    "a slow one written by hand" => [[[PACE_RULE, "pace(chip: :rp2040, ms: 20000)."]], [[:pace_past_the_least, 20_000]]],
    "a pace rounded down" => [[["p = (l + w * s - 1)", "p = l"]], [[:pace_wears_out, 12_000]]],
    "a pace between two steps" => [[[PACE_RULE, "pace(chip: :rp2040, ms: 12500)."]], [[:pace_not_steps, 12_500]]],
    "a turn of two bytes" => [[["name: :turn, type: :u32", "name: :turn, type: :u16"]], [[:turn_runs_out, 25_600_000]]],
    "a slot of 512 bytes" => [[[SLOT, SLOT.sub("256", "512")]], [[:count_past_its_field, :length]]],
    "a slot that divides no unit" => [[[SLOT, SLOT.sub("256", "768")], ["name: :length, type: :u8", "name: :length, type: :u16"]],
                                      [[:unit_not_pages, :rp2040]]],
    "a slot of half a page" => [[[SLOT, SLOT.sub("256", "128")]], [[:page_not_blocks, :rp2040]]],
    "a check behind the format" => [[["head, position: 1, name: :check", "head, position: 2, name: :check"],
                                     ["head, position: 2, name: :format", "head, position: 1, name: :format"]],
                                    [[:check_not_first, :head]]],
    "a gap in the head" => [[["head, position: 4, name: :turn", "head, position: 5, name: :turn"]], [[:position_left_out, 5]]],
    "a range whose wear is unread" => [[[ERASES, ""]], [[:range_without_erases, :rp2040]]],
    "wear without a range" => [[[ERASES, "#{ERASES}unit_erases(chip: :rp2350, erases: 100000).\n"]],
                               [[:erases_without_range, :rp2350]]],
    "two counts of units" => [[[RANGE, "#{RANGE}store_range(chip: :rp2350, offset: 1314816, units: 8).\n"],
                               [ERASES, "#{ERASES}unit_erases(chip: :rp2350, erases: 100000).\n"]],
                              ["Duplicate store_constant range_units"]]
  }.freeze

  # Samples with edits of the cases, or of the specification under them.
  CASE_SAMPLES = {
    "a number too many" => [[["line(program: :numbers, value: \"v17\", kind: :number, bytes: 4).",
                              "line(program: :numbers, value: \"v17\", kind: :number, bytes: 4).\n" \
                              "line(program: :numbers, value: \"v18\", kind: :number, bytes: 4)."]],
                            [[:values_past_the_slot, :numbers]]],
    "a value that fits, refused" => [[["value: \"all\", kind: :bytes, bytes: 235", "value: \"all\", kind: :bytes, bytes: 234"]],
                                     [[:values_within_the_slot, :too_long]]],
    "an entry's first bytes not counted" => [[["n = k * e + s", "n = s, k >= 0, e > 0"]],
                                             [[:values_within_the_slot, :two_halves], [:values_within_the_slot, :too_long]]],
    "a number of eight bytes" => [[["value: \"best\", kind: :number, bytes: 4", "value: \"best\", kind: :number, bytes: 8"]],
                                  [[:number_of_another_width, "best"]]],
    "the check not asked" => [[["found(slot: s, check_holds: 1, format: f, used: u)", "found(slot: s, format: f, used: u)"]],
                              [[:length_unstated, :damaged]]],
    "the format not asked" => [[["store_constant(name: :format, value: f),\n  store_constant", "f >= 0,\n  store_constant"]],
                               [[:whole_differs, :other_format]]],
    "the bytes used not bounded" => [[["r), u <= r.", "r), u <= r + 1."]],
                                     [[:whole_differs, :used_past_slot], [:entry_past_the_slot, :used_past_slot]]],
    "a length not bounded" => [[["n = a + e + l, n <= u.", "n = a + e + l."]],
                               [[:entry_past_the_slot, :value_past_slot]]],
    "an end short of the bytes used" => [[["whole(slot: s) if begins(slot: s, at: u), found(slot: s, used: u).",
                                           "whole(slot: s) if begins(slot: s, at: n), found(slot: s, used: u), n <= u."]],
                                         %i[value_past_used entry_cut value_past_slot].map { [:whole_differs, _1] }],
    "a whole slot called broken" => [[["judged(slot: :empty_value, whole: 1)", "judged(slot: :empty_value, whole: 0)"]],
                                     [[:whole_differs, :empty_value]]],
    "a length that no case states" => [[["length_at(slot: :two, at: 14, length: 3).\n", ""]],
                                       [[:length_unstated, :two], [:whole_differs, :two]]],
    "a separator in a project's name" => [[["project: \"lam\"", "project: \"lam/p\""]], [[:separator_in_name, "lam/p"]]],
    "a separator in a value's name" => [[["value: \"psaved\"", "value: \"p/saved\""]], [[:separator_in_name, "p/saved"]]]
  }.freeze

  def summary(finding)
    case finding
    in Strata::Violation[label: :separator_in_name] then [:separator_in_name, finding.bindings[:p] || finding.bindings[:v]]
    in Strata::Violation then [finding.label, finding.bindings[KEYS.fetch(finding.label)]]
    in Strata::Duplicate then "Duplicate #{finding.relation} #{finding.key.values.join(' ')}"
    end
  end

  def edited(edits, text)
    edits.reduce(text) do |t, (from, to)|
      assert_equal 1, t.scan(from).size, "#{from.inspect} is not there once"
      t.sub(from) { to }
    end
  end

  def assert_findings(expected, database, name = nil)
    found = database.check.findings.map { summary(_1) }.uniq
    assert_equal expected.sort_by(&:to_s), found.sort_by(&:to_s), name
  end

  def model = @model ||= Strata.program(text: RULES).database(text: CASES).check!

  def constant(name) = model.rows(:store_constant, name:).first.value

  def test_store_has_no_findings
    assert_findings([], Strata.program(text: RULES).database)
    assert_findings([], Strata.program(text: RULES).database(text: CASES))
  end

  def test_every_rule_is_broken
    SAMPLES.each { |name, (edits, expected)| assert_findings(expected, Strata.program(text: edited(edits, RULES)).database, name) }
    CASE_SAMPLES.each do |name, (edits, expected)|
      of_rules, of_cases = edits.partition { |from, _| RULES.include?(from) }
      database = Strata.program(text: edited(of_rules, RULES)).database(text: edited(of_cases, CASES))
      assert_findings(expected, database, name)
    end
    broken = (SAMPLES.values + CASE_SAMPLES.values).flat_map(&:last).grep(Array).map(&:first)
    assert_equal %w[kept_page.dl store.dl].map { File.read(File.join(__dir__, _1)) }.join.scan(/^forbid (\w+)/).flatten.map(&:to_sym).uniq.sort, broken.uniq.sort
  end

  def test_the_fields_tile_each_part
    sizes = model.rows(:kept_layout).to_h { [_1.name, _1.bytes] }
    assert_equal({ head: 12, entry: 10 }, sizes)
    sizes.each do |name, bytes|
      fields = model.rows(:kept_field, layout: name).sort_by(&:offset)
      assert_equal [0, *fields.map { _1.offset + _1.size }], [*fields.map(&:offset), bytes]
    end
  end

  # A key as anybody computes it.
  def test_keys
    texts = model.rows(:keyed_text).to_h { [[_1.project, _1.value], _1.text] }
    keys = model.rows(:key_of)
    keys.each do |row|
      assert_equal row.key, Digest::SHA1.hexdigest(texts.fetch([row.project, row.value]))[0, 2 * constant(:key_bytes)]
    end
    assert_equal keys.size, keys.map(&:key).uniq.size
    assert_equal "lamp/saved", texts.fetch(%w[lamp saved])
    assert_empty model.rows(:kept_entry).map(&:key) - keys.map(&:key)
  end

  # The example's bytes, packed here without the layout's relations.
  def test_the_example
    example = model.rows(:example).first
    entries = model.rows(:kept_entry).sort_by(&:position).map do |row|
      value = [row.value].pack("H*")
      [row.key].pack("H*") + [{ number: 1, bytes: 2 }.fetch(row.kind), value.bytesize].pack("CC") + value
    end.join
    behind = ([1, entries.bytesize, example.turn].pack("vvV") + entries).ljust(252, "\xFF".b)
    assert_equal example.bytes, ([Zlib.crc32(behind)].pack("V") + behind)[0, 12 + entries.bytesize].unpack1("H*")
  end

  def test_figures
    assert_equal [256, 244, 234], %i[slot_bytes entries_bytes greatest_bytes].map { constant(_1) }
    assert_equal [16, 16, 16], %i[range_units unit_slots allowance].map { constant(_1) }
    assert_equal [250, 5000, 13_000], %i[rest_ms latest_ms rp2040_pace_ms].map { constant(_1) }
    assert_equal [4, 0xFF, 0xFFFFFFFF], %i[checked_from fill_byte greatest_turn].map { constant(_1) }
  end
end
