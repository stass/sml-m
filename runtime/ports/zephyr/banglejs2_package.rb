# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# Makes the file that the Bangle.js 2's loader installs over Bluetooth, from a linked
# firmware:
#
#   ruby banglejs2_package.rb --objdump OBJDUMP --feeds COUNT --key KEY --maker MAKERS \
#        ELF OUT
#
# The loader is the watch's only door, and it holds a package to little: it would take
# one of a version that the maker's own firmware could not follow, or one with another
# Bluetooth stack beside it. So there is one kind of package here, none of whose fields
# can be asked for, and it is made only once
#
#   * the ELF has passed the check of a linked firmware, with COUNT as it takes it
#     (banglejs2_code.rb), and the resolved devicetree that Zephyr's build left beside it,
#     NAME/zephyr/zephyr.dts for NAME.elf, that of a devicetree (banglejs2_tree.rb); an
#     ELF without one is refused if it is linked with Zephyr;
#   * the firmware is of MOST bytes at most, and begins with a stack and an entry that
#     the chip can take as they are; one of fewer bytes than LEAST is filled up;
#   * KEY is the file that the watch's maker publishes for others' firmware, by its hash;
#   * MAKERS, a package of the maker's own for this watch, is read and its signature
#     verified by what then reads and verifies ours, and its firmware leaves room for ours.
#
# KEY stays where it is: a package holds a signature, and no message says a byte of the
# key. A signature is another one each time, so no two packages of a firmware are the
# same bytes. OUT, a name in .zip, is there only when all of this holds: once the command
# line is read, one of an earlier run goes.

require "digest"
require "json"
require "openssl"
require "optparse"
require_relative "banglejs2_code"
require_relative "banglejs2_tree"
require_relative "stored_zip"

