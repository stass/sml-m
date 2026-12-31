#!/usr/bin/env ruby
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require "optparse"
require_relative "firmware_parts"
require_relative "notices"
require_relative "packages"
require_relative "parts"
require_relative "places"

# Writes the notices of what others hold in the site of the page, as one text:
#
#   ruby site_notices.rb --packages FILE --ocaml DIR --script FILE --maps FILES --build DIR
#
# --packages dune's description of the directory of the page's compiler (packages.rb)
# --ocaml    the directory of OCaml's library, as ocamlc -where says it
# --script   the script of the page's compiler
# --maps     the linker's map of each board's module, page_BOARD.map, with commas between
# --build    the build directory, with the pinned sources in its external/
#
# What the site has of others is what these say that its modules are linked from, and
# the notices in the Basis and the libraries, which are in the compiler and in the images.
# The fonts' licenses are in the site beside them.  The text goes to the standard output;
# a finding is refused with a line for each.
class SiteNotices
  COMPILER = "page_compiler.js and page_compiler.assets/, the compiler"
  # The end of the script where no JavaScript of js_of_ocaml's own runtime is linked in: the
  # notices of that are not read.
  NO_JAVASCRIPT = '{"use strict";return{}}(globalThis))'
  INTRODUCTION = <<~TEXT
    SML/M and what is in this site

    The page, its boards and its compiler are SML/M's. The modules hold parts of
    others as well: the list after the notices of SML/M names each, and the terms of
    each follow it. The letters have their licenses beside them, in fonts/.
  TEXT

  def initialize(options, parts = Parts::ALL + Parts::PAGE)
    @packages = Packages.new(File.read(options.fetch(:packages)), "page_compiler", options.fetch(:ocaml))
    @places = Places.new(options.fetch(:build), @packages)
    @parts = parts
    @script = File.read(options.fetch(:script))
    boards = options.fetch(:maps).split(",").to_h { ["#{File.basename(_1, ".map").delete_prefix("page_")}.wasm, a board", Linked.new(_1)] }
    modules = { **boards, COMPILER => Runtime.new(@packages, @places) }
    @linked = FirmwareParts.new(modules, @places.sources, parts)
  end

  def findings
    Findings.unnoticed("the page's compiler", @packages.names, @parts) + @linked.findings + unused + unread + textless
  end

  # The parts that the site has, each with the places that have it.
  def had = @parts.to_h { [_1, where(_1)] }.reject { |_, places| places.empty? }

  def text
    listed = Notices.text(INTRODUCTION, Places::ROOT, had) { "this file" }
    [listed, *had.keys.map { "#{heading(_1)}#{@places.terms(_1)}#{@linked.notices(_1)}" }].join("\n")
  end

  # The runtime that wasm_of_ocaml links into each module it makes: the files of its
  # pinned release that the runtime is built from, which have to be those of the installed
  # one.
  class Runtime
    INSTALLED = %w[*.wat runtime.js].freeze
    VERSION = /^#define\s+(ZSTD_VERSION_(?:MAJOR|MINOR|RELEASE))\s+(\d+)/

    attr_reader :files

    def initialize(packages, places)
      home = File.join(places.external("js_of_ocaml"), "runtime/wasm")
      installed = File.join(packages.beside("js_of_ocaml"), "wasm_of_ocaml-compiler")
      unless contents(home) == contents(installed) && contents(home).any?
        raise Refused, "the runtime in #{installed} is not that of the release of js_of_ocaml that make fetch-web fetches"
      end

      @files = Dir.glob([*INSTALLED, "c/*.{c,h}"], base: home).sort.map { File.join(home, _1) }
      return if version(File.join(home, "c/zstddeclib.c")) == version(File.join(places.external("zstd"), "lib/zstd.h"))

      raise Refused, "the runtime of wasm_of_ocaml has another release of zstd than make fetch-web fetches"
    end

    def libraries = []
    def inputs(_path) = []

    private

    def contents(directory) = Dir.glob(INSTALLED, base: directory).sort.to_h { [_1, File.binread(File.join(directory, _1))] }
    def version(path) = File.read(path).scan(VERSION).to_h
  end
  private_constant :Runtime

  def self.main(argv)
    options = {}
    names = %i[packages ocaml script maps build]
    parser = OptionParser.new
    names.each { |name| parser.on("--#{name} VALUE") { options[name] = _1 } }
    parser.parse!(argv)
    missing = names - options.keys
    abort "site_notices: missing --#{missing.join(' --')}" unless missing.empty? && argv.empty?

    site = new(options)
    abort site.findings.map { "site_notices: #{_1}" }.join("\n") unless site.findings.empty?
    print site.text
  rescue Refused, Gen::Fonts::Refused, OptionParser::ParseError, SystemCallError => e
    abort "site_notices: #{e.message}"
  end

  private

  def unused
    (@parts & Parts::PAGE).select { where(_1).empty? }.map { "#{_1.name} is listed, and nothing in the site has it" }
  end

  def unread
    @script.include?(NO_JAVASCRIPT) ? [] : ["the script of the page's compiler has JavaScript of js_of_ocaml, whose notices are not read"]
  end

  # The licenses that a source has by name alone, and that are those of no part here.
  def textless
    names = @linked.names.reject { |name| had.keys.any? { _1.license.start_with?(name) } }
    names.map { "a source in the site is under #{_1}, whose text the site does not have" }
  end

  def heading(part) = "#{Notices::RULE}\n#{part.name}\n"

  def where(part)
    packaged = (part.packages & @packages.names).any? ? [COMPILER] : []
    (packaged + @linked.firmwares(part)).uniq
  end
end

SiteNotices.main(ARGV) if $PROGRAM_NAME == __FILE__
