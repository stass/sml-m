# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require_relative "findings"

# The OCaml packages that a program of the compiler is linked with, those that others
# bring among them, by dune's description of the program's directory
# (dune describe workspace), which has the directory of each as well.
class Packages
  TOKEN = /[()]|"(?:\\.|[^"\\])*"|[^\s()"]+/
  # OCaml's own library: every program has it, and dune does not name it.
  OCAML = "ocaml"
  # Where a package's documents are, from the directory that its library is in: opam has
  # them in the first, and a system's packages in the second.
  DOCUMENTS = %w[../doc ../share/doc].freeze

  # ocaml is the directory of OCaml's library, as ocamlc -where says it.
  def initialize(description, program, ocaml)
    parts = Packages.parts(description)
    start = parts.find { |part| part["names"]&.first&.include?(program) } or raise Refused, "dune does not describe #{program}"
    libraries = parts.to_h { |part| [part["uid"]&.first, part] }
    linked = start.fetch("requires").first.dup
    linked.each { |uid| linked.concat(libraries.fetch(uid).fetch("requires").first - linked) }
    foreign = libraries.values_at(*linked).select { _1.fetch("local") == ["false"] }
    @directories = foreign.to_h { [_1.fetch("name").first, _1.fetch("source_dir").first] }.merge(OCAML => ocaml)
  rescue KeyError => e
    raise Refused, "dune describes #{program} in a way that is not known here: #{e.message}"
  end

  # The executables and the libraries of a description, each as its fields by their names.
  def self.parts(description)
    open = [[]]
    description.scan(TOKEN) do |token|
      case token
      when "(" then open.push([])
      when ")" then open[-2] << open.pop
      else open.last << token.delete_prefix('"').delete_suffix('"')
      end
    end
    open.first.first.select { |kind, _| %w[executables library].include?(kind) }
        .map { |_, fields| fields.to_h { |name, *values| [name, values] } }
  end

  def names = @directories.keys

  # The directory that has the libraries of name and of the packages installed with it.
  def beside(name) = File.dirname(@directories.fetch(name))

  # The directory of the documents of the package name, whose license is among them.
  def documents(name)
    DOCUMENTS.map { File.expand_path(File.join(_1, name), beside(name)) }.find { File.directory?(_1) } or
      raise Refused, "#{name} is installed without its documents, and so without its license"
  end
end
