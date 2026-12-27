# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require "fileutils"
require "minitest/autorun"
require "tmpdir"
require_relative "archives"

# The size report over ports and builds of its own, with a stand-in of llvm-size
# that prints the file it is given.
class TestArchives < Minitest::Test
  SIZES = <<~TEXT
       text	   data	    bss	    dec	    hex	filename
        300	      0	      0	    300	    12c	engine.c.obj (ex lib.a)
       1000	      8	      0	   1008	    3f0	interp.c.obj (ex lib.a)
  TEXT

  def setup
    @dir = Dir.mktmpdir
    %w[small family/large].each { write("ports/#{_1}/toolchain.cmake", "") }
    write("ports/core/float_helpers.txt", "# a comment\n__adddf3\tqualified\n__subdf3\tqualified\n")
    @size = write("size", "#!/bin/sh\ncat \"$1\"\n")
    File.chmod(0o755, @size)
  end

  def teardown = FileUtils.remove_entry(@dir)

  def write(name, text)
    path = File.join(@dir, name)
    FileUtils.mkdir_p(File.dirname(path))
    File.write(path, text)
    path
  end

  def report(update: ->(_build, _files) {})
    ArchiveSizes.report(File.join(@dir, "builds"), @size, root: File.join(@dir, "ports"), update:)
  end

  def built(sizes)
    write("builds/small/runtime_archives.txt", "goto #{write('lib.a', sizes)}\n")
    write("builds/small/float_helpers_list.txt", "#{File.join(@dir, 'ports/core/float_helpers.txt')}\n")
  end

  def test_an_archive_beside_a_port_that_is_not_configured
    built(SIZES)
    assert_equal [%w[large not configured], %w[small goto 1308 1008 2]], report[1..2].map(&:split)
  end

  # The figures are those of the archives as the update leaves them.
  def test_every_listed_archive_is_brought_up_to_date_first
    lib = File.join(@dir, "builds/small/lib.a")
    write("builds/small/runtime_archives.txt", "switch #{lib}\ngoto #{lib}\n")
    asked = nil
    update = lambda do |build, files|
      asked = [build, files]
      write("builds/small/lib.a", SIZES)
    end
    assert_equal %w[1308 1308], report(update:)[2..3].map { _1.split[2] }
    assert_equal [File.join(@dir, "builds/small"), %w[lib.a lib.a]], asked
  end

  def test_archives_that_do_not_build_end_the_report
    built(SIZES)
    assert_match(/do not build/, assert_raises(ArchiveSizes::Error) { report(update: ArchiveSizes.method(:make)) }.message)
  end

  def test_a_line_in_another_layout_is_refused
    built("#{SIZES}noise\n")
    assert_match(/unrecognized line/, assert_raises(ArchiveSizes::Error) { report }.message)
  end

  def test_an_archive_without_the_interpreter_is_refused
    built(SIZES.lines.first(2).join)
    assert_match(/no interpreter/, assert_raises(ArchiveSizes::Error) { report }.message)
  end
end
