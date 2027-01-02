# frozen_string_literal: true

# The blocks of vectors.txt, and the facts that they are to speech.dl.
module SpeechVectors
  module_function

  FILE = File.join(__dir__, "vectors.txt")

  # samples is empty for a block that no encoder wrote.
  Vector = Data.define(:name, :samples, :bytes, :heard)

  def all
    lines = File.readlines(FILE, chomp: true).reject { _1.start_with?("#") }
    lines.slice_before(/\Ablock /).map do |head, *rest|
      numbers = rest.map(&:split).group_by(&:first).transform_values { |rows| rows.flat_map { _1.drop(1) } }
      unless (numbers.keys - %w[samples bytes heard]).empty? && numbers.key?("bytes") && numbers.key?("heard")
        raise "#{FILE}: #{head} has a line of another word, or no bytes, or nothing heard"
      end

      Vector.new(name: head.delete_prefix("block "), samples: numbers.fetch("samples", []).map { Integer(_1, 10) },
                 bytes: numbers["bytes"].map { Integer(_1, 16) }, heard: numbers["heard"].map { Integer(_1, 10) })
    end
  end

  # The facts of vector, for speech.dl.
  def facts(vector)
    name = ":#{vector.name}"
    ["block(id: #{name}).",
     *vector.bytes.each_with_index.map { |v, at| "byte(block: #{name}, at: #{at}, value: #{v})." },
     *vector.samples.each_with_index.map { |v, at| "given(block: #{name}, at: #{at}, sample: #{v})." },
     *vector.heard.each_with_index.map { |v, at| "heard(block: #{name}, at: #{at}, sample: #{v})." }].join("\n")
  end
end
