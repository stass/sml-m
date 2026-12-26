# frozen_string_literal: true

# The slot that a spawn takes: the design has no findings, the runs that a
# reader would try end as the design says, and each variant yields exactly the
# violation named for it.
#
#   ruby -I tools/strata/lib spec/lifecycle/test_spawns.rb

require "minitest/autorun"
require "strata"

class TestSpawns < Minitest::Test
  SPEC = File.join(__dir__, "spawns.dl")
  VARIANTS = Dir[File.join(__dir__, "spawns_variant_*.dl")].to_h do
    [File.basename(_1, ".dl").delete_prefix("spawns_variant_").to_sym, _1]
  end
  LIMITS = Strata::Limits.new(rows: 500_000, steps: 10_000_000)

  BREAKS = {
    begins_early: :begun_in_a_slot_in_use,
    kept_after_end: :slot_taken_by_nobody,
    live_taken: :begun_in_a_slot_in_use,
    looks_anew: :slot_exchanged,
    lowest_empty: :lower_slot_passed,
    refuses_cleanup: :no_slot_beside_a_slot,
    retired_taken: :address_given_twice,
    stuck_in_cleanup: :spawn_unanswered,
    taken_twice: :slot_taken_twice,
    waits_for_retired: :waits_for_nothing,
    waits_for_the_last: :lower_slot_passed,
  }.freeze

  def self.database(*files) = Strata.program(files: [SPEC, *files]).database(files: [])
  DESIGN = database

  def self.model = @model ||= DESIGN.check!(limits: LIMITS)
  def self.steps = @steps ||= model.rows(:step).group_by(&:from)
  def self.states = @states ||= model.rows(:st).to_h { [_1.id, _1] }

  # The slots that the steps of a spawn find on the way, and the state that the
  # moves lead to. A move is a kind and who takes it.
  def walk(*moves)
    found = []
    last = moves.inject("start") do |at, (kind, by)|
      step = self.class.steps.fetch(at).find { [_1.kind, _1.by] == [kind, by] } or flunk "no #{kind} by #{by} from #{at}"
      found << step.slot if %i[commit give_up].include?(kind)
      step.to
    end
    [found, self.class.states.fetch(last)]
  end

  # A spawn by the started process that finds its slot at once.
  SPAWN = [[:commit, 0]].freeze
  FULL = [*SPAWN, *SPAWN].freeze

  def test_the_design_has_no_findings
    assert_equal [], DESIGN.check(limits: LIMITS).findings.map(&:to_s)
  end

  def test_the_exploration_is_not_vacuous
    model = self.class.model
    assert_equal model.rows(:kind).map(&:name).sort, model.rows(:step).map(&:kind).uniq.sort
    assert(model.rows(:st).any? { [_1.p, _1.q1] == [2, 0] && _1.k1 == :live && _1.k2 == :ending })
  end

  def test_a_full_class_has_no_slot
    assert_equal :live, walk(*FULL, [:no_slot, 0]).last.k2
  end

  # The case that the comparison of two empty slots cannot show: slot 1 is in
  # its cleanup and slot 2 is empty.
  def test_a_spawn_waits_for_a_lower_slot_though_a_higher_one_is_empty
    found, state = walk(*SPAWN, [:end, 1], [:give_up, 0], [:unit, 1], [:give_up, 0], [:unit, 1], [:commit, 0])
    assert_equal [1, 1, 1, 1], found
    assert_equal [:live, 2, :empty], [state.k1, state.g1, state.k2]
  end

  # Slot 1 is clean before slot 2, and the spawn that took slot 2 begins there.
  def test_a_lower_slot_that_ends_meanwhile_changes_nothing
    found, state = walk(*FULL, [:end, 2], [:give_up, 0], [:end, 1], [:unit, 1], [:unit, 1],
                        [:give_up, 0], [:unit, 2], [:unit, 2], [:commit, 0])
    assert_equal [1, 2, 2, 2, 2], found
    assert_equal %i[empty live], [state.k1, state.k2]
  end

  def test_of_two_spawns_for_the_last_slot_the_second_finds_none_at_once
    _, state = walk(*FULL, [:end, 1], [:give_up, 0], [:no_slot, 2])
    assert_equal [:ending, 2, 1, 0], [state.k1, state.u1, state.p, state.q2]
  end

  # The last unit of the cleanup begins no process, and another spawn takes the
  # next slot.
  def test_a_clean_slot_that_is_taken_is_passed
    found, state = walk(*SPAWN, [:end, 1], [:give_up, 0], [:unit, 1], [:unit, 1])
    assert_equal [[1, 1], :empty, 1], [found, state.k1, state.p]
    found, state = walk(*FULL, [:end, 1], [:give_up, 2], [:unit, 1], [:unit, 1], [:no_slot, 0], [:commit, 2])
    assert_equal [[1, 2, 1, 1], :live, 0], [found, state.k1, state.q2]
  end

  def test_a_spawner_that_ends_gives_its_slot_back
    found, state = walk(*FULL, [:end, 1], [:give_up, 2], [:end, 2], [:give_up, 0], [:unit, 1], [:unit, 1], [:commit, 0])
    assert_equal [1, 2, 1, 1, 1], found
    assert_equal [:ending, 0], [state.k2, state.q2]
  end

  def test_a_retired_slot_is_passed_from_the_end_that_retired_it
    twice = [*SPAWN, [:end, 1], [:unit, 1], [:unit, 1], *SPAWN, [:end, 1]]
    assert_equal [1, 1, 2], walk(*twice, *SPAWN).first
    assert_equal [1, 1, 2], walk(*twice, [:unit, 1], [:unit, 1], *SPAWN).first
  end

  def test_with_every_slot_retired_there_is_no_slot
    used_up = ->(slot) { ([*SPAWN, [:end, slot], [:unit, slot], [:unit, slot]] * 2) }
    state = walk(*used_up.(1), *used_up.(2), [:no_slot, 0]).last
    assert_equal %i[empty empty], [state.k1, state.k2]
  end

  def test_each_variant_breaks_what_is_named_for_it
    assert_equal BREAKS.keys, VARIANTS.keys.sort
    BREAKS.each do |variant, label|
      found = self.class.database(VARIANTS.fetch(variant)).check(limits: LIMITS).findings
      assert_equal [label], found.map { _1.respond_to?(:label) ? _1.label : _1.to_s }.uniq, variant
    end
  end

  def test_every_constraint_has_a_variant
    assert_equal File.read(SPEC).scan(/^forbid (\w+)/).flatten.map(&:to_sym).uniq.sort, BREAKS.values.uniq.sort
  end
end
