# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# Writes a characteristic's source with one fault planted in it, for the case that
# finds the fault: ruby characteristic_seeds.rb SOURCE OUT SEED.  A text to be
# replaced that does not stand in the source once is an error.

STORE = "keep(&c->value, write->bytes, write->count);"
SPLIT = "\n\tsmlm_bluetooth_unlock();\n\tsmlm_bluetooth_lock();"

SEEDS = {
  # The first bytes of a write that is too long are stored.
  "long_write_cut" => {
    "return (SMLM_BLUETOOTH_ANSWER_WRONG_LENGTH);" => "return (SMLM_BLUETOOTH_ANSWER_SERVED);",
    STORE => "keep(&c->value, write->bytes, write->count < c->most ? write->count : c->most);"
  },
  # The value itself is lent, into which a phone writes.
  "value_lent" => { ".bytes = c->span, .length = c->value.length" => ".bytes = c->value.bytes, .length = c->value.length" },
  # A count that is read, and then cleared.
  "count_in_two_steps" => { "writes = c->writes;" => "writes = c->writes;#{SPLIT}" },
  # A reset that sets the value back, and then clears the count and the debt.
  "reset_in_two_steps" => {
    "keep(&c->value, c->first.bytes, c->first.length);" =>
      "keep(&c->value, c->first.bytes, c->first.length);#{SPLIT}"
  },
  # A debt that is cleared once its copy is made.
  "debt_in_two_steps" => { "sending->listener = c->listener;" => "sending->listener = c->listener;#{SPLIT}" },
  # A program's bytes that are compared, and then stored over a phone's.
  "write_in_two_steps" => { "keep(&c->value, c->span, count);" => "#{SPLIT.lstrip}\n\t\tkeep(&c->value, c->span, count);" },
  # Accesses without the lock.
  "count_unlocked" => { "writes = c->writes;\n\tc->writes = 0;\n\tsmlm_bluetooth_unlock();" =>
                          "smlm_bluetooth_unlock();\n\twrites = c->writes;\n\tc->writes = 0;" },
  "listener_unlocked" => {
    "smlm_bluetooth_lock();\n\tif (c->listener" => "if (c->listener",
    "c->listener = link;\n\t\tc->owed = false;\n\t}\n\tsmlm_bluetooth_unlock();" =>
      "c->listener = link;\n\t\tc->owed = false;\n\t}"
  },
  # The program is told before there is anything to find.
  "signal_first" => {
    "smlm_bluetooth_lock();\n\t#{STORE}" => "smlm_device_ready(&c->ready);\n\tsmlm_bluetooth_lock();\n\t#{STORE}",
    "smlm_bluetooth_unlock();\n\tsmlm_device_ready(&c->ready);" => "smlm_bluetooth_unlock();"
  },
  # A count that goes on past its bound.
  "count_unbounded" => { "if (c->writes < SMLM_BLUETOOTH_COUNT_MOST)" => "if (true)" },
  # A holder that finds the last one's bytes.
  "value_over_reset" => { "keep(&c->value, c->first.bytes, c->first.length);" => "(void)0;" },
  # Every write of the program is told.
  "always_told" => {
    "if (count != c->value.length ||\n\t    __builtin_memcmp(c->value.bytes, c->span, count) != 0) {" => "if (true) {"
  },
  # A phone is told what another wrote before it.
  "debt_over_phone" => { "c->writes++;\n\tc->owed = false;" => "c->writes++;" },
  "debt_over_reset" => { "c->writes = 0;\n\tc->owed = false;" => "c->writes = 0;" },
  "debt_over_link" => { "c->listener = link;\n\t\tc->owed = false;" => "c->listener = link;" },
  # One copy more than a store needs.
  "copied_twice" => { STORE => "#{STORE}\n\t#{STORE}" }
}.freeze

source, out, name = ARGV
text = File.read(source)
SEEDS.fetch(name).each do |from, to|
  raise "#{name}: the source has #{text.scan(from).size} times: #{from}" unless text.scan(from).one?

  text = text.sub(from) { to }
end
File.write(out, text)
