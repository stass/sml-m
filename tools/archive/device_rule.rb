#!/usr/bin/env ruby
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require_relative "findings"

# The rule by which a Linux computer lets the person who sits at it use the boards:
#
#   ruby device_rule.rb > 60-smlmicro.rules
#
# The numbers are those that smlm looks for, read from its own tables.  The rule gives
# what smlm opens and no more: the chips' loaders and their firmware's reset, which
# picotool uses, as USB devices, and a serial port of everything else.  It has to stand
# before systemd's 73-seat-late.rules, by the number in its name, which gives a marked
# device to the person at the seat.  Whoever is logged in from elsewhere gets nothing
# by it.
#
# ModemManager asks a new serial port whether it is a modem; the second mark keeps it
# from sending that to a board.
module DeviceRule
  TABLES = File.expand_path("../smlm", __dir__)
  NUMBER = /0x(\h{4})\b/
  PICOTOOLS = %w[LOADER RUNNING RP2350_LOADER RP2350_RUNNING].freeze
  RUNNING = %w[RUNNING RP2350_RUNNING].freeze

  module_function

  # The rule's text, from the text of smlm's two tables of devices.
  def text(devices, bridges)
    vendor = number(devices, "USB_VENDOR")
    products = PICOTOOLS.to_h { |name| [name, number(devices, "USB_PRODUCT_#{name}")] }
    ports = bridges.scan(/\.vendor = #{NUMBER}, \.product = #{NUMBER}/o).map { |ids| ids.map(&:downcase) }
    raise Refused, "smlm's table of serial ports has no device that this reads" if ports.empty?

    [HEAD, *products.each_value.map { usb(vendor, _1) },
     *[*products.values_at(*RUNNING).map { [vendor, _1] }, *ports].map { serial(*_1) }, TAIL].join("\n")
  end

  HEAD = <<~RULE
    # Lets the person at this computer use the boards that smlm knows. To install it:
    #   sudo cp 60-smlmicro.rules /etc/udev/rules.d/
    #   sudo udevadm control --reload
    # and plug the board in again.
    ACTION=="remove", GOTO="smlmicro_end"
  RULE
  TAIL = %(\nLABEL="smlmicro_end"\n)
  private_constant :HEAD, :TAIL

  def usb(vendor, product)
    %(SUBSYSTEM=="usb", ENV{DEVTYPE}=="usb_device", ATTR{idVendor}=="#{vendor}", ATTR{idProduct}=="#{product}", TAG+="uaccess")
  end

  def serial(vendor, product)
    %(SUBSYSTEM=="tty", ATTRS{idVendor}=="#{vendor}", ATTRS{idProduct}=="#{product}", TAG+="uaccess", ENV{ID_MM_DEVICE_IGNORE}="1")
  end

  def number(header, name)
    found = header[/^#define\s+#{name}\s+#{NUMBER}/, 1] or raise Refused, "smlm's table of USB devices has no #{name}"
    found.downcase
  end

  def main
    print text(*%w[usb_devices.h serial_ports.c].map { File.read(File.join(TABLES, _1)) })
  rescue Refused, SystemCallError => e
    abort "device_rule.rb: #{e.message}"
  end
end

DeviceRule.main if $PROGRAM_NAME == __FILE__
