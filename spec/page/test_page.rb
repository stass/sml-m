# frozen_string_literal: true

# Tests of spec/page: the parts that a page draws, the messages between the
# page and its workers, and a program in a link.
#
#   ruby -I tools/strata/lib spec/page/test_page.rb
#
# Every case asserts its complete list of findings. Each constraint has a
# broken variant: the specification or an accepted case with a few edits,
# refused by it and by any other constraint that the same edit breaks.

require "minitest/autorun"
require "strata"

class TestPage < Minitest::Test
  DIR = __dir__
  ROOT = File.expand_path("../..", DIR)
  USES = [File.join(ROOT, "spec/isa/program_text.dl")].freeze
  RULES = File.read(File.join(DIR, "page.dl"))
  PROGRAM = Strata.program(files: USES, text: RULES, name: "page.dl")
  CASES = %w[parts exchanges links].to_h { [_1.to_sym, File.read(File.join(DIR, "cases", "#{_1}.dl"))] }.freeze

  # A variant: the constraint it is of, its [from, to] edits of the rules, those
  # of a case with the case's name, and what is found.
  Variant = Data.define(:label, :rules, :of_case, :edits, :found) do
    def initialize(label:, found:, rules: [], of_case: nil, edits: []) = super
  end

  # An edit that adds text before the line that starts with at.
  def self.before(at, text) = [at, "#{text}\n#{at}"]
  def self.rules(label, *edits, found:) = Variant.new(label:, rules: edits, found:)
  def self.cased(label, of_case, *edits, found:) = Variant.new(label:, of_case:, edits:, found:)

  # A rule of the specification, whole, taken out.
  def self.without(start) = [RULES[/^#{Regexp.escape(start)}.*?\.\n/m] || raise("no rule #{start}"), ""]

  VARIANTS = [
    rules(:words_shorter_than_a_line, ["words_bytes, value: 4096)", "words_bytes, value: 99)"], found: [[:words_shorter_than_a_line]]),
    rules(:refined_twice, before("relation refined_by(", 'at_entry(id: :glass, kind: :i2c_device, entry: "I2C2", part: :screen).'),
          found: [[:refined_twice, :i2c_device]]),
    rules(:part_never_placed, without("at_entry(id: :panel"), found: [[:part_never_placed, :panel]]),
    rules(:range_disordered, ["low: 0, high: 65535, step: 1, start: 32768", "low: 7, high: 7, step: 1, start: 7"],
          found: [[:range_disordered, :turn]]),
    rules(:start_outside, ["high: 65535, step: 1, start: 32768", "high: 65535, step: 1, start: 65536"],
          ["low: -200, high: 600, step: 1, start: 210", "low: -200, high: 600, step: 1, start: -201"],
          found: [[:start_outside, :dht11_temperature], [:start_outside, :turn]]),
    rules(:step_misses, ["high: 1000, step: 10, start: 450", "high: 1005, step: 10, start: 450"],
          ["high: 1000, step: 1, start: 450", "high: 1000, step: 100, start: 450"],
          found: [[:step_misses, :dht11_humidity], [:step_misses, :dht22_humidity]]),
    rules(:part_idle, without("takes(id: :pressed"), found: [[:part_idle, :button]]),
    rules(:nothing_acts, before("relation takes(", "shows(part: :none, name: :nothing, unit: :dot, width: 1, height: 1)."),
          before("forbid range_disordered", "takes(id: :air, code: 9, part: :none, name: :air, low: 0, high: 1, step: 1, start: 0)."),
          found: [[:nothing_acts, :air], [:nothing_acts, :nothing]]),
    cased(:part_differs, :parts, ['field: "lamp", part: :light', 'field: "lamp", part: :none'],
          found: [%i[part_differs first_programs]]),
    cased(:part_unexpected, :parts, ["expected_part(program: :colors, field: \"strip\", part: :strip).\n", ""],
          found: [[:part_unexpected, :colors, "strip"]]),
    # The rule that places a thermometer without a look at the other libraries,
    # and without one at the other lines.
    Variant.new(label: :part_guessed, of_case: :parts,
                rules: [["candidates(program: g, kind: k, count: 1),\n  devices(program: g, kind: k, count: 1), names_library",
                         "candidates(program: g, kind: k),\n  names_library"],
                        ["part: part) lone per (program, field).\n\nrefined(program: g, field: f, part: p) if held(program: g, field: f, kind: k, address: a),",
                         "part: part).\n\nrefined(program: g, field: f, part: p) if held(program: g, field: f, kind: k, address: a),"],
                        ["relation placed(program: program, field: string, part: part) lone per (program, field).",
                         "relation placed(program: program, field: string, part: part)."]],
                found: [[:part_differs, :buzzer_and_glow], [:part_differs, :line_beside], [:part_differs, :unused_library],
                        [:part_guessed, :buzzer_and_glow, "buzzer"], [:part_guessed, :buzzer_and_glow, "glow"],
                        [:part_guessed, :line_beside, "climate"],
                        [:part_guessed, :line_beside, "own"], [:part_guessed, :two_libraries, "climate"],
                        [:part_guessed, :two_libraries, "sonar"], [:part_guessed, :two_named_one_line, "line"],
                        [:part_guessed, :unused_library, "climate"]]),
    # A buzzer that may be either of two outputs, drawn as the light that its kind is.
    Variant.new(label: :part_guessed, of_case: :parts,
                rules: [["  not doubtful(program: g, kind: k), kind(name: k, part: p).", "  kind(name: k, part: p)."],
                        without("placed(program: g, field: f, part: :none)")],
                found: [[:part_differs, :buzzer_and_glow], [:part_guessed, :buzzer_and_glow, "buzzer"],
                        [:part_guessed, :buzzer_and_glow, "glow"]]),
    # A worker that tells of a fault when it comes, and not in the next frame.
    rules(:worker_unasked, before("# The messages that answer",
                                  "message(name: :faulted, worker: :board, from: :worker, opens: 0, ends: 0)."),
          found: [[:worker_unasked, :faulted]]),
    rules(:answer_misdirected, ["answer(to: :ask, by: :shown)", "answer(to: :load, by: :shown)"],
          before("forbid worker_unasked", "answer(to: :started, by: :stop)."),
          found: [[:answer_misdirected, :load, :shown], [:answer_misdirected, :started, nil], [:answer_misdirected, nil, :stop]]),
    rules(:opening_unanswered, without("answer(to: :load, by: :ready)"), without("answer(to: :load, by: :unable)"),
          found: [[:opening_unanswered, :load], [:worker_unasked, :ready], [:worker_unasked, :unable]]),
    rules(:worker_opens, ["message(name: :ready, worker: :compiler, from: :worker, opens: 0,",
                          "message(name: :ready, worker: :compiler, from: :worker, opens: 1,"],
          found: [[:opening_unanswered, :ready], [:worker_opens, :ready]]),
    rules(:record_is_message, before("forbid record_is_message", "record(name: :ready)."),
          found: [[:record_is_message, :ready], [:record_unused, :ready]]),
    rules(:field_gap, ["position: 5, name: :height", "position: 6, name: :height"], found: [[:field_gap, :placed, 6]]),
    rules(:record_unused, before("forbid record_is_message", "record(name: :contact)."), found: [[:record_unused, :contact]]),
    rules(:field_of_nothing, without("of(shape: :placed, field: :part"), without("of(shape: :shown, field: :lines"),
          ["of(shape: :set, field: :what, name: :takes)", "of(shape: :set, field: :what, name: :line)"],
          ["of(shape: :failed, field: :marks, name: :mark)", "of(shape: :failed, field: :marks, name: :part)"],
          found: [[:field_of_nothing, :failed, :marks], [:field_of_nothing, :placed, :part],
                  [:field_of_nothing, :set, :what], [:field_of_nothing, :shown, :lines]]),
    rules(:said_of_no_field, ["many(shape: :shown, field: :lines)", "many(shape: :shown, field: :words)"],
          ["of(shape: :line, field: :by", "of(shape: :line, field: :who"],
          ["most(shape: :build, field: :program", "most(shape: :build, field: :text"],
          found: [[:field_of_nothing, :line, :by], [:frame_without_bound, :shown, :words], [:said_of_no_field, :build, :text],
                  [:said_of_no_field, :line, :who], [:said_of_no_field, :shown, :words]]),
    rules(:bound_unknown, ["bound: :line_marks", "bound: :line_mark"], found: [[:bound_unknown, :refused, :marks]]),
    rules(:frame_without_bound, without("most(shape: :shown, field: :lines"), without("most(shape: :line, field: :text"),
          found: [[:frame_without_bound, :line, :text], [:frame_without_bound, :shown, :lines]]),
    cased(:event_gap, :exchanges, ["exchange: :old_browser, ord: 2, message", "exchange: :old_browser, ord: 3, message"],
          ["exchange: :old_browser, ord: 2)", "exchange: :old_browser, ord: 3)"], found: [[:event_gap, :old_browser]]),
    cased(:two_workers, :exchanges, before("expected_taken(exchange: :edited_again, ord: 2)", "event(exchange: :edited_again, ord: 7, message: :run, number: 4)."),
          found: [[:two_workers, :edited_again]]),
    # A worker that sends a frame for each change of a pin.
    cased(:answer_to_nothing, :exchanges,
          before("exchange(id: :run_twice)", "exchange(id: :flood).\n" \
                                             "event(exchange: :flood, ord: 1, message: :run, number: 1).\n" \
                                             "event(exchange: :flood, ord: 2, message: :started, number: 1).\n" \
                                             "event(exchange: :flood, ord: 3, message: :ask, number: 1).\n" \
                                             "event(exchange: :flood, ord: 4, message: :shown, number: 1).\n" \
                                             "event(exchange: :flood, ord: 5, message: :shown, number: 1).\n" \
                                             "expected_taken(exchange: :flood, ord: 2).\n" \
                                             "expected_taken(exchange: :flood, ord: 4)."),
          found: [[:answer_to_nothing, :flood, 5]]),
    cased(:number_not_new, :exchanges,
          ["exchange: :refused_load, ord: 3, message: :run, number: 2", "exchange: :refused_load, ord: 3, message: :run, number: 1"],
          ["exchange: :refused_load, ord: 4, message: :started, number: 2", "exchange: :refused_load, ord: 4, message: :started, number: 1"],
          ["exchange: :refused_load, ord: 5, message: :ask, number: 2", "exchange: :refused_load, ord: 5, message: :ask, number: 1"],
          ["exchange: :refused_load, ord: 6, message: :shown, number: 2", "exchange: :refused_load, ord: 6, message: :shown, number: 1"],
          found: [[:number_not_new, :refused_load, 3]]),
    cased(:taking_differs, :exchanges, ["expected_taken(exchange: :old_browser, ord: 2).", "expected_taken(exchange: :old_browser, ord: 1)."],
          found: [[:taking_differs, :old_browser, 1], [:taking_differs, :old_browser, 2]]),
    # A build sent to a compiler that a program before it has cut off.
    cased(:used_after_its_end, :exchanges,
          before("expected_taken(exchange: :deep, ord: 4)", "event(exchange: :deep, ord: 5, message: :build, number: 3).\n" \
                                                            "event(exchange: :deep, ord: 6, message: :built, number: 3).\n" \
                                                            "expected_taken(exchange: :deep, ord: 6)."),
          found: [[:used_after_its_end, :deep, 5], [:used_after_its_end, :deep, 6]]),
    # A page that looks at no number, and one that forgets its Stop.
    Variant.new(label: :stale_taken, of_case: :exchanges,
                rules: [["  in_force(exchange: x, ord: o, number: n), not stopped(exchange: x, ord: o).\ntaken", "  number_seen(number: n).\ntaken"],
                        before("relation taken(", "relation number_seen(number: integer).\nnumber_seen(number: n) if event(number: n).")],
                found: [[:stale_taken, :edited_again, 5], [:stale_taken, :run_over, 5], [:stale_taken, :run_twice, 3],
                        [:stale_taken, :stopped, 5], [:stale_taken, :stopped_early, 3],
                        [:taking_differs, :edited_again, 5], [:taking_differs, :run_over, 5], [:taking_differs, :run_twice, 3],
                        [:taking_differs, :stopped, 5], [:taking_differs, :stopped_early, 3]]),
    # A page that asks for a second frame before it has the first, and one that
    # presses a button of a program that has not started.
    cased(:asked_out_of_turn, :exchanges,
          ["exchange: :frames, ord: 4, message: :shown", "exchange: :frames, ord: 4, message: :ask"],
          ["exchange: :frames, ord: 5, message: :ask", "exchange: :frames, ord: 5, message: :shown"],
          ["expected_taken(exchange: :frames, ord: 4).", "expected_taken(exchange: :frames, ord: 5)."],
          ["exchange: :stopped_early, ord: 2, message: :stop", "exchange: :stopped_early, ord: 2, message: :set"],
          before("exchange(id: :refused_load)", "expected_taken(exchange: :stopped_early, ord: 3)."),
          found: [[:asked_out_of_turn, :frames, 4], [:asked_out_of_turn, :stopped_early, 2]]),
    cased(:of_another_run, :exchanges, ["exchange: :frames, ord: 8, message: :pause, number: 1", "exchange: :frames, ord: 8, message: :pause, number: 2"],
          before("exchange(id: :refused_load)", "event(exchange: :stopped_early, ord: 4, message: :resume, number: 1)."),
          found: [[:of_another_run, :frames, 8], [:of_another_run, :stopped_early, 4]]),
    rules(:alphabet_not_64, ["0123456789-_", "0123456789-a"], found: [[:alphabet_not_64]]),
    rules(:alphabet_not_64, ["0123456789-_", "0123456789-"], found: [[:alphabet_not_64]]),
    rules(:separator_in_text, ['value: "."', 'value: "-"'], found: [[:separator_in_text]]),
    rules(:marker_not_a_letter, ['marker: "d"', 'marker: "."'], found: [[:marker_not_a_letter, :deflated]]),
    rules(:marker_not_a_letter, ['marker: "i"', 'marker: "."'], found: [[:marker_not_a_letter, :interstate75w]]),
    cased(:half_missing, :links, ["pieces: 2)", "pieces: 3)"],
          found: [[:half_missing, :one_text, :program], [:half_missing, :one_text, :project], [:opened_unsound, :one_text],
                  [:reading_differs, :one_text]]),
    cased(:half_extra, :links, ['id: :image, chars: 5000, marker: "tp", pieces: 3', 'id: :image, chars: 5000, marker: "tp", pieces: 2'],
          ["expected_reading(link: :image, reading: :not_text)", "expected_reading(link: :image, reading: :not_two_texts)"],
          found: [[:half_extra, :image]]),
    cased(:reading_differs, :links, ["expected_reading(link: :bomb, reading: :text_too_long)", "expected_reading(link: :bomb, reading: :two_texts)"],
          ["expected_reading(link: :empty, reading: :two_texts).\n", ""],
          found: [[:reading_differs, :bomb], [:reading_differs, :empty]]),
    # A reader that sets no bound on what a text expands to, and takes what there
    # is of one that is cut short; and one that takes a link of any length.
    Variant.new(label: :opened_unsound, of_case: :links,
                rules: [without("wrong(link: l, refusal: :text_too_long)"), without("wrong(link: l, refusal: :not_expanded)"),
                        without("wrong(link: l, refusal: :too_long)")],
                found: %i[bomb bomb_unfinished cut_deflated long_project one_longer].flat_map { [[:opened_unsound, _1], [:reading_differs, _1]] } +
                       [[:reading_differs, :several]])
  ].freeze

  # The bindings that name what a finding is about, per constraint.
  KEYS = {
    words_shorter_than_a_line: [], refined_twice: %i[k], part_never_placed: %i[p], range_disordered: %i[i],
    start_outside: %i[i], step_misses: %i[i], part_idle: %i[p], nothing_acts: %i[n], part_differs: %i[g],
    part_unexpected: %i[g f], part_guessed: %i[g f], worker_unasked: %i[m], answer_misdirected: %i[q m],
    opening_unanswered: %i[m], worker_opens: %i[m], record_is_message: %i[r], field_gap: %i[s p], record_unused: %i[r],
    field_of_nothing: %i[s n], said_of_no_field: %i[s n], bound_unknown: %i[s n], frame_without_bound: %i[s n],
    event_gap: %i[x], two_workers: %i[x], answer_to_nothing: %i[x o], number_not_new: %i[x o], taking_differs: %i[x o],
    stale_taken: %i[x o], used_after_its_end: %i[x o], asked_out_of_turn: %i[x o], of_another_run: %i[x o], alphabet_not_64: [], separator_in_text: [],
    marker_not_a_letter: %i[n], half_missing: %i[l s], half_extra: %i[l], reading_differs: %i[l], opened_unsound: %i[l]
  }.freeze

  def summary(finding)
    return finding.inspect unless finding.is_a?(Strata::Violation)

    [finding.label, *KEYS.fetch(finding.label).map { finding.bindings[_1] }]
  end

  def findings(database) = database.check.findings.map { summary(_1) }.uniq.sort_by(&:to_s)

  def edited(text, edits)
    edits.reduce(text) do |so_far, (from, to)|
      raise "no #{from.inspect}" unless so_far.include?(from)

      so_far.sub(from) { to }
    end
  end

  def rows(database, relation) = database.check!.rows(relation).map(&:to_h)

  def test_the_specification_and_its_cases_have_no_findings
    assert_equal [], findings(PROGRAM.database)
    CASES.each { |name, text| assert_equal [], findings(PROGRAM.database(text:)), name }
  end

  VARIANTS.each_with_index do |variant, index|
    define_method(:"test_broken_#{index}_#{variant.label}") do
      program = Strata.program(files: USES, text: edited(RULES, variant.rules), name: "page.dl")
      database = variant.of_case ? program.database(text: edited(CASES.fetch(variant.of_case), variant.edits)) : program.database
      found = findings(database)
      assert_equal variant.found.sort_by(&:to_s), found
      assert_includes found.map(&:first), variant.label
    end
  end

  def test_every_constraint_has_a_broken_variant
    stated = RULES.scan(/^forbid (\w+)/).flatten.map(&:to_sym).uniq
    assert_equal stated.sort, VARIANTS.map(&:label).uniq.sort
  end

  # ---- every conversation up to a length -------------------------------------
  #
  # A page that keeps the rules and a worker that answers in order, stepped in
  # every order; what is on its way is a queue each way. Which answers the page
  # takes is worked out here a second time, from what it knows when each comes.
  # A page opens with the first of the messages in opening, and then with the last.

  STEPS = 6

  Talk = Data.define(:events, :questions, :last, :started, :stopped, :ended, :taken) do
    # What the page or the worker may do next: [message, number].
    def moves(opening:, answers:)
      return [] if ended

      page = [[last.zero? ? opening.first : opening.last, last + 1]]
      if opening.last == :run && last.positive? && !stopped
        page << [:pause, last] << [:resume, last]
        page << [:stop, last]
        page << [:set, last] if started
        page << [:ask, last] if started && questions.empty?
      end
      page + (questions.empty? ? [] : answers.fetch(questions.first.first).map { [_1, questions.first.last] })
    end

    def after(message, number, answers:)
      asked = answers.key?(message)
      reply = answers.values.flatten.include?(message)
      dead = %i[unable too_deep].include?(message)
      taken_now = reply && (dead || (number == last && !stopped))
      with(events: events + [[message, number]], ended: dead,
           questions: (reply ? questions.drop(1) : questions) + (asked ? [[message, number]] : []),
           last: [last, number].max, taken: taken_now ? taken + [events.size + 1] : taken,
           stopped: number > last ? false : stopped || message == :stop,
           started: number > last ? false : started || (message == :started && taken_now))
    end
  end

  def talks(opening, answers)
    first = Talk.new(events: [], questions: [], last: 0, started: false, stopped: false, ended: false, taken: [])
    (1..STEPS).reduce([[first]]) do |levels, _|
      levels + [levels.last.flat_map { |talk| talk.moves(opening:, answers:).map { |m, n| talk.after(m, n, answers:) } }]
    end.drop(1).flatten
  end

  def test_every_conversation_is_read_as_the_page_reads_it
    { %i[run] => { run: %i[started refused], ask: %i[shown] },
      %i[load build] => { load: %i[ready unable], build: %i[built failed too_deep] } }.each do |opening, answers|
      all = talks(opening, answers)
      facts = all.each_with_index.map do |talk, i|
        "exchange(id: :t#{i}).\n" +
          talk.events.each.with_index(1).map { |(m, n), o| "event(exchange: :t#{i}, ord: #{o}, message: :#{m}, number: #{n}).\n" }.join +
          talk.taken.map { "expected_taken(exchange: :t#{i}, ord: #{_1}).\n" }.join
      end
      assert_equal [], findings(PROGRAM.database(text: facts.join)).first(5), "#{all.size} conversations of #{opening.last}"
      # Where nothing is on its way, the page knows how its last run or build went.
      settled = all.select { _1.questions.empty? && !_1.stopped && !_1.ended }
      settled.each { |talk| assert talk.taken.any? { talk.events[_1 - 1].last == talk.last }, talk.events.inspect }
    end
  end

  # Every reason to refuse a link is some case's reading, every part is one that
  # some case places, and every message is in some conversation.
  def test_the_cases_reach_every_answer
    links = PROGRAM.database(text: CASES.fetch(:links))
    assert_equal (rows(links, :refusal).map { _1[:name] } + %i[two_texts no_program]).sort, rows(links, :reading).map { _1[:reading] }.uniq.sort
    parts = PROGRAM.database(text: CASES.fetch(:parts))
    assert_equal rows(parts, :part).map { _1[:name] }.sort, rows(parts, :placed).map { _1[:part] }.uniq.sort
    exchanges = PROGRAM.database(text: CASES.fetch(:exchanges))
    assert_equal rows(exchanges, :message).map { _1[:name] }.sort, rows(exchanges, :event).map { _1[:message] }.uniq.sort
  end

  # The longest link is the one of the two longest texts as they are.
  def test_every_program_within_the_bounds_has_a_link
    constants = rows(PROGRAM.database, :constant).to_h { [_1[:name], _1[:value]] }
    texts = constants.fetch_values(:project_bytes, :program_bytes).map { ["\0" * _1].pack("m0").delete("=") }
    assert_equal ["tp", *texts].join(".").size, constants.fetch(:link_chars)
    alphabet = rows(PROGRAM.database, :text_constant).find { _1[:name] == :link_alphabet }.fetch(:value)
    every = (0..63).map { _1.to_s(2).rjust(6, "0") }.join
    assert_equal alphabet, [[every].pack("B*")].pack("m0").tr("+/", "-_")
  end

  # The kinds of device, the words of a pull and the libraries are named here as
  # they are where they are made.
  def test_names_are_those_of_the_tree
    kinds = Dir[File.join(ROOT, "basis/kinds/*.toml")].flat_map do |path|
      text = File.read(path)
      text.scan(/^\[kind\.(\w+)\]$/).flatten.map { "#{text[/^structure = "(\w+)"/, 1]}.#{_1}" }
    end
    model = PROGRAM.database
    assert_equal kinds.sort, rows(model, :kind).map { _1[:text] }.sort
    pulls = File.read(File.join(ROOT, "basis/kinds/pin.toml"))[/^pull = \{ words = \[(.*)\]/, 1].scan(/\w+/)
    assert_equal pulls.sort, rows(model, :rest).map { _1[:pull].to_s }.sort
    lines = Dir[File.join(ROOT, "libraries/*/*.sml")].select { File.read(_1).match?(/^\s*type \w+ = Pulse\.line$/) }
    named = rows(model, :library).group_by { _1[:kind] }.transform_values { |all| all.map { _1[:name].to_s }.sort }
    assert_equal lines.map { File.basename(_1, ".sml") }.sort, named.fetch(:pulse_line)
    assert_equal %w[tone], named.fetch(:pwm_output)
    assert_match(/^  val set : Pwm\.output \* int -> unit$/, File.read(File.join(ROOT, "libraries/tone/tone.sml")))
  end
end
