# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# Holds the resolved devicetree of a firmware of the Bangle.js 2 to one user of the
# button's pad and to the chip's own oscillator for the slow clock. A peripheral that is
# given the pad drives it, or stops it, without a change of what the feeder of the
# watchdog reads of the pad's configuration, and the feeder would then take a held button
# for a released one. The watchdog counts the slow clock, which another source could
# leave without a tick.
#
#   ruby banglejs2_tree.rb ZEPHYR_DTS [PAD]
#
# PAD is the button's, its port's number times 32 and its place there; the watch's when
# none is given.
# ZEPHYR_DTS is the tree as Zephyr's build writes it behind every overlay. The pad is to
# stand in one property, the button's, and in no group of a peripheral's pins; and no
# node is to be a hog, which sets a pad that it names without its port. The slow clock's
# source is to be stated, and as rc.

module Banglejs2Tree
  WATCH_PAD = 17
  PADS_A_PORT = 32
  # The bits of a peripheral's pin that are its number, over both ports.
  PIN = 0x1FF

  BUTTON = "/ > buttons > button: button"

  Property = Data.define(:node, :name, :value)

  module_function

  def properties(text)
    nodes = []
    text.gsub(%r{/\*.*?\*/}m, "").scan(/([^{};]*)([{};])/).filter_map do |body, ending|
      body = body.strip
      case ending
      when "{" then nodes.push(body) && nil
      when "}" then nodes.pop && nil
      else Property.new(nodes.join(" > "), *body.split(/\s*=\s*/, 2).values_at(0, 1).map(&:to_s))
      end
    end
  end

  def numbers(value) = value.scan(/\b(?:0x\h+|\d+)\b/).map { Integer(_1) }

  def of_the_pad?(property, pad)
    return numbers(property.value).any? { _1 & PIN == pad } if property.name == "psels"

    port, place = pad.divmod(PADS_A_PORT)
    property.value.scan(/&gpio#{port}\s+(\w+)/).any? { |pin,| Integer(pin) == place }
  end

  def findings(text, pad)
    all = properties(text)
    users = all.select { of_the_pad?(_1, pad) }
    found = users.reject { _1.node == BUTTON && _1.name == "gpios" }
                 .map { "#{_1.node}: #{_1.name} has the button's pad" }
    found << "no button has the button's pad" if found.size == users.size
    clocks = all.select { _1.name == "k32src" }.map(&:value)
    clocks = ["not stated"] if clocks.empty?
    found << "the slow clock is #{clocks.join(' and ')}, not \"rc\"" unless clocks == ['"rc"']
    found.concat(all.select { _1.name == "gpio-hog" }.map { "#{_1.node}: a hog" })
  end

  def main(argv)
    path, pad, *rest = argv
    abort "usage: banglejs2_tree.rb ZEPHYR_DTS [PAD]" unless path && rest.empty?
    found = findings(File.read(path, encoding: "UTF-8"), Integer(pad || WATCH_PAD))
    found.each { warn "#{path}: #{_1}" }
    exit(1) unless found.empty?
  rescue SystemCallError, ArgumentError => e
    abort "banglejs2_tree: #{e.message}"
  end
end

Banglejs2Tree.main(ARGV) if $PROGRAM_NAME == __FILE__
