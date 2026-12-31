(* Tests of Wav, Sample_rate and Mu_law, and of Sound_table over them.

   The samples are held to those of a second converter (sound_reference), which
   shares nothing with the one under test.  Every cut of a file, every size that
   its head can lie about and a float that is no number are refused.  The table is
   read from the text of a project file, and its files from a list. *)

open Wav_files

let check_text what expected actual = Alcotest.(check string) what expected actual

(* The levels of a sound are [int]s here and [int64]s there. *)
let wide = Iarray.map Int64.of_int
let narrow = Iarray.map Int64.to_int

module Mu_law = struct
  let encoded samples = Mu_law.encoded (wide samples)
end

module Sample_rate = struct
  include Sample_rate

  let converted ~rate samples = narrow (Sample_rate.converted ~rate (wide samples))
end

module Wav = struct
  include Wav

  let samples file = Result.map narrow (Wav.samples file)
end

(* {1 The law} *)

(* The place of a byte among the law's levels: 0 for rest, and one more for each
   step up. *)
let place byte =
  let bits = lnot (Char.code byte) land 0xFF in
  if bits > 0x7F then -(bits land 0x7F) else bits

(* The level of a byte, of full scale 2^31: the standard's own is of 14 bits. *)
let level byte =
  let bits = lnot (Char.code byte) land 0xFF in
  let magnitude = ((((bits land 0xF) * 2) + 33) lsl ((bits lsr 4) land 7)) - 33 in
  (if bits > 0x7F then -magnitude else magnitude) lsl 18

let encoded sample = (Mu_law.encoded (Iarray.of_list [ sample ])).[0]

let law_of_every_level () =
  for code = 0 to 0xFF do
    let byte = Char.chr code in
    (* Rest has two bytes, and the one without a sign is written. *)
    let expected = if code = 0x7F then 0xFF else code in
    Alcotest.(check int) "a level is its own byte" expected (Char.code (encoded (level byte)))
  done

(* A byte stands for the samples up to half of its own step on either side.  The
   step doubles from one segment to the next, so where two meet that is not the
   nearest level but the standard's. *)
let law_within_half_a_step () =
  let apart = (1 lsl 19) - 15 in
  for index = -4_079 to 4_079 do
    let sample = index * apart in
    let byte = encoded sample in
    let segment = (lnot (Char.code byte) lsr 4) land 7 in
    if abs (level byte - sample) > 1 lsl (segment + 18) then
      Alcotest.failf "%d is encoded as %d" sample (level byte)
  done

let law_beyond_full_scale () =
  List.iter
    (fun (sample, byte) -> Alcotest.(check int) "the greatest level" byte (Char.code (encoded sample)))
    [ (1 lsl 31, 0x80); (1 lsl 33, 0x80); (-(1 lsl 31), 0x00); (-(1 lsl 33), 0x00) ]

(* {1 The samples} *)

let converted bytes =
  match Wav.read bytes with
  | Error reason -> Error reason
  | Ok file -> (
    match Wav.samples file with
    | Error reason -> Error reason
    | Ok samples -> Ok (Mu_law.encoded (Sample_rate.converted ~rate:(Wav.rate file) samples)))

let sound bytes = match converted bytes with Ok sound -> sound | Error reason -> Alcotest.fail reason

let of_hexadecimal text =
  String.init (String.length text / 2) (fun index ->
      Char.chr (int_of_string ("0x" ^ String.sub text (2 * index) 2)))

let within_a_step expected actual =
  Alcotest.(check int) "as many samples" (String.length expected) (String.length actual);
  String.iteri
    (fun index byte ->
      let apart = abs (place byte - place actual.[index]) in
      if apart > 1 then Alcotest.failf "sample %d is %d steps from the other converter's" index apart)
    expected

let reference_case line =
  match String.split_on_char ' ' line with
  | [ name; file; expected ] ->
    Alcotest.test_case name `Quick (fun () ->
        within_a_step (of_hexadecimal expected) (sound (of_hexadecimal file)))
  | _ -> failwith "a case of the other converter is a name, a file and its bytes"

let reference_cases () =
  let text = In_channel.with_open_bin Sys.argv.(1) In_channel.input_all in
  List.map reference_case (List.filter (fun line -> line <> "") (String.split_on_char '\n' text))

let levels samples = List.map Iarray.(fun index -> get samples index) (List.init (Iarray.length samples) Fun.id)

let read_samples bytes =
  match Result.bind (Wav.read bytes) Wav.samples with
  | Ok samples -> levels samples
  | Error reason -> Alcotest.fail reason

let float_bits value = u32 (Int32.to_int (Int32.bits_of_float value) land 0xFFFF_FFFF)

(* The ends of each form, at the one scale. *)
let forms_at_one_scale () =
  let full = 1 lsl 31 in
  let check what expected ~number ~channels ~bits bytes =
    Alcotest.(check (list int)) what expected (read_samples (wav ~number ~channels ~rate:16_000 ~bits bytes))
  in
  check "8 bits" [ -full; 0; full - (1 lsl 24) ] ~number:1 ~channels:1 ~bits:8 "\x00\x80\xFF";
  check "16 bits" [ -full; full - (1 lsl 16); -65_536 ] ~number:1 ~channels:1 ~bits:16 "\x00\x80\xFF\x7F\xFF\xFF";
  check "24 bits" [ -full; full - 256; 0x12_3456 lsl 8 ] ~number:1 ~channels:1 ~bits:24
    "\x00\x00\x80\xFF\xFF\x7F\x56\x34\x12";
  check "32 bits" [ -full; full - 1 ] ~number:1 ~channels:1 ~bits:32 "\x00\x00\x00\x80\xFF\xFF\xFF\x7F";
  check "floats" [ full; -full; full / 2; 0; 0; 1; 0 ] ~number:3 ~channels:1 ~bits:32
    (String.concat ""
       (List.map float_bits [ 1.0; -1.0; 0.5; 0.0; -0.0; Float.ldexp 1.0 (-31); Float.ldexp 1.0 (-140) ]));
  check "a mean" [ 1 lsl 24; -(1 lsl 23) ] ~number:1 ~channels:2 ~bits:8 "\x81\x81\x00\xFF"

let constant_stays () =
  List.iter
    (fun rate ->
      let level = 12_345 in
      let samples = Iarray.init (rate / 10) (fun _ -> level lsl 16) in
      let result = Sample_rate.converted ~rate samples in
      let middle = Iarray.get result (Iarray.length result / 2) in
      if abs (middle - (level lsl 16)) > 1 then
        Alcotest.failf "a constant level of a rate of %d becomes %d" rate middle)
    [ 8_000; 11_025; 22_050; 44_100; 47_999; 48_000 ]

(* Beside a sound there is silence: at its first and its last instant the samples
   of one side alone count, half of all the weights and half of the middle's own.
   That one is 23 parts of the 75 that all come to. *)
let silence_beside () =
  let level = 1 lsl 30 in
  let result = Sample_rate.converted ~rate:48_000 (Iarray.init 4_801 (fun _ -> level)) in
  let expected = level * (75 + 23) / (2 * 75) in
  List.iter
    (fun index ->
      if abs (Iarray.get result index - expected) > level / 1_000 then
        Alcotest.failf "sample %d is %d and not near %d" index (Iarray.get result index) expected)
    [ 0; Iarray.length result - 1 ]

let lengths () =
  List.iter
    (fun (rate, count, expected) ->
      Alcotest.(check int) "stated" expected (Sample_rate.length ~rate count);
      let result = Sample_rate.converted ~rate (Iarray.init count (fun _ -> 0)) in
      Alcotest.(check int) "made" expected (Iarray.length result))
    [ (8_000, 1, 2); (48_000, 1, 1); (48_000, 3, 1); (48_000, 4, 2); (44_100, 441, 160); (16_000, 5, 5) ]

let same_twice () =
  List.iter (fun (name, bytes) -> Alcotest.(check string) name (sound bytes) (sound bytes)) corpus

(* {1 What is refused} *)

let refused bytes =
  match converted bytes with
  | Ok _ -> Alcotest.fail "the file is read"
  | Error reason -> reason

let every_cut () =
  List.iter
    (fun (name, bytes) ->
      for length = 0 to String.length bytes - 1 do
        match converted (String.sub bytes 0 length) with
        | Ok _ -> Alcotest.failf "%s is read when it is cut to %d bytes" name length
        | Error _ -> ()
      done)
    corpus

let good_format = format ~number:1 ~channels:1 ~rate:16_000 ~bits:16
let good_data = chunk "data" "\x01\x00\x02\x00"
let command =
  "this command, with the two names filled in, makes a WAV of it that is read: ffmpeg -i OLD -ac 1 -ar \
   16000 NEW.wav"
let no_wav = "is not a WAV file: if it is a recording of another sort, " ^ command
let command = "; " ^ command
let damaged what = "is damaged, since " ^ what ^ ": save it again from the program that made it"

let refusals =
  let of_format ~number ~channels ~rate ~bits = riff [ format ~number ~channels ~rate ~bits; good_data ] in
  let usual form = "is " ^ form ^ " and not a WAV of the usual form" ^ command in
  let no_length =
    "does not say how long it is, as one that a program wrote to a pipe and not to a file" ^ command
  in
  let longer = damaged "one of its parts is longer than the file" in
  [ ("nothing", "", "is empty");
    ("a text", "hello, world", no_wav);
    ("a text of two bytes a letter", "\xFF\xFEh\x00", no_wav);
    ("a film", "RIFF" ^ u32 4 ^ "AVI ", no_wav);
    ("an MP3 with a head", "ID3\x04\x00", usual "an MP3");
    ("an MP3 without", "\xFF\xFB\x90\x64", usual "an MP3");
    ("an Ogg", "OggS\x00\x02", usual "an Ogg file");
    ("a FLAC", "fLaC\x00\x00", usual "a FLAC file");
    ("an AIFF", "FORM\x00\x00\x00\x04AIFF", usual "an AIFF file");
    ("an M4A", "\x00\x00\x00\x1CftypM4A ", usual "an MPEG-4 file, as an M4A is");
    ("a long WAV", "RF64" ^ u32 0xFFFF_FFFF ^ "WAVE", usual "a WAV of a rare form");
    ( "the size of a stream",
      "RIFF" ^ u32 0xFFFF_FFFF ^ "WAVE" ^ good_format ^ good_data,
      no_length );
    ("no size", "RIFF" ^ u32 0 ^ "WAVE" ^ good_format ^ good_data, no_length);
    ( "a size beyond the file",
      "RIFF" ^ u32 0xFFFF_FFF0 ^ "WAVE",
      "is cut short, since it says that it has 4294967288 bytes and has 12: copy it again, or save it again \
       from the program that made it" );
    ("a size within the head", "RIFF" ^ u32 3 ^ "WAVE", damaged "it says that it is shorter than its own head");
    ( "an extensible form of another maker",
      riff
        [ String.map (fun c -> if c = '\x9B' then '\x9C' else c)
            (extensible_format ~number:1 ~channels:1 ~rate:16_000 ~bits:16);
          good_data ],
      "has samples in a form that is not read" ^ command );
    ("a chunk of the greatest size", riff [ good_format; "data" ^ u32 0xFFFF_FFFF ^ "\x01\x00" ], longer);
    ("a chunk one byte too long", riff [ good_format; "data" ^ u32 5 ^ "\x01\x00\x02\x00" ], longer);
    ("half a chunk's head", riff [ good_format; good_data; "LIST" ], damaged "it ends within the head of one of its parts");
    ("no format", riff [ good_data ], damaged "it does not say what its samples are");
    ("no samples' chunk", riff [ good_format ], damaged "it has no part with samples");
    ("two formats", riff [ good_format; good_format; good_data ], damaged "what its samples are stands in it twice");
    ("two of samples", riff [ good_format; good_data; good_data ], damaged "the part with its samples stands in it twice");
    ("a short format", riff [ chunk "fmt " (String.make 14 '\001'); good_data ], damaged "it says too little of what its samples are");
    ( "a short extensible format",
      riff [ chunk "fmt " (u16 0xFFFE ^ String.make 16 '\000'); good_data ],
      damaged "it says too little of what its samples are" );
    ("no sample", riff [ good_format; chunk "data" "" ], "has no samples: record it again, or save it again");
    ("half a sample", riff [ good_format; chunk "data" "\x01\x00\x02" ], damaged "it ends within a sample");
    ("no channel", of_format ~number:1 ~channels:0 ~rate:16_000 ~bits:16, "has 0 channels, and one or two are read" ^ command);
    ("six channels", of_format ~number:1 ~channels:6 ~rate:16_000 ~bits:16, "has 6 channels, and one or two are read" ^ command);
    ("no rate", of_format ~number:1 ~channels:1 ~rate:0 ~bits:16, "has 0 samples a second, and from 8000 to 48000 are read" ^ command);
    ("too low a rate", of_format ~number:1 ~channels:1 ~rate:7_999 ~bits:16, "has 7999 samples a second, and from 8000 to 48000 are read" ^ command);
    ("too high a rate", of_format ~number:1 ~channels:1 ~rate:96_000 ~bits:16, "has 96000 samples a second, and from 8000 to 48000 are read" ^ command);
    ("12 bits", of_format ~number:1 ~channels:1 ~rate:16_000 ~bits:12, "has samples of 12 bits, and those of 8, 16, 24 and 32 are read" ^ command);
    ("floats of 64 bits", of_format ~number:3 ~channels:1 ~rate:16_000 ~bits:64, "has floats of 64 bits, and those of 32 are read" ^ command);
    ("a packed form", of_format ~number:2 ~channels:1 ~rate:16_000 ~bits:4, "has samples that are packed in a form of their own (number 2 of WAV's list)" ^ command);
    ( "a frame of another size",
      riff [ chunk "fmt " (u16 1 ^ u16 1 ^ u32 16_000 ^ u32 32_000 ^ u16 4 ^ u16 16); good_data ],
      damaged "what it says of its samples does not agree" ) ]

let refusal_case (name, bytes, expected) =
  Alcotest.test_case name `Quick (fun () -> check_text name expected (refused bytes))

let floats_out_of_place () =
  let file ~at bits =
    let sample index = if index = at then u32 bits else u32 0 in
    wav ~number:3 ~channels:2 ~rate:8_000 ~bits:32 (String.concat "" (List.init 40_000 sample))
  in
  let no_number = "has a sample that is no number: save it again as 16-bit WAV. It stands at " in
  let too_loud = "is louder than full scale: make it quieter in the program that made it. It is first so at " in
  List.iter
    (fun (at, bits, expected) -> check_text "the place" expected (refused (file ~at bits)))
    [ (0, 0x7FC0_0000, no_number ^ "0.000 seconds, sample 1");
      (20_009, 0xFF80_0001, no_number ^ "1.250 seconds, sample 10005");
      (39_999, 0x7F80_0000, no_number ^ "2.499 seconds, sample 20000");
      (16_000, 0x3F80_0001, too_loud ^ "1.000 seconds, sample 8001");
      (16_001, 0xFF7F_FFFF, too_loud ^ "1.000 seconds, sample 8001") ]

(* {1 The table} *)

let absent ~path:_ ~limit:_ = Libraries.Absent

(* A reader of the files of a list, which refuses a longer one, as smlmc's does. *)
let reader files ~path ~limit =
  match List.assoc_opt path files with
  | None -> Libraries.Absent
  | Some bytes when String.length bytes > limit -> Refused (Printf.sprintf "it is larger than %d bytes" limit)
  | Some bytes -> Contents bytes

let table reader text =
  Result.bind (Toml_table.read Sound_table.of_top ~path:"p.toml" text) (Sound_table.converted ~libraries:Sound_project.libraries reader)
  |> Result.map_error (fun ({ text; place = _ } : Toml_table.refused) -> text)

let names_and_bytes = List.map (fun ({ name; bytes } : Sound_table.sound) -> (name, bytes))
let answer = Alcotest.(result (list (pair string string)) string)

let tables_that_are_read () =
  let short = mono_16 ~rate:16_000 [ 0; 1_000; 0x8000 ] in
  let files = [ ("doorbell.wav", short); ("more/a b.wav", short); ("./c.wav", short) ] in
  let check what expected text =
    Alcotest.check answer what (Ok expected) (Result.map names_and_bytes (table (reader files) text))
  in
  let bytes = sound short in
  check "no table" [] "";
  check "an empty one" [] "[sounds]\n";
  check "in the order of the file"
    [ ("doorbell", bytes); ("again", bytes); ("b'", bytes); ("c", bytes) ]
    "[sounds]\ndoorbell = \"doorbell.wav\"\nagain = \"doorbell.wav\"\n\"b'\" = \"more/a b.wav\"\nc = \"./c.wav\"\n"

let table_refusals =
  let line text = "[sounds]\n" ^ text ^ "\n" in
  let at = "p.toml:2:1: [sounds] " in
  let no_name =
    " is no name that a program can give a value: letters, digits, _ and ' from a letter on, and no reserved \
     word, operator or built-in constructor"
  in
  let climbs =
    "a: the path goes up with .., and a sound lies in the directory of the project file or below it: copy the \
     file there"
  in
  let from_root =
    "a: the path begins at the root, and it is to begin at the directory of the project file, so that the \
     program builds in another place too"
  in
  [ ("a reserved word", line "val = \"a.wav\"", at ^ "val" ^ no_name);
    ("a number", line "5 = \"a.wav\"", at ^ "5" ^ no_name);
    ("a dash", line "door-bell = \"a.wav\"", at ^ "door-bell" ^ no_name);
    ("no string", line "a = 5", at ^ "a is not a string");
    ("no path", line "a = \"\"", at ^ "a names no file");
    ("the root", line "a = \"/etc/a.wav\"", at ^ from_root);
    ("a parent", line "a = \"../a.wav\"", at ^ climbs);
    ("a parent further on", line "a = \"b/../../a.wav\"", at ^ climbs);
    ("an empty part", line "a = \"b//a.wav\"", at ^ "a: the path has two / in a row, or one at its end");
    ("a directory", line "a = \"b/\"", at ^ "a: the path has two / in a row, or one at its end");
    ("the character 0", line "a = \"a\\u0000.wav\"", at ^ "a: the path holds the character 0, which no file's name can have");
    ( "a file that is not there",
      line "a = \"~/a.wav\"",
      at ^ "a: the file ~/a.wav is not there: a path begins at the directory of the project file" );
    ("no table", "sounds = 5\n", "p.toml:1:1: sounds is not a table: write [sounds] and its lines under it") ]

let table_refusal_case (name, text, expected) =
  Alcotest.test_case name `Quick (fun () ->
      Alcotest.check answer name (Error expected) (Result.map names_and_bytes (table absent text)))

(* [count] silent samples of 16 bits, 16,000 a second. *)
let silence ?(chunks = []) count =
  riff
    ((format ~number:1 ~channels:1 ~rate:16_000 ~bits:16 :: chunks)
    @ [ chunk "data" (String.make (2 * count) '\000') ])

let lines names = "[sounds]\n" ^ String.concat "" (List.map (fun name -> Printf.sprintf "%s = \"%s.wav\"\n" name name) names)

let bounds () =
  let refused what expected names files =
    match table (reader files) (lines names) with
    | Ok _ -> Alcotest.failf "%s is read" what
    | Error reason -> check_text what expected reason
  in
  let read what names files =
    match table (reader files) (lines names) with
    | Ok sounds ->
      let bytes = List.fold_left (fun sum ({ bytes; _ } : Sound_table.sound) -> sum + String.length bytes) 0 sounds in
      Alcotest.(check bool) what true (bytes <= Slot.greatest_capacity)
    | Error reason -> Alcotest.fail reason
  in
  let most = 262_136 and all = Slot.greatest_capacity in
  Alcotest.(check int) "the longest byte string" most Sound_table.most_samples;
  read "the longest sound" [ "a" ] [ ("a.wav", silence most) ];
  refused "a longer one"
    "p.toml:2:1: [sounds] a: the file a.wav lasts 16.4 seconds, and a sound lasts at most 16.3: cut it shorter"
    [ "a" ]
    [ ("a.wav", silence (most + 1)) ];
  let rest = [ ("a.wav", silence most); ("b.wav", silence (all - most)); ("c.wav", silence 1) ] in
  read "the most of all" [ "a"; "b" ] rest;
  refused "one sample more"
    "p.toml:4:1: [sounds] c: the sounds of [sounds] up to this one last 16.4 seconds, and no board has room for \
     more than 16.3: remove one or cut one shorter"
    [ "a"; "b"; "c" ] rest;
  (* Files that are all chunks which nobody reads. *)
  let padded = silence ~chunks:[ chunk "LIST" (String.make (Wav.max_bytes / 2) ' ') ] 1 in
  read "large files" [ "a" ] [ ("a.wav", padded) ];
  refused "large files together"
    (Printf.sprintf
       "p.toml:3:1: [sounds] b: the files of [sounds] up to this one have %d bytes, and at most 16777216 are read"
       (2 * String.length padded))
    [ "a"; "b" ]
    [ ("a.wav", padded); ("b.wav", padded) ]

(* A file at fault is told before any is converted: the first here holds a float
   that is no number, which only its conversion finds. *)
let heads_before_samples () =
  let files =
    [ ("a.wav", wav ~number:3 ~channels:1 ~rate:16_000 ~bits:32 (u32 0x7FC0_0000)); ("b.wav", "") ]
  in
  Alcotest.check answer "the second file" (Error "p.toml:3:1: [sounds] b: the file b.wav is empty")
    (Result.map names_and_bytes (table (reader files) (lines [ "a"; "b" ])))

let () =
  let case name test = Alcotest.test_case name `Quick test in
  Alcotest.run "sound" ~argv:[| "test_sound" |]
    [ ( "the law",
        [ case "every level" law_of_every_level; case "half a step" law_within_half_a_step;
          case "beyond full scale" law_beyond_full_scale ] );
      ("another converter", reference_cases ());
      ( "samples",
        [ case "every form at one scale" forms_at_one_scale; case "a constant level" constant_stays;
          case "silence beside a sound" silence_beside;
          case "lengths" lengths; case "the same bytes twice" same_twice ] );
      ( "refused",
        case "every cut" every_cut :: case "floats" floats_out_of_place :: List.map refusal_case refusals );
      ( "the table",
        case "read" tables_that_are_read :: case "bounds" bounds
        :: case "heads before samples" heads_before_samples
        :: List.map table_refusal_case table_refusals ) ]
