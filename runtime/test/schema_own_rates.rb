# frozen_string_literal: true

# The figures of a table with every vector counted at its own element's rate,
# from each choice of constructors listed in turn: the closer figures that
# those of spec/codec, which count uneven vectors at one rate, must never lie
# below. A figure too low lets a decode write past the room it was given.

class SchemaAdmission
  CODEC_FACTS = CODEC.database(text: "", name: "none").check!

  module OwnRates
    include SchemaTables

    # What a choice takes with every count zero, a word for each part-filled
    # one among its words but not among its full ones, and the growths of its
    # vectors.
    Choice = Data.define(:words, :part_filled, :bytes, :growths) do
      def +(other) = Choice.new(*to_h.merge(other.to_h) { |_, a, b| a + b }.values)
    end
    # An element's words, and the least and the most bytes it takes.
    Growth = Data.define(:words, :least, :most) do
      def even? = least == most && most == 4 * words
    end

    NOTHING = Choice.new(words: 0, part_filled: 0, bytes: 0, growths: [])
    TEXTS = %i[bytes string].freeze
    BYTES = CODEC_FACTS.rows(:leaf).to_h { [_1.id, _1.bytes] }
    TABLE_WORDS = CODEC_FACTS.rows(:bound).find { _1.id == :table_slots }.n

    module_function

    # The most words within limit bytes and the most bytes within the bound on
    # words, over the choices of run.
    def figures(run, limit)
      choices = choices(run)
      words = choices.flat_map { |c| filled(c.words + c.part_filled, limit - c.bytes, c.growths.map { [_1.words, _1.least] }) }
      bytes = choices.flat_map { |c| filled(c.bytes, TABLE_WORDS - c.words, c.growths.map { [_1.most, _1.words] }) }
      [words.max, bytes.max]
    end

    def filled(fixed, room, rates) = [fixed, *rates.map { |gain, cost| fixed + ([room, 0].max * gain / cost) }]

    # The growths of run that are no word for each four bytes, each once.
    def uneven(run) = choices(run).flat_map(&:growths).uniq.reject(&:even?)

    def choices(run)
      run.reduce([NOTHING]) { |before, entry| before.product(entry_choices(entry)).map { _1 + _2 } }
    end

    def entry_choices(entry)
      case entry
      when *TEXTS then [packed]
      when Symbol then [NOTHING.with(bytes: BYTES.fetch(entry))]
      when Vector then [entry.shape.link.width.positive? ? packed : vector(entry)]
      when Datatype
        tag = NOTHING.with(bytes: tag_bytes(entry.alternatives.length))
        entry.alternatives.flat_map { |a| a.is_a?(Run) ? choices(a.run).map { tag + object(a) + _1 } : [tag] }
      end
    end

    def packed = Choice.new(words: 2, part_filled: 1, bytes: 4, growths: [Growth.new(words: 1, least: 4, most: 4)])

    def vector(entry)
      least, most = choices(entry.run).map(&:bytes).minmax
      growth = Growth.new(words: SchemaTables.letters(entry.run).length, least:, most:)
      Choice.new(words: 1, part_filled: 0, bytes: 4, growths: [growth])
    end

    def object(alternative)
      alternative.shape ? NOTHING.with(words: 1 + alternative.shape.letters.length) : NOTHING
    end

    def tag_bytes(constructors)
      return 0 if constructors == 1

      constructors > 256 ? 2 : 1
    end
  end
end
