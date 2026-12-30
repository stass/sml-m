(* Checked_int_cases: see checked_int_cases.mli. *)

let ends = [ 0x3FFF_FFFF; 0x3FFF_FFFE; 0x2000_0000; 0x1FFF_FFFF; 65536; 46341; 32768; 32767; 3; 1 ]
let numbers = (0 :: ends) @ List.map (fun n -> -n) ends @ [ -0x3FFF_FFFF - 1 ]
let shifts = [ 0; 1; 15; 16; 29; 30; 31; 32; 63; 64 ]
let fits n = Int64.compare n (-0x4000_0000L) >= 0 && Int64.compare n 0x3FFF_FFFFL <= 0

(* A shift as an exact number: by 31 or more nothing but zero fits, so 33, which
   64 bits hold for each number here, stands for every greater one. *)
let shifted_left a by = Int64.shift_left a (min (Int64.to_int by) 33)
let shifted_right a by = Int64.shift_right a (min (Int64.to_int by) 63)

let binary =
  [ ("+", ( + ), Int64.add); ("-", ( - ), Int64.sub); ("*", ( * ), Int64.mul) ]

let run () =
  let asked = ref 0 in
  let wrong = ref [] in
  let ask words answer truth =
    incr asked;
    let answer = match answer () with n -> Some (Int64.of_int n) | exception Int_too_wide -> None in
    let truth = if fits truth then Some truth else None in
    if not (Option.equal Int64.equal answer truth) then
      let said = function None -> "too wide" | Some n -> Int64.to_string n in
      wrong := Printf.sprintf "%s gave %s, not %s" words (said answer) (said truth) :: !wrong
  in
  let ask_two name operation exact a b =
    ask (Printf.sprintf "%d %s %d" a name b)
      (fun () -> operation a b)
      (exact (Int64.of_int a) (Int64.of_int b))
  in
  let each_pair a b =
    List.iter (fun (name, operation, exact) -> ask_two name operation exact a b) binary;
    if b <> 0 then ask_two "/" ( / ) Int64.div a b
  in
  let each_shift a by =
    ask_two "lsl" ( lsl ) shifted_left a by;
    ask_two "asr" ( asr ) shifted_right a by;
    if a >= 0 then ask_two "lsr" ( lsr ) shifted_right a by
  in
  let each a =
    List.iter (each_pair a) numbers;
    List.iter (each_shift a) shifts;
    ask (Printf.sprintf "- %d" a) (fun () -> -a) (Int64.neg (Int64.of_int a));
    ask (Printf.sprintf "abs %d" a) (fun () -> abs a) (Int64.abs (Int64.of_int a))
  in
  let each_wide n =
    ask (Printf.sprintf "Int64.to_int %Ld" n) (fun () -> Int64.to_int n) n;
    ask (Printf.sprintf "int_of_string %Ld" n)
      (fun () -> match int_of_string_opt (Int64.to_string n) with Some n -> n | None -> raise Int_too_wide)
      n;
    ask (Printf.sprintf "int_of_float %Ld" n) (fun () -> int_of_float (Int64.to_float n)) n
  in
  let each_word n =
    ask (Printf.sprintf "Int32.to_int %ld" n) (fun () -> Int32.to_int n) (Int64.of_int32 n)
  in
  List.iter each numbers;
  List.iter each_wide
    [ 0L; -1L; 0x3FFF_FFFFL; 0x4000_0000L; -0x4000_0000L; -0x4000_0001L; 0x7FFF_FFFFL;
      0x8000_0000L; 0x1_0000_0000L; 0x1_0000_0001L ];
  List.iter each_word [ 0l; -1l; 0x3FFF_FFFFl; 0x4000_0000l; -0x4000_0000l; -0x4000_0001l; Int32.min_int ];
  (!asked, List.rev !wrong)
