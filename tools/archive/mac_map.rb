# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require_relative "findings"

# What a program or a library for macOS was linked from, read from the map that the
# system's linker wrote of it.  The linker names each file as its command line did, so a
# relative name is one from the directory that it ran in.
class MacMap
  PRODUCT = /\A# Path: (.+)\z/
  START = "# Object files:"
  OBJECT = /\A\[ *\d+\] (.+)\z/
  # What the linker made itself, and libraries that a program loads as it starts.
  NOT_LINKED_IN = /\A(?:linker synthesized|.+\.(?:tbd|dylib))\z/
  # An object of a library, whose place in it a linker may give before the name.
  MEMBER = /\A(.+?\.a)(?:\[\w+\])*\((.+)\)\z/
  # The start of an OCaml program, which ocamlopt compiles as it links, for the system
  # that it links for, and removes.
  REMOVED = %r{/camlstartup\h+\.o\z}

  def initialize(path)
    lines = File.foreach(path, chomp: true).take_while { _1 != "# Sections:" }
    @product = lines.first.to_s[PRODUCT, 1]
    @objects = lines.drop_while { _1 != START }.drop(1).map { _1[OBJECT, 1] }
    return if @product && !@objects.empty? && @objects.all?

    raise Refused, "#{path} is no map of the system's linker"
  end

  # The files with the objects that program has, each with their names in it, or with none
  # where the file is an object itself.
  def linked(program)
    raise Refused, "the linker's map of #{program} is one of #{@product}" unless "/#{program}".end_with?("/#{@product}")

    from = program.delete_suffix(@product)
    objects = @objects.grep_v(NOT_LINKED_IN).grep_v(REMOVED).map { _1.match(MEMBER)&.captures || [_1, nil] }
    objects.group_by(&:first).to_h { |file, all| [File.expand_path(file, from), all.filter_map(&:last)] }
  end
end
