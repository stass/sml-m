# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# Writes a source with one fault planted in it, for the test that must fail over
# it.  Each script of a source's faults hands its table over: a fault's name, and
# the texts to be replaced with what replaces each.
module SeededSource
  # Carries out a script's command line, SOURCE OUT NAME.  A text that does not
  # stand in the source once is an error, so that no seed outlives what it breaks.
  def self.write(seeds, arguments)
    source, out, name = arguments
    text = File.read(source)
    seeds.fetch(name).each do |from, to|
      raise "#{name}: the source has #{text.scan(from).size} times: #{from}" unless text.scan(from).one?

      text = text.sub(from) { to }
    end
    File.write(out, text)
  end
end
