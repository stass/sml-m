#!/usr/bin/env ruby
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require "fileutils"
require "minitest/autorun"
require "tmpdir"
require_relative "archive"
require_relative "device_rule"

# What an archive is made of, and what its findings catch, each by a seed.  Nothing
# here needs a build of ours, and one test alone needs macOS.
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
    options = { commit: "c", machine: "m", build:, toolchain: @work, opam: @work }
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

  def test_a_trace_across_two_lines_of_a_hex_file
    lines = "xx/build/here/y".scan(/.{1,8}/).map { |part| format(":%02X000000%s00\n", part.size, part.unpack1("H*")) }
    put("a.hex", ":020000040800F2\n#{lines.join}:00000001FF\n")
    assert_equal 1, Findings.traces(@tree, ["/build/here"]).size
    put("a.hex", lines.first)
    assert_empty Findings.traces(@tree, ["/build/here"])
  end

  def test_the_day_of_a_build
    put("firmware/a.bin", "\xFFcompile time Jan  1 1970 00:00:00\x00".b)
    put("docs/a.md", "Dec 31 2026")
    assert_empty Findings.dated(@tree)
    put("firmware/a.bin", "\xFFcompile time Dec 31 2026 03:33:03\x00".b)
    assert_equal ["firmware/a.bin has a day in it, as of its build: Dec 31 2026"], Findings.dated(@tree)
  end

  # As dune describes a directory: smlmc is linked with a part of ours, that with otoml, and
  # otoml with menhirLib.
  WORKSPACE = <<~DUNE
    ((root /work)
     (executables ((names (smlmc other)) (requires (a1 b1))))
     (executables ((names (tests)) (requires (e1))))
     (library ((name kind) (uid a1) (local true) (requires (c1)) (source_dir "/work/a b")))
     (library ((name unix) (uid b1) (local false) (requires ()) (source_dir /ocaml/lib/ocaml/unix)))
     (library ((name otoml) (uid c1) (local false) (requires (d1)) (source_dir WORK/lib/otoml)))
     (library ((name menhirLib) (uid d1) (local false) (requires ()) (source_dir WORK/lib/menhirLib)))
     (library ((name qcheck) (uid e1) (local false) (requires ()) (source_dir WORK/lib/qcheck))))
  DUNE

  def test_a_package_without_a_notice
    packages = Packages.new(WORKSPACE.gsub("WORK", @tree), "smlmc", File.join(@tree, "system/lib/ocaml"))
    assert_equal %w[menhirLib ocaml otoml unix], packages.names.sort
    assert_empty Findings.unnoticed("smlmc", packages.names, Parts::ALL)
    without = Parts::ALL.reject { _1.id == "menhirLib" }
    assert_equal ["smlmc is linked with menhirLib, which has no notice here"], Findings.unnoticed("smlmc", packages.names, without)
    assert_raises(Refused) { Packages.new(WORKSPACE, "smlm", "") }
  end

  def test_the_license_of_a_package_is_the_installed_one
    put("doc/otoml/LICENSE", "of 2.0.0, by J\u00E9r\u00F4me")
    put("system/share/doc/ocaml/LICENSE", "of 5.5.2")
    packages = Packages.new(WORKSPACE.gsub("WORK", @tree), "smlmc", File.join(@tree, "system/lib/ocaml"))
    places = Places.new(@work, packages)
    otoml, ocaml, menhir = %w[otoml ocaml menhirLib].map { |id| Parts::ALL.find { _1.id == id } }
    assert_match(%r{^otoml/LICENSE$.*^of 2.0.0, by J\u00E9r\u00F4me$}m, places.terms(otoml))
    assert_match(/^of 5.5.2$/, places.terms(ocaml))
    assert_match(/without its license/, assert_raises(Refused) { places.terms(menhir) }.message)
  end

  def test_links_that_lead_nowhere
    put("docs/a.md", "\u00e9 [b](b.md#part) [c](../c.txt) [site](https://example.com) [self](#part) [d](../lib)")
    put("docs/b.md", "")
    put("c.txt", "")
    put("lib/x", "")
    assert_empty Findings.links(@tree)

    put("docs/b.md", "[out](../../outside.md) [gone](gone.md) [A](A.md)\n[z]: z.md\n<img src=\"p.png\">")
    File.write(File.join(@work, "outside.md"), "")
    found = Findings.links(@tree).map { _1[/links to (\S+),/, 1] }
    assert_equal ["../../outside.md", "gone.md", "A.md", "z.md", "p.png"], found
  end

  def test_a_firmware_file_that_only_a_page_has
    put("docs/a.md", "Drag `smlmicro-0.1-pico.uf2`, or firmware/smlmicro-0.1-dev-microbit.hex, or `smlmicro-0.1-dev-t-deck.bin`.")
    put("firmware/smlmicro-0.1-dev-microbit.hex", "")
    assert_equal %w[smlmicro-0.1-pico.uf2 smlmicro-0.1-dev-t-deck.bin].map { "docs/a.md names #{_1}, which is not in firmware/" },
                 Findings.firmware_named(@tree)
  end

  def test_a_firmware_file_that_the_list_of_trials_lacks
    put("docs/tried.md", "| Pico | `smlmicro-0.1-dev-pico.uf2` | not tried | |\n")
    put("firmware/SHA256SUMS", "")
    put("firmware/smlmicro-0.1-dev-pico.uf2", "")
    assert_empty Findings.unlisted(@tree, "docs/tried.md")

    put("firmware/smlmicro-0.1-dev-pico2.uf2", "")
    assert_equal ["firmware/smlmicro-0.1-dev-pico2.uf2 has no entry in docs/tried.md"], Findings.unlisted(@tree, "docs/tried.md")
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

  # The map of a program bin/smlmc.exe that has lines for its objects.
  def map_of(*lines)
    path = File.join(@work, "map")
    File.write(path, "# Path: bin/smlmc.exe\n# Arch: x86_64\n# Object files:\n" \
                     "#{lines.each_with_index.map { |line, i| format("[%3d] %s\n", i, line) }.join}# Sections:\n[  0] \xff\n")
    MacMap.new(path)
  end

  def test_what_a_program_of_macos_was_linked_from
    map = map_of("linker synthesized", "/tmp/camlstartup4f2a.o", "lib/a b.a(x.o)", "lib/a b.a[2](y (1).o)", "../main.o",
                 "/SDKs/usr/lib/libSystem.tbd", "@rpath/libusb-1.0.0.dylib")
    assert_equal({ "/build/default/lib/a b.a" => ["x.o", "y (1).o"], "/build/main.o" => [] },
                 map.linked("/build/default/bin/smlmc.exe"))
    assert_raises(Refused) { map.linked("/build/default/bin/other.exe") }
    File.write(File.join(@work, "map"), "something else\n")
    assert_raises(Refused) { MacMap.new(File.join(@work, "map")) }
  end

  def test_what_each_object_of_a_library_was_built_for
    answer = "Archive : lib/a.a\nlib/a.a(x.o):\n    minos 14.0\nlib/a.a(old.o):\n      cmd LC_VERSION_MIN_MACOSX\n" \
             "  cmdsize 16\n  version 10.9\n      sdk 26.5\nlib/a.a(x.o):\n    minos 26.0\nlib/a.a(z.o):\n    minos 27.0\n"
    assert_equal({ "lib/a.a(x.o)" => %w[14.0 26.0], "lib/a.a(old.o)" => %w[10.9], "lib/a.a(none.o)" => [] },
                 Findings.built_by_member(answer, "lib/a.a", %w[x.o old.o none.o]))
  end

  # A program that states macOS 14 and has an object for macOS 15, in a library behind one
  # for 14.  Only macOS has the tools for it.
  def test_an_object_for_a_later_system
    skip "needs macOS" unless RUBY_PLATFORM.include?("darwin")

    put("main.c", "int later(void);\nint main(void) { return later(); }\n")
    put("later.c", "int later(void) { return 0; }\n")
    build = lambda do |system, *command|
      assert Kernel.system({ "MACOSX_DEPLOYMENT_TARGET" => system }, *command, chdir: @tree, err: File::NULL, out: File::NULL)
    end
    found = %w[14.0 15.0].map do |system|
      FileUtils.rm_f(File.join(@tree, "liblater.a"))
      build.call(system, "cc", "-c", "later.c")
      build.call(system, "ar", "rcs", "liblater.a", "later.o")
      build.call("14.0", "cc", "-c", "main.c")
      build.call("14.0", "cc", "main.o", "liblater.a", "-Wl,-map,map", "-o", "program")
      assert_empty Findings.program(@tree, "program", system: "14.0")
      Findings.objects("bin/program", MacMap.new(File.join(@tree, "map")).linked(File.join(@tree, "program")), system: "14.0")
    end
    assert_equal [[], ["#{@tree}/liblater.a(later.o), a part of bin/program, was built for macOS 15.0, " \
                       "and the archive is for 14.0"]], found
  end

  def test_notices
    text = Notices.text("What\n", Archive::ROOT, Parts::ALL.to_h { [_1, _1.where + %w[firmware/x]] }, &:file)
    ["Stanislav Sedov", "Sun Microsystems", "Ulf Adams", "Frederic Cambus", "libusb\n  in:      lib/", "MIT, in licenses/otoml.txt\n"].each { assert_includes text, _1 }

    put("LICENSE", "")
    put("basis/a.sml", "(* Copyright somebody *)")
    assert_raises(Refused) { Notices.text("", @tree, {}, &:file) }
  end

  def test_a_library_without_its_source
    put("libraries/servo/servo.sml", "")
    assert_empty Findings.sourceless(@tree, %w[servo])
    assert_equal ["libraries/spleen/spleen.sml is not in the archive"], Findings.sourceless(@tree, %w[spleen servo])
  end

  def test_the_notice_of_a_library
    put("LICENSE", "")
    put("libraries/spleen/spleen.sml", Gen::Fonts.source(File.join(Archive::ROOT, "libraries/spleen")))
    text = Notices.text("", @tree, {}, &:file)
    assert_match(/^Part of the library spleen, .*\n\nCopyright \(c\) 2018-2026, Frederic Cambus\n/, text)
    assert_includes text, "SUCH DAMAGE."

    put("libraries/a/a.sml", "(* Copyright somebody *)")
    assert_raises(Refused) { Notices.text("", @tree, {}, &:file) }
  end

  GNU = <<~MAP
    Archive member included to satisfy reference by file (symbol)

    lib/libz.a(unused.c.obj)      (--whole-archive)

    Linker script and memory map

    LOAD lib/libz.a
    text            0x00001000       0x60
     *(.text)
     .text.a_long_name_that_takes_a_line
                    0x00001000       0x20 lib/libz.a(used.c.obj)
                    0x00001000                a_long_name_that_takes_a_line
     .text.none     0x00001020        0x0 lib/libz.a(empty.c.obj)
     .text          0x00001020       0x40 /tools/lib/libgcc.a(_divdi3.o)
     *fill*         0x00001060        0x4

    .debug_info     0x00000000       0x99
     .debug_info    0x00000000       0x99 lib/libz.a(debug_only.c.obj)
  MAP
  LLD = <<~MAP
         VMA      LMA     Size Align Out     In      Symbol
    10000000 10000000       60     4 .text
    10000000 10000000       20     4         lib/libz.a(used.c.obj):(.text.one)
    10000000 10000000       20     1                 one
    10000020 10000020        0     4         lib/libz.a(empty.c.obj):(.text)
    10000020 10000020       10     4         main.c.obj:(.text.main)
    10000030 10000030        4     1         <internal>:(.bss)
           0        0       99     1 .debug_info
           0        0       99     1         lib/libz.a(debug_only.c.obj):(.debug_info)
  MAP

  WASM = <<~MAP
        Addr      Off     Size Out     In      Symbol
           -        8      17c TYPE
           0        0        0         __stack_pointer
           -      542    3a1fc CODE
           -      544       48         ports/page/memory.c.obj:(memcmp)
           -      544       48                 memcmp
       10044    3a78c     228e         <internal>:(.rodata)
       168c0    3a73e       10 .bss
       168c0        0       10         ports/page/libz.a(used.c.obj):(.bss.said)
       168d0        0        0         ports/page/libz.a(empty.c.obj):(.bss.none)
           -    4100f       97 CUSTOM(target_features)
  MAP

  def test_what_a_map_says_that_a_firmware_has
    assert_equal ["ports/page/memory.c.obj", "ports/page/libz.a(used.c.obj)"], Linked.objects(WASM)
    assert_equal ["lib/libz.a(used.c.obj)", "/tools/lib/libgcc.a(_divdi3.o)"], Linked.objects(GNU)
    assert_equal ["lib/libz.a(used.c.obj)", "main.c.obj"], Linked.objects(LLD)
    assert_raises(Refused) { Linked.objects("something else\n") }
  end

  # A firmware built by ninja in @work/build of one source of each of the pinned directories,
  # with its map.
  def firmware(sources)
    build = File.join(@work, "build")
    objects = sources.map { |path, text| put("../external/#{path}", text) && "#{File.basename(path)}.obj" }
    rules = "rule cc\n  command = echo '$out: $in' > $out.d && cp $in $out\n  depfile = $out.d\n  deps = gcc\n" \
            "rule ar\n  command = cat $in > $out\n"
    steps = sources.keys.zip(objects).map { |path, object| "build #{object}: cc ../external/#{path}\n" }
    FileUtils.mkdir_p(build)
    File.write(File.join(build, "build.ninja"), "#{rules}#{steps.join}build libz.a: ar #{objects.join(' ')}\n")
    assert system("ninja", "-C", build, out: File::NULL)
    rows = objects.map { " .text  0x00001000  0x20 libz.a(#{_1})\n" }
    File.write(File.join(build, "map"), "Linker script and memory map\ntext  0x0  0x20\n#{rows.join}")
    File.join(build, "map")
  end

  def parts_of(map, granted: nil)
    places = { File.join(@work, "external/zephyr") => "zephyr", File.join(@work, "external/ours") => "ours",
               File.join(@work, "build") => "built" }
    places.each_key { FileUtils.mkdir_p(_1) }
    zephyr = Parts::ALL.find { _1.id == "zephyr" }
    [FirmwareParts.new({ "a.hex" => Linked.new(map) }, places, [granted ? zephyr.with(grants: granted) : zephyr]), zephyr]
  end

  APACHE = "/*\n * Copyright (c) 2020 Ada\n *\n * SPDX-License-Identifier: Apache-2.0\n */\n"
  GRANT = "Redistribution and use in source and binary forms"
  BESIDE = "// Copyright (c) 2021 Grace\n// #{GRANT} is as you like.\nint x;\n"
  OURS = "/* Copyright (c) 2026 Stanislav Sedov\n * SPDX-License-Identifier: BSD-2-Clause */\n"

  def test_the_notices_of_what_a_firmware_is_linked_from
    found, zephyr = parts_of(firmware("zephyr/a.c" => APACHE, "zephyr/b.c" => BESIDE, "ours/c.c" => OURS))
    assert_empty found.findings
    assert_equal ["a.hex"], found.firmwares(zephyr)
    assert_equal ["Apache-2.0"], found.names
    assert_match(/Files under Apache-2.0.*Copyright \(c\) 2020 Ada\n.*2021 Grace\nRedistribution and use .* as you like/m, found.notices(zephyr))
  end

  def test_a_source_that_no_part_has
    found, = parts_of(firmware("zephyr/a.c" => APACHE, "elsewhere/b.c" => APACHE))
    assert_match(%r{\Aa.hex is made from \S+/elsewhere/b.c, which has no notice here}, found.findings.fetch(0))
    assert_equal 1, found.findings.size
  end

  def test_a_library_that_no_part_has
    map = firmware("zephyr/a.c" => APACHE)
    File.write(map, "#{File.read(map)} .text  0x00001000  0x20 #{@work}/tools/lib/libgcc.a(_divdi3.o)\n")
    found, = parts_of(map)
    assert_equal ["a.hex is made from #{@work}/tools/lib/libgcc.a, which has no notice here"], found.findings
  end

  def test_a_license_that_no_firmware_may_have
    found, = parts_of(firmware("zephyr/a.c" => APACHE.sub("Apache-2.0", "GPL-2.0-only"),
                               "zephyr/b.c" => APACHE.sub("Apache-2.0", "GPL-2.0-only OR MIT"),
                               "zephyr/c.c" => APACHE.sub("Apache-2.0", "Apache-2.0 WITH LLVM-exception")))
    assert_equal ["a file of Zephyr is under GPL-2.0-only, which no firmware may have"], found.findings
    assert_equal %w[Apache-2.0 MIT], found.names
  end

  def test_a_license_in_words_that_are_not_known
    gpl = "/* Copyright (C) 2020 Ada\n * under the terms of the GNU General Public License version 2 */\n"
    found, = parts_of(firmware("zephyr/a.c" => gpl, "zephyr/b.c" => "/* Copyright 2020 Grace */\n"))
    assert_match(/\Aa file of Zephyr has terms that are not known here: .*GNU General/, found.findings.fetch(0))
    assert_equal 1, found.findings.size
    found, = parts_of(firmware("zephyr/a.c" => gpl), granted: "General Public License version 2")
    assert_empty found.findings
    ["Under the terms\n * of the CDDL.", "Licensed\n * under the GPL.", "License: GPL-3.0"].each do |terms|
      found, = parts_of(firmware("zephyr/a.c" => "/* #{terms} */\n"))
      assert_equal 1, found.findings.size, terms
    end
    others = ["For non-commercial use only.", "#{GRANT} if all advertising materials say so."]
    others.each do |terms|
      found, = parts_of(firmware("zephyr/a.c" => "/* Copyright 2020 Ada. #{terms} */\n"))
      assert_equal 1, found.findings.size, terms
    end
  end

  def test_what_a_notice_says_of_its_holders
    held = ["Copyright (c) 1991, 1993\n * The Regents of the University\n *\n * Permission is hereby", "(c) 2011 Ada", "copyright 2012 by Grace"]
    held.each_with_index { |text, i| put("#{i}.h", "/* #{text}\n * SPDX-License-Identifier: MIT */\n") }
    notices = SourceNotices.new(held.each_index.map { File.join(@tree, "#{_1}.h") })
    assert_equal ["(c) 2011 Ada", "Copyright (c) 1991, 1993 The Regents of the University", "copyright 2012 by Grace"], notices.holders("MIT")
  end

  # A firmware with a file that its build made, which stands for what that was made from.
  def test_a_file_that_the_build_made_of_a_source
    map = firmware("zephyr/a.c" => APACHE, "elsewhere/b.S" => BESIDE)
    build = File.dirname(map)
    File.write(File.join(build, "c.c"), "")
    File.open(File.join(build, "build.ninja"), "a") do |file|
      file.write("build made.bin: ar b.S.obj\nrule embeds\n  command = echo '$out: c.c made.bin' > $out.d && cp $in $out\n" \
                 "  depfile = $out.d\n  deps = gcc\nbuild c.obj: embeds c.c | made.bin\n")
    end
    assert system("ninja", "-C", build, out: File::NULL)
    File.write(map, File.read(map).sub("libz.a(b.S.obj)", "c.obj"))
    found, = parts_of(map)
    assert_equal %w[built/c.c elsewhere/b.S], found.findings.map { _1[%r{from (\S+),}, 1].delete_prefix("#{@work}/external/") }.sort
  end

  def test_the_notice_of_another_in_a_source_of_ours
    found, = parts_of(firmware("ours/a.c" => OURS, "ours/b.c" => BESIDE))
    assert_equal ["a source of ours in a firmware has the notice of another: Copyright (c) 2021 Grace"], found.findings
  end

  def test_an_object_that_no_build_accounts_for
    map = firmware("zephyr/a.c" => APACHE)
    File.write(map, File.read(map).sub("a.c.obj", "other.c.obj"))
    assert_raises(Refused) { Linked.new(map) }
  end

  def test_the_linux_device_rule
    tables = %w[usb_devices.h serial_ports.c].map { File.read(File.join(DeviceRule::TABLES, _1)) }
    lines = DeviceRule.text(*tables).lines
    assert_equal 4, lines.grep(/\ASUBSYSTEM=="usb".*TAG\+="uaccess"$/).size
    assert_equal tables.last.scan(".vendor = 0x").size + 2, lines.grep(/\ASUBSYSTEM=="tty".*ID_MM_DEVICE_IGNORE/).size
    assert_equal 1, lines.grep(/"0d28".*"0204"/).size
    assert_raises(Refused) { DeviceRule.text(tables.first, "") }
    assert_raises(Refused) { DeviceRule.text("", tables.last) }
  end
end
