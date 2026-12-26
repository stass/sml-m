# frozen_string_literal: true

# What the specification of restarts in time decides at each end of a process,
# as lines of words, for the evaluator's restart rule to be compared with.
#
#   ruby -I STRATA_LIB render.rb SPEC_DIR > OUT
#
# The first line is the allowance, then one line for each end that the model
# reaches, once:
#
#   bounds LIMIT WINDOW
#   end ALIVE LATEST BEFORE WAIT
#
# ALIVE is the slot's time alive at the end, LATEST and BEFORE what it was at the
# last restart asked for and at the one before that, a hyphen where there was
# none, and WAIT the wait of the restart that follows, or "spent".

require "strata"

class RestartFacts
  LIMITS = Strata::Limits.new(rows: 500_000, steps: 10_000_000)

  def initialize(spec)
    @model = Strata.program(files: [File.join(spec, "restarts.dl")]).database(files: []).check!(limits: LIMITS)
  end

  def lines = ["bounds #{bounds.limit} #{bounds.window}"] + ends

  private

  def bounds = @model.rows(:bounds).first

  def ends
    states = @model.rows(:st).to_h { [_1.id, _1] }
    @model.rows(:next).select { _1.kind == :fault }.map do |after|
      before = states.fetch(after.from)
      wait = after.p == :stopped ? "spent" : after.w
      "end #{before.a} #{time(before.i)} #{time(before.j)} #{wait}"
    end.uniq.sort
  end

  def time(instant) = instant == never ? "-" : instant

  def never = @never ||= @model.rows(:never).first.t
end

abort "usage: render.rb SPEC_DIR" unless ARGV.length == 1
puts RestartFacts.new(ARGV.fetch(0)).lines
