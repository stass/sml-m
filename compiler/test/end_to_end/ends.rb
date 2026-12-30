#!/usr/bin/env ruby
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# ends.rb BIN WORK
#
# How a run of smlm ends and what it says, with the smlmc and the smlm of BIN: with
# success only where every process ended well, and never while one of them waits.
#
# Run by `make check-end-to-end`.  Prints a line for each failure and exits 1 if
# there was any.

require "fileutils"
require "open3"

class Ends
  # The exit status of smlm where a process ended by a fault.
  FAILED = 123
  # How long smlm may take to say or to do what is expected of it, in seconds.
  DEADLINE = 30
  # How long smlm must go on where it is not to end, in seconds.
  STAYS = 0.3
  # The last line about a program that waits for ever, and what the lines before it say.
  GOES_ON = "The program goes on until you stop it, for example with Ctrl-C.\n"
  WAITS = "waits here, and nobody can send it a message any more"
  FAULT = "stopped: it divided by zero (DivideByZero).\n"
  FAULTED_SAYS = "faulted.sml:4: the process 1 #{FAULT}"

  # serve waits for messages, and which of the mains below runs decides whether one comes.
  SERVE = <<~SML
    datatype msg = Go of int
    fun serve ((), inbox) =
      case Process.receive inbox of
        Go n => serve (ignore (100 div n), inbox)
  SML
  SERVE_AT = 3

  # Run is what became of an smlm: its Process::Status, what it said, and whether it
  # went on until it was stopped.
  Run = Data.define(:status, :said, :stayed)

  attr_reader :failures

  def initialize(bin, work)
    @bin = bin
    @work = work
    @failures = 0
    FileUtils.rm_rf(work)
    FileUtils.mkdir_p(work)
  end

  def every_process_returned
    @returned = built("returned", <<~SML)
      datatype msg = Go of int
      fun serve ((), inbox) = case Process.receive inbox of Go _ => ()
      fun main ({}, _) =
        case Process.spawn (serve, ()) of
          Ok server => ignore (Process.send (server, Go 1))
        | Err _ => ()
    SML
    ends("returned", [@returned], 0, "")
  end

  def a_fault
    @faulted = built("faulted", SERVE + <<~SML)
      fun main ({}, _ : msg Process.mailbox) =
        case Process.spawn (serve, ()) of
          Ok server => ignore (Process.send (server, Go 0))
        | Err _ => ()
    SML
    ends("faulted", [@faulted], FAILED, FAULTED_SAYS)
  end

  # A process that waits for its timer is not done, and nothing is said of it.
  def a_timer_comes
    ends("timer", [built("timer", <<~SML)], 0, "")
      fun serve ((), _ : int Process.mailbox) = ()
      fun main ({}, _ : int Process.mailbox) = Process.sleep (Time.fromMilliseconds 400)
    SML
  end

  # The fault of another program tells that this one runs.
  def a_timer_comes_again
    @ticks = built("ticks", <<~SML)
      datatype msg = Go of int
      fun serve ((), _ : msg Process.mailbox) = ()
      fun ticks inbox = case Process.receive inbox of Go _ => ticks inbox
      fun main ({}, inbox) =
        (ignore (Process.sendEvery (inbox, Time.fromMilliseconds 5, Go 1)); ticks inbox)
    SML
    stays("ticks", [@faulted, @ticks], "TERM", FAULT, FAULTED_SAYS)
  end

  # The process that started the other has returned, so nobody sends to it any more.
  def a_message_that_nobody_sends
    @waiting = built("waiting", SERVE + main_with("ignore (Process.send (server, Go 1))"))
    said = "waiting.sml:#{SERVE_AT}: the process 1 #{WAITS}.\n#{GOES_ON}"
    %w[INT TERM].each { stays("waiting, #{_1}", [@waiting], _1, GOES_ON, said) }
    stays("waiting beside one that returned", [@returned, @waiting], "INT", GOES_ON, said)
  end

  # What waits for the one that failed is told of beside the fault, and no status is success.
  def a_fault_that_another_waits_for
    stays("abandoned", [built("abandoned", SERVE + <<~SML)], "INT", GOES_ON, <<~SAID)
      fun main ({}, inbox) =
        (case Process.spawn (serve, ()) of
           Ok server => ignore (Process.send (server, Go 0))
         | Err _ => ();
         case Process.receive inbox of
           Go _ => ())
    SML
      abandoned.sml:4: the process 1 #{FAULT.chomp}
      abandoned.sml:9: the process 0 #{WAITS}.
      #{GOES_ON.chomp}
    SAID
  end

  # A program that the engine stopped is told of also where another goes on.  The sleep
  # puts each fault into a run of its own.
  def a_stopped_program_beside_another
    broken = built("broken", <<~SML, of_main: "on_fault = \"restart\"\nrestart_limit = 1\nrestart_window_ms = 600000")
      fun half (n : int) : int = 60 div n
      fun serve ((), _ : int Process.mailbox) = ()
      fun main ({}, _ : int Process.mailbox) =
        (Process.sleep (Time.fromMilliseconds 10); ignore (half 0))
    SML
    fault = "broken.sml:1: the process 0 #{FAULT.chomp}"
    limit = "ended more often than its restart_limit allows\n"
    stopped = "#{fault} It starts again.\n#{fault}\nsmlm: broken.img: stopped: a process that starts again #{limit}"
    stays("stopped beside one that waits", [broken, @waiting], "INT", GOES_ON,
          "#{stopped}waiting.sml:#{SERVE_AT}: the process 1 #{WAITS}.\n#{GOES_ON}")
    stays("stopped beside one that works", [broken, @ticks], "INT", limit, stopped)
  end

  def many_that_wait
    lines = (1..8).map { "many.sml:#{SERVE_AT}: the process #{_1} #{WAITS}.\n" }.join
    stays("many", [built("many", SERVE + <<~SML)], "INT", GOES_ON, "#{lines}So do 3 more.\n#{GOES_ON}")
      fun start 0 = ()
        | start n = (ignore (Process.spawn (serve, ())); start (n - 1))
      fun main ({}, _ : msg Process.mailbox) = start 11
    SML
  end

  def without_lines
    image = built("lineless", SERVE + main_with("()"), debug: false)
    stays("lineless", [image], "INT", GOES_ON,
          /\Asmlm: lineless\.img: the process 1 waits here, at code offset \d+, and nobody can send it a message any more\.\nThe image was built without the lines of its source\. smlmc build --debug keeps them\.\n#{GOES_ON}\z/)
  end

  private

  def main_with(call)
    <<~SML
      fun main ({}, _ : msg Process.mailbox) =
        case Process.spawn (serve, ()) of
          Ok server => #{call}
        | Err _ => ()
    SML
  end

  # The image of the program, by its name in the directory of the work, with the lines
  # of_main in the table of main; nil and a failure where it is not built.
  def built(name, text, debug: true, of_main: "")
    File.write(File.join(@work, "#{name}.sml"), text)
    File.write(File.join(@work, "#{name}.toml"), <<~TOML)
      [[process]]
      entry = "main"
      #{of_main}

      [[process]]
      entry = "serve"
      start = 0
      slots = 11
    TOML
    _, error, status = Open3.capture3(File.join(@bin, "smlmc"), "build", *("--debug" if debug),
                                      "#{name}.toml", "#{name}.sml", "#{name}.img", chdir: @work)
    return "#{name}.img" if status.success?

    fail_with(name, "not built: #{error}")
  end

  # The images are to end with the status and to say just that.
  def ends(name, images, status, said)
    return if images.any?(&:nil?)

    run = run(images)
    check(name, run.status.exitstatus == status && said == run.said, run)
  end

  # The images are to go on, once they have said the line heard, until the signal ends smlm,
  # and to say in all what is given.
  def stays(name, images, signal, heard, said)
    return if images.any?(&:nil?)

    run = run(images, signal:, heard:)
    check(name, run.stayed && run.status.termsig == Signal.list.fetch(signal) && said === run.said, run)
  end

  # Runs smlm on the images.  Without a signal it is to end by itself; with one, it is
  # sent that once it has said the line heard, if one is given, and gone on for a while.
  def run(images, signal: nil, heard: nil)
    Open3.popen2e(File.join(@bin, "smlm"), *images, chdir: @work) do |input, output, smlm|
      input.close
      said = +""
      listener = Thread.new { output.each_line { said << _1 } }
      deadline = now + DEADLINE
      sleep 0.01 until smlm.join(0) || now > deadline || (signal && (heard.nil? || said.include?(heard)))
      stayed = smlm.join(signal ? STAYS : 0).nil?
      stop(smlm, signal || "KILL") if stayed
      stop(smlm, "KILL") if smlm.join(DEADLINE).nil?
      listener.join
      Run.new(status: smlm.value, said:, stayed:)
    end
  end

  # Sends the signal, unless smlm has just ended by itself.
  def stop(smlm, signal)
    Process.kill(signal, smlm.pid)
  rescue Errno::ESRCH
    nil
  end

  def now = Process.clock_gettime(Process::CLOCK_MONOTONIC)

  def check(name, passed, run)
    fail_with(name, "#{run.status}, #{run.stayed ? "stayed" : "ended by itself"}: #{run.said}") unless passed
  end

  def fail_with(name, said)
    @failures += 1
    puts "ends: #{name}: #{said}"
  end
end

if $PROGRAM_NAME == __FILE__
  abort "usage: ends.rb BIN WORK" unless ARGV.length == 2
  # smlm leaves a signal ignored that it finds so, as a script's background jobs do.
  %w[INT TERM].each { trap(_1, "DEFAULT") }
  ends = Ends.new(File.expand_path(ARGV[0]), File.expand_path(ARGV[1]))
  cases = Ends.public_instance_methods(false) - %i[failures]
  cases.each { ends.public_send(_1) }
  puts "ends: #{cases.length} programs" if ends.failures.zero?
  exit(ends.failures.zero? ? 0 : 1)
end
