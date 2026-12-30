(* Sound_table: see the interface.

   Three steps, each over every line before the next begins: the names and the
   paths, the files with their heads, and the conversion.  The bounds on the bytes
   of the files and on the samples of the sounds are judged in the second, so the
   third converts no more than they allow.

   Entry points: [of_top] and [converted]. *)

open Toml_table

type line = { name : string; path : string }
type t = { table : Toml_table.t; lines : line list }
type sound = Recorded_sounds.t = { name : string; bytes : string }

let key = "sounds"
let header = "[sounds]"

(* A vector's object has its count in one of its words. *)
let most_samples = (Image.element_payload_words - 1) * Image.word_bytes

(* {1 The names and the paths} *)

let judge_name table name =
  if not (Initial.bindable name) then
    refuse_key table name
      " is no name that a program can give a value: letters, digits, _ and ' from a letter on, and \
       no reserved word, operator or built-in constructor"

let judge_path table name path =
  let parts = String.split_on_char '/' path in
  if String.equal path "" then refuse_key table name " names no file";
  if String.starts_with ~prefix:"/" path then
    refuse_key table name
      ": the path begins at the root, and it is to begin at the directory of the project file, so \
       that the program builds in another place too";
  if List.mem ".." parts then
    refuse_key table name
      ": the path goes up with .., and a sound lies in the directory of the project file or below \
       it: copy the file there";
  if List.mem "" parts then refuse_key table name ": the path has two / in a row, or one at its end";
  if String.contains path '\000' then
    refuse_key table name ": the path holds the character 0, which no file's name can have"

let line table name =
  judge_name table name;
  let path = text table name in
  judge_path table name path;
  { name; path }

let of_top top =
  if not (states top key) then { table = absent top ~header; lines = [] }
  else
    match table top key ~header with
    | None -> refuse_key top key " is not a table: write %s and its lines under it" header
    | Some table -> { table; lines = List.map (line table) (keys table) }

(* {1 The files} *)

(* A line whose file was judged. *)
type sound_file = { line : line; file : Wav.t }

let refuse_file table (line : line) reason =
  refuse_key table line.name ": the file %s %s" (shown line.path) reason

let contents (reader : Libraries.reader) table (line : line) =
  match reader ~path:line.path ~limit:Wav.max_bytes with
  | Contents bytes -> bytes
  | Absent ->
    refuse_file table line
      "is not there: a path begins at the directory of the project file"
  | Refused reason -> refuse_file table line ("cannot be read: " ^ reason)

let in_seconds tenths = Printf.sprintf "%d.%d" (tenths / 10) (tenths mod 10)

(* A bound is shown rounded down and what is over it rounded up, so the two never
   look the same. *)
let seconds_over samples = in_seconds (((samples * 10) + Sample_rate.per_second - 1) / Sample_rate.per_second)
let seconds_at_most samples = in_seconds (samples * 10 / Sample_rate.per_second)

let length_of file = Sample_rate.length ~rate:(Wav.rate file) (Wav.count file)

(* What the lines before one take of what all may take. *)
type taken = { file_bytes : int; samples : int }

let with_file table (line : line) ~taken bytes =
  let file_bytes = taken.file_bytes + String.length bytes in
  if file_bytes > Wav.max_bytes then
    refuse_key table line.name ": the files of %s up to this one have %d bytes, and at most %d are read"
      header file_bytes Wav.max_bytes;
  match Wav.read bytes with
  | Error reason -> refuse_file table line reason
  | Ok file ->
    let length = length_of file in
    if length > most_samples then
      refuse_file table line
        (Printf.sprintf "lasts %s seconds, and a sound lasts at most %s: cut it shorter" (seconds_over length)
           (seconds_at_most most_samples));
    let samples = taken.samples + length in
    if samples > Slot.greatest_capacity then
      refuse_key table line.name
        ": the sounds of %s up to this one last %s seconds, and no board has room for more than %s: \
         remove one or cut one shorter"
        header (seconds_over samples)
        (seconds_at_most Slot.greatest_capacity);
    (file, { file_bytes; samples })

let sound_files reader { table; lines } =
  let with_line (files, taken) line =
    let file, taken = with_file table line ~taken (contents reader table line) in
    ({ line; file } :: files, taken)
  in
  let files, _ = List.fold_left with_line ([], { file_bytes = 0; samples = 0 }) lines in
  List.rev files

(* {1 The conversion} *)

let sound table { line; file } =
  match Wav.samples file with
  | Error reason -> refuse_file table line reason
  | Ok samples ->
    let samples = Sample_rate.converted ~rate:(Wav.rate file) samples in
    { name = line.name; bytes = Mu_law.encoded samples }

let names { lines; _ } = List.map (fun (line : line) -> line.name) lines

let files { lines; _ } = List.map (fun (line : line) -> line.path) lines

(* The library comes first: a person who lacks it learns that before anything of a
   file. *)
let refuse_without_library libraries { table; lines } =
  if lines <> [] && not (Libraries.names_library libraries Recorded_sounds.library) then
    let needs = "needs the library sound, which plays its files" in
    match Libraries.adding libraries Recorded_sounds.library with
    | Some line -> refuse table "%s: %s" needs line
    | None ->
      refuse table "%s, and this smlmc does not have it: take %s and its lines out" needs header

let converted ~libraries reader sounds =
  Toml_table.judged (fun () ->
      refuse_without_library libraries sounds;
      List.map (sound sounds.table) (sound_files reader sounds))

(* {1 What a person reads} *)

let line_for libraries file name =
  let has_library =
    Libraries.names_library libraries Recorded_sounds.library
    || Option.is_some (Libraries.adding libraries Recorded_sounds.library)
  in
  if String.equal name Recorded_sounds.structure && Source_text.owner file = Program && has_library then
    Some
      (Printf.sprintf
         "the project file makes it of sound files, each named by a line such as `doorbell = \
          \"doorbell.wav\"` under %s"
         header)
  else None

let described { name; bytes } ~in_image =
  let count = String.length bytes in
  Printf.sprintf "%s: %s seconds, %d bytes%s" name (seconds_over count) count
    (if in_image then "" else ", not in the image: nothing that runs on the board reads it")
