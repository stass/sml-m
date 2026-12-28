# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# Runs one firmware ELF on a QEMU machine, mps3-an547 unless --machine
# names another, and reports what it did.
#
#   ruby qemu_run.rb [--qemu PROGRAM] [--machine NAME] [--argument=ARGUMENT]...
#                    [--timeout SECONDS] [--log FILE] [--expect-status N]
#                    [--expect-text PATTERN] [--cable] ELF
#
# Each --argument is one more of QEMU's own, in the order given.  --cable joins
# the machine's second serial port to its third, so that a guest can talk to itself
# over a line.
#
# The firmware writes to the first serial port or through semihosting,
# which QEMU connects to this program's pipe, and ends the run through
# semihosting's exit call with its status.  The guest's output is untrusted text: it reaches this
# program's standard output and the log only through escape, which passes
# printable ASCII but the backslash, tab and newline, and writes every other
# byte as \xNN.
#
# The exit status is the guest's own, 0 to 255, when it ended itself.  When
# QEMU ends otherwise, or the deadline passes first, this program says which
# on standard error and exits with 125 (QEMU failed or was ended by a
# signal) or 124 (timed out, after killing QEMU), so neither is ever
# reported as a result of the guest.  QEMU that cannot start (no such ELF,
# no such machine) exits 1, as a guest may, so a test names the status it
# expects, 0 for success: with --expect-status N this program exits 0 when
# the run ended with N and 1 otherwise.  With --expect-text the output, as
# escaped, also has to match PATTERN, a regular expression.  QEMU ignores SIGALRM, so the deadline
# is this program's: SIGTERM at the deadline, SIGKILL ten seconds later.

require "optparse"
require "socket"
require "stringio"

module QemuRun
  TIMED_OUT = 124
  NOT_ENDED_BY_GUEST = 125
  GRACE = 10
  # QEMU's arguments for the two ends of a cable, sockets that it inherits.
  CABLE_ENDS = [3, 4].freeze
  CABLE = CABLE_ENDS.flat_map do |fd|
    ["-chardev", "socket,id=end#{fd},fd=#{fd}", "-serial", "chardev:end#{fd}"]
  end.freeze

  module_function

  def escape(bytes)
    bytes.each_byte.map do |b|
      if b == 0x09 || b == 0x0a || (b >= 0x20 && b <= 0x7e && b != 0x5c)
        b.chr
      else
        format("\\x%02X", b)
      end
    end.join
  end

  def command(qemu, elf, machine: "mps3-an547", arguments: [])
    [qemu, "-machine", machine, *arguments, "-nographic", "-monitor", "none",
     "-serial", "stdio", "-semihosting-config", "enable=on,target=native",
     "-kernel", elf]
  end

  # Runs QEMU with its output on a pipe, relaying each chunk through escape
  # to every sink as it arrives.  Returns the status of QEMU, or nil when
  # the deadline passed and QEMU was killed.  With cable it gets the two ends of
  # one at the descriptors that CABLE names.
  def run(argv, timeout, *sinks, cable: false)
    reader, writer = IO.pipe
    ends = cable ? UNIXSocket.pair : []
    pid = Process.spawn(*argv, in: File::NULL, out: writer, err: writer,
                               pgroup: true, **CABLE_ENDS.zip(ends).to_h.compact)
    [writer, *ends].each(&:close)
    deadline = Process.clock_gettime(Process::CLOCK_MONOTONIC) + timeout
    status = nil
    begin
      status = wait(pid) unless relay(reader, deadline, sinks.compact)
    ensure
      reader.close
      stop(pid) if status.nil?
    end
    status
  end

  def relay(reader, deadline, sinks)
    loop do
      left = deadline - Process.clock_gettime(Process::CLOCK_MONOTONIC)
      return true if left <= 0
      next unless reader.wait_readable(left)

      chunk = reader.read_nonblock(4096, exception: false)
      return false if chunk.nil?
      next if chunk == :wait_readable

      text = escape(chunk)
      sinks.each { _1.write(text) }
    end
  end

  # QEMU has closed its output; it exits next, so the wait is short.
  def wait(pid)
    _, status = Process.wait2(pid)
    status
  end

  def stop(pid)
    Process.kill("TERM", -pid)
    GRACE.times do
      return if Process.wait(pid, Process::WNOHANG)

      sleep 1
    end
    Process.kill("KILL", -pid)
    Process.wait(pid)
  rescue Errno::ESRCH, Errno::ECHILD
    nil
  end

  def main(args)
    qemu = "qemu-system-arm"
    machine = "mps3-an547"
    arguments = []
    timeout = 60
    log_path = nil
    expected = nil
    pattern = nil
    cable = false
    OptionParser.new do |o|
      o.banner = "usage: qemu_run.rb [--qemu PROGRAM] [--machine NAME] " \
                 "[--argument=ARGUMENT]... [--timeout SECONDS] [--log FILE] [--expect-status N] " \
                 "[--expect-text PATTERN] [--cable] ELF"
      o.on("--qemu PROGRAM") { |v| qemu = v }
      o.on("--machine NAME") { |v| machine = v }
      o.on("--argument ARGUMENT") { |v| arguments << v }
      o.on("--timeout SECONDS", Integer) { |v| timeout = v }
      o.on("--log FILE") { |v| log_path = v }
      o.on("--expect-status N", Integer) { |v| expected = v }
      o.on("--expect-text PATTERN", Regexp) { |v| pattern = v }
      o.on("--cable") { cable = true }
    end.parse!(args)
    abort("qemu_run.rb: name one ELF") unless args.size == 1
    abort("qemu_run.rb: the timeout must be positive") unless timeout.positive?

    seen = StringIO.new
    log = log_path && File.open(log_path, "w")
    argv = command(qemu, args[0], machine:, arguments:)
    argv += CABLE if cable
    status = run(argv, timeout, $stdout, seen, log, cable:)
    log&.close
    code = report(status, timeout)
    if pattern && !seen.string.match?(pattern)
      warn("qemu_run.rb: the output does not match #{pattern.source}")
      return 1
    end
    return code if expected.nil?
    return 0 if code == expected

    warn("qemu_run.rb: expected status #{expected}, got #{code}")
    1
  end

  def report(status, timeout)
    if status.nil?
      warn("qemu_run.rb: timed out after #{timeout} s; QEMU killed")
      TIMED_OUT
    elsif status.exited?
      status.exitstatus
    else
      warn("qemu_run.rb: QEMU ended by signal #{status.termsig}")
      NOT_ENDED_BY_GUEST
    end
  end
end

exit(QemuRun.main(ARGV)) if $PROGRAM_NAME == __FILE__
