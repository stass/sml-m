# page_compiler: holds the compiler that a page runs, a WebAssembly module, to
# smlmc.  Each program of examples/, of bench/ but its held-out ones, and of the
# compiler's end-to-end tests is built by both, and so are random programs, the same
# ones each time; and the two must give the same status, the same words and the same
# files, byte for byte.  The C of the kinds of device, which smlmc writes too, is
# compared in the same way.
#
# Usage: ruby tools/check/page_compiler.rb MODULE SMLMC GENERATOR OUT
# MODULE is the JavaScript that loads the module, SMLMC stands beside its
# verifier, GENERATOR writes the random programs (compiler/test/generated_programs.ml),
# and OUT is a directory of this check alone, emptied first.  NODE in the
# environment names the engine.  Prints each command answered in two ways, or by
# neither, and exits 1 when there is one.
require 'base64'
require 'etc'
require 'fileutils'
require 'json'
require 'open3'
require_relative '../../bench/run'

module PageCompiler
  REPO = File.expand_path('../..', __dir__)
  RUNNER = File.join(REPO, 'web', 'compile_programs.ts')
  # Half of what Node takes: what a browser gives a worker is its own to choose.
  STACK_MEGABYTES = 0.5
  # What one of the two may take for all the programs.
  SECONDS = 1200

  ELEMENTS = 20_000
  LINES = 1500

  # The random programs.  Any seed will do: a program that differs under another is a
  # defect as well.
  SEED = 8157
  GENERATED = 200

  # The file that smlmc hands to the verifier and does not keep, so the verifier is
  # asked again with the module's.
  VERIFIERS_TABLE = "the verifier's table of kinds"

  # The statuses of a command that is done and of an input that is refused.  Any other
  # says that the compiler gave up, which both may do on a number too wide for them.
  ANSWERS = [0, 1].freeze

  # What a compiler answered, its files by their paths.
  Answer = Data.define(:status, :stdout, :stderr, :files) do
    def difference(other)
      part = members.find { public_send(_1) != other.public_send(_1) }
      return if part.nil?
      return "the #{part} differs:\n    #{shown(part)}\n    #{other.shown(part)}" unless part == :files

      names = files.keys | other.files.keys
      "the files differ: #{names.reject { files[_1] == other.files[_1] }.join(', ')}"
    end

    def shown(part) = public_send(part).inspect[0, 300]
  end

  # A command of smlmc: a name of its own and the words, the files that it writes
  # under OUT/written.
  Command = Data.define(:name, :words)

  def self.held_out
    BenchRun.groups(File.read(BenchRun::LIST)).select { |_, group| group == 'held-out' }.keys
  end

  def self.sources
    held = held_out
    %w[examples bench compiler/test/end_to_end].flat_map { Dir.glob("#{_1}/**/*.sml", base: REPO) }.sort
      .reject { |path| path.start_with?('bench/') && held.include?(path.split('/')[1]) }
  end

  def self.commands(generator, out, written)
    builds = sources.map do |source|
      project = source.sub(/\.sml\z/, '.toml')
      projects = File.exist?(File.join(REPO, project)) ? [project] : []
      build_of(source.delete_suffix('.sml').tr('/', '_'), [*projects, source], written)
    end
    [*builds, *generated(generator, out, written), long_function(written),
     Command.new(name: 'kinds', words: ['kinds', written])]
  end

  def self.build_of(name, texts, written)
    Command.new(name:, words: ['build', *texts, File.join(written, "#{name}.img")])
  end

  # The random programs stay under OUT/generated, so one that differs can be built again.
  def self.generated(generator, out, written)
    directory = File.join(out, 'generated')
    FileUtils.mkdir_p(directory)
    said, status = Open3.capture2e(generator, SEED.to_s, GENERATED.to_s, directory, stdin_data: '')
    texts = Dir.glob(File.join(directory, '*.sml')).sort
    abort("page-compiler: the generator wrote #{texts.size} programs: #{said[0, 300]}") unless
      status.success? && texts.size == GENERATED
    texts.map { build_of(File.basename(_1, '.sml'), [_1], written) }
  end

  # A function of so many blocks that a walk of them by recursion would end the
  # stack of a page.
  def self.long_function(written)
    source = File.join(File.dirname(written), 'long_function.sml')
    lines = (1..LINES).map { "  val x#{_1} = if x#{_1 - 1} > 0 then g (x#{_1 - 1}, 0) else x#{_1 - 1} - 1\n" }
    File.write(source, "fun g (a : int, b : int) = if a > b then a else b * a\n" \
                       "fun main () = let\n  val x0 = g (3, 4)\n#{lines.join}  in x#{LINES} end\n")
    build_of('long_function', [source], written)
  end

  # A list is nested to the compiler as deep as it is long, and this one is longer than
  # a page's stack takes.  Only the module is asked, and first, so every other command
  # is answered by the worker that took its place.
  def self.too_deep(out)
    source = File.join(out, 'too_deep.sml')
    File.write(source, "fun main () = [#{(['1'] * ELEMENTS).join(', ')}]\n")
    Command.new(name: 'too_deep', words: ['build', source, File.join(out, 'too_deep.img')])
  end

  def self.said_too_deep(answer)
    said = answer.is_a?(Answer) && !answer.status.zero? && answer.files.empty? && answer.stderr.include?('deeply')
    said ? nil : "too_deep: the module does not say so: #{answer.inspect[0, 300]}"
  end

  # The files under [written] now, by their paths.
  def self.files_in(written)
    Dir.glob(File.join(written, '**', '*')).select { File.file?(_1) }.to_h { [_1, File.binread(_1)] }
  end

  # Each command has a directory of its own while smlmc writes, and its files are
  # known by the paths that they have in [written], which the module is given.
  def self.of_smlmc(smlmc, commands, out, written)
    waiting = Queue.new
    commands.each { waiting << _1 }
    waiting.close
    workers = Array.new([Etc.nprocessors / 2, 8].min.clamp(1..)) do
      Thread.new do
        answers = {}
        while (command = waiting.pop)
          own = File.join(out, 'smlmc', command.name)
          FileUtils.mkdir_p(own)
          words = command.words.map { _1.sub(written, own) }
          stdout, stderr, status = Open3.capture3(smlmc, *words, chdir: REPO, stdin_data: '')
          files = files_in(own).transform_keys { _1.sub(own, written) }
          answers[command.name] =
            Answer.new(status: status.exitstatus, stdout: stdout.gsub(own, written),
                       stderr: stderr.gsub(own, written), files:)
        end
        answers
      end
    end
    workers.map(&:value).reduce({}, :merge)
  end

  def self.of_module(node, page_module, commands, out)
    answers = File.join(out, 'page')
    FileUtils.mkdir_p(answers)
    list = File.join(out, 'commands.txt')
    File.write(list, commands.map { [_1.name, *_1.words].join("\t") }.join("\n"))
    argv = [node, RUNNER, page_module, list, answers, STACK_MEGABYTES.to_s]
    ran = BenchRun.attempt(BenchRun::Command.new(argv:, chdir: REPO), log: File.join(out, 'runner'), timeout: SECONDS)
    abort("page-compiler: the module's runner ended with #{ran.status || 'its time over'}") unless ran.status&.success?
    commands.to_h { |command| [command.name, read_answer(File.join(answers, "#{command.name}.json"))] }
  end

  def self.read_answer(path)
    read = JSON.parse(File.read(path))
    return read.fetch('thrown') if read.key?('thrown')

    tables, kept = read.fetch('files').partition { _1.fetch('role') == VERIFIERS_TABLE }
    files = kept.to_h { [_1.fetch('path'), Base64.strict_decode64(_1.fetch('contents'))] }
    tables.each { File.binwrite(path.sub(/\.json\z/, '.kinds'), Base64.strict_decode64(_1.fetch('contents'))) }
    Answer.new(status: read.fetch('status'), stdout: read.fetch('stdout'), stderr: read.fetch('stderr'), files:)
  end

  # Random programs that smlmc refuses would compare its words alone.
  def self.few_generated(native)
    done = native.count { |name, answer| name.start_with?('generated_') && answer.status.zero? }
    "generated: smlmc builds #{done} of the #{GENERATED} random programs, not most" if done * 2 <= GENERATED
  end

  # What the verifier says against an image of smlmc, asked with the module's table.
  def self.misjudged(verifier, name, native, out)
    table = File.join(out, 'page', "#{name}.kinds")
    image = native.files.find { |path, _| path.end_with?('.img') }
    return unless image && File.exist?(table)

    judged = File.join(out, 'judged.img')
    File.binwrite(judged, image.last)
    said, status = Open3.capture2e(verifier, '--kinds', table, 'app', judged, stdin_data: '')
    "#{name}: refused with the module's table of kinds: #{said[0, 300]}" unless status.success?
  end

  def self.compared(name, native, page)
    return "#{name}: the module threw #{page}" if page.is_a?(String)

    difference = native.difference(page)
    return "#{name}: #{difference}" if difference

    "#{name}: smlmc neither did it nor refused it: #{native.stderr[0, 300]}" unless ANSWERS.include?(native.status)
  end

  def self.run(page_module, smlmc, generator, out)
    FileUtils.rm_rf(out)
    written = File.join(out, 'written')
    FileUtils.mkdir_p(written)
    verifier = File.join(File.dirname(smlmc), 'smlm-verify')
    commands = commands(generator, out, written)
    native = of_smlmc(smlmc, commands, out, written)
    page = of_module(ENV.fetch('NODE', 'node'), page_module, [too_deep(out), *commands], out)
    differing = commands.filter_map { compared(_1.name, native.fetch(_1.name), page.fetch(_1.name)) }
    differing.concat([said_too_deep(page.fetch('too_deep')), few_generated(native)].compact)
    differing.concat(commands.filter_map { misjudged(verifier, _1.name, native.fetch(_1.name), out) })
    puts differing
    built = native.values.count { _1.status.zero? }
    puts "page-compiler: #{commands.size} commands, #{built} done and #{commands.size - built} refused by smlmc; " \
         "#{differing.size} wrong"
    differing.empty?
  end
end

if $PROGRAM_NAME == __FILE__
  abort('usage: ruby tools/check/page_compiler.rb MODULE SMLMC GENERATOR OUT') unless ARGV.size == 4
  exit PageCompiler.run(*ARGV.map { File.expand_path(_1) })
end
