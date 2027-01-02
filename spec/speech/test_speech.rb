# frozen_string_literal: true

# Run from the repository root:
#   ruby -I tools/strata/lib spec/speech/test_speech.rb
require "minitest/autorun"
require "strata"
require_relative "vectors"

class TestSpeech < Minitest::Test
  RULES = File.read(File.join(__dir__, "speech.dl")).freeze
  PROGRAM = Strata.program(text: RULES)
  VECTORS = SpeechVectors.all.freeze
  # A short block worked by hand: 1000, then the codes 0, 8, 7 and 15 from step 0,
  # and four times the code 4, from the steps 16, 18, 20 and 22.
  SHORT = [0xE8, 0x03, 0, 0, 0x80, 0xF7, 0x44, 0x44].freeze
  SHORT_PLAYED = [1000, 1000, 1000, 1011, 981, 1019, 1065, 1121, 1188].freeze

  # Each broken text of the rules, and the one finding it gives.
  SAMPLES = {
    "a packet of fewer bytes" => [["packet(bytes: 124)", "packet(bytes: 123)"], [:block_over_a_packet]],
    "a block that ends within a group" => [["block_samples, value: 241", "block_samples, value: 239"], [:block_not_of_whole_groups]],
    "two steps of one size" => [["step_size(step: 5, size: 12).", "step_size(step: 5, size: 11)."], [:step_no_wider]],
    "a value of a frame with a bit more" => [["gsm_ratio_bits(at: 7, bits: 3).", "gsm_ratio_bits(at: 7, bits: 4)."], [:frame_of_other_bits]],
    "blocks of ADPCM in groups of one byte" => [["group_bytes, value: 4", "group_bytes, value: 1"], [:length_of_two_codecs]],
    "a code that moves by nothing stated" => [["move(low: 7, by: 8).", ""], [:move_left_out]]
  }.freeze

  def facts(bytes, samples: [], heard: [])
    SpeechVectors.facts(SpeechVectors::Vector.new(name: "b", samples:, bytes:, heard:))
  end

  def labels(database) = database.check.findings.map(&:label).uniq

  def played(bytes)
    PROGRAM.database(text: facts(bytes)).check!.rows(:played).sort_by(&:at).map(&:sample)
  end

  def test_rules_have_no_findings
    assert_empty PROGRAM.database.check.findings
  end

  # The rules make and play each block as the programs of others did.
  def test_vectors
    assert_equal %w[voice loudest noise quiet any_codes], VECTORS.map(&:name)
    VECTORS.each do |vector|
      model = PROGRAM.database(text: SpeechVectors.facts(vector)).check!
      assert_equal vector.heard, model.rows(:played).sort_by(&:at).map(&:sample), vector.name
      assert_equal [vector.samples.size - 1, 0].max, model.rows(:chosen).size, vector.name
    end
  end

  def test_a_block_by_hand
    assert_equal SHORT_PLAYED, played(SHORT)
  end

  def test_step_beyond_is_the_last
    beyond, last = [255, 88].map { |step| played(SHORT.dup.tap { _1[2] = step }) }
    assert_equal last, beyond
  end

  def test_what_is_no_block
    blocks = (0..130).map do |size|
      SpeechVectors.facts(SpeechVectors::Vector.new(name: "b#{size}", samples: [], bytes: [0] * size, heard: []))
    end
    whole = PROGRAM.database(text: blocks.join("\n")).check!.rows(:whole)
    assert_equal (4..124).step(4).to_h { ["b#{_1}", 1 + (_1 - 4) * 2] }, whole.to_h { [_1.block.to_s, _1.samples] }
  end

  # The WAV format's block of 65 bytes, and its first frame alone.
  def test_blocks_of_the_denser_codec
    assert_equal({ 33 => 160, 65 => 320 }, PROGRAM.database.check!.rows(:gsm_block).to_h { [_1.bytes, _1.samples] })
  end

  def test_every_constraint_fires
    fired = SAMPLES.map do |name, ((from, to), expected)|
      assert_equal 1, RULES.scan(from).size, name
      assert_equal expected, labels(Strata.program(text: RULES.sub(from) { to }).database), name
      expected
    end
    { played_otherwise: facts(SHORT, heard: [*SHORT_PLAYED[..-2], 1189]),
      played_longer_or_shorter: facts(SHORT, heard: SHORT_PLAYED[..-2]),
      made_otherwise: facts(SHORT, samples: [1000, 1005]),
      begun_otherwise: facts(SHORT, samples: [1001]) }.each do |label, text|
      assert_equal [label], labels(PROGRAM.database(text:))
      fired << label
    end
    assert_equal RULES.scan(/^forbid (\w+)/).flatten.map(&:to_sym).sort, fired.flatten.sort
  end
end
