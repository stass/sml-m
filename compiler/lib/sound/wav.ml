(* Wav: see the interface.

   A WAV is a head of twelve bytes, "RIFF", a size and "WAVE", and then chunks,
   each a name of four bytes, a size, so many bytes, and one more where that is
   odd.  The chunk "fmt " says what the samples are, "data" holds them, and any
   other is passed over.  All numbers are little-endian.

   [read] walks the chunks once, and no byte is taken from a place that was not
   measured against the end of the file.  Entry points: [read], then [samples].
   Caller: Sound_table. *)

(* A sample's form: a whole number of so many bits, or a float of 32. *)
type form = Whole_8 | Whole_16 | Whole_24 | Whole_32 | Float_32

type t = {
  bytes : string;
  start : int;  (* of the samples *)
  count : int;  (* of one channel *)
  channels : int;
  form : form;
  rate : int;
}

exception Refused of string

let refuse format = Printf.ksprintf (fun reason -> raise (Refused reason)) format

let max_bytes = 16 * 1024 * 1024

let rate file = file.rate
let count file = file.count

(* The command names no file of the project: a path is text that another person
   may have written, and a command is pasted into a shell. *)
let command =
  "this command, with the two names filled in, makes a WAV of it that is read: ffmpeg -i OLD -ac 1 \
   -ar 16000 NEW.wav"

let refuse_with_command format =
  Printf.ksprintf
    (fun reason -> refuse "%s; %s" reason command)
    format

(* {1 What is no WAV} *)

let has_at bytes at text =
  at + String.length text <= String.length bytes
  && String.equal (String.sub bytes at (String.length text)) text

(* A frame of an MP3 without a head begins with eleven set bits, and has two
   bits further on that tell its layer: 1 there is layer III, which an MP3 is. *)
let begins_with_mp3_frame bytes =
  String.length bytes >= 2
  && Char.code bytes.[0] = 0xFF
  && Char.code bytes.[1] land 0xE0 = 0xE0
  && Char.code bytes.[1] land 0x06 = 0x02

let known_form bytes =
  let begins = has_at bytes 0 in
  if begins "ID3" || begins_with_mp3_frame bytes then Some "an MP3"
  else if begins "OggS" then Some "an Ogg file"
  else if begins "fLaC" then Some "a FLAC file"
  else if begins "FORM" then Some "an AIFF file"
  else if begins "caff" then Some "a CAF file"
  else if begins "RF64" || begins "RIFX" then Some "a WAV of a rare form"
  else if has_at bytes 4 "ftyp" then Some "an MPEG-4 file, as an M4A is"
  else None

let refuse_foreign bytes =
  match known_form bytes with
  | _ when String.equal bytes "" -> refuse "is empty"
  | Some form -> refuse_with_command "is %s and not a WAV of the usual form" form
  | None -> refuse "is not a WAV file: if it is a recording of another sort, %s" command

(* {1 Numbers} *)

open Wide

let u16 = String.get_uint16_le
let u32 bytes at = Int64.logand (Int64.of_int32 (String.get_int32_le bytes at)) 0xFFFF_FFFFL

(* {1 Chunks} *)

type place = { at : int; size : int }
type chunks = { format : place option; data : place option }

let riff_head_bytes = 12
let chunk_head_bytes = 8

let refuse_damaged what = refuse "is damaged, since %s: save it again from the program that made it" what

let refuse_cut ~stated ~there =
  refuse
    "is cut short, since it says that it has %Ld bytes and has %d: copy it again, or save it again \
     from the program that made it"
    stated there

(* The first chunk of its name, and a second one refused. *)
let only found chunk ~what =
  match found with
  | None -> Some chunk
  | Some _ -> refuse_damaged (what ^ " stands in it twice")

(* The two chunks that count, of those from [at] to [last].  Each step goes
   forward by a chunk's head at the least. *)
let rec chunks bytes ~at ~last found =
  if at = last then found
  else begin
    if last - at < chunk_head_bytes then refuse_damaged "it ends within the head of one of its parts";
    let first = at + chunk_head_bytes and size = u32 bytes (at + 4) in
    if Int64.compare size (Int64.of_int (last - first)) > 0 then
      refuse_damaged "one of its parts is longer than the file";
    let chunk = { at = first; size = Int64.to_int size } in
    let found =
      if has_at bytes at "fmt " then
        { found with format = only found.format chunk ~what:"what its samples are" }
      else if has_at bytes at "data" then
        { found with data = only found.data chunk ~what:"the part with its samples" }
      else found
    in
    (* Some programs leave out the byte that makes the last chunk even, and do
       not count it in the size of the whole either. *)
    let next = min last (chunk.at + chunk.size + (chunk.size land 1)) in
    chunks bytes ~at:next ~last found
  end

(* A program that writes to a pipe cannot go back to the size at the beginning,
   and leaves this there, or 0. *)
let unknown_size = 0xFFFF_FFFFL

(* Where the chunks end.  What follows is no part of the WAV. *)
let end_of_chunks bytes =
  let there = String.length bytes in
  let is_wav = has_at bytes 0 "RIFF" && (there < riff_head_bytes || has_at bytes 8 "WAVE") in
  if not is_wav then refuse_foreign bytes;
  if there < riff_head_bytes then refuse "is cut short: it has %d bytes" there;
  let size = u32 bytes 4 in
  if List.exists (Int64.equal size) [ 0L; unknown_size ] then
    refuse_with_command
      "does not say how long it is, as one that a program wrote to a pipe and not to a file";
  let stated = size +| Int64.of_int chunk_head_bytes in
  if Int64.compare stated (Int64.of_int there) > 0 then refuse_cut ~stated ~there;
  let stated = Int64.to_int stated in
  if stated < riff_head_bytes then refuse_damaged "it says that it is shorter than its own head";
  stated

(* {1 The format} *)

let whole_numbers = 1
let floats = 3
let extensible = 0xFFFE

(* A format of the extensible form names its own at a place further on, as the
   first two bytes of an identifier whose others are these. *)
let identifier_end = "\x00\x00\x00\x00\x10\x00\x80\x00\x00\xAA\x00\x38\x9B\x71"

let least_format_bytes = 16
let extensible_format_bytes = 40

let coding bytes { at; size } =
  let stated = u16 bytes at in
  if stated <> extensible then stated
  else begin
    if size < extensible_format_bytes then refuse_damaged "it says too little of what its samples are";
    if not (has_at bytes (at + 26) identifier_end) then
      refuse_with_command "has samples in a form that is not read";
    u16 bytes (at + 24)
  end

let form_of ~coding ~bits =
  if coding = whole_numbers then
    match bits with
    | 8 -> Whole_8
    | 16 -> Whole_16
    | 24 -> Whole_24
    | 32 -> Whole_32
    | _ -> refuse_with_command "has samples of %d bits, and those of 8, 16, 24 and 32 are read" bits
  else if coding = floats then begin
    if bits <> 32 then refuse_with_command "has floats of %d bits, and those of 32 are read" bits;
    Float_32
  end
  else
    refuse_with_command "has samples that are packed in a form of their own (number %d of WAV's list)" coding

let sample_bytes = function Whole_8 -> 1 | Whole_16 -> 2 | Whole_24 -> 3 | Whole_32 | Float_32 -> 4

let refuse_rate rate =
  refuse_with_command "has %Ld samples a second, and from %d to %d are read" rate Sample_rate.least
    Sample_rate.most

(* The file whose chunks these are, or a refusal of what its format says or of
   samples that do not fit it. *)
let judged_format bytes format data =
  if format.size < least_format_bytes then refuse_damaged "it says too little of what its samples are";
  let bits = u16 bytes (format.at + 14) in
  let form = form_of ~coding:(coding bytes format) ~bits in
  let channels = u16 bytes (format.at + 2) in
  if channels <> 1 && channels <> 2 then
    refuse_with_command "has %d channels, and one or two are read" channels;
  let rate = u32 bytes (format.at + 4) in
  if
    Int64.compare rate (Int64.of_int Sample_rate.least) < 0
    || Int64.compare rate (Int64.of_int Sample_rate.most) > 0
  then refuse_rate rate;
  let rate = Int64.to_int rate in
  let frame_bytes = channels * sample_bytes form in
  if u16 bytes (format.at + 12) <> frame_bytes then
    refuse_damaged "what it says of its samples does not agree";
  if data.size = 0 then refuse "has no samples: record it again, or save it again";
  if data.size mod frame_bytes <> 0 then refuse_damaged "it ends within a sample";
  { bytes; start = data.at; count = data.size / frame_bytes; channels; form; rate }

let judged bytes =
  let last = end_of_chunks bytes in
  match chunks bytes ~at:riff_head_bytes ~last { format = None; data = None } with
  | { format = Some format; data = Some data } -> judged_format bytes format data
  | { format = None; data = _ } -> refuse_damaged "it does not say what its samples are"
  | { format = Some _; data = None } -> refuse_damaged "it has no part with samples"

let read bytes =
  match judged bytes with
  | file -> Ok file
  | exception Refused reason -> Error reason

(* {1 The samples} *)

let full_scale_bits = 31

let refuse_float file ~frame what =
  let seconds = frame / file.rate and rest = frame mod file.rate in
  refuse "%s at %d.%03d seconds, sample %d" what seconds (rest * 1000 / file.rate) (frame + 1)

(* The bits of the floats 1 and infinity.  Without the sign, the floats that are
   no number are above that of infinity, and the others stand in their order. *)
let float_one = 0x3F80_0000l
let float_infinity = 0x7F80_0000l
let fraction_bits = 23

(* A float is its fraction, with a leading 1, at the scale of its exponent.  One
   too small to have that 1 is nothing at this scale. *)
let float_sample file ~frame bits =
  let magnitude = Int32.logand bits 0x7FFF_FFFFl in
  if Int32.compare magnitude float_infinity >= 0 then
    refuse_float file ~frame "has a sample that is no number: save it again as 16-bit WAV. It stands";
  if Int32.compare magnitude float_one > 0 then
    refuse_float file ~frame
      "is louder than full scale: make it quieter in the program that made it. It is first so";
  let exponent = Int32.to_int (Int32.shift_right_logical magnitude fraction_bits) in
  let leading = Int32.shift_left 1l fraction_bits in
  let fraction =
    Int64.of_int32 (Int32.logor (Int32.logand magnitude (Int32.pred leading)) leading)
  in
  let shift = exponent - 127 - fraction_bits + full_scale_bits in
  let level =
    if shift >= 0 then Int64.shift_left fraction shift
    else
      let by = Int.min (-shift) full_scale_bits in
      Int64.shift_right_logical fraction by
  in
  if Int32.compare bits 0l < 0 then Int64.neg level else level

let scaled by number = Int64.shift_left number by

(* Of whole numbers, those of 8 bits alone have no sign, and rest at 128. *)
let sample file ~frame ~channel =
  let bytes = file.bytes in
  let at = file.start + (((frame * file.channels) + channel) * sample_bytes file.form) in
  match file.form with
  | Whole_8 -> Int64.of_int (Char.code bytes.[at] - 128) |> scaled 24
  | Whole_16 -> Int64.of_int (String.get_int16_le bytes at) |> scaled 16
  | Whole_24 -> Int64.of_int ((String.get_int8 bytes (at + 2) * 0x1_0000) lor u16 bytes at) |> scaled 8
  | Whole_32 -> Int64.of_int32 (String.get_int32_le bytes at)
  | Float_32 -> float_sample file ~frame (String.get_int32_le bytes at)

let mean file frame =
  let first = sample file ~frame ~channel:0 in
  if file.channels = 1 then first
  else
    let second = sample file ~frame ~channel:1 in
    Int64.shift_right (first +| second) 1

let samples file =
  match Iarray.init file.count (mean file) with
  | samples -> Ok samples
  | exception Refused reason -> Error reason
