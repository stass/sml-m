# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# An emulated board: a program that is the machine until it is ended, whose
# standard streams are the board's serial port, read and written as a board's
# port is.
class Machine
  # argv is the emulator's, never a shell's; env is added to the caller's; err is
  # the file that takes what the emulator says of itself.
  def initialize(argv, env: {}, err: File::NULL)
    @io = IO.popen([env, *argv, { err: }], "r+b")
    @io.sync = true
  end

  # What has arrived within the seconds, or nil once the machine has ended.
  def read(seconds)
    return "" unless @io.wait_readable(seconds)

    @io.read_nonblock(4096, exception: false).then { _1 == :wait_readable ? "" : _1 }
  end

  def write(bytes) = @io.write(bytes)

  def close
    Process.kill("KILL", @io.pid)
    @io.close
  rescue Errno::ESRCH
    @io.close
  end
end
