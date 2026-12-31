# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require "digest"

# The app slot of a chip with a ROM loader, the RP2040 unless another is named: its
# figures, from the text of the generated header, and the bytes a writer puts there.
class AppSlot
  def initialize(text, chip: "RP2040")
    @chip = chip
    @numbers = text.scan(/^#define\s+SMLM_SLOT_(\w+)\s+(0x\h+|\d+)$/).to_h { |name, value| [name, Integer(value)] }
  end

  def header_address = @numbers.fetch("#{@chip}_HEADER_ADDRESS")
  def image_address = @numbers.fetch("#{@chip}_IMAGE_ADDRESS")
  def identity_address = @numbers.fetch("#{@chip}_IDENTITY_ADDRESS")
  def capacity = @numbers.fetch("#{@chip}_CAPACITY")
  def unit = @numbers.fetch("#{@chip}_ERASE_BYTES")
  def format = @numbers.fetch("FORMAT")
  def line_bytes = @numbers.fetch("LINE_BYTES")

  def header(image, length: image.bytesize)
    fields = { "MAGIC" => [@numbers.fetch("MAGIC")].pack("V"), "FORMAT" => [format].pack("V"),
               "LENGTH" => [length].pack("V"), "DIGEST" => Digest::SHA256.digest(image) }
    bytes = erased_unit
    fields.each { |name, value| bytes[@numbers.fetch("HEADER_#{name}_OFFSET"), value.bytesize] = value }
    bytes
  end

  def erased_unit = @numbers.fetch("ERASED_BYTE").chr * unit
  def empty = [[header_address, erased_unit]]
  def holding(image, header: header(image)) = [[image_address, image], [header_address, header]]
end
