# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require "rubygems/package"
require "zlib"

# A tree of files as one gzipped tar file whose bytes depend on the files alone: on
# their names, their contents and whether each can be run.  They stand in the order of
# their names, bear one time, and name no owner.
module TarFile
  BLOCK = 512
  NAME_BYTES = 100      # what a header's name field holds

  module_function

  # Writes the tree at root, whose own name stands before every name, to path.
  def write(path, root, epoch:)
    base = File.dirname(root)
    names = Dir.glob("#{File.basename(root)}/**/*", File::FNM_DOTMATCH, base:)
               .select { File.file?(File.join(base, _1)) }
    File.open(path, "wb") do |file|
      Zlib::GzipWriter.wrap(file, Zlib::BEST_COMPRESSION) do |zipped|
        zipped.mtime = epoch
        names.sort.each { |name| add(zipped, name, File.join(base, name), epoch) }
        zipped.write("\0" * (2 * BLOCK))
      end
    end
  end

  def add(zipped, name, path, epoch)
    raise Refused, "#{name} is longer than a tar file's names" if name.bytesize > NAME_BYTES

    bytes = File.binread(path)
    mode = File.executable?(path) ? 0o755 : 0o644
    zipped.write(Gem::Package::TarHeader.new(name:, prefix: "", mode:, size: bytes.bytesize, mtime: epoch,
                                             uid: 0, gid: 0, uname: "", gname: "").to_s)
    zipped.write(bytes)
    zipped.write("\0" * (-bytes.bytesize % BLOCK))
  end
end
