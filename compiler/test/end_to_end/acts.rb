# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# What a program did on the desk of the runners (runtime/test/app_runner.c), by the lines
# that they print, for the tests that build a program and run it there.

# What a run did at the devices, which are numbered as the runner prints them: by
# their fields' names, in order.
class Acts
  # What a run did that no picture can be read from.
  class Disorder < StandardError; end

  def initialize(lines)
    @lines = lines
  end

  # What says that a process faulted, or nil.
  def fault = @lines.find { |line| line.match?(/\A\d+ \d+ faulted /) }

  # The numbers of each call of an operation: its arguments, then its answers.
  def calls(device, operation, process: 0) = timed_calls(device, operation, process:).map { |_, *sides| sides }

  # The same, each behind the last reading of the clock, in thousandths of a second.
  def timed_calls(device, operation, process: 0)
    clock = 0
    @lines.filter_map do |line|
      case line
      when /\Aclock (\d+)\z/
        clock = $1.to_i
        nil
      when /\A#{process} 0 called #{device} #{operation}((?: -?\d+)*) =((?: -?\d+)*)\z/
        [clock, $1.split.map(&:to_i), $2.split.map(&:to_i)]
      end
    end
  end

  # The levels that a process gives its outputs, in order, each behind the clock's last
  # reading: [CLOCK, DEVICE, HIGH].
  def levels(process)
    clock = 0
    @lines.filter_map do |line|
      case line
      when /\Aclock (\d+)\z/
        clock = $1.to_i
        nil
      when /\A#{process} 0 called (\d+) 0 ([01]) =\z/ then [clock, $1.to_i, $2 == "1"]
      end
    end
  end

  # The rows that a screen of 25 LEDs lights, each as its five LEDs, 1 for a lit one, and the time
  # that it is lit.  The process has the pins of the columns from the device COLUMNS on and those of
  # the rows from ROWS on; an LED is lit while its row is high and its column low.
  def led_rows(process:, columns:, rows:)
    dark = [true] * SIDE
    lit = since = nil
    levels(process).each_with_object([]) do |(clock, device, high), shown|
      if device.between?(columns, columns + SIDE - 1)
        raise Disorder, "a column changes while row #{lit} is lit" if lit

        dark[device - columns] = high
      elsif device.between?(rows, rows + SIDE - 1)
        row = device - rows
        if high
          raise Disorder, "row #{row} is lit where it is not its turn" if lit || row != shown.size % SIDE

          lit = row
          since = clock
        elsif lit == row
          shown << [dark.map { |is_dark| is_dark ? "0" : "1" }.join, clock - since]
          lit = nil
        end
      end
    end
  end

  # The pictures that whole rounds of those rows show, one after another, each with the time that its
  # rows are lit in all.
  def led_pictures(**pins)
    rounds = led_rows(**pins).each_slice(SIDE).select { |round| round.size == SIDE }.map(&:transpose)
    rounds.chunk_while { |(one, _), (next_one, _)| one == next_one }
          .map { |same| [same.first.first, same.sum { |_, times| times.sum }] }
  end

  # The pictures that a panel shows, each as its rows of colors.  A pixel is dark until it is set.
  # A board's panel refuses what comes while a picture is on its way to it, and the runner's
  # refuses nothing, so the clock has to move on behind each picture before the process draws
  # again.
  def panel_pictures(device, width:, height:)
    is_on_its_way = false
    @lines.each do |line|
      case line
      when /\Aclock / then is_on_its_way = false
      when /\A0 0 called #{device} 1 .* = 2\z/ then raise Disorder, "the panel has no such pixel: #{line}"
      when /\A0 0 called #{device} ([12]) /
        raise Disorder, "the panel is drawn on while a picture is on its way" if is_on_its_way

        is_on_its_way = $1 == "2"
      end
    end
    frames(device, [0] * (width * height)).map { |colors| colors.each_slice(width).to_a }
  end

  # The frames that a strip took for the wire, each as the colors of its pixels, which begin as
  # BEFORE.
  def frames(device, before = [])
    pixels = before.dup
    @lines.filter_map do |line|
      case line
      when /\A0 0 called #{device} 1 (\d+) (\d+) = 0\z/
        pixels[$1.to_i] = $2.to_i
        nil
      when /\A0 0 called #{device} 2 = 0\z/ then pixels.dup
      end
    end
  end

  # The lines that the first process says, each behind the clock's last reading.
  def said
    clock = 0
    @lines.filter_map do |line|
      case line
      when /\Aclock (\d+)\z/ then (clock = $1.to_i) && nil
      when /\A0 0 said (-|(?:\h\h)+)\z/ then [clock, text($1)]
      end
    end
  end

  # The texts that any process says, each behind the number of its slot.
  def said_by = found(/\A(\d+) \d+ said (-|(?:\h\h)+)\z/) { |(slot, hex)| [slot.to_i, text(hex)] }

  # The number of the device that is sent the pages of a screen, the last by its name.
  def screen = @lines.filter_map { |line| line[/\A0 0 closed (\d+) \d+ sent /, 1]&.to_i }.max

  # The steps of the whole run, which a runner that counts prints at its end.
  def steps = @lines.sum { |line| line[/\Astarted \d+ (\d+)\z/, 1].to_i }

  # The bytes that a device lent, or those that it took.
  def lent(device) = found(/\A0 0 opened #{device} \d+ = lent (\S+)\z/) { |(hex)| bytes(hex) }
  def sent(device) = found(/\A0 0 closed #{device} \d+ sent (\S+)\z/) { |(hex)| bytes(hex) }

  # What a device took before each wait of the first process, where it took anything.
  def sent_before_waits(device)
    @lines.slice_after("0 0 slept").map { |lines| Acts.new(lines).sent(device) }.reject(&:empty?)
  end

  # What a device lent and the calls of another, in the order in which they came:
  # [:lent, BYTES] and [OPERATION, ARGUMENTS, ANSWERS].
  def lent_and_called(lender, called)
    @lines.filter_map do |line|
      case line
      when /\A0 0 opened #{lender} \d+ = lent (\S+)\z/ then [:lent, bytes($1)]
      when /\A0 0 called #{called} (\d+)((?: \d+)*) = (\d+)\z/ then [$1.to_i, $2.split.map(&:to_i), $3.to_i]
      end
    end
  end

  private

  def found(pattern) = @lines.filter_map { |line| pattern.match(line)&.captures }.map { |captures| yield captures }
  def text(hex) = hex == "-" ? "" : [hex].pack("H*")
  def bytes(hex) = text(hex).bytes
end

# The LEDs of a side of a screen of 25.
SIDE = 5

# The characters of these codes in a font of the screen, each by its rows of dots as its file
# writes them.  fonts.rb holds the library's cells to that file.
def font(name, codes)
  File.read(File.expand_path("../../../libraries/spleen/#{name}.bdf", __dir__))
      .scan(/^ENCODING (\d+)$.*?^BITMAP\n(.*?)^ENDCHAR$/m)
      .select { |code, _| codes.include?(code.to_i) }
      .to_h { |code, rows| [rows.split.map { _1.to_i(16) }, code.to_i.chr(Encoding::UTF_8)] }
end
MEDIUM = font("spleen-8x16", [*32..126, 176])
DIGITS = font("spleen-5x8", [32, *48..57])

# The glass of the screen, of 128 by 64 dots: the picture's memory, eight rows of 128 bytes,
# the lowest bit of each the upper dot.
class Glass
  def initialize
    @memory = Array.new(8) { Array.new(128, 0) }
  end

  def initialize_copy(other)
    @memory = other.memory.map(&:dup)
  end

  # Takes what the part was sent: a window of the memory, or bytes that fill it.
  def take(exchange)
    if exchange.first == 0x40
      left, right, top = @window
      exchange.drop(1).each do |byte|
        row, column = @filled.divmod(right - left + 1)
        @memory[top + row][left + column] = byte
        @filled += 1
      end
    elsif exchange.size == 9 && exchange.values_at(0, 3, 6) == [0, 0x21, 0x22]
      @window = exchange.values_at(4, 5, 7)
      @filled = 0
    end
  end

  def lit?(x, y) = @memory.fetch(y / 8).fetch(x)[y % 8] == 1

  # The dots of a rectangle, or of the whole glass, as Screen.picture has them.
  def dots(x = 0, y = 0, width = 128, height = 64)
    (y...y + height).map { |down| (x...x + width).map { |along| lit?(along, down) ? "1" : "0" }.join }
  end

  # One of the four lines of sixteen characters of the medium font, and all of them.
  def line(number)
    (0...128).step(8).map { |x| MEDIUM.fetch(dots(x, 16 * number, 8, 16).map { _1.to_i(2) }, "?") }.join.rstrip
  end

  def lines = [*0..3].map { line(_1) }

  protected

  attr_reader :memory
end

# What a person sees on the screen at each question that ends a show, a print or a frame,
# from what the part was sent; the question is whether the screen is lit.  A page sent before
# any start shows nothing, and the question of a start, behind the word that lights the
# screen, ends none.
def glasses(sent)
  glass = Glass.new
  lit = lights = false
  sent.filter_map do |exchange|
    asked = exchange == [0] && lit && !lights
    lights = exchange.first == 0 && exchange.last == 0xAF
    lit ||= lights
    glass.take(exchange)
    glass.dup if asked
  end
end
