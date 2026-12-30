# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# A second converter of WAV files, against which test_sound holds the
# compiler's. It has no code and no method in common with it: floats and not
# whole numbers, a longer filter under another window (Kaiser's), and the
# nearest of the law's levels, found by looking through all of them.
#
#   ruby convert.rb                  prints a case on each line: its name, a WAV
#                                    file and the bytes of its sound, in hexadecimal
#   ruby convert.rb FILE             prints the bytes of the sound of FILE

module SoundReference
  PER_SECOND = 16_000

  # What a sample is in a file: the number of its format, its bits, and how a
  # level from -1 to 1 is written and read.
  Form = Data.define(:name, :number, :bits, :written, :read)
  whole = lambda do |bits, directive|
    scale = 2**(bits - 1)
    Form.new("s#{bits}", 1, bits, ->(levels) { levels.map { (_1 * (scale - 1)).round }.pack(directive) },
             ->(bytes) { bytes.unpack(directive).map { _1.fdiv(scale) } })
  end
  FORMS = [
    Form.new("u8", 1, 8, ->(levels) { levels.map { (_1 * 127).round + 128 }.pack("C*") },
             ->(bytes) { bytes.unpack("C*").map { (_1 - 128) / 128.0 } }),
    whole.(16, "s<*"),
    Form.new("s24", 1, 24, ->(levels) { levels.map { [(_1 * 8_388_607).round].pack("l<")[0, 3] }.join },
             ->(bytes) { bytes.scan(/.{3}/mn).map { "\0#{_1}".b.unpack1("l<") / 2147483648.0 } }),
    whole.(32, "l<*"),
    Form.new("f32", 3, 32, ->(levels) { levels.pack("e*") }, ->(bytes) { bytes.unpack("e*") })
  ].to_h { [_1.name, _1] }.freeze

  # ------------------------------------------------------------- the files

  # A file to convert: the tones of each channel in hertz, all of one level,
  # and the chunks that stand around those that count.
  Case = Data.define(:name, :rate, :form, :channels, :before, :after)

  LENGTH = 0.05

  def self.chunk(name, bytes) = name.b + [bytes.bytesize].pack("L<") + bytes + ("\0" * (bytes.bytesize % 2))

  # The level rises and falls slowly, since a tone that is cut off has every
  # pitch at its ends, and two filters then differ by right.
  def self.level(tones, at)
    swell = Math.sin(Math::PI * at / LENGTH)**2
    0.9 * swell * tones.sum { Math.sin(2 * Math::PI * _1 * at) } / tones.length
  end

  def self.file(c)
    form = FORMS.fetch(c.form)
    count = (LENGTH * c.rate).round
    levels = (0...count).flat_map { |i| c.channels.map { |tones| level(tones, i.fdiv(c.rate)) } }
    frame = c.channels.length * form.bits / 8
    format = [form.number, c.channels.length, c.rate, c.rate * frame, frame, form.bits].pack("S<S<L<L<S<S<")
    body = "WAVE".b + c.before + chunk("fmt ", format) + chunk("data", form.written.(levels)) + c.after
    chunk("RIFF", body)
  end

  # --------------------------------------------------------- the conversion

  Recording = Data.define(:rate, :levels)

  def self.recording(bytes)
    chunks = {}
    at = 12
    while at < bytes.bytesize
      name, size = bytes.unpack("a4L<", offset: at)
      chunks[name] = bytes.byteslice(at + 8, size)
      at += 8 + size + (size % 2)
    end
    number, channels, rate, _, _, bits = chunks.fetch("fmt ").unpack("S<S<L<L<S<S<")
    form = FORMS.values.find { _1.number == number && _1.bits == bits }
    levels = form.read.(chunks.fetch("data")).each_slice(channels).map { _1.sum / channels }
    Recording.new(rate, levels)
  end

  # The modified Bessel function of order zero.
  def self.bessel(x) = (1..40).inject([1.0, 1.0]) { |(sum, term), k| [sum + term * (x / 2 / k)**2, term * (x / 2 / k)**2] }.first

  HALF_WIDTH = 48
  BETA = 9.0
  PASS = 0.925

  # The weight of a sample that lies so many samples of the lower rate away.
  def self.weight(distance)
    return 0.0 if distance >= HALF_WIDTH

    angle = Math::PI * distance * PASS
    window = bessel(BETA * Math.sqrt(1 - (distance.fdiv(HALF_WIDTH)**2))) / bessel(BETA)
    PASS * window * (angle.zero? ? 1.0 : Math.sin(angle) / angle)
  end

  def self.at_the_rate(recording)
    rate, levels = recording.to_h.values_at(:rate, :levels)
    return levels if rate == PER_SECOND

    lower = [rate, PER_SECOND].min
    # By the distance in parts of a second, of which both rates have whole ones.
    weights = Hash.new { |known, parts| known[parts] = weight(parts.fdiv(rate * PER_SECOND) * lower) }
    reach = HALF_WIDTH * rate / lower + 1
    (0...(levels.length * PER_SECOND).ceildiv(rate)).map do |n|
      middle = n * rate / PER_SECOND
      near = ([middle - reach, 0].max..[middle + reach, levels.length - 1].min)
      near.sum { |i| levels[i] * weights[(i * PER_SECOND - n * rate).abs] } * lower / rate
    end
  end

  # The law's levels by the byte that is sent, of 14 bits as the standard
  # tables them.
  LEVELS = (0..255).to_h do |byte|
    bits = byte ^ 0xFF
    level = (((bits & 15) * 2 + 33) << (bits >> 4 & 7)) - 33
    [byte, (bits > 127 ? -level : level) / 8192.0]
  end.freeze
  ORDER = LEVELS.sort_by { |_, level| level }.freeze

  def self.nearest(level)
    above = ORDER.bsearch_index { |_, l| l >= level } || (ORDER.length - 1)
    ORDER[[above - 1, 0].max..above].min_by { |_, l| (l - level).abs }.first
  end

  def self.sound(bytes) = at_the_rate(recording(bytes)).map { nearest(_1) }.pack("C*")

  # -------------------------------------------------------------- the cases

  # Tones that every file of the rate can hold, and one above what the sound
  # can, which is to be gone.
  def self.tones(rate)
    low = [[440, 1700, 3100], [250, 2300]]
    return low if rate <= 11_025

    low.map { |tones| [*tones, 6000, *(rate > 32_000 ? [10_000, 13_000] : [])] }
  end

  ODD = chunk("LIST", "a text of an odd length".b)
  CASES = [8_000, 11_025, 22_050, 44_100, 48_000].flat_map.with_index do |rate, i|
    [1, 2].map do |channels|
      form = FORMS.keys[(i + channels) % FORMS.length]
      Case.new("#{rate}_#{form}_#{channels}", rate, form, tones(rate).first(channels),
               channels == 1 ? "".b : ODD, i.even? ? "".b : ODD)
    end
  end + [Case.new("16000_u8_2", 16_000, "u8", tones(16_000), "".b, "".b),
         Case.new("16000_s16_1", 16_000, "s16", tones(16_000).first(1), ODD, ODD)]

  def self.main(paths)
    return $stdout.binmode.write(sound(File.binread(paths.first))) unless paths.empty?

    CASES.each do |c|
      bytes = file(c)
      puts [c.name, *[bytes, sound(bytes)].map { _1.unpack1("H*") }].join(" ")
    end
  end
end

SoundReference.main(ARGV) if $PROGRAM_NAME == __FILE__
