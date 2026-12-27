#!/usr/bin/env ruby
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require "fileutils"
require "minitest/autorun"
require "tmpdir"
require_relative "archive"

# What an archive is made of, and what its findings catch, each by a seed.  Nothing
# here needs a build or a macOS.
class TestArchive < Minitest::Test
  def setup
    @work = Dir.mktmpdir
    @tree = File.join(@work, "tree")
  end

  def teardown = FileUtils.remove_entry(@work)

  def put(name, text, mode = 0o644)
    path = File.join(@tree, name)
    FileUtils.mkdir_p(File.dirname(path))
    File.binwrite(path, text)
    File.chmod(mode, path)
  end

  def packed(name)
    path = File.join(@work, name)
    TarFile.write(path, @tree, epoch: 1_000_000)
    path
  end

  def test_the_bytes_depend_on_the_files_alone
    put("b/run", "x" * 700, 0o755)
    put("a.txt", "")
    first = packed("1")
    FileUtils.remove_entry(@tree)
    put("a.txt", "", 0o664)
    put("b/run", "x" * 700, 0o700)
    File.utime(0, 0, File.join(@tree, "a.txt"))
    assert_equal File.binread(first), File.binread(packed("2"))

    entries = Zlib::GzipReader.open(first) do |zipped|
      Gem::Package::TarReader.new(StringIO.new(zipped.read)).map do |entry|
        [entry.full_name, *entry.header.then { [_1.mode, _1.mtime, _1.uname] }, entry.read.to_s.size]
      end
    end
    assert_equal [["tree/a.txt", 0o644, 1_000_000, "", 0], ["tree/b/run", 0o755, 1_000_000, "", 700]], entries
  end

  def test_a_name_too_long_for_the_format_is_refused
    put("n" * 100, "")
    assert_raises(Refused) { packed("1") }
  end

  def test_traces_of_the_machine
    marks = ["/build/here", /(?<![A-Za-z0-9])ada(?![A-Za-z0-9@])/n]
    put("clean", "\xff\x00/build/there Canada ada@example.com adapt".b)
    assert_empty Findings.traces(@tree, marks)

    put("bin/program", "\x00\x01/build/here/x.c\x00".b)
    put("page.md", "by ada, 2026")
    assert_equal ["bin/program names this machine or its user: /build/here/x.c",
                  "page.md names this machine or its user: by ada, 2026"],
                 Findings.traces(@tree, marks)
  end

  def test_what_marks_this_machine
    build = File.join(@work, "build")
    Dir.mkdir(build)
    options = { commit: "c", machine: "m", build:, toolchain: @work, ocaml: @work }
    marks = Archive.new(options).marks
    paths = ["#{build}/kinds-c/generated.h", "#{File.realpath(build)}/x", "/Users/somebody/x", Dir.home,
             "#{Etc.getpwuid.name}'s", Socket.gethostname, "/var/folders/ab/x"]
    paths.each_with_index { |path, i| put(i.to_s, "a #{path}\n") }
    assert_equal paths.each_index.map(&:to_s), Findings.traces(@tree, marks).map { _1[/\A\d+/] }.uniq
  end

  def test_a_trace_across_two_blocks_of_a_firmware_file
    text = ("." * 250) + "/build/here/x.c" + ("." * 247)
    put("a.uf2", [text[0, 256], text[256, 256]].map { ("\0" * 32) + _1 + ("\0" * 224) }.join)
    assert_equal 1, Findings.traces(@tree, ["/build/here"]).size
  end

  def test_a_package_without_a_notice
    description = "(default\n ((library\n   ((names (kind))\n    (external_deps ((otoml required)))\n    " \
                  "(internal_deps ())))\n  (library\n   ((names (tests))\n    (external_deps ((qcheck required)))\n" \
                  "    (internal_deps ((kind required)))))\n  (executables\n   ((names (smlmc other))\n    " \
                  "(external_deps ((unix required)))\n    (internal_deps\n     ((kind required)))))))\n"
    assert_empty Findings.packages(description, "smlmc", %w[unix otoml])
    assert_match(/linked with otoml/, Findings.packages(description, "smlmc", %w[unix]).fetch(0))
    assert_equal 1, Findings.packages(description, "smlm", []).size
  end

  def test_links_that_lead_nowhere
    put("docs/a.md", "[b](b.md#part) [c](../c.txt) [site](https://example.com) [self](#part) [d](../lib)")
    put("docs/b.md", "")
    put("c.txt", "")
    put("lib/x", "")
    assert_empty Findings.links(@tree)

    put("docs/b.md", "[out](../../outside.md) [gone](gone.md) [A](A.md)\n[z]: z.md\n<img src=\"p.png\">")
    File.write(File.join(@work, "outside.md"), "")
    found = Findings.links(@tree).map { _1[/links to (\S+),/, 1] }
    assert_equal ["../../outside.md", "gone.md", "A.md", "z.md", "p.png"], found
  end

  def test_libraries_from_elsewhere
    answer = "/x/picotool:\n\t@rpath/libusb-1.0.0.dylib (compatibility version 7.0.0, current version 7.0.0)\n" \
             "\t/usr/local/opt/a b/libz.dylib (compatibility version 1.0.0, current version 1.0.0)\n" \
             "\t/usr/lib/libSystem.B.dylib (compatibility version 1.0.0, current version 1356.0.0)\n"
    usb, other, system = Findings.loaded(answer)
    assert_equal "/usr/local/opt/a b/libz.dylib", other
    assert Findings.from_system?(system)
    refute Findings.from_system?(other)
    refute Findings.beside?(@tree, usb)
    put("lib/libusb-1.0.0.dylib", "")
    assert Findings.beside?(@tree, usb)
    refute Findings.beside?(@tree, "@rpath/../../x")
  end

  def test_a_program_for_a_later_system
    answer = "Load command 9\n      cmd LC_BUILD_VERSION\n platform 1\n    minos 9.0\n      sdk 26.5\n    minos 26.0\n"
    late, none, fits = [["11.0", answer], ["26.0", ""], ["26.0", answer]].map do |system, said|
      Findings.late("x", Findings.built_for(said), system:)
    end
    assert_equal ["x was built for macOS 26.0, and the archive is for 11.0"], late
    assert_equal ["x does not say which macOS it was built for"], none
    assert_empty fits
  end

  def test_notices
    text = Notices.text(Archive::ROOT, Archive::PARTS)
    ["Stanislav Sedov", "Sun Microsystems", "Ulf Adams", "libusb\n  in:      lib/", "otoml\n"].each { assert_includes text, _1 }

    put("LICENSE", "")
    put("basis/a.sml", "(* Copyright somebody *)")
    assert_raises(Refused) { Notices.text(@tree, []) }
  end
end
