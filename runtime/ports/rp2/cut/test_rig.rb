# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# The computer's program of the rig that cuts a Pico's power (tools/board/cut_power.rb)
# over the firmwares of both boards, which a program plays on this host (test_rig.c).
#
#   ruby test_rig.rb PROGRAM CUTS [DAMAGED]
#
# DAMAGED counts the bytes that the Pico sends up to one that arrives damaged. Printed is
# "no breach", the rule of the first breach, or the trouble with the rig.

require_relative "../../../../tools/board/cut_power"

program, cuts, *damaged = ARGV
IO.popen([program, *damaged], "r+b") do |io|
  rig = CutPower::Rig.new(SerialConsole.new(io))
  rig.who
  rig.off
  log = []
  run = CutPower::Run.new(rig, log: log.method(:<<), say: ->(_) {}, seed: 1)
  findings = run.call(Integer(cuts))
  puts run.summary
  puts findings.empty? ? "no breach" : "breach: #{findings.first.rule}"
  # A run that never met an operation would find no breach in any memory.
  left = log.filter_map { _1[:left] }
  puts "a run that met no operation" if findings.empty? && left.count(:part) < Integer(cuts) / 8
rescue CutPower::Trouble => e
  puts "trouble: #{e.message}"
ensure
  io.close_write
end
