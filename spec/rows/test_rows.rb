# frozen_string_literal: true

# Tests of spec/rows: the bytes of a unit's head and of a page of rows, the
# names of a table, and when a page is due.
#
#   ruby -I tools/strata/lib spec/rows/test_rows.rb
#
# Every case asserts its complete list of findings. A forbidden sample is the
# specification or a case with edits, and lists every finding that they make.

require "minitest/autorun"
require "zlib"
require "strata"

class TestRows < Minitest::Test
  ROOT = File.expand_path("../..", __dir__)
  RULES = %w[spec/slot/slot.dl spec/store/kept_page.dl spec/rows/rows.dl].map { File.read(File.join(ROOT, _1)) }.join.freeze
  CASES = Dir[File.join(__dir__, "cases", "*.dl")].sort.map { File.read(_1) }.join.freeze

  # The bindings that name what a finding is about.
  KEYS = {
    position_left_out: %i[a p], check_not_first: %i[a], count_past_its_field: %i[a f], unit_not_pages: %i[c], page_not_blocks: %i[c],
    head_past_page: [], columns_without_row: %i[k], reading_differs: %i[p], page_unjudged: %i[p], fields_unstated: %i[p],
    name_length_differs: %i[p i], unit_differs: %i[u], due_differs: %i[i], bytes_unstated: %i[p]
  }.freeze

  PAGE = "kept_constant(name: :page_bytes, value: 256)"
  NAME_BYTES = /^rows_constant\(name: :name_bytes, .*?\.\n/m
  DUE = "is_due(page: i) if open_page(id: i, "

  # Samples with edits of the specification, without the cases.
  SAMPLES = {
    "names a byte longer than the head has room for" =>
      [[[NAME_BYTES, "rows_constant(name: :name_bytes, value: 24).\n"]], [[:head_past_page]]],
    "more columns than a page has room for in a row" =>
      [[["name: :columns_most, value: 8", "name: :columns_most, value: 59"]], [[:columns_without_row, 59]]],
    "a start's number of one byte behind a larger range" =>
      [[["head, position: 4, name: :number, type: :u16", "head, position: 4, name: :number, type: :u8"],
        ["counts(part: :head, field: :number, most: n)", "counts(part: :head, field: :number, most: n + 100)"]],
       [%i[count_past_its_field head number]]],
    "a wait past its field" => [[["name: :later, type: :u32", "name: :later, type: :u16"]], [%i[count_past_its_field row later]]],
    "a check behind the layout" =>
      [[["part: :rows, position: 1, name: :check", "part: :rows, position: 2, name: :check"],
        ["part: :rows, position: 2, name: :layout", "part: :rows, position: 1, name: :layout"]],
       [%i[check_not_first rows], "Duplicate kept_constant checked_from"]],
    "a gap in the head" =>
      [[["head, position: 4, name: :number", "head, position: 5, name: :number"]], [[:position_left_out, :head, 5]]],
    "a page that divides no unit" => [[[PAGE, PAGE.sub("256", "768")]], [%i[unit_not_pages rp2040]]],
    "a page of half a write" => [[[PAGE, PAGE.sub("256", "128")]], [%i[page_not_blocks rp2040]]]
  }.freeze

  # Samples with edits of the cases, or of the specification under them.
  CASE_SAMPLES = {
    "the check not asked" =>
      [[["is_whole(page: p) if found_page(page: p, check_holds: 1).", "is_whole(page: p) if found_page(page: p)."]],
       [*%i[damaged unchecked erased].map { [:reading_differs, _1] }, *%i[damaged_head damaged_rows].map { [:unit_differs, _1] }]],
    "the layout of a head not asked" =>
      [[["page_layout(part: :head, code: c), columns(count: k),", "page_layout(part: :head), columns(count: k), c > 0,"]],
       [%i[reading_differs later_layout], %i[unit_differs later_head]]],
    "a name's length not bounded" => [[["l <= m, is_name(name: n)", "l <= m + 1, is_name(name: n)"]], [%i[reading_differs long_last_name]]],
    "a first character not told from the others" =>
      [[["at: 1, character: c), name_character(characters: s, begins: 1)", "at: 1, character: c), name_character(characters: s)"]],
       [%i[reading_differs digit_first], %i[reading_differs line_first]]],
    "a name with one good character" =>
      [[["k = count { may_stand(name: n) }, k = length(n).", "k = count { may_stand(name: n) }, k > 0."]],
       %i[digit_first line_first formula path path_behind_a_letter minus_within space_within line_end_within equals_last].map { [:reading_differs, _1] }],
    "the first character alone asked" =>
      [[["k = count { may_stand(name: n) }, k = length(n).", "may_stand(name: n, at: 1)."]],
       %i[path_behind_a_letter minus_within space_within line_end_within equals_last].map { [:reading_differs, _1] }],
    "a minus in a name" => [[["characters: \"_\"", "characters: \"_-\""]], [%i[reading_differs minus_within]]],
    "a path's characters in a name" => [[["characters: \"_\"", "characters: \"_./\""]], [%i[reading_differs path_behind_a_letter]]],
    "a space in a name" => [[["characters: \"_\"", "characters: \"_ \""]], [%i[reading_differs space_within]]],
    "the file's columns not kept free" =>
      [[["i > 2, rows_text(value: n).", "i > 2, rows_text(value: n), i > 9."]],
       [%i[reading_differs column_start], %i[reading_differs column_seconds]]],
    "a column twice" => [[["j > 2, j < i.", "j > 2, j < i, i > 9."]], [%i[reading_differs column_twice]]],
    "a table that may not be a column's name" =>
      [[["text: n), i > 2, rows_text(value: n).", "text: n), i > 0, rows_text(value: n)."]], [%i[reading_differs taken_by_no_column]]],
    "seventeen rows in a page" =>
      [[["n >= 1, n <= m, t <= g", "n >= 1, n <= m + 1, t <= g"]], [%i[reading_differs seventeen], %i[reading_differs past_the_page]]],
    "a page without a row" => [[["n >= 1, n <= m, t <= g", "n <= m, t <= g"]], [%i[reading_differs no_row]]],
    "a time that the next row passes" => [[["n <= m, t <= g", "n <= m, t >= 0, g > 0"]], [%i[reading_differs time_past_its_field]]],
    "sixteen rows of any width" =>
      [[["rows: min(f, m)", "rows: m"]],
       [%i[reading_differs past_the_page], %i[due_differs fourteen_of_three], %i[due_differs six_of_eight]]],
    "the columns of the head not asked" =>
      [[["found_page(page: h, columns: k), found_page(page: p, columns: k).", "found_page(page: h), found_page(page: p)."]],
       %i[one_under_two three_under_two two_under_one].map { [:unit_differs, _1] }],
    "a page that only sixteen rows make due" =>
      [[["#{DUE}before: b, rows: n), n > b.\n", ""]], %i[first_row second_page third_page fourth_page].map { [:due_differs, _1] }],
    "a page due with as many rows as before it" =>
      [[["n > b.", "n >= b."]], %i[second_page_begun third_page_short fourth_page_short fifth_page_short].map { [:due_differs, _1] }],
    "no deadline" => [[["#{DUE}waited_ms: w), rows_constant(name: :wait_ms, value: m), w >= m.\n", ""]], [%i[due_differs waited]]],
    "a full page that waits for sixteen" =>
      [[["page_rows(columns: k, rows: m), n >= m.", "page_rows(columns: k), rows_constant(name: :rows_most, value: m), n >= m."]],
       [%i[due_differs fourteen_of_three], %i[due_differs six_of_eight]]],
    "a page that no case judges" => [[["judged(page: :second, reading: :rows).\n", ""]], [%i[page_unjudged second]]],
    "a head without its number" => [[["found_number(page: :logger, number: 1).\n", ""]], [%i[fields_unstated logger]]],
    "a name of another length" =>
      [[["page: :logger, position: 1, length: 6", "page: :logger, position: 1, length: 7"]], [[:name_length_differs, :logger, 1]]],
    "a page without bytes" => [[["page_bytes(page: :erased, bytes: \"\").\n", ""]], [%i[bytes_unstated erased]]]
  }.freeze

  def summary(finding)
    case finding
    in Strata::Violation then [finding.label, *KEYS.fetch(finding.label).map { finding.bindings[_1] }]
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

  def constant(name) = model.fetch(:rows_constant, name:).value

  def test_rows_has_no_findings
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
    declared = %w[spec/store/kept_page.dl spec/rows/rows.dl].map { File.read(File.join(ROOT, _1)) }.join.scan(/^forbid (\w+)/).flatten
    broken = (SAMPLES.values + CASE_SAMPLES.values).flat_map(&:last).grep(Array).map(&:first)
    assert_equal declared.map(&:to_sym).uniq.sort, broken.uniq.sort
  end

  def test_the_fields_tile_each_part
    sizes = model.rows(:kept_layout).to_h { [_1.name, _1.bytes] }
    assert_equal({ head: 8, rows: 20, row: 4 }, sizes)
    sizes.each do |name, bytes|
      fields = model.rows(:kept_field, layout: name).sort_by(&:offset)
      assert_equal [0, *fields.map { _1.offset + _1.size }], [*fields.map(&:offset), bytes]
    end
  end

  # What the bytes of a page say, read here without the layouts' relations,
  # also where the check fails. Fields that its layout does not have are nil.
  def decoded(bytes)
    check, layout, columns = bytes.unpack("VCC")
    holds = check == Zlib.crc32(bytes[4..]) ? 1 : 0
    { page: [holds, layout, columns],
      head: ([bytes.unpack1("v", offset: 6), names(bytes, columns)] if layout == 1),
      rows: (bytes.unpack("vVQ<", offset: 6) if layout == 2) }
  end

  # The names as far as a reader goes: to the last, or to one of no name's length.
  def names(bytes, columns)
    at = 8
    (columns + 2).times.with_object([]) do |_, names|
      length = bytes.getbyte(at)
      names << bytes[at + 1, length]
      return names unless length.between?(1, 23)

      at += 1 + length
    end
  end

  def whole_page(name) = [model.fetch(:page_bytes, page: name).bytes].pack("H*").ljust(256, "\xFF".b)

  def stated(row)
    name = row.page
    { page: [row.check_holds, row.layout, row.columns],
      head: ([model.fetch(:found_number, page: name).number, model.rows(:found_name, page: name).sort_by(&:position).map(&:text)] if row.layout == 1),
      rows: (model.rows(:found_rows, page: name).first.then { [_1.rows, _1.before, _1.time] } if row.layout == 2) }
  end

  # The facts of each page are what its bytes say.
  def test_the_bytes_of_each_page
    model.rows(:found_page).each do |row|
      assert_operator model.fetch(:page_bytes, page: row.page).bytes.size, :<=, 512
      assert_equal stated(row), decoded(whole_page(row.page)), row.page
    end
    refute_equal 0, Zlib.crc32("\0".b * 252), "a page of zeros is whole"
  end

  # The bytes that a writer makes of each page that a reader takes.
  def test_the_bytes_that_a_writer_makes
    taken = model.rows(:reads_as).select { %i[head rows].include?(_1.reading) }
    assert_equal 11, taken.size
    taken.each do |row|
      content = row.reading == :head ? head_of(row.page) : rows_of(row.page)
      behind = content.ljust(252, "\xFF".b)
      assert_equal whole_page(row.page), [Zlib.crc32(behind)].pack("V") + behind, row.page
    end
  end

  def head_of(page)
    names = model.rows(:found_name, page:).sort_by(&:position).map(&:text)
    [1, names.size - 2, model.fetch(:found_number, page:).number].pack("CCv") + names.map { [_1.size, _1].pack("Ca*") }.join
  end

  def rows_of(page)
    rows = model.rows(:row_in, page:).sort_by(&:position)
    numbers = rows.map { |row| model.rows(:number_in, page:, position: row.position).sort_by(&:column).map(&:number) }
    first = model.fetch(:found_rows, page:)
    [2, numbers.first.size, rows.size, first.before, first.time].pack("CCvVQ<") +
      rows.zip(numbers).map { |row, of_row| [row.later, *of_row].pack("Vl<*") }.join
  end

  def test_figures
    assert_equal [256, 16, 4, 4, 0xFF], %i[page_bytes unit_pages number_bytes checked_from fill_byte].map { constant(_1) }
    assert_equal [8, 23, 16, 16 * 60 * 1000], %i[columns_most name_bytes rows_most wait_ms].map { constant(_1) }
    assert_equal [16, 16, 14, 11, 9, 8, 7, 6], (1..8).map { model.fetch(:page_rows, columns: _1).rows }
    assert_equal (1..8).map { [_1, model.fetch(:page_rows, columns: _1).rows] }, model.rows(:full_page).map { [_1.columns, _1.rows] }.sort
    assert_equal [41_520, 41_520, 36_330, 28_545, 23_355, 20_760, 18_165, 15_570],
                 (1..8).map { model.fetch(:range_rows, chip: :rp2040, columns: _1).rows }
  end
end