module Banglejs2Package
  class Refused < StandardError; end

  # The most has to go beside the maker's own firmware in the range that the loader has for
  # both, so that a transfer that breaks off leaves the installed one. The least is for the loader's settings page: whatever is
  # installed next writes it once for each piece as long as the firmware installed now.
  RANGE = Banglejs2Code::WATCH.range
  MOST = RANGE.size
  LEAST = 32 * 1024
  APPLICATIONS = RANGE.begin...0xF4000
  PAGE = 4096
  FILL = "\xFF".b
  # The loader writes flash by words.
  WORD = 4
  RAM = 0x20000000...0x20040000
  STACK_ALIGNMENT = 8

  KEY_SHA256 = "9ff2a21ce9e8aaaf952e373f90566f65cc0608774ad4a6224468f24886d9cc0e"
  # The largest file read: more than fills the application's range of the watch.
  MOST_FILE_BYTES = 1024 * 1024
  MANIFEST = "manifest.json"
  NAMES = { bin_file: "firmware.bin", dat_file: "firmware.dat" }.freeze

  # A function that Zephyr's start has in each of its firmwares.
  ZEPHYR = "z_cstart"
  # A function of what the watch's firmware has beside it on an nRF52840 Dongle, where it
  # presses the button itself.
  ON_DONGLE = "smlm_on_dongle_say"

  # A message of the loader's form is a row of fields, each a number and a value: an
  # integer, or bytes.
  VARINT = 0
  BYTES = 2

  # What the loader's command holds, by number: what each is called here, and its value,
  # which for the last two depends on the firmware.
  # Below version 255 the loader refuses the package, and above it the maker's own.
  FIELDS = {
    1 => ["version", 255],
    2 => ["the hardware's number", 52],
    3 => ["the Bluetooth stacks", "\xA9\x01\xB6\x01\xAE\x01".b],
    4 => ["the kind, an application", 0],
    5 => ["the size of a Bluetooth stack", 0],
    6 => ["the size of a loader", 0],
    7 => ["the application's size", :bytesize.to_proc],
    # SHA-256, whose number is 3, with its bytes from the last to the first.
    8 => ["the application's hash", ->(firmware) { [[1, 3], [2, Digest::SHA256.digest(firmware).reverse]] }],
    9 => ["the mark of a trial", 0],
    # The maker's packages have it, with a kind and no bytes. The watch's loader does not
    # know the field and passes over it.
    10 => ["the check at a start", [[1, 1], [2, ""]]]
  }.freeze

  # The fields of the messages around the command: the packet has one signed command, that
  # has an outer command with the kind of its signature, and the outer command says that it
  # begins a transfer.
  SIGNED = 2
  OUTER = 1
  SIGNATURE_KIND = 2
  SIGNATURE = 3
  OPERATION = 1
  COMMAND = 2
  ECDSA_P256_SHA256 = 0
  INIT = 1

  module_function

  # The bytes of a message.
  def message(fields)
    fields.map do |number, value|
      case value
      in Integer then varint(number << 3 | VARINT) + varint(value)
      in String then varint(number << 3 | BYTES) + varint(value.bytesize) + value.b
      in Array then message([[number, message(value)]])
      end
    end.join.b
  end

  def varint(value)
    value < 0x80 ? [value].pack("C") : [value & 0x7F | 0x80].pack("C") + varint(value >> 7)
  end

  # The fields of a message, each once and in the order of their numbers.
  def fields(bytes)
    found = []
    until bytes.empty?
      tag, bytes = split_varint(bytes)
      value, bytes = split_varint(bytes)
      if tag & 7 == BYTES
        raise Refused, "a field passes the end of its message" if value > bytes.bytesize

        value, bytes = bytes.byteslice(0, value), bytes.byteslice(value..)
      elsif tag & 7 != VARINT
        raise Refused, "a field of a form that the loader's messages do not have"
      end
      found << [tag >> 3, value]
    end
    raise Refused, "a message's fields are not in their order" unless found.each_cons(2).all? { |one, next_one| one.first < next_one.first }

    found.to_h
  end

  # The number that bytes begin with, and the bytes behind it.
  def split_varint(bytes)
    size = bytes.each_byte.first(5).index { _1 < 0x80 } or raise Refused, "a number of a message does not end"
    [bytes.each_byte.first(size + 1).each_with_index.sum { |byte, place| (byte & 0x7F) << (7 * place) },
     bytes.byteslice(size + 1..)]
  end

  # The one command that this firmware is installed with.
  def command(firmware)
    FIELDS.transform_values { |_, value| value.respond_to?(:call) ? value.call(firmware) : value }
  end

  # The signature of a command as the loader takes it: its two numbers of 32 bytes, each
  # from its last byte to its first.
  def sign(command, key)
    numbers = OpenSSL::ASN1.decode(key.sign("SHA256", command)).value
    numbers.map { [_1.value.to_s(16).rjust(64, "0")].pack("H*").reverse }.join
  end

  def signed?(command, signature, public_key)
    return false unless signature.bytesize == 64

    numbers = [signature.byteslice(0, 32), signature.byteslice(32, 32)].map do
      OpenSSL::ASN1::Integer(OpenSSL::BN.new(_1.reverse.unpack1("H*"), 16))
    end
    public_key.verify("SHA256", OpenSSL::ASN1::Sequence(numbers).to_der, command)
  end

  # A package's bytes, for a firmware, a command's message and its signature.
  def pack(firmware, command, signature)
    outer = [[OPERATION, INIT], [COMMAND, command]]
    packet = message([[SIGNED, [[OUTER, outer], [SIGNATURE_KIND, ECDSA_P256_SHA256], [SIGNATURE, signature]]]])
    StoredZip.write(NAMES[:dat_file] => packet, MANIFEST => JSON.generate(manifest: { application: NAMES }),
                    NAMES[:bin_file] => firmware)
  end

  # The firmware of a package, ours or the maker's, that is one application with the
  # command that belongs to it, signed by the owner of the key.
  def read(package, public_key)
    files = StoredZip.read(package)
    firmware, packet = parts(files)
    signed = exactly(fields(packet), SIGNED => String).fetch(SIGNED)
    signed = exactly(fields(signed), OUTER => String, SIGNATURE_KIND => ECDSA_P256_SHA256, SIGNATURE => String)
    given = exactly(fields(signed[OUTER]), OPERATION => INIT, COMMAND => String).fetch(COMMAND)
    judge(fields(given), firmware)
    raise Refused, "the signature is not one of the key" unless signed?(given, signed[SIGNATURE], public_key)

    firmware
  end

  # The bytes of the application and of its packet, the only files beside the manifest.
  def parts(files)
    text = files.fetch(MANIFEST) { raise Refused, "there is no manifest" }
    case JSON.parse(text.dup.force_encoding(Encoding::UTF_8), symbolize_names: true)
    in { manifest: { application: { bin_file: String => bin, dat_file: String => dat, **nil }, **nil }, **nil }
      raise Refused, "the files are not those of the manifest" unless files.keys.sort == [MANIFEST, bin, dat].map(&:b).sort

      files.fetch_values(bin.b, dat.b)
    else raise Refused, "the manifest is not of one application alone"
    end
  rescue JSON::ParserError, EncodingError
    raise Refused, "the manifest is not JSON"
  end

  # A message's fields, once they are of the form, a value or a class for each, and no more.
  def exactly(fields, form)
    return fields if fields.keys == form.keys && form.all? { |number, wanted| wanted === fields[number] }

    raise Refused, "the packet is not one signed command that begins a transfer"
  end

  def judge(given, firmware)
    wanted = command(firmware).transform_values { _1.is_a?(Array) ? message(_1) : _1 }
    (wanted.keys | given.keys).each do |number|
      next if given[number] == wanted[number]

      name, = FIELDS.fetch(number) { raise Refused, "the command has a field #{number}, which no package for the watch has" }
      raise Refused, "#{name}: #{said(given[number])}, not #{said(wanted[number])}"
    end
  end

  def said(value) = value.is_a?(String) ? "#{value.bytesize} bytes #{value.byteslice(0, 32).unpack1('H*')}" : value || "none"

  # A firmware's bytes, filled up to the least that a package holds and to whole words.
  def filled(bytes) = bytes.ljust([LEAST, bytes.bytesize.ceildiv(WORD) * WORD].max, FILL)

  # What the maker's Bluetooth stack takes from a firmware's first words, unseen, and the
  # sizes that no package of ours passes.
  def judge_firmware(firmware)
    raise Refused, "the firmware is of #{firmware.bytesize} bytes, not of #{LEAST} to #{MOST}" unless (LEAST..MOST).cover?(firmware.bytesize)

    stack, entry = firmware.unpack("V2")
    unless (stack % STACK_ALIGNMENT).zero? && stack > RAM.begin && stack <= RAM.end
      raise Refused, format("the stack begins at %08X, which is no aligned address in RAM", stack)
    end
    return if entry.odd? && (RANGE.begin...RANGE.begin + firmware.bytesize).cover?(entry)

    raise Refused, format("the entry is %08X, which is no address of Thumb code in the firmware", entry)
  end

  # The package of a firmware, read back before anybody has it.
  def make(firmware, key)
    judge_firmware(firmware)
    command = message(command(firmware))
    package = pack(firmware, command, sign(command, key))
    raise Refused, "the package holds another firmware" unless read(package, public_half(key)) == firmware

    package
  end

  def public_half(key) = OpenSSL::PKey.read(key.public_to_der)

  def published_key(path)
    bytes = bounded(path)
    return OpenSSL::PKey.read(bytes) if Digest::SHA256.hexdigest(bytes) == KEY_SHA256

    raise Refused, "#{path}: not the key that the watch's maker publishes"
  end

  def bounded(path)
    raise Refused, "#{path}: larger than #{MOST_FILE_BYTES} bytes" if File.size(path) > MOST_FILE_BYTES

    File.binread(path)
  end

  # The bytes of a linked firmware that has passed its checks.
  def checked(objdump, path, feeds:)
    image, found = Banglejs2Code.judged(objdump, path, feeds: feeds)
    tree = File.join(path.delete_suffix(".elf"), "zephyr", "zephyr.dts")
    if File.exist?(tree)
      found += Banglejs2Tree.findings(File.read(tree, encoding: "UTF-8"), Banglejs2Tree::WATCH_PAD)
    elsif image.symbol?(ZEPHYR)
      found += ["it is linked with Zephyr and comes without its devicetree"]
    end
    found += ["it is the watch's firmware for an nRF52840 Dongle"] if image.symbol?(ON_DONGLE)
    raise Refused, found.map { "#{path}: #{_1}" }.join("\n") unless found.empty?

    image.loaded_front(RANGE)
  end

  # Refuses to go on when the largest firmware of ours does not go beside this one.
  def judge_room(makers)
    room = APPLICATIONS.size - makers.bytesize.ceildiv(PAGE) * PAGE
    raise Refused, "the maker's firmware leaves #{room} bytes, not #{MOST}" if room < MOST
  end

  # Puts bytes at a path in one step, so that the file is whole or not there.
  def put(path, bytes)
    part = "#{path}.#{Process.pid}.part"
    File.binwrite(part, bytes)
    File.rename(part, path)
  end

  def main(argv)
    given = {}
    OptionParser.new do |o|
      o.on("--objdump PROGRAM") { given[:objdump] = _1 }
      o.on("--feeds COUNT", Banglejs2Code::FEEDS.keys) { given[:feeds] = Banglejs2Code::FEEDS.fetch(_1) }
      o.on("--key FILE") { given[:key] = _1 }
      o.on("--maker FILE") { given[:maker] = _1 }
    end.parse!(argv)
    path, out = argv
    unless given.size == 4 && argv.size == 2 && out.end_with?(".zip") && !File.identical?(out, given[:maker])
      raise Refused, "give --objdump, --feeds, --key, --maker, one ELF and the package's name, in .zip"
    end

    File.delete(out) if File.exist?(out)
    key = published_key(given[:key])
    makers = read(bounded(given[:maker]), public_half(key))
    judge_room(makers)
    package = make(filled(checked(given[:objdump], path, feeds: given[:feeds])), key)
    put(out, package)
    puts "the maker's package: read, its signature verified, a firmware of #{makers.bytesize} bytes"
    puts "#{out}: #{package.bytesize} bytes, SHA-256 #{Digest::SHA256.hexdigest(package)}"
  rescue Refused, StoredZip::Malformed, OpenSSL::OpenSSLError, Banglejs2Code::Error, ElfImage::Malformed,
         OptionParser::ParseError, ArgumentError, SystemCallError => e
    warn "banglejs2_package: #{e.message}"
    exit(1)
  end
end

Banglejs2Package.main(ARGV) if $PROGRAM_NAME == __FILE__
