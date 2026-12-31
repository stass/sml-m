# frozen_string_literal: true

# The image whose load takes the longest of those that a search found: a
# program with message tables put in to fill an app slot.
#
#   ruby -I tools/strata/lib runtime/test/longest_load.rb PROGRAM.img OUT.img SLOT.h
#
# SLOT.h is the generated header of the RP2040's slot, and PROGRAM the image of
# a program that has no shape and no message. Admission judges a table entry
# by entry, and an entry by the slots it takes, so a table takes the longest
# where its words name the most slots: each constructor holds one flat datatype
# as wide as a decode's words allow. One vector whose elements are no word for
# each four bytes gives each table its second pass.
# smlm-verify admits the image, so its figures are the tables' own.

require "zlib"
require_relative "schema_admission"
require_relative "../../tools/board/app_slot"

class LongestLoad
  include SchemaTables

  FACTS = SchemaAdmission::IMAGE
  FIELDS = FACTS.rows(:field).group_by(&:layout)
  KINDS = FACTS.rows(:section_kind).to_h { [_1.name, _1.id] }
  NODES = SchemaAdmission::CODEC_FACTS.rows(:bound).find { _1.id == :table_nodes }.n
  # A box of so many slots and its header are the most words a decode writes.
  SLOTS = SchemaAdmission::OwnRates::TABLE_WORDS - 1
  LIMIT = 64
  # The constructors of one datatype at most: each number has a shape, which
  # every datatype of the tables shares.
  SHARED = 64

  FLAGS = Vector[SchemaTables.vector(0, "s"), [Datatype[:flat, "s", [Empty[0], Empty[0]]]]]
  WIDE = Datatype[:flat, "s" * SLOTS, [Empty[SLOTS - 1], Empty[SLOTS - 1]]]
  # A box is an alternative, and the datatype in it an entry and two.
  BOX_NODES = 4
  # A datatype of boxes is an alternative and an entry.
  GROUP_NODES = 2

  Record = Data.define(:table, :figures) do
    def bytes = 4 * (3 + table.length)
  end

  def initialize(program)
    @head = program[0, sizes(:header)]
    count, directory = %i[section_count directory_offset].map { get(program, :header, _1) }
    @sections = Array.new(count) { program[directory + (_1 * sizes(:directory_record)), sizes(:directory_record)] }.to_h do |record|
      [get(record, :directory_record, :kind), program[get(record, :directory_record, :offset), get(record, :directory_record, :bytes)]]
    end
    abort "longest_load.rb: the program has shapes of its own" unless section("Shapes").empty?
    put(section("Needs, quotas and process classes"), :app_quota, :max_message_bytes, LIMIT)
    @writer = Writer.new(FACTS)
  end

  # The program with as many of the largest tables as bytes hold, and one that
  # fills the rest.
  def filled(bytes)
    most = (1..NODES).find { nodes(_1 + 1) > NODES }
    whole = record(most)
    left = bytes - image([whole]).bytesize
    count = 1 + (left / whole.bytes)
    left -= (count - 1) * whole.bytes
    # Datatypes in a flat one are two at least.
    least = SHARED + 1
    too_many = (least..most).bsearch { record(_1).bytes > left }
    image([whole] * count + (too_many > least ? [record(too_many - 1)] : []))
  end

  private

  def section(name) = @sections.fetch(KINDS.fetch(name))

  def nodes(boxes) = 1 + (GROUP_NODES * boxes.fdiv(SHARED).ceil) + (BOX_NODES * boxes)

  # A table of so many boxes: a flat datatype around those that hold them.
  def record(boxes)
    groups = Array.new(boxes) { _1.zero? ? FLAGS : WIDE }.each_slice(SHARED).map { Run[nil, [boxed(_1)], 0] }
    run = [Datatype[:flat, "sr", groups]]
    words, largest = SchemaAdmission::OwnRates.figures(run, LIMIT)
    smallest = SchemaAdmission::OwnRates.choices(run).map(&:bytes).min
    # Two slots; and two objects, the box and the vector of the first.
    Record.new(table: @writer.table(run), figures: [2, 2, words, smallest, largest])
  end

  def boxed(payloads)
    alternatives = payloads.each_with_index.map do |payload, tag|
      Run[SchemaTables.constructor(tag, SchemaTables.letters([payload])), [payload], 0]
    end
    Datatype[:boxed, nil, alternatives]
  end

  def image(records)
    schemas = @writer.schemas(records.map(&:table), records.map(&:figures)).pack("V*")
    sections = @sections.merge(KINDS.fetch("Shapes") => @writer.shapes, KINDS.fetch("Message schemas") => schemas).sort
    at = sizes(:header) + (sections.length * sizes(:directory_record))
    directory = sections.map { |kind, bytes| directory_record(kind, at, bytes).tap { at += bytes.bytesize } }
    whole = [@head, *directory, *sections.map(&:last)].join
    put(whole, :header, :total_bytes, whole.bytesize)
    put(whole, :header, :crc32, 0)
    put(whole, :header, :crc32, Zlib.crc32(whole))
    whole
  end

  def directory_record(kind, offset, bytes)
    { kind:, offset:, bytes: bytes.bytesize }.each_with_object("\0".b * sizes(:directory_record)) do |(field, value), record|
      put(record, :directory_record, field, value)
    end
  end

  def field(layout, name) = FIELDS.fetch(layout).find { _1.name == name }
  def sizes(layout) = FIELDS.fetch(layout).map { _1.offset + _1.size }.max
  def get(bytes, layout, name) = field(layout, name).then { bytes[_1.offset, _1.size].ljust(4, "\0").unpack1("V") }
  def put(bytes, layout, name, value) = field(layout, name).then { bytes[_1.offset, _1.size] = [value].pack("V")[0, _1.size] }
end

if $PROGRAM_NAME == __FILE__
  program, out, slot = ARGV
  File.binwrite(out, LongestLoad.new(File.binread(program)).filled(AppSlot.new(File.read(slot)).capacity))
end
