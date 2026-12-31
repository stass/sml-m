# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# The pictures that are kept in pictures/, against which a test holds what a person sees of a
# program.
#
# A picture is its rows from the top.  A row of dots or of LEDs is a text, with a 1 for each lit
# one and a 0 for each dark one, as Screen.picture and Grid.picture have it; a row of a panel is
# the numbers of its colors.  The file NAME.txt has a line for each row.  Where the picture has
# colors a character stands for each, and lines in front of the rows say which: the character,
# a space, and red, green and blue in hexadecimal.
module Pictures
  DIRECTORY = File.join(__dir__, "pictures")
  # What stands for the colors of a picture that is not kept yet, from the darkest number up.
  CHARACTERS = [".", *"a".."z", *"A".."Z", *"0".."9"].freeze

  # What is wrong with a picture that is seen, against the one of this name, or nil.  The words
  # end with the file of the picture that is seen, for one who has looked at it and keeps it.
  def self.against(name, seen)
    seen = seen.map { |row| cells(row) }
    kept = kept(name)
    return if seen == kept && !kept.empty?

    "#{difference(name, seen, kept)}; the whole picture is\n#{text(seen)}"
  end

  # The rows that the file of this name has, each the cells of its dots or colors.
  def self.kept(name)
    path = File.join(DIRECTORY, "#{name}.txt")
    return [] unless File.exist?(path)

    colors, rows = File.readlines(path, chomp: true).partition { |line| line.include?(" ") }
    colors = colors.to_h(&:split)
    rows.map { |row| row.chars.map { |character| colors.empty? ? character : colors.fetch(character) } }
  end

  class << self
    private

    def cells(row) = row.is_a?(String) ? row.chars : row.map { |color| format("%06X", color) }

    def difference(name, seen, kept)
      return "no picture #{name} is kept" if kept.empty?

      sizes = [seen, kept].map { |rows| "#{rows.map(&:size).uniq.join(" or ")} by #{rows.size}" }
      if seen.map(&:size) != kept.map(&:size)
        return "the picture #{name} is #{sizes[0]} places large, not #{sizes[1]}"
      end

      places = seen.flatten.zip(kept.flatten)
      wrong = places.each_index.select { |at| places[at].uniq.size == 2 }
      y, x = wrong.first.divmod(seen.first.size)
      "the picture #{name} differs at #{wrong.size} of #{places.size} places, " \
        "first at (#{x}, #{y}): #{seen[y][x]}, not #{kept[y][x]}"
    end

    def text(cells)
      colors = cells.flatten.uniq.sort
      return cells.map { |row| "#{row.join}\n" }.join if colors.all? { |cell| cell.size == 1 }
      return "of #{colors.size} colors, more than a file can have\n" if colors.size > CHARACTERS.size

      signs = colors.zip(CHARACTERS).to_h
      legend = signs.map { |color, sign| "#{sign} #{color}\n" }
      rows = cells.map { |row| "#{row.map { |cell| signs[cell] }.join}\n" }
      (legend + rows).join
    end
  end
end
