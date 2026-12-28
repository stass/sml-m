# SPDX-License-Identifier: BSD-2-Clause
#
# frozen_string_literal: true

# Holds the services that a linked Zephyr firmware has of its own, before a program
# adds any, to spec/bluetooth: each identifier among them is one that the
# specification keeps from an image, for the place that it has there.  An image could
# otherwise state one a second time, and a phone would take it for the firmware's.
# The characteristic that says that a table can change and the table's digest must be
# there; --without-digest is for a firmware that has no room for the second.
#
#   ruby own_services.rb [--without-digest] ELF
#
# The rows are read from the image as Zephyr's structures have them on a 32-bit core.

$LOAD_PATH.unshift(File.expand_path("../../../tools/strata/lib", __dir__))
require "strata"
require_relative "../arm-m/stack_elf"

module OwnServices
  SPEC = File.expand_path("../../../spec/bluetooth/bluetooth.dl", __dir__)
  LIST = "_bt_gatt_service_static_list"
  SERVICE_BYTES = 8
  ROW_BYTES = 20
  MOST_ROWS = 1000
  # Bluetooth's numbers of a row that declares a service or a characteristic.
  SERVICE = 0x2800
  CHARACTERISTIC = 0x2803
  NEEDED = %i[service_changed table_digest].freeze
  WITHOUT_DIGEST = "--without-digest"

  Found = Data.define(:place, :number) do
    def to_s = "#{place} #{number ? format('%04X', number) : 'of 16 bytes'}"
  end

  module_function

  # The number of an identifier of two bytes, which its type 0 says it is.
  def number(elf, address)
    word = elf.word_at(address)
    (word & 0xFF).zero? ? word >> 16 : nil
  end

  def found(elf, row)
    identifier, _read, _write, data = Array.new(4) { elf.word_at(row + (4 * _1)) }
    case number(elf, identifier)
    when SERVICE then Found.new(place: :service, number: number(elf, data))
    when CHARACTERISTIC then Found.new(place: :characteristic, number: number(elf, elf.word_at(data)))
    end
  end

  def all(elf)
    first, behind = %w[start end].map { elf.fetch_symbol("#{LIST}_#{_1}").value }
    first.step(behind - 1, SERVICE_BYTES).flat_map do |service|
      rows, count = elf.word_at(service), elf.word_at(service + 4)
      raise StackBound::Error, "a service of #{count} rows" if count > MOST_ROWS

      Array.new(count) { found(elf, rows + (ROW_BYTES * _1)) }.compact
    end
  end

  def findings(found, kept, needed)
    names = found.to_h do |f|
      [f, kept.find { |k| f.number&.between?(k.first, k.last) && k.public_send(f.place) == 1 }&.name]
    end
    names.select { |_, name| name.nil? }.map { |f, _| "#{f} is not kept from an image" } +
      (needed - names.values).map { "no #{_1}" }
  end

  def main(argv)
    elf, *rest = argv - [WITHOUT_DIGEST]
    raise ArgumentError, "usage: own_services.rb [#{WITHOUT_DIGEST}] ELF" unless elf && rest.empty?

    kept = Strata.program(files: [SPEC]).database(text: "").check!.rows(:kept)
    found = all(StackBound::Elf.new(File.binread(elf), code: %w[text]))
    needed = argv.include?(WITHOUT_DIGEST) ? NEEDED - [:table_digest] : NEEDED
    findings(found, kept, needed).each { warn "own_services: #{_1}" }.then do |wrong|
      puts "own services: #{found.join(', ')}"
      wrong.empty? ? 0 : 1
    end
  rescue StackBound::Error, Strata::Rejected, ArgumentError, SystemCallError => e
    warn "own_services: #{e.message}"
    1
  end
end

exit OwnServices.main(ARGV) if $PROGRAM_NAME == __FILE__
