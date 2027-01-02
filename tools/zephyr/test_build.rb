# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require "minitest/autorun"
require "rbconfig"
require "stringio"
require "tmpdir"
require_relative "build"
require_relative "esp32s3"

# The Zephyr build's host side, on a host that has none of its inputs: it
# refuses by name and leaves nothing behind; the environment that Zephyr's
# build reads names the pinned inputs and no other; and every pin is one.
class TestZephyrBuild < Minitest::Test
  def arguments(external, out)
    ["--external", external, "--board", "some_board", "--app", "zephyr:samples/hello_world", "--out", out]
  end

  # What the set lacks here: every input's name and the fetch step's, or, on a
  # host that a vendor has no build for, that alone.
  def names_of_the_lack(set)
    [*set.all.each { _1.dir("/external") }.map(&:name), "make #{set.fetched_by} "]
  rescue ZephyrInputs::Error => e
    [e.message]
  end

  def refused_by_name(set, script, *arguments)
    Dir.mktmpdir do |root|
      run = ToolRun.run([RbConfig.ruby, File.join(__dir__, script), "--external", File.join(root, "external"),
                         "--out", File.join(root, "out/app"), *arguments], 60)
      assert_equal 1, run.status
      names_of_the_lack(set).each { assert_includes run.output, _1 }
      assert_empty Dir.children(root)
    end
  end

  def test_without_its_inputs_it_names_them_and_builds_nothing
    refused_by_name(ZephyrInputs::ARM, "build.rb", "--board", "some_board", "--app", "zephyr:samples/hello_world")
    refused_by_name(ZephyrInputs::ESP32S3, "esp32s3.rb")
  end

  # One input away: it alone is named.
  def test_one_absent_input_is_named_alone
    ZephyrInputs::SETS.each_value do |set|
      set.all.each do |away|
        Dir.mktmpdir do |external|
          (set.all - [away]).each { FileUtils.mkdir_p(_1.dir(external)) }
          assert_includes set.absent(external), " does not hold #{away.name}: run make #{set.fetched_by} "
          FileUtils.mkdir_p(away.dir(external))
          assert_nil set.absent(external)
        end
      end
    end
  rescue ZephyrInputs::Error => e
    skip e.message
  end

  def test_the_environment_names_no_input_but_the_pinned
    ENV["EXTRA_DTC_OVERLAY_FILE"] = "/other.overlay"
    ENV["CROSS_COMPILE"] = "/other/gcc-"
    ENV["SOURCE_DATE_EPOCH"] = "1"
    options = ZephyrBuild.options(arguments("/external", "/out/app"))
    arm = ZephyrBuild.environment(options)
    assert_equal ZephyrInputs::ARM.zephyr.dir("/external"), arm.fetch("ZEPHYR_BASE")
    assert_equal ZephyrInputs::ARM.toolchain.dir("/external"), arm.fetch("GNUARMEMB_TOOLCHAIN_PATH")
    refute_includes arm, "EXTRA_DTC_OVERLAY_FILE"
    refute_includes arm, "CROSS_COMPILE"
    assert_equal "0", arm.fetch("SOURCE_DATE_EPOCH")
    esp32s3 = ZephyrBuild.environment(options.with(inputs: ZephyrInputs::ESP32S3))
    assert_equal ZephyrInputs::ESP32S3.zephyr.dir("/external"), esp32s3.fetch("ZEPHYR_BASE")
    assert esp32s3.fetch("CROSS_COMPILE").start_with?(ZephyrInputs::ESP32S3.toolchain.dir("/external"))
    assert esp32s3.fetch("PATH").start_with?(ZephyrBuild::ESPTOOL)
  rescue ZephyrInputs::Error => e
    skip e.message
  ensure
    %w[EXTRA_DTC_OVERLAY_FILE CROSS_COMPILE].each { ENV.delete(_1) }
  end

  def test_libraries_without_source_are_named_by_their_pinned_files
    options = ZephyrBuild.options(arguments("/external", "/out/app"))
    named = ->(inputs) { ZephyrBuild.configuration(options.with(inputs:)).grep(/\A-DSMLMICRO_VENDOR_LIBRARIES=/) }
    assert_empty named.(ZephyrInputs::ARM)
    files = ZephyrInputs::ESP32S3.libraries.map { "#{_1.name}=/external/#{_1.name}-#{_1.sha256}/lib#{_1.name}.a" }
    assert_equal ["-DSMLMICRO_VENDOR_LIBRARIES=#{files.join(';')}"], named.(ZephyrInputs::ESP32S3)
  rescue ZephyrInputs::Error => e
    skip e.message
  end

  def test_a_directory_serves_one_configuration
    Dir.mktmpdir do |root|
      out = File.join(root, "app")
      kept = File.join(out, "CMakeCache.txt")
      ZephyrBuild.prepare(out, "one board\n")
      File.write(kept, "")
      ZephyrBuild.prepare(out, "one board\n")
      assert File.exist?(kept)
      ZephyrBuild.prepare(out, "another board\n")
      refute File.exist?(kept)
      File.write(File.join(root, "mine"), "")
      assert_raises(ZephyrBuild::Error) { ZephyrBuild.prepare(root, "one board\n") }
      assert File.exist?(File.join(root, "mine"))
    end
  end

  def absent_line(name, external)
    run = ToolRun.run([RbConfig.ruby, File.join(__dir__, "inputs.rb"), "--absent", name, external], 60)
    assert_equal 0, run.status, run.output
    run.output
  end

  # With every input in its place the fetch step takes them as done, offline,
  # and nothing is absent: the gate takes any line for a reason not to run.
  def test_the_fetch_step_takes_what_is_there
    ZephyrInputs::SETS.each do |name, set|
      Dir.mktmpdir do |external|
        set.all.each { FileUtils.mkdir_p(_1.dir(external)) }
        run = ToolRun.run([RbConfig.ruby, File.join(__dir__, "inputs.rb"), name, external], 60)
        assert_equal 0, run.status, run.output
        set.all.each { assert_includes run.output, "fetch: #{_1.name} -> " }
        assert_equal "", absent_line(name, external)
        FileUtils.rmdir(set.zephyr.dir(external))
        assert_equal "#{set.absent(external)}\n", absent_line(name, external)
      end
    end
  rescue ZephyrInputs::Error => e
    skip e.message
  end

  # On a host that a vendor has no build for, nothing is fetched and the set is
  # absent for that reason alone.
  def test_a_host_without_a_build_downloads_nothing
    Dir.mktmpdir do |external|
      nowhere = ZephyrInputs::ESP32S3.toolchain.with(builds: {})
      set = ZephyrInputs::ESP32S3.with(toolchain: nowhere)
      assert_raises(ZephyrInputs::Error) { set.fetch(external) }
      assert_empty Dir.children(external)
      assert_match(/\AEspressif's GCC 15\.2\.0 has no build for /, set.absent(external))
    end
  end

  def test_an_incomplete_command_is_refused
    assert_raises(ZephyrBuild::Error) { ZephyrBuild.options(["--board", "some_board"]) }
    assert_raises(ZephyrBuild::Error) { ZephyrBuild.options([*arguments("/external", "/out/app"), "more"]) }
    assert_equal ["-DX=y"], ZephyrBuild.options([*arguments("/external", "/out/app"), "--", "-DX=y"]).arguments
  end

  def test_every_archive_is_pinned_over_https
    tools, archives = ZephyrInputs::SETS.values.flat_map(&:all).uniq.grep_v(ZephyrInputs::Packages)
                                        .partition { _1.is_a?(ZephyrInputs::HostTool) }
    archives += tools.flat_map { |tool| tool.builds.keys.map { tool.on(_1) } }
    archives.each do |archive|
      assert_match(/\A\h{64}\z/, archive.sha256)
      assert archive.url.start_with?("https://")
    end
    assert_equal archives.size, archives.map(&:sha256).uniq.size
    assert_equal archives.size, archives.map(&:url).uniq.size
  end

  def test_a_host_without_a_toolchain_is_refused
    ZephyrInputs::SETS.each_value do |set|
      assert_raises(ZephyrInputs::Error) { set.toolchain.on(%w[Plan9 mips]) }
    end
  end

  # A machine that says the line, one that ends without it and one that goes on
  # without it are told apart, and the log has what came.
  def test_the_greeting_is_a_whole_line_within_the_deadline
    heard = lambda do |script, seconds|
      machine = Machine.new([RbConfig.ruby, "-e", "$stdout.sync = true; #{script}"])
      log = StringIO.new
      [ZephyrEsp32s3.await(machine, "hello", seconds, log), log.string]
    ensure
      machine.close
    end
    assert_equal [:said, "x\r\nhello\r\n"], heard.call('print "x\r\nhel"; sleep 0.2; print "lo\r\n"; sleep', 30)
    assert_equal [:ended, "hello you\n"], heard.call('puts "hello you"', 30)
    assert_equal :late, heard.call("sleep", 0.2).first
  end

  # The whole output reaches the log, past what the tool's run keeps.
  def test_a_step_that_fails_ends_with_its_log
    Dir.mktmpdir do |root|
      File.open(File.join(root, "app.log"), "wb") do |log|
        script = 'print "x" * 100_000, "\nthe \e]reason\n"; exit 3'
        error = assert_raises(ZephyrBuild::Error) { ZephyrBuild.step([RbConfig.ruby, "-e", script], 60, nil, log) }
        assert_includes error.message, "exit 3"
        assert_includes error.message, "the \\x1B]reason"
      end
      assert_operator File.size(File.join(root, "app.log")), :>, 100_000
    end
  end
end
