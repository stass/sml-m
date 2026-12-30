# frozen_string_literal: true

# The draws that the specification of the instructions gives, as lines of words, for
# the evaluator's to be compared with:
#
#   ruby -I STRATA_LIB render.rb SPEC_DIR > OUT
#
#   START APP SLOT GENERATION COUNT NUMBER

require "strata"

dir = ARGV.fetch(0)
model = Strata.program(files: [File.join(dir, "chance.dl")])
              .database(files: [File.join(dir, "chance_cases.dl")]).check!
numbers = model.rows(:drawn).to_h { [_1.id, _1.number] }
model.rows(:draw).each do |row|
  puts [row.start, row.app, row.slot, row.generation, row.count, numbers.fetch(row.id)].join(" ")
end
