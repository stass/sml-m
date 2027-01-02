# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require "minitest/autorun"
require "fileutils"
require "tmpdir"
require_relative "tried"

# A tree of two boards, two examples and a library whose pages say what the list says, and
# seeded faults, each one change of a file, which are found by the words behind them.
class TestTried < Minitest::Test
  RECORD = "measurements/a-run.md"
  FILES = {
    "docs/tried.md" => <<~LIST,
      ## Boards

      | Board | Its files | Tried on a board | Record |
      |---|---|---|---|
      | [Acme Nut](nut.md) | `smlmicro-0.1-nut.uf2` | The program `blink`, and its light | `records:#{RECORD}@COMMIT` |
      | Acme Nut 2 | none | not tried | |

      ## Examples

      | Example | Board | Seen | Record |
      |---|---|---|---|
      | `blink` | Acme Nut | It ran | `records:#{RECORD}@COMMIT` |
      | `sonar` | not tried | It ran with no sensor | |

      ## Libraries

      | Library | Board | Seen | Record |
      |---|---|---|---|
      | `tone` | not tried | | |
    LIST
    "README.md" => <<~PAGE,
      | Board | What it has | Tried on a board |
      |---|---|---|
      | Acme Nut (a chip) | pins | The program `blink`, and its light |
      | Acme Nut 2 | pins | not tried |
    PAGE
    "docs/download.md" => "| Board | File |\n|---|---|\n| Acme Nut | `smlmicro-0.1-nut.uf2` |\n",
    "docs/nut.md" => "**Tried on the Acme Nut:** The program\n`blink`, and its light.\n\nMore.\n",
    "docs/tutorials/projects.md" => <<~PAGE,
      | Project | Seen on a board |
      |---|---|
      | A light, [`examples/blink`](../../examples/blink/blink.sml) | Acme Nut |
      | A distance, [`examples/sonar`](../../examples/sonar/sonar.sml) | Not yet |
    PAGE
    "web/index.html" => "<h2 class=\"big\">boards</h2><ul>\n<li><b>Acme Nut</b><span>The program blink, and its light.</span></li></ul>\n",
    "examples/blink/blink.sml" => "",
    "examples/sonar/sonar.sml" => "",
    "libraries/tone/tone.sml" => ""
  }.freeze

  # What the seeds of the pages and directories change: a file, a text of it and the text in
  # its place, or a new file.
  SEEDS = {
    "an example with no entry" => ["examples/hop/hop.sml", nil, "", "examples/hop has no entry in docs/tried.md"],
    "a library with no entry" => ["libraries/servo/servo.sml", nil, "", "libraries/servo has no entry in docs/tried.md"],
    "an entry of no example" => ["docs/tried.md", "| `sonar` |", "| `radar` |",
                                 "docs/tried.md lists radar, and there is no examples/radar"],
    "an entry for a board that is not listed" => ["docs/tried.md", "| `tone` | not tried |", "| `tone` | Bolt |",
                                                  "docs/tried.md: tone was tried on Bolt, which is no board of the list"],
    "an entry tried with no record" => ["docs/tried.md", "| `tone` | not tried |", "| `tone` | Acme Nut |",
                                        "docs/tried.md: tone on Acme Nut: not tried, for it has no record"],
    "a board tried with no record" => ["docs/tried.md", "| none | not tried |", "| none | It ran |",
                                       "docs/tried.md: Acme Nut 2: not tried, for it has no record"],
    "a table that claims more" => ["README.md", "and its light", "its light and its radio",
                                   "README.md does not say of Acme Nut what docs/tried.md says: The program `blink`, and its light"],
    "a claim in another column" => ["README.md", "| pins | The", "| pins, which work | The",
                                    'README.md says of Acme Nut (a chip) what was seen on it outside the column "Tried on a board"'],
    "a board's page that claims more" => ["docs/nut.md", "its light.", "its lights.",
                                          "docs/nut.md does not say of Acme Nut what docs/tried.md says: The program `blink`, and its light"],
    "a board's page that says nothing" => ["docs/nut.md", "Tried on", "Seen on", "docs/nut.md does not say what was tried on Acme Nut"],
    "a web page that claims more" => ["web/index.html", "its light", "its radio",
                                      "web/index.html does not say of Acme Nut what docs/tried.md says: The program `blink`, and its light"],
    "a web page's board that is not listed" => ["web/index.html", "<b>Acme Nut", "<b>Bolt",
                                                "web/index.html speaks of Bolt, which is no board of docs/tried.md"],
    "a board that the README leaves out" => ["README.md", "| Acme Nut 2 | pins | not tried |\n", "",
                                             "README.md does not say what was tried on Acme Nut 2"],
    "a project seen on a board that it was not tried on" => ["docs/tutorials/projects.md", "Not yet", "Acme Nut",
                                                             "docs/tutorials/projects.md: sonar was seen on Acme Nut, and docs/tried.md has: not tried"],
    "a project that hides its run" => ["docs/tutorials/projects.md", "| Acme Nut |", "| Not yet |",
                                       "docs/tutorials/projects.md: blink was seen on Not yet, and docs/tried.md has: Acme Nut"],
    "a project of no example" => ["docs/tutorials/projects.md", ", [`examples/blink`](../../examples/blink/blink.sml)", "",
                                  "docs/tutorials/projects.md: A light leads to no example, so nothing holds where it was seen"],
    "a file that is not listed" => ["docs/download.md", "nut.uf2`", "nut.uf2`, `smlmicro-0.1-bolt.uf2`",
                                    "docs/download.md names smlmicro-0.1-bolt.uf2, which has no entry in docs/tried.md"],
    "a file that the download page leaves out" => ["docs/download.md", "smlmicro-0.1-nut.uf2", "",
                                                   "docs/download.md does not name smlmicro-0.1-nut.uf2"]
  }.freeze

  def setup
    @work = Dir.mktmpdir
    @records = File.join(@work, "records")
    FileUtils.mkdir_p(@records)
    git("init", "-q")
    record("blink on a Nut")
    FILES.each { |path, text| put(path, text.gsub("COMMIT", @commit)) }
  end

  def teardown = FileUtils.rm_rf(@work)

  def git(*arguments)
    out, err, status = Open3.capture3("git", "-c", "user.name=a", "-c", "user.email=a@b", "-c", "commit.gpgsign=false", "-C", @records, *arguments)
    assert status.success?, err
    out
  end

  # Commits a record with a text, in the place of the one before.
  def record(text)
    path = File.join(@records, RECORD)
    FileUtils.mkdir_p(File.dirname(path))
    File.write(path, "#{text}\n")
    git("add", ".")
    git("commit", "-q", "-m", "a record")
    @commit = git("rev-parse", "--short", "HEAD").strip
  end

  def put(path, text)
    to = File.join(@work, "tree", path)
    FileUtils.mkdir_p(File.dirname(to))
    File.write(to, text)
  end

  def findings(records: Tried::Records.new(@records)) = Tried::Check.new(File.join(@work, "tree"), records).findings

  def test_pages_that_say_what_the_list_says = assert_empty(findings)

  def test_seeds
    SEEDS.each do |what, (path, from, to, words)|
      before = FILES[path]&.gsub("COMMIT", @commit)
      assert_includes before, from, what if from
      put(path, from ? before.gsub(from) { to } : to)
      assert_includes findings, words, what
      before ? put(path, before) : FileUtils.rm_rf(File.dirname(File.join(@work, "tree", path)))
    end
  end

  # An entry whose record is not there is not tried, whatever the list says.
  def test_a_record_that_is_not_there
    put("docs/tried.md", FILES["docs/tried.md"].gsub("COMMIT", "0123abc"))
    assert_equal ["blink on Acme Nut", "Acme Nut"].map { "docs/tried.md: #{_1}: not tried, for #{RECORD}@0123abc is not in the records" }, findings
    assert_empty findings(records: nil)
  end

  # A library whose record does not name it has to be seen in an example that was tried there.
  def test_a_library_seen_in_an_example
    list = FILES["docs/tried.md"].gsub("COMMIT", @commit)
    put("docs/tried.md", list.sub("| `tone` | not tried | | |", "| `tone` | Acme Nut | In `blink` | `records:#{RECORD}@#{@commit}` |"))
    assert_empty findings

    put("docs/tried.md", list.sub("| `tone` | not tried | | |", "| `tone` | Acme Nut | In `sonar` | `records:#{RECORD}@#{@commit}` |"))
    assert_equal ["docs/tried.md: tone on Acme Nut: #{RECORD}@#{@commit} does not name tone"], findings
  end

  def test_a_record_of_something_else
    record("sonar on a Bolt")
    put("docs/tried.md", FILES["docs/tried.md"].gsub("COMMIT", @commit))
    assert_equal ["blink on Acme Nut: #{RECORD}@#{@commit} does not name Acme Nut, nor blink",
                  "Acme Nut: #{RECORD}@#{@commit} does not name Acme Nut"].map { "docs/tried.md: #{_1}" }, findings
  end
end
