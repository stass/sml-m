# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require "minitest/autorun"
require "tempfile"
require_relative "banglejs2_package"

# The package of a firmware for the Bangle.js 2, made and read with a key of the test's
# own. Each wrong package is signed anew, so that its field is refused and not its
# signature.
class TestBanglejs2Package < Minitest::Test
  KEY = OpenSSL::PKey::EC.generate("prime256v1")
  PUBLIC = Banglejs2Package.public_half(KEY)

  def firmware(size = Banglejs2Package::LEAST, stack: 0x20040000, entry: 0x26041)
    [stack, entry].pack("V2").ljust(size, "\x5A".b)
  end

  # A package whose command has other fields than its firmware's.
  def package(changes = {}, bytes: firmware, key: KEY, &fields)
    command = Banglejs2Package.command(bytes).merge(changes).compact.sort.to_h
    command = fields ? fields.call(command) : command
    command = Banglejs2Package.message(command)
    Banglejs2Package.pack(bytes, command, Banglejs2Package.sign(command, key))
  end

  def read(package) = Banglejs2Package.read(package, PUBLIC)

  def assert_refused(pattern, package)
    error = assert_raises(Banglejs2Package::Refused, StoredZip::Malformed) { read(package) }
    assert_match(pattern, error.message)
  end

  # A package with other files than its own.
  def with_files(package, changes)
    StoredZip.write(StoredZip.read(package).merge(changes).compact)
  end

  def packet(package) = StoredZip.read(package).fetch("firmware.dat")

  def test_a_package_has_the_bytes_that_the_loader_expects
    made = Banglejs2Package.make(firmware, KEY)
    assert_equal firmware, read(made)
    assert_equal %w[firmware.dat manifest.json firmware.bin], StoredZip.read(made).keys
    hash = Digest::SHA256.hexdigest(firmware).scan(/../).reverse.join
    command = "08ff0110341a06a901b601ae01200028003000388080024224080312" + "20#{hash}480052040801" + "1200"
    assert_equal "128f010a4908011245#{command}10001a40", packet(made).unpack1("H*")[0...-128]
  end

  def test_each_wrong_field_is_refused
    assert_refused(/\Aversion: 254, not 255/, package({ 1 => 254 }))
    assert_refused(/\Aversion: 256, not 255/, package({ 1 => 256 }))
    assert_refused(/\Athe hardware's number: 51, not 52/, package({ 2 => 51 }))
    assert_refused(/\Athe Bluetooth stacks: 7 bytes 00a901b601ae01, not/, package({ 3 => "\x00\xA9\x01\xB6\x01\xAE\x01".b }))
    assert_refused(/\Athe kind, an application: 2, not 0/, package({ 4 => 2 }))
    assert_refused(/\Athe size of a Bluetooth stack: 4, not 0/, package({ 5 => 4 }))
    assert_refused(/\Athe size of a loader: 4, not 0/, package({ 6 => 4 }))
    assert_refused(/\Athe application's size: 32764, not 32768/, package({ 7 => 32764 }))
    assert_refused(/\Athe application's hash: /, package({ 8 => [[1, 3], [2, "\0" * 32]] }))
    assert_refused(/\Athe mark of a trial: 1, not 0/, package({ 9 => 1 }))
    assert_refused(/\Athe check at a start: /, package({ 10 => [[1, 0], [2, ""]] }))
    assert_refused(/a field 11, which no package/, package({ 11 => 0 }))
    Banglejs2Package::FIELDS.each { |number, (name, _)| assert_refused(/\A#{name}: none, not /, package({ number => nil })) }
  end

  def test_a_field_said_twice_or_out_of_its_place_is_refused
    assert_refused(/not in their order/, package { [[1, 255], *_1] })
    assert_refused(/not in their order/, package { _1.to_a.reverse })
  end

  def test_a_signature_of_another_key_or_of_another_command_is_refused
    assert_refused(/the signature is not one of the key/, package(key: OpenSSL::PKey::EC.generate("prime256v1")))
    made = package
    other = packet(package(bytes: firmware.sub("\x5A".b, "\x5B".b)))
    swapped = packet(made)[0...-64] + other[-64..]
    assert_refused(/the signature is not one of the key/, with_files(made, "firmware.dat" => swapped))
    assert_refused(/the application's hash/, with_files(made, "firmware.dat" => other))
  end

  def test_only_one_signed_application_is_read
    made = package
    assert_refused(/not those of the manifest/, with_files(made, "loader.bin" => ""))
    assert_refused(/not those of the manifest/, with_files(made, "firmware.dat" => nil))
    assert_refused(/no manifest/, with_files(made, "manifest.json" => nil))
    assert_refused(/not JSON/, with_files(made, "manifest.json" => "{"))
    assert_refused(/not JSON|one application alone/, with_files(made, "manifest.json" => "{\"\xFF\":1}"))
    assert_refused(/one application alone/, with_files(made, "manifest.json" => '{"manifest":{"bootloader":{}}}'))
    both = { manifest: { application: Banglejs2Package::NAMES, bootloader: Banglejs2Package::NAMES } }
    assert_refused(/one application alone/, with_files(made, "manifest.json" => JSON.generate(both)))
    command = Banglejs2Package.message(Banglejs2Package.command(firmware))
    unsigned = Banglejs2Package.message([[1, [[1, 1], [2, command]]]])
    assert_refused(/not one signed command/, with_files(made, "firmware.dat" => unsigned))
  end

  # No byte of a package can be another one unseen but those of the directory that say who
  # made a file and what a host's file system knows of it, and none can be missing.
  def test_a_broken_package_is_refused
    made = package
    ends = made.bytesize
    unseen = [*0...600, *(ends - 400)...ends].select do |at|
      read(made.dup.tap { _1.setbyte(at, _1.getbyte(at) ^ 0x41) })
    rescue Banglejs2Package::Refused, StoredZip::Malformed
      false
    end
    entries = (0...ends).select { made.byteslice(_1, 4) == StoredZip::ENTRY }
    assert_equal 3, entries.size
    assert_equal entries.flat_map { |entry| [4, 5, *34..41].map { entry + _1 } }, unseen
    [0, 1, 21, 22, 23, ends / 2, ends - 23, ends - 22, ends - 1].each { |size| assert_refused(/./, made.byteslice(0, size)) }
    (0...packet(made).bytesize).each { |size| assert_refused(/./, with_files(made, "firmware.dat" => packet(made)[0, size])) }
  end

  def test_a_changed_file_of_an_archive_is_refused
    archive = StoredZip.write("one" => "xyz", "two" => "")
    assert_equal({ "one" => "xyz", "two" => "" }, StoredZip.read(archive))
    assert_raises(StoredZip::Malformed) { StoredZip.read(archive.sub("xyz", "xyy")) }
  end

  # Entries that all say one file would have a small archive read as a large one.
  def test_files_that_share_bytes_or_leave_some_out_are_refused
    archive = StoredZip.write("one" => "xyz")
    entry = archive.byteslice(archive.index(StoredZip::ENTRY)...-StoredZip::FINISH_BYTES)
    front = archive.byteslice(0, archive.index(StoredZip::ENTRY))
    finish = ->(count, before) { [StoredZip::FINISH, [0, 0, count, count, entry.bytesize * count, before, 0].pack("v4V2v")].join }
    assert_equal archive, front + entry + finish.call(1, front.bytesize)
    [front + entry * 2 + finish.call(2, front.bytesize),
     front + "gap".b + entry + finish.call(1, front.bytesize + 3)].each do |broken|
      assert_raises(StoredZip::Malformed) { StoredZip.read(broken) }
    end
  end

  def test_the_makers_firmware_leaves_room_for_the_largest_of_ours
    room = 0xF4000 - 0x26000 - Banglejs2Package::MOST
    assert_nil Banglejs2Package.judge_room("\0" * room)
    assert_raises(Banglejs2Package::Refused) { Banglejs2Package.judge_room("\0" * (room + 1)) }
  end

  def test_a_firmware_that_could_not_go_back_or_start_is_refused
    refused = lambda do |pattern, bytes|
      assert_match(pattern, assert_raises(Banglejs2Package::Refused) { Banglejs2Package.make(bytes, KEY) }.message)
    end
    refused.call(/of 32764 bytes, not of 32768 to 237568/, firmware(32 * 1024 - 4))
    refused.call(/of 237572 bytes, not of 32768 to 237568/, firmware(232 * 1024 + 4))
    [0x2003FFFC, 0x20040008, 0x20000000, 0x10000000, 0xFFFFFFFF].each { refused.call(/the stack begins at/, firmware(stack: _1)) }
    [0x26040, 0x25FFF, 0x2E001, 0x41, 0xFFFFFFFF].each { refused.call(/the entry is/, firmware(entry: _1)) }
    [32 * 1024, 232 * 1024].each { |size| assert_equal firmware(size), read(Banglejs2Package.make(firmware(size), KEY)) }
  end

  def test_a_small_firmware_is_filled_up_and_ends_with_a_word
    assert_equal ["ab".b + "\xFF".b * 32_766, 32_772], [Banglejs2Package.filled("ab".b), Banglejs2Package.filled("a".b * 32_769).bytesize]
  end

  def test_no_byte_of_the_key_is_in_a_package_or_in_a_message
    made = Banglejs2Package.make(firmware, KEY)
    secret = [KEY.private_key.to_s(16).rjust(64, "0")].pack("H*")
    refute_includes made, secret
    refute_includes made, secret.reverse
    Tempfile.create("key") do |file|
      file.write(KEY.to_pem)
      file.flush
      error = assert_raises(Banglejs2Package::Refused) { Banglejs2Package.published_key(file.path) }
      assert_equal "#{file.path}: not the key that the watch's maker publishes", error.message
    end
  end
end
