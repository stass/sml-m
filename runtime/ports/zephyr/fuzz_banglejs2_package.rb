# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require_relative "banglejs2_package"
require_relative "../../../tools/board/fuzz_run_format"

# Fuzzes the reader of packages for the Bangle.js 2 (banglejs2_package.rb, stored_zip.rb)
# with a package made by a key of the campaign's own, changed at random: each input is
# read to the very firmware that was signed or refused by one of the reader's own errors.
# A packet and a manifest are changed inside a sound archive too, or its CRC-32 would hide
# their readers.
#
#   ruby runtime/ports/zephyr/fuzz_banglejs2_package.rb --time SECONDS --seed N --dir DIR
module Banglejs2PackageFuzz
  class Broken < StandardError; end

  KEY = OpenSSL::PKey::EC.generate("prime256v1")
  PUBLIC = Banglejs2Package.public_half(KEY)
  FIRMWARE = [0x20040000, 0x26041].pack("V2").ljust(Banglejs2Package::LEAST, "\x5A".b).freeze
  PACKAGE = Banglejs2Package.make(FIRMWARE, KEY).freeze
  FILES = StoredZip.read(PACKAGE).freeze

  module_function

  def seeds = [PACKAGE, FILES.fetch("firmware.dat"), FILES.fetch("manifest.json")]

  def check(input, _rng)
    [input, StoredZip.write(FILES.merge("firmware.dat" => input)), StoredZip.write(FILES.merge("manifest.json" => input))].each do |package|
      firmware = Banglejs2Package.read(package, PUBLIC)
      raise Broken, "another firmware than the one signed" unless firmware == FIRMWARE
    rescue Banglejs2Package::Refused, StoredZip::Malformed
      next
    end
  end
end

exit RunFuzz.campaign(ARGV, Banglejs2PackageFuzz, "fuzz_banglejs2_package.rb") if $PROGRAM_NAME == __FILE__
