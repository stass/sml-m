# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require_relative "findings"

# The texts of an archive about who holds what is in it.
module Notices
  # where: what has the part beside the firmware.
  # terms: the paths of the files with the part's license and copyright notices.
  # packages: those that dune links into smlmc and that the part's notice covers.
  # from: patterns of the source files and the libraries that are of the part.
  Part = Data.define(:name, :where, :license, :source, :id, :terms, :packages, :from) do
    def initialize(packages: [], from: [], **) = super

    def file = "licenses/#{id}.txt"
    def holds?(path) = from.any? { File.fnmatch(_1, path) }
  end

  RULE = "=" * 72
  # A notice in a source file of the Basis stands between two such lines.
  FRAMED = /^ *={20,}\n(.*?)^ *={20,}/m

  module_function

  # The file NOTICE: the notices that go with a firmware and with an image, and the
  # list of the parts that others hold, each with the places that have it.
  def text(root, places)
    <<~TEXT
      SMLMicro and what is in this archive

      Whoever passes on a program built with smlmc, or a firmware with SMLMicro in it,
      passes on the notices of the first part of this file, for instance in the
      product's documentation. A firmware holds parts of others as well: those that the
      list at the end places in its file in firmware/.

      #{RULE}
      SMLMicro

      #{File.read(File.join(root, 'LICENSE')).strip}

      #{basis(root).map { "#{RULE}\nPart of the Basis library, in every image that uses it\n\n#{_1}" }.join("\n\n")}

      #{RULE}
      Parts that others hold

      #{places.map { |part, where| listed(part, where) }.join("\n")}
    TEXT
  end

  def listed(part, where)
    "#{part.name}\n  in:      #{where.join("\n           ")}\n  license: #{part.license}, in #{part.file}\n  source:  #{part.source}\n"
  end

  # The notices in the sources of the Basis.  One outside its frame would be missed, so
  # it is refused.
  def basis(root)
    Dir.glob(File.join(root, "basis", "*.sml")).sort.flat_map do |path|
      text = File.read(path)
      framed = text.scan(FRAMED).flatten
      raise Refused, "#{path} has a notice that no lines of = frame" if text.gsub(FRAMED, "").match?(/copyright/i)

      framed.map { _1.gsub(/^ {1,3}/, "").strip }
    end.uniq
  end

  # Files of terms as one, each under its name.
  def terms(files)
    files.map { |name, text| "#{RULE}\n#{name}\n#{RULE}\n\n#{text.b.strip}\n" }.join("\n")
  end
end
