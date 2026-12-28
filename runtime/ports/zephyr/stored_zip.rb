# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require "zlib"

# A zip archive of a few files that are stored and not compressed, as a string of bytes:
# written from the files' bytes by name, the same bytes each time, and read back to them.
#
# Every number that a reader follows is checked first: the archive's end is its last
# bytes, the directory lies right before it, and the files lie before that, one right
# behind the other in the directory's order, each with a header of its own that says what
# the directory says of it. So no two files share a byte, and there is no byte that no
# file has. What else a zip archive may hold is refused.
module StoredZip
  class Malformed < StandardError; end

  FILE = "PK\x03\x04".b
  ENTRY = "PK\x01\x02".b
  FINISH = "PK\x05\x06".b
  FILE_BYTES = 30
  ENTRY_BYTES = 46
  FINISH_BYTES = 22

  # What a file's header and its entry in the directory both say, in this form: the zip
  # version that a reader needs, flags, the method, the time and the date, the CRC-32, the
  # size twice, and the lengths of the name and of the extra bytes behind it, of which
  # there are none.
  SHARED = "v5V3v2"
  VERSION = 10
  STORED = 0
  FIRST_DAY = 0x21 # 1 January 1980, the first that the form can say.

  module_function

  def write(files)
    offset = 0
    parts, entries = files.map do |name, bytes|
      said = [VERSION, 0, STORED, 0, FIRST_DAY, Zlib.crc32(bytes), bytes.bytesize, bytes.bytesize, name.bytesize, 0].pack(SHARED)
      part = [FILE, said, name.b, bytes.b].join
      entry = [ENTRY, [VERSION].pack("v"), said, [0, 0, 0, 0, offset].pack("v3V2"), name.b].join
      offset += part.bytesize
      [part, entry]
    end.transpose.map(&:join)
    [parts, entries, FINISH, [0, 0, files.size, files.size, entries.bytesize, offset, 0].pack("v4V2v")].join
  end

  # The bytes of each file by its name.
  def read(archive)
    at = archive.bytesize - FINISH_BYTES
    disk, first_disk, here, count, size, offset, comment = slice(archive, at, FINISH_BYTES, FINISH).unpack("v4V2v")
    raise Malformed, "the archive's end is not of one whole archive" unless [disk, first_disk, comment, here] == [0, 0, 0, count]
    raise Malformed, "the directory does not end where the archive's end begins" unless offset + size == at

    entry, start = offset, 0
    files = Array.new(count) do
      name, bytes, entry, start = file(archive, entry, start)
      [name, bytes]
    end
    raise Malformed, "the archive has more than its files" unless [entry, start] == [at, offset]
    raise Malformed, "two files have one name" unless files.to_h.size == count

    files.to_h
  end

  # The name and the bytes of the file that begins at start and whose entry stands at an
  # offset of the directory, and where the entry and the file behind it begin.
  def file(archive, at, start)
    entry = slice(archive, at, ENTRY_BYTES, ENTRY)
    said = entry.byteslice(2, 26)
    _version, flags, method, _time, _date, crc, size, whole, length, extra = said.unpack(SHARED)
    comment, _disk, _internal, _external, offset = entry.byteslice(28, 14).unpack("v3V2")
    raise Malformed, "a file is not simply stored" unless [flags, method, whole, extra, comment] == [0, STORED, size, 0, 0]
    raise Malformed, "a file does not begin where the one before it ends" unless offset == start

    name = slice(archive, at + ENTRY_BYTES, length)
    header = slice(archive, start, FILE_BYTES, FILE)
    unless header == said && slice(archive, start + FILE_BYTES, length) == name
      raise Malformed, "a file's own header says another thing than the directory"
    end

    first = start + FILE_BYTES + length
    bytes = slice(archive, first, size)
    raise Malformed, "a file's bytes are not those of its CRC-32" unless Zlib.crc32(bytes) == crc

    [name, bytes, at + ENTRY_BYTES + length, first + size]
  end

  # size bytes at an offset; of a record that begins with a mark, the bytes behind it.
  def slice(archive, at, size, mark = "")
    raise Malformed, "it ends too early" if at.negative? || at + size > archive.bytesize

    found = archive.byteslice(at, size).b
    raise Malformed, "a record does not begin with its mark" unless found.start_with?(mark)

    found.byteslice(mark.bytesize..)
  end
end
