# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require_relative "linked"
require_relative "notices"
require_relative "source_notices"

# Which parts that others hold are in which firmware, or in which module of the site, and
# the notices that go with them, from what each was linked from (linked.rb).
class FirmwareParts
  # The licenses that a source file in a firmware may name, each with the name of its
  # text.  A choice between several is taken for the first of these that it offers.  What
  # LLVM's exception adds is in compiler-rt's own terms.
  TAKEN = %w[Apache-2.0 BSD-2-Clause BSD-3-Clause MIT ISC].to_h { [_1, _1] }
                                                           .merge("Apache-2.0 WITH LLVM-exception" => "Apache-2.0").freeze
  # How a notice without a license's name grants what a firmware needs.  One that speaks
  # of terms in no such way is refused; one that names a holder alone leaves the terms to
  # those of its part.
  GRANTS = Regexp.union("Permission is hereby granted, free of charge", "Permission to use, copy, modify, and distribute",
                        "Redistribution and use in source and binary forms",
                        "Redistribution, modification, and use in source and binary forms",
                        "The Berkeley software License Agreement")
  TERMS = Regexp.union(/licen[cs]e|permission|permitted|redistribut|GNU|\bGPL|commercial|\bonly\b/i, SourceNotices::TERMS)
  # What a grant may add that a firmware's maker would have to keep to.
  CONDITIONS = /non-?commercial|advertising materials/i
  # What is ours, and what holds a file of ours to be so.
  OURS = %w[ours/* built/kinds-c/* built/runtime/*/gen/c/*].freeze
  HOLDER = "Stanislav Sedov"

  # linked: what each firmware was linked from (linked.rb), by the name of its file
  # places: the directories that the sources are in, each with the name that stands
  #         for it in a part's patterns
  # parts:  those that a source can be of
  def initialize(linked, places, parts)
    @places = places.flat_map { |directory, name| [directory, File.realpath(directory)].uniq.map { ["#{_1}/", name] } }
                    .sort_by { |directory, _| -directory.size }
    @files = Hash.new { |all, part| all[part] = {} }
    @findings = []
    linked.each { |firmware, from| read(firmware, from, parts) }
    @notices = @files.transform_values { |files| SourceNotices.new(files.keys.grep_v(/\.a\z/)) }
    @findings.concat(@notices.flat_map { |part, notices| refused(part, notices) }).concat(others)
    @notices.delete(:ours)
  end

  # What keeps the archive from being made, a line each.
  attr_reader :findings

  # The firmware files with a part in them, in order.
  def firmwares(part) = @files.fetch(part, {}).values.flatten.uniq.sort

  # The names of the licenses that the parts' files state, each as it is taken.
  def names = @notices.each_value.flat_map(&:names).flat_map { taken(_1) }.uniq.sort

  # The notices of a part's files, as text; empty where they bear none.  The texts of the
  # licenses that they name are in the directory texts, if there is one.
  def notices(part, texts: nil)
    notices = @notices[part] or return ""
    named = notices.names.reject { texts.nil? && notices.holders(_1).empty? }.map do |name|
      "Files under #{name}#{" (see #{taken(name).map { "#{texts}/#{_1}.txt" }.join(', ')})" if texts && taken(name).any?}:\n\n" +
        notices.holders(name).map { "  #{_1}\n" }.join
    end
    held = [*named, *notices.texts.map { "#{_1}\n" }].join("\n#{'-' * 72}\n\n")
    held.empty? ? "" : "\n#{Notices::RULE}\nWhat its source files say\n#{Notices::RULE}\n\n#{held}"
  end

  private

  # Sorts what a firmware is made from by the parts.  A file of no part that a build made
  # stands for what it was made from in turn.
  def read(firmware, linked, parts)
    paths = [*linked.files, *linked.libraries]
    paths.each do |path|
      name = placed(path)
      if (part = part_of(name, parts))
        (@files[part][path] ||= []) << firmware
      elsif (made_from = linked.inputs(path)).any?
        paths.concat(made_from - paths)
      else
        @findings << "#{firmware} is made from #{name}, which has no notice here"
      end
    end
  end

  # The name of path in the patterns of the parts, or path itself.
  def placed(path)
    directory, name = @places.find { |one, _| path.start_with?(one) }
    directory ? "#{name}/#{path.delete_prefix(directory)}" : path
  end

  def part_of(name, parts) = OURS.any? { File.fnmatch(_1, name) } ? :ours : parts.find { _1.holds?(name) }

  # The names that no license here can be taken for, and the notices whose terms are not
  # known.
  def refused(part, notices)
    whose = part == :ours ? "our own" : part.name
    unknown = notices.texts.select { |text| (plain = text.gsub(/\s+/, " ")).match?(TERMS) && !granted?(plain, part) }
    notices.names.select { taken(_1).empty? }.map { "a file of #{whose} is under #{_1}, which no firmware may have" } +
      unknown.map { "a file of #{whose} has terms that are not known here: #{_1.gsub(/\s+/, ' ')[0, 200]}" }
  end

  def granted?(text, part)
    text.match?(Regexp.union([GRANTS, *(part.grants unless part == :ours)])) && !text.match?(CONDITIONS)
  end

  # What our own sources have of others, which this table would not say.
  def others
    ours = @notices[:ours] or return []
    held = [*ours.names.flat_map { ours.holders(_1) }, *ours.texts]
    held.reject { _1.include?(HOLDER) }.map { "a source of ours in a firmware has the notice of another: #{_1.lines.first.strip}" }
  end

  # The licenses that a name stands for: one of each choice, all that go together.
  # Empty where one of them cannot be taken, and for a choice among several together,
  # which this does not read.
  def taken(name)
    return [] if name.include?(" AND ") && name.include?(" OR ")

    choices = name.delete("()").split(" AND ").map { |choice| TAKEN.values_at(*choice.split(" OR ").map(&:strip)).compact.first }
    choices.all? ? choices.uniq : []
  end
end
