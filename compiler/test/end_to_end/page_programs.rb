# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# The programs that a page of docs/language prints, for the tests that build and run them.

require "fileutils"

# The pages have letters that are not ASCII, whatever the locale is.
Encoding.default_external = Encoding::UTF_8

# A block with its word, or what begins a heading.
PAGE_PIECE = /^```([^\n]*)\n(.*?)^```$|^(#+) /m
# A block that no reader would tell from those and that would be passed over.
UNREAD_BLOCK = /^[ \t]+```.*|^```.*[ \t]$/

# Each block of the page that is a whole program, behind its project file, as a reader finds
# that: the last one above it in its section, else the first below it there, else the last one
# of the sections above; and the empty file where the page has printed none.
def programs_of(page)
  unread = page[UNREAD_BLOCK] and abort "a page has a block that is not read: #{unread}"
  project = ""
  page.scan(PAGE_PIECE).slice_before { |_, _, heading| heading }.flat_map do |section|
    project = section.assoc("toml")&.at(1) || project
    section.filter_map do |word, text|
      project = text if word == "toml"
      [project, text] if word == "sml" && text.match?(/^fun main\b/)
    end
  end
end

# A block that is the whole of a library's file, by its path in a project, as sml lamp/lamp.sml.
WHOLE_FILE = %r{^```(?:sml|toml) (\w+/\w+\.\w+)\n(.*?)^```$}m
def files_of(page) = page.scan(WHOLE_FILE).to_h

# Writes such a pair into a directory of its own under DIRECTORY, as an example stands in examples/.
def lay_out(directory, name, (project, program))
  own = File.join(directory, name)
  FileUtils.mkdir_p(own)
  File.write(File.join(own, "#{name}.toml"), project)
  File.write(File.join(own, "#{name}.sml"), program)
end
