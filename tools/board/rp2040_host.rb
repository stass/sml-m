# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require_relative "rp2_chips"
require_relative "tool_run"

# What the runner of the RP2040 and the RP2350 reads on the host (macOS):
# picotool's version, the USB devices ioreg lists, the console the firmware's
# device gave, and the record a test firmware left in SRAM, as picotool saved
# it. All of it is untrusted text or bytes about a device: a reader takes only
# what has its exact form and returns nil rather than guess, and nothing here
# displays any.
module Rp2040Host
  FLOOR = [2, 3, 1].freeze # the oldest picotool whose behavior was read

  # The host's USB devices, one entry each with its own properties alone.
  LIST = %w[ioreg -r -c IOUSBHostDevice -d 1 -l -w0].freeze
  # The firmware's device by its product string, with everything under it.
  CONSOLE = ["ioreg", "-r", "-n", "SMLMicro", "-l", "-w0"].freeze

  VENDOR = 0x2E8A  # Raspberry Pi's, of the boot ROM and of pico-sdk's console

  # state: :bootsel or :running of the chip that the list was read for, or
  # :other; session: what the host names one attachment by, another after each
  # re-enumeration; bus, address: what picotool names it by; location: the host's
  # number of its place.
  Device = Data.define(:state, :session, :bus, :address, :location) do
    def bootsel? = state == :bootsel
    def running? = state == :running
  end

  # Where a device is attached: the bus and the ports down to its socket, as
  # 0-1.1.2, by which smlm names it too.
  PLACE = /\A\d{1,3}-\d{1,2}(?:\.\d{1,2}){0,5}\z/n

  WITNESS = 0x2004_0000 # the record's address
  FIELDS = %i[magic starts reason progress progress_us bootsel_magic bootsel_reason value early_left detail].freeze
  WITNESS_BYTES = 4 * FIELDS.size
  MAGIC = 0x534D_5701
  BOOTSEL_MAGIC = 0x534D_5742

  # The record: how many starts of the firmware reached its third phase,
  # its last progress mark, the reset reason the watchdog rule read when it
  # sent the board to BOOTSEL (nil when it did not), and the firmware's value.
  Witness = Data.define(:starts, :progress, :sent_for, :value)

  module_function

  def version_fits?(output)
    found = ToolRun.lines(output).first&.match(/\Apicotool v(\d{1,4})\.(\d{1,4})\.(\d{1,4})(?: |\z)/n)
    !found.nil? && (found.captures.map(&:to_i) <=> FLOOR) >= 0
  end

  # The host's number of a place: the bus, then four bits for each port. Nil for
  # a place that has none.
  def location(place)
    bus, *ports = place.split(/[-.]/).map { Integer(_1, 10) }
    return nil unless bus < 256 && ports.all?(1..15)

    ports.each_with_index.sum(bus << 24) { |port, i| port << (20 - 4 * i) }
  end

  # The place of such a number, as smlm writes it.
  def place(location)
    ports = format("%06x", location & 0xFF_FFFF).sub(/0+\z/, "").each_char.map { _1.to_i(16) }
    [location >> 24, ports.join(".")].reject { _1 == "" }.join("-")
  end

  # Every device of Raspberry Pi's vendor identifier, which takes in each one
  # that picotool could select, or with a place's location the one there alone;
  # nil when the list is not whole or not settled: a device in it does not have
  # each of its numbers once, as one that is being enumerated has none yet, or
  # two hang from one port, as the attachment that ended and the new one do for
  # a moment. With a location the devices elsewhere need only say where they are.
  def devices(outcome, target, at: nil)
    return nil if !outcome.ok? || outcome.truncated

    entries = outcome.output.b.split(/^\+-o /n)
    return nil unless entries.shift.to_s.empty?

    found = entries.map { |text| ["locationID", "idVendor", "idProduct", "sessionID", "USB Address"].map { number(text, _1) } }
    return nil if found.any? { _1.first.nil? }

    found.select! { _1.first == at } if at
    return nil if found.any? { _1.include?(nil) } || found.map(&:first).uniq.size < found.size

    states = { target.bootsel => :bootsel, target.running => :running }
    found.select { |_, vendor,| vendor == VENDOR }.map do |location, _, product, session, address|
      Device.new(state: states.fetch(product, :other), session:, bus: location >> 24, address:, location:)
    end
  end

  # The one value of a device's numeric property, or nil.
  def number(text, name)
    values = text.scan(/^ *"#{name}" = (0|[1-9]\d{0,19})$/n)
    values.size == 1 ? values.first.first.to_i : nil
  end

  # The path of the one console under the firmware's one device, or the one at
  # a place's location; or nil.
  def console(outcome, target, at: nil)
    return nil if !outcome.ok? || outcome.truncated

    found = outcome.output.b.split(/^(?=\+-o )/n)
    found.select! { _1.match?(/\A\+-o [^\n]*@#{format('%08x', at)} /n) } if at
    return nil unless found.size == 1

    text = found.first
    return nil unless text.match?(/^[ |]*"idVendor" = #{VENDOR}$/n) && text.match?(/^[ |]*"idProduct" = #{target.running}$/n)

    paths = text.scan(%r{^[ |]*"IOCalloutDevice" = "(/dev/cu\.[A-Za-z0-9._-]{1,64})"$}n)
    paths.size == 1 ? paths.first.first : nil
  end

  # The record in the bytes picotool saved, or nil when it is not whole.
  def witness(bytes)
    return nil unless bytes&.bytesize == WITNESS_BYTES

    w = FIELDS.zip(bytes.unpack("V*")).to_h
    started = w[:magic] == MAGIC
    Witness.new(starts: started ? w[:starts] : 0, progress: started ? w[:progress] : 0,
                sent_for: w[:bootsel_magic] == BOOTSEL_MAGIC ? w[:bootsel_reason] : nil, value: w[:value])
  end
end
