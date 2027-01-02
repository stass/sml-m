# frozen_string_literal: true

require "strata"

# The boards on which the radio's check is tested: the cases, and edits of
# them that break one rule or several. test_bluetooth.rb asserts what each
# breaks; tools/gen/bluetooth_check_vectors.rb writes each, with the verdict
# that the specification derives, for the runtime's test of its own check.
module BluetoothSamples
  DIR = __dir__
  RULES = File.read(File.join(DIR, "bluetooth.dl"))
  CASES = Dir[File.join(DIR, "cases", "*.dl")].to_h { [File.basename(_1, ".dl").to_sym, File.read(_1)] }.freeze

  BASE = "00001000800000805f9b34fb"
  LAMP = "321630de24e15ba1918fd611654781c7"
  BRIGHTNESS = "c329853705375a12836bd7fdfc04564a"
  READING = "d72681eb1c235315a7be7a7596be08c5"
  BATTERY = "0000180f#{BASE}".freeze
  # What no program may advertise as.
  MESSAGES = "552a6c38d0ab45dc9e352019b9e953f3"

  def self.characteristic_under(digits) = [:lamp, [["identifier: \"#{BRIGHTNESS}\"", "identifier: \"0000#{digits}#{BASE}\""]]]
  def self.service_under(digits) = [:lamp, [["service: \"#{LAMP}\"", "service: \"0000#{digits}#{BASE}\""]]]

  # Bindings that the board's check refuses: the case, its edits, and what
  # refuses them, of which no other rule is one.
  REFUSED = {
    characteristic_as_declaration: [*characteristic_under("2803"), [[:identifier_kept, 0]]],
    characteristic_as_subscription: [*characteristic_under("2902"), [[:identifier_kept, 0]]],
    characteristic_as_unassigned_descriptor: [*characteristic_under("29ff"), [[:identifier_kept, 0]]],
    characteristic_as_board_name: [*characteristic_under("2a00"), [[:identifier_kept, 0]]],
    characteristic_as_table_digest: [*characteristic_under("2b2a"), [[:identifier_kept, 0]]],
    service_as_primary_service: [*service_under("2800"), [[:identifier_kept, 0]]],
    service_of_the_board: [*service_under("1800"), [[:identifier_kept, 0]]],
    service_of_the_table: [*service_under("1801"), [[:identifier_kept, 0]]],
    data_as_message: [:porch, [["key: \"#{READING}\"", "key: \"#{MESSAGES}\""]], [[:identifier_kept, 0]]],
    data_under_own_service: [:porch, [["key: \"#{READING}\"", "key: \"00001800#{BASE}\""]], [[:identifier_kept, 0]]],
    phone_may_nothing: [:button, [["allows(binding: 0, right: :write).\n", ""]], [[:phone_may_nothing, 0]]],
    first_too_long: [:battery, [['first: "64"', 'first: "6464"']], [[:first_too_long, 0]]],
    description_not_text: [:battery, [['description: "6c6576656c"', 'description: "c36576656c"'],
                           [/\z/, "not_utf8(bytes: \"c36576656c\").\n"]],
                           [[:description_not_text, 0]]],
    name_not_text: [:lamp, [['name: "4d79206c616d70"', 'name: "4d79206c616dc3"'],
                    [/\z/, "not_utf8(bytes: \"4d79206c616dc3\").\n"]],
                    [[:name_not_text, 1]]],
    name_with_zero: [:lamp, [['name: "4d79206c616d70"', 'name: "4d79006c616d70"']], [[:name_with_zero, 1]]],
    key_of_no_form: [:porch, [["key: \"#{READING}\"", 'key: "005900"']], [[:data_misstated, 0]]],
    data_without_key: [:porch, [["key: \"#{READING}\"", 'key: ""']], [[:data_misstated, 0]]],
    key_without_data: [:porch, [["bytes: 2)", "bytes: 0)"], ["setting: 0).", "setting: 1)."]], [[:data_misstated, 0]]],
    data_without_holder: [:porch, [["setting: 0).", "setting: 1)."]], [[:data_without_holder, 0]]],
    holder_without_data: [:lamp, [["index: 1, app: :lamp, policy: 0, setting: 1", "index: 1, app: :lamp, policy: 0, setting: 0"]],
                          [[:holder_without_data, 1]]],
    list_cut: [:maker, [["listed: \"#{LAMP}\"", "listed: \"#{LAMP}#{LAMP[0, 16]}\""]], [[:list_cut, 1]]],
    listed_twice: [:both_widths, [["listed: \"59225a5f741b5585ad204b3ec0ac2f06", "listed: \"#{BATTERY}"]],
                   [[:listed_twice, 4]]],
    listed_unstated: [:porch, [['listed: ""', "listed: \"#{BATTERY}\""]], [[:listed_unstated, 0]]],
    request_into_a_service: [:two_apps, [["index: 4, app: :dimmer, policy: 1", "index: 4, app: :dimmer, policy: 0"]],
                             [[:service_of_two_apps, 4]]],
    policy_into_a_requested_service: [:two_apps, [["index: 2, app: :lamp, policy: 1", "index: 2, app: :lamp, policy: 0"]],
                                      [[:service_of_two_apps, 4]]],
    one_byte_too_long: [:maker, [["bytes: 6)", "bytes: 7)"]], [[:packet_too_long, 1]]]
  }.freeze

  # Several faults at once: the case, its edits, every fault, and the answer,
  # which is the first rule's first binding.
  SEVERAL = {
    three_faults: [:both_widths, [["listed: \"59225a5f741b5585ad204b3ec0ac2f06", "listed: \"#{BATTERY}"],
                                  ["allows(binding: 1, right: :read).\n", ""],
                                  ["allows(binding: 0, right: :read).\n", ""]],
                   [[:phone_may_nothing, 0], [:phone_may_nothing, 1], [:listed_twice, 4]], [:phone_may_nothing, 0]],
    # The later binding breaks the lesser rule.
    lesser_rule_later: [:both_widths, [['first: "64"', 'first: "6464"'], ["allows(binding: 1, right: :read).\n", ""]],
                        [[:first_too_long, 0], [:phone_may_nothing, 1]], [:phone_may_nothing, 1]]
  }.freeze

  # Edits after which a board is admitted still: a kept number in an identifier
  # that is no short one, and at the place that it is not kept from.
  ADMITTED = {
    long_with_number_of_declaration: [:lamp, [["identifier: \"#{BRIGHTNESS}\"", "identifier: \"00002803#{BRIGHTNESS[8..]}\""]]],
    service_with_number_of_board_name: service_under("2a00"),
    characteristic_with_number_of_board_service: characteristic_under("1800")
  }.freeze

  module_function

  def edited(text, rules, edits)
    edits.reduce([text, rules]) do |(facts, spec), (from, to)|
      next [facts + to, spec] if from == /\z/

      places = facts.scan(from).size + spec.scan(from).size
      raise "#{from.inspect} stands #{places} times" unless places == 1

      [facts.sub(from) { to }, spec.sub(from) { to }]
    end
  end

  # The case without what it expects and has advertised, which its edits
  # would break too.
  def bare(name)
    return "" unless name
    return CASES.fetch(name) if %i[identifiers messages requests].include?(name)

    CASES.fetch(name).gsub(/^(expected_\w+|advertised|address_end)\(.*\n/, "")
  end
end
