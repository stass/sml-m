# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require_relative "findings"
require_relative "../gen/fonts"

# The texts about who holds what is in the archive, and in the site of the page.
module Notices
  # where: what has the part beside the firmware.
  # terms: the paths of the files with the part's license and copyright notices.
  # packages: those of OCaml that the part's notice covers (packages.rb).
  # from: patterns of the source files and the libraries that are of the part.
  # grants: how its sources say that its terms let them be used, where no words that all
  #        parts have in common do (FirmwareParts::GRANTS).
  Part = Data.define(:name, :where, :license, :source, :id, :terms, :packages, :from, :grants) do
    def initialize(packages: [], from: [], grants: nil, **) = super

    def file = "licenses/#{id}.txt"
    def holds?(path) = from.any? { File.fnmatch(_1, path) }
  end

  RULE = "=" * 72
  # A notice in a source file of the Basis or of a library stands between two such lines.
  FRAMED = /^ *={20,}\n(.*?)^ *={20,}/m

  module_function

  # The notices that go with a firmware and with an image, by the sources below root, and
  # the list of the parts that others hold, each with the places that have it.  The block
  # says where the terms of a part are.
  def text(introduction, root, places, &terms)
    <<~TEXT
      #{introduction.strip}

      #{RULE}
      SML/M

      #{File.read(File.join(root, 'LICENSE')).strip}

      #{in_images(root).map { |whose, notice| "#{RULE}\nPart of #{whose}, in every image that uses it\n\n#{notice}" }.join("\n\n")}

      #{RULE}
      Parts that others hold

      #{places.map { |part, where| listed(part, where, terms.call(part)) }.join("\n")}
    TEXT
  end

  def listed(part, where, terms)
    "#{part.name}\n  in:      #{where.join("\n           ")}\n  license: #{part.license}, in #{terms}\n  source:  #{part.source}\n"
  end

  # The notices in the sources of the Basis and of the libraries, each once behind whose
  # it is.  The source of a library of fonts is made from them, where it is not there.
  def in_images(root)
    basis = sources(root, "basis/*.sml").map { |path, text| ["the Basis library", path, text] }
    libraries = sources(root, "libraries/*/*.sml").merge(made(root)).sort
    named = libraries.map { |path, text| ["the library #{File.basename(path, '.sml')}", path, text] }
    (basis + named).flat_map { |whose, path, text| framed(path, text).map { [whose, _1] } }.uniq
  end

  def sources(root, pattern) = Dir.glob(pattern, base: root).sort.to_h { [_1, File.read(File.join(root, _1))] }

  def made(root)
    fonts = Dir.glob("libraries/*/*.bdf", base: root).map { File.dirname(_1) }.uniq
    fonts.to_h { ["#{_1}/#{File.basename(_1)}.sml", Gen::Fonts.source(File.join(root, _1))] }
  end

  # The notices in a source.  One outside its frame would be missed, so it is refused.
  def framed(path, text)
    raise Refused, "#{path} has a notice that no lines of = frame" if text.gsub(FRAMED, "").match?(/copyright/i)

    text.scan(FRAMED).flatten.map { _1.gsub(/^ {1,3}/, "").strip }
  end

  # Files of terms as one, each under its name.
  def terms(files)
    files.map { |name, text| "#{RULE}\n#{name}\n#{RULE}\n\n#{text.dup.force_encoding(Encoding::UTF_8).scrub('?').strip}\n" }.join("\n")
  end
end
