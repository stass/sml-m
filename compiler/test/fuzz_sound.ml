(* Fuzz targets of the readers of a sound: Wav over the bytes of a file, and
   Sound_table over the paths of a project file.

   The first starts from files that are read (Wav_files.corpus) and changes,
   removes, repeats and cuts bytes of them, most often in the head, where the sizes
   stand.  Each file is answered without raising: refused in one line of printable
   ASCII, or converted to as many samples as its head promises, twice the same.
   The second puts any text in the place of a path, and no file is asked for that
   lies outside the project's directory.  The random states have fixed seeds;
   QCHECK_LONG=1 runs each a hundred times as long. *)

module Gen = QCheck2.Gen

let ( let* ) = Gen.( let* )

let is_ascii_line = String.for_all (fun c -> c >= ' ' && c <= '~')

(* {1 Files} *)

(* A number that a size, a rate or a count can lie with. *)
let number_gen =
  Gen.oneof
    [ Gen.oneof_list [ 0; 1; 2; 3; 7; 8; 15; 16; 0x7FFF_FFFF; 0x8000_0000; 0xFFFF_FFF8; 0xFFFF_FFFF ];
      Gen.int_range 0 200; Gen.int_range 0 0xFFFF_FFFF ]

(* A place of [length] bytes, the first sixty more often than the rest. *)
let place_gen length =
  Gen.oneof [ Gen.int_range 0 (min 60 length); Gen.int_range 0 length ]

(* [bytes] with those from [at] on replaced by [text], as far as they go. *)
let overwritten bytes at text =
  String.mapi
    (fun index byte -> if index >= at && index < at + String.length text then text.[index - at] else byte)
    bytes

let changed_gen bytes =
  let length = String.length bytes in
  let* at = place_gen length in
  let* other = place_gen length in
  let first = min at other and last = max at other in
  let before = String.sub bytes 0 at and after = String.sub bytes at (length - at) in
  Gen.oneof
    [ Gen.map (fun byte -> overwritten bytes at (String.make 1 byte)) Gen.char;
      Gen.map (fun number -> overwritten bytes at (Wav_files.u32 number)) number_gen;
      Gen.map (fun number -> overwritten bytes at (Wav_files.u16 (number land 0xFFFF))) number_gen;
      Gen.map (fun text -> before ^ text ^ after) (Gen.string_size (Gen.int_range 0 12));
      Gen.return before;
      Gen.return (String.sub bytes 0 first ^ String.sub bytes last (length - last));
      Gen.return (String.sub bytes 0 last ^ String.sub bytes first (length - first)) ]

(* The size of the whole is mostly set right again, or little behind it would be
   looked at. *)
let sized_gen bytes =
  if String.length bytes < 8 then Gen.return bytes
  else
    let right = overwritten bytes 4 (Wav_files.u32 (String.length bytes - 8)) in
    Gen.oneof_weighted [ (4, Gen.return right); (1, Gen.return bytes) ]

let file_gen =
  let* _, bytes = Gen.oneof_list Wav_files.corpus in
  let* changes = Gen.int_range 1 4 in
  let rec changed bytes = function
    | 0 -> sized_gen bytes
    | left ->
      let* bytes = changed_gen bytes in
      changed bytes (left - 1)
  in
  Gen.oneof_weighted [ (30, changed bytes changes); (1, Gen.string_size (Gen.int_range 0 80)) ]

let converts file =
  match Wav.samples file with
  | Error reason -> is_ascii_line reason
  | Ok samples ->
    let rate = Wav.rate file in
    let sound () = Mu_law.encoded (Sample_rate.converted ~rate samples) in
    let bytes = sound () in
    Iarray.length samples = Wav.count file
    && String.length bytes = Sample_rate.length ~rate (Wav.count file)
    && String.equal bytes (sound ())

let answered bytes =
  match Wav.read bytes with
  | Error reason -> is_ascii_line reason
  | Ok file -> Wav.count file > 0 && Wav.count file <= String.length bytes && converts file

(* {1 Paths} *)

let path_gen =
  let part =
    Gen.oneof [ Gen.oneof_list [ ".."; "."; ""; "a"; "a.wav"; "~"; "...";  "\\"; "\000"; "C:" ]; Gen.string_size (Gen.int_range 0 6) ]
  in
  Gen.map (String.concat "/") (Gen.list_size (Gen.int_range 1 5) part)

let stays_inside path =
  let parts = String.split_on_char '/' path in
  Filename.is_relative path && not (List.mem ".." parts) && not (String.contains path '\000')

let asks_inside path =
  let asked = ref [] in
  let reader ~path ~limit:_ =
    asked := path :: !asked;
    Libraries.Absent
  in
  let text = Printf.sprintf "[sounds]\na = %s\n" (Toml_table.spelled_text path) in
  let answer =
    Result.bind (Toml_table.read Sound_table.of_top ~path:"p.toml" text) (Sound_table.converted ~libraries:Sound_project.libraries reader)
  in
  List.for_all stays_inside !asked
  && match answer with Ok _ -> false | Error { Toml_table.text = reason; _ } -> is_ascii_line reason

let target ~name ~count ~seed gen property =
  QCheck_alcotest.to_alcotest
    ~rand:(Random.State.make [| seed |])
    (QCheck2.Test.make ~name ~count ~long_factor:100 ~print:String.escaped gen property)

(* Every file that the first target starts from is read, so that its changes are
   what is refused. *)
let corpus_is_read () =
  List.iter
    (fun (name, bytes) ->
      match Wav.read bytes with
      | Ok _ -> ()
      | Error reason -> Alcotest.failf "%s %s" name reason)
    Wav_files.corpus

let () =
  Alcotest.run "fuzz sound"
    [ ( "targets",
        [ Alcotest.test_case "the files to start from" `Quick corpus_is_read;
          target ~name:"any file is answered" ~count:4_000 ~seed:157 file_gen answered;
          target ~name:"no path leads out of the project" ~count:5_000 ~seed:163 path_gen asks_inside ] ) ]
