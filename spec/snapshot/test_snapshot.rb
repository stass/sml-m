# frozen_string_literal: true

# Tests of spec/snapshot: the bytes of a snapshot of an engine.
#
#   ruby -I tools/strata/lib spec/snapshot/test_snapshot.rb
#
# Every case asserts its complete list of findings. A forbidden sample is the
# specification with an edit, refused by the rule it breaks alone.

require "minitest/autorun"
require "strata"

class TestSnapshot < Minitest::Test
  FILE = File.join(__dir__, "snapshot.dl")
  TEXT = File.read(FILE).freeze

  def program(*edits)
    text = edits.reduce(TEXT) do |t, (from, to)|
      assert_equal 1, t.scan(from).size, "#{from.inspect} is not in the specification once"
      t.sub(from) { to }
    end
    Strata.program(files: [], text:, name: FILE)
  end

  def findings(*edits)
    program(*edits).database.check!
    []
  rescue Strata::Rejected => e
    e.findings.map { |f| f.to_s[/\b(?:position_left_out|record_says_nothing|lone|one|range|domain)\b/] || f.to_s }
  end

  def model = @model ||= program.database.check!

  # Every byte of a record belongs to one field, the kind first, the checksum last.
  def test_the_fields_tile_each_record
    sizes = model.rows(:layout).to_h { [_1.name, _1.bytes] }
    assert_equal({ app: 36, engine: 40, process: 164 }, sizes)
    sizes.each do |name, bytes|
      fields = model.rows(:field, layout: name).sort_by(&:offset)
      assert_equal %i[kind checksum], [fields.first.name, fields.last.name]
      ends = fields.map { _1.offset + _1.size }
      assert_equal [0, *ends], [*fields.map(&:offset), bytes]
    end
  end

  def test_the_factor_can_be_undone
    factor = model.rows(:constant, name: :sum_factor).first.value
    assert_equal 0x9E3779B1, factor
    assert_equal 1, factor % 2
  end

  def test_a_position_left_out
    assert_equal %w[position_left_out],
                 findings(["says(record: :engine, position: 7,", "says(record: :engine, position: 8,"])
  end

  def test_a_record_that_says_nothing
    assert_equal %w[record_says_nothing],
                 findings(["record_kind(name: :process, code: 3).",
                           "record_kind(name: :process, code: 3).\nrecord_kind(name: :empty, code: 4)."])
  end
end
