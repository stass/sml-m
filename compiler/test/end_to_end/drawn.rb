# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# A kept picture (pictures.rb) drawn as a page shows it: an SVG file, which GitHub shows in
# the page and any browser opens.  Its dots and colors are those of the picture and nothing
# else is in it.
#
# The dots of a color that lie beside one another in a row are one line, a dot high, and all
# lines of a color are one path, so a file has a few thousand bytes.
module Drawn
  # What stands for the signs of a picture without colors: the dots of a glass of one color, and
  # the red LEDs of a micro:bit.
  GLASS = { "0" => "#05070B", "1" => "#DDF1FF" }.freeze
  LEDS = { "0" => "#4A1512", "1" => "#FF4A32" }.freeze
  CASE = "#17171B"
  # A picture of so many rows is one of LEDs.
  LED_ROWS = 5
  # How wide a page shows a picture, its edge among it.
  LED_WIDTH = 132
  GLASS_WIDTH = 264

  # The text of the file, from the picture's rows of cells.
  def self.svg(rows)
    leds = rows.size == LED_ROWS
    signs = leds ? LEDS : GLASS
    colors = rows.map { |row| row.map { |cell| signs.fetch(cell) { "##{cell}" } } }
    ground = leds ? CASE : colors.flatten.tally.max_by(&:last).first
    edge = leds ? 0.5r : rows.first.size / 64r
    width, height = [rows.first.size, rows.size].map { _1 + 2 * edge }
    across = leds ? LED_WIDTH : GLASS_WIDTH
    [
      %(<svg xmlns="http://www.w3.org/2000/svg" width="#{across}" height="#{(across * height / width).round}" ) +
        %(viewBox="#{[-edge, -edge, width, height].map { number(_1) }.join(" ")}">),
      %(<path fill="#{ground}" d="M#{number(-edge)} #{number(-edge)}h#{number(width)}v#{number(height)}h#{number(-width)}z"/>),
      *(colors.flatten.uniq - [ground]).sort.map { |color| lines(color, colors, leds) },
      "</svg>\n"
    ].join("\n")
  end

  class << self
    private

    # The lines of one color; an LED is a line of no length with a round end.
    def lines(color, colors, leds)
      runs = colors.each_with_index.flat_map do |row, y|
        row.each_index.select { row[_1] == color }.slice_when { |one, other| leds || other > one + 1 }.map do |run|
          leds ? "M#{run.first}.5 #{y}.5h0" : "M#{run.first} #{y}.5h#{run.size}"
        end
      end
      kind = leds ? %(stroke-width=".7" stroke-linecap="round") : %(shape-rendering="crispEdges")
      %(<path stroke="#{color}" #{kind} d="#{runs.join}"/>)
    end

    def number(value) = value.to_i == value ? value.to_i.to_s : value.to_f.round(2).to_s
  end
end
