(* Wav_files: see the interface.  Callers: test_sound, fuzz_sound. *)

let number bytes value = String.init bytes (fun index -> Char.chr ((value lsr (8 * index)) land 0xFF))
let u16 = number 2
let u32 = number 4

let chunk name bytes =
  let even = if String.length bytes land 1 = 1 then "\000" else "" in
  name ^ u32 (String.length bytes) ^ bytes ^ even

let riff chunks =
  let body = "WAVE" ^ String.concat "" chunks in
  "RIFF" ^ u32 (String.length body) ^ body

let format_fields ~number ~channels ~rate ~bits =
  let frame = channels * bits / 8 in
  u16 number ^ u16 channels ^ u32 rate ^ u32 (rate * frame) ^ u16 frame ^ u16 bits

let format ~number ~channels ~rate ~bits = chunk "fmt " (format_fields ~number ~channels ~rate ~bits)

let extensible_format ~number ~channels ~rate ~bits =
  let rest = "\x00\x00\x00\x00\x10\x00\x80\x00\x00\xAA\x00\x38\x9B\x71" in
  chunk "fmt "
    (format_fields ~number:0xFFFE ~channels ~rate ~bits ^ u16 22 ^ u16 bits ^ u32 0 ^ u16 number ^ rest)

let wav ~number ~channels ~rate ~bits samples =
  riff [ format ~number ~channels ~rate ~bits; chunk "data" samples ]

let mono_16 ~rate levels =
  wav ~number:1 ~channels:1 ~rate ~bits:16 (String.concat "" (List.map u16 levels))

(* Bytes that go up and down over the whole range of a whole number, whose floats
   are kept within full scale by their highest byte. *)
let samples ~number ~bits count =
  let bytes = bits / 8 in
  let sample index =
    let level = index * 37 land 0xFF in
    let last = if number = 3 then level land 0x80 lor (0x20 + (index land 0x1E)) else level in
    String.init bytes (fun byte -> Char.chr (if byte = bytes - 1 then last else (level * (byte + 3)) land 0xFF))
  in
  String.concat "" (List.init count sample)

let corpus =
  let form (number, bits) =
    let of_channels channels =
      let rate = if channels = 1 then 11_025 else 44_100 in
      ( Printf.sprintf "%d bits of format %d, %d channels" bits number channels,
        wav ~number ~channels ~rate ~bits (samples ~number ~bits (channels * 9)) )
    in
    [ of_channels 1; of_channels 2 ]
  in
  let whole_16 = samples ~number:1 ~bits:16 7 in
  let format = format ~number:1 ~channels:1 ~rate:16_000 ~bits:16 in
  List.concat_map form [ (1, 8); (1, 16); (1, 24); (1, 32); (3, 32) ]
  @ [ ( "the extensible form",
        riff
          [ extensible_format ~number:3 ~channels:2 ~rate:48_000 ~bits:32;
            chunk "data" (samples ~number:3 ~bits:32 8) ] );
      ( "other chunks",
        riff [ chunk "LIST" "odd"; format; chunk "none" ""; chunk "data" whole_16; chunk "id3 " "words" ] );
      ("the samples first", riff [ chunk "data" whole_16; format ]) ]
