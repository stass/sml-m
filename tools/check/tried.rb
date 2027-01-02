# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# Holds what the pages say was tried on a real board to one list, docs/tried.md.
#
# - Each directory of examples/ and of libraries/ has a row in the list, and each row of
#   those two tables a directory.
# - A row is marked "not tried", or it names a board of the list and the record of the run.
#   Where the repository of records is at hand, each record is looked up in it at its
#   commit: it is there, and it names the board and what the row is about, or else a tried
#   entry that the row says it was seen in.  An entry whose record is not there prints
#   "not tried".
# - Each row of a page's column "Seen on a board" is about an example, to which it leads, and
#   names boards on which that example was tried, or says "Not yet" where there is none.
# - A page speaks of a board's trials in one of three forms, each with the list's words and no
#   others: a table's column "Tried on a board", a paragraph that begins
#   "**Tried on the BOARD:**", and the list of boards of the web page.  The README has every
#   board, the download page every firmware file, and a board's own page its board.
#
# Usage: ruby tools/check/tried.rb [ROOT [RECORDS]]
# Prints each finding, and exits 1 when there is one.

require "open3"

# The pages have letters that are not ASCII, whatever the locale is.
Encoding.default_external = Encoding::UTF_8

module Tried
  LIST = "docs/tried.md"
  README = "README.md"
  DOWNLOAD = "docs/download.md"
  WEB = "web/index.html"
  PAGES = [README, WEB, "docs/*.md", "docs/guide/*.md", "docs/tutorials/*.md"].freeze
  DIRECTORIES = { "Examples" => "examples", "Libraries" => "libraries" }.freeze
  NOT_TRIED = "not tried"
  COLUMN = "Tried on a board"
  SEEN = "Seen on a board"
  NOT_YET = "Not yet"
  EXAMPLE = %r{\]\([^)]*examples/(\w+)/}
  FIRMWARE = /smlmicro-[\w.-]+\.(?:uf2|hex|bin)/
  RECORD = /`records:([^`@]+)@(\h+)`/
  LINK = /\[([^\]]+)\]\(([^)]+)\)/
  TABLE = /^\|.*\n\|[-:| ]+\|\n(?:\|.*\n?)*/
  PARAGRAPH = /^\*\*Tried on the (.+?):\*\* (.+?)(?=\n\n|\z)/m
  WEB_LIST = %r{<h2 class="big">boards.*?</ul>}m
  WEB_ITEM = %r{<li><b>(.+?)</b><span>(.+?)</span></li>}m
  # A word that says of a board that something was seen on it.
  CLAIM = /\b(?:tried|works?|worked|confirmed|seen)\b/i

  # A row of the list: what it is about, the board or "not tried", the text of what was seen,
  # and the records, each a path and a commit.
  Entry = Data.define(:name, :board, :seen, :records)
  # A board of the list: its name, its own page if it has one, its firmware files, what was
  # tried on it, and the records.
  Board = Data.define(:name, :page, :files, :tried, :records)
  # What a page says of a board: the page, its name for the board, and what was tried.
  Statement = Data.define(:page, :board, :tried)

  # Texts without what differs from one page to another: links, marks, line ends.
  def self.plain(text) = text.gsub(LINK, '\1').gsub(/<[^>]+>|`/, "").split.join(" ").delete_suffix(".")

  # The rows of a table, each with its cells by the heads of their columns.
  def self.rows(table)
    head, _, *rows = table.lines.map { |line| line.strip.delete_prefix("|").delete_suffix("|").split("|", -1).map(&:strip) }
    rows.map { |cells| head.zip(cells.map(&:to_s)).to_h }
  end

  # The list, as its boards and the entries of its other tables, by their sections.
  class List
    attr_reader :boards, :entries

    def initialize(text)
      sections = text.split(/^## /).drop(1).to_h { |section| [section.lines.first.strip, Tried.rows(section[TABLE].to_s)] }
      @boards = sections.delete("Boards").map { |row| board(row) }
      @entries = sections.transform_values { |rows| rows.map { |row| entry(row) } }
    end

    # The board that a text begins with the name of: the longest such, since one name can
    # begin another.
    def named(text) = @boards.select { |board| text.start_with?(board.name) }.max_by { |board| board.name.size }

    private

    def board(row)
      name, page = row.fetch("Board").match(LINK)&.captures || [row.fetch("Board"), nil]
      Board.new(name, page && File.join("docs", page), row.fetch("Its files").scan(FIRMWARE),
                row.fetch(COLUMN), row.fetch("Record").scan(RECORD))
    end

    def entry(row)
      name, board, seen, record = row.values
      Entry.new(name.delete("`"), board, seen, record.scan(RECORD))
    end
  end

  # The repository of records in a directory.
  class Records
    def initialize(directory) = @directory = directory

    # The text of a record at its commit, with that of the files beside it which it is about,
    # or nothing where it is not there.
    def text(path, commit)
      return unless git("cat-file", "-t", "#{commit}:#{path}") == "blob\n"

      beside = File.basename(path) == "README.md" ? File.dirname(path) : path.delete_suffix(".md")
      git("grep", "-h", "-I", "", commit, "--", path, beside)
    end

    private

    def git(*arguments)
      out, _, status = Open3.capture3("git", "-C", @directory, *arguments)
      out.scrub if status.success?
    end
  end

  # What a tree's pages and directories have against its list.
  class Check
    def initialize(root, records)
      @root = root
      @records = records
      @list = List.new(read(LIST))
      @pages = Dir.glob(PAGES, base: root).sort - [LIST]
    end

    def findings = missing + @list.entries.values.flatten.flat_map { of_entry(_1) } + @list.boards.flat_map { of_board(_1) } + said + seen

    private

    def read(path) = File.read(File.join(@root, path))

    def missing
      DIRECTORIES.flat_map do |section, directory|
        listed = @list.entries.fetch(section).map(&:name).uniq
        there = Dir.glob("*/", base: File.join(@root, directory)).map { _1.delete_suffix("/") }.sort
        (there - listed).map { "#{directory}/#{_1} has no entry in #{LIST}" } +
          (listed - there).map { "#{LIST} lists #{_1}, and there is no #{directory}/#{_1}" }
      end
    end

    def of_entry(entry)
      if entry.board == NOT_TRIED
        return entry.records.empty? ? [] : ["#{LIST}: #{entry.name} is marked \"#{NOT_TRIED}\" and has a record"]
      end

      board = @list.named(entry.board) or return ["#{LIST}: #{entry.name} was tried on #{entry.board}, which is no board of the list"]
      on_record("#{entry.name} on #{board.name}", board, entry.records, [entry.name, *seen_in(entry, board)])
    end

    # The other entries tried on the board that an entry says it was seen in.
    def seen_in(entry, board)
      tried = @list.entries.values.flatten.select { @list.named(_1.board) == board }.map(&:name)
      entry.seen.scan(/`([^`]+)`/).flatten & (tried - [entry.name])
    end

    def of_board(board)
      return [] if board.tried == NOT_TRIED && board.records.empty?

      on_record(board.name, board, board.records)
    end

    # What is wrong with the records of what was tried on a board, each of which names the board,
    # and one of names where there are any.
    def on_record(what, board, records, names = [])
      return ["#{LIST}: #{what}: #{NOT_TRIED}, for it has no record"] if records.empty?
      return [] unless @records

      records.filter_map do |path, commit|
        text = @records.text(path, commit)
        next "#{LIST}: #{what}: #{NOT_TRIED}, for #{path}@#{commit} is not in the records" unless text

        lacks = [[board.name], names].reject { |any| any.empty? || any.any? { names?(text, _1) } }
        "#{LIST}: #{what}: #{path}@#{commit} does not name #{lacks.map { _1.join(" or ") }.join(", nor ")}" unless lacks.empty?
      end
    end


    # Whether a record has a name, of which it may leave out the first word: a board's maker, or
    # the "A" of a part.
    def names?(text, name)
      without_first = name.sub(/\A\S+ (?=\S)/, "")
      text.match?(/(?<![A-Za-z])#{Regexp.escape(without_first)}/i)
    end

    # What the pages say otherwise than the list, say too much, and leave out.
    def said
      statements = @pages.flat_map { statements(_1) }
      statements.filter_map { wrong(_1) } + claims + unsaid(statements)
    end

    def statements(page)
      text = read(page)
      tables(text, COLUMN).flatten.map { Statement.new(page, _1.values.first, _1.fetch(COLUMN)) } +
        text.scan(PARAGRAPH).map { |board, tried| Statement.new(page, board, tried) } +
        text[WEB_LIST].to_s.scan(WEB_ITEM).map { |board, tried| Statement.new(page, board, tried) }
    end

    # The rows of each table of a page that has this column.
    def tables(text, column) = text.scan(TABLE).map { Tried.rows(_1) }.select { |rows| rows.first&.key?(column) }

    # What the projects of the pages say otherwise than the list of where they were seen.
    def seen
      @pages.flat_map do |page|
        tables(read(page), SEEN).flatten.filter_map { |row| wrong_of_project(row) }.map { "#{page}: #{_1}" }
      end
    end

    def wrong_of_project(row)
      name = row.values.join[EXAMPLE, 1] or return "#{row.values.first} leads to no example, so nothing holds where it was seen"
      on = @list.entries.fetch("Examples").select { _1.name == name }.map(&:board) - [NOT_TRIED]
      said = row.fetch(SEEN).split(", ")
      return if said == [NOT_YET] ? on.empty? : said.any? && (said - on).empty?

      "#{name} was seen on #{row.fetch(SEEN)}, and #{LIST} has: #{on.empty? ? NOT_TRIED : on.join(", ")}"
    end

    # What is wrong with a statement, or nothing.
    def wrong(statement)
      board = @list.named(Tried.plain(statement.board)) or
        return "#{statement.page} speaks of #{statement.board}, which is no board of #{LIST}"
      return if Tried.plain(statement.tried) == Tried.plain(board.tried)

      "#{statement.page} does not say of #{board.name} what #{LIST} says: #{board.tried}"
    end

    # The rows that say in another column that something was seen on the board.
    def claims
      @pages.flat_map do |page|
        tables(read(page), COLUMN).flatten.select { |row| row.except(COLUMN).values.any?(CLAIM) }
                          .map { |row| "#{page} says of #{row.values.first} what was seen on it outside the column \"#{COLUMN}\"" }
      end
    end

    # The boards and the files that a page has to have and has not.
    def unsaid(statements)
      on = statements.group_by(&:page).transform_values { |of| of.filter_map { @list.named(Tried.plain(_1.board)) } }
      files = read(DOWNLOAD).scan(FIRMWARE)
      @list.boards.flat_map do |board|
        [README, *board.page].reject { on.fetch(_1, []).include?(board) }.map { "#{_1} does not say what was tried on #{board.name}" } +
          (board.files - files).map { "#{DOWNLOAD} does not name #{_1}" }
      end + (files.uniq - @list.boards.flat_map(&:files)).map { "#{DOWNLOAD} names #{_1}, which has no entry in #{LIST}" }
    end
  end

  def self.run(root, directory)
    there = directory && File.directory?(directory)
    puts "tried.rb: no records at #{directory.inspect}, so none was looked up" unless there
    found = Check.new(root, there ? Records.new(directory) : nil).findings
    found.each { |finding| puts finding }
    found.empty?
  end
end

exit(Tried.run(ARGV.fetch(0, "."), ARGV[1]) ? 0 : 1) if $PROGRAM_NAME == __FILE__
